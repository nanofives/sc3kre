/* sc3mp_dis.c - sc3mp.dll part "dis" (stream mpdis2, 2026-12-05): disasters in lockstep sessions beyond mpdet's
 * earthquake / fire / toxic cloud. Inactive (stock) unless a session is running (mp_det_active) and the part's switch is
 * on. Evidence and results: verify/mpdis2/RESULTS.md.
 *
 * TORNSIM  the tornado's path from the sim clock instead of the frame loop.
 *   Stock: the tornado instance (SIMDSTR, vtable 0x1003314c, tick FUN_100142ec on the clock thread) creates a SIMSPR
 *   ground sprite in its phase 4 -> 5 (class 0x5223be6c / iface 0x4223be6c, ctor 0x1002f797, init vt+0x0c 0x1002f976
 *   at the instance's position +0x20 / +0x28 with direction +0x2c and speed +0x48 through vt+0x1c 0x1002fc40 ->
 *   vt+0x18 0x1002fbd5: velocity sprite+0xe4 (x) / +0xec (z) = normalized direction * speed (0.498 here), in units per real ms; the
 *   direction never changes afterwards). The sprite moves on the GAME thread in its tick sc3spr_entity_tick_ground
 *   0x1002fe84 (vtable 0x10066284 slot 0x44, this = sprite + 4): pos (sprite+0x14 x, +0x1c z) += dt * 0.001
 *   (DAT_10065c5c) * velocity [probe1 2026-12-05: posts moved 1,177 units in 2,367 real ms at speed 0.498, so the tick's
 *   argument grows by about 1,000 per real ms and the speed is units per real ms; 256 units = one cell], and every 4th tick it posts 0x62A343A0 {sprite, x, z} (0x42A343A0 when it leaves the
 *   map: x >= SIMSPR DAT_10072c54 or z >= DAT_10072c50, unsigned). The instance's message handler FUN_10013ca8 (this =
 *   instance + 8, registered by FUN_1001404d) takes that position, draws the type RNG (FUN_10013a8c, FUN_10013b70),
 *   damages the new cell (instance changes 2 / 3) and counts the cells walked (instance +0x5c, lifetime +0x58). So the
 *   damage happened on the game thread at frame-time points (mpquake bt2_tornado: SIMDSTR+0x13d40 < GZServiceD+0x39d7
 *   < SC3U+0x5d9c5).
 *   Session: the sprite's two messages are dropped (MessagePost hook, sc3mp_det.c ns_post -> dis_drop_post), and after
 *   every tier-1 (game minute) clock tick (call site SIMCITY 0x1000a8ec -> sc3_simclock_tick_tier1 0x1000a915, clock
 *   lock held, clock thread) each live tornado in creation order advances by MIN_MS (500 ms: the stock disaster speed,
 *   720,000 ms per day / 1,440 minutes) of sprite time in SUBSTEPS steps from the position the sim last saw, with the
 *   sprite's own velocity, and the handler gets one 0x62A343A0 per step (0x42A343A0 when the step leaves the map). The
 *   same minute count, start position and velocity on every peer -> the same cells in the same order. The visible
 *   sprite is drawn where the sim is: its tick is entered with the position set so that its own integration lands on
 *   the sim position, extrapolated by at most one minute's step along the velocity.
 *   SC3MP_DIS_TORNSIM=0: off (the tornado then needs host-only).
 *
 * Threads: dis_tier1_hook on the clock thread, tornado_tick_hook on the game thread, dis_drop_post on any thread. */
#include "sc3mp_int.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define TORN_VT        0x3314c     /* SIMDSTR tornado instance vtable 0x1003314c (ctor FUN_10013aca) */
#define TORN_HANDLER   0x13ca8     /* SIMDSTR FUN_10013ca8: instance+8's message handler */
#define SPR_TICK_VT    0x66284     /* SIMSPR vtable of the sprite's +4 sub-object (ctor 0x1002f797) */
#define SPR_TICK_SLOT  0x44        /* -> sc3spr_entity_tick_ground 0x1002fe84 */
#define SPR_TICK_FN    0x2fe84
#define SPR_TICK8_SLOT  0x66220    /* SIMSPR: the slot the frame loop calls (+8 sub-object) */
#define SPR_TICK8_THUNK 0x3c393    /* sub ecx, 4; jmp 0x1002fe84 */
#define SC_TIER1_SITE  0xa8ec      /* SIMCITY: call sc3_simclock_tick_tier1 in the clock's catch-up loop */
#define SC_TIER1_FN    0xa915
#define MSG_MOVE       0x62A343A0u
#define MSG_END        0x42A343A0u
#define MIN_MS         500.0f
#define SUBSTEPS       8
#define MAXT           16

