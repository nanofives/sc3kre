/* ======================================================================================================== ZOOMKEEP
 * (child zoomkeep 2026-12-05, owner: "when zooming in/out the selected piece gets deselected and goes back to the default
 * cursor"). #included by sc3resize.c after ROTPLACE. Evidence: verify/zoomkeep/RESULTS.md.
 *
 * What the owner sees is not a lost tool. Measured with posted input, stock (sc3winonly only) and mods alike, every tool
 * kind (bulldoze, zones, network, terrain, query, plop) and every zoom path (numpad + / -, the minimap buttons, the main
 * keyboard + / - of ZOOMKEYS, the CITYZOOM x2 step): the city view's tool (view +0x228) is the same object with the same
 * key before and after, and the handler id (+0x220) stays 4. What changes is the cursor: ZoomIn / ZoomOut
 * (cISC3WinCityView vt+0x24 = SIMSPR 0x10042d8a, vt+0x28 = 0x10042f27) open a cRZAutoCursor(0xe) and set +0x108 = 0xe, and
 * after its destructor the game thread's cursor (GetCursor) is the system ARROW, measured right after every zoom. The tool
 * cursor id is put back in +0x108 by vt+0x5c, but the tool's cursor, its footprint highlight and the cost label only come
 * back with the next WM_MOUSEMOVE, so with the mouse held still (zooming by keyboard) the tool looks dropped.
 *
 * Fix: after a zoom with a tool in the view, post one WM_MOUSEMOVE at the last point the window got a move at, the same
 * message a 0-pixel mouse move makes. Measured: one posted move at the same point brings back the tool cursor and the
 * label. It goes through the window procedure like a real move (HUDSCALE / CITYZOOM map it), so the tool sees its usual
 * view point. A CITYZOOM step (zoom 4 <-> x2 / x3) resizes the view after the zoom call, from the poll: a second move is
 * posted once that resize changed the factor, so the highlight lands on the cell under the cursor at the new factor.
 * Only while the real cursor is over the game window (WindowFromPoint), so a zoom key pressed with the mouse elsewhere
 * posts nothing; SC3RESIZE_ZOOMKEEP=2 drops that check (posted-input tests, where the real cursor is not on the game).
 * The tool, its TAB rotation (ROTPLACE keys it on the tool object) and its look are untouched: nothing here touches the
 * tool. Camera rotation (vt+0x2c / +0x30) has the same stock cursor reset and is left as is (not reported).
 * Switch: sc3resize.ini [view] zoomkeep=0 or SC3RESIZE_ZOOMKEEP=0: stock. */
static int    g_zk = 1;
static LPARAM g_zk_lp;              /* last client point a WM_MOUSEMOVE brought (raw, before HUDSCALE / CITYZOOM) */
static int    g_zk_haslp;
static LONG   g_zk_n, g_zk_sn;      /* log lines: zooms, steps (20 each) */
typedef void (__fastcall *ZK_ZOOM)(void *, void *, int);
static ZK_ZOOM g_zk_in_orig, g_zk_out_orig;

static void zk_note_move(LPARAM lp) {   /* rz_wndproc, every WM_MOUSEMOVE before any mapping */
    if (g_hs_last_ok && lp == g_hs_last_out) return;   /* HUDSCALE's own native point coming back (REPOST) */
    g_zk_lp = lp; g_zk_haslp = 1;
}

