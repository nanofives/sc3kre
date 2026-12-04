/* sc3mp_reload.c - sc3mp.dll part "reload" (stream mpreload, round 2026-12-03 phase 5, verify/mpreload/RESULTS.md).
 *
 *  FAULTDIAG  a fault inside the game's own Load / Save command (sc3mp_session.c game_cmd) logs where every thread was:
 *             the faulting thread's registers, the object in esi / ecx, and the return addresses found on its stack;
 *             then every other thread of the process (suspended one at a time just long enough to copy its context and
 *             the top of its stack, formatted after it runs again). Only runs on a fault. SC3MP_FAULTDIAG=0 turns it off.
 */
#include "sc3mp_int.h"
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#pragma intrinsic(_AddressOfReturnAddress)
#pragma comment(lib, "winmm.lib")

#define FD_STACK   2048          /* bytes of stack copied per thread */
#define FD_THREADS 64
typedef struct { DWORD tid, start; CONTEXT c; DWORD n; DWORD stk[FD_STACK / 4]; int ok; } FD_THR;
static FD_THR g_fd[FD_THREADS];
static int g_fd_n;
static volatile LONG g_fd_busy;

typedef LONG (WINAPI *NTQIT)(HANDLE, int, PVOID, ULONG, PULONG);
static void rp_fault_obj(DWORD o);
void reload_probe(const char *when);
void reload_rciref_dump(const char *when);
void reload_filewatch(void);
void reload_uaf_check(const char *when);
void reload_rulevec_test(const char *when);

