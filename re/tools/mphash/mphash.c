/* mphash.c - desync hash of the SimCity 3000 sim state (stream mphash, round 2026-12-03 multiplayer).
 *
 * Idea: the game already knows how to serialise every piece of sim state: each city layer has
 * cISC3CityLayer::Save(cISC3City *, cIGZDBSegment *) (vtable slot 0x28) and the city writes its own globals with
 * SIMCITY 0x100077c7 / 0x10007963. Those functions open records on the segment (cIGZDBSegment::OpenRecordForWrite,
 * slot 0x30), QueryInterface them for cIGZDBSerialRecord (IID 0x00199627) and write fields through slots 0x64..0xb4
 * (the CodeView layouts in original/retail_2.0.949/cv_vtables.tsv). This file is a FAKE segment + serial record:
 * every field is hashed as it arrives (4 interleaved CRC-32C lanes, mphash1024; the bytes are kept only while
 * dumping), nothing is compressed and nothing touches the disk. The result is the same data a save would hold, record by record, without the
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
 * Fast path (stream mphash1024, verify/mphash1024/RESULTS.md; mph_fast(1), the default): the occupant managers'
 * GetOccupants hands the layers a list built from one scan of the cell grid (instead of a locked query per cell),
 * the occupant and network layers' Saves are replaced by direct reads for the classes whose Save code was read
 * (byte-identical records, everything else still goes through the game's Save), the three lists are built on two
 * worker threads while the other layers hash. Europolis 1024: 500 ms -> ~29 ms on the hashing thread, ~44 ms wall.
 * mph_fast(2) runs the stock path and the fast path in the same call and reports records that differ (fast_diff).
 *
 * Exports (cdecl):
 *   int  mph_hash(void *city, void *globals1, void *globals2, MphOut *out)   0 = ok
 *   void mph_mask(void *retaddr)                     add a masked call site (max 32)
 *   void mph_exclude(unsigned long group)            leave records of this group out of the combined hash
 *                                                    (their own crc is still listed; masked gets bit 31)
 *   void mph_dump(const char *dir)                    non-NULL: write every record's bytes to dir\<n>_<t>_<g>_<i>.bin
 *   int  mph_records(MphRec *out, int max)            copy the last hash's per-record table
 *   const char *mph_report(void)                     text: unexpected calls, QIs, fast-path counts and timing
 *   void mph_fast(int mode)                          0 stock Saves, 1 fast (default), 2 both + compare
 *   void mph_par(int on)                             0 = build the occupant lists on the hashing thread
 *   int  mph_poketest(city, g1, g2, char *buf, cap)  flip one byte per directly read layer, hash fast + stock, restore
 *   int  mph_probe(city, char *buf, cap)             diagnostic: per-occupant cost split and class histogram
 *
 * Built by build.ps1 next to this file (VS x86 cl, /O2 /MT). Thread: call it on the sim thread between commands
 * (twin agent: mphash.js) or on any thread while the sim queue is drained and the clock held.
 */
#include <windows.h>
#include <intrin.h>
#include <nmmintrin.h>
#include <xmmintrin.h>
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
    unsigned long fast_us;     /* fast iterator: us spent building the cell lists (0 = fast path off) */
    unsigned long fast_occ;    /* fast iterator: occupants listed over every manager */
    unsigned long fast_diff;   /* validate mode (mph_fast(2)): records whose size/crc differ from the slow path */
    unsigned long slow_cpu_us; /* validate mode: CPU us of the slow pass (cpu_us is the fast pass) */
    unsigned long wk_cpu_us;   /* fast path: CPU us of the list workers (total CPU = cpu_us + wk_cpu_us) */
} MphOut;

