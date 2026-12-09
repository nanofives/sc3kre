/* sc3mp_turn.c - sc3mp.dll part "turn" (stream mpturn, 2026-12-03). MP_DESIGN.md: day-locked turns, input delay,
 * star relay, per-turn hashes, resync. Port of stream mpstep's Frida engine (re/tools/mpstep/step.js,
 * verify/mpstep/RESULTS.md) into the DLL.
 *
 * A turn is L game days (START, sc3mp.ini [mp] turn_days, default 1). At every boundary k (k = clock day - start day,
 * k = L, 2L, ...) every peer does, in this order (mpstep RESULTS 5):
 *   hold     in a wrapper of SIMCITY sc3_simclock_tick_day 0x1000aa4d (call sites 0x1000a8d0 and 0x1000aa2e patched),
 *            on the clock thread after the day ticked: clock pause count +0x54 += 1, accumulator +0x5c = ms per day
 *            +0x60, so the catch-up loop ends and the clock callbacks skip until resume [mpstep, CONFIRMED by disasm].
 *   drain    push a MARKER command (code 0x4d505354) through the sim queue's own push (sched+0x14 vt+0x0c), from the
 *            clock thread. The scheduler's run_command (vtable SIMCITY 0x10013140 slot +0x1c = 0x10001675) is wrapped:
 *            when the marker has run and the queue count (vt+0x70) is 0 at a run_command exit, every command queued
 *            before the hold is done (one consumer, FIFO).
 *   msgs     the game thread posts MSGMARK (0x4d50534d) through the message server's queued post (vt+0x10) and the
 *            boundary goes on once the server's send (vtable GZServiceD 0x10014618 slot +0x0c = 0x10003922) delivers it:
 *            every message the sim posted before (the monthly land-value message, mphash) has been handled.
 *   hash     sc3mp_hash.c (mphash): guests send HASH(k) to the host, the host compares.
 *   turn     the host closes TURN(k+D) now (D = input delay in turns, [mp] delay, default 2 = MP_DESIGN's T+2): every
 *            command it got since the last close, stamped in arrival order, broadcast to every guest. A peer goes on
 *            at boundary k only with TURN(k) in hand (k <= D: empty by definition). The host goes on only when every
 *            guest has reported boundary k-D, so no peer runs more than D turns from the host.
 *   apply    TURN(k)'s commands in order (sc3mp_cmd.c cmd_apply), then a second marker drain.
 *   release  sc3_simclock_resume 0x1000a145, with credit: the time held is added to the accumulator (capped below one
 *            turn), so a turn costs no game time against free play (mpstep 3: 1-day turns at speed 4 ran 5.90 days/s
 *            against 5.50-5.75 free). The clock's callback timer period is set to [mp] period_ms (10) at START
 *            (cRZCallbackTimer::SetPeriod SIMCITY 0x1000bf18 on clock+0x20; stock 1000 ms makes 1-day turns wait up to
 *            1 s for the next wake).
 * PAUSE is a command like any other (equal mayors). Applied at boundary k it posts the stock pause message and the
 * engine keeps its hold: every PC stops at the same boundary. While paused, the host relays each command at once as a
 * sub-turn (k, s) and every PC paused at k applies it on arrival. A resume command releases the hold.
 * DETERMINISM (seeds, static RNGs, CRT rand, ticker ids, SIMGEOM occupant picks, SIMDSTR +0xb8, disasters, mods in
 * lockstep): sc3mp_det.c (stream mpdet). This file calls mp_det_thread from its clock / sim hooks, mp_det_after_load at
 * prestart and mp_det_applying around a turn's commands; the session calls mp_det_begin before every load.
 */
#include "sc3mp_int.h"
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>

#pragma comment(lib, "winmm.lib")

#define MARKER   0x4d505354u
#define MSGMARK  0x4d50534du
#define RING     64

typedef DWORD (__fastcall *TC0)(void *, void *);
typedef DWORD (__fastcall *TC1)(void *, void *, DWORD);
typedef void  (__fastcall *TICKF)(BYTE *clk);
typedef BYTE  (__fastcall *RESUMEF)(BYTE *clk);

enum { TS_OFF, TS_RUN, TS_MARKPEND, TS_DRAIN, TS_DRAINED, TS_MSGWAIT, TS_MSGDONE, TS_WAIT, TS_DRAIN2, TS_DRAINED2,
       TS_PAUSED, TS_STOPPED, TS_PRESTART, TS_PREHOLD };
static const char *const k_ts[] = { "OFF", "RUN", "MARKPEND", "DRAIN", "DRAINED", "MSGWAIT", "MSGDONE", "WAIT", "DRAIN2",
                                    "DRAINED2", "PAUSED", "STOPPED", "PRESTART", "PREHOLD" };

/* ------------------------------------------------------------------ state */
static volatile LONG g_ts = TS_OFF;
static HMODULE g_sc;                  /* SIMCITY.DLL */
static BYTE   *g_city, *g_clk, *g_srv;
static volatile BYTE *g_sched;
static long    g_d0, g_k = -1, g_next;
static int     g_L = 1, g_D = 2;
static DWORD   g_epoch, g_seed;
static volatile LONG g_marker, g_marker_done, g_msgmark;
static BYTE    g_item[16];
static LARGE_INTEGER g_freq;
static double  g_hold_t, g_msg_t, g_state_t;
static int     g_paused, g_sub_applied, g_host_sub;
static long    g_pause_k = -1;
static int     g_stuck_logged;
static DWORD   g_game_tid, g_tid_sim, g_tid_clock;
static double  g_prestart_t, g_day_t;
static long    g_day_seen = -1;
/* config */
static int     g_cfg_settle = 300;
/* mpinet (2026-12-05): START reaches a guest one network trip after the host sent it, so a guest starts its clock that
 * much later than the host and the clock credit keeps that offset for the whole epoch: the host then waits at every
 * boundary for reports that are a full round trip old (verify/mpinet/RESULTS.md, 300 ms round trip: 16 waits over 50 ms
 * in 60 days at input delay 2, the guest none). The host holds its own prestart for half the slowest round trip, so every
 * peer releases its clock at about the same moment and the input delay has to cover one trip, not two. */
static int     g_start_lag, g_start_lag_next;
void turn_set_start_lag(int ms) { g_start_lag_next = ms > 0 && ms < 5000 ? ms : 0; }
static int     g_cfg_delay = 2, g_cfg_period = 10, g_cfg_credit = 1, g_cfg_hash = 1, g_cfg_autoresync = 1, g_cfg_hashlog = 0;
/* stats */
static DWORD   g_turns, g_cmds_applied, g_cmds_sent, g_hash_ok, g_hash_bad, g_resyncs, g_last_lo, g_last_hi, g_wait_ms_max;
/* mpinet (2026-12-05): latency counters, per epoch. WAIT = the time a boundary waits for the turn list (guest) or for
 * the guests' reports (host) after its own work is done: the part internet latency adds. Own-command latency = from
 * the local record (turn_local_cmd) to its apply on this PC, matched in order by the player id in seq's top byte. */
static double  g_wait_t0, g_wait_sum, g_wait_max, g_epoch_t0, g_lat_sum, g_lat_max;
static DWORD   g_stall50, g_stall250, g_lat_n;
#define LATQ 64
static double  g_latq[LATQ];
static int     g_latq_h, g_latq_n;
int  mp_my_id(void);
static double  g_hash_us_sum;
/* test */
static long    g_saveat = -1;
static char    g_savepath[MAX_PATH];
static char    g_last_mismatch[400];

static double now_ms(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)g_freq.QuadPart; }
static void put32(BYTE *p, DWORD v) { memcpy(p, &v, 4); }
static DWORD get32(const BYTE *p) { DWORD v; memcpy(&v, p, 4); return v; }
static void *vslot(void *obj, unsigned off) {
    void **vt;
    if (!obj || IsBadReadPtr(obj, 4)) return NULL;
    vt = *(void ***)obj;
    if (!vt || IsBadReadPtr(vt, off + 4)) return NULL;
    return vt[off / 4];
}
static void set_ts(LONG s) { InterlockedExchange(&g_ts, s); g_state_t = now_ms(); g_stuck_logged = 0; }
static void wake(void) { if (g_mp_hwnd) PostMessageA(g_mp_hwnd, WM_MP_TURN, 0, 0); }

long turn_day(void) {
    __try { return g_clk ? *(long *)(g_clk + 0x4c) - g_d0 : -1; } __except (1) { return -1; }
}
int turn_active(void) { return g_ts != TS_OFF; }
int turn_paused(void) { return g_ts != TS_OFF && g_paused; }   /* mpundo: sc3undo's journal lives only while paused */

/* ------------------------------------------------------------------ turn lists */
typedef struct { long k; int sub; int n; DWORD len; BYTE *data; } TList;
static TList g_ring[RING];            /* normal turns, slot k % RING */
static TList g_subs[32];              /* sub-turns made while paused, in arrival order */
static int   g_nsubs;
typedef struct { BYTE *data; DWORD len, cap; int n; } Buf;
static Buf   g_pending;               /* host: commands not yet closed into a turn */
static DWORD g_host_seq;

