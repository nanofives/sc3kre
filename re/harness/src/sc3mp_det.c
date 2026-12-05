/* sc3mp_det.c - sc3mp.dll part "det" (stream mpdet, 2026-12-03, re/analysis/MP_DESIGN.md): everything that keeps the
 * peers of a lockstep session identical. Inactive (stock behaviour everywhere) until mp_det_begin, inactive again after
 * mp_det_end. Evidence: re/analysis/MULTIPLAYER_PLAN.md (E1, E2/E3, "Disasters and mods in lockstep"),
 * verify/mpe1, verify/mpquake, verify/mpmods, verify/mpstep RESULTS. Results of this part: verify/mpdet/RESULTS.md.
 *
 * Parts (each logged with a "DET>" line when installed):
 *  SEEDS    every cRZRandom::Seed body (27-byte pattern) in SC3U.exe and the sim DLLs jumps to seed_stub. While active
 *           the seed is fnv1a("<MODULE>+0x<site>#<n>") ^ base, n = how many times that call site seeded since the last
 *           mp_det_begin (E1: all 21 copies pinned = byte-identical twins; twin.js hookSeeds is the reference).
 *  STATICS  global cRZRandom objects built by DLL static initializers (`push -1 / mov ecx, G / call ctor / ret`) and heap
 *           RNGs held by a global (`push -1 / call ctor / .. / mov [G], eax`) are re-seeded at begin and again at
 *           after_load (mpquake cause C, mpturn run 16).
 *  CRT      msvcrt rand() state is per thread: srand(base ^ k) on the game thread at begin, on the clock and sim threads
 *           at their first mp_det_thread() call after begin (mpturn: SIMSERV FUN_10006efd draws from it).
 *  TICKER   cGZWinTextTicker::GetNewMessageID (SC3U 0x00444b7c) numbers every news line and the sim keeps those numbers
 *           (petitions 02619041, advisors, crime). Filler news (CreateRandomMessage, calls 0x00422d48 / 0x00422de2),
 *           cheat lines (0x004218f1) and our own ui lines (mp_ticker_ui) take ids from 0x40000000 up while active; the
 *           sim's counter is set to 0x1000 at its first use after every begin. E1 finding 1 fixed instead of masked.
 *  GEOMRNG  the SIMGEOM occupant-pick RNG (global 0x100308c0, RandomUint32Uniform 0x100161a6, calls 0x10004998 /
 *           0x10004aaa / 0x10004b48) is drawn by the game thread at frame rate and by the sim thread: while active the
 *           game thread draws from a private copy, except inside mp_det_applying(1) .. (0) (commands applied at a turn
 *           boundary, the same calls on every PC). mpturn run 16.
 *  B8       SIMDSTR disaster layer ctor 0x10007978 leaves obj+0xb8 unset; Save 0x10008de8 writes it, Load never reads it
 *           back (E1 finding 2). The one call of the ctor (SIMDSTR 0x100227d9) goes through b8_ctor, which zeroes it.
 *           after_load zeroes it again on every layer of the city (covers a layer built before the hook).
 *  NETSYNC  mpquake fix A: cGZMessageServer::MessagePost (GZServiceD vtable 0x10014618 slot +0x10 = 0x10003f2a) of
 *           message 0x637C0DAB from any thread but the game thread is delivered at once with MessageSend (slot +0x0c),
 *           so the network retile after a sim-thread occupant removal (SIMGEOM 0x100134fb / 0x1001364f ->
 *           SIMNTWRK 0x10013afe) runs at the same point of the sim command on every PC, not when the frame loop drains.
 *  DSTRORD  mpquake fix B: SIMDSTR keeps disaster instances in two std::set<instance *> ordered by pointer (insert
 *           FUN_10006d6e). Every instance gets a creation serial at its insert (FUN_10007fc9, called once at
 *           0x10008195), and the two clock loops FUN_1000990e (set +0x20, vt+0x1c(1)) / FUN_100099a9 (set +0x14,
 *           vt+0x1c(0)) are replaced (their callback-table pointers 0x100326e4 / 0x100326bc) by copies that tick the
 *           same instances in serial order. The copies keep the lock / flag +0xc9 / deferred-change (FUN_10008b49)
 *           sequence of the originals byte for byte (disassembly in the functions below).
 *  LOCKMODS SC3MODS_LOCKSTEP for the session without a restart: the four mods that read it latch a flag (sc3perf
 *           TRAFFIC_DET, sc3bigcity LOCKSTEP, sc3netmod AVFSYNC, sc3simrun LOTGROW retry), so each exports
 *           <mod>_lockstep_set(on); begin turns them on before the session load, end puts back what they had.
 *  TRIPWEEK (mprejoin) SIMTRANSIT's process-wide trip-manipulator index starts at 0 for every session load.
 *  MODMAPS  (mprejoin) the crime and pollution layers' process-wide type-modifier maps are made equal to the map the
 *           city file carried, at the layer's SimulationBegin (details at modmaps_install).
 *  THREADSEED (mpjoinfix) CRT seeds per clock / sim thread at each thread's own first hook call after begin (a load
 *           replaces the sim thread; the old one-shot seed missed the new thread on PCs that were running).
 *  LOADDROP (mpjoinfix) sc3perf's queued, not yet routed trips are dropped before every session load
 *           (sc3perf_drop_queued), so the old city's trips are not routed into the loaded one.
 *  PROBE    (mpjoinfix, tests only) SC3MP_DET_PROBE=1: crime tile walk + rand() draws per thread role per boundary;
 *           SC3MP_DET_DUMP=<dir> + SC3MP_DET_DUMP_K=<lo>-<hi>: record bytes of those boundaries.
 *  DISASTER mp_det_disaster_mode(id): earthquake / fire / toxic cloud run in lockstep with NETSYNC + DSTRORD
 *           (mpquake: identical at +12 / +60); tornado, riot, UFO diverge (sprite / street actors on the game thread)
 *           and whirlpool, locusts, space debris, smite are untested: host-only, then RESYNC.
 *
 * Threads: begin / after_load / end / disaster_mode on the game thread. seed_stub, NETSYNC, DSTRORD on any thread.
 */
#include "sc3mp_int.h"
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>

#pragma comment(lib, "winmm.lib")

typedef DWORD (__fastcall *DET_TC0)(void *, void *);
typedef DWORD (__fastcall *DET_TC1)(void *, void *, DWORD);
typedef BYTE  (__fastcall *DET_TB2)(void *, void *, DWORD, DWORD);

static volatile LONG g_det_on;          /* begin .. end */
static volatile LONG g_det_apply;       /* inside mp_det_applying(1) */
static DWORD g_det_base;
static DWORD g_det_game_tid;
static int   g_det_cfg_mods = 1, g_det_cfg_netsync = 1, g_det_cfg_order = 1, g_det_cfg_savelock = 1;
/* TRACE (SC3MP_DET_TRACE=1, tests only): instance inserts, loop walks, NETSYNC deliveries, SetDisasterActive, with the
 * thread and the game day, at most g_tr_max lines of each kind per begin */
static int   g_tr, g_tr_max = 60;
static volatile LONG g_tr_ins, g_tr_loop, g_tr_ns, g_tr_sda;
static BYTE *g_det_city;
static DWORD g_rnd_tid_clock, g_rnd_tid_sim;   /* PROBE: the clock / sim thread ids (mp_det_thread) */
static const char *det_tname(void) {
    DWORD t = GetCurrentThreadId();
    return t == g_det_game_tid ? "game" : "other";
}
static long det_day(void) {
    long d = -1;
    __try { BYTE *clk = g_det_city ? *(BYTE **)(g_det_city + 0x130) : NULL; if (clk) d = *(long *)(clk + 0x4c); } __except (1) { }
    return d;
}
static DWORD det_minute(void) {   /* clock +0x5c accumulator is ms; the minute-in-day counter is not known: log acc */
    DWORD a = 0;
    __try { BYTE *clk = g_det_city ? *(BYTE **)(g_det_city + 0x130) : NULL; if (clk) a = *(DWORD *)(clk + 0x5c); } __except (1) { }
    return a;
}

