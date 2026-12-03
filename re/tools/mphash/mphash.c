/* mphash.c - desync hash of the SimCity 3000 sim state (stream mphash, round 2026-12-03 multiplayer).
 *
 * Idea: the game already knows how to serialise every piece of sim state: each city layer has
 * cISC3CityLayer::Save(cISC3City *, cIGZDBSegment *) (vtable slot 0x28) and the city writes its own globals with
 * SIMCITY 0x100077c7 / 0x10007963. Those functions open records on the segment (cIGZDBSegment::OpenRecordForWrite,
 * slot 0x30), QueryInterface them for cIGZDBSerialRecord (IID 0x00199627) and write fields through slots 0x64..0xb4
 * (the CodeView layouts in original/retail_2.0.949/cv_vtables.tsv). This file is a FAKE segment + serial record:
 * every field goes into a per-record buffer in memory, nothing is compressed and nothing touches the disk. Each
 * record is hashed when it closes. The result is the same data a save would hold, record by record, without the
 * save's progress box, SimHiddenPause, QFS compression or file I/O.
 *
 * The city is never written: the hash only CALLS the game's Save code with the fake segment. city vtable +0x20
 * (sc3_sim_serialize_city 0x1000429d) is NOT used, because it also pauses the clock (vt+0x21c/0x220), saves the
 * view, the user name and a progress object; the hash walks the same layer vector it walks (city+0x94..+0x98) and
 * calls the two globals writers it calls first.
 *
 * Masks: a field written from a listed return address is hashed as zeros of the same size (offsets stay aligned
 * with the save, so a dump still compares byte for byte against the save's section). Used for the two noise fields
 * of verify/mpe1/RESULTS.md (petition ticker id, SIMDSTR obj+0xb8). Set from outside with mph_mask().
 *
 * Exports (cdecl):
 *   int  mph_hash(void *city, void *globals1, void *globals2, MphOut *out)   0 = ok
 *   void mph_mask(void *retaddr)                     add a masked call site (max 32)
 *   void mph_exclude(unsigned long group)            leave records of this group out of the combined hash
 *                                                    (their own crc is still listed; masked gets bit 31)
 *   void mph_dump(const char *dir)                    non-NULL: write every record's bytes to dir\<n>_<t>_<g>_<i>.bin
 *   int  mph_records(MphRec *out, int max)            copy the last hash's per-record table
 *   const char *mph_report(void)                     text: unexpected calls, QIs, timing
 *
 * Built by build.ps1 next to this file (VS x86 cl, /O2 /MT). Thread: call it on the sim thread between commands
 * (twin agent: mphash.js) or on any thread while the sim queue is drained and the clock held.
 */
#include <windows.h>
#include <intrin.h>
#include <nmmintrin.h>
#include <stdio.h>
#include <string.h>

#define MAXREC 256
#define MAXMASK 32

typedef struct { unsigned long t, g, i; } Key;
typedef struct {
    unsigned long t, g, i;     /* record key */
    unsigned long size;        /* bytes written */
    unsigned long crc;         /* CRC-32C of the bytes (masked fields as zeros) */
    unsigned long fnv;         /* FNV-1a 32 over the bytes, second independent 32 bits */
    unsigned long masked;      /* bytes masked */
    unsigned long layer;       /* index of the layer whose Save wrote it (0xffffffff = city globals) */
    unsigned long us;          /* microseconds spent in that layer's Save (on the first record of the layer) */
} MphRec;
typedef struct {
    unsigned long lo, hi;      /* combined 64-bit hash over (key, size, crc, fnv) of every record, in order */
    unsigned long records, bytes, masked, layers, us, unexpected;
    unsigned long cpu_us;      /* CPU time of the calling thread during the hash (QueryThreadCycleTime / TSC rate) */
    unsigned long cyc_lo, cyc_hi;  /* the raw thread cycles */
    unsigned long tsc_per_ms;  /* calibration used */
} MphOut;

/* ------------------------------------------------------------------ fake objects */
typedef struct Rec {
    void **vt;
    long refs;
    int open;
    Key key;
    unsigned char *buf;
    unsigned long len, cap, masked;
} Rec;
typedef struct { void **vt; } Seg;

static void *g_recvt[46];
static void *g_segvt[15];
static Seg g_seg;
static Rec g_pool[16];
static MphRec g_recs[MAXREC];
static int g_nrec;
static unsigned long g_curLayer;
static void *g_mask[MAXMASK];
static int g_nmask;
static unsigned long g_excl[MAXMASK];   /* record groups left out of the combined hash (still listed per record) */
static int g_nexcl;
static char g_dump[MAX_PATH];
static unsigned long g_unexp[64];       /* slot hits: 0..45 record, 48..62 segment */
static unsigned long g_qi[16][2];       /* iid, count */
static int g_nqi;
static char g_report[4096];
static unsigned char *g_zero;           /* zeros for masked array writes */
static unsigned long g_zerocap;