/* ------------------------------------------------------------------ fake objects */
typedef struct Rec {
    void **vt;
    long refs;
    int open;
    Key key;
    unsigned char *buf;        /* record bytes, kept only while dumping (mph_dump) */
    unsigned long len, cap, masked;
    unsigned long c[4];        /* 4 interleaved CRC-32C lanes over 16-byte blocks (mphash1024: no copy, ~4 B/cycle) */
    unsigned char carry[16];
    unsigned long nc;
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
/* fast path state (mphash1024), declared early for the report */
static unsigned long g_fastUs, g_fastOcc, g_fastMiss, g_tScan, g_tCollect, g_tTyp, g_nPendTot;
static unsigned __int64 g_tscBounds, g_tscPass0;
static double g_tsc_per_us;
#define PCACHE 2048
typedef struct { void *p; unsigned long key[3], v50, a; } PCache;
static __declspec(thread) PCache g_pc[PCACHE];   /* per building thread (fm_build may run on a worker) */
static unsigned long g_occDirect, g_occGame, g_netDirect, g_netGame;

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
/* The record hash (mphash1024): word k of every 16-byte block goes to lane k, so 4 CRC chains run in parallel, and
 * the bytes are hashed as they arrive (the old path copied every record into a buffer, then ran CRC-32C and a word
 * FNV over it: ~1 ns per byte, 24 ms of a 38 MB 1024 hash). Same bytes in, same hash out, however they are split. */
static __forceinline void blk(unsigned long *c, const unsigned char *q) {
    c[0] = _mm_crc32_u32(c[0], *(const unsigned int *)q);
    c[1] = _mm_crc32_u32(c[1], *(const unsigned int *)(q + 4));
    c[2] = _mm_crc32_u32(c[2], *(const unsigned int *)(q + 8));
    c[3] = _mm_crc32_u32(c[3], *(const unsigned int *)(q + 12));
}
static void feed(Rec *r, const unsigned char *p, unsigned long n) {
    unsigned long c0 = r->c[0], c1 = r->c[1], c2 = r->c[2], c3 = r->c[3];
    if (g_dump[0]) { grow(r, n); memcpy(r->buf + r->len, p, n); }
    r->len += n;
    if (r->nc) {
        unsigned long t = 16 - r->nc;
        if (t > n) t = n;
        memcpy(r->carry + r->nc, p, t);
        r->nc += t; p += t; n -= t;
        if (r->nc < 16) return;
        blk(r->c, r->carry);
        r->nc = 0;
        c0 = r->c[0]; c1 = r->c[1]; c2 = r->c[2]; c3 = r->c[3];
    }
    while (n >= 16) {
        c0 = _mm_crc32_u32(c0, *(const unsigned int *)p);
        c1 = _mm_crc32_u32(c1, *(const unsigned int *)(p + 4));
        c2 = _mm_crc32_u32(c2, *(const unsigned int *)(p + 8));
        c3 = _mm_crc32_u32(c3, *(const unsigned int *)(p + 12));
        p += 16; n -= 16;
    }
    r->c[0] = c0; r->c[1] = c1; r->c[2] = c2; r->c[3] = c3;
    if (n) { memcpy(r->carry, p, n); r->nc = n; }
}
static void feed_zero(Rec *r, unsigned long n) {
    static const unsigned char z[4096];
    while (n) { unsigned long t = n < sizeof(z) ? n : sizeof(z); feed(r, z, t); n -= t; }
}
static __forceinline void put(Rec *r, const void *p, unsigned long n, void *ra) {
    if (!r->open || !n) return;
    if (g_nmask && is_masked(ra)) { feed_zero(r, n); r->masked += n; return; }
    if (n <= 16 - r->nc && !g_dump[0]) {        /* small field: straight into the carry block */
        memcpy(r->carry + r->nc, p, n);
        r->nc += n; r->len += n;
        if (r->nc == 16) { blk(r->c, r->carry); r->nc = 0; }
        return;
    }
    feed(r, (const unsigned char *)p, n);
}
static void rec_digest(Rec *r, unsigned long *lo, unsigned long *hi) {
    unsigned long c[4], k;
    c[0] = r->c[0]; c[1] = r->c[1]; c[2] = r->c[2]; c[3] = r->c[3];
    for (k = 0; k < r->nc; k++) c[k >> 2] = _mm_crc32_u8(c[k >> 2], r->carry[k]);
    *lo = ~_mm_crc32_u32(_mm_crc32_u32(c[0], c[1]), r->len);
    *hi = ~_mm_crc32_u32(_mm_crc32_u32(c[2] ^ 0x5bd1e995, c[3]), r->len);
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
        o->size = r->len; rec_digest(r, &o->crc, &o->fnv);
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
    if (self->open && n) feed_zero(self, n);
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
            r->c[0] = 0xffffffff; r->c[1] = 0x9e3779b9; r->c[2] = 0x7f4a7c15; r->c[3] = 0x85ebca6b; r->nc = 0;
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
    o += _snprintf(g_report + o, sizeof(g_report) - o, " fast: occ direct %lu game %lu, net direct %lu game %lu, list miss %lu, build us scan %lu +collect %lu, typ %lu, total %lu, multi %lu, bounds us %lu pass0 us %lu", g_occDirect, g_occGame, g_netDirect, g_netGame, g_fastMiss, g_tScan, g_tCollect, g_tTyp, g_fastUs, g_nPendTot, (unsigned long)(g_tscBounds / (g_tsc_per_us > 0 ? g_tsc_per_us : 1)), (unsigned long)(g_tscPass0 / (g_tsc_per_us > 0 ? g_tsc_per_us : 1)));
    o += _snprintf(g_report + o, sizeof(g_report) - o, " qi:");
    for (k = 0; k < g_nqi; k++) o += _snprintf(g_report + o, sizeof(g_report) - o, " %08lx=%lu", g_qi[k][0], g_qi[k][1]);
    return g_report;
}

/* ------------------------------------------------------------------ fast occupant iterator (stream mphash1024)
 * verify/mphash: on a 1024 map three layers' Save routines take ~90% of the hash (occupants e0faadc7, network
 * 2147c2dd x3, grid 406b1196:80ab8ab0). All three walk an occupant manager with
 * cISC3OccupantManager::GetOccupants(&it, NULL bounds, test) (vt+0x74, SIMGEOM 0x1000eb50) and the stock iterator
 * (vtable SIMGEOM 0x10029f90) visits EVERY cell: per cell it locks the manager (mgr+0x90 vt+4 / vt+8), reads the cell
 * flags, resolves the occupant and calls its GetBoundingRectInCellCoords (vt+0xd0) to emit it only at its emit cell
 * (SIMGEOM 0x1000fed0). 1M cells per walk, 5 walks per hash.
 *
 * During a hash the managers' vtable pointer is swapped to a copy whose GetOccupants hands out THIS iterator when
 * bounds == NULL: the cell grid is scanned once per manager per hash (no lock per cell, one vt+0xd0 per occupant
 * at its first direct cell), occupants are placed at their emit cell, and the list is walked in the stock order
 * (x outer, z inner) with the caller's test. The layers' own Save code runs unchanged on the same occupants in the same
 * order, so the records are byte-identical to the slow path (mph_fast(2) checks that at every hash).
 *
 * Manager layout [SIMGEOM 0x1000fed0, 0x1000fde0, 0x1000fe70]: +0x90 lock, +0x98 occupant grid (obj+0xc = row table,
 * row x = DWORD per z), +0x9c flag grid (obj+0xc = row table, row x = BYTE per z). Flag bit 0 = occupied, bit 1 = the
 * DWORD is a packed cell (x low 16, z high 16) holding the occupant. Rect = x0, z0, x1, z1 (signed); emit cell =
 * (min(x1, X-1), min(z1, Z-1)) when the rect meets the map. City managers: city+0x84 / +0x88 / +0x8c
 * [SIMCITY 0x10002b1e / 0x10002b25 / 0x10002b2c]. Only managers whose vtable is SIMGEOM+0x29e24 are swapped. */
#define MGR_VT_RVA 0x29e24
#define MAXMGR 4
#define PF 12
typedef struct { long x0, z0, x1, z1; } Rect4;
typedef struct {
    unsigned char *mgr;
    void **origvt;
    void **occ;               /* occupants in stock emit order */
    unsigned char *typ;       /* their TypeInfo vt+0x54, read once per hash */
    unsigned char *net;       /* SIMNTWRK's network test (0x100323d8, Test 0x1001a9f3 = vt+0x3c(0x800)) per occupant */
    unsigned char *kind;      /* KD_* per occupant, set by fm_fuse */
    unsigned long *pay;       /* fm_fuse: 7 words per direct occupant record, then 2 per direct network tile */
    unsigned long npay, paycap, netpay0;
    unsigned long n, cap;
    int built, typBuilt;
    volatile LONG state;      /* FM_* */
    int worker;               /* 0 = built on demand by the hashing thread, 1..2 = queued on that worker */
} FastMgr;
#define FM_IDLE 0
#define FM_QUEUED 1
#define FM_READY 2
#define FM_FAILED 3
#define KD_OCC 1               /* type 1, occupant record from pay (28 bytes) */
#define KD_NET 4               /* network test true, tile record from pay (8 bytes) */
typedef struct FIter { void **vt; long refs; FastMgr *fm; void **test; unsigned long idx; void *cur; int used, want; } FIter;
static int g_fast = 1;               /* 0 slow, 1 fast, 2 validate (slow then fast, compare records) */
static FastMgr g_fm[MAXMGR];
static int g_nfm;
static void *g_fakevt[48];
static void *g_itvt[8];
static FIter g_it[8];
static int g_swapped;
static DWORD g_fastTid;
static void *g_netTestVt;  /* vtable of SIMNTWRK's network test object [0x100323d8] = SIMNTWRK+0x2c6d0 */
static void *g_netSave;    /* SIMNTWRK 0x10012dff, the network layer's Save */
static void *g_gridSave;  /* SIMGEOM 0x1000beec, the grid layer 406b1196 Save (walks occupants: runs last) */
static void *g_occSave;   /* SIMGEOM 0x100032ca, the occupant layer's Save (replaced by occ_layer_save while fast) */

typedef unsigned long(__fastcall *U0F)(void *self, void *edx);
typedef void(__fastcall *RectF)(void *self, void *edx, Rect4 *r);
typedef unsigned char(__fastcall *TestF)(void *self, void *edx, void *occ);
typedef unsigned char(__fastcall *GetOccF)(void *self, void *edx, void **out, void *bounds, void *test);

typedef struct { unsigned long idx; void *occ; } Pend;
/* build scratch, one set per thread that builds (the hashing thread and the two workers) */
static __declspec(thread) Pend *g_pend;
static __declspec(thread) unsigned long g_npend, g_pendCap;
static __declspec(thread) unsigned long *g_idx, g_idxCap;      /* cell index of each one-cell occupant in pass 1 */
static __declspec(thread) unsigned long *g_multi, g_multiCap;  /* bitmap: cells some other cell points to */
static __declspec(thread) unsigned long *g_cnt, g_cntCap;      /* merge scratch, kept between hashes */
static __declspec(thread) Pend *g_srt;
static __declspec(thread) unsigned long g_srtCap;
static __declspec(thread) void **g_tmp;
static __declspec(thread) unsigned long g_tmpCap;
static void *scratch(void *p, unsigned long *cap, unsigned long need, unsigned long elem) {
    if (need <= *cap) return p;
    if (p) VirtualFree(p, 0, MEM_RELEASE);
    *cap = 0;
    p = VirtualAlloc(NULL, need * elem, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (p) *cap = need;
    return p;
}
static int pend_cmp(const void *a, const void *b) {
    unsigned long x = ((const Pend *)a)->idx, y = ((const Pend *)b)->idx;
    return x < y ? -1 : x > y;
}
static int fm_reserve(FastMgr *fm, unsigned long n) {
    unsigned long nc;
    void **nb;
    unsigned char *nt, *nn, *nk;
    if (n <= fm->cap) return 1;
    nc = fm->cap ? fm->cap : 65536;
    while (nc < n) nc *= 2;
    nb = (void **)HeapAlloc(GetProcessHeap(), 0, nc * sizeof(void *));
    nt = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, nc);
    nn = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, nc);
    nk = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, nc);
    if (!nb || !nt || !nn || !nk) {
        if (nb) HeapFree(GetProcessHeap(), 0, nb);
        if (nt) HeapFree(GetProcessHeap(), 0, nt);
        if (nn) HeapFree(GetProcessHeap(), 0, nn);
        if (nk) HeapFree(GetProcessHeap(), 0, nk);
        return 0;
    }
    if (fm->kind) HeapFree(GetProcessHeap(), 0, fm->kind);
    fm->kind = nk;
    if (fm->occ) { memcpy(nb, fm->occ, fm->n * sizeof(void *)); HeapFree(GetProcessHeap(), 0, fm->occ); }
    if (fm->typ) HeapFree(GetProcessHeap(), 0, fm->typ);
    if (fm->net) HeapFree(GetProcessHeap(), 0, fm->net);
    fm->occ = nb; fm->typ = nt; fm->net = nn; fm->cap = nc;
    return 1;
}
/* network test result per occupant class: Test 0x1001a9f3 = vt+0x3c(0x800); when vt+0x3c is SIMNTWRK 0x10023cf6 or
 * SIMGEOM 0x1001cef4 ((vt+0x48() & 0x800) == 0x800) and vt+0x48 is `mov eax, imm32 / ret` (the four network classes:
 * 0xc804, 0x800804, 0x44804, 0x400804; SIMGEOM 0x10024da3: 0x104), the answer is a constant of the vtable. */