static void *det_vslot(void *obj, int off) { return (*(void ***)obj)[off / 4]; }
typedef void (__fastcall *INCF_T)(BYTE **it, void *e);   /* SIMDSTR 0x10007e3d: std::set / std::map iterator ++ */
static DWORD fnv1a(const char *s) {
    DWORD h = 0x811c9dc5;
    for (; *s; s++) { h ^= (BYTE)*s; h *= 0x01000193; }
    return h;
}
static DWORD det_val(const char *key, DWORD base) {
    DWORD v = fnv1a(key) ^ base;
    return v == 0xffffffff ? 0x12345678 : v;
}
/* e8 call-site patch: the call at site goes to fn, the original target lands in *orig_out (must agree across sites) */
static int det_patch_e8(BYTE *site, void *fn, void **orig_out) {
    DWORD old, tgt;
    if (site[0] != 0xE8) return 0;
    tgt = (DWORD)(site + 5) + *(LONG *)(site + 1);
    if (tgt == (DWORD)fn) return 1;
    if (*orig_out && tgt != (DWORD)*orig_out) return 0;
    *orig_out = (void *)tgt;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(LONG *)(site + 1) = (LONG)((DWORD)fn - (DWORD)(site + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}
/* data pointer patch (vtable / callback table): *slot must hold want */
static int det_patch_ptr(DWORD *slot, DWORD want, void *fn) {
    DWORD old;
    if (*slot == (DWORD)fn) return 1;
    if (*slot != want) return 0;
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *slot = (DWORD)fn;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

/* ------------------------------------------------------------------ SEEDS (ported from mpturn's temporary block) */
static const BYTE k_seed_pat[27] = { 0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xf8, 0xff, 0x8b, 0xf1, 0x75, 0x06, 0xff, 0x15, 0, 0, 0, 0,
                                     0x89, 0x06, 0x89, 0x46, 0x04, 0x5e, 0xc2, 0x04, 0x00 };
static DWORD (WINAPI *g_tgt)(void);
static CRITICAL_SECTION g_seedcs;
typedef struct { DWORD site; DWORD n; } SeedSite;
static SeedSite g_sites[1024];
static int g_nsites, g_seed_hooks;
static DWORD g_seed_calls;
static DWORD __stdcall seed_value(DWORD arg, DWORD *at) {
    DWORD site = at[0], n = 0, rva;
    char key[96], path[MAX_PATH], *s;
    HMODULE m = NULL;
    int i;
    if (!g_det_on) return arg == 0xffffffff ? g_tgt() : arg;
    /* reached through cRZRandom::cRZRandom (push esi / push arg / call Seed / and [esi+8],0): key on the ctor's caller */
    __try { if (*(DWORD *)site == 0x00086683) site = at[3]; } __except (1) { }
    EnterCriticalSection(&g_seedcs);
    for (i = 0; i < g_nsites; i++) if (g_sites[i].site == site) break;
    if (i == g_nsites && g_nsites < 1024) { g_sites[i].site = site; g_sites[i].n = 0; g_nsites++; }
    if (i < 1024) n = g_sites[i].n++;
    g_seed_calls++;
    LeaveCriticalSection(&g_seedcs);
    path[0] = 0;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)site, &m) && m)
        GetModuleFileNameA(m, path, sizeof(path));
    s = strrchr(path, '\\');
    s = s ? s + 1 : path;
    CharUpperA(s);
    rva = m ? site - (DWORD)m : site;
    _snprintf(key, sizeof(key), "%s+0x%lx#%lu", s, rva, n);
    key[sizeof(key) - 1] = 0;
    return det_val(key, g_det_base);
}
/* replaces the whole Seed body: thiscall(this = ecx, seed), writes +0 and +4, ret 4 */
static __declspec(naked) void seed_stub(void) {
    __asm {
        push ecx
        lea eax, [esp + 4]
        push eax
        push dword ptr [esp + 12]
        call seed_value
        pop ecx
        mov [ecx], eax
        mov [ecx + 4], eax
        ret 4
    }
}
static int det_module_wanted(const char *n) {
    char u[MAX_PATH];
    lstrcpynA(u, n, sizeof(u));
    CharUpperA(u);
    return !strncmp(u, "SIM", 3) || !strncmp(u, "STRTSIM", 7) || !strcmp(u, "AUDIO.DLL") || !strcmp(u, "SCENARIO.DLL") ||
           !strcmp(u, "SC3U.EXE");
}
static void seed_hook_module(BYTE *base, const char *name) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    int i, found = 0;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sh++) {
        BYTE *p, *e;
        if (!(sh->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        p = base + sh->VirtualAddress;
        e = p + sh->Misc.VirtualSize - sizeof(k_seed_pat);
        for (; p < e; p++) {
            int j;
            DWORD old;
            if (p[0] != 0x8b || p[1] != 0x44) continue;
            for (j = 0; j < 27; j++) if ((j < 14 || j > 17) && p[j] != k_seed_pat[j]) break;
            if (j < 27) continue;
            if (VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) {
                p[0] = 0xE9;
                *(LONG *)(p + 1) = (LONG)((BYTE *)seed_stub - (p + 5));
                VirtualProtect(p, 5, old, &old);
                FlushInstructionCache(GetCurrentProcess(), p, 5);
                found++; g_seed_hooks++;
            }
        }
    }
    if (found) mp_log("DET> SEEDS %s: %d Seed bod%s hooked", name, found, found == 1 ? "y" : "ies");
}
/* calls fn(base, name) for SC3U.exe and every sim module loaded from the game's Apps folder */
static int det_for_modules(int (*fn)(BYTE *, const char *, DWORD), DWORD arg, int *nmods) {
    HANDLE snap;
    MODULEENTRY32 me;
    char exedir[MAX_PATH], *s;
    int total = 0;
    if (nmods) *nmods = 0;
    GetModuleFileNameA(NULL, exedir, sizeof(exedir));
    if ((s = strrchr(exedir, '\\')) != NULL) *s = 0;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    me.dwSize = sizeof(me);
    if (snap != INVALID_HANDLE_VALUE && Module32First(snap, &me)) {
        do {
            char d[MAX_PATH];
            int n = 0;
            lstrcpynA(d, me.szExePath, sizeof(d));
            if ((s = strrchr(d, '\\')) != NULL) *s = 0;
            if (lstrcmpiA(d, exedir) || !det_module_wanted(me.szModule)) continue;
            __try { n = fn(me.modBaseAddr, me.szModule, arg); } __except (1) { n = 0; mp_log("DET> %s: module scan threw", me.szModule); }
            if (n) { total += n; if (nmods) (*nmods)++; }
        } while (Module32Next(snap, &me));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    return total;
}
static int seed_hook_cb(BYTE *base, const char *name, DWORD unused) { (void)unused; seed_hook_module(base, name); return 0; }
static void seed_install(void) {
    static int done;
    if (done) return;
    done = 1;
    InitializeCriticalSection(&g_seedcs);
    g_tgt = (DWORD (WINAPI *)(void))GetProcAddress(LoadLibraryA("winmm.dll"), "timeGetTime");
    det_for_modules(seed_hook_cb, 0, NULL);
    mp_log("DET> SEEDS %d Seed bodies hooked (stock behaviour while no session runs)", g_seed_hooks);
}

/* ------------------------------------------------------------------ STATICS */
static const BYTE k_rz_ctor[22] = { 0x56, 0x8b, 0xf1, 0xff, 0x74, 0x24, 0x08, 0xe8, 0x0a, 0x00, 0x00, 0x00, 0x83, 0x66, 0x08, 0x00,
                                    0x8b, 0xc6, 0x5e, 0xc2, 0x04, 0x00 };
static int pin_statics_module(BYTE *base, const char *name, DWORD pbase) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    int i, n = 0;
    char up[64];
    lstrcpynA(up, name, sizeof(up));
    CharUpperA(up);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sh++) {
        BYTE *p, *e;
        if (!(sh->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        p = base + sh->VirtualAddress;
        e = p + sh->Misc.VirtualSize - 27;
        for (; p < e; p++) {
            BYTE *tgt;
            DWORD *g, v;
            char key[96];
            /* heap RNGs held by a global pointer: `push -1 / call ctor / ... / mov [G], eax` within 20 bytes, built once
             * per process by cISC3CityLayer::StaticInit (SIMGEOM 0x100022e1 -> [0x10030934], 0x1000ba5e -> [0x1003099c],
             * SIMTRANSIT 0x10003b3b -> [0x1001fd6c]) (mpturn run 16) */
            if (p[0] == 0x6a && p[1] == 0xff && p[2] == 0xe8) {
                BYTE *ct = p + 7 + *(LONG *)(p + 3);
                int j;
                if (!IsBadReadPtr(ct, 22) && !memcmp(ct, k_rz_ctor, 22)) {
                    for (j = 7; j < 27; j++) if (p[j] == 0xa3) break;
                    if (j < 27) {
                        DWORD **gp = *(DWORD ***)(p + j + 1), *obj;
                        if (!IsBadReadPtr(gp, 4) && (obj = *gp) != NULL && !IsBadWritePtr(obj, 12)) {
                            _snprintf(key, sizeof(key), "%s+0x%lx#heap", up, (DWORD)(p - base));
                            key[sizeof(key) - 1] = 0;
                            v = det_val(key, pbase);
                            obj[0] = v; obj[1] = v; obj[2] = 0;
                            n++;
                        }
                    }
                }
                continue;
            }
            /* static initializer: push -1 / mov ecx, G / call ctor / ret (mpquake: SIMGEOM 0x1000428d -> 0x100308c0) */
            if (p[0] != 0x6a || p[1] != 0xff || p[2] != 0xb9 || p[7] != 0xe8 || p[12] != 0xc3) continue;
            tgt = p + 12 + *(LONG *)(p + 8);
            if (IsBadReadPtr(tgt, 22) || memcmp(tgt, k_rz_ctor, 22)) continue;
            g = *(DWORD **)(p + 3);
            if (IsBadWritePtr(g, 12)) continue;
            _snprintf(key, sizeof(key), "%s+0x%lx#static", up, (DWORD)(p - base));
            key[sizeof(key) - 1] = 0;
            v = det_val(key, pbase);
            g[0] = v; g[1] = v; g[2] = 0;   /* what Seed writes (+0, +4) and what the ctor leaves (+8) */
            n++;
        }
    }
    return n;
}
/* DSTRTYPES (mpdet diag2): the SIMDSTR disaster TYPE objects, children of the global registry std::map DAT_1003a7b8
 * (the disaster message 0x6373D4E2 is dispatched through it: cISC3CityLayer::DoMessage 0x1000819d -> FUN_10007668 ->
 * node+0x18 -> vt+0x28), live for the whole process and each builds a cRZRandom member with Seed(-1) = timeGetTime in
 * its constructor (`push -1 / lea ecx, [esi + off] / call 0x10022b70`). No such Seed site runs after a session begins
 * (diag2 seed-site dump: SIMDSTR only +0x79e9, the layer), so the member kept a per-process seed and the two games'
 * earthquakes drew different damage from their first minute. Each live child is re-seeded at its member offset, found
 * by the vtable its constructor installs (offline disassembly of the 11 constructors, table below). */
/* The registry node (+0x18) holds the object's second interface, object + 0x0c (diag3: the earthquake's entry carries
 * vtable +0x321c4, which cls4's constructor writes at [esi + 0xc]). Columns: vtable at object + 0x0c, primary vtable at
 * object + 0 (checked before any write), RNG member offset, constructor rva. Registry keys seen (diag3): earthquake
 * 42963812 = cls4, tornado 02963821 = cls3, riot 4296380E = cls5, toxic 22963800, whirlpool 13873254 = cls9, locusts
 * 13873255 = cls10, space debris 13873256 = cls11, fire 621CDA33 = cls2, UFO E2963828 = cls6, C4C90997 = cls7. */
static const DWORD k_dstr_types[][4] = {
    { 0x321c4, 0x321f4, 0x50, 0x121c }, { 0x323ec, 0x3241c, 0x38, 0x51e2 }, { 0x32868, 0x32898, 0x40, 0xa325 },
    { 0x32be8, 0x32c18, 0x48, 0xd0d1 }, { 0x32d6c, 0x32d9c, 0x50, 0xf036 }, { 0x32ee8, 0x32f18, 0x50, 0x106fe },
    { 0x330a0, 0x330d0, 0x30, 0x12de1 }, { 0x33224, 0x33254, 0x30, 0x14d61 }, { 0x3341c, 0x3344c, 0x48, 0x17c9a },
    { 0x33590, 0x335c0, 0x50, 0x1bd9d }, { 0x33710, 0x33740, 0x40, 0x1eddd },
};
static int reseed_dstr_types(DWORD pbase) {
    BYTE *ds = (BYTE *)GetModuleHandleA("SIMDSTR.DLL"), *hdr, *n;
    int k = 0, unknown = 0, guard = 0;
    char un[200];
    int ul = 0;
    un[0] = 0;
    if (!ds) return 0;
    __try {
        hdr = *(BYTE **)(ds + 0x3a7b8);
        n = hdr ? *(BYTE **)(hdr + 8) : NULL;
        while (n && n != hdr && guard++ < 256) {
            BYTE *obj = *(BYTE **)(n + 0x18);
            DWORD vt = obj ? *(DWORD *)obj - (DWORD)ds : 0;
            int i;
            for (i = 0; i < (int)(sizeof(k_dstr_types) / sizeof(k_dstr_types[0])); i++)
                if (k_dstr_types[i][0] == vt && *(DWORD *)(obj - 0xc) - (DWORD)ds == k_dstr_types[i][1]) break;
            if (i < (int)(sizeof(k_dstr_types) / sizeof(k_dstr_types[0]))) {
                char key[64];
                DWORD v, *r = (DWORD *)(obj - 0xc + k_dstr_types[i][2]);
                _snprintf(key, sizeof(key), "SIMDSTR.DLL+0x%lx#type", k_dstr_types[i][3]);
                key[sizeof(key) - 1] = 0;
                v = det_val(key, pbase);
                r[0] = v; r[1] = v; r[2] = 0;
                k++;
            } else {
                unknown++;
                if (ul < 170) ul += _snprintf(un + ul, sizeof(un) - ul, " %08lX:+0x%lx", *(DWORD *)(n + 0x10), vt);
            }
            ((INCF_T)(ds + 0x7e3d))(&n, NULL);
        }
    } __except (1) { mp_log("DET> DSTRTYPES registry walk threw"); }
    un[sizeof(un) - 1] = 0;
    mp_log("DET> DSTRTYPES %d disaster type RNG(s) re-seeded, %d registry child(ren) with another vtable%s", k, unknown, un);
    return k;
}
static void pin_statics(DWORD pbase) {
    int mods = 0, total = det_for_modules(pin_statics_module, pbase, &mods);
    mp_log("DET> STATICS %d global cRZRandom objects in %d modules re-seeded (static initializers + heap objects held by globals)", total, mods);
    reseed_dstr_types(pbase ^ 0x2545f491u);
}

/* ------------------------------------------------------------------ CRT rand() per thread
 * THREADSEED (stream mpjoinfix): msvcrt keeps rand()'s state per thread, and a session load replaces the sim thread (a new
 * scheduler, a new thread: msvcrt starts it at seed 1). The one-shot "first call after begin" seed then landed on the
 * thread of the city being replaced whenever that thread still ran commands after begin (a PC whose city was running:
 * the host and the guests already in the session), and on the new thread only on a PC whose old city was idle (a late
 * joiner). mpjoinfix base2: in the join epoch the sim thread drew the same 27 values by boundary 5 on all three PCs with a
 * different stream on the newcomer, and SIMSERV's crime tile walk (iterator at layer +0x58, reshuffled with rand() by
 * FUN_10006efd at the end of each 40-day pass, called from FUN_10007b4e) took a different order there: crime record
 * 206c6e7c:20a7ae7f differed at the pass end (boundary 14 / 15). Now every clock / sim thread is seeded at its own first
 * hook call after begin (keyed by thread id), so the new thread starts from the same seed on every peer.
 * SC3MP_DET_THREADSEED=0 = the old one-shot (tests only). */
static volatile LONG g_srand_clock, g_srand_sim;   /* SC3MP_DET_THREADSEED=0: the old one-shot flags */
static DWORD g_tls_seed[2] = { TLS_OUT_OF_INDEXES, TLS_OUT_OF_INDEXES };   /* per thread: the begin # it was seeded in */
static int   g_det_cfg_thrseed = 1;
static volatile LONG g_thrseed_n;
static LONG  g_det_begins;
static void crt_srand(DWORD v) {
    static void (__cdecl *f)(unsigned);
    if (!f) f = (void (__cdecl *)(unsigned))GetProcAddress(GetModuleHandleA("MSVCRT.DLL"), "srand");
    if (f) f(v);
}
static void thr_seed(int role, volatile LONG *pending, DWORD v, const char *what) {
    DWORD t = GetCurrentThreadId();
    if (g_det_cfg_thrseed && g_tls_seed[role] != TLS_OUT_OF_INDEXES) {
        LONG gen = g_det_begins;
        if ((LONG)(LONG_PTR)TlsGetValue(g_tls_seed[role]) == gen) return;
        TlsSetValue(g_tls_seed[role], (void *)(LONG_PTR)gen);
    } else if (!*pending || !InterlockedExchange(pending, 0)) return;
    crt_srand(v);
    if (InterlockedIncrement(&g_thrseed_n) <= 64) mp_log("DET> THREADSEED %s thread %04lx seeded for begin #%ld", what, t, g_det_begins);
}
void mp_det_thread(int which) {
    if (which == MP_DET_CLOCK) g_rnd_tid_clock = GetCurrentThreadId(); else if (which == MP_DET_SIM) g_rnd_tid_sim = GetCurrentThreadId();
    if (!g_det_on) return;
    if (which == MP_DET_CLOCK) thr_seed(0, &g_srand_clock, g_det_base ^ 0xbb67ae85u, "clock");
    else if (which == MP_DET_SIM) thr_seed(1, &g_srand_sim, g_det_base ^ 0x3c6ef372u, "sim");
}

/* ------------------------------------------------------------------ TICKER ids (mpturn run 17, E1 finding 1) */
static void *g_gid_orig;
static volatile LONG g_ui_ticker_depth, g_gid_ui = 0x40000000, g_gid_reset;
void mp_ticker_ui(int on) { if (on) InterlockedIncrement(&g_ui_ticker_depth); else InterlockedDecrement(&g_ui_ticker_depth); }
static DWORD __fastcall gid_hook(BYTE *tk, void *e) {
    DWORD ra = (DWORD)_ReturnAddress() - (DWORD)GetModuleHandleA(NULL);
    /* filler news 0x00422d48 / 0x00422de2, cheat line 0x004218f1, our ui lines: their own range */
    if (g_det_on && (g_ui_ticker_depth > 0 || ra == 0x22d4d || ra == 0x22de7 || ra == 0x218f6))
        return (DWORD)InterlockedIncrement(&g_gid_ui);
    if (g_det_on && InterlockedExchange(&g_gid_reset, 0)) *(DWORD *)(tk + 0xf8) = 0x1000;
    return ((DET_TC0)g_gid_orig)(tk, e);
}
static int gid_install(void) {
    static const DWORD sites[7] = { 0x215a2, 0x218f1, 0x21cf8, 0x22d48, 0x22de2, 0x447b5, 0x4483e };   /* all calls of 0x00444b7c */
    BYTE *exe = (BYTE *)GetModuleHandleA(NULL);
    int i, ok = 1;
    for (i = 0; i < 7; i++) ok &= det_patch_e8(exe + sites[i], (void *)gid_hook, &g_gid_orig);
    if (g_gid_orig != (void *)(exe + 0x44b7c)) ok = 0;
    mp_log("DET> TICKER id split (filler / cheat / ui lines in their own range, sim ids from 0x1000 per load): %s", ok ? "ok" : "FAILED");
    return ok;
}

/* ------------------------------------------------------------------ GEOMRNG (mpturn run 16) */
static BYTE  g_priv_rng[16];
static void *g_rng_orig;
static DWORD __fastcall geom_rng_hook(BYTE *rng, void *e, DWORD n) {
    if (g_det_on && !g_det_apply && GetCurrentThreadId() == g_det_game_tid) rng = g_priv_rng;
    return ((DET_TC1)g_rng_orig)(rng, e, n);
}
static int geom_rng_install(void) {
    HMODULE g = GetModuleHandleA("SIMGEOM.DLL");
    int ok = 1;
    if (!g) return 0;
    ok &= det_patch_e8((BYTE *)g + 0x4998, (void *)geom_rng_hook, &g_rng_orig);
    ok &= det_patch_e8((BYTE *)g + 0x4aaa, (void *)geom_rng_hook, &g_rng_orig);
    ok &= det_patch_e8((BYTE *)g + 0x4b48, (void *)geom_rng_hook, &g_rng_orig);
    if (g_rng_orig != (void *)((BYTE *)g + 0x161a6)) ok = 0;
    memcpy(g_priv_rng, (BYTE *)g + 0x308c0, 12);
    mp_log("DET> GEOMRNG SIMGEOM occupant-pick RNG split (game thread private, sim thread global): %s", ok ? "ok" : "FAILED");
    return ok;
}
void mp_det_applying(int on) { InterlockedExchange(&g_det_apply, on ? 1 : 0); }

/* ------------------------------------------------------------------ B8 (E1 finding 2) */
static void *g_b8_orig;
static LONG g_b8_n;
static BYTE *__fastcall b8_ctor(BYTE *obj, void *e) {
    BYTE *r = (BYTE *)((DET_TC0)g_b8_orig)(obj, e);
    if (g_det_on && obj) { *(DWORD *)(obj + 0xb8) = 0; g_b8_n++; }
    return r;
}
/* the city's layer vector (city +0x94 .. +0x98) holds obj+4 for the disaster layer; its Save slot vt+0x28 = 0x10008de8 */
static int b8_zero_city(BYTE *city) {
    HMODULE ds = GetModuleHandleA("SIMDSTR.DLL");
    BYTE **lb, **le, **p;
    int n = 0;
    if (!ds || !city) return 0;
    __try {
        lb = *(BYTE ***)(city + 0x94); le = *(BYTE ***)(city + 0x98);
        for (p = lb; p < le; p++) {
            BYTE *l = *p;
            if (l && !IsBadReadPtr(l, 0xb8) && *(DWORD *)l == (DWORD)ds + 0x32558) { *(DWORD *)(l + 0xb4) = 0; n++; }   /* vtable 0x10032558: its Save slot may be SAVEORD's */
        }
    } __except (1) { }
    return n;
}

/* ------------------------------------------------------------------ NETSYNC (mpquake fix A) */
static void *g_post_orig;
static DWORD *g_send_slot;   /* vtable slot +0x0c MessageSend: called through the slot, so a wrapper there (mpturn's) still sees it */
static volatile LONG g_ns_synced, g_ns_posted;
static BYTE __fastcall ns_post(BYTE *srv, void *e, DWORD *msg, DWORD flag) {
    DWORD t = 0;
    __try { if (msg) t = msg[0]; } __except (1) { }
    if ((t == 0x62A343A0u || t == 0x42A343A0u) && g_det_on && dis_drop_post(msg)) return 1;   /* mpdis2 TORNSIM (sc3mp_dis.c) */
    if (t == 0x637C0DABu && g_det_on && g_det_cfg_netsync) {
        if (GetCurrentThreadId() != g_det_game_tid) {
            if (g_tr && InterlockedIncrement(&g_tr_ns) <= g_tr_max)
                mp_log("DETTR> netsync rect %08lX %08lX tid %04lx day %ld", msg[2], msg[3], GetCurrentThreadId(), det_day());
            InterlockedIncrement(&g_ns_synced);
            return (BYTE)((DET_TC1)*g_send_slot)(srv, e, (DWORD)msg);   /* MessageSend: delivered now, on this thread */
        }
        InterlockedIncrement(&g_ns_posted);
    }
    return ((DET_TB2)g_post_orig)(srv, e, (DWORD)msg, flag);
}
static int netsync_install(void) {
    BYTE *gz = (BYTE *)GetModuleHandleA("GZServiceD.dll");
    DWORD *vt;
    if (!gz) return 0;
    vt = (DWORD *)(gz + 0x14618);   /* cGZMessageServer vtable (sc3resize / sc3simrun / sc3undo check the same address) */
    g_send_slot = &vt[3];
    g_post_orig = (void *)(gz + 0x3f2a);
    if (!det_patch_ptr(&vt[4], (DWORD)gz + 0x3f2a, (void *)ns_post)) { mp_log("DET> NETSYNC slot +0x10 is not the shipped MessagePost - off"); return 0; }
    mp_log("DET> NETSYNC MessagePost 0x637C0DAB from non-game threads -> MessageSend (mpquake fix A)");
    return 1;
}

/* ------------------------------------------------------------------ DSTRORD (mpquake fix B) */
#define SER_CAP (1u << 15)
typedef struct { DWORD key, ser; } SerEnt;
static SerEnt *g_ser;
static DWORD g_ser_used, g_ser_next, g_ser_missing, g_ser_rebuilds;
static CRITICAL_SECTION g_sercs;
static void *g_ins_orig;              /* SIMDSTR 0x10007fc9 */
static BYTE *g_ds;                    /* SIMDSTR.DLL */
static BYTE *g_ds_layer;              /* last layer seen at an insert (for a table rebuild) */
static DWORD g_loops, g_loops_moved;
typedef BYTE (__fastcall *LOOPF)(BYTE *self, void *e, DWORD arg);
static LOOPF g_loop20_orig, g_loop14_orig;
static DWORD *ser_find(DWORD key, int add) {
    DWORD h = (key >> 3) * 2654435761u, i;
    for (i = 0; i < SER_CAP; i++) {
        SerEnt *s = &g_ser[(h + i) & (SER_CAP - 1)];
        if (s->key == key) return &s->ser;
        if (!s->key) {
            if (!add) return NULL;
            s->key = key; g_ser_used++;
            return &s->ser;
        }
    }
    return NULL;
}
/* in-order walk of a std::set<instance *> (SGI tree: header +8 leftmost, node +0x10 value), with the game's own
 * iterator increment SIMDSTR 0x10007e3d (thiscall on &it, used by both loops) */
typedef void (__fastcall *INCF)(BYTE **it, void *e);
static int set_collect(BYTE *header, DWORD *out, int cap) {
    BYTE *n = *(BYTE **)(header + 8);
    int k = 0;
    while (n != header && k < cap) {
        out[k++] = *(DWORD *)(n + 0x10);
        ((INCF)(g_ds + 0x7e3d))(&n, NULL);
    }
    return k;
}
static void ser_rebuild(BYTE *layer) {   /* g_sercs held: keep only the instances still in either set */
    static DWORD live[8192];
    static SerEnt old[SER_CAP];
    int n = 0, i;
    memcpy(old, g_ser, sizeof(old));
    memset(g_ser, 0, SER_CAP * sizeof(SerEnt));
    g_ser_used = 0;
    __try {
        n = set_collect(*(BYTE **)(layer + 0x14), live, 8192);
        n += set_collect(*(BYTE **)(layer + 0x20), live + n, 8192 - n);
    } __except (1) { }
    for (i = 0; i < n; i++) {
        DWORD h = (live[i] >> 3) * 2654435761u, j;
        for (j = 0; j < SER_CAP; j++) {
            SerEnt *s = &old[(h + j) & (SER_CAP - 1)];
            if (s->key == live[i]) { *ser_find(live[i], 1) = s->ser; break; }
            if (!s->key) break;
        }
    }
    g_ser_rebuilds++;
}
/* mpdis2: an instance's disaster type id. Every SIMDSTR instance class but fire answers vt+0x20 with `mov eax, id; ret`
 * (b8 <id> c3), read from the PE: earthquake 0x100322c8 -> 0x42963812, riot 0x10032c98 -> 0x4296380E, locusts 0x1003290c,
 * smite 0x10032e14, debris 0x10032fac, tornado 0x1003314c, toxic 0x100332c8, UFO 0x100334bc, whirlpool 0x10033638.
 * Fire (0x10034024, vt+0x20 = 0x1002d0d8) is not a constant: 0 (fire runs in lockstep anyway). */
static DWORD det_inst_type(DWORD inst) {
    DWORD id = 0;
    __try {
        BYTE *f = *(BYTE **)(*(BYTE **)inst + 0x20);
        if (f[0] == 0xb8 && f[5] == 0xc3) id = *(DWORD *)(f + 1);
    } __except (1) { id = 0; }
    return id;
}
/* thiscall(layer, instance): AddRef + insert into set +0x14. Every new instance passes here (one caller, 0x10008195). */
static void __fastcall ins_hook(BYTE *layer, void *e, DWORD inst) {
    if (g_det_on) {
        EnterCriticalSection(&g_sercs);
        g_ds_layer = layer;
        if (g_ser_used > SER_CAP / 2) ser_rebuild(layer);
        { DWORD *s = ser_find(inst, 1); if (s) *s = ++g_ser_next; }
        LeaveCriticalSection(&g_sercs);
        if (g_tr && InterlockedIncrement(&g_tr_ins) <= g_tr_max)
            mp_log("DETTR> insert #%lu inst %08lX vt %08lX %s tid %04lx day %ld acc %lu", g_ser_next, inst, inst ? *(DWORD *)inst : 0,
                   det_tname(), GetCurrentThreadId(), det_day(), det_minute());
    }
    ((DET_TC1)g_ins_orig)(layer, e, inst);
    if (g_det_on && inst) {   /* mpdis2: a host-only type the sim started by itself (random) -> host-only mode everywhere */
        static LONG logged;
        DWORD id = det_inst_type(inst);
        int mode = id ? mp_det_disaster_mode(id) : 0;
        if (InterlockedIncrement(&logged) <= 200)
            mp_log("DET> disaster instance #%lu: type 0x%08lX (%s), day %ld", g_ser_next, id,
                   !id ? "fire or unknown" : mode == MP_DET_HOST_ONLY ? "host-only" : "lockstep", det_day());
        if (mode == MP_DET_HOST_ONLY) turn_hostonly_auto(id);
    }
}
static int ser_cmp(const void *a, const void *b) {
    DWORD x = ((const DWORD *)a)[1], y = ((const DWORD *)b)[1];
    return x < y ? -1 : x > y;
}
typedef void (__fastcall *LOCKF)(BYTE *lk, void *e);
/* the walk of either loop, in serial order. g_sercs is not held during the ticks (an instance tick can insert). */
static void walk_ordered(BYTE *L, int setoff, DWORD arg) {
    DWORD stackbuf[2 * 256], *pairs = stackbuf;
    DWORD vals[256], *v = vals;
    int n, i, cap = 256, moved = 0;
    BYTE *header = *(BYTE **)(L + setoff);
    /* count first, so a big set (UFO: ~2,000 changes) gets a heap buffer */
    {   BYTE *nd = *(BYTE **)(header + 8);
        int c = 0;
        while (nd != header) { c++; ((INCF)(g_ds + 0x7e3d))(&nd, NULL); }
        if (c > cap) {
            cap = c;
            v = (DWORD *)HeapAlloc(GetProcessHeap(), 0, cap * sizeof(DWORD));
            pairs = (DWORD *)HeapAlloc(GetProcessHeap(), 0, 2 * cap * sizeof(DWORD));
            if (!v || !pairs) {   /* no memory: the stock order (logged) */
                if (v && v != vals) HeapFree(GetProcessHeap(), 0, v);
                if (pairs && pairs != stackbuf) HeapFree(GetProcessHeap(), 0, pairs);
                mp_log("DET> DSTRORD no memory for %d instances: stock order this tick", c);
                v = vals; pairs = stackbuf; cap = 0;
            }
        }
    }
    n = cap ? set_collect(header, v, cap) : 0;
    EnterCriticalSection(&g_sercs);
    for (i = 0; i < n; i++) {
        DWORD *s = ser_find(v[i], 0);
        pairs[2 * i] = v[i];
        if (!s) { s = ser_find(v[i], 1); if (s) *s = 0x80000000u + (++g_ser_missing); }
        pairs[2 * i + 1] = s ? *s : 0xffffffffu;
    }
    LeaveCriticalSection(&g_sercs);
    qsort(pairs, n, 2 * sizeof(DWORD), ser_cmp);
    for (i = 0; i < n; i++) if (pairs[2 * i] != v[i]) moved = 1;
    g_loops++; if (moved) g_loops_moved++;
    if (g_tr && n && InterlockedIncrement(&g_tr_loop) <= g_tr_max) {
        char ord[200];
        int l = 0, j;
        for (j = 0; j < n && l < 180; j++) l += _snprintf(ord + l, sizeof(ord) - l, " %lu", pairs[2 * j + 1]);
        ord[sizeof(ord) - 1] = 0;
        mp_log("DETTR> loop set+0x%x arg %lu: %d instance(s)%s, serials%s, %s tid %04lx day %ld acc %lu", setoff, arg, n,
               moved ? " REORDERED" : "", ord, det_tname(), GetCurrentThreadId(), det_day(), det_minute());
    }
    if (!cap) {   /* fallback: the stock walk */
        BYTE *nd = *(BYTE **)(header + 8);
        while (nd != header) {
            BYTE *cur = nd;
            ((INCF)(g_ds + 0x7e3d))(&nd, NULL);
            ((DET_TC1)det_vslot(*(void **)(cur + 0x10), 0x1c))(*(void **)(cur + 0x10), NULL, arg);
        }
    } else {
        for (i = 0; i < n; i++) ((DET_TC1)det_vslot((void *)pairs[2 * i], 0x1c))((void *)pairs[2 * i], NULL, arg);
    }
    if (v != vals) HeapFree(GetProcessHeap(), 0, v);
    if (pairs != stackbuf) HeapFree(GetProcessHeap(), 0, pairs);
}
/* FUN_1000990e (callback table 0x100326e4), self+8 = layer L, lock object at L+0xe0 (vt+4 lock, vt+8 unlock):
 *   lock; if (L[0xc9]) { unlock; return 1 }  L[0xc9] = 1; unlock; walk set +0x20 vt+0x1c(1); FUN_10008b49(L);
 *   L[0xc9] = 0; return 1                                                  (no re-lock around the clear: as shipped) */
static BYTE __fastcall loop20(BYTE *self, void *e, DWORD arg) {
    BYTE *L, *lk;
    if (!g_det_on || !g_det_cfg_order) return g_loop20_orig(self, e, arg);
    L = *(BYTE **)(self + 8); lk = L + 0xe0;
    ((LOCKF)det_vslot(lk, 4))(lk, NULL);
    if (L[0xc9]) { ((LOCKF)det_vslot(lk, 8))(lk, NULL); return 1; }
    L[0xc9] = 1;
    ((LOCKF)det_vslot(lk, 8))(lk, NULL);
    walk_ordered(L, 0x20, 1);
    ((void (__fastcall *)(BYTE *, void *))(g_ds + 0x8b49))(*(BYTE **)(self + 8), NULL);
    (*(BYTE **)(self + 8))[0xc9] = 0;
    return 1;
}
/* FUN_100099a9 (callback table 0x100326bc):
 *   lock; L[0xc9] = 1; unlock; walk set +0x14 vt+0x1c(0); FUN_10008b49(L); lock; L[0xc9] = 0; unlock; return 1 */
static BYTE __fastcall loop14(BYTE *self, void *e, DWORD arg) {
    BYTE *L, *lk;
    if (!g_det_on || !g_det_cfg_order) return g_loop14_orig(self, e, arg);
    L = *(BYTE **)(self + 8); lk = L + 0xe0;
    ((LOCKF)det_vslot(lk, 4))(lk, NULL);
    L[0xc9] = 1;
    ((LOCKF)det_vslot(lk, 8))(lk, NULL);
    walk_ordered(*(BYTE **)(self + 8), 0x14, 0);
    ((void (__fastcall *)(BYTE *, void *))(g_ds + 0x8b49))(*(BYTE **)(self + 8), NULL);
    L = *(BYTE **)(self + 8); lk = L + 0xe0;
    ((LOCKF)det_vslot(lk, 4))(lk, NULL);
    L[0xc9] = 0;
    ((LOCKF)det_vslot(lk, 8))(lk, NULL);
    return 1;
}
/* SAVEORD (mpdet diag5): the layer's Save (cISC3CityLayer vt+0x28 = SIMDSTR 0x10008de8, vtable 0x10032558 on the
 * interface at layer + 4)
 * writes the instance lists by walking the same two pointer-ordered sets (fire tiles: section e1f6abe2:621cda33,
 * SIMDSTR 0x10005917, through the layer's enumerator). Same instances, per-process order: the record differed while fires
 * burned, and again right after both PCs loaded the same file. During the Save the instance pointers in the tree nodes
 * (+0x10) are permuted into creation order and written back afterwards (fix.js's permute, here around the Save: nothing
 * looks the sets up by pointer while a held sim is being saved). The hash (mphash) calls the same Save. */
typedef DWORD (__fastcall *SAVEF)(BYTE *self, void *e, DWORD a, DWORD b);
static SAVEF g_save_orig;
static volatile LONG g_saves_permuted;
static int permute_set(BYTE *header, BYTE ***nodes_out, DWORD **vals_out) {
    BYTE *nd;
    int n = 0, i, moved = 0;
    BYTE **nodes;
    DWORD *vals, *pairs;
    *nodes_out = NULL; *vals_out = NULL;
    for (nd = *(BYTE **)(header + 8); nd != header && n < 100000; n++) ((INCF)(g_ds + 0x7e3d))(&nd, NULL);
    if (n < 2) return 0;
    nodes = (BYTE **)HeapAlloc(GetProcessHeap(), 0, n * sizeof(BYTE *));
    vals = (DWORD *)HeapAlloc(GetProcessHeap(), 0, n * sizeof(DWORD));
    pairs = (DWORD *)HeapAlloc(GetProcessHeap(), 0, 2 * n * sizeof(DWORD));
    if (!nodes || !vals || !pairs) {
        if (nodes) HeapFree(GetProcessHeap(), 0, nodes);
        if (vals) HeapFree(GetProcessHeap(), 0, vals);
        if (pairs) HeapFree(GetProcessHeap(), 0, pairs);
        return 0;
    }
    for (i = 0, nd = *(BYTE **)(header + 8); i < n; i++) { nodes[i] = nd; vals[i] = *(DWORD *)(nd + 0x10); ((INCF)(g_ds + 0x7e3d))(&nd, NULL); }
    EnterCriticalSection(&g_sercs);
    for (i = 0; i < n; i++) {
        DWORD *sp = ser_find(vals[i], 0);
        if (!sp) { sp = ser_find(vals[i], 1); if (sp) *sp = 0x80000000u + (++g_ser_missing); }
        pairs[2 * i] = vals[i]; pairs[2 * i + 1] = sp ? *sp : 0xffffffffu;
    }
    LeaveCriticalSection(&g_sercs);
    qsort(pairs, n, 2 * sizeof(DWORD), ser_cmp);
    for (i = 0; i < n; i++) if (pairs[2 * i] != vals[i]) { *(DWORD *)(nodes[i] + 0x10) = pairs[2 * i]; moved = 1; }
    HeapFree(GetProcessHeap(), 0, pairs);
    if (!moved) { HeapFree(GetProcessHeap(), 0, nodes); HeapFree(GetProcessHeap(), 0, vals); return 0; }
    *nodes_out = nodes; *vals_out = vals;
    return n;
}
static void unpermute_set(BYTE **nodes, DWORD *vals, int n) {
    int i;
    if (!nodes) return;
    for (i = 0; i < n; i++) *(DWORD *)(nodes[i] + 0x10) = vals[i];
    HeapFree(GetProcessHeap(), 0, nodes); HeapFree(GetProcessHeap(), 0, vals);
}
static DWORD __fastcall save_hook(BYTE *self, void *e, DWORD a, DWORD b) {
    BYTE *L = self - 4, **n14 = NULL, **n20 = NULL;
    DWORD *v14 = NULL, *v20 = NULL, r;
    int c14 = 0, c20 = 0;
    BYTE *lk = L + 0xe0;   /* the layer's cRZCriticalSection (ctor 0x100298cc: a CRITICAL_SECTION, recursive) */
    if (!g_det_on || !g_det_cfg_order || *(DWORD *)self != (DWORD)(g_ds + 0x32558)) return g_save_orig(self, e, a, b);
    /* held for the whole save: no loop can start (both lock first) and no DisasterInstanceChange can change the trees
     * (it locks too). A walk already running on the clock thread (+0xc9 set, it walks unlocked): no permute. */
    if (g_det_cfg_savelock) ((LOCKF)det_vslot(lk, 4))(lk, NULL);
    __try {
        if (!L[0xc9] || !g_det_cfg_savelock) {
            c14 = permute_set(*(BYTE **)(L + 0x14), &n14, &v14);
            c20 = permute_set(*(BYTE **)(L + 0x20), &n20, &v20);
        }
    } __except (1) { }
    if (n14 || n20) InterlockedIncrement(&g_saves_permuted);
    __try { r = g_save_orig(self, e, a, b); }
    __finally { unpermute_set(n14, v14, c14); unpermute_set(n20, v20, c20); if (g_det_cfg_savelock) ((LOCKF)det_vslot(lk, 8))(lk, NULL); }
    return r;
}

static int dstr_install(void) {
    static const BYTE want_990e[] = { 0x55, 0x8b, 0xec, 0x51, 0x56, 0x8b, 0xf1, 0x8b, 0x46, 0x08 };
    static const BYTE want_99a9[] = { 0x55, 0x8b, 0xec, 0x51, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x46, 0x08 };
    int ok = 1;
    g_ds = (BYTE *)GetModuleHandleA("SIMDSTR.DLL");
    if (!g_ds) return 0;
    if (memcmp(g_ds + 0x990e, want_990e, sizeof(want_990e)) || memcmp(g_ds + 0x99a9, want_99a9, sizeof(want_99a9)) ||
        g_ds[0x7e3d] == 0) { mp_log("DET> DSTRORD SIMDSTR differs from shipped - off"); return 0; }
    g_ser = (SerEnt *)VirtualAlloc(NULL, SER_CAP * sizeof(SerEnt), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_ser) return 0;
    InitializeCriticalSection(&g_sercs);
    g_loop20_orig = (LOOPF)(g_ds + 0x990e);
    g_loop14_orig = (LOOPF)(g_ds + 0x99a9);
    ok &= det_patch_e8(g_ds + 0x8195, (void *)ins_hook, &g_ins_orig) && g_ins_orig == (void *)(g_ds + 0x7fc9);
    ok &= det_patch_ptr((DWORD *)(g_ds + 0x326e4), (DWORD)(g_ds + 0x990e), (void *)loop20);
    ok &= det_patch_ptr((DWORD *)(g_ds + 0x326bc), (DWORD)(g_ds + 0x99a9), (void *)loop14);
    {   /* SAVEORD: the Save slot of the cISC3CityLayer interface at layer + 4 (vtable 0x10032558 [CV], slot at 0x10032580) */
        int sv;
        g_save_orig = (SAVEF)(g_ds + 0x8de8);
        sv = det_patch_ptr((DWORD *)(g_ds + 0x32558 + 0x28), (DWORD)(g_ds + 0x8de8), (void *)save_hook);
        mp_log("DET> SAVEORD layer Save (vtable 0x10032558 +0x28 = 0x10008de8) writes instances in creation order: %s", sv ? "ok" : "FAILED");
    }
    {   void *o = NULL;   /* B8: the one call of the layer ctor */
        int b = det_patch_e8(g_ds + 0x227d9, (void *)b8_ctor, &o) && o == (void *)(g_ds + 0x7978);
        if (b) g_b8_orig = o;
        mp_log("DET> B8 SIMDSTR layer ctor call 0x100227d9 -> zero obj+0xb8 after it: %s", b ? "ok" : "FAILED");
    }
    mp_log("DET> DSTRORD disaster instances tick in creation order (insert 0x10008195, loops 0x1000990e / 0x100099a9): %s", ok ? "ok" : "FAILED");
    return ok;
}

/* SetDisasterActive (cISC3City vt+0x44, SIMCITY 0x100072d8, CV): trace only */
static void *g_sda_orig;
static void __fastcall sda_hook(BYTE *city, void *e, DWORD on) {
    if (g_tr && InterlockedIncrement(&g_tr_sda) <= g_tr_max) {
        long sp = -1;
        __try { sp = *(long *)(*(BYTE **)(city + 0x130) + 0x50); } __except (1) { }
        mp_log("DETTR> SetDisasterActive(%lu) %s tid %04lx day %ld acc %lu speed before %ld", on & 0xff, det_tname(), GetCurrentThreadId(),
               det_day(), det_minute(), sp);
    }
    ((void (__fastcall *)(BYTE *, void *, DWORD))g_sda_orig)(city, e, on);
}
/* TRACE: SIMDSTR projectile handler FUN_10011b3f (vtable slot 0x10032f90; messages 0x425/0x525/0x625EC00B from SIMSPR
 * sprites, owner 0x56773821, mpquake "found on the way") and the burning-tile add FUN_10005e59 (9 call sites), by thread */
static void *g_proj_orig, *g_add_orig;
static volatile LONG g_proj_n[2], g_add_n[2], g_tr_proj;
static DWORD __fastcall proj_hook(BYTE *self, void *e, DWORD *msg) {
    int g = GetCurrentThreadId() == g_det_game_tid;
    InterlockedIncrement(&g_proj_n[g]);
    if (g_tr && InterlockedIncrement(&g_tr_proj) <= 30) {
        DWORD m0 = 0, m2 = 0, m3 = 0;
        __try { m0 = msg[0]; m2 = msg[2]; m3 = msg[3]; } __except (1) { }
        mp_log("DETTR> projectile msg %08lX cell %08lX owner %08lX %s tid %04lx day %ld", m0, m2, m3, g ? "game" : "other",
               GetCurrentThreadId(), det_day());
    }
    return ((DET_TC1)g_proj_orig)(self, e, (DWORD)msg);
}
static DWORD __fastcall add_hook(BYTE *self, void *e, DWORD a, DWORD b) {
    InterlockedIncrement(&g_add_n[GetCurrentThreadId() == g_det_game_tid]);
    return ((DWORD (__fastcall *)(BYTE *, void *, DWORD, DWORD))g_add_orig)(self, e, a, b);
}
/* TRACE: cISC3DisasterLayer::DisasterInstanceChange (vtable 0x100325a0 slot 0xc = SIMDSTR 0x10007f3d [CV]) by thread and
 * change type; the game-thread calls are logged with the caller (return address) */
static void *g_dic_orig;
static volatile LONG g_dic_n[2][8], g_tr_dic;
static void __fastcall dic_hook(BYTE *self, void *e, DWORD inst, DWORD type) {
    int g = GetCurrentThreadId() == g_det_game_tid;
    InterlockedIncrement(&g_dic_n[g][type & 7]);
    if (g_tr && g && InterlockedIncrement(&g_tr_dic) <= 40) {
        DWORD ra = (DWORD)_ReturnAddress();
        HMODULE m = NULL;
        char path[MAX_PATH] = "", *sl;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)ra, &m) && m)
            GetModuleFileNameA(m, path, sizeof(path));
        sl = strrchr(path, 0x5c);
        mp_log("DETTR> instance change type %lu on the GAME thread from %s+0x%lx, day %ld", type, sl ? sl + 1 : path, m ? ra - (DWORD)m : ra, det_day());
    }
    ((void (__fastcall *)(BYTE *, void *, DWORD, DWORD))g_dic_orig)(self, e, inst, type);
}
static void sda_install(void) {
    BYTE *sc = (BYTE *)GetModuleHandleA("SIMCITY.DLL");
    if (!sc || !g_tr) return;
    {   BYTE *ds = (BYTE *)GetModuleHandleA("SIMDSTR.DLL");
        static const DWORD sites[9] = { 0x432b, 0x5af6, 0x5de0, 0x5e42, 0x606b, 0x6111, 0xe32f, 0x12174, 0x1b404 };
        int i, ok = 1;
        if (ds) {
            g_proj_orig = (void *)(ds + 0x11b3f);
            ok &= det_patch_ptr((DWORD *)(ds + 0x32f90), (DWORD)(ds + 0x11b3f), (void *)proj_hook);
            for (i = 0; i < 9; i++) ok &= det_patch_e8(ds + sites[i], (void *)add_hook, &g_add_orig);
            g_dic_orig = (void *)(ds + 0x7f3d);
            ok &= det_patch_ptr((DWORD *)(ds + 0x325ac), (DWORD)(ds + 0x7f3d), (void *)dic_hook);
            mp_log("DET> TRACE projectile handler + burning-tile add + instance change counters: %s", ok ? "ok" : "FAILED");
        } }
    g_sda_orig = (void *)(sc + 0x72d8);
    mp_log("DET> TRACE SetDisasterActive hook: %s", det_patch_ptr((DWORD *)(sc + 0x13260 + 0x44), (DWORD)(sc + 0x72d8), (void *)sda_hook) ? "ok" : "FAILED");
}

