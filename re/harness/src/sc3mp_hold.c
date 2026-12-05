/* sc3mp_hold.c - sc3mp.dll part "hold" (stream mpmodal, 2026-12-04). MP_DESIGN.md owner decision "A dialog that holds
 * the sim on one PC: everyone waits": lockstep is kept, all mayors wait while one has a holding dialog open, and every
 * peer shows who is holding and which dialog.
 *
 * WHY EVERYONE ALREADY WAITS. A modal window takes cISC3City::SimHiddenPause (city vtable SIMCITY 0x10013260 slot
 * +0x21c = 0x100058ac: city+0x144 += 1, clock Pause) and gives it back through SimHiddenUnpause (+0x220 = 0x1000590e)
 * when it closes (verify/popslow/RESULTS.md). That PC's clock stops short of its next boundary, so the turn engine
 * (sc3mp_turn.c can_go) keeps every other peer at the boundary after: the host waits for that guest's HASH, a guest
 * waits for the host's TURN list. Nothing here changes that. This file makes it visible:
 *
 *   1. The two slots are wrapped (chained to whatever they hold: stock, or sc3simrun's NOPAUSE / trace wrapper). A
 *      hold or release counts only when city+0x144 really moved (NOPAUSE skips a hold: the sim runs, nobody waits),
 *      and only from a known window site, by return address (popslow hold trace, CONFIRMED there):
 *        SIMMISC 0x1000c294 / 0x1000c301  Budget           (cIGZGameCommand::Execute 0x1000c22f)
 *        SIMUI   0x10010a84 / 0x10010b85  Preferencias     (cIGZGameCommand::Execute 0x10010a56)
 *        SIMUI   0x10010c97 / 0x1001148f  Query            (sc3_ui_query_handle_tile 0x10010c39)
 *        SIMUI   0x100119c2 / 0x10011ac9  landmark / Rewards list (FUN_10011919)
 *        SIMUI   0x10004098 / 0x100041c3  game over "Quedas despedido" (FUN_10004077, message 0x724a82e3; found
 *                                         here: the only `call [reg+0x21c]` / `[reg+0x220]` in that function)
 *        SIMSPR  0x100490ac / 0x10049074  the city view's hold for ANY modal window (cIGZWin::DoMessage 0x10048d7a on
 *                                         0x62ba7b42 / 0x62ba7b43, which sc3_gzwin_run_modal_loop GZWIND 0x10020971
 *                                         sends around every modal loop): shown as "a window" when no named site holds.
 *      Every other caller (camera hold, the save brackets, sc3mp_cmd's zone apply) is a short hold and is not shown.
 *      Each return address is checked to follow `call [reg+0x21c]` / `[reg+0x220]` (FF 9x imm32) before it is used.
 *   2. The local state (the highest-priority open kind) goes to the session (mp_hold_local, sc3mp_session.c): a guest
 *      sends MPF_HOLD to the host, the host relays the list of every holding mayor to all (MPF_HOLD), and each peer
 *      shows it in the Multiplayer window (status line + the player's row) and one ticker line when it starts / ends.
 *   3. GAME OVER (owner decision 2026-12-05 "host decides for all", stream mpgameover; replaces mpmodal's "each mayor
 *      leaves"): the debt firing is sim state (SIMADV 0x10005052 posts 0x724a82e3 when the advisor's funds copy is under
 *      its LOSE_GAME_LEVEL), so in lockstep it fires on every peer at the same game day and every mayor gets the stock
 *      dialog (SIMUI FUN_10004077: hold, the window's modal loop, post the choice, release the hold).
 *        - The choice is the modal loop's result: GZWIND sc3_gzwin_run_modal_loop 0x10020971 ends on message 0x700
 *          (FUN_10020b59(0xd)) with wParam = the window, lParam = the result (1 Cargar 0x635d7e4a, 2 Nueva 0xc35d7e35,
 *          3 Salir 0x635d7e57; any other result posts nothing). A WH_GETMESSAGE hook on the game thread reads that
 *          message when the fired window is the top modal window (SIMUI window manager +0x30).
 *        - A GUEST in a session cannot pick: the hook turns the message into WM_NULL, so the modal loop goes on and the
 *          click does nothing ("refused", one chat line). The window closes when the host's city comes (the session
 *          posts 0x700 with result 0 through hold_gameover_close: nothing is posted, the hold is released). When the
 *          session ends (host quit, host lost, Leave) the hook lets clicks through again: the guest picks on its own.
 *        - The HOST's pick goes to mp_gameover_pick (sc3mp_session.c) from the release, after the choice is posted and
 *          before it runs: Salir ends the session, Cargar / Nueva wait for the host's next city and send it to all.
 *
 * Switch: SC3MP_HOLD=0 (env) or [mp] hold=0 -> the slots are never wrapped and the hook is not installed (peers still
 * wait, nothing is shown, no game-over handling: every mayor's pick runs the stock action on their own PC).
 */