static void grow(Rec *r, unsigned long need) {
    if (r->len + need <= r->cap) return;
    unsigned long nc = r->cap ? r->cap : 65536;
    while (nc < r->len + need) nc *= 2;
    unsigned char *nb = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, nc);
    if (r->buf) { memcpy(nb, r->buf, r->len); HeapFree(GetProcessHeap(), 0, r->buf); }
    r->buf = nb; r->cap = nc;
}
static int is_masked(void *ra) {
    int k;
    for (k = 0; k < g_nmask; k++) if (g_mask[k] == ra) return 1;
    return 0;
}
static void put(Rec *r, const void *p, unsigned long n, void *ra) {
    if (!r->open || !n) return;
    grow(r, n);
    if (g_nmask && is_masked(ra)) { memset(r->buf + r->len, 0, n); r->masked += n; }
    else memcpy(r->buf + r->len, p, n);
    r->len += n;
}

static unsigned long crc32c(const unsigned char *p, unsigned long n) {
    unsigned long c = 0xffffffff, k = 0;
    for (; k + 4 <= n; k += 4) c = _mm_crc32_u32(c, *(const unsigned int *)(p + k));
    for (; k < n; k++) c = _mm_crc32_u8(c, p[k]);
    return ~c;
}
static unsigned long fnv32w(const unsigned char *p, unsigned long n) {
    unsigned long h = 0x811c9dc5, k = 0;
    for (; k + 4 <= n; k += 4) { h ^= *(const unsigned int *)(p + k); h *= 0x01000193; h ^= h >> 15; }
    for (; k < n; k++) { h ^= p[k]; h *= 0x01000193; }
    return h;
}

static void finish(Rec *r) {
    if (!r->open) return;
    r->open = 0;
    if (g_nrec < MAXREC) {
        MphRec *o = &g_recs[g_nrec];
        o->t = r->key.t; o->g = r->key.g; o->i = r->key.i;
        o->size = r->len; o->crc = crc32c(r->buf, r->len); o->fnv = fnv32w(r->buf, r->len);
        o->masked = r->masked; o->layer = g_curLayer; o->us = 0;
        if (g_dump[0]) {
            char path[MAX_PATH + 64];
            _snprintf(path, sizeof(path), "%s\\%03d_%08lx_%08lx_%lx.bin", g_dump, g_nrec, r->key.t, r->key.g, r->key.i);
            HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, r->buf, r->len, &w, NULL); CloseHandle(h); }
        }
    }
    g_nrec++;
}

/* thiscall emulated with fastcall: ecx = this, edx unused, the rest on the stack, callee cleans. */
#define TH(name, ...) static unsigned char __fastcall name(Rec *self, void *edx_, __VA_ARGS__)
#define TH0(name) static unsigned char __fastcall name(Rec *self, void *edx_)

static void count_qi(unsigned long iid) {
    int k;
    for (k = 0; k < g_nqi; k++) if (g_qi[k][0] == iid) { g_qi[k][1]++; return; }
    if (g_nqi < 16) { g_qi[g_nqi][0] = iid; g_qi[g_nqi][1] = 1; g_nqi++; }
}