static void zk_post(BYTE *view, const char *why) {
    POINT pt;
    HWND under;
    WPARAM wp = 0;
    if (!g_zk || !g_hwnd || !g_zk_haslp) return;
    if (!view || IsBadReadPtr(view, 0x22c) || !*(BYTE **)(view + 0x228)) return;   /* no tool: the arrow is right */
    if (g_zk != 2) {
        if (!GetCursorPos(&pt)) return;
        under = WindowFromPoint(pt);
        if (under != g_hwnd && !IsChild(g_hwnd, under)) return;
    }
    if (GetKeyState(VK_LBUTTON) < 0) wp |= MK_LBUTTON;
    if (GetKeyState(VK_RBUTTON) < 0) wp |= MK_RBUTTON;
    if (GetKeyState(VK_SHIFT) < 0) wp |= MK_SHIFT;
    if (GetKeyState(VK_CONTROL) < 0) wp |= MK_CONTROL;
    PostMessageA(g_hwnd, WM_MOUSEMOVE, wp, g_zk_lp);
    if (InterlockedIncrement(why[5] == 's' ? &g_zk_sn : &g_zk_n) <= 20)   /* "zoom step" vs "zoom in" / "zoom out" */
        logf("ZOOMKEEP> %s: move posted at (%d,%d) so the tool's cursor and preview come back", why,
             (int)(short)LOWORD(g_zk_lp), (int)(short)HIWORD(g_zk_lp));
}

static void __fastcall zk_zoom_in(void *self, void *edx, int a) { (void)edx; g_zk_in_orig(self, NULL, a); zk_post((BYTE *)self, "zoom in"); }
static void __fastcall zk_zoom_out(void *self, void *edx, int a) { (void)edx; g_zk_out_orig(self, NULL, a); zk_post((BYTE *)self, "zoom out"); }

/* the city view (SIMGEOM FUN_1001be16 -> view, SIMSPR vtable +0x67894), for the step's second move */
static BYTE *zk_view(void) {
    HMODULE geom = GetModuleHandleA("SIMGEOM.DLL"), spr = GetModuleHandleA("SIMSPR.DLL");
    BYTE *vw;
    if (!geom || !spr) return NULL;
    __try {
        vw = ((BYTE *(__cdecl *)(void))((BYTE *)geom + 0x1be16))();
        if (!vw || IsBadReadPtr(vw, 0x22c) || *(DWORD *)vw != (DWORD)spr + 0x67894) return NULL;
        return vw;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}

static void zk_slot(HMODULE ss, DWORD off, DWORD want, void *wrap, ZK_ZOOM *orig, const char *name) {
    DWORD *slot = (DWORD *)((BYTE *)ss + off), old, cur;
    cur = IsBadReadPtr(slot, 4) ? 0 : *slot;
    if (cur != (DWORD)ss + want) { logf("--- ZOOMKEEP: city view %s slot is 0x%08lX, not SIMSPR+0x%lx - not wrapped", name, cur, want); return; }
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return;
    *orig = (ZK_ZOOM)cur;
    if ((DWORD)InterlockedCompareExchange((LONG volatile *)slot, (LONG)(DWORD)wrap, (LONG)cur) != cur) *orig = NULL;
    (void)0; /* no restore (task onramp): a restore can land mid-write in another mod on the same page */
}

static void zk_install(HMODULE ss) {
    char v[8], ip[MAX_PATH];
    ho_ini_path(ip, sizeof(ip));
    g_zk = GetPrivateProfileIntA("view", "zoomkeep", 1, ip);
    if (GetEnvironmentVariableA("SC3RESIZE_ZOOMKEEP", v, sizeof(v))) g_zk = atoi(v);
    if (!g_zk) { logf("--- ZOOMKEEP: off (SC3RESIZE_ZOOMKEEP=0 / [view] zoomkeep=0)"); return; }
    /* cISC3WinCityView vtable SIMSPR+0x67894: +0x24 ZoomIn = 0x10042d8a, +0x28 ZoomOut = 0x10042f27 (hotkeys 41/42 and the
       minimap buttons call these) */
    zk_slot(ss, 0x67894 + 0x24, 0x42d8a, (void *)zk_zoom_in, &g_zk_in_orig, "ZoomIn");
    zk_slot(ss, 0x67894 + 0x28, 0x42f27, (void *)zk_zoom_out, &g_zk_out_orig, "ZoomOut");
    logf("--- ZOOMKEEP: %s (after a zoom with a tool, one move at the mouse point brings back its cursor and preview%s)",
         g_zk_in_orig && g_zk_out_orig ? "on" : "PARTIAL", g_zk == 2 ? "; test mode 2: no cursor-over-window check" : "");
}