#include "sc3mp_int.h"
#include <intrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef DWORD (__fastcall *CO)(void *self);
typedef struct { const char *dll; DWORD hold_ret, rel_ret; int kind; } HSITE;
static const HSITE k_sites[] = {
    { "SIMMISC.DLL", 0x1000c294, 0x1000c301, MP_HOLD_BUDGET },
    { "SIMUI.DLL",   0x10010a84, 0x10010b85, MP_HOLD_PREFS },
    { "SIMUI.DLL",   0x10010c97, 0x1001148f, MP_HOLD_QUERY },
    { "SIMUI.DLL",   0x100119c2, 0x10011ac9, MP_HOLD_LIST },
    { "SIMUI.DLL",   0x10004098, 0x100041c3, MP_HOLD_GAMEOVER },
    { "SIMSPR.DLL",  0x100490ac, 0x10049074, MP_HOLD_WINDOW } };
#define NSITE ((int)(sizeof(k_sites) / sizeof(k_sites[0])))
static DWORD g_hold_live[NSITE], g_rel_live[NSITE];
static CO    g_hold_orig, g_rel_orig;
static int   g_installed, g_off = -1;
static volatile LONG g_open[MP_HOLD_MAX + 1];
static int   g_sent = -1;                 /* last kind handed to the session */
static DWORD g_opened[MP_HOLD_MAX + 1];   /* how many times each kind opened (status file) */
static long  g_gameover_day = -1, g_gameover_k = -1;
static int   g_gameover_leaving;
/* mpgameover */
static HHOOK g_msghook;
static volatile LONG g_go_allow;          /* our own close (result 0) is in flight */
static int   g_go_choice;                 /* the result the fired window ended with: 1 Cargar, 2 Nueva, 3 Salir, 0 none */
static int   g_go_close_pending;
static DWORD g_go_refused;
/* test lines */
static long  g_funds_k = -1, g_fire_k = -1;
static __int64 g_funds_v;

static int call_before(DWORD ret, DWORD slot) {   /* ret follows `call dword ptr [reg+disp32]` with disp32 = slot */
    BYTE *b = (BYTE *)ret - 6;
    if (!ret || IsBadReadPtr(b, 6)) return 0;
    return b[0] == 0xFF && (b[1] & 0xF8) == 0x90 && b[1] != 0x94 && *(DWORD *)(b + 2) == slot;
}
static int site_kind(DWORD ret, int release) {
    int i;
    for (i = 0; i < NSITE; i++) if (ret && ret == (release ? g_rel_live[i] : g_hold_live[i])) return k_sites[i].kind;
    return 0;
}
static int cur_kind(void) {   /* the dialog a player sees on top: game over first, then the named windows, then any */
    static const int order[] = { MP_HOLD_GAMEOVER, MP_HOLD_BUDGET, MP_HOLD_PREFS, MP_HOLD_QUERY, MP_HOLD_LIST, MP_HOLD_WINDOW };
    int i;
    for (i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++) if (g_open[order[i]] > 0) return order[i];
    return MP_HOLD_NONE;
}
static void changed(void) {
    int k = cur_kind();
    if (k == g_sent) return;
    g_sent = k;
    mp_hold_local(k);
}

