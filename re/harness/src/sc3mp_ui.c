/* sc3mp_ui.c - the in-game Multiplayer window of sc3mp.dll (stream mpui, round 2026-12-03 multiplayer).
 * Design: re/analysis/MP_DESIGN.md (owner decisions 2026-12-03: host IP + port, in-game window, equal mayors).
 * Session API: sc3mp.h (owned by mpnet). This file only calls that API and draws the window. No DllMain here:
 * sc3mp.c (mpnet) calls mp_ui_attach(game window) on the game thread once the window is subclassed.
 *
 * The window [CONFIRMED, CodeView names of the anchor exe, original/retail_2.0.949/cv_*.tsv]:
 *  - it is a cGZWinGenDlg, the framework's generic dialog compiled into SC3U.exe (ctor 0x00444c61, style 0 = the
 *    framework background bitmap WCM SystemBMP(8) with a title bar drawn from the caption, cGZWinGenDlg::Init
 *    0x00444d64 / GZPaint 0x00444eae). The game's own cSC3CheatCodeEntryDialog (0x00428338) is the same class with a
 *    line input. Allocated with the exe's operator new (0x004b4890, as cSC3COMDirector::CreatecSC3CheatCodeEntryDialog
 *    0x00411db3 does with 0xdc bytes), so the framework can free it.
 *  - it is a child of the GZ root window (*(*(*(GZGraphicD+0x6cdb8)+0x30)+0x38), memory project-simui-window-model),
 *    added with cGZWin::ChildAdd (vt+0x34, 0x0044083c -> child_add_absolute 0x00440892: SetParentWin, Init,
 *    push_front = in front, AddRef). Not modal: the city keeps running and keeps its clicks outside the window.
 *  - dragging: cGZWinGenDlg::GZOnMouseDownL 0x004450d1 / GZOnMouseMove 0x00445143 move the window while flag 0x100
 *    is set (set here).
 *  - commands: cGZWinGenDlg::GZOnCommand 0x00445022 hands every child notification to the command callback set with
 *    cIGZWinGenDlg::SetCommandCallback (interface at +0xa4, slot +0x54); code 0x10 with a child whose id is 0 closes
 *    the dialog, so every control here has a non-zero id.
 *  - controls come from the SIMUI widget factory (SIMUI FUN_10085065, the cIGZWinCtrlMgr: CreateButton vt+0x2c,
 *    CreateLabel vt+0x44, CreateLineInput vt+0x5c) with the recipes the mods page uses (sc3resize.c mp_button,
 *    ho_add_label), so buttons, labels and fonts are the game's.
 * Chat lines also scroll in the news ticker: message 0xa460ed02 {tNewsMsgInfo*, tTickerInfo*} to RZ::MS() vt+0xc,
 * the path cSC3ChatSystem::DispatchReceivedChatSimMessage 0x00419737 uses for chat text; cSC3Newscast::DoMessage
 * 0x004213db -> AddNewscastMessage 0x00421c9c shows it. Note: each ticker line takes an id from the shared counter
 * GetNewMessageID 0x00444b7c (the E1 "petition ticker id" field). The sim keeps those ids in saved records (petitions,
 * advisors, crime: stream mpturn), so ticker() brackets the send with mp_ticker_ui() and the line takes an id from a
 * separate range during a session.
 *
 * Opened by: mp_ui_open() (exported; sc3resize.dll calls it from the globe button row "multiplayer" and from the
 * mods page "Multiplayer..." button), SC3MP_UI_OPEN=1 at start (tests).
 * Switches: SC3MP_UI=0 -> the window is never built (mp_ui_open logs and returns). SC3MP_UI_TICKER=0 -> no ticker.
 * SC3MP_CHATKEY=0 -> Enter is never taken in a session (no chat panel, see "chat panel" below).
 * mpwinclose (2026-12-05): SC3MP_MENUWIN=0 -> at the main menu the window goes to the root as before (no input reaches it
 * there), SC3MP_REPAINT=0 -> no repaint of what a hidden or moved window uncovered. Both only for tests: together they
 * give the owner's ghost back. Control line "uiclose" (tests) = the Close button. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include "sc3mp.h"
#include "sc3lang.h"
const char *mp_gameover_line(void);   /* sc3mp_session.c (mpgameover): the game-over status text, or NULL */

/* mp_log: declared in sc3mp.h, defined in sc3mp.c (mpnet); every line here starts "UI> " */

/* ------------------------------------------------------------------ exe addresses (anchor SC3U.exe, image base 0x400000) */
#define EXE_OPNEW      0x004b4890   /* operator new(unsigned) (jmp [import]) */
#define EXE_GENDLG     0x00444c61   /* cGZWinGenDlg::cGZWinGenDlg(tWindowBackgroundStyle) */
#define EXE_GENDLG_VT  0x004d40b0   /* its cGZWin vtable (written by that ctor) */
#define EXE_RZSTR_C    0x00402a40   /* cRZString::cRZString(char const *) */
#define EXE_RZ_MS      0x00470247   /* RZ::MS() message server */
#define EXE_RZ_GS      0x00470323   /* RZ::GS() graphic system (colours) */
#define EXE_TITLE_H    0x004faa74   /* cGZWinGenDlg title bar height (filled at run time) */
#define MSG_TICKER     0xa460ed02
#define SUI_FACTORY    0x85065      /* SIMUI FUN_10085065: the widget factory (cIGZWinCtrlMgr) */
#define SUI_COLORS     0x85039      /* SIMUI FUN_10085039: colour service, vt+0x84(r, g, b) */
#define SUI_STR_CTOR   0x5eb6       /* SIMUI GZ string class ctor / dtor (re/analysis/PREFS_UI.md) */
#define SUI_STR_DTOR   0x6057

/* control ids (any non-zero value works, see the header; a block of our own) */
#define ID_BASE      0x4D505500   /* "MPU" */
enum { ID_NAME_L = ID_BASE + 1, ID_NAME, ID_ADDR_L, ID_ADDR, ID_PORT_L, ID_PORT, ID_HOST, ID_JOIN, ID_START, ID_LEAVE,
       ID_CLOSE, ID_STATUS, ID_PLAY_H, ID_CHAT_H, ID_CHAT, ID_SEND, ID_TITLE, ID_ROUTER, ID_RT1, ID_RT2,
       ID_PLAYER0 = ID_BASE + 0x40, ID_LINE0 = ID_BASE + 0x60 };
#define UI_W        420
#define FRAME       8             /* frame bands, outside in: 1 grey, 1 white, 5 lavender, 1 blue line */
#define TITLE_H     30
#define UI_ROWS     MP_MAX_PLAYERS
#define UI_LINES    6
#define UI_LINE_CH  52            /* characters per chat line shown in the window (longer lines wrap); the box shows about 53 (mpundo) */
#define TIMER_ID    0x5C3D
#define TIMER_MS    250

static HWND   g_ui_hwnd;
static int    g_ui_off, g_ui_ticker = 1, g_ui_open_req, g_ui_close_req, g_ui_attached;
static BYTE  *g_dlg;                      /* our cGZWinGenDlg (own reference), NULL until first built */
static BYTE  *g_par;                      /* the dialog add_label / add_button / add_input put controls in */
static void  *g_root;                     /* window it was added to: the GZ root, or the main menu (mpwinclose) */
static void   cp_lines(void);             /* chat panel (stream mpchat), below */
static void   cp_timer(void);
static int    g_es;
static int    g_top;                      /* first control row (below the title bar) */
static void  *g_w_name, *g_w_addr, *g_w_port, *g_w_chat;          /* cIGZWinLineInput (own references) */
static void  *g_b_host, *g_b_join, *g_b_start, *g_b_leave, *g_b_send;   /* button windows */
static void  *g_l_status, *g_l_player[UI_ROWS], *g_l_line[UI_LINES];   /* label windows */
static void  *g_b_router, *g_l_rt1, *g_l_rt2;                          /* mpinet: router button + its two lines */
static char   g_c_router[48], g_c_rt1[96], g_c_rt2[128];
static char   g_c_status[192], g_c_player[UI_ROWS][96], g_c_line[UI_LINES][UI_LINE_CH + 8];
static char   g_lines[UI_LINES][UI_LINE_CH + 8];   /* chat log ring, oldest first */
static int    g_last_state = -1;
static char   g_ini[MAX_PATH];

/* ------------------------------------------------------------------ call helpers */
static DWORD tc(void *self, void *fn, const DWORD *a, int n) {   /* __thiscall, n dword args */
    DWORD rv = 0;
    __asm {
        push ebx
        push esi
        push edi
        mov  ebx, esp
        mov  edi, a
        mov  ecx, n
        test ecx, ecx
        jz   tc_ready
    tc_push:
        mov  eax, [edi + ecx*4 - 4]
        push eax
        dec  ecx
        jnz  tc_push
    tc_ready:
        mov  ecx, self
        call [fn]
        mov  esp, ebx
        mov  rv, eax
        pop  edi
        pop  esi
        pop  ebx
    }
    return rv;
}

static DWORD vc(void *o, DWORD slot, int n, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4) {
    DWORD *vt, a[5];
    if (!o || IsBadReadPtr(o, 4)) return 0;
    vt = *(DWORD **)o;
    if (!vt || IsBadReadPtr((BYTE *)vt + slot, 4) || !vt[slot / 4]) return 0;
    a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4;
    return tc(o, (void *)vt[slot / 4], a, n);
}
#define V0(o, s)                 vc((o), (s), 0, 0, 0, 0, 0, 0)
#define V1(o, s, a)              vc((o), (s), 1, (DWORD)(a), 0, 0, 0, 0)
#define V2(o, s, a, b)           vc((o), (s), 2, (DWORD)(a), (DWORD)(b), 0, 0, 0)
#define V4(o, s, a, b, c, d)     vc((o), (s), 4, (DWORD)(a), (DWORD)(b), (DWORD)(c), (DWORD)(d), 0)

static BYTE *sui(void) { return (BYTE *)GetModuleHandleA("SIMUI.DLL"); }
typedef void (__fastcall *STRFN)(void *);
static void gzs(BYTE *buf, const char *text) {   /* SIMUI's cIGZString, the mods page's ho_str */
    memset(buf, 0, 0x20);
    ((STRFN)(sui() + SUI_STR_CTOR))(buf);
    if (text) V1(buf, 0x10, text);
}
static void gzs_free(BYTE *buf) { ((STRFN)(sui() + SUI_STR_DTOR))(buf); }
/* the text of a cIGZString (begin +4, end +8) into out */
static void gzs_get(BYTE *buf, char *out, int cap) {
    const char *b = *(const char **)(buf + 4), *e = *(const char **)(buf + 8);
    int n = (b && e >= b && !IsBadReadPtr(b, (UINT_PTR)(e - b) + 1)) ? (int)(e - b) : 0;
    if (n > cap - 1) n = cap - 1;
    if (n) memcpy(out, b, n);
    out[n] = 0;
}
static void *fac(void) { return ((void *(__cdecl *)(void))(sui() + SUI_FACTORY))(); }
static DWORD col(int r, int g, int b) {
    void *cs = ((void *(__cdecl *)(void))(sui() + SUI_COLORS))();
    return cs ? (vc(cs, 0x84, 3, r, g, b, 0, 0) & 0xffff) : 0;
}