typedef struct {
    BYTE *inst, *spr;
    DWORD ser;              /* creation serial (mp_det_serial): a later tornado can get a freed one's address */
    float x, z, vx, vz;     /* sim position (world units, 256 per cell) and velocity (units per real ms) */
    int   done;             /* left the map: 0x42A343A0 delivered */
    DWORD steps;
    /* visual, game thread */
    double t_last, t_int;   /* QPC ms of the last sim step, real ms between the last two */
} Torn;

static int   g_on = -1;                      /* SC3MP_DIS_TORNSIM, read at install */
static BYTE *g_sc, *g_ds, *g_spr;
static void *g_tier1_orig, *g_tick_orig;
static CRITICAL_SECTION g_cs;
static Torn  g_t[MAXT];
static int   g_nt;
static volatile LONG g_dropped, g_steps, g_ends, g_vis;
static LARGE_INTEGER g_freq;

static double qms(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)g_freq.QuadPart; }
static long round_l(float f) { return (long)floor((double)f + 0.5); }

int dis_tornsim_on(void) { return g_on > 0; }

/* sc3mp_det.c ns_post: 1 = drop this post (a session is running) */
static volatile LONG g_postlog = -1;
int dis_drop_post(const DWORD *msg) {
    if (g_postlog < 0) { char v[8]; g_postlog = GetEnvironmentVariableA("SC3MP_DIS_POSTLOG", v, sizeof(v)) ? atoi(v) : 0; }
    if (g_postlog > 0 && (msg[0] == MSG_MOVE || msg[0] == MSG_END)) {   /* probe: the stock sprite's own positions */
        static LONG n;
        static LARGE_INTEGER f;
        LARGE_INTEGER t;
        if (!f.QuadPart) QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t);
        if (InterlockedIncrement(&n) <= g_postlog)
            mp_log("DIS> PROBE post %08lX sprite %08lX x %ld z %ld at %.1f ms, vel (%.3f, %.3f) spr+0xf0 %.3f", msg[0], msg[1],
                   (long)msg[2], (long)msg[3], (double)t.QuadPart * 1000.0 / (double)f.QuadPart,
                   msg[1] ? *(float *)(msg[1] + 0xe4) : 0.f, msg[1] ? *(float *)(msg[1] + 0xec) : 0.f, msg[1] ? *(float *)(msg[1] + 0xf0) : 0.f);
    }
    if (g_on <= 0) return 0;
    if (msg[0] != MSG_MOVE && msg[0] != MSG_END) return 0;
    InterlockedIncrement(&g_dropped);
    return 1;
}

static Torn *find_inst(BYTE *inst, DWORD ser) {
    int i;
    for (i = 0; i < g_nt; i++) if (g_t[i].inst == inst && g_t[i].ser == ser) return &g_t[i];
    return NULL;
}
static Torn *find_spr(BYTE *spr) {
    int i;
    for (i = 0; i < g_nt; i++) if (g_t[i].spr == spr && !g_t[i].done) return &g_t[i];
    return NULL;
}

typedef BYTE (__fastcall *HANDF)(BYTE *self, void *e, DWORD *msg);
static void deliver(Torn *t, DWORD id, long x, long z) {
    DWORD m[4];
    m[0] = id; m[1] = (DWORD)t->spr; m[2] = (DWORD)x; m[3] = (DWORD)z;
    ((HANDF)(g_ds + TORN_HANDLER))(t->inst + 8, NULL, m);
}

