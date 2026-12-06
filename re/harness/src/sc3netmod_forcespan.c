/* sc3netmod_forcespan.c - shared mode switch for "Force tunnel" / "Force bridge" (round 2026-12-06).
 *
 * Owner: stream forcetunnel. Used by sc3netmod_forcetunnel.c (mode 1) and sc3netmod_forcebridge.c (mode 2); the road
 * tool panel (stream roadmenu, another DLL) draws the two buttons and calls the exports through GetProcAddress on
 * sc3netmod.dll. Include-guarded: each user file includes it, so the line order in sc3netmod.c does not matter.
 *
 *   void sc3_force_span_set(int mode)   0 none, 1 tunnel, 2 bridge; out of range = 0. Modes are exclusive.
 *   int  sc3_force_span_get(void)
 *
 * Sticky: the mode stays until set again (a tool mode, not saved in the city). Initial value from env
 * SC3NETMOD_FORCESPAN=0|1|2 (default 0), read on first use.
 */
#ifndef SC3NETMOD_FORCESPAN_C
#define SC3NETMOD_FORCESPAN_C

static volatile LONG g_force_span = -1;   /* -1 = env not read yet */

static LONG force_span_load(void) {
    LONG v = g_force_span;
    if (v < 0) {
        char e[8];
        LONG init = 0;
        if (GetEnvironmentVariableA("SC3NETMOD_FORCESPAN", e, sizeof(e)) && e[0] >= '0' && e[0] <= '2' && !e[1])
            init = e[0] - '0';
        InterlockedCompareExchange(&g_force_span, init, -1);
        v = g_force_span;
    }
    return v;
}

__declspec(dllexport) void __cdecl sc3_force_span_set(int mode) {
    force_span_load();
    InterlockedExchange(&g_force_span, (mode == 1 || mode == 2) ? (LONG)mode : 0);
}

__declspec(dllexport) int __cdecl sc3_force_span_get(void) {
    return (int)force_span_load();
}

#endif /* SC3NETMOD_FORCESPAN_C */