/* ------------------------------------------------------------------ LOCKMODS */
static const char *const k_lock_mods[][2] = {
    { "sc3perf.dll",    "sc3perf_lockstep_set" },      /* TRAFFIC_DET (+ sc3netmod AVDET through sc3perf_det_defer) */
    { "sc3bigcity.dll", "sc3bigcity_lockstep_set" },   /* TRAVERSE pass counter, ECOCURSOR without GetTickCount */
    { "sc3netmod.dll",  "sc3netmod_lockstep_set" },    /* AVFSYNC */
    { "sc3simrun.dll",  "sc3simrun_lockstep_set" },    /* LOTGROW without the 10 s wall-clock window */
};
#define NLOCK (sizeof(k_lock_mods) / sizeof(k_lock_mods[0]))
static int g_lock_prev[NLOCK];
static int g_lock_set[NLOCK];
/* on: 1 session on (remember what each mod had), 2 again after the load (counters restart there on every peer),
 * 0 session off (put back what each mod had) */
static void lockmods(int on) {
    char line[400];
    int i, l = 0;
    for (i = 0; i < (int)NLOCK; i++) {
        HMODULE m = GetModuleHandleA(k_lock_mods[i][0]);
        int (__cdecl *f)(int) = m ? (int (__cdecl *)(int))GetProcAddress(m, k_lock_mods[i][1]) : NULL;
        int r = -9;
        if (on == 2) {
            if (!g_lock_set[i] || !f) continue;
            __try { f(1); r = 1; } __except (1) { r = -8; }
        } else if (on) {
            g_lock_set[i] = 0;
            if (f) { __try { g_lock_prev[i] = f(1); g_lock_set[i] = 1; r = 1; } __except (1) { r = -8; } }
        } else if (g_lock_set[i] && f) {
            __try { f(g_lock_prev[i]); r = g_lock_prev[i]; } __except (1) { r = -8; }
            g_lock_set[i] = 0;
        } else continue;
        l += _snprintf(line + l, sizeof(line) - l, " %s=%s", k_lock_mods[i][0],
                       !m ? "absent" : !f ? "NO EXPORT" : r == -8 ? "threw" : on ? (g_lock_prev[i] ? "on (was on)" : "on") : (r ? "left on" : "off"));
        if (l > (int)sizeof(line) - 60) break;
    }
    line[sizeof(line) - 1] = 0;
    mp_log("DET> LOCKMODS %s:%s", on == 2 ? "re-armed after the load" : on ? "session on" : "session off, previous state back",
           l ? line : " (no lockstep mod loaded)");
}