/* clock thread, clock lock held, after the minute's instance ticks */
static void tornado_minute(void) {
    DWORD v[64], ser[64];
    int n, i, j;
    BYTE *inst;
    DWORD W, H;
    if (!g_ds || !g_spr) return;
    n = mp_det_dstr_instances(v, 64);
    /* tornadoes only, in creation order (the walks' order, DSTRORD) */
    for (i = j = 0; i < n; i++) {
        __try { if (*(DWORD *)v[i] != (DWORD)(g_ds + TORN_VT)) continue; } __except (1) { continue; }
        v[j] = v[i]; ser[j] = mp_det_serial(v[i]); j++;
    }
    n = j;
    for (i = 1; i < n; i++) {   /* insertion sort by serial */
        DWORD a = v[i], s = ser[i];
        for (j = i - 1; j >= 0 && ser[j] > s; j--) { v[j + 1] = v[j]; ser[j + 1] = ser[j]; }
        v[j + 1] = a; ser[j + 1] = s;
    }
    W = *(DWORD *)(g_spr + 0x72c54); H = *(DWORD *)(g_spr + 0x72c50);
    EnterCriticalSection(&g_cs);
    /* forget tornadoes that are gone (not in the sets any more, or the address now holds a newer instance) */
    for (i = 0; i < g_nt; i++) {
        int live = 0;
        for (j = 0; j < n; j++) if ((BYTE *)v[j] == g_t[i].inst && ser[j] == g_t[i].ser) live = 1;
        if (!live) { g_t[i] = g_t[--g_nt]; i--; }
    }
    LeaveCriticalSection(&g_cs);
    for (i = 0; i < n; i++) {
        Torn *t;
        BYTE *spr;
        int s;
        inst = (BYTE *)v[i];
        __try {
            if (!inst[0xc] || *(DWORD *)(inst + 0x50) != 5) {   /* active, sprite phase; past it: the sprite flies on its own */
                EnterCriticalSection(&g_cs);
                t = find_inst(inst, ser[i]);
                if (t) t->done = 1;
                LeaveCriticalSection(&g_cs);
                continue;
            }
            spr = *(BYTE **)(inst + 0x14);
            if (!spr) continue;
        } __except (1) { continue; }
        EnterCriticalSection(&g_cs);
        t = find_inst(inst, ser[i]);
        if (t && t->spr != spr) { t->spr = spr; t->done = 0; }
        if (!t && g_nt < MAXT) {
            t = &g_t[g_nt++];
            memset(t, 0, sizeof(*t));
            t->inst = inst; t->spr = spr; t->ser = ser[i];
            t->x = (float)*(long *)(inst + 0x20); t->z = (float)*(long *)(inst + 0x28);   /* the sim's position (sprite start or last message) */
            t->vx = *(float *)(spr + 0xe4); t->vz = *(float *)(spr + 0xec);
            mp_log("DIS> tornado #%lu: sim path from (%ld, %ld), velocity (%.3f, %.3f) units/ms, lifetime %ld cells, sprite vtables %08lX / %08lX (SIMSPR base %08lX)",
                   ser[i], (long)t->x, (long)t->z, t->vx, t->vz, *(long *)(inst + 0x58), *(DWORD *)spr, *(DWORD *)(spr + 4), (DWORD)g_spr);
        }
        LeaveCriticalSection(&g_cs);
        if (!t || t->done) continue;
        ((void (__fastcall *)(BYTE *, void *))(*(void ***)inst)[1])(inst, NULL);   /* AddRef, as the handler does */
        for (s = 0; s < SUBSTEPS && !t->done; s++) {
            float dt = MIN_MS / SUBSTEPS;   /* sprite velocity is units per real ms (probe1: 0.497 units/ms, 1,177 units in 2,367 ms) */
            long ix, iz;
            t->x += dt * t->vx; t->z += dt * t->vz;
            ix = round_l(t->x); iz = round_l(t->z);
            if ((DWORD)ix >= W || (DWORD)iz >= H) {
                deliver(t, MSG_END, 0, 0);
                t->done = 1;
                InterlockedIncrement(&g_ends);
                mp_log("DIS> tornado #%lu left the map at (%ld, %ld) after %lu steps", ser[i], ix, iz, t->steps);
                break;
            }
            deliver(t, MSG_MOVE, ix, iz);
            t->steps++;
            InterlockedIncrement(&g_steps);
        }
        {   double now = qms();
            if (t->t_last > 0) t->t_int = now - t->t_last;
            t->t_last = now; }
        ((void (__fastcall *)(BYTE *, void *))(*(void ***)inst)[2])(inst, NULL);   /* Release */
    }
}