/* record: cIGZDBRecord + cIGZDBSerialRecord share slots 0..0xc, so one vtable serves both */
TH(r_qi, unsigned long iid, void **out) { count_qi(iid); self->refs++; *out = self; return 1; }
static unsigned long __fastcall r_addref(Rec *self, void *e) { return ++self->refs; }
static unsigned long __fastcall r_release(Rec *self, void *e) { if (self->refs > 0) self->refs--; return self->refs; }
static const Key *__fastcall r_getkey(Rec *self, void *e) { return &self->key; }
TH(r_getsize, unsigned long *n) { *n = self->len; return 1; }
#define SETA(name, T) TH(name, const T *p, unsigned long n) { put(self, p, n * sizeof(T), _ReturnAddress()); return 1; }
#define SET1(name, T) TH(name, T v) { put(self, &v, sizeof(T), _ReturnAddress()); return 1; }
SETA(r_su8a, unsigned char)  SET1(r_su8, unsigned char)
SETA(r_ss8a, char)           SET1(r_ss8, char)
SETA(r_su16a, unsigned short) SET1(r_su16, unsigned short)
SETA(r_ss16a, short)         SET1(r_ss16, short)
SETA(r_su32a, unsigned long) SET1(r_su32, unsigned long)
SETA(r_sf32a, float)         SET1(r_sf32, float)
SETA(r_ss32a, long)          SET1(r_ss32, long)
SETA(r_ss64a, __int64)       SET1(r_ss64, __int64)
TH(r_sstr, void **s) {                                     /* cIGZString: vt+0x1c strlen, vt+0x14 ToChar */
    typedef unsigned long(__fastcall * LenF)(void *, void *);
    typedef const char *(__fastcall * StrF)(void *, void *);
    void **vt = *(void ***)s;
    unsigned long n = ((LenF)vt[0x1c / 4])(s, 0);
    const char *c = ((StrF)vt[0x14 / 4])(s, 0);
    void *ra = _ReturnAddress();
    put(self, &n, 4, ra);                                  /* length then chars: any fixed encoding hashes the same */
    if (c && n) put(self, c, n, ra);
    return 1;
}
TH(r_sreskey, const Key *k) { put(self, k, 12, _ReturnAddress()); return 1; }
TH(r_svoid, const void *p, unsigned long n) { put(self, p, n, _ReturnAddress()); return 1; }
TH(r_svariant, void *v) { g_unexp[0x2c]++; return 1; }      /* not hashed: counted so a run shows if it is used */
TH(r_skip, unsigned long n) {                              /* hashed as n zeros */
    if (self->open && n) { grow(self, n); memset(self->buf + self->len, 0, n); self->len += n; }
    return 1;
}
/* get slots: never used by a Save; count and fail */
#define GETX(name, slot) static unsigned char __fastcall name(Rec *self, void *e, void *a, void *b) { g_unexp[slot]++; return 0; }
GETX(r_g05, 5) GETX(r_g07, 7) GETX(r_g09, 9) GETX(r_g11, 11) GETX(r_g13, 13) GETX(r_g15, 15) GETX(r_g17, 17)
GETX(r_g19, 19) GETX(r_g21, 21)
#define GET1(name, slot) static unsigned char __fastcall name(Rec *self, void *e, void *a) { g_unexp[slot]++; return 0; }
GET1(r_g06, 6) GET1(r_g08, 8) GET1(r_g10, 10) GET1(r_g12, 12) GET1(r_g14, 14) GET1(r_g16, 16) GET1(r_g18, 18)
GET1(r_g20, 20) GET1(r_g22, 22) GET1(r_g24, 24)
GETX(r_g23x, 23)

/* segment */
static Rec *newrec(const Key *k) {
    int i;
    for (i = 0; i < 16; i++) {
        Rec *r = &g_pool[i];
        if (!r->open && r->refs == 0) {
            r->vt = g_recvt; r->refs = 1; r->open = 1; r->key = *k; r->len = 0; r->masked = 0;
            return r;
        }
    }
    g_unexp[63]++;
    return NULL;
}
static unsigned char __fastcall s_qi(Seg *s, void *e, unsigned long iid, void **out) { count_qi(0x80000000u | iid); *out = s; return 1; }
static unsigned long __fastcall s_addref(Seg *s, void *e) { return 1; }
static unsigned long __fastcall s_release(Seg *s, void *e) { return 1; }
static unsigned char __fastcall s_x1(Seg *s, void *e, void *a) { g_unexp[48]++; return 0; }
static unsigned char __fastcall s_x3(Seg *s, void *e, void *a, void *b, void *c) { g_unexp[49]++; return 0; }
static unsigned char __fastcall s_x0(Seg *s, void *e) { g_unexp[50]++; return 0; }
static unsigned char __fastcall s_x2(Seg *s, void *e, void *a, void *b) { g_unexp[51]++; return 0; }
static unsigned char __fastcall s_openread(Seg *s, void *e, const Key *k, void **out) { g_unexp[52]++; *out = NULL; return 0; }
static unsigned char __fastcall s_close(Seg *s, void *e, Rec **pr) {
    Rec *r = pr ? *pr : NULL;
    if (!r) return 0;
    finish(r);
    if (r->refs > 0) r->refs--;
    r->refs = 0;                                           /* the pool record is free again */
    *pr = NULL;
    return 1;
}
static unsigned char __fastcall s_abort(Seg *s, void *e, Rec **pr) {
    Rec *r = pr ? *pr : NULL;
    g_unexp[53]++;
    if (!r) return 0;
    r->open = 0; r->refs = 0; *pr = NULL;
    return 1;
}
static unsigned char __fastcall s_test(Seg *s, void *e, const Key *k) { g_unexp[54]++; return 0; }
static unsigned char __fastcall s_openwrite(Seg *s, void *e, const Key *k, Rec **out) {
    Rec *r = newrec(k);
    *out = r;
    return r != NULL;
}
static unsigned char __fastcall s_create(Seg *s, void *e, const Key *k, Rec **out) {
    g_unexp[55]++;
    return s_openwrite(s, e, k, out);
}
static unsigned char __fastcall s_delete(Seg *s, void *e, const Key *k) { g_unexp[56]++; return 0; }
static unsigned long __fastcall s_getid(Seg *s, void *e) { g_unexp[57]++; return 0; }