/* ------------------------------------------------------------------ DISASTER */
/* id = word 1 of the disaster command message 0x6373D4E2 (the ids of re/tools/mpquake/disasters.sh). The same message
 * carries the parade and other ids: those are not disasters (MP_DET_NONE) and run like any other command. */
/* SC3MP_DIS_FORCE (tests, stream mpdis2): "lockstep" or "hostonly" makes every disaster id of the table run that way,
 * so a disaster can be measured in lockstep before the table moves it. Read once. */
static int g_dis_force = -1;   /* -1 unread, 0 none, MP_DET_LOCKSTEP, MP_DET_HOST_ONLY */
static int dis_table(DWORD id);
int mp_det_disaster_mode(DWORD id) {
    int m = dis_table(id);
    if (g_dis_force < 0) {
        char v[16] = "";
        GetEnvironmentVariableA("SC3MP_DIS_FORCE", v, sizeof(v));
        g_dis_force = !_stricmp(v, "lockstep") ? MP_DET_LOCKSTEP : !_stricmp(v, "hostonly") ? MP_DET_HOST_ONLY : 0;
        if (g_dis_force) mp_log("DET> SC3MP_DIS_FORCE=%s: every disaster runs that way (test switch)", v);
    }
    if (m != MP_DET_NONE && g_dis_force) return g_dis_force;
    return m;
}
static int dis_table(DWORD id) {
    switch (id) {
    case 0x42963812u:   /* earthquake: mpquake q13..q17, 8 games sim-equal at +60 */
    case 0x621CDA33u:   /* fire: dis/fire identical +12 / +60 */
    case 0x22963800u:   /* toxic cloud: dis/toxic identical +12 / +60 */
        return MP_DET_LOCKSTEP;
    case 0x02963821u:   /* tornado: position from a SIMSPR sprite on the game thread (msg 0x62A343A0); mpdis2 TORNSIM drives
                         * it from the sim clock instead (sc3mp_dis.c) */
        return dis_tornsim_on() ? MP_DET_LOCKSTEP : MP_DET_HOST_ONLY;
    case 0x4296380Eu:   /* riot: fires started by STRTSIM street actors on the game thread (projectile 0x625EC00B -> STRTSIM
                         * FUN_1000e53f -> SIMDSTR FUN_1000e2ec -> burning tile FUN_10005e59), frame-timed */
    case 0xE2963828u:   /* UFO: diverged (1,941 vs 15 instance changes); its SIMSPR group (sc3_dstr_ufo_execute_attack
                         * 0x1001ab55) starts fires from sprite hits on the game thread (sc3_dstr_ufo_select_target 0x1001b3a9) */
    case 0x13873254u:   /* whirlpool (mpdis2 r3): its SIMSPR sprite (class 0x9223be6c, tick 0x10036496) posts the damage
                         * 0x6491d943 every 256 frames and the end 0x6491d942 from an animation timer, handler FUN_1001d4b6 on
                         * the game thread; end tick 222 vs 223 (history record) */
    case 0x13873255u:   /* locusts (mpdis2 r3): phases polled from the swarm object (instance +0x14, FUN_1000bde7), frame-
                         * timed: 2,693 vs 2,918 ticks, 5 records differ at boundary 17 */
    case 0x13873256u:   /* space debris (mpdis2 r3): equal in a same-PC run, but its projectiles land on the game thread at
                         * frame time (SIMDSTR FUN_10011b3f, msgs 0x525EC00B / 0x625EC00B) and start the fire there */
        return MP_DET_HOST_ONLY;
    case 0x13873257u:   /* smite: no instance on 0x6373D4E2 in mpdis2 r3 (see verify/mpdis2/RESULTS.md); nothing to diverge */
        return MP_DET_LOCKSTEP;
    default:
        return MP_DET_NONE;
    }
}
/* live disaster instances (both sets of the SIMDSTR layer last seen at an insert); call with the sim held. -1 = no
 * layer seen since begin (no disaster started yet). */
