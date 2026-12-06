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

/* ---- the game's own question / message dialog with the mod's text (shared by forcetunnel and forcebridge) ----
 * Manager vt+0x140 = FUN_10006018(msg, cost) shows the Engineer's Report: body = string {0x2026960B, 0x029541F4, msg}
 * used as a printf format with the cost as money, OK-only when cost < 1, returns 1 on accept [CONFIRMED @ 0x10006018].
 * force_span_dialog_install(m) replaces `call 0x10007071` at 0x100060dc (the basic_string copy of the looked-up text;
 * ecx = dst, args src, pos, n, &alloc; ret 0x10) by a thunk that, while a mod dialog is open, copies our text instead.
 * Idempotent: both blocks call it, the second sees the thunk already there. force_span_dialog(mgr, body, cost, msg):
 * body is the final text (a printf format when cost >= 1: one %s for the money, every other % doubled). */
typedef char (__fastcall *PFN_FsDlg)(void *mgr, void *edx, DWORD msg, int cost);
static DWORD g_fs_orig_copy;
static int g_fs_txt_on;
static char g_fs_txt[512];
static DWORD g_fs_fake[3];             /* STLport basic_string {start, finish, end_of_storage} over g_fs_txt */

static __declspec(naked) void fs_copy_thunk(void) {
    __asm {
        cmp dword ptr [g_fs_txt_on], 0
        je pass
        mov dword ptr [esp + 4], offset g_fs_fake
    pass:
        jmp dword ptr [g_fs_orig_copy]
    }
}

static int force_span_dialog_install(BYTE *m) {
    BYTE *site = m + 0x60dc, b[5];
    DWORD tgt, old;
    if (g_fs_orig_copy) return 1;
    if (IsBadReadPtr(site, 5) || site[0] != 0xE8) return 0;
    tgt = (DWORD)(site + 5) + *(DWORD *)(site + 1);
    if (tgt == (DWORD)fs_copy_thunk) return 1;
    if (tgt != (DWORD)m + 0x7071) return 0;
    g_fs_orig_copy = tgt;
    b[0] = 0xE8;
    *(DWORD *)(b + 1) = (DWORD)fs_copy_thunk - (DWORD)(site + 5);
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) { g_fs_orig_copy = 0; return 0; }
    memcpy(site, b, 5);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}

static int force_span_dialog(void *mgr, const char *body, int cost, DWORD msg) {
    int r, k, j = 0;
    for (k = 0; body[k] && j < (int)sizeof(g_fs_txt) - 2; k++) g_fs_txt[j++] = body[k];
    g_fs_txt[j] = 0;
    g_fs_fake[0] = (DWORD)g_fs_txt; g_fs_fake[1] = (DWORD)(g_fs_txt + j); g_fs_fake[2] = (DWORD)(g_fs_txt + j + 1);
    g_fs_txt_on = g_fs_orig_copy != 0;
    __try {
        r = ((PFN_FsDlg)(*(DWORD *)(*(BYTE **)mgr + 0x140)))(mgr, 0, msg, cost) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; }
    g_fs_txt_on = 0;
    return r;
}

/* ---- refusals after the drag (shared, round 2) ----
 * A refusal found inside a drag happens inside the Road tool's mouse-up Apply (and inside roadmenu's per-row loop). A
 * modal dialog there let the click that closes it reach the line-selection handler again (measured 2026-12-06, forced
 * tunnel, Avenue with row 2 refused: fault at SIMNTWRK+0x2597F in the mouse-up handler on a freed object). So refusals
 * are kept and posted to the game window, and shown from its message loop once the Apply has returned. Both blocks'
 * window procedures call force_span_dialog_msg first; whichever runs first shows it. The Yes / No questions stay
 * synchronous (before the build, as the stock questions are). */
#define WM_FS_DIALOG (WM_APP + 0x5F8)
static void *g_fs_lmgr;
static char g_fs_ltxt[512];
static DWORD g_fs_lmsg;
static volatile LONG g_fs_lpend;

static void force_span_dialog_later(HWND h, void *mgr, const char *body, DWORD msg) {
    lstrcpynA(g_fs_ltxt, body, sizeof(g_fs_ltxt));
    g_fs_lmgr = mgr; g_fs_lmsg = msg;
    if (!h) { force_span_dialog(mgr, body, 0, msg); return; }   /* no window subclassed yet: as before */
    if (!InterlockedExchange(&g_fs_lpend, 1)) PostMessageA(h, WM_FS_DIALOG, 0, 0);
}

static int force_span_dialog_msg(UINT m) {
    if (m != WM_FS_DIALOG) return 0;
    if (InterlockedExchange(&g_fs_lpend, 0) && g_fs_lmgr && g_fs_ltxt[0]) force_span_dialog(g_fs_lmgr, g_fs_ltxt, 0, g_fs_lmsg);
    return 1;
}

#endif /* SC3NETMOD_FORCESPAN_C */