static void buf_add(Buf *b, const BYTE *p, DWORD n) {
    if (b->len + n > b->cap) {
        DWORD c = b->cap ? b->cap * 2 : 4096;
        BYTE *nb;
        while (c < b->len + n) c *= 2;
        if (!(nb = (BYTE *)realloc(b->data, c))) return;
        b->data = nb; b->cap = c;
    }
    memcpy(b->data + b->len, p, n);
    b->len += n;
}
static void buf_free(Buf *b) { free(b->data); memset(b, 0, sizeof(*b)); }
static void tl_free(TList *t) { free(t->data); memset(t, 0, sizeof(*t)); t->k = -1; }
static void tl_set(TList *t, long k, int sub, int n, const BYTE *d, DWORD len) {
    free(t->data);
    t->k = k; t->sub = sub; t->n = n; t->len = len;
    t->data = (BYTE *)malloc(len ? len : 1);
    if (len) memcpy(t->data, d, len);
}
static void lists_clear(void) {
    int i;
    for (i = 0; i < RING; i++) tl_free(&g_ring[i]);
    for (i = 0; i < 32; i++) tl_free(&g_subs[i]);
    g_nsubs = 0;
}
static const TList *turn_list(long k) {
    const TList *t = &g_ring[k % RING];
    return t->k == k ? t : NULL;
}

/* ------------------------------------------------------------------ host: hashes of every peer, per boundary */
typedef struct { long k; int have; DWORD lo, hi; int n; BYTE *recs; } HEnt;
static HEnt g_hmine[RING];                         /* host's own hashes + records */
static HEnt g_hpeer[MP_MAX_PLAYERS][RING];         /* guests', by player id % MP_MAX_PLAYERS */
static long g_guest_k[MP_MAX_PLAYERS];             /* last boundary each guest reported */
static double g_guest_rx_t[MP_MAX_PLAYERS];         /* mpinet: when that report arrived (now_ms) */
static void hent_set(HEnt *h, long k, DWORD lo, DWORD hi, const BYTE *recs, int n) {
    free(h->recs);
    h->k = k; h->have = 1; h->lo = lo; h->hi = hi; h->n = n;
    h->recs = (BYTE *)malloc(16 * (n ? n : 1));
    if (n) memcpy(h->recs, recs, 16 * n);
}
static void hashes_clear(void) {
    int i, j;
    for (i = 0; i < RING; i++) { free(g_hmine[i].recs); memset(&g_hmine[i], 0, sizeof(HEnt)); g_hmine[i].k = -1; }
    for (j = 0; j < MP_MAX_PLAYERS; j++) {
        for (i = 0; i < RING; i++) { free(g_hpeer[j][i].recs); memset(&g_hpeer[j][i], 0, sizeof(HEnt)); g_hpeer[j][i].k = -1; }
        g_guest_k[j] = 0;
    }
}
void turn_resync_request(const char *why);
static int g_resync_streak;   /* resyncs since the last equal boundary */
static int g_resync_req;      /* tentative definition, also below; used by the turn start (mplan 2026-12-03) */
/* HOST-ONLY DISASTERS (mpdet, mp_det_disaster_mode): tornado, riot, UFO and the untested ones run on the host only
 * (turn_apply_msg). Until they are over the peers differ by design: mismatches are logged, not resynced. The host
 * resyncs once the SIMDSTR layer has no live instance (mp_det_disaster_busy at a boundary) after one was created, or
 * after 5 boundaries if none ever appeared. stock6: the host's tornado destroyed through the bulldozer Apply on the game
 * thread, so the command recorder relayed its demolitions to the guest as host commands before the resync. */
static int  g_hostonly, g_hostonly_seen;
static long g_hostonly_k;
static DWORD g_hostonly_base;   /* mp_det_instances_created() when the command applied */
static DWORD g_hostonly_id;
int turn_hostonly(void) { return g_hostonly; }
/* mpdis2: a disaster the sim started by itself (random disasters, SimPrefs bEnableDisasters from the host's START) whose
 * type is host-only. The sims are equal up to that minute, so every peer creates the instance at the same point and
 * calls this from mp_det's instance insert hook (SIMDSTR 0x10008195): every peer enters the host-only mode the command
 * path uses (turn_apply_msg) and the host resyncs once the layer is empty. Ignored before the clock runs (a load's
 * inserts) and while a host-only disaster is already pending. */
void turn_hostonly_auto(DWORD id) {
    LONG st = g_ts;
    if (g_hostonly || st == TS_OFF || st == TS_PRESTART || st == TS_PREHOLD || st == TS_STOPPED) return;
    g_hostonly_k = g_k; g_hostonly_id = id; g_hostonly_base = mp_det_instances_created(); g_hostonly_seen = 1;
    g_hostonly = 1;
    mp_log("TURN> the sim started host-only disaster 0x%08lX by itself (random) after boundary %ld: %s", id, g_k,
           mp_role() == 1 ? "host runs it, resync once it is over" : "this PC waits for the host's resync");
}
static long  g_simdis_k = -1;   /* test line simdisat: start a disaster outside the command path at boundary k */
static DWORD g_simdis_id;
static void host_compare(int pid, long k) {
    HEnt *a = &g_hmine[k % RING], *b = &g_hpeer[pid % MP_MAX_PLAYERS][k % RING];
    char diff[300];
    int i, j, nd = 0, dl = 0;
    if (a->k != k || b->k != k || !a->have || !b->have) return;
    b->have = 2;   /* compared */
    if (a->lo == b->lo && a->hi == b->hi) { g_hash_ok++; g_resync_streak = 0; return; }
    g_hash_bad++;
    diff[0] = 0;
    for (i = 0; i < a->n; i++) {
        DWORD *ra = (DWORD *)(a->recs + 16 * i), *rb = NULL;
        for (j = 0; j < b->n; j++) {
            DWORD *x = (DWORD *)(b->recs + 16 * j);
            if (x[0] == ra[0] && x[1] == ra[1] && x[2] == ra[2]) { rb = x; break; }
        }
        if (!rb || rb[3] != ra[3]) {
            nd++;
            if (dl < (int)sizeof(diff) - 40) dl += _snprintf(diff + dl, sizeof(diff) - dl, " %08lx:%08lx:%lx", ra[0], ra[1], ra[2]);
        }
    }
    diff[sizeof(diff) - 1] = 0;
    _snprintf(g_last_mismatch, sizeof(g_last_mismatch), "boundary %ld player %d: %08lX%08lX vs %08lX%08lX, %d record(s) differ:%s",
              k, pid, a->hi, a->lo, b->hi, b->lo, nd, diff);
    g_last_mismatch[sizeof(g_last_mismatch) - 1] = 0;
    if (g_hostonly) { mp_log("HASH> mismatch during the host-only disaster 0x%08lX (expected): %s", g_hostonly_id, g_last_mismatch); return; }
    mp_log("HASH> MISMATCH %s", g_last_mismatch);
    if (g_cfg_autoresync && g_resync_streak < 3) turn_resync_request(g_last_mismatch);
    else if (g_cfg_autoresync && g_resync_streak == 3) {
        g_resync_streak++;
        mp_log("HASH> 3 resyncs in a row without one equal boundary: no more automatic resyncs this session");
        mp_notice(SC3KEY("mp.resync_loop"), "Las ciudades siguen desincroniz\xe1ndose despu\xe9s de 3 recargas: se dejan de recargar",
                  "The cities keep going out of sync after 3 reloads: reloading stopped");
    }
}

/* Seeds, static RNGs, CRT rand, ticker ids, the SIMGEOM occupant-pick RNG split and SIMDSTR +0xb8: sc3mp_det.c
 * (stream mpdet), called through mp_det_begin / mp_det_after_load / mp_det_end / mp_det_thread / mp_det_applying. */

/* ------------------------------------------------------------------ sim queue + clock */
static DWORD queue_count(void) {
    BYTE *q = *(BYTE **)((BYTE *)g_sched + 0x14);
    return ((TC0)vslot(q, 0x70))(q, NULL);
}
static void push_marker(void) {
    BYTE *q = *(BYTE **)((BYTE *)g_sched + 0x14);
    LONG id = InterlockedIncrement(&g_marker);
    put32(g_item, MARKER); put32(g_item + 4, (DWORD)id); put32(g_item + 8, 0); put32(g_item + 12, 0);
    ((TC1)vslot(q, 0x0c))(q, NULL, (DWORD)g_item);
}
static TICKF g_tick_orig;
static void *g_sched_orig, *g_send_orig;

/* PARK ([mp] park, default 0 since run 19; run 11): the sim thread's work for a boundary (the day's commands 5..8 that tick_day
 * queues, and what the applied commands queue) runs while the game thread is parked in turn_pump, so no message
 * handler on the game thread changes the city while the sim thread reads it. Without it the flammability pass (SIMSERV,
 * registry phase 2, sim thread) read plumbing answers in the middle of their update and boundary 1 differed in 51-53
 * tiles of 206c6e7c:61448030, with every input equal at the boundaries before and after. The boundary is marked
 * PREHOLD before tick_day runs, so the day's first command already waits for the park.
 * Run 11 was wrong about the cause (the occupant picks and heap RNGs below were it): with those fixed, run 19 kept every
 * boundary equal for 60 days with park off, so it is off by default and kept as a switch. */
