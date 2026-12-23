/* ================= ARMWAIT (stream mptrees, 2026-12-22). #included by sc3resize.c right after logf, before every block that
 * waits for a game DLL.
 *
 * What was wrong: 15 installs waited 300 x 100 ms for a DLL of the game (SIMGEOM, SIMUI, SIMADV, SIMNTWRK, SIMRCI, SIMSPR)
 * and then stayed off for the whole run, with one log line. On a start slower than 30 s the player lost those features, and
 * in a multiplayer session LMBUFF off on one PC is a desync no resync heals: without its patch at SIMSERV 0x1000776e /
 * SIMECO 0x100077d7 the crime and pollution layers do not replay the city at a load, so their per-type tables (saved, hashed)
 * lack the rows the other PC adds (verify/mptrees/RESULTS.md, part 2).
 *
 * arm_more() is the wait step all 15 share: 100 ms on an event, as often as the old loops looked, up to ARM_WAIT_MS (10
 * minutes). SC3RESIZE_ARMWAIT=30 brings the old 30 s back (1..3600 = seconds). It ends at once when the game closes (the event
 * is set when the game window is destroyed and at process detach) and never waits on the game's main thread (an install runs
 * there only when CreateThread failed). No lock is held: every caller is an install thread with nothing taken yet.
 *
 * A 16th wait sat above them: rz_watcher gave up on SIMSPR / GZGraphicD after 60 s and then none of the blocks it starts ran
 * (seen with a 78 s start, verify/mptrees r18). It uses the same step; its old limit stays 60 s under SC3RESIZE_ARMWAIT=30.
 *
 * ARMED STATE: the blocks that change what a turn does to the city report how they ended, for sc3mp's join check (env
 * SC3RESIZE_ARMED_<NAME>=1 | 0 | starting). The other waiting blocks only draw, list or fill in the tool of the PC they run on;
 * what they choose travels in the command record. */
#define ARM_WAIT_MS 600000u
enum { ARM_RELOCATE, ARM_ROADOVER, ARM_ZONEDEMO, ARM_NEWREWARD, ARM_LMLOCK, ARM_LMBUFF, ARM_N };
static const char *const k_arm_name[ARM_N] = { "RELOCATE", "ROADOVER", "ZONEDEMO", "NEWREWARD", "LMLOCK", "LMBUFF" };
enum { ARM_OFF = 0, ARM_ON = 1, ARM_STARTING = 2 };
static volatile LONG g_arm_st[ARM_N];
static HANDLE g_arm_quit;
static DWORD  g_arm_limit = ARM_WAIT_MS, g_arm_main_tid;

static void arm_init(void) {   /* DllMain attach, before the first install thread */
    char v[16];
    int i;
    g_arm_quit = CreateEventA(NULL, TRUE, FALSE, NULL);
    g_arm_main_tid = GetCurrentThreadId();
    if (GetEnvironmentVariableA("SC3RESIZE_ARMWAIT", v, sizeof(v))) {
        int s = atoi(v);
        if (s >= 1 && s <= 3600) { g_arm_limit = (DWORD)s * 1000; logf("ARMWAIT> limit %d s (SC3RESIZE_ARMWAIT)", s); }
    }
    for (i = 0; i < ARM_N; i++) g_arm_st[i] = ARM_STARTING;
}
static void arm_close(void) { if (g_arm_quit) SetEvent(g_arm_quit); }

/* one wait step; t0 = the caller's start tick. 0 = stop waiting (limit, the game closes, or this is the main thread) */
static int arm_more(DWORD t0) {
    if (GetCurrentThreadId() == g_arm_main_tid || GetTickCount() - t0 >= g_arm_limit) return 0;
    if (!g_arm_quit) { Sleep(100); return 1; }
    return WaitForSingleObject(g_arm_quit, 100) == WAIT_TIMEOUT;
}
/* the 16th wait, rz_watcher: every block started from it (HUD, RELOCATE, ROADOVER, ZONEDEMO, NEWREWARD, ...) hangs on it */
static int arm_more60(DWORD t0) {
    if (g_arm_limit < 60000 && GetTickCount() - t0 < 60000 && GetTickCount() - t0 >= g_arm_limit) return WaitForSingleObject(g_arm_quit, 100) == WAIT_TIMEOUT;
    return arm_more(t0);
}
/* after the wait: one line when the block arms later than the old limit allowed */
static void arm_note(const char *name, DWORD t0, int found) {
    DWORD d = GetTickCount() - t0;
    if (found && d >= 30000) logf("ARMWAIT> %s arms late: the game's DLLs came after %lu.%lu s (the old limit was 30 s)", name, d / 1000, d % 1000 / 100);
}
static void arm_on(int i) { InterlockedExchange(&g_arm_st[i], ARM_ON); }
static void arm_done(int i) { InterlockedCompareExchange(&g_arm_st[i], ARM_OFF, ARM_STARTING); }   /* the install returned */

/* sc3mp's join check: block i's name and state (0 off, 1 on, 2 still starting), -1 past the last */
__declspec(dllexport) int __cdecl sc3resize_armed(int i, char *name, int cap) {
    if (i < 0 || i >= ARM_N) return -1;
    lstrcpynA(name, k_arm_name[i], cap);
    return (int)g_arm_st[i];
}