int mp_det_disaster_busy(void) {
    static DWORD buf[4096];
    BYTE *L = g_ds_layer;
    int n = -1;
    if (!L || !g_ds) return -1;
    __try {
        n = set_collect(*(BYTE **)(L + 0x14), buf, 4096);
        n += set_collect(*(BYTE **)(L + 0x20), buf, 4096);
    } __except (1) { n = -1; }
    return n;
}

/* mpdis2 (sc3mp_dis.c): the city's disaster layer (city layer vector +0x94..+0x98 holds layer + 4, vtable 0x10032558),
 * its live instances (both sets, under the layer's lock L+0xe0), and an instance's creation serial (0 = none) */
static BYTE *det_city_layer(void) {
    BYTE **lb, **le, **p;
    if (!g_det_city || !g_ds) return NULL;
    __try {
        lb = *(BYTE ***)(g_det_city + 0x94); le = *(BYTE ***)(g_det_city + 0x98);
        for (p = lb; p < le; p++) if (*p && *(DWORD *)*p == (DWORD)g_ds + 0x32558) return *p - 4;
    } __except (1) { }
    return NULL;
}
int mp_det_dstr_instances(DWORD *out, int cap) {
    BYTE *L = det_city_layer(), *lk;
    int n = 0;
    if (!L) return 0;
    lk = L + 0xe0;
    ((LOCKF)det_vslot(lk, 4))(lk, NULL);
    __try {
        n = set_collect(*(BYTE **)(L + 0x14), out, cap);
        n += set_collect(*(BYTE **)(L + 0x20), out + n, cap - n);
    } __except (1) { n = 0; }
    ((LOCKF)det_vslot(lk, 8))(lk, NULL);
    return n;
}
DWORD mp_det_serial(DWORD inst) {
    DWORD *s, r = 0;
    if (!g_ser) return 0;
    EnterCriticalSection(&g_sercs);
    s = ser_find(inst, 0);
    if (s) r = *s;
    LeaveCriticalSection(&g_sercs);
    return r;
}