#define VTC 512
typedef struct { void *vt; int net; } VtCache;
static __declspec(thread) VtCache g_vtc[VTC];      /* vtable -> constant: never stale */
static int net_const(void **vt) {
    VtCache *c = &g_vtc[((ULONG_PTR)vt >> 3) & (VTC - 1)];
    if (c->vt != vt) {
        unsigned char *N = (unsigned char *)GetModuleHandleA("SIMNTWRK.DLL"), *G = (unsigned char *)GetModuleHandleA("SIMGEOM.DLL");
        const unsigned char *g = (const unsigned char *)vt[0x48 / 4];
        c->vt = vt; c->net = -1;
        if (((N && vt[0x3c / 4] == N + 0x23cf6) || (G && vt[0x3c / 4] == G + 0x1cef4)) && g[0] == 0xb8 && g[5] == 0xc3)
            c->net = ((*(const unsigned long *)(g + 1)) & 0x800) == 0x800;
    }
    return c->net;
}
static void fm_typ(FastMgr *fm) {          /* TypeInfo vt+0x54 per occupant, only for managers a typed test walks */
    unsigned long i;
    LARGE_INTEGER f, a, b;
    if (fm->typBuilt) return;
    fm->typBuilt = 1;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    for (i = 0; i < fm->n; i++) {
        void *o = fm->occ[i];
        if (i + PF < fm->n) _mm_prefetch((const char *)fm->occ[i + PF] - 8, _MM_HINT_T0);
        fm->typ[i] = ((unsigned char(__fastcall *)(void *, void *))(*(void ***)o)[0x54 / 4])(o, 0);
    }
    QueryPerformanceCounter(&b);
    InterlockedExchangeAdd((volatile LONG *)&g_tTyp, (LONG)((unsigned long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart)));
    InterlockedExchangeAdd((volatile LONG *)&g_fastUs, (LONG)((unsigned long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart)));
}
/* One pass over a manager's list (objects prefetched PF ahead, each touched once per hash): TypeInfo, the network
 * test, and the record bytes of every occupant the direct paths take (occ_layer_save / net_tiles below). The layers
 * then only stream fm->pay. The hash runs with the sim drained and the clock held, so nothing changes in between. */
static void fm_payreserve(FastMgr *fm, unsigned long n) {
    if (n <= fm->paycap) return;
    {
        unsigned long nc = fm->paycap ? fm->paycap : 1u << 20;
        unsigned long *nb;
        while (nc < n) nc *= 2;
        nb = (unsigned long *)VirtualAlloc(NULL, nc * sizeof(unsigned long), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!nb) return;
        if (fm->pay) { memcpy(nb, fm->pay, fm->npay * sizeof(unsigned long)); VirtualFree(fm->pay, 0, MEM_RELEASE); }
        fm->pay = nb; fm->paycap = nc;
    }
}
static PCache *proto_get(void *p);
static void fm_fuse(FastMgr *fm) {
    unsigned char *N = (unsigned char *)GetModuleHandleA("SIMNTWRK.DLL"), *G = (unsigned char *)GetModuleHandleA("SIMGEOM.DLL");
    void *nt = N ? *(void **)(N + 0x323d8) : NULL;
    void *ret0a = G + 0x226f8, *ret0b = G + 0x24e4b, *saveExt = G + 0x12e32, *v88 = G + 0x12e3a, *vd4 = G + 0x1d15d;
    void *netDirect = N ? N + 0xca2c : NULL;
    unsigned long i, n = fm->n, *pay, np = 0, nnet = 0, k;
    unsigned long *netTmp;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    fm->typBuilt = 1;
    fm_payreserve(fm, 7 * n + 2 * n);
    pay = fm->pay;
    netTmp = pay ? pay + 7 * n : NULL;          /* tile words first go to the tail, moved down after the loop */
    for (i = 0; i < n; i++) {
        unsigned char *o = (unsigned char *)fm->occ[i];
        void **iv = *(void ***)o;
        unsigned char t, kd = 0;
        int c;
        if (i + PF < n) { _mm_prefetch((const char *)fm->occ[i + PF] - 8, _MM_HINT_T0); _mm_prefetch((const char *)fm->occ[i + PF] + 0x14, _MM_HINT_T0); }
        t = ((unsigned char(__fastcall *)(void *, void *))iv[0x54 / 4])(o, 0);
        fm->typ[i] = t;
        c = 0;
        if (nt) {
            c = net_const(iv);
            if (c < 0) c = ((TestF)(*(void ***)nt)[3])(nt, 0, o) != 0;
        }
        fm->net[i] = (unsigned char)c;
        if (pay && G && t == 1 && iv[0x24 / 4] == saveExt && iv[0x88 / 4] == v88 && iv[0xd4 / 4] == vd4) {
            void **pv = *(void ***)(o - 8);
            void *p = *(void **)(o + 4);
            if (p && (pv[0x38 / 4] == ret0a || pv[0x38 / 4] == ret0b) && (pv[0x3c / 4] == ret0a || pv[0x3c / 4] == ret0b)) {
                PCache *pc = proto_get(p);
                unsigned long F = *(unsigned long *)(o + 0xc), *b7 = pay + np;
                b7[0] = *(unsigned long *)(o + 0x10);
                b7[1] = 0x08100000u | (pc->a & 0x3f) | ((pc->a & 0x3f) << 6) | (((F >> 24) & 1) << 29) | (((F >> 25) & 1) << 30);
                b7[2] = pc->v50;
                b7[3] = pc->key[0]; b7[4] = pc->key[1]; b7[5] = pc->key[2];
                b7[6] = *(unsigned long *)(o + 0x14);
                np += 7;
                kd |= KD_OCC;
            }
        }
        if (pay && c && netDirect && iv[0x24 / 4] == netDirect) {
            unsigned long T = *(unsigned long *)(o + 0x14), F = *(unsigned long *)(o + 0xc), w1;
            w1 = (T & 0xffff) | (((F >> 25) & 1) << 28) | (((F >> 24) & 1) << 29);
            if (T & 0x10000) w1 |= 1u << 27;
            if (T & 0x20000) w1 |= (1u << 16) | (((T >> 18) & 3) << 17) | (((T >> 20) & 0xff) << 19);
            netTmp[nnet++] = *(unsigned long *)(o + 0x10);
            netTmp[nnet++] = w1;
            kd |= KD_NET;
        }
        fm->kind[i] = kd;
    }
    fm->netpay0 = np;
    if (pay) for (k = 0; k < nnet; k++) pay[np + k] = netTmp[k];   /* np <= 7n: the copy never overtakes its source */
    fm->npay = np + nnet;
    QueryPerformanceCounter(&b);
    InterlockedExchangeAdd((volatile LONG *)&g_tTyp, (LONG)((unsigned long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart)));
}
static void fm_build(FastMgr *fm) {
    LARGE_INTEGER f, a, b;
    unsigned char *m = fm->mgr;
    void **vt = fm->origvt;
    unsigned long X, Z, x, z, np, na;
    unsigned char **fr;
    unsigned long **pr;
    void **lock = *(void ***)(m + 0x90);
    const __m128i three = _mm_set1_epi8(3), one = _mm_set1_epi8(1);
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    fm->built = 1; fm->n = 0; fm->typBuilt = 0;
    memset(g_pc, 0, sizeof(g_pc));
    X = ((U0F)vt[0x14 / 4])(m, 0);
    Z = ((U0F)vt[0x18 / 4])(m, 0);
    if (!X || !Z || X > 4096 || Z > 4096) return;
    g_npend = 0;
    if (lock) ((U0F)(*(void ***)lock)[1])(lock, 0);
    fr = *(unsigned char ***)(*(unsigned char **)(m + 0x9c) + 0xc);
    pr = *(unsigned long ***)(*(unsigned char **)(m + 0x98) + 0xc);
    /* pass 0: every cell that points to another (flags & 3 == 3) marks that cell as the home of a multi-cell occupant */
    if (g_multiCap < (X * Z + 31) / 32) {
        if (g_multi) VirtualFree(g_multi, 0, MEM_RELEASE);
        g_multiCap = (X * Z + 31) / 32;
        g_multi = (unsigned long *)VirtualAlloc(NULL, g_multiCap * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!g_multi) { g_multiCap = 0; goto out; }
    }
    memset(g_multi, 0, ((X * Z + 31) / 32) * 4);
    { unsigned __int64 t0 = __rdtsc();
    for (x = 0; x < X; x++) {
        const unsigned char *row = fr[x];
        const unsigned long *prow = pr[x];
        for (z = 0; z < Z; z += 16) {
            unsigned int mask;
            if (z + 16 <= Z) {
                __m128i v = _mm_loadu_si128((const __m128i *)(row + z));
                mask = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_and_si128(v, three), three));
            } else {
                unsigned long k;
                mask = 0;
                for (k = 0; z + k < Z; k++) if ((row[z + k] & 3) == 3) mask |= 1u << k;
            }
            while (mask) {
                unsigned long bit, p, ax, az;
                _BitScanForward(&bit, mask);
                mask &= mask - 1;
                p = prow[z + bit];
                ax = p & 0xffff; az = p >> 16;
                if (ax < X && az < Z) g_multi[(ax * Z + az) >> 5] |= 1u << ((ax * Z + az) & 31);
            }
        }
    }
    InterlockedExchangeAdd64((volatile LONG64 *)&g_tscPass0, (LONG64)(__rdtsc() - t0)); }
    /* pass 1: one-cell occupants go straight into the list (scan order = stock emit order, x outer, z inner);
     * occupants over several cells wait in g_pend keyed by their emit cell, merged in pass 2 */
    for (x = 0; x < X; x++) {
        const unsigned char *row = fr[x];
        const unsigned long *prow = pr[x];
        for (z = 0; z < Z; z += 16) {
            unsigned int mask;
            if (z + 16 <= Z) {
                __m128i v = _mm_loadu_si128((const __m128i *)(row + z));
                mask = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_and_si128(v, three), one));
            } else {
                unsigned long k;
                mask = 0;
                for (k = 0; z + k < Z; k++) if ((row[z + k] & 3) == 1) mask |= 1u << k;
            }
            while (mask) {
                unsigned long zz, me, ex, ez, p;
                unsigned char ef;
                unsigned long bit;
                void *occ;
                Rect4 r;
                int multi = 0;
                _BitScanForward(&bit, mask);
                mask &= mask - 1;
                zz = z + bit;
                occ = (void *)prow[zz];
                if (!occ) continue;
                me = x * Z + zz;               /* one cell: no cell points here -> rect = this cell (mph_fast(2) checks) */
                multi = (g_multi[me >> 5] >> (me & 31)) & 1;
                if (!multi) {
                    if (fm->n == fm->cap && !fm_reserve(fm, fm->n + 1)) goto out;
                    if (fm->n == g_idxCap) {
                        unsigned long nc = g_idxCap ? g_idxCap * 2 : 65536;
                        unsigned long *nb = (unsigned long *)HeapAlloc(GetProcessHeap(), 0, nc * sizeof(unsigned long));
                        if (!nb) goto out;
                        if (g_idx) { memcpy(nb, g_idx, g_idxCap * sizeof(unsigned long)); HeapFree(GetProcessHeap(), 0, g_idx); }
                        g_idx = nb; g_idxCap = nc;
                    }
                    g_idx[fm->n] = x * Z + zz;
                    fm->occ[fm->n++] = occ;
                    continue;
                }
                { unsigned __int64 t0 = __rdtsc();
                ((RectF)(*(void ***)occ)[0xd0 / 4])(occ, 0, &r);
                InterlockedExchangeAdd64((volatile LONG64 *)&g_tscBounds, (LONG64)(__rdtsc() - t0)); }
                if (r.x1 < 0 || (long)(X - 1) < r.x0 || r.z1 < 0 || (long)(Z - 1) < r.z0) continue;
                ex = (unsigned long)r.x1 < X - 1 ? (unsigned long)r.x1 : X - 1;
                ez = (unsigned long)r.z1 < Z - 1 ? (unsigned long)r.z1 : Z - 1;
                ef = fr[ex][ez];               /* stock emits only where its cell walk finds the occupant */
                if (!(ef & 1)) { InterlockedIncrement((volatile LONG *)&g_fastMiss); continue; }
                p = pr[ex][ez];
                if (ef & 2) p = pr[p & 0xffff][p >> 16];
                if ((void *)p != occ) { InterlockedIncrement((volatile LONG *)&g_fastMiss); continue; }
                if (g_npend == g_pendCap) {
                    unsigned long nc = g_pendCap ? g_pendCap * 2 : 16384;
                    Pend *nb = (Pend *)HeapAlloc(GetProcessHeap(), 0, nc * sizeof(Pend));
                    if (!nb) goto out;
                    if (g_pend) { memcpy(nb, g_pend, g_npend * sizeof(Pend)); HeapFree(GetProcessHeap(), 0, g_pend); }
                    g_pend = nb; g_pendCap = nc;
                }
                g_pend[g_npend].idx = ex * Z + ez;
                g_pend[g_npend].occ = occ;
                g_npend++;
            }
        }
    }