typedef void (__fastcall *TIER1F)(BYTE *clk, void *e);
static void __fastcall tier1_hook(BYTE *clk, void *e) {
    ((TIER1F)g_tier1_orig)(clk, e);
    if (g_on > 0 && mp_det_active()) {
        __try { tornado_minute(); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("DIS> tornado step threw (exception caught)"); }
    }
}

/* game thread: draw the sprite where the sim has it */
typedef DWORD (__fastcall *TICKF)(BYTE *self, void *e, DWORD dt);
static DWORD __fastcall tick_hook(BYTE *self, void *e, DWORD dt) {
    if (g_on > 0 && mp_det_active()) {
        BYTE *spr = self - 4;
        Torn *t;
        EnterCriticalSection(&g_cs);
        t = find_spr(spr);
        if (t && t->t_last > 0 && qms() - t->t_last < 2000.0) {   /* a stale entry (no sim step for 2 s) pins nothing */
            float fx = t->x, fz = t->z, k = (float)dt * 0.001f;
            double el = qms() - t->t_last, in = t->t_int > 1 ? t->t_int : 500.0;
            float frac = (float)(el / in);
            DWORD W = *(DWORD *)(g_spr + 0x72c54), H = *(DWORD *)(g_spr + 0x72c50);
            if (frac > 1) frac = 1;
            if (frac < 0) frac = 0;
            fx += frac * MIN_MS * t->vx;   /* at most one minute ahead of the sim */
            fz += frac * MIN_MS * t->vz;
            if (fx < 1) fx = 1;
            if (fz < 1) fz = 1;
            if (fx > (float)W - 2) fx = (float)W - 2;
            if (fz > (float)H - 2) fz = (float)H - 2;
            *(float *)(spr + 0x14) = fx - k * *(float *)(spr + 0xe4);
            *(float *)(spr + 0x1c) = fz - k * *(float *)(spr + 0xec);
            InterlockedIncrement(&g_vis);
        }
        LeaveCriticalSection(&g_cs);
    }
    return ((TICKF)g_tick_orig)(self, e, dt);
}

/* the frame loop reaches the tick through the +8 sub-object's vtable: slot SIMSPR 0x10066220 -> adjustor thunk 0x1003c393
 * (sub ecx, 4; jmp 0x1002fe84). The slot 0x10066284 + 0x44 holds the tick itself but was never called in r3 (0 frames). */
static DWORD __fastcall tick_hook8(BYTE *self8, void *e, DWORD dt) { return tick_hook(self8 - 4, e, dt); }

