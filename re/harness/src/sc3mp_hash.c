/* sc3mp_hash.c - sc3mp.dll part "hash" (stream mpturn, 2026-12-03). MP_DESIGN.md: per-day state hash, mismatch ->
 * host resync.
 *
 * The hash is stream mphash's mphash.c, linked in unchanged (re/tools/mphash/mphash.c, verify/mphash/RESULTS.md): every
 * city layer's own cISC3CityLayer::Save (vtable +0x28) and the two city globals writers SIMCITY 0x100077c7 / 0x10007963
 * write into a fake cIGZDBSegment that hashes the fields in memory. Coverage = the save's 62 records (Frankfurt), no
 * file, no QFS, no SimHiddenPause. Cost before mphash1024: 23 ms CPU on a 256 map, 500 ms on a 1024 map; with the fast
 * path below: 1.7 ms on 256, ~29 ms on the game thread and ~44 ms wall on Europolis 1024 (verify/mphash1024).
 *
 * Masked (hashed as zeros of the same size, mphash "Noise left out"): the SIMDSTR disaster layer obj+0xb8 written from
 * SIMDSTR 0x10008ecc and the petition ticker id written from SIMADV 0x10024471 (E1 findings 2 and 1). Excluded group:
 * 0x620edfce (SIMSPR camera; no city layer writes it, kept for parity with mphash.js).
 *
 * Called by sc3mp_turn.c on the game thread at a turn boundary: clock held, sim queue drained (marker), the messages
 * the sim posted dispatched (message marker). That is mpstep's boundary, where mphash says the hash belongs.
 *
 * Fast occupant iterator (stream mphash1024, verify/mphash1024/RESULTS.md): on 1024 maps three layers' Saves (occupants,
 * network, grid 406b1196) spent ~90% of the hash walking every cell through the stock occupant iterator. mphash.c now
 * swaps the city's occupant managers' vtable during the hash so their GetOccupants returns a list built from one scan
 * of the cell grid, in the stock order, builds those lists on two worker threads while the other layers hash, and
 * writes the occupant and network records from direct reads of the occupants it has the Save code for: the same
 * records, byte for byte (checked over 60-day sessions on Frankfurt and Europolis 1024 with hash_fast=2). sc3mp.ini [mp]
 * hash_fast=1 (default), 0 = stock iterator, 2 = both at every boundary and log any record that differs
 * (validation, about twice the cost). Env SC3MP_HASH_FAST overrides the ini.
 */
#include "sc3mp_int.h"
#include <stdlib.h>
#define MPH_NO_DLLMAIN
/* Vista+ API hidden by the build's _WIN32_WINNT 0x0501: declared here so mphash.c calls it as WINAPI */
WINBASEAPI BOOL WINAPI QueryThreadCycleTime(HANDLE ThreadHandle, PULONG64 CycleTime);
#include "../../tools/mphash/mphash.c"

static int g_hash_masks;
static int g_hash_fast;

static void hash_masks(void) {
    HMODULE dstr, adv;
    if (g_hash_masks) return;
    dstr = GetModuleHandleA("SIMDSTR.DLL");
    adv = GetModuleHandleA("SIMADV.DLL");
    if (!dstr || !adv) return;
    mph_mask((BYTE *)dstr + 0x8ecc);
    mph_mask((BYTE *)adv + 0x24471);
    mph_exclude(0x620edfceUL);
    g_hash_masks = 1;
    {
        char e[16];
        int fast = GetPrivateProfileIntA("mp", "hash_fast", 1, g_mp_ini);
        if (GetEnvironmentVariableA("SC3MP_HASH_FAST", e, sizeof(e)) && e[0]) fast = atoi(e);
        g_hash_fast = fast;
        mph_fast(fast);
    }
    mp_log("HASH> masks SIMDSTR+0x8ecc, SIMADV+0x24471; group 0x620edfce excluded; fast iterator mode %d", g_hash_fast);
}

/* the state hash of the loaded city. recs (may be NULL) gets up to `cap` records of 16 bytes: t, g, i, crc.
 * Returns 0 ok, else a failure code (1 no SIMCITY, 2 threw, 3 more than 256 records). */
int hash_now(BYTE *city, DWORD out[2], BYTE *recs, int cap, int *nrec, DWORD *us) {
    HMODULE sc = GetModuleHandleA("SIMCITY.DLL");
    MphOut o;
    int r, n, i;
    static MphRec tab[MAXREC];
    if (nrec) *nrec = 0;
    if (!sc || !city) return 1;
    hash_masks();
    memset(&o, 0, sizeof(o));
    __try {
        r = mph_hash(city, (BYTE *)sc + 0x77c7, (BYTE *)sc + 0x7963, &o);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        mp_log("HASH> threw 0x%08lX", GetExceptionCode());
        return 2;
    }
    out[0] = o.lo; out[1] = o.hi;
    if (us) *us = o.us;
    if (g_hash_fast == 2)
        mp_log("HASH> validate: %s (diff %08lX), slow %lu us cpu, fast %lu us cpu, %lu occupants listed in %lu us",
               o.fast_diff ? "FAST/SLOW RECORDS DIFFER" : "fast = slow", o.fast_diff, o.slow_cpu_us, o.cpu_us, o.fast_occ, o.fast_us);
    if (recs && cap > 0) {
        n = mph_records(tab, MAXREC);
        if (n > cap) n = cap;
        for (i = 0; i < n; i++) {
            DWORD *q = (DWORD *)(recs + 16 * i);
            q[0] = tab[i].t; q[1] = tab[i].g; q[2] = tab[i].i;
            q[3] = (tab[i].masked & 0x80000000u) ? 0 : tab[i].crc;
        }
        if (nrec) *nrec = n;
    }
    return r == 2 ? 3 : 0;
}

void hash_dump_dir(const char *dir) { mph_dump(dir); }