static DWORD __fastcall w_hold(BYTE *city) {
    DWORD ret = (DWORD)_ReturnAddress(), r;
    LONG before = *(volatile LONG *)(city + 0x144);
    int k;
    r = g_hold_orig(city);
    if (*(volatile LONG *)(city + 0x144) > before && (k = site_kind(ret, 0)) != 0) {
        InterlockedIncrement(&g_open[k]);
        g_opened[k]++;
        if (k == MP_HOLD_GAMEOVER) {
            BYTE *clk = *(BYTE **)(city + 0x130);
            g_gameover_day = clk ? *(long *)(clk + 0x4c) : -1;
            g_gameover_k = turn_day();
            mp_log("HOLD> game-over dialog opened: city day %ld, session day +%ld, session state %d", g_gameover_day, g_gameover_k, mp_state());
        } else mp_log("HOLD> %s opened (hold %ld)", mp_hold_name_en(k), *(long *)(city + 0x144));
        changed();
    }
    return r;
}
/* the SIMUI window manager's top modal window (+0x30) and modal depth (+0x194) (sc3ui_get_windowmgr_singleton
 * SIMUI 0x10085091, the same reads as the endmodal test line) */
static BYTE *top_modal(long *nest) {
    HMODULE ui = GetModuleHandleA("SIMUI.DLL");
    BYTE *mgr = NULL, *win = NULL;
    *nest = -1;
    __try {
        mgr = ui ? ((BYTE *(__cdecl *)(void))((BYTE *)ui + 0x85091))() : NULL;
        if (mgr) { win = *(BYTE **)(mgr + 0x30); *nest = *(long *)(mgr + 0x194); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { win = NULL; }
    return win;
}
int hold_modal_nest(void) { long n; top_modal(&n); return (int)n; }

/* mpgameover: the fired window's end message (see the header, point 3) */
static LRESULT CALLBACK msg_hook(int code, WPARAM rm, LPARAM lp) {
    if (code == HC_ACTION && rm == PM_REMOVE && lp) {
        MSG *m = (MSG *)lp;
        if (m->message == 0x700 && g_open[MP_HOLD_GAMEOVER] > 0) {
            long nest;
            BYTE *top = top_modal(&nest);
            /* the fired window is modal and blocks every other window, so while its hold is open it is the top one */
            if (top && nest > 0 && (BYTE *)m->wParam == top) {
                if (g_go_allow) {
                    g_go_allow = 0; g_go_choice = 0;
                    mp_log("HOLD> fired window closed by the session (result %ld: no choice posted)", (long)m->lParam);
                } else if (m->lParam < 1 || m->lParam > 3) {
                    /* not a button: the game ends it itself, e.g. with result 0 when a load replaces the city (measured
                     * on a guest whose fired window was open during the session load). Nothing is posted: let it go. */
                    g_go_choice = 0;
                } else if (mp_gameover_locked()) {
                    m->message = WM_NULL;
                    g_go_refused++;
                    mp_gameover_refused((int)m->lParam);
                } else g_go_choice = (int)m->lParam;
            }
        }
    }
    return CallNextHookEx(g_msghook, code, rm, lp);
}
/* game thread, every session tick: a close asked for while the window was not yet in its modal loop */
void hold_tick(void) {
    long nest;
    BYTE *top;
    if (g_open[MP_HOLD_GAMEOVER] <= 0) { g_go_close_pending = 0; return; }
    top = top_modal(&nest);
    if (g_go_close_pending && top && nest > 0) {
        g_go_close_pending = 0;
        g_go_allow = 1;
        PostMessageA(g_mp_hwnd, 0x700, (WPARAM)top, 0);
        mp_log("HOLD> closing the fired window for the session (window 0x%08lX, nest %ld)", (DWORD)top, nest);
    }
}
/* the session: close this PC's fired window without a choice (now, or as soon as it is in its modal loop) */
void hold_gameover_close(void) {
    if (!g_installed || !g_msghook) return;
    g_go_close_pending = 1;
    hold_tick();
}
void hold_gameover_keep(void) { g_go_close_pending = 0; }

static DWORD __fastcall w_rel(BYTE *city) {
    DWORD ret = (DWORD)_ReturnAddress(), r;
    LONG before = *(volatile LONG *)(city + 0x144);
    int k = site_kind(ret, 1);
    r = g_rel_orig(city);
    if (k && *(volatile LONG *)(city + 0x144) < before && g_open[k] > 0) {
        InterlockedDecrement(&g_open[k]);
        if (k != MP_HOLD_WINDOW || g_open[k] == 0) mp_log("HOLD> %s closed", mp_hold_name_en(k));
        changed();
    }
    if (k == MP_HOLD_GAMEOVER && !g_gameover_leaving) {
        /* the choice (Cargar 0x635d7e4a / Nueva 0xc35d7e35 / Salir 0x635d7e57) is posted, not yet run */
        int choice = g_go_choice;
        g_go_choice = 0;
        g_gameover_leaving = 1;
        __try { mp_gameover_pick(choice); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("HOLD> mp_gameover_pick threw 0x%08lX", GetExceptionCode()); }
        g_gameover_leaving = 0;
    }
    return r;
}

static int hold_off(void) {
    if (g_off < 0) {
        char v[8];
        g_off = !GetPrivateProfileIntA("mp", "hold", 1, g_mp_ini);
        if (GetEnvironmentVariableA("SC3MP_HOLD", v, sizeof(v))) g_off = v[0] == '0';
        if (g_off) mp_log("HOLD> off (SC3MP_HOLD=0 / [mp] hold=0): holding dialogs are not shown");
    }
    return g_off;
}

/* game thread, any time a session exists and a city is loaded; idempotent */
void hold_install(void) {
    HMODULE sc;
    DWORD *slot, old;
    int i, n = 0;
    if (g_installed || hold_off()) return;
    if (!(sc = GetModuleHandleA("SIMCITY.DLL"))) return;
    for (i = 0; i < NSITE; i++) {
        HMODULE m = GetModuleHandleA(k_sites[i].dll);
        g_hold_live[i] = g_rel_live[i] = 0;
        if (!m) continue;
        g_hold_live[i] = (DWORD)m + (k_sites[i].hold_ret - 0x10000000);
        g_rel_live[i] = (DWORD)m + (k_sites[i].rel_ret - 0x10000000);
        if (!call_before(g_hold_live[i], 0x21c) || !call_before(g_rel_live[i], 0x220)) {
            mp_log("HOLD> %s site %s 0x%08lX / 0x%08lX does not follow call [+0x21c] / [+0x220]: not shown",
                   mp_hold_name_en(k_sites[i].kind), k_sites[i].dll, k_sites[i].hold_ret, k_sites[i].rel_ret);
            g_hold_live[i] = g_rel_live[i] = 0;
        } else n++;
    }
    if (!g_msghook) {   /* mpgameover: the fired window's end message (game thread = the modal loop's thread) */
        g_msghook = SetWindowsHookExA(WH_GETMESSAGE, msg_hook, NULL, GetCurrentThreadId());
        if (!g_msghook) mp_log("HOLD> SetWindowsHookEx failed (%lu): guests' game-over clicks are not refused", GetLastError());
    }
    slot = (DWORD *)((BYTE *)sc + 0x1347c);   /* city vtable 0x10013260 + 0x21c, + 0x220 */
    if (slot[0] == (DWORD)w_hold) { g_installed = 1; return; }
    g_installed = 1;   /* once: a failed patch is not retried every tick */
    if (!VirtualProtect(slot, 8, PAGE_EXECUTE_READWRITE, &old)) { mp_log("HOLD> VirtualProtect failed: not installed"); return; }
    g_hold_orig = (CO)slot[0]; g_rel_orig = (CO)slot[1];
    slot[0] = (DWORD)w_hold; slot[1] = (DWORD)w_rel;
    VirtualProtect(slot, 8, old, &old);
    mp_log("HOLD> city +0x21c / +0x220 wrapped (were 0x%08lX / 0x%08lX, SIMCITY+0x58ac / +0x590e = stock), %d of %d window sites",
           (DWORD)g_hold_orig, (DWORD)g_rel_orig, n, NSITE);
}

/* a new session: the session's view of what is open starts from what is open now */
void hold_session_start(void) {
    g_sent = -1;
    if (g_installed) changed();
}
int hold_local_kind(void) { return g_installed ? cur_kind() : 0; }

int hold_status(char *buf, int cap) {
    return _snprintf(buf, cap, "hold_local=%s\r\nhold_opened=budget:%lu,prefs:%lu,query:%lu,list:%lu,gameover:%lu,window:%lu\r\ngameover_day=%ld\r\ngameover_k=%ld\r\n"
                     "gameover_refused=%lu\r\nmodal_nest=%d\r\n",
                     mp_hold_name_en(hold_local_kind()), g_opened[MP_HOLD_BUDGET], g_opened[MP_HOLD_PREFS], g_opened[MP_HOLD_QUERY],
                     g_opened[MP_HOLD_LIST], g_opened[MP_HOLD_GAMEOVER], g_opened[MP_HOLD_WINDOW], g_gameover_day, g_gameover_k,
                     g_go_refused, hold_modal_nest());
}

/* sc3mp_turn.c after_apply: the boundary k is held, drained and applied on this PC */
void hold_at_boundary(long k) {
    if (g_funds_k >= 0 && k >= g_funds_k) {   /* test: the same funds on every peer at the same boundary (stays in lockstep) */
        typedef DWORD (__fastcall *TC0)(void *, void *);
        BYTE *city = mp_city(), *bud = NULL;
        g_funds_k = -1;
        __try {
            bud = (BYTE *)((TC0)(*(DWORD **)city)[0x15c / 4])(city, NULL);
            mp_log("TEST> boundary %ld: funds %I64d -> %I64d", k, *(__int64 *)(bud + 0x38), g_funds_v);
            *(__int64 *)(bud + 0x38) = g_funds_v;
        } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TEST> fundsat threw"); }
    }
    if (g_fire_k >= 0 && k >= g_fire_k) {   /* test (mpgameover): the finance advisor's own firing message at one boundary */
        DWORD msg[4] = { 0x724a82e3, 0x628d0c45, 0xce, 0 };   /* SIMADV FUN_10004e4d, the post that 0x10005052 makes */
        g_fire_k = -1;
        mp_log("TEST> boundary %ld: the advisor's firing message posted: %d", k, mp_city_post4(msg));
    }
}

static void CALLBACK budget_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    HMODULE mm = GetModuleHandleA("SIMMISC.DLL");
    BYTE dummy[16] = { 0 };
    (void)m; (void)t;
    KillTimer(h, id);
    if (!mm) return;
    mp_log("TEST> dialog budget: opening");
    __try { ((CO)((BYTE *)mm + 0xc22f))(dummy); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TEST> dialog budget threw 0x%08lX", GetExceptionCode()); }
    mp_log("TEST> dialog budget: closed");
}
/* test control lines (sc3mp_ctl_<pid>.txt), 1 = handled:
 *   dialog budget       opens the Budget window through its own command (SIMMISC cIGZGameCommand::Execute 0x1000c22f,
 *                       the function the budget button runs; it does not read `this`). Returns when the window closes:
 *                       the control lines after it are read inside the window's modal loop.
 *   endmodal <n>        closes the top modal window with result n, as its own buttons do: the modal loop
 *                       (GZWIND 0x10020971) ends on message 0x700 (FUN_10020b59(0xd)) with wParam = that window,
 *                       lParam = the result. The game-over window maps 1 Cargar, 2 Nueva, 3 Salir.
 *   fundsat <k> <n>     at boundary k this PC sets the treasury (budget layer +0x38) to n; sent to every peer = lockstep
 *   fireat <k>          (mpgameover) at boundary k this PC posts the finance advisor's firing message {0x724a82e3,
 *                       0x628d0c45, 0xce, 0} (SIMADV FUN_10004e4d), the post the debt check makes; sent to every peer.
 *                       Since main's bigtax fix Europolis 1024 no longer goes broke at day +367, and the advisor's test
 *                       (SIMADV 0x10005052) reads more than the treasury (fundsat alone did not fire, mpmodal). */
int hold_ctl(const char *line) {
    char cmd[32], arg[64];
    long a1 = 0;
    __int64 a2 = 0;
    int n;
    cmd[0] = arg[0] = 0;
    n = sscanf(line, "%31s %63s", cmd, arg);
    if (n < 1) return 0;
    if (!_stricmp(cmd, "dialog") && n >= 2) {
        /* not from here: sc3mp's WM_MP_* handlers do not nest (sc3mp.c g_in_handler), so a modal loop opened inside
         * this control line would keep the session from running until it closed. A one-shot timer callback runs from
         * the game's own message loop, as a click on the budget button does. */
        if (_stricmp(arg, "budget")) { mp_log("TEST> dialog %s: unknown", arg); return 1; }
        SetTimer(g_mp_hwnd, 0x4D50484F, 50, budget_timer);
        return 1;
    }
    if (!_stricmp(cmd, "endmodal")) {
        HMODULE ui = GetModuleHandleA("SIMUI.DLL");
        BYTE *mgr = NULL, *win = NULL;
        long nest = -1;
        a1 = n >= 2 ? atol(arg) : 1;
        __try {
            mgr = ui ? ((BYTE *(__cdecl *)(void))((BYTE *)ui + 0x85091))() : NULL;   /* sc3ui_get_windowmgr_singleton */
            if (mgr) { win = *(BYTE **)(mgr + 0x30); nest = *(long *)(mgr + 0x194); }
        } __except (EXCEPTION_EXECUTE_HANDLER) { mgr = NULL; }
        mp_log("TEST> endmodal %ld: window manager 0x%08lX, modal window 0x%08lX, nest %ld", a1, (DWORD)mgr, (DWORD)win, nest);
        if (win && nest > 0) PostMessageA(g_mp_hwnd, 0x700, (WPARAM)win, (LPARAM)a1);
        return 1;
    }
    if (!_stricmp(cmd, "fundsat") && n >= 2) {
        if (sscanf(line, "%*s %ld %I64d", &a1, &a2) != 2) return 1;
        g_funds_k = a1; g_funds_v = a2;
        mp_log("TEST> funds will be %I64d at boundary %ld", a2, a1);
        return 1;
    }
    if (!_stricmp(cmd, "fireat") && n >= 2) {
        g_fire_k = atol(arg);
        mp_log("TEST> the advisor's firing message will be posted at boundary %ld", g_fire_k);
        return 1;
    }
    return 0;
}

/* names: English for logs and status, the game's language for the players */
const char *mp_hold_name_en(int kind) {
    switch (kind) {
    case MP_HOLD_WINDOW:   return "a window";
    case MP_HOLD_BUDGET:   return "Budget";
    case MP_HOLD_PREFS:    return "Preferences";
    case MP_HOLD_QUERY:    return "Query";
    case MP_HOLD_LIST:     return "Landmarks / Rewards";
    case MP_HOLD_GAMEOVER: return "You're fired!";
    }
    return "none";
}