/* the exe must be the anchor build at the addresses this file calls (the GOG exe = anchor + 8 bytes, our loader patch
   changes the import table only). First bytes read from original/SC3U.exe. */
static int exe_ok(void) {
    static int done, ok;
    static const BYTE k_gendlg[] = { 0x56, 0x8b, 0xf1, 0xe8, 0x2d, 0xb6, 0xff, 0xff, 0x33, 0xc0 };
    static const BYTE k_rzstr[]  = { 0xb8, 0x40, 0x08, 0x4c, 0x00, 0xe8 };
    static const BYTE k_rzms[]   = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x70, 0xac, 0x4f, 0x00 };
    static const BYTE k_rzgs[]   = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x84, 0xac, 0x4f, 0x00 };
    static const BYTE k_opnew[]  = { 0xff, 0x25 };
    static const BYTE k_rzwcm[]  = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x8c, 0xac, 0x4f, 0x00 };   /* RZ::WCM 0x0047037b */
    static const BYTE k_bufc[]   = { 0x55, 0x8b, 0xec, 0x51, 0x51, 0x56, 0x8b, 0xf1, 0x57, 0x83 };   /* cSC3Buffer ctor 0x00487553 */
    static const BYTE k_bufd[]   = { 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0xc7, 0x06, 0xac, 0xa5 };   /* cSC3Buffer dtor 0x004875d1 */
    if (done) return ok;
    done = 1;
    ok = (DWORD)GetModuleHandleA(NULL) == 0x400000 &&
         !IsBadReadPtr((void *)EXE_GENDLG, 16) && !memcmp((void *)EXE_GENDLG, k_gendlg, sizeof(k_gendlg)) &&
         !memcmp((void *)EXE_RZSTR_C, k_rzstr, sizeof(k_rzstr)) && !memcmp((void *)EXE_RZ_MS, k_rzms, sizeof(k_rzms)) &&
         !memcmp((void *)EXE_RZ_GS, k_rzgs, sizeof(k_rzgs)) && !memcmp((void *)EXE_OPNEW, k_opnew, sizeof(k_opnew)) &&
         !memcmp((void *)0x0047037b, k_rzwcm, sizeof(k_rzwcm)) && !memcmp((void *)0x00487553, k_bufc, sizeof(k_bufc)) &&
         !memcmp((void *)0x004875d1, k_bufd, sizeof(k_bufd));
    if (!ok) mp_log("UI> SC3U.exe is not the anchor build at the window class addresses: no Multiplayer window");
    return ok;
}

/* the GZ root window, NULL before the window manager exists */
static void *root_win(void) {
    BYTE *gz = (BYTE *)GetModuleHandleA("GZGraphicD.dll");
    DWORD *w, *sk;
    if (!gz || IsBadReadPtr(gz + 0x6cdb8, 4)) return NULL;
    w = *(DWORD **)(gz + 0x6cdb8);
    sk = (w && !IsBadReadPtr(w, 0x34)) ? (DWORD *)w[0x30 / 4] : NULL;
    return (sk && !IsBadReadPtr(sk, 0x3c)) ? (void *)sk[0x38 / 4] : NULL;
}

/* the engine's keyboard focus window (GZWIND manager +0x2c, re/analysis/KEY_FOCUS.md) */
static void *focus_win(void) {
    BYTE *gz = (BYTE *)GetModuleHandleA("GZGraphicD.dll");
    DWORD *w, *sk;
    if (!gz || IsBadReadPtr(gz + 0x6cdb8, 4)) return NULL;
    w = *(DWORD **)(gz + 0x6cdb8);
    sk = (w && !IsBadReadPtr(w, 0x34)) ? (DWORD *)w[0x30 / 4] : NULL;
    return (sk && !IsBadReadPtr(sk, 0x30)) ? (void *)sk[0x2c / 4] : NULL;
}

/* is c a direct child of p (walk the live list: node +0 next, +8 child) */
static int is_child(void *p, void *c) {
    BYTE *head, *nd;
    int guard = 0;
    if (!p || !c || IsBadReadPtr(p, 0x38)) return 0;
    head = *(BYTE **)((BYTE *)p + 0x34);
    nd = (head && !IsBadReadPtr(head, 4)) ? *(BYTE **)head : NULL;
    while (nd && nd != head && guard++ < 400 && !IsBadReadPtr(nd, 0x0c)) {
        if (*(void **)(nd + 8) == c) return 1;
        nd = *(BYTE **)nd;
    }
    return 0;
}

/* The main menu is MODAL (stream mpwinclose, 2026-12-05): cWinSC3::ActivateMainMenu 0x0043e9d8 runs the window manager's
 * modal loop (vt+0xa0) on pMainMenuWin (cSC3MainMenu, .data 0x004faa3c [CONFIRMED, CodeView cv_data.tsv]) until a menu
 * choice ends it. A modal loop routes mouse and keys only to the modal window and its children, so the Multiplayer
 * window added to the root there drew but took no click and no key (measured: posted Close clicks at the menu never
 * reached it, the same clicks in a city did; owner report: it could not be closed there and left its picture). At the
 * menu the window is added to the menu window instead. The menu's GZOnCommand 0x0043b51d only acts on its own eight ids
 * and cGZWinGenDlg::GZOnCommand 0x00445022 does not pass commands up, so the menu never sees ours. */
#define EXE_MAINMENU 0x004faa3c
static int g_menuwin_off = -1;
static void *menu_win(void) {
    void *rt = root_win(), *m;
    if (g_menuwin_off < 0) { char v[8]; g_menuwin_off = GetEnvironmentVariableA("SC3MP_MENUWIN", v, sizeof(v)) && v[0] == '0'; }
    if (g_menuwin_off || !rt || IsBadReadPtr((void *)EXE_MAINMENU, 4)) return NULL;
    m = *(void **)EXE_MAINMENU;
    if (!m || IsBadReadPtr(m, 0xa4) || !(*(DWORD *)((BYTE *)m + 0xa0) & 1) || !is_child(rt, m)) return NULL;
    return m;
}
/* where the window goes now: the main menu while it runs, else the root */
static void *want_parent(void) { void *m = menu_win(); return m ? m : root_win(); }
/* is our window still in the tree it was added to (a city load deletes the root's children; the menu goes away) */
static int dlg_alive(void) {
    void *rt = root_win();
    if (!g_dlg || !g_root || !rt) return 0;
    if (g_root == rt) return is_child(rt, g_dlg);
    return g_root == menu_win() && is_child(g_root, g_dlg);
}

/* ------------------------------------------------------------------ repaint what a window uncovers (stream mpwinclose, 2026-12-05)
 * Owner report: the Multiplayer window opened at the main menu and closed left its picture there. Hiding is
 * cGZWin::SetFlag(1, 0) (0x004405b4), which clears the visible bit and marks nothing dirty. The paint walk
 * (cGZWin::Plot, SIMUI copy 0x1006d2d0) redraws a window only when its dirty byte +0x60 is set, and visits its children
 * only then. InvalidateSelfAndParents (vt+0x154, 0x0044227e) marks a window and its ancestors, never its children.
 * In the city the view repaints every frame, so nothing shows there. The main menu does not: its background stayed.
 * So on hide, move or resize: every visible window (other than `skip`) whose screen rect (+0x14..+0x20) meets the
 * uncovered rect gets InvalidateSelf (vt+0x150) on itself and all its descendants, then vt+0x154 for its ancestors.
 * SC3MP_REPAINT=0 turns it off (the bug comes back). */
static int g_repaint_off = -1;
static int rect_meets(const LONG *a, const LONG *b) { return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]; }

static int inval_down(BYTE *w, int depth) {
    BYTE *head, *nd;
    int guard = 0, n = 1;
    if (!w || depth > 24 || IsBadReadPtr(w, 0xa4)) return 0;
    V0(w, 0x150);                                            /* InvalidateSelf: dirty byte +0x60 */
    head = *(BYTE **)(w + 0x34);
    nd = (head && !IsBadReadPtr(head, 4)) ? *(BYTE **)head : NULL;
    while (nd && nd != head && guard++ < 400 && !IsBadReadPtr(nd, 0x0c)) {
        BYTE *c = *(BYTE **)(nd + 8);
        if (c && !IsBadReadPtr(c, 0xa4) && (*(DWORD *)(c + 0xa0) & 1)) n += inval_down(c, depth + 1);
        nd = *(BYTE **)nd;
    }
    return n;
}

static int repaint_walk(BYTE *w, BYTE *skip, const LONG *r, int depth) {
    BYTE *head, *nd;
    int guard = 0, n = 0;
    if (!w || depth > 24 || IsBadReadPtr(w, 0xa4)) return 0;
    head = *(BYTE **)(w + 0x34);
    nd = (head && !IsBadReadPtr(head, 4)) ? *(BYTE **)head : NULL;
    while (nd && nd != head && guard++ < 400 && !IsBadReadPtr(nd, 0x0c)) {
        BYTE *c = *(BYTE **)(nd + 8);
        nd = *(BYTE **)nd;
        if (!c || c == skip || IsBadReadPtr(c, 0xa4) || !(*(DWORD *)(c + 0xa0) & 1)) continue;
        if (!rect_meets((const LONG *)(c + 0x14), r)) continue;
        n += inval_down(c, depth + 1);
        V0(c, 0x154);                                        /* and its ancestors, so the paint walk reaches it */
    }
    return n;
}