static HANDLE g_park_evt;
static int g_cfg_park = 0, g_park_timeouts;
static void park_until(LONG target) {
    double t0 = now_ms();
    if (!g_cfg_park) return;
    SetEvent(g_park_evt);
    while (g_ts != target && g_ts != TS_OFF && now_ms() - t0 < 10000) Sleep(1);
    ResetEvent(g_park_evt);
    if (g_ts != target && g_ts != TS_OFF) mp_log("TURN> park: %s not reached in 10 s at boundary %ld (state %s)", k_ts[target], g_k, k_ts[g_ts]);
}
static void __fastcall tick_hook(BYTE *clk) {
    long k;
    g_tid_clock = GetCurrentThreadId();
    mp_det_thread(MP_DET_CLOCK);
    if (g_ts == TS_RUN && clk == g_clk && *(long *)(clk + 0x4c) + 1 - g_d0 >= g_next)
        InterlockedCompareExchange(&g_ts, TS_PREHOLD, TS_RUN);   /* before tick_day queues the day's commands */
    g_tick_orig(clk);
    if ((g_ts != TS_RUN && g_ts != TS_PREHOLD) || clk != g_clk) return;
    k = *(long *)(clk + 0x4c) - g_d0;
    if (k < g_next) return;
    if (k != g_next) mp_log("TURN> day +%ld reached, expected boundary %ld", k, g_next);
    g_next = k + g_L;
    *(long *)(clk + 0x54) += 1;                              /* hold (inside the clock lock, as mpstep / twin.js) */
    *(DWORD *)(clk + 0x5c) = *(DWORD *)(clk + 0x60);
    /* MINUTE MODE (mpdet): while a disaster runs its loops sit in the clock's minute buckets (+0x04 / +0x08 lists not
     * empty), and the catch-up loop is `while acc >= +0x68: tier1(); acc -= +0x68` (SIMCITY 0x1000a8ea..0x1000a8fa), with
     * no pause check inside. tick_day is then reached from tier 2 (call site 0x1000aa2e) in the middle of that loop, and
     * acc = ms per day would run ~1,439 more game minutes past the boundary. One minute's worth ends the loop after this
     * minute's subtract, as acc = ms per day does for the day loop (0x1000a8ce..0x1000a8de). */
    {   BYTE **l1 = (BYTE **)(clk + 4), **l2 = (BYTE **)(clk + 8);
        if ((*l1 && *(BYTE **)*l1 != *l1) || (*l2 && *(BYTE **)*l2 != *l2)) *(DWORD *)(clk + 0x5c) = *(DWORD *)(clk + 0x68); }
    g_k = k;
    g_hold_t = now_ms();
    if (g_sched) { set_ts(TS_DRAIN); push_marker(); }        /* mpstep --mark clock */
    else set_ts(TS_MARKPEND);
    wake();
}
static DWORD __fastcall sched_hook(BYTE *s, void *e, DWORD *cmd) {
    DWORD code = 0, id = 0, r;
    LONG st;
    g_tid_sim = GetCurrentThreadId();
    mp_det_thread(MP_DET_SIM);
    g_sched = s;   /* always: a session load makes a new scheduler */
    st = g_ts;
    if (g_cfg_park && g_park_evt && (st == TS_PREHOLD || st == TS_DRAIN || st == TS_MARKPEND || st == TS_DRAIN2)) {
        if (WaitForSingleObject(g_park_evt, 3000) == WAIT_TIMEOUT && g_park_timeouts++ < 5)
            mp_log("TURN> sim thread waited 3 s for the game thread to park (state %s, boundary %ld)", k_ts[g_ts], g_k);
    }
    __try { if (cmd) { code = cmd[0]; id = cmd[1]; } } __except (1) { }
    r = ((TC1)g_sched_orig)(s, e, (DWORD)cmd);
    if (code == MARKER && (LONG)id == g_marker) InterlockedExchange(&g_marker_done, (LONG)id);
    st = g_ts;
    if ((st == TS_DRAIN || st == TS_DRAIN2) && g_marker_done == g_marker && queue_count() == 0) {
        if (InterlockedCompareExchange(&g_ts, st + 1, st) == st) wake();
    } else if (st == TS_MARKPEND && g_clk) {
        if (InterlockedCompareExchange(&g_ts, TS_DRAIN, TS_MARKPEND) == TS_MARKPEND) push_marker();
    }
    return r;
}
static DWORD __fastcall send_hook(BYTE *srv, void *e, DWORD *msg) {
    __try {
        if (msg && msg[0] == MSGMARK && (LONG)msg[1] == g_msgmark && g_ts == TS_MSGWAIT) { set_ts(TS_MSGDONE); wake(); }
    } __except (1) { }
    return ((TC1)g_send_orig)(srv, e, (DWORD)msg);
}
/* (Run 7 deferred the flammability layer's occupant-message recompute, SIMSERV 0x1000cb58, to the boundary. Run 15
 * showed those messages run on the sim thread, so that hook never fired: removed. The cause was the RNGs below.) */
/* probe (SC3MP_HASHDUMP set): which thread runs the flammability simulator (SIMSERV vtable slot 0x1001f244 ->
 * FUN_1000c50a(phase); phase 2 runs the incremental pass FUN_1000c523) */
static void *g_flamsim_orig;
static volatile LONG g_flamsim_n[3];
static DWORD __fastcall flamsim_hook(BYTE *t, void *e, DWORD phase) {
    DWORD tid = GetCurrentThreadId();
    int w = tid == g_tid_sim ? 0 : tid == g_tid_clock ? 1 : 2;
    InterlockedIncrement(&g_flamsim_n[w]);
    if (g_flamsim_n[w] <= 2) mp_log("PROBE> flammability simulator phase %lu on %s thread %04lx (day +%ld, %s)", phase,
                                    w == 0 ? "sim" : w == 1 ? "clock" : "OTHER", tid, turn_day(), k_ts[g_ts]);
    return ((TC1)g_flamsim_orig)(t, e, phase);
}
/* OCCUPANT PICKS (run 12): the SIMGEOM occupant-pick RNG split lives in sc3mp_det.c (GEOMRNG). */
/* probe (SC3MP_HASHDUMP): every sc3_flam_compute_tile call in the divergent area (tiles 60..110 x 185..200, both
 * orientations) on days 0..2: thread, call site, tile, result */