/* ------------------------------------------------------------------ DISPREF
 * SimPrefs bEnableDisasters (app = *(SC3U+0xfa86c); prefs = *(app + 0x30 + 0xc8) (GetAppPreferences 0x004063bd);
 * SimPrefs at +0x84, bEnableDisasters +2 [CV], the field twin.js --disasters writes) is a per-PC preference the sim reads
 * when it rolls random disasters. mpdet diag1: setting it on each PC at a different moment made the earthquake's random
 * stream differ from its first damage onwards. A session holds it at 0 on every peer from begin, then (mpdis2) START
 * carries the host's value and every peer sets it before the clock runs (mp_det_dispref_set); the player's value comes
 * back at the end. A random start of a host-only type is caught in ins_hook (turn_hostonly_auto). */
static int g_dis_pref = -1;
static BYTE *det_prefs(void) {
    BYTE *pr = NULL;
    __try {
        BYTE *app = *(BYTE **)((BYTE *)GetModuleHandleA(NULL) + 0xfa86c);
        pr = app ? *(BYTE **)(app + 0x30 + 0xc8) : NULL;
    } __except (1) { pr = NULL; }
    return pr;
}

/* ------------------------------------------------------------------ MODMAPS (stream mprejoin, 2026-12-03)
 * Two layers keep a PROCESS-WIDE std::map<occupant type id, modifier> (STLport _Rb_tree: the global's first dword is the
 * header node, the next one the count; node = color, parent +4, left +8, right +0xc, key +0x10, value +0x14):
 *   crime      SIMSERV DAT_10024968 / DAT_1002496c, value 2 bytes   (sc3_serv_stamp_building_modifier 0x10007d35)
 *   pollution  SIMECO  DAT_10020818 / DAT_1002081c, value 8 bytes   (sc3_pollution_stamp_occupant_footprint 0x100095e7)
 * StaticInit (once per process, slot 0x14: SIMSERV 0x100062af, SIMECO 0x100046bb) fills them from the tuning INI. An
 * occupant whose type is not in the map gets an entry derived from the entries present at that moment, inserted for good
 * (0x10007d35: the entry with the smallest result of a vt+0x20 query over the whole map, then
 * sc3_simserv_map_subscript). So the map holds every type this
 * process met, in the order it met them. Save writes the global map (crime 0x100073b0, pollution 0x10006abb); Load reads
 * it into the layer (crime this+0x90, pollution this+0xc0 of the cISC3CityLayer interface); SimulationBegin (crime
 * 0x10007635, pollution 0x10007680 via the thunk 0x1000c45e) compares the two and recomputes the layer when they differ.
 * mprejoin rejoin60: a fresh game joining a host that had run 170 days differed at boundary 0 in exactly these two records
 * (crime 82,528 vs 82,501 bytes, pollution 395,906 vs 395,870, every differing byte in the map at the record's end), and
 * again after every resync. While a session is active the hook on SimulationBegin (crime vtable SIMSERV 0x1001e9f0 +0x2c,
 * pollution vtable SIMECO 0x1001b93c +0x2c) first makes the global map equal to the one the city file carried, through
 * the DLL's own map code (crime subscript 0x10007f7e / erase 0x100087b2, pollution 0x1000a80b / 0x1000b46e): every peer
 * goes on with the history of the PC that saved the city (the host), and the comparison finds the maps equal. */