out:
    if (lock) ((U0F)(*(void ***)lock)[2])(lock, 0);
    { LARGE_INTEGER t; QueryPerformanceCounter(&t); InterlockedExchangeAdd((volatile LONG *)&g_tScan, (LONG)((unsigned long)((t.QuadPart - a.QuadPart) * 1000000 / f.QuadPart))); }
    /* pass 2: merge the two lists, both sorted by emit cell */
    np = 0;
    if (g_npend) {                             /* counting sort of the multi-cell list by emit cell, dedupe, merge */
        unsigned long w = 0, k, n1 = fm->n, *cnt;
        void **tmp;
        Pend *srt;
        InterlockedExchangeAdd((volatile LONG *)&g_nPendTot, (LONG)(g_npend));
        cnt = g_cnt = (unsigned long *)scratch(g_cnt, &g_cntCap, X + 1, sizeof(unsigned long));
        srt = g_srt = (Pend *)scratch(g_srt, &g_srtCap, g_npend, sizeof(Pend));
        tmp = g_tmp = (void **)scratch(g_tmp, &g_tmpCap, n1 + g_npend, sizeof(void *));
        if (cnt) memset(cnt, 0, (X + 1) * sizeof(unsigned long));
        if (cnt && srt && tmp && fm_reserve(fm, n1 + g_npend)) {
            for (k = 0; k < g_npend; k++) cnt[g_pend[k].idx / Z + 1]++;
            for (k = 1; k <= X; k++) cnt[k] += cnt[k - 1];
            for (k = 0; k < g_npend; k++) srt[cnt[g_pend[k].idx / Z]++] = g_pend[k];
            for (k = 1; k < g_npend; k++) {    /* rows are short: insertion sort by cell within a row */
                Pend v = srt[k];
                unsigned long j = k;
                while (j > 0 && srt[j - 1].idx > v.idx) { srt[j] = srt[j - 1]; j--; }
                srt[j] = v;
            }
            for (k = 0; k < g_npend; k++)      /* the same emit cell twice = the same occupant (stock emits it once) */
                if (!np || srt[np - 1].idx != srt[k].idx) srt[np++] = srt[k];
            {
                unsigned long j = 0, q = 0;
                while (j < n1 || q < np) {
                    if (q < np && (j >= n1 || srt[q].idx < g_idx[j])) tmp[w++] = srt[q++].occ;
                    else tmp[w++] = fm->occ[j++];
                }
            }
            memcpy(fm->occ, tmp, w * sizeof(void *));
            fm->n = w;
        }
    }
    na = fm->n;
    { LARGE_INTEGER t; QueryPerformanceCounter(&t); InterlockedExchangeAdd((volatile LONG *)&g_tCollect, (LONG)((unsigned long)((t.QuadPart - a.QuadPart) * 1000000 / f.QuadPart))); }
    fm_fuse(fm);
    InterlockedExchangeAdd((volatile LONG *)&g_fastOcc, (LONG)(fm->n));
    QueryPerformanceCounter(&b);
    InterlockedExchangeAdd((volatile LONG *)&g_fastUs, (LONG)((unsigned long)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart)));
}

/* Workers (mphash1024): the three managers' lists are built on two worker threads while the hashing thread runs the
 * layers that do not walk occupants; the layers that do (occupants, network, grid) run last and wait for their lists.
 * A worker only reads: the cell grids, the occupants' fields and their getters (GetBoundingRectInCellCoords vt+0xd0,
 * TypeInfo vt+0x54, the network test, the prototype getters vt+0x14 / +0x40 / +0x50), with the sim drained and the
 * clock held. A fault in a worker marks that manager failed and the hash takes the stock path for it. */
#define NWORK 2
typedef struct { HANDLE th, go, done; FastMgr *job[MAXMGR]; volatile LONG njob; ULONG64 cyc; } Worker;
static Worker g_wk[NWORK];
static int g_wkOk = -1;              /* -1 not started, 0 failed to start, 1 running */
static int g_par = 1;                /* mph_par(0) builds every list on the hashing thread */
static ULONG64 g_wkCyc;              /* worker cycles during the last hash */
static void fm_build(FastMgr *fm);
static void fm_run(FastMgr *fm) {
    __try {
        fm_build(fm);
        InterlockedExchange(&fm->state, FM_READY);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&fm->state, FM_FAILED);
    }
}
static DWORD WINAPI wk_main(LPVOID arg) {
    Worker *w = (Worker *)arg;
    for (;;) {
        LONG j, n;
        WaitForSingleObject(w->go, INFINITE);
        n = w->njob;
        for (j = 0; j < n; j++) fm_run(w->job[j]);
        SetEvent(w->done);
    }
    return 0;
}
static void wk_start(void) {
    int k;
    if (g_wkOk >= 0) return;
    g_wkOk = 1;
    for (k = 0; k < NWORK; k++) {
        g_wk[k].go = CreateEventA(NULL, FALSE, FALSE, NULL);
        g_wk[k].done = CreateEventA(NULL, TRUE, TRUE, NULL);      /* manual reset, starts set (= idle) */
        g_wk[k].th = g_wk[k].go && g_wk[k].done ? CreateThread(NULL, 256 * 1024, wk_main, &g_wk[k], 0, NULL) : NULL;
        if (!g_wk[k].th) { g_wkOk = 0; return; }
    }
}
static int fm_ensure(FastMgr *fm) {
    if (fm->state == FM_QUEUED) WaitForSingleObject(g_wk[fm->worker - 1].done, INFINITE);
    if (fm->state == FM_IDLE) fm_run(fm);
    return fm->state == FM_READY;
}
static void wk_wait_all(void) {
    int k;
    if (g_wkOk != 1) return;
    for (k = 0; k < NWORK; k++) WaitForSingleObject(g_wk[k].done, INFINITE);
}

/* Tests whose body is known: SIMGEOM 0x1000358e (vtable +0x29210) = TypeInfo vt+0x54 == 1, 0x1000c0fe (+0x29a94) == 5,
 * 0x100035a1 (+0x29224) = always. it->want: -1 call the test, 0 every occupant, else the type wanted. */