/* r = screen rect (the window's +0x14..+0x20 as it was) */
static void repaint_under(BYTE *skip, const LONG *r, const char *why) {
    BYTE *rt;
    int n;
    if (g_repaint_off < 0) { char v[8]; g_repaint_off = GetEnvironmentVariableA("SC3MP_REPAINT", v, sizeof(v)) && v[0] == '0'; }
    if (g_repaint_off || r[2] <= r[0] || r[3] <= r[1]) return;
    __try {
        rt = (BYTE *)root_win();
        if (!rt) return;
        n = repaint_walk(rt, skip, r, 0);
        V0(rt, 0x154);
        mp_log("UI> repaint under [%ld %ld %ld %ld] (%s): %d window(s) invalidated", r[0], r[1], r[2], r[3], why, n);
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX repainting under a window", GetExceptionCode()); }
}

/* Hiding does not end a mouse capture inside the window (cGZWin::SetFlag 0x004405b4 releases it only for flag 2, and
 * only for the window itself). Measured 2026-12-05: after a Close click the next click anywhere went to the hidden Close
 * button again ("window closed" twice), so a player's first click after closing (a main menu button) was lost. The
 * window manager (window +4) holds it: GetCapture vt+0x70, ReleaseCapture(win) vt+0x78, as cGZWin::GZAmCapturing
 * 0x00442169 and GZReleaseCapture 0x0044217d call them. */
static void drop_capture(BYTE *w, const char *what) {
    BYTE *mgr, *cap, *p;
    int guard = 0;
    if (!w || IsBadReadPtr(w, 0x40)) return;
    mgr = *(BYTE **)(w + 4);
    if (!mgr || IsBadReadPtr(mgr, 4)) return;
    cap = (BYTE *)V0(mgr, 0x70);
    for (p = cap; p && p != w && guard++ < 32 && !IsBadReadPtr(p, 0x40); p = *(BYTE **)(p + 0x3c)) { }
    if (!cap || p != w) return;
    V1(mgr, 0x78, cap);
    mp_log("UI> %s hidden: mouse capture held by 0x%08lX inside it, released", what, (DWORD)cap);
}

/* a window we show / hide / move: remember where it was seen, repaint the old place when it hides or moves */
typedef struct { BYTE **pw; int vis; LONG r[4]; } seen_t;
static seen_t g_seen_dlg = { &g_dlg };
static void  *g_b_close;
static void seen_check(seen_t *s, const char *what) {
    BYTE *w = *s->pw;
    int vis = 0;
    LONG r[4] = { 0, 0, 0, 0 };
    if (w && !IsBadReadPtr(w, 0xa4)) { vis = (*(DWORD *)(w + 0xa0) & 1) != 0; memcpy(r, w + 0x14, sizeof(r)); }
    if (s->vis && (!vis || memcmp(r, s->r, sizeof(r)))) {
        char why[48];
        _snprintf(why, sizeof(why) - 1, "%s %s", what, vis ? "moved" : "hidden");
        why[sizeof(why) - 1] = 0;
        if (!vis && w) __try { drop_capture(w, what); } __except (EXCEPTION_EXECUTE_HANDLER) { }
        repaint_under(vis ? w : NULL, s->r, why);
        if (vis && s == &g_seen_dlg && g_b_close)   /* where it is now (tests post clicks there: mpwinclose_test.py) */
            mp_log("UI> window now at [%ld %ld %ld %ld] close [%ld %ld %ld %ld]", r[0], r[1], r[2], r[3],
                   ((LONG *)((BYTE *)g_b_close + 0x14))[0], ((LONG *)((BYTE *)g_b_close + 0x14))[1],
                   ((LONG *)((BYTE *)g_b_close + 0x14))[2], ((LONG *)((BYTE *)g_b_close + 0x14))[3]);
    }
    s->vis = vis;
    memcpy(s->r, r, sizeof(r));
}

/* ------------------------------------------------------------------ controls */
static void *add_label_f(DWORD id, const char *text, int x, int y, int w, DWORD colour, DWORD font, int h) {
    BYTE s[0x20];
    void *f = fac(), *lbl, *lw = NULL;
    gzs(s, text);
    lbl = (void *)V2(f, 0x44, id, s);                       /* CreateLabel */
    if (lbl) {
        V1(lbl, 0x40, V1(f, 0x14, font));                    /* font slot: 0xf (the mods page's) or 0xd = TITLE12 (mpui3) */
        V1(lbl, 0x24, colour);                               /* SetTextColor */
        lw = (void *)V0(lbl, 0x0c);                          /* AsIGZWin */
        V1(lw, 0x10c, s);                                    /* caption */
        V4(lw, 0xc8, x, y, x + w, y + h);
        V1(lbl, 0x44, 1);                                    /* alignment as ho_add_label */
        if (!(V1(g_par, 0x34, lw) & 0xff)) { V0(lw, 0x28); lw = NULL; }
        V0(lbl, 0x08);
    }
    gzs_free(s);
    return lw;
}

static void *add_label(DWORD id, const char *text, int x, int y, int w, DWORD colour) {
    return add_label_f(id, text, x, y, w, colour, 0xf, 16);
}

static void *add_button(DWORD id, const char *text, int x, int y, int w, int h) {
    BYTE s[0x20];
    void *btn, *bw = NULL;
    gzs(s, text);
    btn = (void *)vc(fac(), 0x2c, 5, id, (DWORD)s, 0, 0, 0);     /* CreateButton */
    if (btn) {
        V2(btn, 0x24, 4, 1);
        V2(btn, 0x24, 0x20, 0);
        bw = (void *)V0(btn, 0x1c);
        V1(bw, 0x10c, s);
        V4(bw, 0xc8, x, y, x + w, y + h);
        V2(bw, 0xf4, 2, 1);
        if (!(V1(g_par, 0x34, bw) & 0xff)) { V0(bw, 0x28); bw = NULL; }
        V0(btn, 0x08);
    }
    gzs_free(s);
    return bw;
}

/* line input (cGZWinGenDlg::AddLineInput 0x0044543a, with our own id); returns the cIGZWinLineInput, kept */
static void *add_input(DWORD id, const char *text, int limit, int x, int y, int w) {
    void *f = fac(), *li, *lw;
    li = (void *)V2(f, 0x5c, id, 1);                         /* CreateLineInput */
    if (!li) return NULL;
    lw = (void *)V0(li, 0x0c);                               /* AsIGZWin */
    V1(li, 0x10, V1(f, 0x14, 0xf));                          /* SetFont */
    V1(lw, 0x178, V1(f, 0x80, 1));                           /* fill colour = WCM DefaultColor(1), as AddLineInput */
    V1(li, 0x70, limit);                                     /* SetCharacterLimit */
    V4(lw, 0xc8, x, y, x + w, y + 18);
    if (!(V1(g_par, 0x34, lw) & 0xff)) { V0(lw, 0x28); V0(li, 0x08); return NULL; }
    if (text) V1(li, 0x58, text);                            /* SetText(char *) */
    return li;
}

static void input_text(void *li, char *out, int cap) {
    BYTE s[0x20];
    out[0] = 0;
    if (!li) return;
    gzs(s, NULL);
    V1(li, 0x54, s);                                         /* GetText(cIGZString &) */
    gzs_get(s, out, cap);
    gzs_free(s);
}

static void set_caption(void *w, char *cache, int cap, const char *text) {
    BYTE s[0x20];
    if (!w || !strcmp(cache, text)) return;
    lstrcpynA(cache, text, cap);
    gzs(s, text);
    V1(w, 0x10c, s);
    gzs_free(s);
    V0(w, 0x154);   /* invalidate */
}
static void show(void *w, int on) { if (w) V2(w, 0xf4, 1, on ? 1 : 0); }

/* ------------------------------------------------------------------ ini (sc3mp.ini beside the DLL, section [ui]) */
static void ini_path(void) {
    HMODULE m = NULL;
    char *p;
    if (g_ini[0]) return;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)ini_path, &m);
    GetModuleFileNameA(m, g_ini, MAX_PATH);
    if ((p = strrchr(g_ini, '\\')) != NULL) lstrcpyA(p + 1, "sc3mp.ini");
}