typedef DWORD (__fastcall *MM_OP)(void *map, void *edx, DWORD *key);
typedef struct { const char *name, *mod; DWORD vt_slot, fn, glob, sub, era, file_off, vlen; DWORD orig; DWORD syncs; } MMap;
static MMap g_mm[2] = {
    { "crime",     "SIMSERV.DLL", 0x1001ea1c, 0x10007635, 0x10024968, 0x10007f7e, 0x100087b2, 0x90, 2, 0, 0 },
    { "pollution", "SIMECO.DLL",  0x1001b968, 0x1000c45e, 0x10020818, 0x1000a80b, 0x1000b46e, 0xc0, 8, 0, 0 },
};
static BYTE *rb_next(BYTE *n) {   /* STLport _Rb_tree_base_iterator::_M_increment */
    BYTE *y;
    if (*(BYTE **)(n + 0xc)) {
        n = *(BYTE **)(n + 0xc);
        while (*(BYTE **)(n + 8)) n = *(BYTE **)(n + 8);
        return n;
    }
    y = *(BYTE **)(n + 4);
    while (n == *(BYTE **)(y + 0xc)) { n = y; y = *(BYTE **)(y + 4); }
    if (*(BYTE **)(n + 0xc) != y) n = y;
    return n;
}
static DWORD mm_va(const MMap *m, DWORD va) { HMODULE h = GetModuleHandleA(m->mod); return h ? (DWORD)h + va - 0x10000000 : 0; }
static void mm_sync(MMap *m, BYTE *self) {
    enum { CAP = 4096 };
    static DWORD fk[CAP], gk[CAP];
    static BYTE fv[CAP][8];
    BYTE *glob = (BYTE *)mm_va(m, m->glob), *file = self + m->file_off, *hdr, *n;
    MM_OP sub = (MM_OP)mm_va(m, m->sub), era = (MM_OP)mm_va(m, m->era);
    int nf = 0, ng = 0, i, j, erased = 0, changed = 0, before;
    __try {
        before = *(int *)(glob + 4);
        hdr = *(BYTE **)file;
        for (n = *(BYTE **)(hdr + 8); n != hdr && nf < CAP; n = rb_next(n)) { fk[nf] = *(DWORD *)(n + 0x10); memcpy(fv[nf], n + 0x14, m->vlen); nf++; }
        hdr = *(BYTE **)glob;
        for (n = *(BYTE **)(hdr + 8); n != hdr && ng < CAP; n = rb_next(n)) gk[ng++] = *(DWORD *)(n + 0x10);
        if (nf >= CAP || ng >= CAP) { mp_log("DET> MODMAPS %s: more than %d entries, left as is", m->name, CAP); return; }
        if (!nf) { mp_log("DET> MODMAPS %s: the city file carried no map (count %d), left as is", m->name, *(int *)(file + 4)); return; }
        for (i = 0; i < ng; i++) {   /* both lists are in key order */
            for (j = 0; j < nf && fk[j] != gk[i]; j++) { }
            if (j == nf) { DWORD k = gk[i]; era(glob, NULL, &k); erased++; }
        }
        for (j = 0; j < nf; j++) {
            DWORD k = fk[j];
            BYTE *v = (BYTE *)sub(glob, NULL, &k);
            if (memcmp(v, fv[j], m->vlen)) { memcpy(v, fv[j], m->vlen); changed++; }
        }
        m->syncs++;
        mp_log("DET> MODMAPS %s: process map %d -> %d entries (%d erased, %d added or changed), the city file's %d", m->name,
               before, *(int *)(glob + 4), erased, changed, nf);
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("DET> MODMAPS %s: threw 0x%08lX", m->name, GetExceptionCode()); }
}
static DWORD __fastcall mm_crime_begin(BYTE *self, void *edx) {
    if (g_det_on) mm_sync(&g_mm[0], self);
    return ((DET_TC0)g_mm[0].orig)(self, edx);
}
static DWORD __fastcall mm_poll_begin(BYTE *self, void *edx) {
    if (g_det_on) mm_sync(&g_mm[1], self);
    return ((DET_TC0)g_mm[1].orig)(self, edx);
}
static void modmaps_install(void) {
    int i;
    void *hooks[2] = { (void *)mm_crime_begin, (void *)mm_poll_begin };
    for (i = 0; i < 2; i++) {
        MMap *m = &g_mm[i];
        DWORD slot = mm_va(m, m->vt_slot), fn = mm_va(m, m->fn);
        int ok = slot && fn && det_patch_ptr((DWORD *)slot, fn, hooks[i]);
        if (ok) m->orig = fn;
        mp_log("DET> MODMAPS %s: SimulationBegin slot %s+0x%lX %s", m->name, m->mod, m->vt_slot - 0x10000000,
               ok ? "hooked" : "NOT hooked (module missing or slot changed)");
    }
}

/* ------------------------------------------------------------------ TRIPWEEK (stream mprejoin, 2026-12-03)
 * SIMTRANSIT cISC3CityLayer::GetManipulator (slot 0x38, 0x10005283) gives each inserted occupant one of four trip
 * manipulators per kind, round robin on a PROCESS-WIDE index DAT_1001fdbc (0..3, `index = index + 1 & 3` at every call,
 * never reset by a load). The manipulator keeps its index at +0x10, and sc3_transit_issue_building_trips (0x100097b9)
 * lets a building issue trips only when day-of-month / 7 equals it. So the week each building travels in depends on how
 * many occupants this process inserted before. mprejoin: a host that had simulated 3 days before hosting and a fresh
 * guest differed in the traffic record 206c6e7c:029ca804 a few days into every epoch (diag hdays, 4,266 bytes: changed
 * on the host, untouched on the guest); data-section dump of both while paused at one boundary: DAT_1001fdbc 2 / 0, the
 * only SIMTRANSIT difference. Every session load starts it at 0 (begin); after_load logs it, so peers can compare. */
static void tripweek_reset(void) {
    HMODULE t = GetModuleHandleA("SIMTRANSIT.DLL");
    DWORD *ix = t ? (DWORD *)((BYTE *)t + 0x1fdbc) : NULL;
    __try {
        if (ix && *ix <= 3) { mp_log("DET> TRIPWEEK manipulator index %lu -> 0 before the load", *ix); *ix = 0; }
        else mp_log("DET> TRIPWEEK not reset (%s)", ix ? "unexpected value" : "SIMTRANSIT.DLL not loaded");
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("DET> TRIPWEEK threw"); }
}
static long tripweek_now(void) {
    HMODULE t = GetModuleHandleA("SIMTRANSIT.DLL");
    long v = -1;
    __try { if (t) v = (long)*(DWORD *)((BYTE *)t + 0x1fdbc); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    return v;
}

/* ------------------------------------------------------------------ API */
static void probe_cfg(void);
static void probe_crime(long k);
static void probe_rand_install(void);
static void probe_rand_reset(void);
static int  g_probe;
static int g_det_installed;
static void det_install(void) {
    char v[16];
    if (g_det_installed) return;
    g_det_installed = 1;
    g_det_cfg_mods = GetPrivateProfileIntA("mp", "lockstep_mods", 1, g_mp_ini);
    if (GetEnvironmentVariableA("SC3MP_DET_NETSYNC", v, sizeof(v))) g_det_cfg_netsync = v[0] != '0';
    if (GetEnvironmentVariableA("SC3MP_DET_ORDER", v, sizeof(v))) g_det_cfg_order = v[0] != '0';
    if (GetEnvironmentVariableA("SC3MP_DET_TRACE", v, sizeof(v))) g_tr = v[0] != '0';
    if (GetEnvironmentVariableA("SC3MP_DET_SAVELOCK", v, sizeof(v))) g_det_cfg_savelock = v[0] != '0';   /* test A/B only */
    if (GetEnvironmentVariableA("SC3MP_DET_THREADSEED", v, sizeof(v))) g_det_cfg_thrseed = v[0] != '0';   /* test A/B only */
    if (g_det_cfg_thrseed) { g_tls_seed[0] = TlsAlloc(); g_tls_seed[1] = TlsAlloc(); }
    seed_install();
    gid_install();
    geom_rng_install();
    netsync_install();
    dstr_install();
    sda_install();
    modmaps_install();
    dis_install();   /* mpdis2: sc3mp_dis.c */
    probe_cfg();
    if (g_probe) probe_rand_install();
}
void mp_det_begin(DWORD base) {
    det_install();
    if (g_det_on) mp_det_report();   /* a resync load: the counters of the epoch that ends */
    g_tr_ins = g_tr_loop = g_tr_ns = g_tr_sda = 0;
    g_det_game_tid = GetCurrentThreadId();
    g_det_base = base;
    g_det_begins++;
    probe_rand_reset();
    if (g_det_cfg_mods && !g_det_on) lockmods(1);
    {   /* LOADDROP (mpjoinfix): sc3perf's synchronous trip queue would be routed into the city loaded next */
        HMODULE pm = GetModuleHandleA("sc3perf.dll");
        int (__cdecl *drop)(void) = pm ? (int (__cdecl *)(void))GetProcAddress(pm, "sc3perf_drop_queued") : NULL;
        int n = -2;
        if (drop) { __try { n = drop(); } __except (1) { n = -3; } }
        mp_log("DET> LOADDROP sc3perf queued trips before the load: %s%d", !pm ? "sc3perf absent " : !drop ? "NO EXPORT " : "", n);
    }
    /* everything below restarts per session load, so every peer counts from the same point */
    EnterCriticalSection(&g_seedcs);
    g_nsites = 0; g_seed_calls = 0;
    LeaveCriticalSection(&g_seedcs);
    if (g_ser) {
        EnterCriticalSection(&g_sercs);
        memset(g_ser, 0, SER_CAP * sizeof(SerEnt));
        g_ser_used = 0; g_ser_next = 0; g_ser_missing = 0; g_ds_layer = NULL;
        LeaveCriticalSection(&g_sercs);
    }
    g_ns_synced = g_ns_posted = 0; g_loops = g_loops_moved = 0; g_b8_n = 0;
    dis_begin();
    crt_srand(base ^ 0x6a09e667u);
    InterlockedExchange(&g_srand_clock, 1);
    InterlockedExchange(&g_srand_sim, 1);
    InterlockedExchange(&g_gid_reset, 1);
    pin_statics(base);
    tripweek_reset();
    {   HMODULE g = GetModuleHandleA("SIMGEOM.DLL");
        if (g) memcpy(g_priv_rng, (BYTE *)g + 0x308c0, 12); }
    {   BYTE *pr = det_prefs();
        int dis = pr ? pr[0x86] : -1;
        if (pr && !g_det_on) g_dis_pref = dis;
        if (pr) pr[0x86] = 0;
        InterlockedExchange(&g_det_on, 1);
        mp_log("DET> begin: base 0x%08lX, game thread %04lx, netsync %d, order %d, lockstep mods %d, bEnableDisasters %d -> 0 for the session",
               base, g_det_game_tid, g_det_cfg_netsync, g_det_cfg_order, g_det_cfg_mods, dis); }
}
void mp_det_after_load(BYTE *city) {
    int n;
    if (!g_det_on) return;
    g_det_city = city;
    n = b8_zero_city(city);
    if (g_det_cfg_mods) lockmods(2);
    /* whatever the load and the UI drew from the global RNGs: gone (mpturn prestart) */
    pin_statics(g_det_base ^ 0x5bd1e995u);
    {   HMODULE g = GetModuleHandleA("SIMGEOM.DLL");
        if (g) memcpy(g_priv_rng, (BYTE *)g + 0x308c0, 12); }
    mp_log("DET> after load: %lu Seed calls at %d sites since begin, b8 zeroed in ctor %ld / on %d layer(s), %lu instances numbered, trip-week index %ld",
           g_seed_calls, g_nsites, g_b8_n, n, g_ser_next, tripweek_now());
    probe_cfg();
    if (g_probe) probe_crime(-1);
}
void mp_det_report(void) {
    mp_log("DET> report: seeds %lu calls / %d sites, netsync %ld synced / %ld posted on the game thread, dstr loops %lu (%lu reordered), "
           "%lu instances numbered, %lu without a number, %lu table rebuilds, %ld saves reordered", g_seed_calls, g_nsites, g_ns_synced, g_ns_posted,
           g_loops, g_loops_moved, g_ser_next, g_ser_missing, g_ser_rebuilds, g_saves_permuted);
    dis_report();
}
void mp_det_seed_dump(void) {
    char line[1500];
    int i, l = 0;
    if (!g_seed_hooks) return;
    EnterCriticalSection(&g_seedcs);
    for (i = 0; i < g_nsites; i++) {
        DWORD rva = g_sites[i].site;
        HMODULE m = NULL;
        char path[MAX_PATH], *s;
        path[0] = 0;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)g_sites[i].site, &m) && m) {
            GetModuleFileNameA(m, path, sizeof(path));
            rva -= (DWORD)m;
        }
        s = strrchr(path, '\\');
        l += _snprintf(line + l, sizeof(line) - l, " %s+0x%lx=%lu", s ? s + 1 : path, rva, g_sites[i].n);
        if (l > (int)sizeof(line) - 120 || i == g_nsites - 1) { line[sizeof(line) - 1] = 0; mp_log("DET> seed sites:%s", line); l = 0; }
    }
    LeaveCriticalSection(&g_seedcs);
}
void mp_det_end(void) {
    if (!g_det_on) return;
    mp_det_report();
    InterlockedExchange(&g_det_on, 0);
    InterlockedExchange(&g_det_apply, 0);
    {   BYTE *pr = det_prefs();
        if (pr && g_dis_pref >= 0) { pr[0x86] = (BYTE)g_dis_pref; mp_log("DET> bEnableDisasters back to %d", g_dis_pref); }
        g_dis_pref = -1; }
    if (g_det_cfg_mods) lockmods(0);
    mp_log("DET> end: stock behaviour again");
}
int mp_det_active(void) { return g_det_on != 0; }
/* mpdis2: random disasters in a session follow the host. mp_det_begin keeps this player's own bEnableDisasters and holds
 * it at 0; the host sends its own value in START (byte 20) and every peer sets it before the clock runs (PRESTART). */