static void *__fastcall it_advance(FIter *it) {
    FastMgr *fm = it->fm;
    unsigned long i = it->idx, n = fm->n;
    if (it->want == -2) {                              /* network test, cached in fm_build */
        const unsigned char *t = fm->net;
        while (i < n && !t[i]) i++;
        it->idx = i;
        return it->cur = i < n ? fm->occ[i] : NULL;
    }
    if (it->want > 0) {
        unsigned char w = (unsigned char)it->want;
        fm_typ(fm);
        const unsigned char *t = fm->typ;
        while (i < n && t[i] != w) i++;
        it->idx = i;
        return it->cur = i < n ? fm->occ[i] : NULL;
    }
    for (; i < n; i++) {
        void *occ = fm->occ[i];
        if (i + PF < n) _mm_prefetch((const char *)fm->occ[i + PF] - 8, _MM_HINT_T0);
        if (!it->want || ((TestF)(*(void ***)it->test)[3])(it->test, 0, occ)) { it->idx = i; return it->cur = occ; }
    }
    it->idx = n;
    return it->cur = NULL;
}
static unsigned char __fastcall it_qi(FIter *it, void *e, unsigned long iid, void **out) { if (out) *out = NULL; return 0; }
static unsigned long __fastcall it_addref(FIter *it, void *e) { return ++it->refs; }
static unsigned char __fastcall it_shutdown(FIter *it, void *e) {
    if (it->test) { ((U0F)(*(void ***)it->test)[2])(it->test, 0); it->test = NULL; }
    it->cur = NULL;
    return 1;
}
static unsigned long __fastcall it_release(FIter *it, void *e) {
    if (it->refs > 0) it->refs--;
    if (it->refs == 0) { it_shutdown(it, 0); it->used = 0; return 0; }
    return it->refs;
}
static unsigned char __fastcall it_init(FIter *it, void *e, void *bounds, void *test) { return 0; }
static void *__fastcall it_reset(FIter *it, void *e) { it->idx = 0; return it_advance(it); }
static void *__fastcall it_current(FIter *it, void *e) { return it->cur; }
static void *__fastcall it_next(FIter *it, void *e) { if (it->idx < it->fm->n) it->idx++; return it_advance(it); }

static unsigned char __fastcall fm_getoccupants(unsigned char *mgr, void *edx, void **out, void *bounds, void *test) {
    int k;
    FastMgr *fm = NULL;
    for (k = 0; k < g_nfm; k++) if (g_fm[k].mgr == mgr) fm = &g_fm[k];
    if (fm && !bounds && GetCurrentThreadId() == g_fastTid && fm_ensure(fm)) {
        FIter *it = NULL;
        for (k = 0; k < 8; k++) if (!g_it[k].used) { it = &g_it[k]; break; }
        if (it) {
            it->vt = g_itvt; it->refs = 1; it->used = 1; it->fm = fm; it->idx = 0; it->cur = NULL;
            it->test = (void **)test;
            it->want = 0;
            if (test) {
                unsigned char *geom = (unsigned char *)GetModuleHandleA("SIMGEOM.DLL");
                void *tv = *(void **)test;
                ((U0F)(*(void ***)test)[1])(test, 0);
                it->want = -1;
                if (geom && tv == geom + 0x29210) it->want = 1;
                else if (geom && tv == geom + 0x29a94) it->want = 5;
                else if (geom && tv == geom + 0x29224) it->want = 0;
                else if (g_netTestVt && tv == g_netTestVt) it->want = -2;
            }
            it_reset(it, 0);
            *out = it;
            return 1;
        }
    }
    {
        void **vt = fm ? fm->origvt : *(void ***)mgr;
        return ((GetOccF)vt[0x74 / 4])(mgr, 0, out, bounds, test);
    }
}

static void fast_on(unsigned char *city) {
    HMODULE geom = GetModuleHandleA("SIMGEOM.DLL");
    void **want;
    int k;
    g_nfm = 0; g_fastUs = 0; g_fastOcc = 0; g_fastMiss = 0; g_swapped = 0; g_occDirect = 0; g_occGame = 0; g_netDirect = 0; g_netGame = 0; g_tScan = 0; g_tCollect = 0; g_tTyp = 0; g_nPendTot = 0; g_tscBounds = 0; g_tscPass0 = 0; memset(g_vtc, 0, sizeof(g_vtc));
    memset(g_pc, 0, sizeof(g_pc));
    if (!geom || !city) return;
    want = (void **)((unsigned char *)geom + MGR_VT_RVA);
    g_occSave = (unsigned char *)geom + 0x32ca;
    g_gridSave = (unsigned char *)geom + 0xbeec;
    {
        unsigned char *N = (unsigned char *)GetModuleHandleA("SIMNTWRK.DLL");
        void *nt = N ? *(void **)(N + 0x323d8) : NULL;
        g_netTestVt = (nt && *(unsigned char **)nt == N + 0x2c6d0) ? *(void **)nt : NULL;
        g_netSave = N ? N + 0x12dff : NULL;
    }
    g_itvt[0] = it_qi; g_itvt[1] = it_addref; g_itvt[2] = it_release; g_itvt[3] = it_init; g_itvt[4] = it_shutdown;
    g_itvt[5] = it_reset; g_itvt[6] = it_current; g_itvt[7] = it_next;
    memcpy(g_fakevt, want, 36 * sizeof(void *));               /* the class has 36 slots (0x90 bytes) */
    g_fakevt[0x74 / 4] = fm_getoccupants;
    g_fastTid = GetCurrentThreadId();                           /* fast iterator only for the hashing thread */
    for (k = 0; k < 3; k++) {
        unsigned char *m = *(unsigned char **)(city + 0x84 + 4 * k);
        int j, dup = 0;
        if (!m || *(void ***)m != want) continue;
        for (j = 0; j < g_nfm; j++) if (g_fm[j].mgr == m) dup = 1;
        if (dup) continue;
        g_fm[g_nfm].mgr = m; g_fm[g_nfm].origvt = want; g_fm[g_nfm].built = 0; g_fm[g_nfm].n = 0;
        g_fm[g_nfm].state = FM_IDLE; g_fm[g_nfm].worker = 0;
        g_nfm++;
    }
    g_wkCyc = 0;
    if (g_par && !g_dump[0]) {
        wk_start();
        if (g_wkOk == 1) {                    /* surface (the big one) on worker 1, the rest on worker 2 */
            for (k = 0; k < NWORK; k++) { g_wk[k].njob = 0; QueryThreadCycleTime(g_wk[k].th, &g_wk[k].cyc); }
            for (k = 0; k < g_nfm; k++) {
                int w = k == 0 ? 0 : 1;
                g_fm[k].worker = w + 1; g_fm[k].state = FM_QUEUED;
                g_wk[w].job[g_wk[w].njob++] = &g_fm[k];
            }
            for (k = 0; k < NWORK; k++) if (g_wk[k].njob) { ResetEvent(g_wk[k].done); SetEvent(g_wk[k].go); }
        }
    }
    for (k = 0; k < 8; k++) g_it[k].used = 0;
    for (k = 0; k < g_nfm; k++) InterlockedExchangePointer((void **)g_fm[k].mgr, g_fakevt);
    g_swapped = 1;
}
static void fast_off(void) {
    int k;
    if (!g_swapped) return;
    wk_wait_all();
    if (g_wkOk == 1) for (k = 0; k < NWORK; k++) { ULONG64 c = 0; QueryThreadCycleTime(g_wk[k].th, &c); g_wkCyc += c - g_wk[k].cyc; }
    for (k = 0; k < g_nfm; k++) InterlockedExchangePointer((void **)g_fm[k].mgr, g_fm[k].origvt);
    for (k = 0; k < 8; k++) if (g_it[k].used) { it_shutdown(&g_it[k], 0); g_it[k].used = 0; }  /* an iterator a Save kept */
    g_swapped = 0;
}

__declspec(dllexport) void __cdecl mph_fast(int mode) { g_fast = mode; }
__declspec(dllexport) void __cdecl mph_par(int on) { g_par = on; }

/* ------------------------------------------------------------------ occupant layer Save, direct (mphash1024)
 * Stock: SIMGEOM 0x100032ca (layer vtable 0x10029278, slot 0x28). Per type-1 occupant (TypeInfo vt+0x54 == 1, test
 * 0x1000358e) it resets a cISC3OccPersistInfo (ctor 0x1001dab3, reset 0x1001dde1), calls cISC3Occupant::Save
 * (vt+0x24) into it and writes it with 0x1001e226 into record e0faadc7:a0ab89f0:1; then record 20631788:a0ab89f0:0
 * gets the saved count and FUN_1001dd0f() = 1 [disasm 0x100033e8..0x10003506]. Records are opened through the game's
 * own frame code (cSLAutoSaveRecordVersionInfo: open 0x1001f57c, 7 args, ret 0x1c; stream 0x1001f6f6; close 0x1001f6b7;
 * abort 0x1001f705), so their 8-byte version header is the game's.
 *
 * Direct path, for the occupant classes whose Save is SIMGEOM 0x10012e32 -> 0x100242ff (293,712 + 28,704 of
 * 362,720 type-1 occupants on Europolis 1024): with the interface at occ, object at occ-8, prototype p = occ+4:
 *   fill 0x1001cd38: persist+0xc..+0x14 = *(p vt+0x14)() (12-byte key, setter 0x1001dd27), +0x18 = iface vt+0x88 =
 *   0x10012e3a = p vt+0x50 (0x1001dd3f), +4 = occ+0x10 whole (0x1001dd49 low 30 bits + 0x1001dda4 top 2), +8 low 12 bits
 *   = a | a<<6 with a = (BYTE)iface vt+0xd4 = 0x1001d15d = p vt+0x40, called twice (0x1001dd82), +8 bit 29 / 30 =
 *   occ+0xc bit 24 / 25 (0x1001ddbb); ext 0x100242ff: string block only if primary vt+0x38 != 0, point block only if
 *   vt+0x3c != 0 (both are SIMGEOM 0x100226f8 / 0x10024e4b = return 0 on the classes taken here), then +0x38 = obj+0x1c
 *   and +8 byte 3 |= 8 (0x1001df45). Reset leaves +8 = 0x100000.
 *   writer 0x1001e226 with those flags: u32 +4, u32 +8, u32 +0x18, key +0xc (12), u32 +0x38 = 28 bytes.
 * Anything else (other classes, other vtable slots) goes through the game's Save + writer as before. */