static void setup(void) {
    static int done;
    void **v = g_recvt;
    if (done) return;
    done = 1;
    v[0] = r_qi; v[1] = r_addref; v[2] = r_release; v[3] = r_getkey; v[4] = r_getsize;
    v[5] = r_g05; v[6] = r_g06; v[7] = r_g07; v[8] = r_g08; v[9] = r_g09; v[10] = r_g10; v[11] = r_g11; v[12] = r_g12;
    v[13] = r_g13; v[14] = r_g14; v[15] = r_g15; v[16] = r_g16; v[17] = r_g17; v[18] = r_g18; v[19] = r_g19;
    v[20] = r_g20; v[21] = r_g21; v[22] = r_g22; v[23] = r_g23x; v[24] = r_g24;
    v[25] = r_su8a; v[26] = r_su8; v[27] = r_ss8a; v[28] = r_ss8; v[29] = r_su16a; v[30] = r_su16; v[31] = r_ss16a;
    v[32] = r_ss16; v[33] = r_su32a; v[34] = r_su32; v[35] = r_sf32a; v[36] = r_sf32; v[37] = r_ss32a; v[38] = r_ss32;
    v[39] = r_ss64a; v[40] = r_ss64; v[41] = r_sstr; v[42] = r_sreskey; v[43] = r_svoid; v[44] = r_svariant;
    v[45] = r_skip;
    v = g_segvt;
    v[0] = s_qi; v[1] = s_addref; v[2] = s_release; v[3] = s_x3; v[4] = s_x0; v[5] = s_getid; v[6] = s_x1;
    v[7] = s_x2; v[8] = s_openread; v[9] = s_close; v[10] = s_abort; v[11] = s_test; v[12] = s_openwrite;
    v[13] = s_create; v[14] = s_delete;
    g_seg.vt = g_segvt;
}

__declspec(dllexport) void __cdecl mph_mask(void *ra) { if (g_nmask < MAXMASK) g_mask[g_nmask++] = ra; }
__declspec(dllexport) void __cdecl mph_exclude(unsigned long group) { if (g_nexcl < MAXMASK) g_excl[g_nexcl++] = group; }
__declspec(dllexport) void __cdecl mph_dump(const char *dir) {
    if (dir) { strncpy(g_dump, dir, MAX_PATH - 1); g_dump[MAX_PATH - 1] = 0; } else g_dump[0] = 0;
}
__declspec(dllexport) int __cdecl mph_records(MphRec *out, int max) {
    int n = g_nrec < MAXREC ? g_nrec : MAXREC;
    if (n > max) n = max;
    memcpy(out, g_recs, n * sizeof(MphRec));
    return n;
}
__declspec(dllexport) const char *__cdecl mph_report(void) {
    int k, o = 0;
    o += _snprintf(g_report + o, sizeof(g_report) - o, "unexpected:");
    for (k = 0; k < 64; k++) if (g_unexp[k]) o += _snprintf(g_report + o, sizeof(g_report) - o, " %d=%lu", k, g_unexp[k]);
    o += _snprintf(g_report + o, sizeof(g_report) - o, " qi:");
    for (k = 0; k < g_nqi; k++) o += _snprintf(g_report + o, sizeof(g_report) - o, " %08lx=%lu", g_qi[k][0], g_qi[k][1]);
    return g_report;
}

typedef unsigned char(__fastcall *SaveF)(void *self, void *edx, void *city, void *seg);
typedef unsigned char(__fastcall *GlobF)(void *self, void *edx, void *seg);