/* ------------------------------------------------------------------ chat log + ticker */
static void ticker(const char *text) {
    void *ms, *gs, *s;
    DWORD news[8], msg[4];
    BYTE tick[16];
    if (!g_ui_ticker || !exe_ok() || !text || !text[0]) return;
    __try {
        ms = ((void *(__cdecl *)(void))EXE_RZ_MS)();
        gs = ((void *(__cdecl *)(void))EXE_RZ_GS)();
        if (!ms) return;
        s = ((void *(__cdecl *)(unsigned))EXE_OPNEW)(0x14);
        if (!s) return;
        { DWORD a = (DWORD)text; tc(s, (void *)EXE_RZSTR_C, &a, 1); }
        V0(s, 0x04);                                         /* AddRef, as the game */
        memset(news, 0, sizeof(news));
        news[3] = (DWORD)s;                                  /* tNewsMsgInfo.mpString */
        memset(tick, 0, sizeof(tick));
        *(DWORD *)(tick + 4) = gs ? (vc(gs, 0x84, 3, 0, 0x9e, 0xa0, 0, 0) & 0xffff) : 0;   /* colFont: the chat colour */
        *(DWORD *)(tick + 8) = gs ? (vc(gs, 0x84, 3, 0, 0, 0, 0, 0) & 0xffff) : 0;          /* colBkg */
        *(DWORD *)(tick + 12) = 1;                           /* maxRepeat */
        msg[0] = MSG_TICKER; msg[1] = (DWORD)news; msg[2] = (DWORD)tick; msg[3] = 0;
        mp_ticker_ui(1);   /* its id from the ui range (sc3mp_det.c TICKER) */
        V1(ms, 0x0c, msg);
        mp_ticker_ui(0);
        V0(s, 0x08);
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX sending a ticker line", GetExceptionCode()); }
}

static void log_push(const char *t) {
    int i;
    for (i = 0; i < UI_LINES - 1; i++) lstrcpyA(g_lines[i], g_lines[i + 1]);
    lstrcpynA(g_lines[UI_LINES - 1], t, UI_LINE_CH + 1);
}

/* a chat line: window log (wrapped at UI_LINE_CH) and the news ticker */
static void chat_line(const char *name, const char *text) {
    char full[600];
    const char *p;
    int n;
    if (name && name[0]) _snprintf(full, sizeof(full) - 1, "%s: %s", name, text ? text : "");
    else _snprintf(full, sizeof(full) - 1, "* %s", text ? text : "");
    full[sizeof(full) - 1] = 0;
    for (p = full; *p; p += n) {
        n = lstrlenA(p);
        if (n > UI_LINE_CH) {   /* break at the last space inside the width */
            int k = UI_LINE_CH;
            while (k > UI_LINE_CH / 2 && p[k] != ' ') k--;
            n = p[k] == ' ' ? k + 1 : UI_LINE_CH;
        }
        { char seg[UI_LINE_CH + 8]; lstrcpynA(seg, p, n + 1 > UI_LINE_CH + 1 ? UI_LINE_CH + 1 : n + 1); log_push(seg); }
    }
    cp_lines();   /* the chat panel shows the same lines */
    ticker(full);
}

/* ------------------------------------------------------------------ refresh */
static const char *err_text(int rc) {
    const char *e = mp_last_error();
    if (e && e[0]) return e;
    switch (rc) {
    case MP_E_STATE:    return SC3TR(g_es, "mp.e_state", "Ya hay una sesi\xf3n en curso", "A session is already running");
    case MP_E_ARG:      return SC3TR(g_es, "mp.e_arg", "Revise el nombre, la direcci\xf3n y el puerto", "Check the name, address and port");
    case MP_E_NET:      return SC3TR(g_es, "mp.e_net", "Error de red", "Network error");
    case MP_E_NOCITY:   return SC3TR(g_es, "mp.e_nocity", "Abra una ciudad antes de empezar", "Open a city before starting");
    case MP_E_SAVE:     return SC3TR(g_es, "mp.e_save", "No se pudo guardar la ciudad", "The city could not be saved");
    case MP_E_DISABLED: return SC3TR(g_es, "mp.e_disabled", "Multijugador desactivado (SC3MP=0)", "Multiplayer is off (SC3MP=0)");
    }
    return "?";
}

static char g_err[160];   /* last error from a click, shown until the state changes */

/* mpmodal: ". Waiting for Ana (Budget)" after the running line. While a mayor has a dialog open that holds the sim,
 * every other peer waits at the next turn boundary (MP_DESIGN.md "everyone waits"). */
static void hold_line(char *buf, int cap, const mp_player_t *pl, int n) {
    int i, l = lstrlenA(buf), first = 1;
    for (i = 0; i < n && l < cap - 8; i++) {
        int w;
        if (!pl[i].hold) continue;
        w = _snprintf(buf + l, cap - 1 - l, "%s%s (%s)", first ? SC3TR(g_es, "mp.st_wait", ". Esperando a ", ". Waiting for ") : ", ",
                      pl[i].name, mp_hold_name(pl[i].hold));
        first = 0;
        if (w < 0) { buf[cap - 1] = 0; return; }
        l += w;
    }
}

static void refresh(void) {
    mp_player_t pl[MP_MAX_PLAYERS];
    char buf[192], port[16];
    int st, n, i;
    if (!g_dlg) return;
    st = mp_state();
    n = mp_players(pl, MP_MAX_PLAYERS);
    if (n < 0) n = 0;
    if (st != g_last_state) { g_last_state = st; if (st != MP_ERROR && st != MP_IDLE) g_err[0] = 0; }
    input_text(g_w_port, port, sizeof(port));
    switch (st) {
    case MP_IDLE:
        if (g_err[0]) _snprintf(buf, sizeof(buf), "%s", g_err);
        else if (!mp_city_loaded()) _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_nocity", "Sin ciudad cargada. Abra o empiece una ciudad primero.",
                                              "No city loaded. Open or start a city first."));
        else _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_idle", "Sin sesi\xf3n. Hospede una partida o \xfanase a una.", "No session. Host a game or join one."));
        break;
    case MP_HOSTING_LOBBY:
        if (n == 1) _snprintf(buf, sizeof(buf), SC3TR(g_es, "mp.st_lobby1", "Hospedando en el puerto %s (1 jugador)", "Hosting on port %s (1 player)"), port);
        else _snprintf(buf, sizeof(buf), SC3TR(g_es, "mp.st_lobby", "Hospedando en el puerto %s (%d jugadores)", "Hosting on port %s (%d players)"), port, n);
        break;
    case MP_JOINING:
        if (n == 1) _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_guest1", "En la sala: 1 jugador. Esperando al anfitri\xf3n.",
                              "In the lobby: 1 player. Waiting for the host."));
        else if (n > 0) _snprintf(buf, sizeof(buf), SC3TR(g_es, "mp.st_guest", "En la sala: %d jugadores. Esperando al anfitri\xf3n.",
                             "In the lobby: %d players. Waiting for the host."), n);
        else _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_joining", "Conectando con el anfitri\xf3n", "Connecting to the host"));
        break;
    case MP_TRANSFER: _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_transfer", "Enviando y cargando la ciudad", "Sending and loading the city")); break;
    case MP_RUNNING:  if (n == 1) _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_running1", "En partida: 1 jugador", "In game: 1 player"));
        else _snprintf(buf, sizeof(buf), SC3TR(g_es, "mp.st_running", "En partida: %d jugadores", "In game: %d players"), n);
        hold_line(buf, sizeof(buf), pl, n);   /* mpmodal: who holds the session, and which dialog */
        break;
    case MP_RESYNC:   _snprintf(buf, sizeof(buf), "%s", SC3TR(g_es, "mp.st_resync", "Resincronizando la ciudad", "Resyncing the city")); break;
    default:          _snprintf(buf, sizeof(buf), SC3TR(g_es, "mp.st_error", "Error: %s", "Error: %s"), err_text(0)); break;
    }
    {   /* mpgameover: at game over the line says who picks for the session (the host) and what comes next */
        const char *gl = mp_gameover_line();
        if (gl && gl[0]) lstrcpynA(buf, gl, sizeof(buf));
    }
    buf[sizeof(buf) - 1] = 0;
    if ((st == MP_ERROR || (st == MP_IDLE && g_err[0])) && lstrlenA(buf) > 60) {
        /* mpinet: the status line holds about 60 characters; a long error (the join timeout) is cut at its first
         * sentence end instead of mid-word. The whole text is in the chat. */
        char *p = buf + 12, *cut = NULL;
        for (; *p; p++) if ((p[0] == '.' || p[0] == ':') && p[1] == ' ') { cut = p; break; }
        if (cut && cut - buf <= 64) cut[p[0] == '.' ? 1 : 0] = 0;
    }
    set_caption(g_l_status, g_c_status, sizeof(g_c_status), buf);
    for (i = 0; i < UI_ROWS; i++) {
        if (i < n) {
            char ping[24];
            if (pl[i].is_host) lstrcpyA(ping, "");
            else if (pl[i].ping_ms < 0) lstrcpyA(ping, "- ms");
            else _snprintf(ping, sizeof(ping), "%d ms", pl[i].ping_ms);
            if (n > 4) {   /* mpui3: two columns, short text: number, name, (host) or ping, ready mark */
                _snprintf(buf, sizeof(buf), "%d. %.12s %s %s", i + 1, pl[i].name, pl[i].is_host ? SC3TR(g_es, "mp.host_tag", "(anfitri\xf3n)", "(host)") : ping,
                          pl[i].ready ? "+" : "-");
                buf[sizeof(buf) - 1] = 0;
            } else
            _snprintf(buf, sizeof(buf), "%d. %s%s%s   %s   %s%s%s", i + 1, pl[i].name, pl[i].is_host ? "  " : "",
                      pl[i].is_host ? SC3TR(g_es, "mp.host_tag", "(anfitri\xf3n)", "(host)") : "", ping,
                      pl[i].ready ? SC3TR(g_es, "mp.ready", "listo", "ready") : SC3TR(g_es, "mp.waiting", "esperando", "waiting"),
                      pl[i].hold ? "   " : "", pl[i].hold ? mp_hold_name(pl[i].hold) : "");   /* mpmodal: the dialog this mayor holds */
            buf[sizeof(buf) - 1] = 0;
        } else buf[0] = 0;
        set_caption(g_l_player[i], g_c_player[i], sizeof(g_c_player[i]), buf);
    }
    {   /* mpui3: the log ring keeps its newest line last; the window shows it top-aligned under "Chat" (no blank gap) */
        int f = 0;
        while (f < UI_LINES && !g_lines[f][0]) f++;
        for (i = 0; i < UI_LINES; i++) set_caption(g_l_line[i], g_c_line[i], sizeof(g_c_line[i]), f + i < UI_LINES ? g_lines[f + i] : "");
    }
    {   /* mpinet: router row, for the host (and before hosting, to turn the option on) */
        char l1[96], l2[128];
        int rt = st == MP_IDLE || st == MP_ERROR || mp_is_host();
        mp_router_lines(l1, sizeof(l1), l2, sizeof(l2));
        set_caption(g_b_router, g_c_router, sizeof(g_c_router), mp_router_wanted()
                    ? SC3TR(g_es, "mp.rt_btn_close", "Cerrar puerto", "Close port") : SC3TR(g_es, "mp.rt_btn_open", "Abrir puerto", "Open port"));
        set_caption(g_l_rt1, g_c_rt1, sizeof(g_c_rt1), rt ? l1 : "");
        set_caption(g_l_rt2, g_c_rt2, sizeof(g_c_rt2), rt ? l2 : "");
        show(g_b_router, rt && mp_router_state() != MP_RT_DISABLED);
    }
    /* buttons: idle Host + Join; host lobby Start + Leave; otherwise Leave */
    show(g_b_host,  st == MP_IDLE);
    show(g_b_join,  st == MP_IDLE);
    show(g_b_start, st == MP_HOSTING_LOBBY);
    show(g_b_leave, st != MP_IDLE);   /* in MP_ERROR, Leave = back to idle (mp_leave) */
}

/* ------------------------------------------------------------------ actions */
static int read_port(void) {
    char p[16];
    int v;
    input_text(g_w_port, p, sizeof(p));
    v = atoi(p);
    return v > 0 && v < 65536 ? v : -1;
}

static void click(DWORD id) {
    char name[MP_NAME_MAX], addr[128], text[256];
    int rc, port;
    switch (id) {
    case ID_HOST:
    case ID_JOIN:
        input_text(g_w_name, name, sizeof(name));
        input_text(g_w_addr, addr, sizeof(addr));
        port = read_port();
        if (port < 0) { lstrcpynA(g_err, SC3TR(g_es, "mp.e_port", "Puerto no v\xe1lido (1 a 65535)", "Invalid port (1 to 65535)"), sizeof(g_err)); break; }
        ini_path();
        WritePrivateProfileStringA("ui", "name", name, g_ini);
        { char v[16]; wsprintfA(v, "%d", port); WritePrivateProfileStringA("ui", "port", v, g_ini); }
        if (id == ID_HOST) rc = mp_host(port, name);
        else { WritePrivateProfileStringA("ui", "host", addr, g_ini); rc = mp_join(addr, port, name); }
        mp_log("UI> %s clicked: name \"%s\" %s%s port %d -> %d", id == ID_HOST ? "Host" : "Join", name,
               id == ID_JOIN ? "address " : "", id == ID_JOIN ? addr : "", port, rc);
        if (rc != MP_OK) _snprintf(g_err, sizeof(g_err) - 1, SC3TR(g_es, "mp.st_error", "Error: %s", "Error: %s"), err_text(rc));
        else g_err[0] = 0;
        break;
    case ID_ROUTER:   /* mpinet: "Open the port on my router" (opt-in, kept in sc3mp.ini [net] upnp) */
        rc = mp_router(!mp_router_wanted());
        mp_log("UI> router button: option %s -> %d", mp_router_wanted() ? "on" : "off", rc);
        break;
    case ID_START:
        rc = mp_start();
        mp_log("UI> Start clicked -> %d", rc);
        if (rc != MP_OK) { _snprintf(g_err, sizeof(g_err) - 1, SC3TR(g_es, "mp.st_error", "Error: %s", "Error: %s"), err_text(rc)); chat_line("", g_err); }
        break;
    case ID_LEAVE:
        mp_log("UI> Leave clicked (state %d)", mp_state());
        mp_leave();
        break;
    case ID_SEND:
        input_text(g_w_chat, text, sizeof(text));
        if (!text[0]) break;
        if (mp_state() == MP_IDLE || mp_state() == MP_ERROR) { chat_line("", SC3TR(g_es, "mp.no_session", "No hay sesi\xf3n: el mensaje no se envi\xf3", "No session: the message was not sent")); break; }
        mp_chat(text);
        V1(g_w_chat, 0x58, "");
        mp_log("UI> chat sent (%d chars)", lstrlenA(text));
        break;
    case ID_CLOSE:
        if (!g_dlg) return;
        show(g_dlg, 0);
        mp_log("UI> window closed");
        seen_check(&g_seen_dlg, "window");                   /* repaint what it covered now, not on the next tick */
        return;
    default:
        return;
    }
    refresh();
}