typedef unsigned char(__fastcall *OSaveF)(void *self, void *edx, void *a, void *b);
static __declspec(align(16)) unsigned char g_pers[0x100];
static int g_persInit;
typedef void *(__fastcall *P0F)(void *self, void *edx);
typedef unsigned char(__fastcall *FrameOpenF)(void *frame, void *edx, void *city, void *seg, unsigned long t, unsigned long g,
                                              unsigned long i, unsigned long ver, unsigned long flag);
typedef void(__fastcall *FrameF)(void *frame, void *edx);
typedef unsigned char(__fastcall *U32SetF)(void *self, void *edx, unsigned long v);

static Rec *pool_rec(void *p) {
    int k;
    for (k = 0; k < 16; k++) if ((void *)&g_pool[k] == p) return &g_pool[k];
    return NULL;
}
static PCache *proto_get(void *p) {
    PCache *c = &g_pc[((ULONG_PTR)p >> 4) & (PCACHE - 1)];
    if (c->p != p) {
        void **vt = *(void ***)p;
        const unsigned long *k = (const unsigned long *)((P0F)vt[0x14 / 4])(p, 0);
        c->key[0] = k[0]; c->key[1] = k[1]; c->key[2] = k[2];
        c->v50 = (unsigned long)((P0F)vt[0x50 / 4])(p, 0);
        c->a = (unsigned char)(ULONG_PTR)((P0F)vt[0x40 / 4])(p, 0);
        c->p = p;
    }
    return c;
}
/* ------------------------------------------------------------------ network layer Save, direct (mphash1024)
 * Stock: SIMNTWRK 0x10012dff (layer vtable 0x1002c7bc). Needs layer+0x3c / +0x40 / +0x44 (managers: surface, the two
 * underground levels) and the test object [0x100323d8]. For each manager, 0x10012fc3: GetOccupants(test), open record
 * 206c6e7c:2147c2dd:1/2/3 (frame 0x10026129 with city = layer+0x2c, version 4), per occupant reset the tile persist
 * (ctor 0x1000d361, reset 0x1000d3a1), Save vt+0x24(layer+0x2c, persist), if ok count++ and 0x1000d688 writes
 * persist+4, persist+8; abort the record when nothing was written; then record 206c6e7c:2147c2dd:0 = the three
 * counts and FUN_10024d62() = 1 [disasm 0x10012e3e..0x10012fc0, 0x10012fc3..0x100130c1].
 * Direct path for tiles whose Save is 0x1000ca2c (all four network classes on Europolis 1024): with T = occ+0x14,
 * L = occ+0x10, F = occ+0xc, the persist setters (vtable 0x1002bb40: +0x84 0x1000d5f5, +0x30 0x1000d4d2, +0x38
 * 0x1000d50b, +0x3c 0x1000d536) give persist+4 = L and persist+8 = T low 16 | (T bit 16 -> bit 27) |
 * (T bit 17 -> bit 16, (T >> 18) & 3 -> bits 17-18, (T >> 20) & 0xff -> bits 19-26) | ((F >> 25) & 1) << 28 |
 * ((F >> 24) & 1) << 29. */
static __declspec(align(16)) unsigned char g_npers[0x40];
static int g_npersInit;
static Rec *pool_rec(void *p);
static FastMgr *fm_of(void *mgr) {
    int k;
    for (k = 0; k < g_nfm; k++) if (g_fm[k].mgr == (unsigned char *)mgr) return &g_fm[k];
    return NULL;
}
static int net_tiles(unsigned char *N, unsigned char *layer, void *seg, FastMgr *fm, unsigned long idx, unsigned long *count) {
    __declspec(align(16)) unsigned char fr[0x40];
    void *city2 = *(void **)(layer + 0x2c), *stream, *direct = N + 0xca2c;
    Rec *rec;
    unsigned long i;
    int ok;
    *count = 0;
    memset(fr, 0, sizeof(fr));
    ((FrameOpenF)(N + 0x26129))(fr, 0, city2, seg, 0x206c6e7c, 0x2147c2dd, idx, 4, 0);
    ok = fr[0x10] != 0;
    stream = ((P0F)(N + 0x262a3))(fr, 0);
    if (ok) ok = stream != NULL;
    rec = pool_rec(stream);
    {
        const unsigned long *pp = fm->pay + fm->netpay0;
        for (i = 0; i < fm->n; i++) {
            unsigned char *occ;
            if (!fm->net[i]) continue;
            if (!ok) break;
            if (fm->kind[i] & KD_NET) {
                if (rec) {
                    if (rec->open) feed(rec, (const unsigned char *)pp, 8);
                    pp += 2;
                    (*count)++; g_netDirect++;
                    continue;
                }
                pp += 2;
            }
            occ = (unsigned char *)fm->occ[i];
            ((FrameF)(N + 0xd3a1))(g_npers, 0);
            if (((OSaveF)(*(void ***)occ)[0x24 / 4])(occ, 0, city2, g_npers)) {
                (*count)++; g_netGame++;
                ok = ((OSaveF)(N + 0xd688))(g_npers, 0, city2, stream) != 0;
            }
        }
    }
    if (!ok || !*count) ((FrameF)(N + 0x262b2))(fr, 0);
    ((FrameF)(N + 0x26264))(fr, 0);
    return ok;
}
static int net_layer_save(unsigned char *layer, void *city, void *seg) {
    unsigned char *N = (unsigned char *)GetModuleHandleA("SIMNTWRK.DLL");
    __declspec(align(16)) unsigned char fr[0x40];
    FastMgr *f1, *f2, *f3;
    unsigned long c1, c2, c3;
    void *stream;
    int ok;
    if (!N || !g_netTestVt) return -1;
    if (!*(void **)(layer + 0x3c) || !*(void **)(layer + 0x40) || !*(void **)(layer + 0x44) || !*(void **)(N + 0x323d8)) return -1;
    f1 = fm_of(*(void **)(layer + 0x3c)); f2 = fm_of(*(void **)(layer + 0x40)); f3 = fm_of(*(void **)(layer + 0x44));
    if (!f1 || !f2 || !f3 || !fm_ensure(f1) || !fm_ensure(f2) || !fm_ensure(f3)) return -1;
    if (!g_npersInit) { ((void(__fastcall *)(void *, void *, int))(N + 0xd361))(g_npers, 0, 1); g_npersInit = 1; }
    if (!net_tiles(N, layer, seg, f1, 1, &c1)) return 0;
    if (!net_tiles(N, layer, seg, f2, 2, &c2)) return 0;
    if (!net_tiles(N, layer, seg, f3, 3, &c3)) return 0;
    memset(fr, 0, sizeof(fr));
    ((FrameOpenF)(N + 0x26129))(fr, 0, city, seg, 0x206c6e7c, 0x2147c2dd, 0, 4, 0);
    ok = fr[0x10] != 0;
    stream = ((P0F)(N + 0x262a3))(fr, 0);
    if (ok) ok = stream != NULL;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, c1) != 0;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, c2) != 0;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, c3) != 0;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, 1) != 0;   /* FUN_10024d62() */
    if (!ok) ((FrameF)(N + 0x262b2))(fr, 0);
    ((FrameF)(N + 0x26264))(fr, 0);
    return ok;
}