static int fd_enabled(void) {
    char v[8];
    static int cached = -1;
    if (cached < 0) cached = !(GetEnvironmentVariableA("SC3MP_FAULTDIAG", v, sizeof(v)) && v[0] == '0');
    return cached;
}
/* "MODULE+0xOFF" for an address inside a loaded image, else 0 */
static int fd_name(DWORD a, char *out, int n) {
    HMODULE h = NULL;
    char path[MAX_PATH], *s;
    out[0] = 0;
    if (a < 0x10000) return 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &h) || !h)
        return 0;
    if (!GetModuleFileNameA(h, path, sizeof(path))) return 0;
    s = strrchr(path, '\\');
    _snprintf(out, n, "%s+0x%lX", s ? s + 1 : path, a - (DWORD)h);
    out[n - 1] = 0;
    return 1;
}
/* a stack dword that is a return address: inside an executable image section and preceded by a call */
static int fd_is_ret(DWORD v) {
    MEMORY_BASIC_INFORMATION mbi;
    BYTE *p = (BYTE *)v;
    if (v < 0x10000 || !VirtualQuery(p, &mbi, sizeof(mbi)) || mbi.Type != MEM_IMAGE) return 0;
    if (!(mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return 0;
    if ((DWORD)p - (DWORD)mbi.BaseAddress < 7) return 0;
    __try {
        if (p[-5] == 0xE8) return 1;                             /* call rel32 */
        if (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10) return 1;   /* call r / call [r] */
        if (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10) return 1;   /* call [r+d8] */
        if (p[-6] == 0xFF && (p[-5] & 0x38) == 0x10) return 1;   /* call [r+d32] / call [abs] */
        if (p[-7] == 0xFF && (p[-6] & 0x38) == 0x10) return 1;   /* call [r+r*s+d32] */
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    return 0;
}
static void fd_stack_line(const char *who, const DWORD *stk, DWORD n, DWORD esp) {
    char line[1400], nm[96];
    int l = 0, k = 0;
    DWORD i;
    l = _snprintf(line, sizeof(line), "FAULTDIAG> %s stack (esp 0x%08lX):", who, esp);
    for (i = 0; i < n && k < 28 && l < (int)sizeof(line) - 100; i++) {
        if (!fd_is_ret(stk[i]) || !fd_name(stk[i], nm, sizeof(nm))) continue;
        l += _snprintf(line + l, sizeof(line) - l, " [+%lX]%s", i * 4, nm);
        k++;
    }
    line[sizeof(line) - 1] = 0;
    mp_log("%s", line);
}
static void fd_obj(const char *what, DWORD o) {
    char line[700], nm[96];
    int l, i;
    DWORD w[28];
    __try { memcpy(w, (void *)o, sizeof(w)); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("FAULTDIAG> %s 0x%08lX unreadable", what, o); return; }
    nm[0] = 0;
    fd_name(w[0], nm, sizeof(nm));
    l = _snprintf(line, sizeof(line), "FAULTDIAG> %s 0x%08lX vt %s:", what, o, nm[0] ? nm : "-");
    for (i = 0; i < 28 && l < (int)sizeof(line) - 12; i++) l += _snprintf(line + l, sizeof(line) - l, "%s%08lX", i % 4 ? " " : " | ", w[i]);
    line[sizeof(line) - 1] = 0;
    mp_log("%s", line);
}

/* called from an exception filter on the faulting thread (game_cmd), before the handler runs */
void reload_fault_diag(EXCEPTION_POINTERS *ep) {
    HANDLE snap;
    THREADENTRY32 te;
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId(), n;
    NTQIT qit = (NTQIT)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
    CONTEXT *c = ep->ContextRecord;
    char nm[96], nm2[96];
    int t;
    if (!fd_enabled() || InterlockedExchange(&g_fd_busy, 1)) return;
    /* 1. copy every other thread while it is suspended (no logging, no heap while one is stopped) */
    g_fd_n = 0;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    te.dwSize = sizeof(te);
    if (snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te)) {
        do {
            HANDLE h;
            FD_THR *f;
            SIZE_T got = 0;
            if (te.th32OwnerProcessID != pid || te.th32ThreadID == me || g_fd_n >= FD_THREADS) continue;
            h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
            if (!h) continue;
            f = &g_fd[g_fd_n++];
            memset(f, 0, sizeof(*f));
            f->tid = te.th32ThreadID;
            if (qit) qit(h, 9 /* ThreadQuerySetWin32StartAddress */, &f->start, sizeof(f->start), NULL);
            if (SuspendThread(h) != (DWORD)-1) {
                f->c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
                if (GetThreadContext(h, &f->c)) {
                    f->ok = 1;
                    if (ReadProcessMemory(GetCurrentProcess(), (void *)f->c.Esp, f->stk, FD_STACK, &got) || got) f->n = (DWORD)got / 4;
                    else {   /* the top of the stack is near its end: copy what is mapped */
                        MEMORY_BASIC_INFORMATION mbi;
                        if (VirtualQuery((void *)f->c.Esp, &mbi, sizeof(mbi))) {
                            SIZE_T room = (DWORD)mbi.BaseAddress + mbi.RegionSize - f->c.Esp;
                            if (room > FD_STACK) room = FD_STACK;
                            if (ReadProcessMemory(GetCurrentProcess(), (void *)f->c.Esp, f->stk, room, &got)) f->n = (DWORD)got / 4;
                        }
                    }
                }
                ResumeThread(h);
            }
            CloseHandle(h);
        } while (Thread32Next(snap, &te));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    /* 2. the faulting thread */
    fd_name(c->Eip, nm, sizeof(nm));
    mp_log("FAULTDIAG> fault 0x%08lX at %s, thread %lu: eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX",
           ep->ExceptionRecord->ExceptionCode, nm[0] ? nm : "?", me, c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    fd_obj("esi", c->Esi);
    rp_fault_obj(c->Esi);
    if (c->Ecx != c->Esi) fd_obj("ecx", c->Ecx);
    {   DWORD stk[FD_STACK / 4];
        SIZE_T got = 0;
        n = 0;
        if (ReadProcessMemory(GetCurrentProcess(), (void *)c->Esp, stk, sizeof(stk), &got) || got) n = (DWORD)got / 4;
        fd_stack_line("faulting thread", stk, n, c->Esp);
    }
    /* 3. the others */
    for (t = 0; t < g_fd_n; t++) {
        FD_THR *f = &g_fd[t];
        char who[160];
        fd_name(f->start, nm2, sizeof(nm2));
        if (!f->ok) { mp_log("FAULTDIAG> thread %lu (start %s): context not read", f->tid, nm2[0] ? nm2 : "?"); continue; }
        fd_name(f->c.Eip, nm, sizeof(nm));
        _snprintf(who, sizeof(who), "thread %lu (start %s) eip %s esi %08lX ecx %08lX", f->tid, nm2[0] ? nm2 : "?",
                  nm[0] ? nm : "?", f->c.Esi, f->c.Ecx);
        who[sizeof(who) - 1] = 0;
        fd_stack_line(who, f->stk, f->n, f->c.Esp);
    }
    reload_probe("at the fault");
    InterlockedExchange(&g_fd_busy, 0);
}

/* ------------------------------------------------------------------ RELOADPROBE (tests, default on, cheap)
 * The fault this stream chases: SIMRCI 0x1002c99d (the Shutdown of the zone developer class 0x82d2d72b, vtable
 * 0x1004ce20, made by factory 0x10036878) pops a vector at +0x10 / +0x14 whose end was 0 while its begin was not. The
 * zone layer keeps every developer at iface + 0x18c + 8 * slot (register 0x10032694, unregister 0x100326d6, get
 * 0x1003270a, a borrowed pointer). reload_probe(when) logs each registered developer: pointer, vtable, the dwords at
 * +4 / +8 (cRZUnknown sub-object: vtable, count), the init byte +0x0c and the vector +0x10 / +0x14 / +0x18, and whether
 * its heap block is allocated. SC3MP_RELOADPROBE=0 turns it off. */
static BYTE *rp_city(void) {
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL), *app, *city;
    HMODULE simcity = GetModuleHandleA("SIMCITY.DLL");
    if (!simcity) return NULL;
    __try {
        app = *(BYTE **)(exe + 0xfa86c);
        if (!app) return NULL;
        city = *(BYTE **)(app + 0x48);
        if (!city || *(DWORD *)city != (DWORD)simcity + 0x13260) return NULL;
        return city;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
/* the zone layer's developer interface (SIMRCI vtable 0x1004d1e0) from city vt+0x14c (borrowed, no Release) */
static BYTE *rp_zone_iface(BYTE *city) {
    BYTE *rci = (BYTE *)GetModuleHandleA("SIMRCI.DLL"), *zl = NULL;
    typedef BYTE *(__fastcall *GETL)(void *, void *);
    if (!rci || !city) return NULL;
    __try {
        zl = ((GETL)(*(DWORD **)city)[0x14c / 4])(city, NULL);
        if (!zl) return NULL;
        if (*(DWORD *)zl == (DWORD)rci + 0x4d274) zl += 0x10;
        if (*(DWORD *)zl != (DWORD)rci + 0x4d1e0) return NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
    return zl;
}
/* 1 busy, 0 free, -1 not found in any heap (HeapWalk over every process heap) */
static int rp_heap_state(DWORD a, DWORD *blk, DWORD *sz) {
    HANDLE hs[64];
    DWORD n = GetProcessHeaps(64, hs), i;
    for (i = 0; i < n && i < 64; i++) {
        PROCESS_HEAP_ENTRY e;
        int st = -1;
        if (!HeapLock(hs[i])) continue;
        e.lpData = NULL;
        while (HeapWalk(hs[i], &e)) {
            DWORD b = (DWORD)e.lpData;
            if (e.wFlags & PROCESS_HEAP_REGION) continue;
            if (a >= b && a < b + e.cbData) { *blk = b; *sz = e.cbData; st = (e.wFlags & PROCESS_HEAP_ENTRY_BUSY) ? 1 : 0; break; }
        }
        HeapUnlock(hs[i]);
        if (st >= 0) return st;
    }
    return -1;
}
/* 0 off, 1 (default) only developers that look wrong + one summary line, 2 every developer */
static int rp_enabled(void) {
    char v[8];
    static int cached = -1;
    if (cached < 0) cached = GetEnvironmentVariableA("SC3MP_RELOADPROBE", v, sizeof(v)) ? atoi(v) : 1;
    return cached;
}
/* a developer that looks wrong: (the two classes with a rule vector, SIMRCI vtables 0x1004ce20 / 0x1004b234) a
 * vector that the Shutdown pop loop would fault on. (HeapWalk lists an LFH subsegment as one entry, so the heap state in
 * the full dump says "busy" for any address inside a live subsegment: a hint, not a per-block answer.) */
static int rp_dev_bad(DWORD p) {
    BYTE *rci = (BYTE *)GetModuleHandleA("SIMRCI.DLL");
    DWORD vt, b, e, c;
    __try {
        vt = *(DWORD *)p - (DWORD)rci;
        if (vt != 0x4ce20 && vt != 0x4b234) return 0;
        b = *(DWORD *)(p + 0x10); e = *(DWORD *)(p + 0x14); c = *(DWORD *)(p + 0x18);
        if (b == e) return 0;
        return !(b && e > b && !((e - b) & 3) && e - b <= 0x400 && c >= e);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 1; }
}
static void rp_dev_line(const char *when, int slot, DWORD p) {
    char nm[96];
    DWORD w[8], blk = 0, sz = 0;
    int hs;
    __try { memcpy(w, (void *)p, sizeof(w)); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("RELOAD> %s dev %d 0x%08lX unreadable", when, slot, p); return; }
    fd_name(w[0], nm, sizeof(nm));
    hs = rp_heap_state(p, &blk, &sz);
    mp_log("RELOAD> %s dev %2d 0x%08lX vt %s +4 %08lX +8 %ld +c %02X vec %08lX %08lX %08lX heap %s%s",
           when, slot, p, nm[0] ? nm : "?", w[1], (long)w[2], (BYTE)w[3], w[4], w[5], w[6],
           hs == 1 ? "busy" : hs == 0 ? "FREE" : "not found", (hs >= 0 && blk != p) ? " (inside a block)" : "");
}
void reload_probe(const char *when) {
    BYTE *zi;
    int s, n = 0, bad = 0;
    reload_filewatch();
    reload_uaf_check(when);
    if (!rp_enabled()) return;
    zi = rp_zone_iface(rp_city());
    if (!zi) { mp_log("RELOAD> %s: no zone layer", when); return; }
    for (s = 0; s < 18; s++) {   /* SC3ZoneLayer.ini developers: 1-3, 5-7, 9-11, 14, 15, 17 */
        DWORD p = 0;
        __try { p = *(DWORD *)(zi + 0x18c + 8 * s); } __except (EXCEPTION_EXECUTE_HANDLER) { p = 0; }
        if (!p) continue;
        n++;
        if (rp_enabled() >= 2) rp_dev_line(when, s, p);
        else if (rp_dev_bad(p)) { bad++; rp_dev_line(when, s, p); }
    }
    mp_log("RELOAD> %s: %d zone developer(s), %d look%s wrong%s", when, n, bad, bad == 1 ? "s" : "", bad ? " ###" : "");
    reload_rciref_dump(when);
    reload_rulevec_test(when);
}
/* at a fault: the object in esi, is its block allocated */
static void rp_fault_obj(DWORD o) {
    DWORD blk = 0, sz = 0;
    int hs = rp_heap_state(o, &blk, &sz);
    mp_log("FAULTDIAG> esi 0x%08lX heap block %s, block 0x%08lX size %lu", o, hs == 1 ? "busy" : hs == 0 ? "FREE" : "not found", blk, sz);
}

/* ------------------------------------------------------------------ RCIREF (census, tests: SC3MP_RCIREF=1)
 * SIMRCI's own cRZUnknown copy: AddRef 0x10036f33 (`call stats / inc [esi+4]`), Release 0x10036f13 (vt+0xc, then the
 * deleting destructor vt+0 when it returned 0), the decrement 0x10036f43 (`if [esi+4] > 0: call stats / dec [esi+4]`).
 * Plain inc / dec, no lock prefix. A zone developer (count 1 = the zone layer's reference, probe above) whose count is
 * touched from two threads at once can lose an update; one short = destroyed while still registered, then the zone
 * layer's Release at the next load destroys it again (Release with count 0 still runs the destructor).
 * With SC3MP_RCIREF=1 the three bodies jump to equivalents here (InterlockedIncrement / a compare-exchange decrement,
 * the same stats calls), and every AddRef / Release of a zone developer (cRZUnknown vtable of the 6 developer classes)
 * is counted per (class, thread, caller). reload_probe logs the table. */
#define RR_N 4096
typedef struct { volatile LONG used; DWORD vt, tid, caller; volatile LONG add, rel; } RR_E;
static RR_E g_rr[RR_N];
static BYTE *g_rr_rci;
static int g_rr_mode;                     /* 0 off, 1 census + atomic */
static volatile LONG g_rr_window;         /* 1 while a reload runs: every SIMRCI object is counted, not only developers */
static DWORD g_rr_game_tid;
static const DWORD k_rr_dev_vt[] = { 0x4cd24, 0x4c2e0, 0x4c514, 0x4b25c, 0x4ce48, 0x4c554 };
typedef void (__cdecl *RR_STATS)(void);

static int rr_is_dev(BYTE *self) {
    DWORD vt;
    int i;
    __try { vt = *(DWORD *)self - (DWORD)g_rr_rci; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    for (i = 0; i < (int)(sizeof(k_rr_dev_vt) / sizeof(k_rr_dev_vt[0])); i++) if (k_rr_dev_vt[i] == vt) return 1;
    return 0;
}
static int rr_is_dev_vt(DWORD vt) {
    int i;
    for (i = 0; i < (int)(sizeof(k_rr_dev_vt) / sizeof(k_rr_dev_vt[0])); i++) if (k_rr_dev_vt[i] == vt) return 1;
    return 0;
}
static void rr_note(BYTE *self, DWORD caller, int rel) {
    DWORD vt = *(DWORD *)self - (DWORD)g_rr_rci, tid = GetCurrentThreadId();
    DWORD h = ((vt * 2654435761u) ^ (tid * 40503u) ^ (caller * 2246822519u)) % RR_N;
    int i;
    for (i = 0; i < RR_N; i++, h = (h + 1) % RR_N) {
        RR_E *e = &g_rr[h];
        if (!e->used && InterlockedCompareExchange(&e->used, 1, 0) == 0) {
            e->vt = vt; e->tid = tid; e->caller = caller;
            InterlockedExchange(&e->used, 2);
        }
        while (e->used == 1) YieldProcessor();
        if (e->vt == vt && e->tid == tid && e->caller == caller) {
            InterlockedIncrement(rel ? &e->rel : &e->add);
            return;
        }
    }
}
static LONG __fastcall rr_addref(BYTE *self) {
    LONG n = InterlockedIncrement((volatile LONG *)(self + 4));
    ((RR_STATS)(g_rr_rci + 0x36307))();
    if (g_rr_mode == 2 || rr_is_dev(self) || (g_rr_window && GetCurrentThreadId() != g_rr_game_tid)) rr_note(self, (DWORD)_ReturnAddress(), 0);
    return n;
}
static LONG __fastcall rr_dec(BYTE *self) {
    volatile LONG *c = (volatile LONG *)(self + 4);
    LONG v;
    for (;;) {
        v = *c;
        if ((DWORD)v == 0) return 0;                        /* stock: jbe skips the stats call and the decrement */
        if (InterlockedCompareExchange(c, v - 1, v) == v) break;
    }
    ((RR_STATS)(g_rr_rci + 0x36313))();
    return v - 1;
}
typedef LONG (__fastcall *RR_V0)(void *, void *);
typedef void (__fastcall *RR_DEL)(void *, void *, DWORD);
static LONG __fastcall rr_release(BYTE *self) {
    LONG n;
    if (g_rr_mode == 2 || rr_is_dev(self) || (g_rr_window && GetCurrentThreadId() != g_rr_game_tid)) rr_note(self, (DWORD)_ReturnAddress(), 1);
    n = ((RR_V0)(*(DWORD **)self)[0xc / 4])(self, NULL);
    if (n == 0 && self) ((RR_DEL)(*(DWORD **)self)[0])(self, NULL, 1);
    return n;
}
static int rr_jmp(BYTE *at, const BYTE *expect, int n, void *to) {
    DWORD old;
    if (memcmp(at, expect, n)) return 0;
    if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;   /* never restored (memory project-mod-startup-races) */
    at[0] = 0xE9; *(LONG *)(at + 1) = (LONG)((BYTE *)to - (at + 5));
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    return 1;
}
static DWORD WINAPI rr_wait(LPVOID p) {
    static const BYTE e_add[] = { 0x56, 0x8b, 0xf1, 0xe8, 0xcc, 0xf3, 0xff, 0xff, 0xff, 0x46, 0x04 };
    static const BYTE e_rel[] = { 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x06, 0xff, 0x50, 0x0c };
    static const BYTE e_dec[] = { 0x56, 0x8b, 0xf1, 0x83, 0x7e, 0x04, 0x00, 0x76, 0x08, 0xe8, 0xc2, 0xf3, 0xff, 0xff };
    BYTE *m = NULL;
    int t, a, r, d;
    (void)p;
    for (t = 0; t < 600000 && !(m = (BYTE *)GetModuleHandleA("SIMRCI.DLL")); t++) Sleep(1);
    if (!m) return 0;
    g_rr_rci = m;
    a = rr_jmp(m + 0x36f33, e_add, sizeof(e_add), (void *)rr_addref);
    d = rr_jmp(m + 0x36f43, e_dec, sizeof(e_dec), (void *)rr_dec);
    r = rr_jmp(m + 0x36f13, e_rel, sizeof(e_rel), (void *)rr_release);
    mp_log("RCIREF> SIMRCI cRZUnknown AddRef %s, decrement %s, Release %s (atomic + zone developer census)",
           a ? "patched" : "NOT as shipped", d ? "patched" : "NOT as shipped", r ? "patched" : "NOT as shipped");
    return 0;
}
static void __cdecl rr_init(void) {
    char v[8];
    if (!GetEnvironmentVariableA("SC3MP_RCIREF", v, sizeof(v)) || (v[0] != '1' && v[0] != '2')) return;
    g_rr_mode = v[0] - '0';   /* 2: every SIMRCI object from every thread, not only developers */
    CloseHandle(CreateThread(NULL, 0, rr_wait, NULL, 0, NULL));
}
#pragma section(".CRT$XCU", read)
__declspec(allocate(".CRT$XCU")) static void (__cdecl *g_rr_init_ptr)(void) = rr_init;

/* host_reload: 1 before the game's Load, 0 after (any SIMRCI refcount call from another thread is counted meanwhile) */
void reload_watch_window(int on);
void reload_sample(int on);
void reload_window(int on) {
    g_rr_game_tid = GetCurrentThreadId();
    InterlockedExchange(&g_rr_window, on);
    reload_watch_window(on);
    reload_sample(on);
    if (!on) reload_rciref_dump("after the reload");
}
/* mode 2: only the classes whose refcount is touched by two or more threads, every row of those */
static void rr_dump_multi(const char *when) {
    int i, j, n = 0;
    char a[96];
    for (i = 0; i < RR_N; i++) {
        RR_E *e = &g_rr[i];
        int first = 1, other = 0;
        if (e->used != 2) continue;
        for (j = 0; j < i; j++) if (g_rr[j].used == 2 && g_rr[j].vt == e->vt) { first = 0; break; }
        if (!first) continue;
        for (j = 0; j < RR_N; j++) if (g_rr[j].used == 2 && g_rr[j].vt == e->vt && g_rr[j].tid != e->tid) { other = 1; break; }
        if (!other) continue;
        n++;
        for (j = 0; j < RR_N; j++) {
            RR_E *f = &g_rr[j];
            if (f->used != 2 || f->vt != e->vt) continue;
            if (!fd_name(f->caller, a, sizeof(a))) _snprintf(a, sizeof(a), "0x%08lX", f->caller);
            mp_log("RCIREF> %s: MULTI vt %s+0x%05lX thread %lu caller %s: +%ld -%ld", when,
                   (f->vt < 0x100000) ? "SIMRCI" : "abs", f->vt, f->tid, a, f->add, f->rel);
        }
    }
    mp_log("RCIREF> %s: %d class(es) refcounted from two or more threads", when, n);
}
void reload_rciref_dump(const char *when) {
    int i, n = 0;
    char a[96];
    if (!g_rr_mode || !g_rr_rci) return;
    if (g_rr_mode == 2) { rr_dump_multi(when); return; }
    for (i = 0; i < RR_N; i++) {
        RR_E *e = &g_rr[i];
        if (e->used != 2) continue;
        if (!fd_name(e->caller, a, sizeof(a))) _snprintf(a, sizeof(a), "0x%08lX", e->caller);
        mp_log("RCIREF> %s: vt SIMRCI+0x%05lX%s thread %lu%s caller %s: +%ld -%ld", when, e->vt, rr_is_dev_vt(e->vt) ? " (dev)" : "",
               e->tid, e->tid == g_rr_game_tid ? " (game)" : "", a, e->add, e->rel);
        n++;
    }
    mp_log("RCIREF> %s: %d (class, thread, caller) rows", when, n);
}

/* ------------------------------------------------------------------ FILEWATCH (tests: SC3MP_FILEWATCH=1)
 * GZResourceD opens game files with dwShareMode 0 (memory project-exclusive-resource-open, sc3resize SHAREREAD covers the
 * read-only image path). Two games loading from one test tree at once can then refuse each other's opens. This logs every
 * CreateFileA / CreateFileW of the game's modules that fails, with the error, the share mode and the caller. IAT hooks in
 * SC3U.exe and every DLL loaded from the exe's folder, installed when the first reload probe runs and again later (late
 * modules). */
typedef HANDLE (WINAPI *FW_CFA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI *FW_CFW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static volatile LONG g_fw_fail, g_fw_share;
static int g_fw_on = -1;
static void fw_note(const char *path, DWORD acc, DWORD share, DWORD disp, DWORD err, DWORD caller) {
    char nm[96];
    LONG n = InterlockedIncrement(&g_fw_fail);
    if (err == ERROR_SHARING_VIOLATION) InterlockedIncrement(&g_fw_share);
    if (n > 200 && err != ERROR_SHARING_VIOLATION) return;
    fd_name(caller, nm, sizeof(nm));
    mp_log("FILE> open failed, error %lu%s: \"%s\" access 0x%08lX share %lu disposition %lu, caller %s",
           err, err == ERROR_SHARING_VIOLATION ? " (SHARING VIOLATION)" : "", path, acc, share, disp, nm[0] ? nm : "?");
}
/* each import slot is chained to what it held (kernel32, or another mod's hook such as sc3netmod's overlay
 * h_CreateFileA): up to 4 distinct targets per function, one hook body each */
#define FW_K 4
static FW_CFA g_fw_na[FW_K];
static FW_CFW g_fw_nw[FW_K];
static HANDLE fw_a(int k, LPCSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t, DWORD caller) {
    HANDLE h = g_fw_na[k](p, a, s, sa, d, f, t);
    if (g_fw_on == 2 && g_rr_window && GetCurrentThreadId() == g_rr_game_tid) {   /* SC3MP_FILEWATCH=2: every open of a reload */
        char nm[96];
        fd_name(caller, nm, sizeof(nm));
        mp_log("FILE> reload open \"%s\" access 0x%08lX share %lu -> %s (%s)", p ? p : "(null)", a, s,
               h == INVALID_HANDLE_VALUE ? "FAIL" : "ok", nm);
    }
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) fw_note(p ? p : "(null)", a, s, d, e, caller);
        SetLastError(e);
    }
    return h;
}
static HANDLE fw_w(int k, LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t, DWORD caller) {
    HANDLE h = g_fw_nw[k](p, a, s, sa, d, f, t);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) {
            char n[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, p ? p : L"(null)", -1, n, sizeof(n), NULL, NULL);
            fw_note(n, a, s, d, e, caller);
        }
        SetLastError(e);
    }
    return h;
}
#define FW_DEF(k) \
static HANDLE WINAPI fw_a##k(LPCSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) { return fw_a(k, p, a, s, sa, d, f, t, (DWORD)_ReturnAddress()); } \
static HANDLE WINAPI fw_w##k(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) { return fw_w(k, p, a, s, sa, d, f, t, (DWORD)_ReturnAddress()); }
FW_DEF(0) FW_DEF(1) FW_DEF(2) FW_DEF(3)
static void *const k_fw_ha[FW_K] = { (void *)fw_a0, (void *)fw_a1, (void *)fw_a2, (void *)fw_a3 };
static void *const k_fw_hw[FW_K] = { (void *)fw_w0, (void *)fw_w1, (void *)fw_w2, (void *)fw_w3 };
static int fw_slot(DWORD *th, int wide) {
    void **next = wide ? (void **)g_fw_nw : (void **)g_fw_na;
    void *const *hk = wide ? k_fw_hw : k_fw_ha;
    DWORD old;
    int k;
    for (k = 0; k < FW_K; k++) if (*th == (DWORD)hk[k]) return 0;          /* already ours */
    for (k = 0; k < FW_K; k++) if (next[k] == (void *)*th || !next[k]) break;
    if (k == FW_K) return 0;
    next[k] = (void *)*th;
    if (!VirtualProtect(th, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *th = (DWORD)hk[k];
    return 1;
}
static int fw_iat(BYTE *base) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp;
    int n = 0;
    if (!dd->VirtualAddress) return 0;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dd->VirtualAddress); imp->Name; imp++) {
        DWORD *th = (DWORD *)(base + imp->FirstThunk);
        DWORD *on = imp->OriginalFirstThunk ? (DWORD *)(base + imp->OriginalFirstThunk) : NULL;
        if (lstrcmpiA((char *)(base + imp->Name), "KERNEL32.dll") || !on) continue;
        for (; *th && *on; th++, on++) {
            const char *nm;
            if (*on & 0x80000000) continue;
            nm = (const char *)(base + *on + 2);
            if (!strcmp(nm, "CreateFileA")) n += fw_slot(th, 0);
            else if (!strcmp(nm, "CreateFileW")) n += fw_slot(th, 1);
        }
    }
    return n;
}
static int fw_mod_cb(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    MODULEENTRY32 me;
    char exedir[MAX_PATH], d[MAX_PATH], *x;
    int n = 0;
    GetModuleFileNameA(NULL, exedir, sizeof(exedir));
    if ((x = strrchr(exedir, 0x5c)) != NULL) *x = 0;
    me.dwSize = sizeof(me);
    if (snap != INVALID_HANDLE_VALUE && Module32First(snap, &me)) {
        do {
            HMODULE pin = NULL;
            lstrcpynA(d, me.szExePath, sizeof(d));
            if ((x = strrchr(d, 0x5c)) != NULL) *x = 0;
            if (lstrcmpiA(d, exedir)) continue;
            if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCSTR)me.modBaseAddr, &pin)) continue;
            __try { n += fw_iat(me.modBaseAddr); } __except (EXCEPTION_EXECUTE_HANDLER) { }
            FreeLibrary(pin);
        } while (Module32Next(snap, &me));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    return n;
}
void reload_filewatch(void) {
    char v[8];
    int n;
    if (g_fw_on < 0) g_fw_on = GetEnvironmentVariableA("SC3MP_FILEWATCH", v, sizeof(v)) ? atoi(v) : 0;
    if (!g_fw_on) return;
    n = fw_mod_cb();
    if (n) mp_log("FILE> watch: %d import slot(s) hooked now; %ld failed opens so far, %ld sharing violations", n, g_fw_fail, g_fw_share);
}
static DWORD WINAPI fw_thread(LPVOID p) {
    int t;
    (void)p;
    for (t = 0; t < 600000 && !GetModuleHandleA("SIMRCI.DLL"); t++) Sleep(1);
    for (t = 0; t < 30; t++) { Sleep(t < 5 ? 1000 : 10000); reload_filewatch(); }
    return 0;
}
static void __cdecl fw_init(void) {
    char v[8];
    if (!GetEnvironmentVariableA("SC3MP_FILEWATCH", v, sizeof(v)) || atoi(v) < 1) return;
    CloseHandle(CreateThread(NULL, 0, fw_thread, NULL, 0, NULL));
}
__declspec(allocate(".CRT$XCU")) static void (__cdecl *g_fw_init_ptr)(void) = fw_init;

/* ------------------------------------------------------------------ WATCHDEV (tests: SC3MP_WATCHDEV=1)
 * Hardware write watchpoints on the zone developer of slot 15 (the class whose Shutdown faulted): DR0..DR3 = its
 * +0x0c (init byte), +0x10 / +0x14 / +0x18 (rule vector begin / end / capacity). Nothing writes those between the
 * load that built the developer (AddRule 0x100046c5 at setup) and the next load (Shutdown 0x1002c99d at teardown):
 * reload_window(1) disarms them, the watch thread re-arms on the new developer after the load. Any hit in between is
 * logged with the thread, the instruction after the write, the new value and the stack. Every thread of the process is
 * armed (re-checked each second, so a thread created later is armed too). */
static volatile LONG g_wd_on, g_wd_hits, g_wd_ignored;   /* ignored = traps while disarmed (the load's own writes: proves the trap fires) */
static volatile DWORD g_wd_dev;            /* armed developer, 0 = disarmed */
static DWORD g_wd_last;                    /* the developer armed last (offsets of load-time writes) */
static DWORD g_wd_armed_tid[256];
static int g_wd_narmed;
static LONG CALLBACK wd_veh(EXCEPTION_POINTERS *ep) {
    CONTEXT *c = ep->ContextRecord;
    DWORD d6, which, addr, val = 0, stk[FD_STACK / 4];
    SIZE_T got = 0;
    char nm[96], who[200];
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    d6 = c->Dr6;
    if (!(d6 & 0xf)) return EXCEPTION_CONTINUE_SEARCH;
    which = (d6 & 1) ? 0 : (d6 & 2) ? 1 : (d6 & 4) ? 2 : 3;
    addr = which == 0 ? c->Dr0 : which == 1 ? c->Dr1 : which == 2 ? c->Dr2 : c->Dr3;
    c->Dr6 = 0;
    if (!g_wd_dev) {
        LONG k = InterlockedIncrement(&g_wd_ignored);
        if (g_wd_on == 2 && k <= 60) {   /* SC3MP_WATCHDEV=2: also the load's own writes (where a load touches the developer) */
            __try { val = *(DWORD *)addr; } __except (EXCEPTION_EXECUTE_HANDLER) { }
            fd_name(c->Eip, nm, sizeof(nm));
            mp_log("WATCHDEV> (load) write +0x%02lX = %08lX at 0x%08lX, thread %lu, next instruction %s",
                   addr - g_wd_last, val, addr, GetCurrentThreadId(), nm[0] ? nm : "?");
            if (ReadProcessMemory(GetCurrentProcess(), (void *)c->Esp, stk, sizeof(stk), &got) || got)
                fd_stack_line("(load) write", stk, (DWORD)got / 4, c->Esp);
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (InterlockedIncrement(&g_wd_hits) > 40) return EXCEPTION_CONTINUE_EXECUTION;
    __try { val = *(DWORD *)addr; } __except (EXCEPTION_EXECUTE_HANDLER) { }
    fd_name(c->Eip, nm, sizeof(nm));
    mp_log("WATCHDEV> ### write to developer 0x%08lX +0x%02lX = %08lX, thread %lu, next instruction %s, esi %08lX ecx %08lX",
           g_wd_dev, addr - g_wd_dev, val, GetCurrentThreadId(), nm[0] ? nm : "?", c->Esi, c->Ecx);
    if (ReadProcessMemory(GetCurrentProcess(), (void *)c->Esp, stk, sizeof(stk), &got) || got) {
        _snprintf(who, sizeof(who), "watch hit thread %lu", GetCurrentThreadId());
        who[sizeof(who) - 1] = 0;
        fd_stack_line(who, stk, (DWORD)got / 4, c->Esp);
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void wd_set_thread(DWORD tid, DWORD dev) {
    HANDLE h;
    CONTEXT c;
    if (tid == GetCurrentThreadId()) return;
    h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, tid);
    if (!h) return;
    if (SuspendThread(h) != (DWORD)-1) {
        memset(&c, 0, sizeof(c));
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(h, &c)) {
            if (dev) {
                c.Dr0 = dev + 0x0c; c.Dr1 = dev + 0x10; c.Dr2 = dev + 0x14; c.Dr3 = dev + 0x18;
                /* L0..L3 on, RW = 01 (write), LEN = 11 (4 bytes) for all four */
                c.Dr7 = 0x55 | (0xD << 16) | (0xD << 20) | (0xD << 24) | (0xD << 28);
            } else { c.Dr0 = c.Dr1 = c.Dr2 = c.Dr3 = 0; c.Dr7 = 0; }
            c.Dr6 = 0;
            SetThreadContext(h, &c);
        }
        ResumeThread(h);
    }
    CloseHandle(h);
}
static void wd_apply(DWORD dev, int all) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    DWORD pid = GetCurrentProcessId();
    if (all) g_wd_narmed = 0;
    te.dwSize = sizeof(te);
    if (snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te)) {
        do {
            int i, seen = 0;
            if (te.th32OwnerProcessID != pid) continue;
            for (i = 0; i < g_wd_narmed; i++) if (g_wd_armed_tid[i] == te.th32ThreadID) { seen = 1; break; }
            if (seen && !all) continue;
            wd_set_thread(te.th32ThreadID, dev);
            if (!seen && g_wd_narmed < 256) g_wd_armed_tid[g_wd_narmed++] = te.th32ThreadID;
        } while (Thread32Next(snap, &te));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
}
static DWORD rp_dev15(void) {
    BYTE *zi = rp_zone_iface(rp_city());
    BYTE *rci = (BYTE *)GetModuleHandleA("SIMRCI.DLL");
    DWORD p = 0;
    if (!zi || !rci) return 0;
    __try { p = *(DWORD *)(zi + 0x18c + 8 * 15); if (p && *(DWORD *)p != (DWORD)rci + 0x4ce20) p = 0; } __except (EXCEPTION_EXECUTE_HANDLER) { p = 0; }
    return p;
}
static DWORD WINAPI wd_thread(LPVOID unused) {
    (void)unused;
    AddVectoredExceptionHandler(1, wd_veh);
    for (;;) {
        Sleep(1000);
        if (g_rr_window) continue;                       /* the game's Load runs: disarmed */
        {   DWORD dev = rp_dev15();
            if (dev != g_wd_dev) {
                g_wd_dev = dev;
                if (dev) g_wd_last = dev;
                wd_apply(dev, 1);
                mp_log("WATCHDEV> %s developer 0x%08lX (slot 15): +0x0c..+0x18 watched in %d thread(s); hits %ld, traps while disarmed %ld",
                       dev ? "armed on" : "disarmed,", dev, g_wd_narmed, g_wd_hits, g_wd_ignored);
            } else if (dev) wd_apply(dev, 0);              /* threads created since */
        }
    }
}
void reload_watch_window(int on) {
    if (!g_wd_on) return;
    if (on) { g_wd_dev = 0; wd_apply(0, 1); mp_log("WATCHDEV> disarmed for the load"); }
}
static void __cdecl wd_init(void) {
    char v[8];
    if (!GetEnvironmentVariableA("SC3MP_WATCHDEV", v, sizeof(v)) || (v[0] != '1' && v[0] != '2')) return;
    g_wd_on = v[0] - '0';
    CloseHandle(CreateThread(NULL, 0, wd_thread, NULL, 0, NULL));
}
__declspec(allocate(".CRT$XCU")) static void (__cdecl *g_wd_init_ptr)(void) = wd_init;

/* ------------------------------------------------------------------ LOADSAMPLE (tests: SC3MP_LOADSAMPLE=1)
 * While reload_window is on (the game's Load on the game thread), a thread samples every other thread's eip each
 * ~2 ms and counts the samples per (thread, module). Logged after the load: which threads ran game code during the
 * teardown and the new city's build, and when (first / last sample, ms after the window opened). */
#define LS_N 128
typedef struct { DWORD tid; char mod[24]; LONG n; DWORD first, last; } LS_E;
static LS_E g_ls[LS_N];
static int g_ls_n, g_ls_on = -1;
static volatile LONG g_ls_run;
static DWORD g_ls_t0;
static HANDLE g_ls_thread;
static void ls_add(DWORD tid, const char *mod, DWORD t) {
    int i;
    for (i = 0; i < g_ls_n; i++) if (g_ls[i].tid == tid && !strcmp(g_ls[i].mod, mod)) break;
    if (i == g_ls_n) { if (g_ls_n >= LS_N) return; g_ls_n++; g_ls[i].tid = tid; lstrcpynA(g_ls[i].mod, mod, sizeof(g_ls[i].mod)); g_ls[i].n = 0; g_ls[i].first = t; }
    g_ls[i].n++; g_ls[i].last = t;
}
static DWORD WINAPI ls_thread(LPVOID p) {
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId(), game = (DWORD)p, tids[96];
    HANDLE hs[96];
    int nh = 0, k, pass = 0;
    timeBeginPeriod(1);
    while (g_ls_run) {
        if (pass++ % 50 == 0) {                  /* the thread list again every ~50 passes (a load starts threads) */
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
            THREADENTRY32 te;
            for (k = 0; k < nh; k++) CloseHandle(hs[k]);
            nh = 0;
            te.dwSize = sizeof(te);
            if (snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te)) {
                do {
                    HANDLE h;
                    if (te.th32OwnerProcessID != pid || te.th32ThreadID == me || nh >= 96) continue;
                    h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
                    if (h) { hs[nh] = h; tids[nh] = te.th32ThreadID; nh++; }
                } while (Thread32Next(snap, &te));
            }
            if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
        }
        for (k = 0; k < nh; k++) {
            CONTEXT c;
            DWORD eip = 0;
            if (SuspendThread(hs[k]) == (DWORD)-1) continue;
            c.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(hs[k], &c)) eip = c.Eip;
            ResumeThread(hs[k]);
            if (eip) {
                char nm[96], *plus;
                if (!fd_name(eip, nm, sizeof(nm))) lstrcpyA(nm, "?");
                if ((plus = strchr(nm, '+')) != NULL) *plus = 0;
                ls_add(tids[k] == game ? 0 : tids[k], nm, GetTickCount() - g_ls_t0);
            }
        }
        Sleep(1);
    }
    for (k = 0; k < nh; k++) CloseHandle(hs[k]);
    timeEndPeriod(1);
    return 0;
}
void reload_sample(int on) {
    char v[8];
    int i;
    if (g_ls_on < 0) g_ls_on = GetEnvironmentVariableA("SC3MP_LOADSAMPLE", v, sizeof(v)) && v[0] == '1';
    if (!g_ls_on) return;
    if (on) {
        g_ls_n = 0; g_ls_t0 = GetTickCount(); g_ls_run = 1;
        g_ls_thread = CreateThread(NULL, 0, ls_thread, (LPVOID)GetCurrentThreadId(), 0, NULL);
        return;
    }
    g_ls_run = 0;
    if (g_ls_thread) { WaitForSingleObject(g_ls_thread, 2000); CloseHandle(g_ls_thread); g_ls_thread = NULL; }
    for (i = 0; i < g_ls_n; i++) {
        LS_E *e = &g_ls[i];
        if (e->tid && (!_strnicmp(e->mod, "ntdll", 5) || !_strnicmp(e->mod, "win32u", 6) || !_strnicmp(e->mod, "KERNELBASE", 10))) continue;
        mp_log("LOADSAMPLE> %s %lu: %s %ld sample(s), %lu..%lu ms", e->tid ? "thread" : "game thread", e->tid, e->mod, e->n, e->first, e->last);
    }
    mp_log("LOADSAMPLE> %d (thread, module) rows (other threads' ntdll / win32u / KERNELBASE waits not listed)", g_ls_n);
}