static int patch_e8(BYTE *site, void *fn, void **orig, DWORD want) {
    DWORD old, tgt;
    if (site[0] != 0xE8) return 0;
    tgt = (DWORD)(site + 5) + *(LONG *)(site + 1);
    if (tgt == (DWORD)fn) return 1;
    if (tgt != want) return 0;
    *orig = (void *)tgt;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(LONG *)(site + 1) = (LONG)((DWORD)fn - (DWORD)(site + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}
static int patch_ptr(DWORD *slot, DWORD want, void *fn, void **orig) {
    DWORD old;
    if (*slot == (DWORD)fn) return 1;
    if (*slot != want) return 0;
    *orig = (void *)want;
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *slot = (DWORD)fn;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

/* TEST (SC3MP_TEST_DISSPEED=1, tests only): cISC3City::SetDisasterActive (vtable SIMCITY 0x10013260 slot 0x44 =
 * sc3_city_set_disaster_active 0x100072d8) saves the speed in city[0x54] and sets speed 0 through vt+0x204 (12 real
 * minutes per game day). With the switch the saved speed is put back at once (vt+0x204(city[0x54])), so a test can run
 * a long disaster to +60 without waiting hours. Same call, same sim point on every peer; never on outside tests. */
static void *g_sda_orig;
static volatile LONG g_sda_n;
static void __fastcall sda_test_hook(DWORD *city, void *e, DWORD on) {
    ((void (__fastcall *)(DWORD *, void *, DWORD))g_sda_orig)(city, e, on);
    if ((on & 1) && mp_det_active()) {
        /* SetGameSpeed (SIMCITY 0x10005ada) forces speed 0 (rate 0x78) while IsDisasterActive (vt+0x30, 0x1000728b:
         * byte city+0x38 bit 0) is set, so the bit is cleared around the call and set again */
        BYTE *b = (BYTE *)city + 0x38;
        *b &= (BYTE)~1;
        ((void (__fastcall *)(DWORD *, void *, DWORD))((*(void ***)city)[0x204 / 4]))(city, NULL, city[0x54]);
        *b |= 1;
        if (InterlockedIncrement(&g_sda_n) <= 20) mp_log("DIS> TEST disaster slow motion skipped: speed back to %lu", city[0x54]);
    }
}
static void sda_test_install(void) {
    char v[8];
    DWORD *slot, old;
    if (!GetEnvironmentVariableA("SC3MP_TEST_DISSPEED", v, sizeof(v)) || v[0] == '0' || !g_sc) return;
    slot = (DWORD *)(g_sc + 0x13260 + 0x44);
    g_sda_orig = (void *)*slot;   /* the stock body or det's trace hook (chained) */
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return;
    *slot = (DWORD)sda_test_hook;
    VirtualProtect(slot, 4, old, &old);
    mp_log("DIS> TEST SC3MP_TEST_DISSPEED: disaster slow motion skipped in sessions (tests only)");
}

void dis_install(void) {
    char v[16];
    int a, b;
    if (g_on >= 0) return;
    g_on = 1;
    if (GetEnvironmentVariableA("SC3MP_DIS_TORNSIM", v, sizeof(v))) g_on = v[0] != '0';
    if (!g_on) { mp_log("DIS> TORNSIM off (SC3MP_DIS_TORNSIM=0)"); return; }
    QueryPerformanceFrequency(&g_freq);
    InitializeCriticalSection(&g_cs);
    g_sc = (BYTE *)GetModuleHandleA("SIMCITY.DLL");
    g_ds = (BYTE *)GetModuleHandleA("SIMDSTR.DLL");
    g_spr = (BYTE *)GetModuleHandleA("SIMSPR.DLL");
    if (!g_sc || !g_ds || !g_spr) { g_on = 0; mp_log("DIS> TORNSIM: a sim DLL is missing - off"); return; }
    sda_test_install();
    /* the handler and the instance vtable as shipped (first bytes of FUN_10013ca8: 55 8b ec 51 53 56 57) */
    if (*(DWORD *)(g_ds + TORN_VT + 0x1c) != (DWORD)(g_ds + 0x142de) || g_ds[TORN_HANDLER] != 0x55) {
        g_on = 0; mp_log("DIS> TORNSIM: SIMDSTR differs from shipped - off"); return;
    }
    a = patch_e8(g_sc + SC_TIER1_SITE, (void *)tier1_hook, &g_tier1_orig, (DWORD)(g_sc + SC_TIER1_FN));
    b = patch_ptr((DWORD *)(g_spr + SPR_TICK_VT + SPR_TICK_SLOT), (DWORD)(g_spr + SPR_TICK_FN), (void *)tick_hook, &g_tick_orig);
    {   void *thunk_orig = NULL;
        g_tick_orig = (void *)(g_spr + SPR_TICK_FN);
        b &= patch_ptr((DWORD *)(g_spr + SPR_TICK8_SLOT), (DWORD)(g_spr + SPR_TICK8_THUNK), (void *)tick_hook8, &thunk_orig); }
    if (!a) { g_on = 0; mp_log("DIS> TORNSIM: tier-1 call site 0x1000a8ec differs - off"); return; }
    mp_log("DIS> TORNSIM tornado path from the sim clock (tier-1 call 0x1000a8ec, %d substeps of %.1f ms per game minute), "
           "sprite messages 0x62A343A0 / 0x42A343A0 dropped, sprite drawn at the sim position: %s",
           SUBSTEPS, MIN_MS / SUBSTEPS, b ? "ok" : "ok (sprite tick slot differs: drawn where it flies)");
}
void dis_begin(void) {
    if (g_on <= 0) return;
    EnterCriticalSection(&g_cs);
    g_nt = 0;
    LeaveCriticalSection(&g_cs);
    g_dropped = g_steps = g_ends = g_vis = 0;
}
/* the SIMDSTR layer's disaster type map (std::map, end node = DAT_1003a7b8; FUN_10007668 finds the 0x6373D4E2 id in it and
 * calls the type's vt+0x28, nothing when the id is missing): node key +0x10, type object +0x18 */
static BYTE *rbn(BYTE *n) {
    BYTE *y;
    if (*(BYTE **)(n + 0xc)) { n = *(BYTE **)(n + 0xc); while (*(BYTE **)(n + 8)) n = *(BYTE **)(n + 8); return n; }
    y = *(BYTE **)(n + 4);
    while (n == *(BYTE **)(y + 0xc)) { n = y; y = *(BYTE **)(y + 4); }
    if (*(BYTE **)(n + 0xc) != y) n = y;
    return n;
}
static void dis_types(void) {
    char line[600];
    int l = 0, k = 0;
    BYTE *ds = g_ds ? g_ds : (BYTE *)GetModuleHandleA("SIMDSTR.DLL");
    line[0] = 0;
    if (!ds) return;
    __try {
        BYTE *h = *(BYTE **)(ds + 0x3a7b8), *n = h ? *(BYTE **)(h + 8) : NULL;
        while (n && n != h && k < 24) {
            l += _snprintf(line + l, sizeof(line) - l, " %08lX", *(DWORD *)(n + 0x10));
            n = rbn(n); k++;
        }
    } __except (1) { l += _snprintf(line + l, sizeof(line) - l, " (walk threw)"); }
    line[sizeof(line) - 1] = 0;
    mp_log("DIS> disaster type map (SIMDSTR DAT_1003a7b8): %d type(s):%s; smite instance cap DAT_10039a40 = %ld", k, line,
           *(long *)(ds + 0x39a40));
}
/* TEST (SC3MP_TEST_DISPERIOD=<n>, tests only): the tornado's random period. Its random tick (type iface vt+0x2c = SIMDSTR
 * FUN_10013a45) counts iface+0x64 up to iface+0x68 and then draws the next period in [DAT_10039ad0, DAT_10039ad4] from
 * the type RNG and starts a tornado (FUN_10012c47(type, 1)). Only the first wait is shortened (r5b: a period of 3 for every
 * draw started a tornado every ~90 days while each one lived ~240 days, so the layer never emptied). Stock range [48, 360];
 * r5: 3 ticks = 80 days, so the tick is about monthly. Set on every peer at START, before the clock runs. */
void dis_test_period(void) {
    char v[16];
    long n;
    BYTE *ds = (BYTE *)GetModuleHandleA("SIMDSTR.DLL");
    if (!ds || !GetEnvironmentVariableA("SC3MP_TEST_DISPERIOD", v, sizeof(v)) || (n = atol(v)) <= 0) return;
    __try {
        BYTE *h = *(BYTE **)(ds + 0x3a7b8), *nd = h ? *(BYTE **)(h + 8) : NULL;
        long was0 = *(long *)(ds + 0x39ad0), was1 = *(long *)(ds + 0x39ad4);
        while (nd && nd != h) {
            if (*(DWORD *)(nd + 0x10) == 0x02963821u) {
                BYTE *it = *(BYTE **)(nd + 0x18);
                mp_log("DIS> TEST tornado random period [%ld, %ld], counter %ld / %ld -> %ld (SC3MP_TEST_DISPERIOD)", was0, was1,
                       *(long *)(it + 0x64), *(long *)(it + 0x68), n);
                *(long *)(it + 0x64) = 0; *(long *)(it + 0x68) = n;   /* the first wait only: the next is drawn from the stock range */
                break;
            }
            nd = rbn(nd);
        }
    } __except (1) { mp_log("DIS> TEST period: walk threw"); }
}
void dis_report(void) {
    dis_types();
    if (g_on <= 0) return;
    mp_log("DIS> report: TORNSIM %ld sim steps, %ld left the map, %ld sprite posts dropped, %ld frames drawn at the sim position, %d tracked now",
           g_steps, g_ends, g_dropped, g_vis, g_nt);
}