/* returns -1 = not handled (caller runs the stock Save), else the stock Save's result */
static int occ_layer_save(unsigned char *layer, void *city, void *seg) {
    unsigned char *G = (unsigned char *)GetModuleHandleA("SIMGEOM.DLL");
    unsigned char *mgr;
    FastMgr *fm = NULL;
    __declspec(align(16)) unsigned char fr1[0x40], fr2[0x40];
    void *stream;
    Rec *rec;
    unsigned long i, count = 0;
    int k, ok;
    void *ret0a, *ret0b, *saveExt, *v88, *vd4;
    if (!G) return -1;
    mgr = *(unsigned char **)(layer + 0x14);
    for (k = 0; k < g_nfm; k++) if (g_fm[k].mgr == mgr) fm = &g_fm[k];
    if (!fm || !fm_ensure(fm)) return -1;
    fm_typ(fm);
    if (!g_persInit) { ((void(__fastcall *)(void *, void *, int))(G + 0x1dab3))(g_pers, 0, 1); g_persInit = 1; }
    ret0a = G + 0x226f8; ret0b = G + 0x24e4b; saveExt = G + 0x12e32; v88 = G + 0x12e3a; vd4 = G + 0x1d15d;
    memset(fr1, 0, sizeof(fr1)); memset(fr2, 0, sizeof(fr2));
    ((FrameOpenF)(G + 0x1f57c))(fr1, 0, city, seg, 0xe0faadc7, 0xa0ab89f0, 1, 2, 0);
    ok = fr1[0x10] != 0;
    stream = ok ? ((P0F)(G + 0x1f6f6))(fr1, 0) : NULL;
    ok = ok && stream;
    rec = pool_rec(stream);
    {
        const unsigned long *pp = fm->pay;
        for (i = 0; i < fm->n && ok; i++) {
            unsigned char *occ;
            if (i + PF < fm->n && !(fm->kind[i + PF] & KD_OCC) && fm->typ[i + PF] == 1) _mm_prefetch((const char *)fm->occ[i + PF] - 8, _MM_HINT_T0);
            if (fm->typ[i] != 1) continue;
            if ((fm->kind[i] & KD_OCC) && rec) {
                if (rec->open) feed(rec, (const unsigned char *)pp, 28);
                pp += 7;
                count++; g_occDirect++;
                continue;
            }
            if (fm->kind[i] & KD_OCC) pp += 7;
            occ = (unsigned char *)fm->occ[i];
            if (!*(void **)(occ + 4) && (*(void ***)occ)[0x24 / 4] == saveExt) continue;
            ((FrameF)(G + 0x1dde1))(g_pers, 0);
            if (((OSaveF)(*(void ***)occ)[0x24 / 4])(occ, 0, city, g_pers)) {
                ok = ((OSaveF)(G + 0x1e226))(g_pers, 0, city, stream) != 0;
                count++; g_occGame++;
            }
        }
    }
    if (!ok) { ((FrameF)(G + 0x1f705))(fr1, 0); ((FrameF)(G + 0x1f6b7))(fr1, 0); return 0; }
    ((FrameF)(G + 0x1f6b7))(fr1, 0);
    ((FrameOpenF)(G + 0x1f57c))(fr2, 0, city, seg, 0x20631788, 0xa0ab89f0, 0, 2, 0);
    ok = fr2[0x10] != 0;
    stream = ok ? ((P0F)(G + 0x1f6f6))(fr2, 0) : NULL;
    ok = ok && stream;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, count) != 0;
    if (ok) ok = ((U32SetF)(*(void ***)stream)[0x88 / 4])(stream, 0, 1) != 0;    /* FUN_1001dd0f() */
    if (!ok) ((FrameF)(G + 0x1f705))(fr2, 0);
    ((FrameF)(G + 0x1f6b7))(fr2, 0);
    return ok;
}

/* diagnostic (mphash1024): where the occupant layers' per-occupant time goes on the surface manager. Text in buf. */
typedef void(__fastcall *CtorF)(void *self, void *edx, int a);
typedef void(__fastcall *ResetF)(void *self, void *edx);
typedef unsigned char(__fastcall *TypeF)(void *self, void *edx);
typedef unsigned char(__fastcall *Flag1F)(void *self, void *edx, unsigned long f);
static double qms(LARGE_INTEGER a, LARGE_INTEGER f) { LARGE_INTEGER b; QueryPerformanceCounter(&b); return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)f.QuadPart; }
__declspec(dllexport) int __cdecl mph_probe(void *city, char *buf, int cap) {
    HMODULE geom = GetModuleHandleA("SIMGEOM.DLL"), net = GetModuleHandleA("SIMNTWRK.DLL");
    LARGE_INTEGER f, a;
    unsigned long hist[16] = {0}, k, n1 = 0, nnet = 0, okSave = 0, okNet = 0;
    double tb, tt, ts, tw, tnt, tns;
    static __declspec(align(16)) unsigned char pers[0x100], npers[0x40];
    FastMgr *fm;
    Rec *r;
    Key key = { 1, 2, 3 };
    int o = 0;
    if (!geom || !net || !city) return -1;
    setup();
    QueryPerformanceFrequency(&f);
    k = g_par; g_par = 0;
    fast_on((unsigned char *)city);
    g_par = (int)k;
    if (!g_nfm) { fast_off(); return -2; }
    fm = &g_fm[0];
    QueryPerformanceCounter(&a); fm_build(fm); tb = qms(a, f);
    QueryPerformanceCounter(&a);
    for (k = 0; k < fm->n; k++) { unsigned char t = ((TypeF)(*(void ***)fm->occ[k])[0x54 / 4])(fm->occ[k], 0); hist[t & 15]++; }
    tt = qms(a, f);
    ((CtorF)((unsigned char *)geom + 0x1dab3))(pers, 0, 1);
    QueryPerformanceCounter(&a);
    for (k = 0; k < fm->n; k++) {
        void *occ = fm->occ[k];
        if (((TypeF)(*(void ***)occ)[0x54 / 4])(occ, 0) != 1) continue;
        n1++;
        ((ResetF)((unsigned char *)geom + 0x1dde1))(pers, 0);
        okSave += ((OSaveF)(*(void ***)occ)[0x24 / 4])(occ, 0, city, pers) != 0;
    }
    ts = qms(a, f);
    r = newrec(&key);
    QueryPerformanceCounter(&a);
    for (k = 0; k < fm->n && r; k++) {
        void *occ = fm->occ[k];
        if (((TypeF)(*(void ***)occ)[0x54 / 4])(occ, 0) != 1) continue;
        ((ResetF)((unsigned char *)geom + 0x1dde1))(pers, 0);
        if (((OSaveF)(*(void ***)occ)[0x24 / 4])(occ, 0, city, pers))
            ((OSaveF)((unsigned char *)geom + 0x1e226))(pers, 0, city, r);
    }
    tw = qms(a, f) - ts;
    if (r) { r->open = 0; r->refs = 0; }
    QueryPerformanceCounter(&a);
    for (k = 0; k < fm->n; k++) nnet += ((Flag1F)(*(void ***)fm->occ[k])[0x3c / 4])(fm->occ[k], 0, 0x800) != 0;
    tnt = qms(a, f);
    ((CtorF)((unsigned char *)net + 0xd361))(npers, 0, 1);
    QueryPerformanceCounter(&a);
    for (k = 0; k < fm->n; k++) {
        void *occ = fm->occ[k];
        if (!((Flag1F)(*(void ***)occ)[0x3c / 4])(occ, 0, 0x800)) continue;
        ((ResetF)((unsigned char *)net + 0xd3a1))(npers, 0);
        okNet += ((OSaveF)(*(void ***)occ)[0x24 / 4])(occ, 0, city, npers) != 0;
    }
    tns = qms(a, f);
    {   /* vtable histogram per manager and type */
        int m;
        for (m = 0; m < g_nfm; m++) {
            void *vts[32]; unsigned long cnt[32], tv[32]; int nv = 0, j;
            FastMgr *q = &g_fm[m];
            if (!q->built) fm_build(q);
            for (k = 0; k < q->n; k++) {
                void *vt = *(void **)q->occ[k];
                for (j = 0; j < nv; j++) if (vts[j] == vt) break;
                if (j == nv) { if (nv == 32) continue; vts[nv] = vt; cnt[nv] = 0; tv[nv] = ((TypeF)(*(void ***)q->occ[k])[0x54 / 4])(q->occ[k], 0); nv++; }
                cnt[j]++;
            }
            o += _snprintf(buf + o, cap - o, "[mgr%d n %lu:", m, q->n);
            for (j = 0; j < nv; j++) {
                HMODULE hm = NULL; char nm[MAX_PATH] = "?", *bn;
                GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)vts[j], &hm);
                if (hm) GetModuleFileNameA(hm, nm, sizeof(nm));
                bn = strrchr(nm, 92); bn = bn ? bn + 1 : nm;
                o += _snprintf(buf + o, cap - o, " %s+%lx t%lu=%lu", bn, (unsigned long)((unsigned char *)vts[j] - (unsigned char *)hm), tv[j], cnt[j]);
            }
            o += _snprintf(buf + o, cap - o, "] ");
        }
    }
    fast_off();
    o += _snprintf(buf + o, cap - o, "surface occ %lu build %.2f ms; type pass %.2f ms; types:", fm->n, tb, tt);
    for (k = 0; k < 16; k++) if (hist[k]) o += _snprintf(buf + o, cap - o, " %lu=%lu", k, hist[k]);
    o += _snprintf(buf + o, cap - o, "; type1 %lu Save %.2f ms (ok %lu), writer %.2f ms, %lu B; net test %.2f ms n %lu, net Save %.2f ms ok %lu",
                   n1, ts, okSave, tw, r ? r->len : 0, tnt, nnet, tns, okNet);
    return o;
}