/* ------------------------------------------------------------------ UAFWATCH (tests: SC3MP_UAFWATCH=<MB>)
 * A write after free is rare BY VICTIM: the stale write lands on whatever object the heap gave that block next, and
 * only a few victims crash. This catches the write itself: free() of the game modules (IAT, MSVCRT free) fills the
 * block with 0xDD and keeps it in a FIFO quarantine of <MB> megabytes instead of freeing it. A block that leaves the
 * quarantine (or every block, at reload_probe) is checked: any byte that is no longer 0xDD was written after the
 * free. Logged with the block, its size, the first changed offset, the bytes there, and who freed it (caller and the
 * caller's caller). */
typedef void (__cdecl *UW_FREE)(void *);
typedef size_t (__cdecl *UW_MSIZE)(void *);
#define UW_K 4
static UW_FREE g_uw_next[UW_K];
static UW_MSIZE g_uw_msize[UW_K];
typedef struct { BYTE *p; DWORD n, c1, c2; int k; } UW_B;
static UW_B *g_uw_q;
static int g_uw_cap, g_uw_head, g_uw_cnt;
static size_t g_uw_bytes, g_uw_budget;
static CRITICAL_SECTION g_uw_cs;
static volatile LONG g_uw_bad, g_uw_frees, g_uw_checked;
static int g_uw_on = -1;
#define UR_N 8192
typedef struct { DWORD p, t, n; char txt[64]; } UR_E;
static UR_E g_ur[UR_N];
static volatile LONG g_ur_i;
static DWORD g_ur_simui, g_uw_t0;
static void ud_on_free(BYTE *p, DWORD n, DWORD c1);
static void ud_on_release(BYTE *p);
static DWORD uw_parent(const DWORD *sp, DWORD c1) {
    int i;
    for (i = 1; i < 24; i++) { DWORD v = sp[i]; if (v != c1 && fd_is_ret(v)) return v; }
    return 0;
}
static void uw_check(UW_B *b, const char *when) {
    DWORD i;
    g_uw_checked++;
    for (i = 0; i < b->n; i++) if (b->p[i] != 0xDD) break;
    if (i < b->n) {
        char a[96], c[96], hexs[80];
        DWORD j, k = 0;
        LONG n = InterlockedIncrement(&g_uw_bad);
        if (n > 60) return;
        for (j = i; j < b->n && j < i + 16; j++) k += _snprintf(hexs + k, sizeof(hexs) - k, "%02X", b->p[j]);
        hexs[sizeof(hexs) - 1] = 0;
        if (!fd_name(b->c1, a, sizeof(a))) _snprintf(a, sizeof(a), "0x%08lX", b->c1);
        if (!fd_name(b->c2, c, sizeof(c))) _snprintf(c, sizeof(c), "0x%08lX", b->c2);
        mp_log("UAFWATCH> ### block 0x%08lX size %lu written after free (%s): first changed +0x%lX: %s; freed by %s < %s",
               (DWORD)b->p, b->n, when, i, hexs, a, c);
        {   int r;
            for (r = 0; r < UR_N; r++) if (g_ur[r].p == (DWORD)b->p)
                mp_log("UAFWATCH>     that block was an INI string freed %lu ms ago (process +%lu ms): \"%s\"",
                       GetTickCount() - g_ur[r].t, g_ur[r].t - g_uw_t0, g_ur[r].txt); }
    }
}
static void uw_free(int k, void *p, DWORD c1, const DWORD *sp) {
    size_t n;
    UW_B *b;
    if (!p) return;
    InterlockedIncrement(&g_uw_frees);
    __try { n = g_uw_msize[k] ? g_uw_msize[k](p) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { n = 0; }
    if (!n || n > (8u << 20)) { g_uw_next[k](p); return; }
    if (!g_ur_simui) g_ur_simui = (DWORD)GetModuleHandleA("SIMUI.DLL");
    if (g_ur_simui && c1 == g_ur_simui + 0x98544) {   /* SIMUI cSC3CompressibleINIFile::ReadString: keep the text */
        UR_E *r = &g_ur[InterlockedIncrement(&g_ur_i) & (UR_N - 1)];
        DWORD j, m = n < 63 ? (DWORD)n : 63;
        r->p = (DWORD)p; r->t = GetTickCount(); r->n = (DWORD)n;
        for (j = 0; j < m; j++) { char ch = ((char *)p)[j]; r->txt[j] = (ch >= 32 && ch < 127) ? ch : (ch ? '.' : 0); if (!ch) break; }
        r->txt[j < 63 ? j : 63] = 0;
    }
    memset(p, 0xDD, n);
    EnterCriticalSection(&g_uw_cs);
    while (g_uw_cnt && (g_uw_cnt == g_uw_cap || g_uw_bytes + n > g_uw_budget)) {
        UW_B *o = &g_uw_q[g_uw_head];
        uw_check(o, "leaving the quarantine");
        ud_on_release(o->p);
        g_uw_next[o->k](o->p);
        g_uw_bytes -= o->n;
        g_uw_head = (g_uw_head + 1) % g_uw_cap;
        g_uw_cnt--;
    }
    b = &g_uw_q[(g_uw_head + g_uw_cnt) % g_uw_cap];
    b->p = (BYTE *)p; b->n = (DWORD)n; b->c1 = c1; b->c2 = uw_parent(sp, c1); b->k = k;
    g_uw_cnt++;
    g_uw_bytes += n;
    LeaveCriticalSection(&g_uw_cs);
    ud_on_free((BYTE *)p, (DWORD)n, c1);
}
#define UW_DEF(k) static void __cdecl uw_free##k(void *p) { uw_free(k, p, (DWORD)_ReturnAddress(), (const DWORD *)_AddressOfReturnAddress()); }
UW_DEF(0) UW_DEF(1) UW_DEF(2) UW_DEF(3)
static void *const k_uw_h[UW_K] = { (void *)uw_free0, (void *)uw_free1, (void *)uw_free2, (void *)uw_free3 };
static int uw_slot(DWORD *th) {
    DWORD old;
    int k;
    for (k = 0; k < UW_K; k++) if (*th == (DWORD)k_uw_h[k]) return 0;
    for (k = 0; k < UW_K; k++) if ((DWORD)g_uw_next[k] == *th || !g_uw_next[k]) break;
    if (k == UW_K) return 0;
    if (!g_uw_next[k]) {
        HMODULE h = NULL;
        g_uw_next[k] = (UW_FREE)*th;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)*th, &h) && h)
            g_uw_msize[k] = (UW_MSIZE)GetProcAddress(h, "_msize");
    }
    if (!g_uw_msize[k]) return 0;            /* no _msize next to that free: leave the slot alone */
    if (!VirtualProtect(th, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *th = (DWORD)k_uw_h[k];
    return 1;
}
static int uw_iat(BYTE *base) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp;
    int n = 0;
    if (!dd->VirtualAddress) return 0;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dd->VirtualAddress); imp->Name; imp++) {
        DWORD *th = (DWORD *)(base + imp->FirstThunk);
        DWORD *on = imp->OriginalFirstThunk ? (DWORD *)(base + imp->OriginalFirstThunk) : NULL;
        if (_strnicmp((char *)(base + imp->Name), "MSVCRT", 6) || !on) continue;
        for (; *th && *on; th++, on++) {
            if (*on & 0x80000000) continue;
            if (!strcmp((const char *)(base + *on + 2), "free")) n += uw_slot(th);
        }
    }
    return n;
}
static int uw_mods(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    MODULEENTRY32 me;
    char exedir[MAX_PATH], d[MAX_PATH], *x;
    int n = 0;
    GetModuleFileNameA(NULL, exedir, sizeof(exedir));
    if ((x = strrchr(exedir, 0x5c)) != NULL) *x = 0;
    me.dwSize = sizeof(me);
    if (snap != INVALID_HANDLE_VALUE && Module32First(snap, &me)) {
        do {
            HMODULE pin = NULL;
            lstrcpynA(d, me.szExePath, sizeof(d));
            if ((x = strrchr(d, 0x5c)) != NULL) *x = 0;
            if (lstrcmpiA(d, exedir) || !_strnicmp(me.szModule, "MSVC", 4)) continue;   /* game modules, not the CRT itself */
            if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCSTR)me.modBaseAddr, &pin)) continue;
            __try { n += uw_iat(me.modBaseAddr); } __except (EXCEPTION_EXECUTE_HANDLER) { }
            FreeLibrary(pin);
        } while (Module32Next(snap, &me));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    return n;
}
void reload_uaf_check(const char *when) {
    int i;
    if (g_uw_on <= 0 || !g_uw_q) return;
    EnterCriticalSection(&g_uw_cs);
    for (i = 0; i < g_uw_cnt; i++) uw_check(&g_uw_q[(g_uw_head + i) % g_uw_cap], when);
    mp_log("UAFWATCH> %s: %d block(s) / %lu KB in quarantine checked; %ld frees, %ld checks, %ld written after free so far",
           when, g_uw_cnt, (DWORD)(g_uw_bytes >> 10), g_uw_frees, g_uw_checked, g_uw_bad);
    LeaveCriticalSection(&g_uw_cs);
}
static DWORD WINAPI uw_thread(LPVOID p) {
    int t, n;
    (void)p;
    for (t = 0; t < 600000 && !GetModuleHandleA("SIMRCI.DLL"); t++) Sleep(1);
    for (t = 0; t < 40; t++) {
        n = uw_mods();
        if (n) mp_log("UAFWATCH> %d free() import slot(s) hooked (quarantine %lu MB)", n, (DWORD)(g_uw_budget >> 20));
        Sleep(t < 10 ? 300 : 5000);
    }
    return 0;
}
static void __cdecl uw_init(void) {
    char v[16];
    if (!GetEnvironmentVariableA("SC3MP_UAFWATCH", v, sizeof(v)) || atoi(v) <= 0) { g_uw_on = 0; return; }
    g_uw_on = 1;
    g_uw_t0 = GetTickCount();
    g_uw_budget = (size_t)atoi(v) << 20;
    g_uw_cap = 1 << 20;
    g_uw_q = (UW_B *)VirtualAlloc(NULL, g_uw_cap * sizeof(UW_B), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_uw_q) { g_uw_on = 0; return; }
    InitializeCriticalSection(&g_uw_cs);
    CloseHandle(CreateThread(NULL, 0, uw_thread, NULL, 0, NULL));
}
__declspec(allocate(".CRT$XCU")) static void (__cdecl *g_uw_init_ptr)(void) = uw_init;