/* every child notification of the dialog (cGZWinGenDlg::GZOnCommand 0x00445022) */
static void __cdecl dlg_cmd(DWORD cmd, DWORD win, void *ctx) {
    DWORD id = 0;
    (void)ctx;
    __try {
        if (win && !IsBadReadPtr((void *)win, 4)) id = V0((void *)win, 0xe8);   /* GetID */
        if (cmd == 0x10) click(id);
        else if (cmd == 9) {   /* Enter in a line input (the cheat dialog's code 9). It comes with no window (id 0, measured
                                  2026-12-03), so the input is the engine's keyboard focus window, manager +0x2c */
            void *fw = focus_win();
            if (fw && g_w_chat && fw == (void *)V0(g_w_chat, 0x0c)) click(ID_SEND);
            else if (fw && g_w_addr && fw == (void *)V0(g_w_addr, 0x0c) && mp_state() == MP_IDLE) click(ID_JOIN);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX in a click", GetExceptionCode()); }
}

/* ------------------------------------------------------------------ build */
static void layout_rect(void *rt, LONG *x, LONG *y, LONG w, LONG h) {
    LONG *r = rt && !IsBadReadPtr(rt, 0x90) ? (LONG *)((BYTE *)rt + 0x80) : NULL;
    LONG rw = r ? r[2] - r[0] : 800, rh = r ? r[3] - r[1] : 600;
    *x = (rw - w) / 2; *y = (rh - h) / 2;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
}

/* Background. cGZWinGenDlg::Init (style 0) fails when +0xb4 is empty and WCM SystemBMP(8) is NULL, and then
   ChildAdd refuses the window (measured 2026-12-03: "root refused the dialog"). The cheat dialog sets +0xb4 itself
   from a cSC3Buffer before Init (0x004283e4). Same here with the game's window body tile, SYS.IXF type 0x62b9da24
   {group 0x82b9b75b, instance 0xe2b14588} (re/analysis/UI_STYLE.md "Window body"); style 0 tiles it. The ctor
   cSC3Buffer(ulong, ulong, eVRAMRequestType, const cGZBufferColorType &) 0x00487553 takes the two ids in an order the
   decomp does not name, so both orders are tried. */
#define EXE_RZ_WCM     0x0047037b   /* RZ::WCM() */
#define EXE_BUF_CTOR   0x00487553
#define EXE_BUF_DTOR   0x004875d1
static void body_bg(void *p) {
    void *wcm = ((void *(__cdecl *)(void))EXE_RZ_WCM)(), *sys = wcm ? (void *)V1(wcm, 0x24, 8) : NULL;
    static const DWORD k_ids[2][2] = { { 0x82b9b75b, 0xe2b14588 }, { 0xe2b14588, 0x82b9b75b } };
    DWORD buf[2], ct[2], a[4];
    int k;
    if (sys) { mp_log("UI> framework background SystemBMP(8) = 0x%08lX: kept", (DWORD)sys); return; }
    for (k = 0; k < 2; k++) {
        ct[0] = 4; ct[1] = 0x10;                             /* cGZBufferColorType as the cheat dialog passes it */
        a[0] = k_ids[k][0]; a[1] = k_ids[k][1]; a[2] = 0; a[3] = (DWORD)ct;
        buf[0] = buf[1] = 0;
        tc(buf, (void *)EXE_BUF_CTOR, a, 4);
        if (buf[1]) {
            V0((void *)buf[1], 0x04);                        /* the dialog's reference (Init / dtor release +0xb4) */
            *(DWORD *)((BYTE *)p + 0xb4) = buf[1];
            mp_log("UI> background: body tile 0x%08lX (ids order %d), %ldx%ld", buf[1], k,
                   V0((void *)buf[1], 0x38), V0((void *)buf[1], 0x3c));
        }
        tc(buf, (void *)EXE_BUF_DTOR, NULL, 0);
        if (*(DWORD *)((BYTE *)p + 0xb4)) return;
    }
    mp_log("UI> no SystemBMP(8) and the body tile did not load: Init will refuse the window");
}

/* One raster the size of the window: the body tile repeated, then the frame bands and the title plate filled in
   (cIGZBuffer Fill vt+0x7c, Blt vt+0x118). It replaces the tile at +0xb4: cGZWinGenDlg::GZPaint style 0 then draws
   it in one pass. Raster made as sc3resize's rcb_newraster: colour service vt+0x14 creates, vt+0x28 the screen format,
   Init vt+0x0c(w, h, format, 0, video flag, 0). */
static void compose_bg(int h) {
    void *gfx = ((void *(__cdecl *)(void))(sui() + SUI_COLORS))(), *R = NULL, *tile = *(void **)(g_dlg + 0xb4);
    DWORD a[7], fmt[2], *fp;
    LONG tw, th, x, y, r[4], d[4];
    int j;
    if (!gfx || !tile) return;
    V1(gfx, 0x14, &R);
    if (!R) return;
    fp = (DWORD *)V2(gfx, 0x28, fmt, 0);
    a[0] = UI_W; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (V1(g_dlg, 0xf0, 0x100000) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(tc(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) { V0(R, 0x08); mp_log("UI> no raster for the frame: plain body"); return; }
    tw = (LONG)V0(tile, 0x38); th = (LONG)V0(tile, 0x3c);
    {   DWORD ok = 0, n = 0;
        for (y = 0; tw > 0 && th > 0 && y < h; y += th)
            for (x = 0; x < UI_W; x += tw) {
                r[0] = 0; r[1] = 0; r[2] = tw; r[3] = th; d[0] = x; d[1] = y; d[2] = x + tw; d[3] = y + th;
                ok += vc(R, 0x118, 4, (DWORD)tile, (DWORD)r, (DWORD)d, 0, 0) & 0xff; n++;
            }
        mp_log("UI> raster ready %lu, %lux%lu, tile blits %lu of %lu ok, video %lu", V0(R, 0x34) & 0xff, V0(R, 0x38), V0(R, 0x3c), ok, n, a[5]);
    }
    {   DWORD cl = col(0x7b, 0x8a, 0xff);
        const DWORD cs[4] = { col(0x84, 0x82, 0x84), col(0xff, 0xff, 0xff), col(0xc6, 0xc7, 0xff), cl };
        const int t0[4] = { 0, 1, 2, 7 }, t1[4] = { 1, 2, 7, 8 };
#define FILL(x0, y0, x1, y1, c) (r[0] = (x0), r[1] = (y0), r[2] = (x1), r[3] = (y1), vc(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
        for (j = 0; j < 4; j++) {
            FILL(t0[j], t0[j], UI_W - t0[j], t1[j], cs[j]);
            FILL(t0[j], h - t1[j], UI_W - t0[j], h - t0[j], cs[j]);
            FILL(t0[j], t1[j], t1[j], h - t1[j], cs[j]);
            FILL(UI_W - t1[j], t1[j], UI_W - t0[j], h - t1[j], cs[j]);
        }
        FILL(FRAME, FRAME, UI_W - FRAME, FRAME + TITLE_H, col(0x7b, 0x92, 0xff));
        FILL(FRAME, FRAME + TITLE_H, UI_W - FRAME, FRAME + TITLE_H + 1, cl);
#undef FILL
    }
    *(void **)(g_dlg + 0xb4) = R;   /* our creation reference becomes the dialog's */
    *(DWORD *)(g_dlg + 0xd4) = 1;   /* style 1: GZPaint blits +0xb4 once. Style 0 repeats a small fixed source rect
                                       (DAT_004faa80), which turned this raster into stripes (measured 2026-12-03) */
    V0(tile, 0x08);
    V0(g_dlg, 0x154);
    mp_log("UI> background raster %dx%d composed (body tile + frame + title)", UI_W, h);
}

static int build(void *rt) {
    void *p;
    BYTE s[0x20];
    DWORD a, txt, lab;
    LONG x, y, h;
    int i, th, port;
    char name[MP_NAME_MAX], addr[128], ps[16];
    if (!rt || !sui() || !exe_ok()) { mp_log("UI> no root window / SIMUI yet: window not built"); return 0; }
    g_es = !lstrcmpiA(sc3lang_code(0), "es");
    p = ((void *(__cdecl *)(unsigned))EXE_OPNEW)(0xdc);
    if (!p) return 0;
    memset(p, 0, 0xdc);
    a = 0;
    tc(p, (void *)EXE_GENDLG, &a, 1);                        /* style 0 */
    if (*(DWORD *)p != EXE_GENDLG_VT) { mp_log("UI> dialog vtable 0x%08lX, expected 0x%08lX: not used", *(DWORD *)p, EXE_GENDLG_VT); return 0; }
    g_dlg = (BYTE *)p;
    g_par = g_dlg;
    gzs(s, SC3TR(g_es, "mp.title", "Multijugador", "Multiplayer"));
    V1(p, 0x10c, s);                                         /* caption = title bar */
    gzs_free(s);
    vc((BYTE *)p + 0xa4, 0x54, 2, (DWORD)dlg_cmd, 0, 0, 0, 0);   /* cIGZWinGenDlg::SetCommandCallback(fn, ctx) */
    body_bg(p);
    h = 495;   /* mpinet: +47 for the router row; mpui3 resizes to the content below */
    layout_rect(rt, &x, &y, UI_W, h);
    V4(p, 0xc8, x, y, x + UI_W, y + h);
    if (!(V1(rt, 0x34, p) & 0xff)) { mp_log("UI> root refused the dialog"); g_dlg = NULL; return 0; }
    V0(p, 0x04);                                             /* our own reference: the window outlives a close */
    V2(p, 0xf4, 0x100, 1);                                   /* draggable */
    g_root = rt;
    th = *(int *)EXE_TITLE_H;   /* the framework's own title strip: nothing is drawn in it (measured), ours covers it */
    g_top = FRAME + TITLE_H + 10;
    txt = col(0x31, 0x34, 0x7b);                             /* body text (re/analysis/UI_STYLE.md) */
    lab = col(0x79, 0x7d, 0xb5);                             /* headings */
    ini_path();
    port = GetPrivateProfileIntA("ui", "port", mp_default_port(), g_ini);
    GetPrivateProfileStringA("ui", "name", mp_default_name() ? mp_default_name() : "", name, sizeof(name), g_ini);
    GetPrivateProfileStringA("ui", "host", "127.0.0.1", addr, sizeof(addr), g_ini);
    wsprintfA(ps, "%d", port);
    y = g_top;
    add_label(ID_NAME_L, SC3TR(g_es, "mp.name", "Nombre:", "Name:"), 20, y + 1, 74, txt);
    g_w_name = add_input(ID_NAME, name, MP_NAME_MAX - 1, 98, y, 160);
    y += 26;
    add_label(ID_ADDR_L, SC3TR(g_es, "mp.address", "Direcci\xf3n:", "Address:"), 20, y + 1, 74, txt);
    g_w_addr = add_input(ID_ADDR, addr, 100, 98, y, 160);
    add_label(ID_PORT_L, SC3TR(g_es, "mp.port", "Puerto:", "Port:"), 264, y + 1, 54, txt);
    g_w_port = add_input(ID_PORT, ps, 5, 322, y, 70);
    y += 28;
    g_b_host  = add_button(ID_HOST,  SC3TR(g_es, "mp.host", "Hospedar", "Host"), 20, y, 100, 26);
    g_b_join  = add_button(ID_JOIN,  SC3TR(g_es, "mp.join", "Unirse", "Join"), 128, y, 100, 26);
    g_b_start = add_button(ID_START, SC3TR(g_es, "mp.start", "Empezar", "Start"), 20, y, 100, 26);
    g_b_leave = add_button(ID_LEAVE, SC3TR(g_es, "mp.leave", "Salir", "Leave"), 128, y, 100, 26);
    y += 34;
    g_l_status = add_label(ID_STATUS, "", 20, y, UI_W - 40, txt);
    y += 22;
    /* mpinet: router row (button + what the router said), then the address to send a friend */
    g_b_router = add_button(ID_ROUTER, SC3TR(g_es, "mp.rt_btn_open", "Abrir puerto", "Open port"), 20, y, 120, 24);
    g_l_rt1 = add_label(ID_RT1, "", 148, y + 4, UI_W - 168, txt);
    y += 27;
    g_l_rt2 = add_label(ID_RT2, "", 20, y, UI_W - 40, txt);
    y += 20;
    add_label(ID_PLAY_H, SC3TR(g_es, "mp.players", "Jugadores", "Players"), 20, y, 200, lab);
    y += 17;
    /* mpui3: 4 reserved rows; with 5 to 8 players a second column (rows 5..8 right of rows 1..4, short text) */
    for (i = 0; i < UI_ROWS; i++)
        g_l_player[i] = i < 4 ? add_label(ID_PLAYER0 + i, "", 32, y + 13 * i, UI_W - 52, txt)
                              : add_label(ID_PLAYER0 + i, "", 222, y + 13 * (i - 4), UI_W - 242, txt);
    y += 13 * 4;
    add_label(ID_CHAT_H, SC3TR(g_es, "mp.chat", "Chat", "Chat"), 20, y, 200, lab);
    y += 17;
    for (i = 0; i < UI_LINES; i++, y += 15) g_l_line[i] = add_label(ID_LINE0 + i, "", 32, y, UI_W - 52, txt);
    y += 6;
    g_w_chat = add_input(ID_CHAT, "", 200, 20, y + 3, UI_W - 140);
    g_b_send = add_button(ID_SEND, SC3TR(g_es, "mp.send", "Enviar", "Send"), UI_W - 114, y, 94, 24);
    y += 34;
    /* mpui3 (owner 2026-12-05): Close at the bottom right, under Send */
    g_b_close = add_button(ID_CLOSE, SC3TR(g_es, "mp.close", "Cerrar", "Close"), UI_W - 114, y, 94, 26);
    y += 34;
    y += FRAME;
    if (y != h) { LONG *l = (LONG *)(g_dlg + 0x80); V4(g_dlg, 0xc8, l[0], l[1], l[0] + UI_W, l[1] + y); }
    h = y;
    /* the game's window frame and title bar (re/analysis/UI_STYLE.md "Bevels and shapes": grey edge #848284, 1 px
       #ffffff, 5 px #c6c7ff, 1 px #7b8aff; title bar #7b92ff with #dedfff text), painted ONCE into the dialog's
       background raster (compose_bg). Measured 2026-12-03: the same bands as 19 opaque label windows cost 120 to 160 ms
       per frame (5.8 ms with the window closed, same game), so they are not windows. */
    compose_bg((int)h);
    /* mpui3: the title in TITLE12 (font slot 0xd, the Comic-style face of the Reunirse / Preferencias title bars,
       re/analysis/UI_STYLE.md), #dedfff, 23 px line centred in the 30 px plate */
    add_label_f(ID_TITLE, SC3TR(g_es, "mp.title", "Multijugador", "Multiplayer"), FRAME + 10, FRAME + 4, 300, col(0xde, 0xdf, 0xff), 0xd, 24);
    g_last_state = -1;
    memset(g_c_status, 0, sizeof(g_c_status)); memset(g_c_player, 0, sizeof(g_c_player)); memset(g_c_line, 0, sizeof(g_c_line));
    g_c_router[0] = g_c_rt1[0] = g_c_rt2[0] = 0;   /* mpinet */
    { LONG *l = (LONG *)(g_dlg + 0x80);
      mp_log("UI> window built: 0x%08lX at [%ld %ld %ld %ld], title %d px, inputs %s, root 0x%08lX", (DWORD)g_dlg, l[0], l[1], l[2], l[3], th,
             g_w_name && g_w_addr && g_w_port && g_w_chat ? "ok" : "MISSING", (DWORD)rt); }
    return 1;
}

/* open (or bring back) the window; game thread only */
static void open_now(void) {
    void *rt;
    if (g_ui_off) { mp_log("UI> SC3MP_UI=0: no window"); return; }
    __try {
        rt = want_parent();
        if (g_dlg && (rt != g_root || !dlg_alive())) {
            /* the root dropped it (a new root, or its children were deleted), or it sits in the root while the modal
               main menu runs (or in the menu after it ended): build anew where it can take input */
            mp_log("UI> window 0x%08lX not in the %s: rebuilt", (DWORD)g_dlg, rt == root_win() ? "root" : "main menu");
            if (dlg_alive() && (*(DWORD *)(g_dlg + 0xa0) & 1)) { show(g_dlg, 0); seen_check(&g_seen_dlg, "window"); }
            V0(g_dlg, 0x08);
            g_dlg = NULL;
            g_seen_dlg.vis = 0;
        }
        if (!g_dlg && !build(rt)) return;
        show(g_dlg, 1);
        V0(g_dlg, 0x50);                                     /* PullToFront */
        refresh();
        V0(g_dlg, 0x154);
        seen_check(&g_seen_dlg, "window");
        {   /* screen rects for posted-input tests (mpwinclose_test.py): root, window, Close button (+0x14..+0x20) */
            LONG *r = (LONG *)((BYTE *)root_win() + 0x14), *w = (LONG *)(g_dlg + 0x14), *c = g_b_close ? (LONG *)((BYTE *)g_b_close + 0x14) : w;
            mp_log("UI> window shown in the %s: root [%ld %ld %ld %ld] window [%ld %ld %ld %ld] close [%ld %ld %ld %ld]",
                   g_root == root_win() ? "root" : "main menu", r[0], r[1], r[2], r[3], w[0], w[1], w[2], w[3], c[0], c[1], c[2], c[3]); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX opening the window", GetExceptionCode()); g_dlg = NULL; }
}

static void on_event(int ev, const void *data) {
    __try {
        if (ev == MP_EV_CHAT && data) {
            const mp_chat_t *c = (const mp_chat_t *)data;
            chat_line(c->player_id < 0 ? "" : c->name, c->text);
        } else if (ev == MP_EV_ERROR && data) {
            lstrcpynA(g_err, (const char *)data, sizeof(g_err));
            chat_line("", (const char *)data);
        }
        if (g_dlg && dlg_alive()) refresh();
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX in event %d", GetExceptionCode(), ev); }
}

/* SYSMEM (owner decision 2026-12-03, child mpdecide): while a session exists, sc3perf's system-memory surfaces are on, so the
   Multiplayer window (and every text dialog) costs nothing over a running city. A run-time switch: sc3perf exports
   sc3perf_sysmem_set(on); surfaces made after the flip use it. SC3MP_SYSMEM=0 leaves it alone. Without sc3perf: nothing. */
static int g_sm_env = -1, g_sm_state = -1;
static void sysmem_follow(void) {
    int want = mp_state() != MP_IDLE, r;
    HMODULE m;
    int (__cdecl *f)(int);
    if (g_sm_env < 0) { char v[8]; g_sm_env = !(GetEnvironmentVariableA("SC3MP_SYSMEM", v, sizeof(v)) && v[0] == '0'); }
    if (!g_sm_env || want == g_sm_state) return;
    if (g_sm_state < 0 && !want) { g_sm_state = 0; return; }   /* start-up, no session: nothing to switch */
    m = GetModuleHandleA("sc3perf.dll");
    f = m ? (int (__cdecl *)(int))GetProcAddress(m, "sc3perf_sysmem_set") : NULL;
    if (!f) { g_sm_state = want; mp_log("UI> sysmem: sc3perf.dll %s, left as is", m ? "has no sc3perf_sysmem_set" : "is not loaded"); return; }
    r = f(want);
    g_sm_state = want;
    mp_log("UI> sysmem %s for the session: sc3perf_sysmem_set(%d) = %d", want ? "on" : "off", want, r);
    /* the render target and the frame keep the surfaces they were made with: sc3resize recreates them at the same size */
    {   HMODULE rz = GetModuleHandleA("sc3resize.dll");
        int (__cdecl *rs)(void) = rz ? (int (__cdecl *)(void))GetProcAddress(rz, "sc3resize_resurface") : NULL;
        if (rs) rs(); else mp_log("UI> sysmem: sc3resize.dll has no sc3resize_resurface: only surfaces made from now on use it");
    }
}

static void CALLBACK ui_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    (void)h; (void)m; (void)id; (void)t;
    __try { sysmem_follow(); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault in sysmem_follow"); }
    cp_timer();
    if (g_ui_open_req) { g_ui_open_req = 0; open_now(); return; }
    if (g_ui_close_req) { g_ui_close_req = 0; __try { click(ID_CLOSE); } __except (EXCEPTION_EXECUTE_HANDLER) { } }
    __try {
        if (g_dlg && (*(DWORD *)(g_dlg + 0xa0) & 1)) {
            if (dlg_alive() && want_parent() != g_root) {   /* the main menu came up (or went away) under it: move it */
                mp_log("UI> window open while the main menu %s: moved", g_root == root_win() ? "started" : "ended");
                g_ui_open_req = 1;
            } else if (dlg_alive()) refresh();
            else { mp_log("UI> window left the %s (city change): it reopens on the next open", g_root == root_win() ? "root" : "main menu"); V0(g_dlg, 0x08); g_dlg = NULL; g_ui_open_req = 1; g_seen_dlg.vis = 0; }
        }
        seen_check(&g_seen_dlg, "window");                   /* dragged, or hidden by anything else */
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX in the timer", GetExceptionCode()); g_dlg = NULL; }
}

/* ------------------------------------------------------------------ chat panel (stream mpchat, owner 2026-12-04)
 * In a session, Enter opens the game's own cheat-code panel with the last chat lines and a chat line under it
 * (MP_DESIGN.md "Chat hotkey" / "Where chat lives"). Enter in the chat line sends and closes, Enter on an empty
 * chat line closes, Esc closes. Cheat codes typed into the cheat field work as stock.
 *
 * The panel IS a cSC3CheatCodeEntryDialog [CONFIRMED, CodeView names, original/retail_2.0.949]:
 *  - stock opens it from the city view's hotkey command 0x28 (Ctrl+Alt+Shift+C, every Apps\Res\Hotkeys\*.IXF row
 *    "1 1 1 67 = ... 40") in SIMSPR DefOnHotKey 0x10049a80: GZCOM class 0x4410c2fc (cSC3COMDirector::AddCls ->
 *    CreatecSC3CheatCodeEntryDialog 0x00411db3, operator new 0xdc + ctor 0x00428338), then cIGZWinMgr::DoModalWin
 *    (vt+0x9c). That modal loop (GZWIND 0x10020971) runs until message 0x700 (GZ message 0xd, FUN_10020b59) arrives
 *    with wParam = the dialog. The dialog posts it with cIGZWinMgr::GZWinMsgPost(0xd, this, result) (vt+0x44,
 *    GZWIND 0x10020f08 = PostMessageA to the game window) on Esc (GZOnKeyDown 0x0042854d), on Enter with an empty
 *    field and after a code that matched with no Shift / Ctrl held (GZOnCommand 0x00428576, Enter = command 9).
 *  - Init 0x004283e4 loads its background (cSC3Buffer 0xc2bf4643 / 0xc2bf3646) into +0xb4 and makes its line input
 *    at (4, 4, 0x134, 0x18), kept at +0xd8 (mpLineInputWindow); the window is 312 x 28.
 * Here the same object is made the same way (ctor 0x00428338 on the exe's operator new), but NOT modal: it is a child
 * of the GZ root like the Multiplayer window, so the city keeps running and keeps its clicks (a modal loop would also
 * nest inside sc3mp's message handling). The object gets a copy of its cGZWin vtable (0x004d12d0, 0x1e8 bytes) with
 * two slots replaced: GZOnCommand (+0x1e0): Enter in the chat line sends, Enter anywhere else runs the stock cheat
 * code (0x00428576); GZOnKeyDown (+0x1ac): Esc closes. The stock close message 0x700 for this window is taken by
 * ui_wndproc and closes the panel instead (outside a modal loop nothing else would consume it).
 * Enter opens the panel only when the engine's keyboard focus window (manager +0x2c) is the city view (SIMSPR vtable
 * +0x676ac, sc3resize KEYFOCUS) and no modal window runs (manager IsModal vt+0xa4): Enter in a dialog, a text field
 * or the Multiplayer window does what it did. The city hotkey tables bind nothing to Enter (VK 13: no row in any
 * Apps\Res\Hotkeys\*.IXF, all 7 languages read 2026-12-04). Outside a session Enter is never touched.
 * Switch: SC3MP_CHATKEY=0 -> Enter is never taken (the panel is not used). */
#define EXE_CHEATDLG     0x00428338   /* cSC3CheatCodeEntryDialog::cSC3CheatCodeEntryDialog */
#define EXE_CHEATDLG_VT  0x004d12d0   /* its cGZWin vtable */
#define EXE_CHEAT_CMD    0x00428576   /* cSC3CheatCodeEntryDialog::GZOnCommand */
#define CHEAT_VT_SIZE    0x1e8        /* cv_vtables.tsv: last slot 0x1e4 (__vecDelDtor) */
#define WM_GZ_ENDMODAL   0x700        /* GZ message 0xd (FUN_10020b59) */
#define CP_W        420
#define CP_LINES    UI_LINES
#define CP_X        0
#define CP_Y        0
enum { ID_CP_CHAT = ID_BASE + 0x80, ID_CP_HINT, ID_CP_LINE0 = ID_BASE + 0x90 };

static BYTE   *g_cp;                         /* the panel (own reference), NULL until the first Enter */
static seen_t  g_seen_cp = { &g_cp };
static void   *g_cp_root;
static DWORD   g_cp_vt[CHEAT_VT_SIZE / 4];
static void   *g_cp_chat;                    /* chat line (cIGZWinLineInput, own reference) */
static void   *g_cp_line[CP_LINES];
static char    g_cp_c_line[CP_LINES][UI_LINE_CH + 8];
static void   *g_cp_prev;                    /* focus window before the panel opened */
static int     g_cp_key = 1;                 /* SC3MP_CHATKEY */
static WNDPROC g_ui_prev;
static DWORD   g_eat_char;                   /* tick of the Enter we took: its WM_CHAR is dropped */
static int     g_eat_up;                     /* ... and its key-up / repeats */

/* the GZ window manager (GZGraphicD+0x6cdb8 -> +0x30, vtable GZWIND+0x2db80) */
static void *win_mgr(void) {
    BYTE *gz = (BYTE *)GetModuleHandleA("GZGraphicD.dll");
    DWORD *w;
    if (!gz || IsBadReadPtr(gz + 0x6cdb8, 4)) return NULL;
    w = *(DWORD **)(gz + 0x6cdb8);
    return (w && !IsBadReadPtr(w, 0x34)) ? (void *)w[0x30 / 4] : NULL;
}

static int cp_visible(void) { return g_cp && (*(DWORD *)(g_cp + 0xa0) & 1); }

static void cp_lines(void) {
    int i;
    if (!g_cp) return;
    __try { for (i = 0; i < CP_LINES; i++) set_caption(g_cp_line[i], g_cp_c_line[i], sizeof(g_cp_c_line[i]), g_lines[i]); }
    __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX updating the chat panel", GetExceptionCode()); }
}

static void cp_close(const char *why) {
    void *mgr = win_mgr();
    if (!g_cp) return;
    show(g_cp, 0);
    if (g_cp_chat) V1(g_cp_chat, 0x58, "");
    /* the keyboard focus goes back where it was (the city view), so the next Enter opens the panel again */
    if (mgr && g_cp_prev && (V1(mgr, 0x2c, g_cp_prev) & 0xff)) V1(mgr, 0x94, g_cp_prev);
    g_cp_prev = NULL;
    mp_log("UI> chat panel closed (%s)", why);
    seen_check(&g_seen_cp, "chat panel");
}

static void cp_send(void) {
    char text[256];
    input_text(g_cp_chat, text, sizeof(text));
    if (!text[0]) { cp_close("Enter on an empty chat line"); return; }
    if (mp_state() == MP_IDLE || mp_state() == MP_ERROR)
        chat_line("", SC3TR(g_es, "mp.no_session", "No hay sesi\xf3n: el mensaje no se envi\xf3", "No session: the message was not sent"));
    else {
        mp_chat(text);
        mp_log("UI> chat panel: sent (%d chars)", lstrlenA(text));
    }
    cp_close("sent");
}

/* the two replaced slots (thiscall, two stack arguments: __fastcall with an unused edx) */
typedef BYTE (__fastcall *CHEATCMD)(BYTE *self, void *edx, DWORD cmd, DWORD win);
static BYTE __fastcall cp_command(BYTE *self, void *edx, DWORD cmd, DWORD win) {
    (void)edx;
    if (cmd == 9) {   /* Enter in a line input (comes with no window: the field is the focus window) */
        void *fw = focus_win();
        __try {
            if (g_cp_chat && fw && fw == (void *)V0(g_cp_chat, 0x0c)) { cp_send(); return 1; }
        } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX sending from the chat panel", GetExceptionCode()); return 1; }
        mp_log("UI> chat panel: Enter in the cheat field -> the game's cheat check");
    }
    return ((CHEATCMD)EXE_CHEAT_CMD)(self, NULL, cmd, win);
}
static BYTE __fastcall cp_keydown(BYTE *self, void *edx, DWORD key, DWORD flags) {
    (void)self; (void)edx; (void)flags;
    if (key == VK_ESCAPE) cp_close("Esc");
    return 1;   /* as stock: the panel takes every key */
}

/* body tile repeated, the cheat field's own background on the top band, a 1 px frame (sc3mp window colours) */
static void cp_compose(int h) {
    void *gfx = ((void *(__cdecl *)(void))(sui() + SUI_COLORS))(), *R = NULL, *top = *(void **)(g_cp + 0xb4), *tile;
    BYTE tmp[0xdc];
    DWORD a[7], fmt[2], *fp;
    LONG tw, th, x, y, r[4], d[4];
    if (!gfx) return;
    memset(tmp, 0, sizeof(tmp));
    body_bg(tmp);                                            /* loads the window body tile into tmp+0xb4 */
    tile = *(void **)(tmp + 0xb4);
    V1(gfx, 0x14, &R);
    if (!R) { if (tile) V0(tile, 0x08); return; }
    fp = (DWORD *)V2(gfx, 0x28, fmt, 0);
    a[0] = CP_W; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (V1(g_cp, 0xf0, 0x100000) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(tc(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) {
        V0(R, 0x08); if (tile) V0(tile, 0x08); mp_log("UI> chat panel: no raster, stock background kept"); return;
    }
    if (tile) {
        tw = (LONG)V0(tile, 0x38); th = (LONG)V0(tile, 0x3c);
        for (y = 0; tw > 0 && th > 0 && y < h; y += th)
            for (x = 0; x < CP_W; x += tw) {
                r[0] = 0; r[1] = 0; r[2] = tw; r[3] = th; d[0] = x; d[1] = y; d[2] = x + tw; d[3] = y + th;
                vc(R, 0x118, 4, (DWORD)tile, (DWORD)r, (DWORD)d, 0, 0);
            }
        V0(tile, 0x08);
    } else { r[0] = 0; r[1] = 0; r[2] = CP_W; r[3] = h; vc(R, 0x7c, 3, col(0xc6, 0xc7, 0xff), (DWORD)r, 0, 0, 0); }
    /* The stock box (312 x 28) is drawn by style 0 from its 72 x 72 tile (logged below): a 4 px bevel, measured in a
       frame dump of the stock box (verify/newcitydlg/fd/k5_typed.png): 2 px #f80000 + 2 px #f88040 on the top / left,
       1 px #804000 + 2 px #800000 on the bottom / right. The panel gets the same bevel around all of it, and the same
       bevel pair as a rule under the cheat field, so it reads as the cheat box grown downwards. */
    if (top) mp_log("UI> chat panel: stock cheat tile %ldx%ld replaced by the drawn bevel", (LONG)V0(top, 0x38), (LONG)V0(top, 0x3c));
    {   DWORD c, red = col(0xf8, 0, 0), org = col(0xf8, 0x80, 0x40), brn = col(0x80, 0x40, 0), dkr = col(0x80, 0, 0);
#define FILL(x0, y0, x1, y1, cc) (c = (cc), r[0] = (x0), r[1] = (y0), r[2] = (x1), r[3] = (y1), vc(R, 0x7c, 3, c, (DWORD)r, 0, 0, 0))
        FILL(0, 0, CP_W, 2, red); FILL(0, 0, 2, h, red);                         /* outer light edge */
        FILL(2, 2, CP_W - 2, 4, org); FILL(2, 2, 4, h - 2, org);                 /* inner light edge */
        FILL(0, h - 2, CP_W, h, dkr); FILL(CP_W - 2, 0, CP_W, h, dkr);           /* outer dark edge */
        FILL(3, h - 3, CP_W - 2, h - 2, brn); FILL(CP_W - 3, 3, CP_W - 2, h - 2, brn);   /* inner dark edge */
        FILL(4, 24, CP_W - 3, 25, brn); FILL(4, 25, CP_W - 2, 27, dkr);          /* rule under the cheat field: the */
        FILL(2, 27, CP_W - 2, 29, red); FILL(4, 29, CP_W - 4, 31, org);          /* box's bottom, then a top edge */
#undef FILL
    }
    *(void **)(g_cp + 0xb4) = R;
    *(DWORD *)(g_cp + 0xd4) = 1;                             /* style 1: blit +0xb4 once (see compose_bg) */
    if (top) V0(top, 0x08);
}

static int cp_build(void) {
    static const BYTE k_ctor[] = { 0x56, 0x8b, 0xf1, 0x6a, 0x00, 0xe8, 0x1f, 0xc9, 0x01, 0x00, 0x83, 0xa6, 0xd8, 0x00, 0x00, 0x00,
                                   0x00, 0xc7, 0x06, 0xd0, 0x12, 0x4d, 0x00 };
    static const BYTE k_cmd[] = { 0xb8, 0x74, 0x40, 0x4c, 0x00, 0xe8 };
    void *rt = root_win(), *cheat;
    BYTE *p;
    LONG *l, y;
    int i, h;
    DWORD txt;
    if (!rt || !sui() || !exe_ok()) { mp_log("UI> chat panel: no root window / SIMUI yet"); return 0; }
    if (memcmp((void *)EXE_CHEATDLG, k_ctor, sizeof(k_ctor)) || memcmp((void *)EXE_CHEAT_CMD, k_cmd, sizeof(k_cmd))) {
        mp_log("UI> chat panel: the cheat dialog is not the anchor build's: no panel");
        return 0;
    }
    g_es = !lstrcmpiA(sc3lang_code(0), "es");
    p = ((BYTE *(__cdecl *)(unsigned))EXE_OPNEW)(0xdc);
    if (!p) return 0;
    memset(p, 0, 0xdc);
    tc(p, (void *)EXE_CHEATDLG, NULL, 0);
    if (*(DWORD *)p != EXE_CHEATDLG_VT) { mp_log("UI> chat panel: vtable 0x%08lX, expected 0x%08lX", *(DWORD *)p, EXE_CHEATDLG_VT); return 0; }
    memcpy(g_cp_vt, (void *)EXE_CHEATDLG_VT, sizeof(g_cp_vt));
    g_cp_vt[0x1ac / 4] = (DWORD)cp_keydown;
    g_cp_vt[0x1e0 / 4] = (DWORD)cp_command;
    *(DWORD *)p = (DWORD)g_cp_vt;
    V4(p, 0xc8, CP_X, CP_Y, CP_X + 312, CP_Y + 28);          /* stock place: the top-left corner (Init sizes it) */
    if (!(V1(rt, 0x34, p) & 0xff)) { mp_log("UI> chat panel: root refused the cheat dialog"); return 0; }
    V0(p, 0x04);                                             /* our own reference */
    g_cp = p;
    g_cp_root = rt;
    V2(p, 0xf4, 0x100, 1);                                   /* draggable, as the Multiplayer window */
    cheat = *(void **)(p + 0xd8);
    g_par = p;
    txt = col(0x31, 0x34, 0x7b);
    add_label(ID_CP_HINT, SC3TR(g_es, "mp.cp_hint", "Esc: cerrar", "Esc: close"), 318, 7, CP_W - 324, col(0x79, 0x7d, 0xb5));
    y = 34;
    for (i = 0; i < CP_LINES; i++, y += 15) g_cp_line[i] = add_label(ID_CP_LINE0 + i, "", 8, y, CP_W - 16, txt);
    y += 4;
    g_cp_chat = add_input(ID_CP_CHAT, "", 200, 4, y, CP_W - 8);
    y += 18 + 6;
    h = (int)y;
    l = (LONG *)(p + 0x80);
    V4(p, 0xc8, l[0], l[1], l[0] + CP_W, l[1] + h);
    cp_compose(h);
    memset(g_cp_c_line, 0, sizeof(g_cp_c_line));
    mp_log("UI> chat panel built: 0x%08lX at [%ld %ld %ld %ld], cheat field 0x%08lX, chat line %s", (DWORD)p, l[0], l[1], l[2], l[3],
           (DWORD)cheat, g_cp_chat ? "ok" : "MISSING");
    return g_cp_chat != NULL;
}

/* Enter in a session with the city view focused: open the panel, focus on the chat line. 1 = the key was taken. */
static int cp_enter(void) {
    int st = mp_state();
    void *mgr, *fw, *rt;
    BYTE *ss;
    if (!g_cp_key || g_ui_off || st == MP_IDLE || st == MP_ERROR || !exe_ok()) return 0;
    mgr = win_mgr();
    fw = focus_win();
    ss = (BYTE *)GetModuleHandleA("SIMSPR.DLL");
    if (!mgr || !fw || !ss || IsBadReadPtr(fw, 4) || *(DWORD *)fw != (DWORD)ss + 0x676ac) return 0;   /* not the city view */
    if (V0(mgr, 0xa4) & 0xff) return 0;                      /* a modal window runs */
    rt = root_win();
    if (g_cp && (rt != g_cp_root || !is_child(rt, g_cp))) {  /* the root dropped it (city load): build anew */
        mp_log("UI> chat panel 0x%08lX no longer in the root: rebuilt", (DWORD)g_cp);
        V0(g_cp, 0x08);
        g_cp = NULL; g_cp_chat = NULL;
    }
    if (!g_cp && !cp_build()) return 0;
    g_cp_prev = fw;
    { void *cheat = *(void **)(g_cp + 0xd8); if (cheat) V1(cheat, 0x58, ""); }
    V1(g_cp_chat, 0x58, "");
    cp_lines();
    show(g_cp, 1);
    V0(g_cp, 0x50);                                          /* PullToFront */
    V1(mgr, 0x94, V0(g_cp_chat, 0x0c));                      /* GZSetFocus: the chat line */
    V0(g_cp, 0x154);
    mp_log("UI> chat panel opened (Enter in the city, state %d)", st);
    return 1;
}

static void cp_timer(void) {
    __try {
        if (g_cp && !is_child(root_win(), g_cp)) {           /* a city load dropped the root's children */
            mp_log("UI> chat panel left the root (city change): rebuilt on the next Enter");
            V0(g_cp, 0x08);
            g_cp = NULL; g_cp_chat = NULL; g_cp_prev = NULL; g_seen_cp.vis = 0;
        } else if (cp_visible() && (mp_state() == MP_IDLE)) cp_close("the session ended");
        seen_check(&g_seen_cp, "chat panel");                /* dragged, or closed by the stock cheat check */
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX in the chat panel timer", GetExceptionCode()); g_cp = NULL; }
}

static LRESULT CALLBACK ui_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KEYDOWN && wp == VK_RETURN) {
        if (g_eat_up) return 0;                              /* auto-repeat of the Enter that opened the panel */
        if (GetKeyState(VK_MENU) >= 0 && GetKeyState(VK_CONTROL) >= 0 && !(lp & 0x40000000)) {
            int took = 0;
            __try { took = cp_enter(); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("UI> fault 0x%08lX opening the chat panel", GetExceptionCode()); }
            if (took) { g_eat_char = GetTickCount() | 1; g_eat_up = 1; return 0; }
        }
    } else if (m == WM_CHAR && wp == '\r' && g_eat_char) {
        DWORD t = g_eat_char;
        g_eat_char = 0;
        if (GetTickCount() - t < 2000) return 0;             /* the Enter's own character, made by TranslateMessage */
    } else if (m == WM_KEYUP && wp == VK_RETURN && g_eat_up) {
        g_eat_up = 0;
        return 0;
    } else if (m == WM_GZ_ENDMODAL && g_cp && (BYTE *)wp == g_cp) {
        __try { cp_close(lp ? "the game took a cheat code" : "the game closed it"); } __except (EXCEPTION_EXECUTE_HANDLER) { }
        return 0;
    }
    return CallWindowProcA(g_ui_prev, h, m, wp, lp);
}

/* ------------------------------------------------------------------ entry points */
/* tests (mpwinclose): control line "uiclose" = the Close button, on the next timer tick */
void __cdecl mp_ui_close(void) { g_ui_close_req = 1; mp_log("UI> close requested"); }

__declspec(dllexport) void __cdecl mp_ui_open(void) {
    /* any caller (sc3resize's click handlers run inside a modal dialog's close): open on the next timer tick */
    g_ui_open_req = 1;
    mp_log("UI> open requested");
}

void mp_ui_attach(HWND game_window) {
    char v[16];
    g_ui_hwnd = game_window;
    g_es = !lstrcmpiA(sc3lang_code(0), "es");
    if (GetEnvironmentVariableA("SC3MP_UI", v, sizeof(v)) && v[0] == '0') g_ui_off = 1;
    if (GetEnvironmentVariableA("SC3MP_UI_TICKER", v, sizeof(v)) && v[0] == '0') g_ui_ticker = 0;
    if (GetEnvironmentVariableA("SC3MP_CHATKEY", v, sizeof(v)) && v[0] == '0') g_cp_key = 0;
    if (g_ui_off) { mp_log("UI> off (SC3MP_UI=0)"); return; }
    mp_on_event(on_event);
    if (g_cp_key && !g_ui_prev) {   /* chat panel: Enter in a session (outermost subclass: sc3mp.c calls this from its own) */
        g_ui_prev = (WNDPROC)SetWindowLongA(game_window, GWL_WNDPROC, (LONG)ui_wndproc);
        mp_log("UI> chat key: Enter opens the chat panel in a session (SC3MP_CHATKEY=0 turns it off)%s", g_ui_prev ? "" : ": subclass FAILED");
        if (!g_ui_prev) g_cp_key = 0;
    }
    if (!SetTimer(game_window, TIMER_ID, TIMER_MS, ui_timer)) mp_log("UI> SetTimer failed (%lu)", GetLastError());
    g_ui_attached = 1;
    if (GetEnvironmentVariableA("SC3MP_UI_OPEN", v, sizeof(v)) && v[0] == '1') g_ui_open_req = 1;
    mp_log("UI> attached to window 0x%08lX%s%s", (DWORD)game_window, g_ui_ticker ? "" : ", no ticker", g_ui_open_req ? ", opens at once (SC3MP_UI_OPEN=1)" : "");
}

void mp_ui_detach(void) {
    if (g_ui_attached && g_ui_hwnd) KillTimer(g_ui_hwnd, TIMER_ID);
    g_ui_attached = 0;
}