static double g_tsc_per_us;
static void calibrate(void) {          /* TSC ticks per us, once: rdtsc against QPC over a 20 ms sleep */
    LARGE_INTEGER f, a, b; unsigned __int64 t0, t1;
    if (g_tsc_per_us > 0) return;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); t0 = __rdtsc();
    Sleep(20);
    QueryPerformanceCounter(&b); t1 = __rdtsc();
    g_tsc_per_us = (double)(t1 - t0) / ((double)(b.QuadPart - a.QuadPart) * 1e6 / (double)f.QuadPart);
}
static unsigned long us_since(LARGE_INTEGER a, LARGE_INTEGER f) {
    LARGE_INTEGER b; QueryPerformanceCounter(&b);
    return (unsigned long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart);
}

/* city = cISC3City*; globals1 / globals2 = SIMCITY 0x100077c7 / 0x10007963 (thiscall (city, seg)), or NULL */
__declspec(dllexport) int __cdecl mph_hash(void *city, void *globals1, void *globals2, MphOut *out) {
    LARGE_INTEGER f, t0, tl;
    void **lb, **le, **p;
    unsigned long n, k, lo = 0x9e3779b9, hi = 0x7f4a7c15, bytes = 0, masked = 0, unexp = 0;
    int r0;
    ULONG64 c0 = 0, c1 = 0;
    setup();
    calibrate();
    QueryThreadCycleTime(GetCurrentThread(), &c0);
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    g_nrec = 0;
    for (k = 0; k < 16; k++) { g_pool[k].open = 0; g_pool[k].refs = 0; }
    for (k = 0; k < 64; k++) unexp += g_unexp[k];
    g_curLayer = 0xffffffff;
    if (globals1) ((GlobF)globals1)(city, 0, &g_seg);
    if (globals2) ((GlobF)globals2)(city, 0, &g_seg);
    lb = *(void ***)((char *)city + 0x94);
    le = *(void ***)((char *)city + 0x98);
    n = (unsigned long)(le - lb);
    for (p = lb, k = 0; p < le; p++, k++) {
        void *layer = *p;
        if (!layer) continue;
        g_curLayer = k;
        r0 = g_nrec;
        QueryPerformanceCounter(&tl);
        ((SaveF)((*(void ***)layer)[0x28 / 4]))(layer, 0, city, &g_seg);
        if (r0 < g_nrec && r0 < MAXREC) g_recs[r0].us = us_since(tl, f);
    }
    for (k = 0; k < 16; k++) if (g_pool[k].open) finish(&g_pool[k]);    /* a record a Save left open */
    for (k = 0; k < (unsigned long)(g_nrec < MAXREC ? g_nrec : MAXREC); k++) {
        MphRec *r = &g_recs[k];
        int x, skip = 0;
        for (x = 0; x < g_nexcl; x++) if (g_excl[x] == r->g) skip = 1;
        if (skip) { r->masked |= 0x80000000u; continue; }
        unsigned long w[6] = { r->t, r->g, r->i, r->size, r->crc, r->fnv };
        lo = crc32c((const unsigned char *)w, 24) ^ (lo * 0x01000193);
        hi = fnv32w((const unsigned char *)w, 24) ^ (hi * 0x2f0f3d5b) ^ lo;
        bytes += r->size; masked += r->masked;
    }
    if (out) {
        out->lo = lo; out->hi = hi; out->records = g_nrec; out->bytes = bytes; out->masked = masked; out->layers = n;
        out->us = us_since(t0, f);
        QueryThreadCycleTime(GetCurrentThread(), &c1);
        out->cyc_lo = (unsigned long)(c1 - c0); out->cyc_hi = (unsigned long)((c1 - c0) >> 32);
        out->cpu_us = (unsigned long)((double)(c1 - c0) / g_tsc_per_us);
        out->tsc_per_ms = (unsigned long)(g_tsc_per_us * 1000.0);
        out->unexpected = 0;
        for (k = 0; k < 64; k++) out->unexpected += g_unexp[k];
        out->unexpected -= unexp;
    }
    return g_nrec > MAXREC ? 2 : 0;
}

/* barrier (month-start race, STATUS_mphash.md): wait until *a >= at and *b >= bt, polling every 1 ms, at most ms.
 * Returns the ms waited, or -1 on timeout. The counters are bumped by the agent's hooks on the game thread. */
__declspec(dllexport) int __cdecl mph_wait(volatile LONG *a, LONG at, volatile LONG *b, LONG bt, DWORD ms) {
    DWORD t0 = GetTickCount();
    for (;;) {
        if ((!a || *a >= at) && (!b || *b >= bt)) return (int)(GetTickCount() - t0);
        if (GetTickCount() - t0 >= ms) return -1;
        Sleep(1);
    }
}

#ifndef MPH_NO_DLLMAIN   /* sc3mp_hash.c links this file into sc3mp.dll, which has its own DllMain */
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { return TRUE; }
#endif