/* ------------------------------------------------------------------ RULEVEC (guard, default on; SC3MP_RULEVEC=0 = stock)
 * SIMRCI 0x1002c99d (Shutdown of a zone developer, run from its destructor when the zone layer unregisters it at a city
 * load) pops the rule vector +0x10 (begin) / +0x14 (end) from the end: `mov eax,[esi+0x14] / mov edi,[eax-4]` at
 * 0x1002c9f6, then the rule's Shutdown (vt+0x10) and Release (vt+8). The host's reload in mpjoinfix allmods1 faulted
 * right there with end = 0 and begin != 0 (read 0xFFFFFFFC). The guard replaces those 6 bytes with a jump to rv_stub,
 * which checks the vector before every pop: begin < end <= capacity, at most 256 rules, end - begin a multiple of 4, the
 * last rule readable with a vtable inside a loaded image. A damaged vector is logged once per developer, its three
 * fields are zeroed (the vector destructor 0x10003de0 then frees nothing, the rules stay unreleased: a leak of a few
 * objects instead of the fault) and the loop ends the way the stock code ends it (0x1002ca19: pop edi / pop esi /
 * mov al,1 / pop ebx / ret). A sane vector runs the stock instructions.
 * SC3MP_RULEVEC_TEST=1 (tests): reload_probe("before the reload") sets slot 15's end to 0, the state of the fault. */