typedef unsigned char(__fastcall *SaveF)(void *self, void *edx, void *city, void *seg);
typedef unsigned char(__fastcall *GlobF)(void *self, void *edx, void *seg);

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
static int mph_hash1(void *city, void *globals1, void *globals2, MphOut *out) {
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
    {
    int pass, defer = g_swapped && g_wkOk == 1 && !g_dump[0];
    /* with list workers running: pass 0 = layers that do not walk occupants, pass 1 = occupants, network, grid
     * (their lists are being built meanwhile); the records are put back in layer order below */
    for (pass = defer ? 0 : 1; pass < 2; pass++)
    for (p = lb, k = 0; p < le; p++, k++) {
        void *layer = *p;
        if (!layer) continue;
        if (defer) {
            void *sv = (*(void ***)layer)[0x28 / 4];
            int walks = sv == g_occSave || sv == g_netSave || sv == g_gridSave;
            if (walks != pass) continue;
        }
        g_curLayer = k;
        r0 = g_nrec;
        QueryPerformanceCounter(&tl);
        {
            void *sv = (*(void ***)layer)[0x28 / 4];
            int done = -1;
            if (g_swapped && sv == g_occSave) done = occ_layer_save((unsigned char *)layer, city, &g_seg);
            else if (g_swapped && sv == g_netSave) done = net_layer_save((unsigned char *)layer, city, &g_seg);
            if (done < 0) ((SaveF)sv)(layer, 0, city, &g_seg);
        }
        if (r0 < g_nrec && r0 < MAXREC) g_recs[r0].us = us_since(tl, f);
    }
    if (defer) {                               /* stable insertion sort by layer (globals first): stock record order */
        int a, b2, m = g_nrec < MAXREC ? g_nrec : MAXREC;
        for (a = 1; a < m; a++) {
            MphRec v = g_recs[a];
            long kv = v.layer == 0xffffffff ? -1 : (long)v.layer;
            for (b2 = a; b2 > 0; b2--) {
                long kb = g_recs[b2 - 1].layer == 0xffffffff ? -1 : (long)g_recs[b2 - 1].layer;
                if (kb <= kv) break;
                g_recs[b2] = g_recs[b2 - 1];
            }
            g_recs[b2] = v;
        }
    }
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

static int mph_hash_fast(void *city, void *globals1, void *globals2, MphOut *out) {
    int r;
    fast_on((unsigned char *)city);
    __try {
        r = mph_hash1(city, globals1, globals2, out);
    } __finally {
        fast_off();
    }
    if (out) { out->fast_us = g_fastUs; out->fast_occ = g_fastOcc; out->wk_cpu_us = (unsigned long)((double)g_wkCyc / g_tsc_per_us); }
    return r;
}

/* city = cISC3City*; globals1 / globals2 = SIMCITY 0x100077c7 / 0x10007963 (thiscall (city, seg)), or NULL.
 * mph_fast(0): every layer's own Save as before. 1 (default): the same Saves with the fast occupant iterator.
 * 2: both, slow first, and out->fast_diff = records whose size or crc differ (0 = byte-identical records). */
__declspec(dllexport) int __cdecl mph_hash(void *city, void *globals1, void *globals2, MphOut *out) {
    static MphRec slow[MAXREC];
    int r, ns, k;
    MphOut so;
    if (g_fast == 0) { r = mph_hash1(city, globals1, globals2, out); if (out) { out->fast_us = 0; out->fast_occ = 0; out->fast_diff = 0; out->slow_cpu_us = 0; out->wk_cpu_us = 0; } return r; }
    if (g_fast == 1) { r = mph_hash_fast(city, globals1, globals2, out); if (out) { out->fast_diff = 0; out->slow_cpu_us = 0; } return r; }
    memset(&so, 0, sizeof(so));
    mph_hash1(city, globals1, globals2, &so);
    ns = g_nrec < MAXREC ? g_nrec : MAXREC;
    memcpy(slow, g_recs, ns * sizeof(MphRec));
    r = mph_hash_fast(city, globals1, globals2, out);
    if (out) {
        unsigned long d = 0;
        int nf = g_nrec < MAXREC ? g_nrec : MAXREC;
        if (nf != ns) d = 0x10000u | (unsigned long)(nf > ns ? nf - ns : ns - nf);
        for (k = 0; k < nf && k < ns; k++)
            if (slow[k].t != g_recs[k].t || slow[k].g != g_recs[k].g || slow[k].i != g_recs[k].i ||
                slow[k].size != g_recs[k].size || slow[k].crc != g_recs[k].crc || slow[k].fnv != g_recs[k].fnv) d++;
        if (so.lo != out->lo || so.hi != out->hi) d |= 0x80000000u;
        out->fast_diff = d;
        out->slow_cpu_us = so.cpu_us;
    }
    return r;
}

/* poke test (mphash1024): does the hash see one changed byte in each of the three layers the fast path reads directly?
 * Call it where nothing else runs (game thread, clock held, sim drained: mphash.js runs it right before the stop save).
 * For each target: hash, flip one byte, hash with the fast path AND the stock path, restore, hash again. Text in buf. */
static int poke_cmp(MphRec *a, int na, MphRec *b, int nb, char *buf, int cap) {
    int k, o = 0, d = 0;
    for (k = 0; k < na && k < nb; k++)
        if (a[k].crc != b[k].crc || a[k].fnv != b[k].fnv || a[k].size != b[k].size) {
            if (d < 4) o += _snprintf(buf + o, cap - o, " %08lx:%08lx:%lx", b[k].t, b[k].g, b[k].i);
            d++;
        }
    if (na != nb) o += _snprintf(buf + o, cap - o, " (records %d vs %d)", na, nb);
    if (!d && na == nb) o += _snprintf(buf + o, cap - o, " none");
    return o;
}
__declspec(dllexport) int __cdecl mph_poketest(void *city, void *g1, void *g2, char *buf, int cap) {
    static MphRec r0[MAXREC], r1[MAXREC];
    MphOut o0, o1, o2, os;
    int n0, n1, o = 0, t, mode = g_fast, k;
    unsigned char *G = (unsigned char *)GetModuleHandleA("SIMGEOM.DLL");
    memset(&o0, 0, sizeof(o0));
    g_fast = 1;
    mph_hash(city, g1, g2, &o0);
    n0 = mph_records(r0, MAXREC);
    {   /* what the grid layer (Save SIMGEOM 0x1000beec) walks: its +0x20 manager, and how many type-5 occupants */
        void **lb = *(void ***)((char *)city + 0x94), **le = *(void ***)((char *)city + 0x98), **pp;
        for (pp = lb; pp < le; pp++) if (*pp && (*(void ***)*pp)[0x28 / 4] == (void *)(G + 0xbeec)) {
            unsigned char *gm = *(unsigned char **)((unsigned char *)*pp + 0x20);
            unsigned long c5 = 0, i;
            int which = -1;
            for (k = 0; k < g_nfm; k++) if (g_fm[k].mgr == gm) which = k;
            if (which >= 0) for (i = 0; i < g_fm[which].n; i++) c5 += g_fm[which].typ[i] == 5;
            o += _snprintf(buf + o, cap - o, "grid layer manager = city manager %d, type-5 occupants %lu. ", which, c5);
        }
    }
    for (t = 0; t < 3; t++) {
        FastMgr *fm = g_nfm ? &g_fm[0] : NULL;
        unsigned long i;
        unsigned char *occ = NULL, *at = NULL, old;
        const char *what = t == 0 ? "occupant (direct, +0x14 bit 0)" : t == 1 ? "network tile (direct, +0x14 bit 0)" : "type-5 occupant (+0x10 bit 0)";
        if (!fm) break;
        for (i = 0; i < fm->n && !occ; i++) {
            if (t == 0 && (fm->kind[i] & KD_OCC)) { occ = (unsigned char *)fm->occ[i]; at = occ + 0x14; }
            if (t == 1 && (fm->kind[i] & KD_NET)) { occ = (unsigned char *)fm->occ[i]; at = occ + 0x14; }
            if (t == 2 && fm->typ[i] == 5) { occ = (unsigned char *)fm->occ[i]; at = occ + 0x10; }
        }
        o += _snprintf(buf + o, cap - o, "[%s", what);
        if (!occ) { o += _snprintf(buf + o, cap - o, ": none in the surface list] "); continue; }
        old = *at;
        *at ^= 1;
        memset(&o1, 0, sizeof(o1)); memset(&os, 0, sizeof(os));
        g_fast = 1; mph_hash(city, g1, g2, &o1); n1 = mph_records(r1, MAXREC);
        o += _snprintf(buf + o, cap - o, ": fast %s, records", (o1.lo != o0.lo || o1.hi != o0.hi) ? "DIFFERS" : "same");
        o += poke_cmp(r0, n0, r1, n1, buf + o, cap - o);
        g_fast = 0; mph_hash(city, g1, g2, &os); n1 = mph_records(r1, MAXREC);
        o += _snprintf(buf + o, cap - o, "; stock %s, fast = stock %s, records", (os.lo != o0.lo || os.hi != o0.hi) ? "DIFFERS" : "same",
                       (os.lo == o1.lo && os.hi == o1.hi) ? "yes" : "NO");
        o += poke_cmp(r0, n0, r1, n1, buf + o, cap - o);
        *at = old;
        memset(&o2, 0, sizeof(o2));
        g_fast = 1; mph_hash(city, g1, g2, &o2);
        o += _snprintf(buf + o, cap - o, "; restored = before %s] ", (o2.lo == o0.lo && o2.hi == o0.hi) ? "yes" : "NO");
    }
    g_fast = mode;
    return o;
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