int mp_det_dispref_own(void) { BYTE *pr = det_prefs(); return g_dis_pref >= 0 ? g_dis_pref : (pr ? pr[0x86] : 0); }
void mp_det_dispref_set(int v, const char *why) {
    BYTE *pr = det_prefs();
    if (!pr || !g_det_on) return;
    pr[0x86] = (BYTE)(v ? 1 : 0);
    mp_log("DET> random disasters %s for the session (%s; this player's own setting %d, put back at the end); the city's own "
           "disasters flag (city+0x1f2, SetDisastersEnabled vt+0x9c, travels in the city file) is %d",
           v ? "ON" : "off", why, g_dis_pref, g_det_city ? g_det_city[0x1f2] : -1);
    dis_test_period();
}
DWORD mp_det_seed_calls(void) { return g_seed_calls; }
DWORD mp_det_instances_created(void) { return g_ser_next; }   /* disaster instances numbered since begin */
/* ------------------------------------------------------------------ PROBE (stream mpjoinfix, tests only)
 * SC3MP_DET_DUMP=<dir> with SC3MP_DET_DUMP_K=<lo>-<hi>: every record's bytes at boundaries lo..hi of every epoch, into
 * <dir>\<pid>_b<begin #>_k<k>\ (mphash dump format; one extra hash per dumped boundary, no state change).
 * SC3MP_DET_PROBE=1: per boundary, the crime layer's tile walk (iterator state, cursor, order digest, x/y). */
static int   g_probe = -1;
static long  g_dump_lo = -1, g_dump_hi = -1;
static char  g_dump_dir[MAX_PATH];
static BYTE *probe_layer(BYTE *city, const char *mod, DWORD vt_rva, int iface_off) {
    BYTE *m = (BYTE *)GetModuleHandleA(mod), **lb, **le, **p;
    if (!m || !city) return NULL;
    __try {
        lb = *(BYTE ***)(city + 0x94); le = *(BYTE ***)(city + 0x98);
        for (p = lb; p < le; p++) if (*p && *(DWORD *)*p == (DWORD)m + vt_rva) return *p - iface_off;
    } __except (1) { }
    return NULL;
}
static DWORD fnv_bytes(const BYTE *b, DWORD n, DWORD h) {
    DWORD i;
    for (i = 0; i < n; i++) { h ^= b[i]; h *= 0x01000193; }
    return h;
}
static void probe_cfg(void) {
    char v[MAX_PATH];
    if (g_probe >= 0) return;
    g_probe = GetEnvironmentVariableA("SC3MP_DET_PROBE", v, sizeof(v)) && v[0] != '0';
    if (GetEnvironmentVariableA("SC3MP_DET_DUMP", g_dump_dir, sizeof(g_dump_dir)) && g_dump_dir[0] &&
        GetEnvironmentVariableA("SC3MP_DET_DUMP_K", v, sizeof(v)) && sscanf(v, "%ld-%ld", &g_dump_lo, &g_dump_hi) == 2) {
        char *s;
        for (s = g_dump_dir + 3; *s; s++) if (*s == '/' || *s == '\\') { char c = *s; *s = 0; CreateDirectoryA(g_dump_dir, NULL); *s = c; }
        CreateDirectoryA(g_dump_dir, NULL);
    } else g_dump_lo = g_dump_hi = -1;
}
/* crime layer (SIMSERV, object; cISC3CityLayer at +0x20 = vtable 0x1001e9f0): tile walk iterator at +0x58 (FUN_100060c2
 * ctor, FUN_10006efd reset + shuffle, FUN_1000708d next), its serializer at +0x54 (0x10017933), current x/y +0x4c/+0x50 */
static void probe_crime(long k) {
    BYTE *o = probe_layer(g_det_city, "SIMSERV.DLL", 0x1e9f0, 0x20);
    DWORD h = 0x811c9dc5, n = 0;
    if (!o) { mp_log("PROBE> k %ld crime layer not found", k); return; }
    __try {
        BYTE *vb = *(BYTE **)(o + 0x78), *ve = *(BYTE **)(o + 0x7c);
        n = vb && ve > vb ? (DWORD)(ve - vb) / 2 : 0;
        if (n) h = fnv_bytes(vb, n * 2, h);
        mp_log("PROBE> k %ld crime walk: state %u mode %lu fill %u count %lu cursor %lu (+0x88 %lu +0x8c %lu) order %lu fnv %08lX, x %ld y %ld, "
               "per step %lu, acc %lu/%lu avg %u", k, o[0x58], *(DWORD *)(o + 0x5c), o[0x60], *(DWORD *)(o + 0x74), *(DWORD *)(o + 0x84),
               *(DWORD *)(o + 0x88), *(DWORD *)(o + 0x8c), n, h, *(long *)(o + 0x4c), *(long *)(o + 0x50), *(DWORD *)(o + 0x48),
               *(DWORD *)(o + 0xbc), *(DWORD *)(o + 0xc0), o[0xc4]);
    } __except (1) { mp_log("PROBE> k %ld crime walk threw", k); }
}
/* rand() draws of the sim modules by thread role (IAT wrap, installed with SC3MP_DET_PROBE=1): count + digest of the
 * values since begin; "other" = any thread that is not the game / clock / sim thread (first 4 tids kept) */
static volatile LONG g_rnd_n[4], g_rnd_apply;
static DWORD g_rnd_h[4], g_rnd_other[4];
static int (__cdecl *g_rand_real)(void);
static int __cdecl rand_probe(void) {
    int v = g_rand_real(), r;
    DWORD t = GetCurrentThreadId();
    r = t == g_det_game_tid ? 0 : t == g_rnd_tid_clock ? 1 : t == g_rnd_tid_sim ? 2 : 3;
    if (r == 3) { int i; for (i = 0; i < 4 && g_rnd_other[i] && g_rnd_other[i] != t; i++) { } if (i < 4 && !g_rnd_other[i]) g_rnd_other[i] = t; }
    InterlockedIncrement(&g_rnd_n[r]);
    if (r == 0 && g_det_apply) InterlockedIncrement(&g_rnd_apply);
    g_rnd_h[r] = (g_rnd_h[r] ^ (DWORD)v) * 0x01000193;
    return v;
}
static int iat_patch_cb(BYTE *base, const char *name, DWORD unused) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *d;
    int n = 0;
    (void)unused; (void)name;
    if (!dd->VirtualAddress) return 0;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dd->VirtualAddress); d->Name; d++) {
        IMAGE_THUNK_DATA *on, *ft;
        if (lstrcmpiA((char *)(base + d->Name), "MSVCRT.dll") || !d->OriginalFirstThunk) continue;
        on = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk); ft = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; on->u1.AddressOfData; on++, ft++) {
            DWORD old;
            if (on->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(base + on->u1.AddressOfData))->Name, "rand")) continue;
            if (!g_rand_real) g_rand_real = (int (__cdecl *)(void))ft->u1.Function;
            if (VirtualProtect(&ft->u1.Function, 4, PAGE_READWRITE, &old)) { ft->u1.Function = (DWORD)rand_probe; VirtualProtect(&ft->u1.Function, 4, old, &old); n++; }
        }
    }
    return n;
}
static void probe_rand_install(void) {
    static int done;
    int mods = 0, n;
    if (done) return;
    done = 1;
    n = det_for_modules(iat_patch_cb, 0, &mods);
    mp_log("PROBE> rand() import wrapped in %d module(s) (%d entries)", mods, n);
}
static void probe_rand_reset(void) {
    int i;
    for (i = 0; i < 4; i++) { g_rnd_n[i] = 0; g_rnd_h[i] = 0x811c9dc5; g_rnd_other[i] = 0; }
    g_rnd_apply = 0;
}
static void probe_rand_log(long k) {
    mp_log("PROBE> k %ld rand draws since begin: game %ld %08lX (%ld inside applies), clock %ld %08lX (tid %04lx), sim %ld %08lX (tid %04lx), other %ld %08lX (tids %04lx %04lx %04lx %04lx)",
           k, g_rnd_n[0], g_rnd_h[0], g_rnd_apply, g_rnd_n[1], g_rnd_h[1], g_rnd_tid_clock, g_rnd_n[2], g_rnd_h[2], g_rnd_tid_sim, g_rnd_n[3], g_rnd_h[3],
           g_rnd_other[0], g_rnd_other[1], g_rnd_other[2], g_rnd_other[3]);
}
static void probe_boundary(long k) {
    probe_cfg();
    if (g_probe) { probe_crime(k); probe_rand_log(k); }
    if (g_dump_lo >= 0 && k >= g_dump_lo && k <= g_dump_hi && g_det_city) {
        char dir[MAX_PATH];
        DWORD h[2], us = 0;
        int nr = 0;
        _snprintf(dir, sizeof(dir), "%s\\%lu_b%ld_k%ld", g_dump_dir, GetCurrentProcessId(), g_det_begins, k);
        dir[sizeof(dir) - 1] = 0;
        CreateDirectoryA(dir, NULL);
        hash_dump_dir(dir);
        hash_now(g_det_city, h, NULL, 0, &nr, &us);
        hash_dump_dir(NULL);
        mp_log("PROBE> k %ld records dumped (begin #%ld): hash %08lX%08lX", k, g_det_begins, h[1], h[0]);
    }
}

/* TRACE: one line per turn boundary (called by the turn engine with the sim held) */
void mp_det_trace_boundary(long k) {
    long sp = -1, mm = -1;
    if (g_det_on) probe_boundary(k);
    if (!g_tr || !g_det_on) return;
    __try { BYTE *clk = *(BYTE **)(g_det_city + 0x130); sp = *(long *)(clk + 0x50); mm = *(long *)(clk + 0x68); } __except (1) { }
    mp_log("DETTR> boundary %ld: day %ld, live instances %d, numbered %lu, loops %lu (%lu reordered), netsync %ld / posted %ld, speed %ld, ms/min %ld, "
           "projectiles game %ld other %ld, tile adds game %ld other %ld, changes game %ld/%ld/%ld/%ld/%ld other %ld/%ld/%ld/%ld/%ld",
           k, det_day(), mp_det_disaster_busy(), g_ser_next, g_loops, g_loops_moved, g_ns_synced, g_ns_posted, sp, mm,
           g_proj_n[1], g_proj_n[0], g_add_n[1], g_add_n[0], g_dic_n[1][0], g_dic_n[1][1], g_dic_n[1][2], g_dic_n[1][3], g_dic_n[1][4],
           g_dic_n[0][0], g_dic_n[0][1], g_dic_n[0][2], g_dic_n[0][3], g_dic_n[0][4]);
}