static DWORD g_rv_back, g_rv_exit;
static volatile LONG g_rv_bad;
static int rv_is_image(DWORD a) {
    MEMORY_BASIC_INFORMATION m;
    return a >= 0x10000 && VirtualQuery((void *)a, &m, sizeof(m)) && m.Type == MEM_IMAGE;
}
static int __cdecl rv_ok(BYTE *dev) {
    DWORD b = 0, e = 0, c = 0, el = 0;
    __try {
        b = *(DWORD *)(dev + 0x10); e = *(DWORD *)(dev + 0x14); c = *(DWORD *)(dev + 0x18);
        if (b && e > b && !((e - b) & 3) && e - b <= 0x400 && c >= e) {
            el = *(DWORD *)(e - 4);
            if (el && rv_is_image(*(DWORD *)el)) return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (InterlockedIncrement(&g_rv_bad) <= 20)
        mp_log("RULEVEC> ### zone developer 0x%08lX: rule vector damaged at Shutdown (begin %08lX end %08lX capacity %08lX, last "
               "rule %08lX): vector cleared, its rules left unreleased, the load goes on", (DWORD)dev, b, e, c, el);
    __try { *(DWORD *)(dev + 0x10) = 0; *(DWORD *)(dev + 0x14) = 0; *(DWORD *)(dev + 0x18) = 0; } __except (EXCEPTION_EXECUTE_HANDLER) { }
    return 0;
}
static __declspec(naked) void rv_stub(void) {
    __asm {
        push esi
        call rv_ok
        add esp, 4
        test eax, eax
        jz bad
        mov eax, [esi + 0x14]
        mov edi, [eax - 4]
        jmp dword ptr [g_rv_back]
    bad:
        jmp dword ptr [g_rv_exit]
    }
}
static DWORD WINAPI rv_wait(LPVOID p) {
    static const BYTE expect[] = { 0x8b, 0x46, 0x14, 0x8b, 0x78, 0xfc, 0x8b, 0xcf };
    static const BYTE tail[] = { 0x5f, 0x5e, 0xb0, 0x01, 0x5b, 0xc3 };   /* 0x1002ca19 */
    BYTE *m = NULL, *at;
    DWORD old;
    int t;
    (void)p;
    for (t = 0; t < 600000 && !(m = (BYTE *)GetModuleHandleA("SIMRCI.DLL")); t++) Sleep(1);
    if (!m) return 0;
    at = m + 0x2c9f6;
    if (memcmp(at, expect, sizeof(expect)) || memcmp(m + 0x2ca19, tail, sizeof(tail))) {
        mp_log("RULEVEC> SIMRCI+0x2C9F6 is not as shipped: guard not installed");
        return 0;
    }
    g_rv_back = (DWORD)m + 0x2c9fc;
    g_rv_exit = (DWORD)m + 0x2ca19;
    if (!VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old)) return 0;   /* never restored (memory project-mod-startup-races) */
    at[5] = 0x90;
    *(LONG *)(at + 1) = (LONG)((BYTE *)rv_stub - (at + 5));
    at[0] = 0xE9;
    FlushInstructionCache(GetCurrentProcess(), at, 6);
    mp_log("RULEVEC> zone developer Shutdown guard installed at SIMRCI+0x2C9F6 (SC3MP_RULEVEC=0 = stock)");
    return 0;
}
static void __cdecl rv_init(void) {
    char v[8];
    if (GetEnvironmentVariableA("SC3MP_RULEVEC", v, sizeof(v)) && v[0] == '0') return;
    CloseHandle(CreateThread(NULL, 0, rv_wait, NULL, 0, NULL));
}
__declspec(allocate(".CRT$XCU")) static void (__cdecl *g_rv_init_ptr)(void) = rv_init;

/* SC3MP_RULEVEC_TEST=1: the fault's state on slot 15 (end = 0, begin kept), set just before the reload */
static void rv_test_damage(const char *when) {
    char v[8];
    DWORD d;
    if (strcmp(when, "before the reload") || !GetEnvironmentVariableA("SC3MP_RULEVEC_TEST", v, sizeof(v)) || v[0] != '1') return;
    d = rp_dev15();
    if (!d) { mp_log("RULEVEC> test: no slot 15 developer"); return; }
    mp_log("RULEVEC> test: slot 15 developer 0x%08lX end %08lX -> 0 (begin %08lX kept)", d, *(DWORD *)(d + 0x14), *(DWORD *)(d + 0x10));
    *(DWORD *)(d + 0x14) = 0;
}
void reload_rulevec_test(const char *when) { rv_test_damage(when); }

/* ------------------------------------------------------------------ UAFDR (tests: SC3MP_UAFWATCH=<MB> + SC3MP_UAFDR=1)
 * The canary names the free, not the stale writer. UAFWATCH caught a dword 0 written at +0x14 of a 105-byte block after
 * SIMUI's cSC3CompressibleINIFile::ReadString (0x100909d3) freed it (free call SIMUI 0x10098544). With UAFDR the 4 most
 * recent such blocks (freed through SIMUI+0x98544, 97..112 bytes: the developer's 112-byte heap class) get a hardware
 * write watchpoint on +0x14 in every thread while they sit in the quarantine; a hit logs the writer and its stack.
 * The freeing thread is armed at once (a private exception whose handler loads the debug registers into its context),
 * the others by a helper thread every 50 ms. Do not combine with WATCHDEV (both use DR0..DR3). */
#define UD_CODE 0xE0DB0001u
static volatile DWORD g_ud_addr[4];
static DWORD g_ud_blk[4], g_ud_size[4], g_ud_t[4];
static int g_ud_next, g_ud_on = -1;
static volatile LONG g_ud_hits;
static DWORD g_ud_simui;
static DWORD ud_dr7(void) {
    DWORD d7 = 0;
    int i;
    for (i = 0; i < 4; i++) if (g_ud_addr[i]) d7 |= (1u << (i * 2)) | (0xDu << (16 + i * 4));   /* Li, RW=01 write, LEN=11 */
    return d7;
}
static void ud_load(CONTEXT *c) {
    c->Dr0 = g_ud_addr[0]; c->Dr1 = g_ud_addr[1]; c->Dr2 = g_ud_addr[2]; c->Dr3 = g_ud_addr[3];
    c->Dr7 = ud_dr7();
}
static LONG CALLBACK ud_veh(EXCEPTION_POINTERS *ep) {
    CONTEXT *c = ep->ContextRecord;
    if (ep->ExceptionRecord->ExceptionCode == UD_CODE) { ud_load(c); return EXCEPTION_CONTINUE_EXECUTION; }
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP && (c->Dr6 & 0xf)) {
        DWORD d6 = c->Dr6, i = (d6 & 1) ? 0 : (d6 & 2) ? 1 : (d6 & 4) ? 2 : 3, a, val = 0, stk[FD_STACK / 4];
        SIZE_T got = 0;
        char nm[96], who[160];
        c->Dr6 = 0;
        a = i == 0 ? c->Dr0 : i == 1 ? c->Dr1 : i == 2 ? c->Dr2 : c->Dr3;
        if (!a || a != g_ud_addr[i] || InterlockedIncrement(&g_ud_hits) > 30) return EXCEPTION_CONTINUE_EXECUTION;
        __try { val = *(DWORD *)a; } __except (EXCEPTION_EXECUTE_HANDLER) { }
        fd_name(c->Eip, nm, sizeof(nm));
        mp_log("UAFDR> ### write to the freed block 0x%08lX (size %lu, freed %lu ms ago by SIMUI ReadString) +0x%02lX = %08lX, "
               "thread %lu, next instruction %s, esi %08lX edi %08lX ecx %08lX", g_ud_blk[i], g_ud_size[i], GetTickCount() - g_ud_t[i],
               a - g_ud_blk[i], val, GetCurrentThreadId(), nm[0] ? nm : "?", c->Esi, c->Edi, c->Ecx);
        if (ReadProcessMemory(GetCurrentProcess(), (void *)c->Esp, stk, sizeof(stk), &got) || got) {
            _snprintf(who, sizeof(who), "UAFDR writer thread %lu", GetCurrentThreadId());
            who[sizeof(who) - 1] = 0;
            fd_stack_line(who, stk, (DWORD)got / 4, c->Esp);
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void ud_apply_others(void) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    DWORD pid = GetCurrentProcessId(), me = GetCurrentThreadId();
    te.dwSize = sizeof(te);
    if (snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te)) {
        do {
            HANDLE h;
            CONTEXT c;
            if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
            h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, te.th32ThreadID);
            if (!h) continue;
            if (SuspendThread(h) != (DWORD)-1) {
                memset(&c, 0, sizeof(c));
                c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
                if (GetThreadContext(h, &c)) { ud_load(&c); c.Dr6 = 0; SetThreadContext(h, &c); }
                ResumeThread(h);
            }
            CloseHandle(h);
        } while (Thread32Next(snap, &te));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
}
static volatile LONG g_ud_dirty;
static DWORD WINAPI ud_thread(LPVOID p) {
    DWORD last7 = 0;
    int t = 0;
    (void)p;
    for (;;) {
        Sleep(50);
        if (g_ud_dirty || ++t % 20 == 0) {           /* new blocks at once, new threads within a second */
            InterlockedExchange(&g_ud_dirty, 0);
            ud_apply_others();
            if (ud_dr7() != last7) last7 = ud_dr7();
        }
    }
}
/* uw_free: a block just quarantined */
static void ud_on_free(BYTE *p, DWORD n, DWORD c1) {
    int i;
    if (g_ud_on < 0) {
        char v[8];
        g_ud_on = GetEnvironmentVariableA("SC3MP_UAFDR", v, sizeof(v)) && v[0] == '1';
        if (g_ud_on) {
            g_ud_simui = (DWORD)GetModuleHandleA("SIMUI.DLL");
            AddVectoredExceptionHandler(1, ud_veh);
            CloseHandle(CreateThread(NULL, 0, ud_thread, NULL, 0, NULL));
            mp_log("UAFDR> on: blocks freed by SIMUI+0x98544, 97..112 bytes, watched at +0x14");
        }
    }
    if (!g_ud_on || !g_ud_simui || c1 != g_ud_simui + 0x98544 || n < 97 || n > 112) return;
    i = g_ud_next++ & 3;
    g_ud_blk[i] = (DWORD)p; g_ud_size[i] = n; g_ud_t[i] = GetTickCount();
    g_ud_addr[i] = (DWORD)p + 0x14;
    RaiseException(UD_CODE, 0, 0, NULL);            /* this thread: debug registers loaded by ud_veh */
    InterlockedExchange(&g_ud_dirty, 1);
}
/* uw eviction: the block goes back to the heap, stop watching it */
static void ud_on_release(BYTE *p) {
    int i;
    if (g_ud_on <= 0) return;
    for (i = 0; i < 4; i++) if (g_ud_blk[i] == (DWORD)p) { g_ud_addr[i] = 0; g_ud_blk[i] = 0; RaiseException(UD_CODE, 0, 0, NULL); InterlockedExchange(&g_ud_dirty, 1); }
}