typedef BYTE (__fastcall *FLAMC)(void *, void *, DWORD, DWORD);
static void *g_flamc_orig;
static volatile LONG g_flamc_logged;
static DWORD g_fc_n[3][4], g_fc_h[3][4];   /* [site][thread]: calls, FNV of (x, z, result) */
static BYTE flamc_common(void *t, void *e, DWORD x, DWORD z, int site) {
    BYTE r = ((FLAMC)g_flamc_orig)(t, e, x, z);
    DWORD tid = GetCurrentThreadId();
    int w = tid == g_tid_sim ? 0 : tid == g_game_tid ? 1 : tid == g_tid_clock ? 2 : 3;
    DWORD h = g_fc_h[site][w] ? g_fc_h[site][w] : 0x811c9dc5;
    h = (h ^ x) * 0x01000193; h = (h ^ z) * 0x01000193; h = (h ^ r) * 0x01000193;
    g_fc_h[site][w] = h; g_fc_n[site][w]++;
    if (site == 0 && g_fc_n[0][w] <= 2184 && turn_day() == 1) {   /* day 1's pass: tile, result, plumbing answer */
        typedef DWORD (__fastcall *Q2)(void *, void *, DWORD, DWORD);
        static BYTE rec[2184 * 6];
        BYTE *pl = *(BYTE **)((BYTE *)t + 0x2c);
        DWORD i = g_fc_n[0][w] - 1, pw = 0xff;
        __try { pw = ((Q2)vslot(pl, 0x48))(pl, NULL, x, z) & 0xff; } __except (1) { }
        rec[6 * i] = (BYTE)x; rec[6 * i + 1] = (BYTE)z; rec[6 * i + 2] = r; rec[6 * i + 3] = (BYTE)pw;
        rec[6 * i + 4] = (BYTE)w; rec[6 * i + 5] = 0;
        if (i == 2183) {
            char dd[MAX_PATH], path[MAX_PATH];
            if (GetEnvironmentVariableA("SC3MP_HASHDUMP", dd, sizeof(dd))) {
                HANDLE f;
                DWORD wr;
                _snprintf(path, sizeof(path), "%s\\%lu_flam_day1.bin", dd, GetCurrentProcessId());
                path[sizeof(path) - 1] = 0;
                f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
                if (f != INVALID_HANDLE_VALUE) { WriteFile(f, rec, sizeof(rec), &wr, NULL); CloseHandle(f); }
            }
        }
    }
    return r;
}
static void flamc_report(void) {
    char v[8];
    int i;
    if (!g_flamc_orig || g_k > 3 || !GetEnvironmentVariableA("SC3MP_HASHDUMP", v, sizeof(v))) return;
    for (i = 0; i < 3; i++)
        mp_log("PROBE> boundary %ld flam %s: sim %lu/%08lX game %lu/%08lX clock %lu/%08lX other %lu/%08lX", g_k, i == 0 ? "pass" : i == 1 ? "lazy" : "msg",
               g_fc_n[i][0], g_fc_h[i][0], g_fc_n[i][1], g_fc_h[i][1], g_fc_n[i][2], g_fc_h[i][2], g_fc_n[i][3], g_fc_h[i][3]);
}
static BYTE __fastcall flamc_inc(void *t, void *e, DWORD x, DWORD z) { return flamc_common(t, e, x, z, 0); }
static BYTE __fastcall flamc_lazy(void *t, void *e, DWORD x, DWORD z) { return flamc_common(t, e, x, z, 1); }
static BYTE __fastcall flamc_msg(void *t, void *e, DWORD x, DWORD z) { return flamc_common(t, e, x, z, 2); }
/* TICKER IDS (run 17): sc3mp_det.c (TICKER), mp_ticker_ui is there too. */
static int patch_e8(BYTE *site, void *fn, void **orig_out) {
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
static int patch_slot(DWORD *slot, void *fn, void **orig_out) {
    DWORD old;
    if (*slot == (DWORD)fn) return 1;
    *orig_out = (void *)*slot;
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *slot = (DWORD)fn;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}
static int engine_install(void) {
    static int done;
    HMODULE gz = GetModuleHandleA("GZServiceD.dll");
    BYTE *sc;
    int ok = 1;
    if (done) return 1;
    g_sc = GetModuleHandleA("SIMCITY.DLL");
    if (!g_sc || !gz) return 0;
    sc = (BYTE *)g_sc;
    ok &= patch_e8(sc + 0xa8d0, (void *)tick_hook, (void **)&g_tick_orig);
    ok &= patch_e8(sc + 0xaa2e, (void *)tick_hook, (void **)&g_tick_orig);
    if ((DWORD)g_tick_orig != (DWORD)sc + 0xaa4d) { mp_log("TURN> tick_day call sites do not go to SIMCITY+0xaa4d"); ok = 0; }
    ok &= patch_slot((DWORD *)(sc + 0x1315c), (void *)sched_hook, &g_sched_orig);
    ok &= patch_slot((DWORD *)((BYTE *)gz + 0x14624), (void *)send_hook, &g_send_orig);
    {   HMODULE sv = GetModuleHandleA("SIMSERV.DLL");
        char pv[8];
        if (sv && GetEnvironmentVariableA("SC3MP_HASHDUMP", pv, sizeof(pv))) {
            patch_e8((BYTE *)sv + 0xc53d, (void *)flamc_inc, &g_flamc_orig);
            patch_e8((BYTE *)sv + 0xc5e8, (void *)flamc_lazy, &g_flamc_orig);
            patch_e8((BYTE *)sv + 0xcbc4, (void *)flamc_msg, &g_flamc_orig);
        } }
    {   HMODULE sv = GetModuleHandleA("SIMSERV.DLL");
        char pv[8];
        if (sv && GetEnvironmentVariableA("SC3MP_HASHDUMP", pv, sizeof(pv)) && *(DWORD *)((BYTE *)sv + 0x1f244) == (DWORD)sv + 0xc50a)
            patch_slot((DWORD *)((BYTE *)sv + 0x1f244), (void *)flamsim_hook, &g_flamsim_orig);
    }
    mp_log("TURN> engine hooks: tick_day call sites SIMCITY+0xa8d0 / +0xaa2e, run_command slot SIMCITY+0x1315c (was 0x%08lX), "
           "message send slot GZServiceD+0x14624 (was 0x%08lX): %s", (DWORD)g_sched_orig, (DWORD)g_send_orig, ok ? "ok" : "FAILED");
    done = ok;
    return ok;
}

/* ------------------------------------------------------------------ start / stop */
static void clock_period(void) {
    BYTE *tm = g_clk + 0x20;
    DWORD before = *(DWORD *)(tm + 0x14);
    if (g_cfg_period <= 0) return;
    __try { ((TC1)((BYTE *)g_sc + 0xbf18))(tm, NULL, (DWORD)g_cfg_period); }
    __except (1) { mp_log("TURN> SetPeriod threw"); return; }
    mp_log("TURN> clock timer period %lu -> %lu ms", before, *(DWORD *)(tm + 0x14));
}
void turn_on_start(DWORD seed, long start_day, int turn_days, int delay, DWORD epoch) {
    BYTE *city = mp_city();
    long day;
    if (!QueryPerformanceFrequency(&g_freq)) g_freq.QuadPart = 1000;
    if (!city || !engine_install()) { mp_log("TURN> cannot start: %s", city ? "engine hooks missing" : "no city"); return; }
    g_city = city;
    g_clk = *(BYTE **)(city + 0x130);
    if (!g_clk || *(DWORD *)g_clk != (DWORD)g_sc + 0x13988) { mp_log("TURN> no clock"); g_clk = NULL; return; }
    g_srv = mp_msg_server();
    cmd_set_game_tid(GetCurrentThreadId());
    g_game_tid = GetCurrentThreadId();
    cmd_install(city, g_srv);
    day = *(long *)(g_clk + 0x4c);
    if (day != start_day) mp_log("TURN> my clock day %ld differs from START's %ld", day, start_day);
    g_d0 = start_day;
    g_L = turn_days > 0 ? turn_days : 1;
    g_D = delay >= 0 && delay < RING / 4 ? delay : 2;
    g_epoch = epoch; g_seed = seed;
    g_sched = NULL;   /* the load made a new scheduler: the first run_command after this sets it (TS_MARKPEND) */
    g_next = g_L; g_k = 0;
    g_paused = 0; g_sub_applied = 0; g_host_sub = 0; g_pause_k = -1;
    g_start_lag = g_start_lag_next; g_start_lag_next = 0;   /* mpinet: host only, set by the session for this START */
    g_hostonly = 0;   /* a new epoch (START / resync): every peer has the same city again */
    g_hash_ok = g_hash_bad = 0; g_turns = 0; g_cmds_applied = 0;   /* per epoch (status file); resyncs keep counting */
    g_wait_sum = g_wait_max = g_lat_sum = g_lat_max = 0; g_stall50 = g_stall250 = g_lat_n = 0; g_latq_h = g_latq_n = 0;   /* mpinet */
    g_epoch_t0 = 0;
    lists_clear();
    hashes_clear();
    /* mplan LAN rehearsal 2026-12-03: a guest HASH for the old epoch that arrived during the resync transfer failed its
     * compare and set g_resync_req; it fired a second RESYNC at the new epoch's boundary 1. A new epoch starts clean. */
    g_resync_req = 0;
    clock_period();
    /* PRESTART: the clock stays held until the city has finished StartCitySimulation (city vt+0x1dc, SIMCITY
     * 0x10006bfa, run from a city message on the game thread; it calls every layer's SimulationBegin and sets the byte
     * city+0x12c = 1 at its end). Run 2: without this hold the host's first day ran before or after it depending on
     * wall time, and boundary 1 differed in the flammability layer (206c6e7c:61448030) and record 013dee82:828d0a2f:b
     * (013dee82 is the interface StartCitySimulation asks every layer for). The session's unpause posts run meanwhile. */
    ((RESUMEF)((BYTE *)g_sc + 0xa0ec))(g_clk);   /* sc3_simclock_pause */
    g_prestart_t = now_ms();
    g_day_seen = -1;
    set_ts(TS_PRESTART);
    cmd_set_mode(CMD_REFUSE);   /* a player action now would run on this PC only: refused until the clock runs */
    mp_log("TURN> prestart hold: city+0x12c %u, clock pause %ld, user pause %ld, hidden %ld, speed %ld, ms/day %lu",
           city[0x12c], *(long *)(g_clk + 0x54), *(long *)(city + 0x140), *(long *)(city + 0x144), *(long *)(g_clk + 0x50),
           *(DWORD *)(g_clk + 0x60));
    mp_det_seed_dump();
    mp_log("TURN> START epoch %lu: day %ld, turn %d day(s), input delay %d turn(s), credit %d, hash %d, seed 0x%08lX",
           epoch, start_day, g_L, g_D, g_cfg_credit, g_cfg_hash, seed);
}
/* release = 1: the session ended and the city stays: let its clock run again */
void turn_stop(int release, const char *why) {
    LONG st = g_ts;
    cmd_set_mode(CMD_PASS);
    if (st == TS_OFF) return;
    set_ts(TS_OFF);
    if (release && g_clk && mp_city() == g_city && st != TS_RUN) {
        __try { ((RESUMEF)((BYTE *)g_sc + 0xa145))(g_clk); } __except (1) { }
        mp_log("TURN> hold released (%s)", why);
    }
    if (release && g_paused) { mp_city_post(MPM_RESUME, 0); }
    mp_log("TURN> stop (%s) in state %s at boundary %ld: %lu turns, %lu commands applied, hashes %lu equal / %lu different",
           why, k_ts[st], g_k, g_turns, g_cmds_applied, g_hash_ok, g_hash_bad);
    g_paused = 0;
    if (release) { buf_free(&g_pending); lists_clear(); }
}
/* mpgameover: the city this engine ran is about to be replaced by the host's next city; its clock stops now
 * (sc3_simclock_pause SIMCITY 0x1000a0ec, as the prestart hold). The load replaces the clock, so nothing resumes it. */
void turn_freeze(const char *why) {
    static BYTE *frozen;
    if (!g_clk || !g_sc || mp_city() != g_city || frozen == g_clk) return;
    __try { ((RESUMEF)((BYTE *)g_sc + 0xa0ec))(g_clk); frozen = g_clk; mp_log("TURN> clock stopped (%s)", why); }
    __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TURN> clock stop threw (%s)", why); }
}
void turn_set_config(int delay, int period, int credit, int hash, int autoresync, int hashlog) {
    g_cfg_delay = delay; g_cfg_period = period; g_cfg_credit = credit; g_cfg_hash = hash; g_cfg_autoresync = autoresync;
    g_cfg_hashlog = hashlog;
    if (!g_park_evt) g_park_evt = CreateEventA(NULL, TRUE, FALSE, NULL);
    {   char v[16];
        g_cfg_park = GetPrivateProfileIntA("mp", "park", 0, g_mp_ini);
        if (GetEnvironmentVariableA("SC3MP_PARK", v, sizeof(v))) g_cfg_park = atoi(v);
        g_cfg_settle = GetPrivateProfileIntA("mp", "settle_ms", 300, g_mp_ini);
        if (GetEnvironmentVariableA("SC3MP_SETTLE_MS", v, sizeof(v))) g_cfg_settle = atoi(v);
        if (GetEnvironmentVariableA("SC3MP_AUTO_RESYNC", v, sizeof(v))) g_cfg_autoresync = atoi(v);   /* tests (mpdis2): measure a divergence to the end */
    }
}
int turn_cfg_delay(void) { return g_cfg_delay; }

/* ------------------------------------------------------------------ commands */
/* a local player's command (sc3mp_cmd.c): guest -> CMD to the host; host -> its pending list (or a sub-turn) */
static void host_take_cmd(const BYTE *rec, DWORD len, int from);
void turn_local_cmd(const BYTE *rec, DWORD len) {
    g_cmds_sent++;
    if (g_latq_n < LATQ) { g_latq[(g_latq_h + g_latq_n) % LATQ] = now_ms(); g_latq_n++; }   /* mpinet: own-command latency */
    mp_log("CMD> local %s (%lu bytes) at day +%ld", cmd_class_name(*(const WORD *)rec), len, turn_day());
    if (mp_role() == 1) host_take_cmd(rec, len, 0);
    else if (mp_role() == 2) mp_send_host(MPF_CMD, rec, len, NULL, 0);
}
static void host_broadcast_turn(long k, int sub, int n, const BYTE *d, DWORD len) {
    BYTE h[16];
    put32(h, g_epoch); put32(h + 4, (DWORD)k); put32(h + 8, (DWORD)sub); put32(h + 12, (DWORD)n);
    mp_broadcast(MPF_TURN, h, 16, d, len);
}
static void host_take_cmd(const BYTE *rec, DWORD len, int from) {
    BYTE tmp[65536 + 16];
    if (len < 12 || len > sizeof(tmp)) return;
    memcpy(tmp, rec, len);
    put32(tmp + 4, (g_host_seq++ & 0x00ffffffu) | ((DWORD)(from & 0xff) << 24));   /* mpundo: the player in the top byte */
    if (g_paused && g_ts != TS_OFF) {                    /* paused at g_k: relay at once as a sub-turn */
        int sub = ++g_host_sub;
        put32(tmp + 8, (DWORD)g_k);
        if (g_nsubs < 32) { tl_set(&g_subs[g_nsubs], g_k, sub, 1, tmp, len); g_nsubs++; }
        host_broadcast_turn(g_k, sub, 1, tmp, len);
        mp_log("TURN> sub-turn %ld.%d: %s from player %d", g_k, sub, cmd_class_name(*(WORD *)tmp), from);
        wake();
        return;
    }
    buf_add(&g_pending, tmp, len);
    g_pending.n++;
    mp_log("CMD> host queued %s from player %d (seq %lu, %d pending)", cmd_class_name(*(WORD *)tmp), from, g_host_seq - 1, g_pending.n);
}
/* host at boundary k: close TURN(k + D) */
static void host_close(long k) {
    long t = k + g_D;
    DWORD off;
    for (off = 0; off < g_pending.len;) {       /* stamp the boundary the records apply at */
        WORD l = *(WORD *)(g_pending.data + off + 2);
        put32(g_pending.data + off + 8, (DWORD)t);
        off += 12 + l;
    }
    tl_set(&g_ring[t % RING], t, 0, g_pending.n, g_pending.data, g_pending.len);
    host_broadcast_turn(t, 0, g_pending.n, g_pending.data, g_pending.len);
    if (g_pending.n) mp_log("TURN> closed turn %ld with %d command(s)", t, g_pending.n);
    g_pending.len = 0; g_pending.n = 0;
}
/* message commands (class 21): pause and resume are the engine's; the rest are posted as the player posted them */
DWORD turn_apply_msg(const DWORD *m, char *out, int cap) {
    if (m[0] == 0x6373D4E2u && mp_det_disaster_mode(m[1]) == MP_DET_HOST_ONLY) {
        g_hostonly = 1; g_hostonly_seen = 0; g_hostonly_k = g_k; g_hostonly_id = m[1]; g_hostonly_base = mp_det_instances_created();
        if (mp_role() != 1) {
            _snprintf(out, cap, "disaster 0x%08lX: host only, this PC waits for the resync", m[1]);
            return 1;
        }
        mp_city_post4(m);
        _snprintf(out, cap, "disaster 0x%08lX: host only (resync once it is over)", m[1]);
        return 1;
    }
    if (m[0] == 0x6373D4E2u) {
        /* mpdet: the disaster (or parade) starts NOW, at the held boundary, on every PC: delivered with MessageSend
         * (message server vt+0x0c). Posted, it ran whenever the next frame drained the queue, after the clock was
         * released, so each PC started it at another game minute (stock1 quake: 19 sections differed one day later). */
        typedef BYTE (__fastcall *SEND)(void *self, void *edx, DWORD *msg);
        BYTE *srv = mp_msg_server();
        DWORD mm[4];
        int ok = 0;
        memcpy(mm, m, 16);
        if (srv) { __try { ((SEND)(*(DWORD **)srv)[0x0c / 4])(srv, NULL, mm); ok = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { } }
        _snprintf(out, cap, "message 0x%08lX %lu %lu %lu (sent now: %s, mode %d)", m[0], m[1], m[2], m[3], ok ? "ok" : "FAILED",
                  mp_det_disaster_mode(m[1]));
        return 1;
    }
    if (m[0] == MPM_PAUSE) {
        if (!g_paused) { g_paused = 1; mp_city_post(MPM_PAUSE, m[1]); }
        _snprintf(out, cap, "pause (held at boundary %ld)", g_k);
        return 1;
    }
    if (m[0] == MPM_RESUME) {
        if (g_paused) { g_paused = 0; mp_city_post(MPM_RESUME, m[1]); }
        _snprintf(out, cap, "resume");
        return 1;
    }
    mp_city_post4(m);
    _snprintf(out, cap, "message 0x%08lX %lu %lu %lu", m[0], m[1], m[2], m[3]);
    return 1;
}
static int apply_list(const BYTE *d, DWORD len, int n, long k, int sub) {
    DWORD off = 0;
    int i = 0;
    BYTE *city = mp_city();
    mp_det_applying(1);
    while (off + 12 <= len && i < n) {
        WORD l = *(const WORD *)(d + off + 2);
        char desc[300];
        DWORD r;
        if (off + 12 + l > len) break;
        if (g_latq_n && (int)(get32(d + off + 4) >> 24) == mp_my_id()) {   /* mpinet: one of mine, in order */
            double lat = now_ms() - g_latq[g_latq_h];
            g_latq_h = (g_latq_h + 1) % LATQ; g_latq_n--;
            g_lat_sum += lat; g_lat_n++;
            if (lat > g_lat_max) g_lat_max = lat;
        }
        r = cmd_apply(city, d + off, 12 + l, desc, sizeof(desc));
        mp_log("APPLY> %ld.%d seq %lu %s: %s", k, sub, get32(d + off + 4), cmd_class_name(*(const WORD *)(d + off)), desc);
        (void)r;
        off += 12 + l; i++;
        g_cmds_applied++;
    }
    mp_det_applying(0);
    return i;
}

/* ------------------------------------------------------------------ hashing at the boundary */
/* test probe (SC3MP_HASHDUMP set, boundaries 0..3): the plumbing layer's per-tile answer that sc3_flam_compute_tile
 * reads (city vt+0x154 PlumbingLayer, vt+0x48(x, z)), over the whole map: count of nonzero answers + FNV of the bitmap */
static void probe_plumbing(void) {
    typedef DWORD (__fastcall *Q2)(void *, void *, DWORD, DWORD);
    BYTE *c = mp_city(), *pl;
    DWORD nx, nz, x, z, h = 0x811c9dc5, cnt = 0;
    char v[8];
    if (!c || g_k > 3 || !GetEnvironmentVariableA("SC3MP_HASHDUMP", v, sizeof(v))) return;
    __try {
        pl = (BYTE *)((TC0)vslot(c, 0x154))(c, NULL);
        nx = ((TC0)vslot(c, 0xcc))(c, NULL);
        nz = ((TC0)vslot(c, 0xd0))(c, NULL);
        for (x = 0; x < nx; x++) for (z = 0; z < nz; z++) {
            DWORD w = ((Q2)vslot(pl, 0x48))(pl, NULL, x, z) & 0xff;
            if (w) cnt++;
            h ^= w; h *= 0x01000193;
        }
        mp_log("PROBE> boundary %ld: plumbing vt+0x48 nonzero on %lu of %lux%lu tiles, fnv %08lX", g_k, cnt, nx, nz, h);
    } __except (1) { mp_log("PROBE> plumbing probe threw 0x%08lX", GetExceptionCode()); }
}
/* probe: the scheduler's registry lists, phase 0..2 (sched+0x44+4*phase -> list head; node = {next, prev, object}),
 * in iteration order, as "<module>+<vtable rva>" of each object */
static void probe_registry(void) {
    char v[8], line[1400];
    int ph;
    BYTE *sch = (BYTE *)g_sched;
    if (!sch || g_k > 1 || !GetEnvironmentVariableA("SC3MP_HASHDUMP", v, sizeof(v))) return;
    for (ph = 0; ph < 3; ph++) {
        int l = 0, n = 0;
        __try {
            DWORD *listobj = *(DWORD **)(sch + 0x44 + 4 * ph), **head = (DWORD **)listobj[0], **node;   /* list -> sentinel */
            for (node = (DWORD **)*head; node != head && n < 200; node = (DWORD **)*node, n++) {
                BYTE *obj = (BYTE *)node[2];
                MEMORY_BASIC_INFORMATION mbi;
                char path[MAX_PATH], *b;
                DWORD vt = obj ? *(DWORD *)obj : 0;
                path[0] = 0;
                if (vt && VirtualQuery((void *)vt, &mbi, sizeof(mbi))) GetModuleFileNameA((HMODULE)mbi.AllocationBase, path, sizeof(path));
                b = strrchr(path, '\\');
                if (l < (int)sizeof(line) - 60) l += _snprintf(line + l, sizeof(line) - l, " %s+%lx", b ? b + 1 : "?", vt - (DWORD)mbi.AllocationBase);
            }
        } __except (1) { l += _snprintf(line + l, sizeof(line) - l, " (threw)"); }
        line[sizeof(line) - 1] = 0;
        mp_log("PROBE> boundary %ld registry phase %d (%d):%s", g_k, ph, n, l ? line : "");
    }
}
static void boundary_report(void) {
    mp_det_trace_boundary(g_k);
    flamc_report();
    probe_registry();
    probe_plumbing();
    DWORD h[2] = { 0, 0 }, us = 0;
    static BYTE recs[16 * 256];
    int nrec = 0, rc = -1;
    if (g_cfg_hash) {
        char dd[MAX_PATH], dir[MAX_PATH];
        int dump = g_k <= 3 && GetEnvironmentVariableA("SC3MP_HASHDUMP", dd, sizeof(dd)) && dd[0];
        if (dump) {   /* test: the record bytes of the first boundaries, <dir>\<pid>_e<epoch>_k<k>\ (mphash dump format) */
            CreateDirectoryA(dd, NULL);
            _snprintf(dir, sizeof(dir), "%s\\%lu_e%lu_k%ld", dd, GetCurrentProcessId(), g_epoch, g_k);
            dir[sizeof(dir) - 1] = 0;
            CreateDirectoryA(dir, NULL);
            hash_dump_dir(dir);
        }
        rc = hash_now(mp_city(), h, recs, 256, &nrec, &us);
        if (dump) hash_dump_dir(NULL);
        g_hash_us_sum += us;
        g_last_lo = h[0]; g_last_hi = h[1];
    }
    if (mp_role() == 1) {
        int i, ids[MP_MAX_PLAYERS], n;
        if (rc == 0) hent_set(&g_hmine[g_k % RING], g_k, h[0], h[1], recs, nrec);
        n = mp_guest_ids(ids, MP_MAX_PLAYERS);
        for (i = 0; i < n; i++) host_compare(ids[i], g_k);
        host_close(g_k);
    } else if (mp_role() == 2) {
        BYTE hdr[20];
        put32(hdr, g_epoch); put32(hdr + 4, (DWORD)g_k); put32(hdr + 8, h[0]); put32(hdr + 12, h[1]); put32(hdr + 16, (DWORD)(rc == 0 ? nrec : 0));
        mp_send_host(MPF_HASH, hdr, 20, recs, rc == 0 ? 16 * nrec : 0);
    }
    if (g_cfg_hashlog || g_k % 10 == 0)
        mp_log("TURN> boundary %ld: hash %08lX%08lX (%d records, %lu us), held %.1f ms so far", g_k, h[1], h[0], nrec, us, now_ms() - g_hold_t);
}
static int can_go(void) {
    if (g_k > g_D && !turn_list(g_k)) return 0;
    if (mp_role() == 1) {
        int i, ids[MP_MAX_PLAYERS], n = mp_guest_ids(ids, MP_MAX_PLAYERS);
        for (i = 0; i < n; i++) if (g_guest_k[ids[i] % MP_MAX_PLAYERS] < g_k - g_D) return 0;
    }
    return 1;
}
static void release_hold(void) {
    double held = now_ms() - g_hold_t;
    if (g_cfg_credit) {
        DWORD ms = *(DWORD *)(g_clk + 0x60), cap = g_L * ms > 0 ? g_L * ms - 1 : 0, add = (DWORD)held;
        if (add > cap) add = cap;
        *(DWORD *)(g_clk + 0x5c) += add;
    }
    if ((DWORD)held > g_wait_ms_max) g_wait_ms_max = (DWORD)held;
    g_turns++;
    set_ts(TS_RUN);
    ((RESUMEF)((BYTE *)g_sc + 0xa145))(g_clk);
}
static void do_resync(void);
static int g_resync_req;
void turn_resync_request(const char *why);
static char g_resync_why[400];
void turn_resync_request(const char *why) {
    if (g_resync_req) return;
    g_resync_req = 1;
    lstrcpynA(g_resync_why, why ? why : "", sizeof(g_resync_why));
    mp_log("TURN> resync requested: %s", g_resync_why);
    wake();
}
/* held, drained, this boundary's commands applied */
static void after_apply(void) {
    hold_at_boundary(g_k);   /* mpmodal: test line fundsat (sc3mp_hold.c) */
    if (g_saveat >= 0 && g_k >= g_saveat) {
        int ok;
        mp_log("TEST> saving at boundary %ld to %s", g_k, g_savepath);
        ok = mp_game_save(g_savepath);
        mp_log("TEST> saved at boundary %ld to %s: %s", g_k, g_savepath, ok ? "ok" : "FAILED");
        g_saveat = -1;
        set_ts(TS_STOPPED);
        return;
    }
    if (g_simdis_k >= 0 && g_k >= g_simdis_k) {   /* test: what a random start does, on every PC at the same boundary */
        typedef BYTE (__fastcall *SEND)(void *self, void *edx, DWORD *msg);
        BYTE *srv = mp_msg_server();
        DWORD mm[4] = { 0x6373D4E2u, g_simdis_id, 0, 0 };
        int ok = 0;
        if (srv) { __try { ((SEND)(*(DWORD **)srv)[0x0c / 4])(srv, NULL, mm); ok = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { } }
        mp_log("TEST> simdis: disaster 0x%08lX started outside the command path at boundary %ld: %s", g_simdis_id, g_k, ok ? "ok" : "FAILED");
        g_simdis_k = -1;
    }
    if (g_hostonly && mp_role() == 1 && !g_resync_req) {
        int busy = mp_det_disaster_busy();
        if (busy > 0 || mp_det_instances_created() != g_hostonly_base) g_hostonly_seen = 1;   /* a short one can start and end within a turn */
        if ((g_hostonly_seen && busy <= 0) || (!g_hostonly_seen && g_k - g_hostonly_k >= 5)) {
            char why[96];
            _snprintf(why, sizeof(why), "host-only disaster 0x%08lX over at boundary %ld (%s)", g_hostonly_id, g_k,
                      g_hostonly_seen ? "no live instance" : "none started in 5 boundaries");
            g_hostonly = 0;
            turn_resync_request(why);
        }
    }
    if (g_resync_req && mp_role() == 1) { do_resync(); return; }
    if (g_paused) {
        if (g_pause_k != g_k) { g_pause_k = g_k; g_sub_applied = 0; g_host_sub = 0; mp_log("TURN> paused at boundary %ld", g_k); }
        set_ts(TS_PAUSED);
        return;
    }
    release_hold();
}
static void start_drain2(void) { set_ts(TS_DRAIN2); push_marker(); park_until(TS_DRAINED2); }

int cmd_busy(void);   /* sc3mp_cmd.c: the bridge type window is open from a recording hook (mpforce) */
void turn_pump(void) {
    int guard;
    if (cmd_busy()) return;   /* mpforce: its modal loop pumps WM_MP_TICK; no apply nested inside a tool's Apply */
    for (guard = 0; guard < 16; guard++) {
        LONG st = g_ts;
        switch (st) {
        case TS_DRAIN: case TS_MARKPEND:
            park_until(TS_DRAINED);
            if (g_ts == TS_DRAINED) continue;
            return;
        case TS_DRAINED:
            g_msgmark++;
            g_msg_t = now_ms();
            set_ts(TS_MSGWAIT);
            if (!mp_city_post(MSGMARK, (DWORD)g_msgmark)) { mp_log("TURN> message marker post failed"); set_ts(TS_MSGDONE); continue; }
            return;
        case TS_MSGWAIT:
            if (now_ms() - g_msg_t > 2000) { mp_log("TURN> message marker not delivered in 2 s at boundary %ld, going on", g_k); set_ts(TS_MSGDONE); continue; }
            return;
        case TS_MSGDONE:
            boundary_report();
            set_ts(TS_WAIT);
            g_wait_t0 = now_ms();   /* mpinet */
            if (g_epoch_t0 == 0) g_epoch_t0 = g_wait_t0;
            continue;
        case TS_WAIT: {
            const TList *t;
            if (g_resync_req && mp_role() == 1) { do_resync(); return; }
            if (!can_go()) {
                if (!g_stuck_logged && now_ms() - g_state_t > 5000) {
                    g_stuck_logged = 1;
                    mp_log("TURN> waiting at boundary %ld for 5 s (turn list %s)", g_k, turn_list(g_k) || g_k <= g_D ? "here" : "missing");
                }
                return;
            }
            {   double w = now_ms() - g_wait_t0;   /* mpinet: what this boundary waited for the network */
                g_wait_sum += w;
                if (w > g_wait_max) g_wait_max = w;
                if (w >= 50) g_stall50++;
                if (w >= 250) g_stall250++;
                if (w >= 50) {
                    if (mp_role() == 1) {   /* which guest held us, and when its report came in (mpinet) */
                        int ids[MP_MAX_PLAYERS], n = mp_guest_ids(ids, MP_MAX_PLAYERS), j, last = -1;
                        double lt = 0;
                        for (j = 0; j < n; j++) if (g_guest_rx_t[ids[j] % MP_MAX_PLAYERS] >= lt) { lt = g_guest_rx_t[ids[j] % MP_MAX_PLAYERS]; last = ids[j]; }
                        mp_log("TURN> boundary %ld waited %.0f ms for the guests' reports (last: player %d, boundary %ld, %.0f ms ago, delay %d)",
                               g_k, w, last, last >= 0 ? g_guest_k[last % MP_MAX_PLAYERS] : -1, now_ms() - lt, g_D);
                    } else mp_log("TURN> boundary %ld waited %.0f ms for the turn list (delay %d)", g_k, w, g_D);
                }
            }
            t = turn_list(g_k);
            if (t && t->n) {
                apply_list(t->data, t->len, t->n, g_k, 0);
                if (g_paused) { after_apply(); continue; }   /* the posted pause stops the sim: no drain (run 25) */
                start_drain2();
                return;
            }
            after_apply();
            continue; }
        case TS_DRAINED2:
            after_apply();
            continue;
        case TS_PAUSED: {
            int i;
            if (g_resync_req && mp_role() == 1) { do_resync(); return; }
            for (i = 0; i < g_nsubs; i++) if (g_subs[i].k == g_k && g_subs[i].sub == g_sub_applied + 1) break;
            if (i == g_nsubs) return;
            g_sub_applied++;
            apply_list(g_subs[i].data, g_subs[i].len, g_subs[i].n, g_k, g_subs[i].sub);
            tl_free(&g_subs[i]);
            memmove(&g_subs[i], &g_subs[i + 1], (g_nsubs - i - 1) * sizeof(TList));
            g_nsubs--;
            g_subs[g_nsubs].data = NULL; g_subs[g_nsubs].k = -1;
            /* no drain here: the user pause stops the sim thread, so a marker would never run (run 24: the host sat
             * in DRAIN2 and queued the resume as a normal turn). What the applied commands queued runs after the
             * resume, before the next day's work, on every PC alike. */
            after_apply();
            continue; }
        case TS_PRESTART: {
            double w = now_ms() - g_prestart_t;
            BYTE *c = mp_city();
            if (!c || c != g_city) return;
            if (!c[0x12c] && w < 20000) {
                if (!g_stuck_logged && w > 5000) { g_stuck_logged = 1; mp_log("TURN> prestart: StartCitySimulation not done after 5 s"); }
                return;
            }
            if (w < g_cfg_settle + g_start_lag) return;   /* let the work StartCitySimulation started finish ([mp] settle_ms);
                                                             mpinet: + the host's start lag (half the round trip) */
            if (g_start_lag) mp_log("TURN> host start lag %d ms (half the slowest round trip)", g_start_lag);
            mp_log("TURN> prestart done after %.0f ms (city+0x12c %u): clock released, recording on; clock pause %ld, user pause %ld, hidden %ld",
                   w, c[0x12c], *(long *)(g_clk + 0x54), *(long *)(c + 0x140), *(long *)(c + 0x144));
            g_k = 0;
            mp_det_after_load(c);   /* SIMDSTR +0xb8, global RNGs re-seeded (whatever the load and the UI drew: gone) */
            boundary_report();   /* boundary 0: the state every PC starts the clock from (hashed, compared by the host) */
            set_ts(TS_RUN);
            ((RESUMEF)((BYTE *)g_sc + 0xa145))(g_clk);
            cmd_set_mode(CMD_RECORD);
            return; }
        case TS_RUN: {
            long d = turn_day();
            if (d != g_day_seen) { g_day_seen = d; g_day_t = now_ms(); g_stuck_logged = 0; return; }
            if (!g_stuck_logged && now_ms() - g_day_t > 5000) {
                BYTE *c = mp_city();
                g_stuck_logged = 1;
                if (c && c == g_city)
                    mp_log("TURN> no day for 5 s at day +%ld: clock pause %ld, user pause %ld, hidden %ld, speed %ld, ms/day %lu, acc %lu",
                           d, *(long *)(g_clk + 0x54), *(long *)(c + 0x140), *(long *)(c + 0x144), *(long *)(g_clk + 0x50),
                           *(DWORD *)(g_clk + 0x60), *(DWORD *)(g_clk + 0x5c));
            }
            return; }
        default:
            if ((st == TS_DRAIN || st == TS_DRAIN2 || st == TS_MARKPEND) && !g_stuck_logged && now_ms() - g_state_t > 5000) {
                g_stuck_logged = 1;
                mp_log("TURN> %s for 5 s at boundary %ld (marker %ld done %ld)", k_ts[st], g_k, g_marker, g_marker_done);
            }
            return;
        }
    }
}

/* ------------------------------------------------------------------ frames */
void turn_on_frame(int from, int type, const BYTE *d, DWORD len) {
    if (type == MPF_CMD && mp_role() == 1) {
        if (g_ts == TS_OFF) { mp_log("CMD> from player %d while no turn runs: dropped", from); return; }
        host_take_cmd(d, len, from);
        wake();
    } else if (type == MPF_HASH && mp_role() == 1 && len >= 20) {
        long k = (long)get32(d + 4);
        int n = (int)get32(d + 16);
        HEnt *h;
        if (get32(d) != g_epoch) return;
        if (g_ts == TS_OFF) { mp_log("HASH> boundary %ld from player %d while no turn runs (resync transfer): dropped", k, from); return; }
        if (n < 0 || len < 20 + 16 * (DWORD)n) n = 0;
        h = &g_hpeer[from % MP_MAX_PLAYERS][k % RING];
        hent_set(h, k, get32(d + 8), get32(d + 12), d + 20, n);
        if (k > g_guest_k[from % MP_MAX_PLAYERS]) { g_guest_k[from % MP_MAX_PLAYERS] = k; g_guest_rx_t[from % MP_MAX_PLAYERS] = now_ms(); }
        host_compare(from, k);
        wake();
    } else if (type == MPF_TURN && mp_role() == 2 && len >= 16) {
        long k = (long)get32(d + 4);
        int sub = (int)get32(d + 8), n = (int)get32(d + 12);
        if (get32(d) != g_epoch) { mp_log("TURN> list for epoch %lu dropped (mine %lu)", get32(d), g_epoch); return; }
        if (sub == 0) tl_set(&g_ring[k % RING], k, 0, n, d + 16, len - 16);
        else if (g_nsubs < 32) { tl_set(&g_subs[g_nsubs], k, sub, n, d + 16, len - 16); g_nsubs++; }
        if (n) mp_log("TURN> got list %ld.%d with %d command(s) (I am at %ld, %s)", k, sub, n, g_k, k_ts[g_ts]);
        wake();
    } else if (type == MPF_RESYNC && mp_role() == 2) {
        mp_log("TURN> RESYNC from the host: %s", len > 4 ? (const char *)d + 4 : "");
        g_resyncs++;
        turn_stop(0, "resync");
        /* a join and the host's game-over city (mpgameover) have their own lines (sc3mp_session.c) */
        if ((len <= 9 || strncmp((const char *)d + 4, "join\t", 5)) && (len <= 13 || strncmp((const char *)d + 4, "gameover\t", 9)))
        mp_notice(SC3KEY("mp.resync"), "Las ciudades se desincronizaron: recargando la del anfitri\xf3n",
                  "The cities went out of sync: reloading the host's");
    }
}

/* host: resync. Held and drained at g_k. Commands not applied by the host yet go back into the pending list (a guest
 * that already applied them reloads the host's city, which has not). */
static void do_resync(void) {
    Buf keep = { 0 };
    long t;
    BYTE hdr[4];
    int join = !strncmp(g_resync_why, "join\t", 5);   /* mprejoin: a late player's join, not a desync */
    g_resync_req = 0;
    g_resyncs++;
    if (!join) g_resync_streak++;
    for (t = g_k + 1; t <= g_k + g_D + 1; t++) {
        const TList *l = turn_list(t);
        if (l && l->n) { buf_add(&keep, l->data, l->len); keep.n += l->n; }
    }
    if (g_pending.n) { buf_add(&keep, g_pending.data, g_pending.len); keep.n += g_pending.n; }
    put32(hdr, g_epoch);
    mp_broadcast(MPF_RESYNC, hdr, 4, g_resync_why, (DWORD)strlen(g_resync_why) + 1);
    mp_log("TURN> RESYNC at boundary %ld: %s; %d command(s) kept for after the reload", g_k, g_resync_why, keep.n);
    turn_stop(0, "resync");
    buf_free(&g_pending);
    g_pending = keep;
    if (!join) mp_notice(SC3KEY("mp.resync_host"), "Las ciudades se desincronizaron: enviando esta ciudad de nuevo a todos",
                         "The cities went out of sync: sending this city to everyone again");
    mp_host_resync();
}

/* ------------------------------------------------------------------ status + test lines */
int turn_status(char *buf, int cap) {
    DWORD rec = 0, ref = 0;
    cmd_stats(&rec, &ref);
    return _snprintf(buf, cap, "turn_state=%s\r\nepoch=%lu\r\nboundary=%ld\r\nturn_day=%ld\r\nturns=%lu\r\ncmds_recorded=%lu\r\ncmds_refused=%lu\r\n"
                     "cmds_applied=%lu\r\nhash_ok=%lu\r\nhash_bad=%lu\r\nhash_last=%08lX%08lX\r\nhash_ms_avg=%.1f\r\nresyncs=%lu\r\n"
                     "paused=%d\r\nhold_ms_max=%lu\r\nseed_calls=%lu\r\nmismatch=%s\r\n"
                     "delay=%d\r\nwait_ms_sum=%.0f\r\nwait_ms_max=%.0f\r\nstalls_50=%lu\r\nstalls_250=%lu\r\nms_per_turn=%.1f\r\n"
                     "cmd_lat_n=%lu\r\ncmd_lat_avg=%.0f\r\ncmd_lat_max=%.0f\r\n",
                     k_ts[g_ts], g_epoch, g_k, turn_day(), g_turns, rec, ref, g_cmds_applied, g_hash_ok, g_hash_bad, g_last_hi, g_last_lo,
                     g_turns ? g_hash_us_sum / 1000.0 / (double)(g_turns ? g_turns : 1) : 0.0, g_resyncs, g_paused, g_wait_ms_max,
                     mp_det_seed_calls(), g_last_mismatch,
                     g_D, g_wait_sum, g_wait_max, g_stall50, g_stall250,
                     g_k > 0 && g_epoch_t0 > 0 ? (now_ms() - g_epoch_t0) / (double)g_k : 0.0,
                     g_lat_n, g_lat_n ? g_lat_sum / g_lat_n : 0.0, g_lat_max);
}
int turn_ctl(const char *line) {
    char a[16][64];
    int n = 0;
    const char *p = line;
    BYTE *city = mp_city();
    while (*p && n < 16) {
        int l = 0;
        while (*p == ' ') p++;
        if (!*p) break;
        while (*p && *p != ' ' && l < 63) a[n][l++] = *p++;
        a[n][l] = 0;
        while (*p && *p != ' ') p++;
        n++;
    }
    if (!n) return 0;
    if (!_stricmp(a[0], "saveat") && n >= 3) {
        g_saveat = atol(a[1]);
        lstrcpynA(g_savepath, line + (strstr(line, a[2]) - line), sizeof(g_savepath));
        mp_log("TEST> save at boundary %ld to %s", g_saveat, g_savepath);
        return 1;
    }
    if (!_stricmp(a[0], "detreport")) { mp_det_report(); return 1; }   /* mpdet */
    if (!_stricmp(a[0], "simdisat") && n >= 3) {   /* mpdis2: simdisat <boundary> <hex id>, sent to every game */
        g_simdis_id = strtoul(a[2], NULL, 16); g_simdis_k = atol(a[1]);
        mp_log("TEST> simdis: disaster 0x%08lX at boundary %ld", g_simdis_id, g_simdis_k);
        return 1;
    }
    if (!_stricmp(a[0], "disflag") && n >= 2) {   /* mpdet: SimPrefs bEnableDisasters (app +0x30 +0xc8 -> prefs, +0x84 +2 [CV]) */
        BYTE *app = *(BYTE **)((BYTE *)GetModuleHandleA(NULL) + 0xfa86c), *pr = app ? *(BYTE **)(app + 0x30 + 0xc8) : NULL;
        if (pr) { BYTE was = pr[0x86]; pr[0x86] = (BYTE)atoi(a[1]); mp_log("TEST> bEnableDisasters %u -> %u", was, pr[0x86]); }
        return 1;
    }
    if (!city) return 0;
    if (!_stricmp(a[0], "citydis") && n >= 2) {   /* mpdis2: the city's own disasters flag (SetDisastersEnabled, city vt+0x9c,
                                                 * city+0x1f2); outside a session (not a recorded command): the host before start */
        typedef BYTE (__fastcall *SETF)(BYTE *c, void *e, DWORD on);
        BYTE was = city[0x1f2];
        ((SETF)(*(void ***)city)[0x9c / 4])(city, NULL, (DWORD)atoi(a[1]));
        mp_log("TEST> city disasters flag %u -> %u", was, city[0x1f2]);
        return 1;
    }
    if (!_stricmp(a[0], "disaster") && n >= 2) {   /* mpdet: the disaster menu's message, recorded as a command like a click */
        DWORD m[4];
        m[0] = 0x6373D4E2u; m[1] = strtoul(a[1], NULL, 16); m[2] = 0; m[3] = 0;
        mp_log("TEST> disaster 0x%08lX (mode %d) posted: %d", m[1], mp_det_disaster_mode(m[1]), mp_city_post4(m));
        return 1;
    }
    if (!_stricmp(a[0], "poke")) {   /* desync on purpose: funds (budget+0x38, __int64) += 1000 in this game only */
        BYTE *bud = (BYTE *)((TC0)vslot(city, 0x15c))(city, NULL);
        *(__int64 *)(bud + 0x38) += 1000;
        mp_log("TEST> poke: funds += 1000 -> %I64d (this game only)", *(__int64 *)(bud + 0x38));
        return 1;
    }
    if (!_stricmp(a[0], "tool") && n >= 6)
        return cmd_test_tool(a[1], strtoul(a[2], NULL, 16), strtoul(a[3], NULL, 16), atol(a[4]), atol(a[5]),
                             n >= 8 ? atol(a[6]) : 0, n >= 8 ? atol(a[7]) : 0, n < 8), 1;
    if (!_stricmp(a[0], "road") && n >= 6) { cmd_test_road(city, strtoul(a[1], NULL, 10), atol(a[2]), atol(a[3]), atol(a[4]), atol(a[5])); return 1; }
    if (!_stricmp(a[0], "funding") && n >= 3) { cmd_test_funding(city, strtoul(a[1], NULL, 16), strtoul(a[2], NULL, 10)); return 1; }
    if (!_stricmp(a[0], "ordinance") && n >= 3) { cmd_test_ordinance(city, strtoul(a[1], NULL, 16), strtoul(a[2], NULL, 10)); return 1; }
    if (!_stricmp(a[0], "speed") && n >= 2) { mp_log("TEST> speed %s posted: %d", a[1], mp_city_post(MPM_SPEED, strtoul(a[1], NULL, 10))); return 1; }
    if (!_stricmp(a[0], "bond") && n >= 2) {   /* budget vt+0x5c IssueBond, through the slot the budget window calls */
        BYTE *bud = (BYTE *)((TC0)vslot(city, 0x15c))(city, NULL);
        DWORD r = ((TC1)vslot(bud, 0x5c))(bud, NULL, strtoul(a[1], NULL, 10)) & 0xff;
        mp_log("TEST> bond %s: %lu", a[1], r);
        return 1;
    }
    if (!_stricmp(a[0], "pause")) { mp_log("TEST> pause posted: %d", mp_city_post(MPM_PAUSE, 0)); return 1; }
    if (!_stricmp(a[0], "resume")) { mp_log("TEST> resume posted: %d", mp_city_post(MPM_RESUME, 0)); return 1; }
    if (!_stricmp(a[0], "hashnow")) {
        DWORD h[2]; int nr; DWORD us;
        int rc = hash_now(city, h, NULL, 0, &nr, &us);
        mp_log("TEST> hash now (not at a boundary): rc %d %08lX%08lX, %lu us", rc, h[1], h[0], us);
        return 1;
    }
    cmd_test_line(line);               /* mpactions: text arguments with spaces */
    return cmd_test_ctl(city, n, a);   /* mpmodcmd: mod-action test lines (sc3mp_cmd.c) */
}
void turn_tick(void) { cmd_test_tick(); turn_pump(); }
