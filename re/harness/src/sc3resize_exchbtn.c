/* ======================================================================================================== EXCHBTN
 * (child exchbtn 2026-12-02, Simtropolis feedback, NicoMT 2026-11-29: "the Building Exchange button is dead since the
 * servers closed. Hide it, or better, link it to the SC3K Exchange on Simtropolis"). #included by sc3resize.c after
 * sc3resize_rcibars.c (it uses rcb_newraster and chains after RCIBARS' Init wrap). Evidence: re/sessions/STATUS_exchbtn.md.
 *
 * The button [CONFIRMED, SIMUI decomp + PE vtable]:
 *  - It is the globe tab on top of the RCI meter (SIMUI class vtable 0x100ab274), window id 0x7d1, image 0x52fb06f0,
 *    tooltip SEStringsUI 0x41f2625 #400 "Visit SimCity Exchange" (Spanish "Visitar Bolsa de SimCity"). Made by the RCI
 *    Init vt+0x24 = 0x10064b08 with the widget factory FUN_10085065 vt+0x30(0x7d1, caption, image, rect, 0). It is the
 *    only place: the main menu (cSC3MainMenu::Init SC3U 0x0043a8b9) has 8 buttons 0x712bf5be..c5, none of them a link.
 *  - Its click reaches the RCI DoMessage vt+0x0c = 0x10065303 as message {3, 1, 0x7d1}: a confirm box (#400 / #505
 *    "SimCity will now open your web browser and connect to SimCity.com"), an "are you online" box when
 *    cSC3Internet::IsConnected (vt+0x18) says no (#506), a "no browser" box when IsExternalBrowserAvailable (vt+0x60)
 *    says no (#507), then cSC3Internet::GetCityExchangeURL (vt+0x68, SC3U 0x00417570) = a file:// URL of the local
 *    Res\Text\<language>\Publish.html, opened with cSC3Internet::ViewExternalBrowser (vt+0x5c, SC3U 0x004174dc ->
 *    ::ViewExternalBrowser 0x00412f0e: ShellExecuteA(0, "open", url, 0, 0, 1), then the game window is minimised).
 *    Publish.html is a "you must be online" page whose CONTINUE link is http://www.simcity.com/<lang>/exchange/ (dead).
 *
 * This block wraps the RCI DoMessage (vt+0x0c) and Init (vt+0x24, chained after RCIBARS). What the button does is one
 * row of k_exb_act (below): the ini value, the env number, the mods page radio and the tooltip all come from that table,
 * so another action (owner: maybe a multiplayer entry later, re/analysis/MULTIPLAYER_PLAN.md) is one more row with
 * kind EXB_K_FN and its function. Rows today:
 *   simtropolis (1, default): kind EXB_K_URL, the click opens the row's fixed https URL (ShellExecuteA "open" on a
 *       worker thread, no confirm box, the game window is not minimised); the tooltip names Simtropolis.
 *   hide (2): kind EXB_K_HIDE, the button window is hidden and its globe tab art is cleared from the RCI raster
 *       (rows 0..RCB_TOP-1 replaced by the keyed column 0, the stock art kept aside to undo it live).
 *   stock (0): kind EXB_K_STOCK, the game's own button, tooltip and click.
 * sc3resize.ini [interface] exchange_button=<row name> (the mods page row writes it, applied at once on OK).
 * SC3RESIZE_EXCHBTN=<row number or name> overrides the ini (0 also skips the hooks). SC3RESIZE_EXCHBTN_TEST=1: a URL
 * row only logs the URL (tests).
 * Landing page: "SimCity 3000 Files", category 41, sub-categories 42 "SC3K Maxis Files" and 43 "SC3K Cities & Maps"
 * (Simtropolis' own category list as indexed by a web search 2026-12-02; the brief's /56-simcity-3000/ is "not found"
 * per the orchestrator). Simtropolis refuses automated fetches (403), so the page itself was not loaded from here. */
#define EXB_ID     0x7d1u
#define EXB_IID_BTN 0x8810u            /* cIGZWinBtn (pp_read_box uses it; IsChecked at +0x38 per CodeView) */
#define EXB_URL_SIMTROPOLIS "https://community.simtropolis.com/files/category/41-simcity-3000-files/"
enum { EXB_K_STOCK, EXB_K_URL, EXB_K_HIDE, EXB_K_FN };
typedef struct {
    int num;              /* SC3RESIZE_EXCHBTN value; 0 = stock (also: no hooks when set in the env) */
    const char *ini;      /* sc3resize.ini [interface] exchange_button value */
    int kind;             /* EXB_K_* */
    const char *url;      /* EXB_K_URL: a fixed https URL, nothing else is ever passed to ShellExecute */
    void (*fn)(void);     /* EXB_K_FN: run on the game thread at the click */
    SC3TXT label;         /* the mods page radio */
    SC3TXT tip;           /* the button's tooltip (key NULL: keep the game's) */
} EXB_ACT;
/* MPUI (child mpui 2026-12-03, multiplayer round): the "multiplayer" row opens sc3mp.dll's Multiplayer window through
   its export mp_ui_open (sc3mp_ui.c; it opens on sc3mp's next 250 ms tick, so it is safe from any click handler).
   SC3RESIZE_MPUI=0: no row on the mods page, no "Multijugador..." button, an ini value "multiplayer" reads as stock.
   The row is the LAST of k_exb_act so dropping it leaves the radio ids of the others unchanged. */
static int g_mpui = 1;   /* declared earlier in sc3resize.c (tentative), set here */
static int mpui_open(void) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    void (__cdecl *f)(void) = m ? (void (__cdecl *)(void))GetProcAddress(m, "mp_ui_open") : NULL;
    if (!f) { logf("MPUI> sc3mp.dll %s: no Multiplayer window", m ? "has no mp_ui_open" : "is not loaded"); return 0; }
    f();
    logf("MPUI> Multiplayer window requested");
    return 1;
}
static void exb_mp_open(void) { mpui_open(); }

static const EXB_ACT k_exb_act[] = {   /* mods page order; add a row for a new action (the page row fits 3: the widest radio sets the slot) */
    { 1, "simtropolis", EXB_K_URL, EXB_URL_SIMTROPOLIS, NULL, { SC3KEY("resize.exb_site"), "Simtropolis ", "Simtropolis " },
      { SC3KEY("resize.exb_tip"), "Visitar la Bolsa de SimCity 3000 en Simtropolis", "Visit the SimCity 3000 Exchange on Simtropolis" } },
    { 2, "hide",        EXB_K_HIDE,  NULL, NULL, { SC3KEY("resize.exb_hide"),  "Ocultar",  "Hide" },  { NULL, NULL, NULL } },
    { 0, "stock",       EXB_K_STOCK, NULL, NULL, { SC3KEY("resize.exb_stock"), "Original", "Stock" }, { NULL, NULL, NULL } },
    { 3, "multiplayer", EXB_K_FN,    NULL, exb_mp_open, { SC3KEY("resize.exb_mp"), "Multijugador", "Multiplayer" },
      { SC3KEY("resize.exb_mp_tip"), "Multijugador: hospedar una partida o unirse a una", "Multiplayer: host a game or join one" } } };
#define EXB_N_ALL ((int)(sizeof(k_exb_act) / sizeof(k_exb_act[0])))
#define EXB_N (g_mpui ? EXB_N_ALL : EXB_N_ALL - 1)   /* MPUI off: the multiplayer row (last) does not exist */
static int   g_exb = 1, g_exb_env = -1, g_exb_test, g_exb_on, g_exb_explicit, g_exb_defdone;
static void *g_exb_msg_orig, *g_exb_init_orig;
static DWORD g_exb_last;               /* tick of the last browser open (a double click opens one tab) */
static char  g_exb_tip0[160];          /* the stock tooltip text, read from the button before the first change */
static int   g_exb_tip0_ok;
static void *g_exb_tab;                /* hide: the stock tab rows of the RCI raster kept aside (own reference) */
static void *g_exb_tab_rci;            /* the RCI those rows belong to */
static LONG  g_exb_tab_w;

/* the row of action number m (the stock row when no row has it) */
static const EXB_ACT *exb_act(int m) {
    int i;
    for (i = 0; i < EXB_N; i++) if (k_exb_act[i].num == m) return &k_exb_act[i];
    for (i = 0; i < EXB_N; i++) if (k_exb_act[i].kind == EXB_K_STOCK) return &k_exb_act[i];
    return &k_exb_act[0];
}
static const char *exb_name(int m) { return exb_act(m)->ini; }

/* a row name or number -> its number, -1 when no row has it */
static int exb_parse(const char *v) {
    int i;
    if (!v || !v[0]) return -1;
    for (i = 0; i < EXB_N; i++)
        if (!lstrcmpiA(v, k_exb_act[i].ini) || (v[0] >= '0' && v[0] <= '9' && atoi(v) == k_exb_act[i].num)) return k_exb_act[i].num;
    return -1;
}

/* DllMain: ini, then the env (which also decides whether the hooks go in at all) */
static void exb_config(void) {
    char p[MAX_PATH], v[32];
    int m;
    ho_ini_path(p, sizeof(p));
    GetPrivateProfileStringA("interface", "exchange_button", "", v, sizeof(v), p);
    if ((m = exb_parse(v)) >= 0) { g_exb = m; g_exb_explicit = 1; }
    if (GetEnvironmentVariableA("SC3RESIZE_EXCHBTN", v, sizeof(v)) && (m = exb_parse(v)) >= 0) { g_exb = g_exb_env = m; g_exb_explicit = 1; }
    if (GetEnvironmentVariableA("SC3RESIZE_EXCHBTN_TEST", v, sizeof(v))) g_exb_test = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_MPUI", v, sizeof(v)) && v[0] == '0') g_mpui = 0;   /* MPUI */
    if (!g_mpui && g_exb == 3) g_exb = 0;
}

/* MPDEFAULT (child mpdecide 2026-12-03, owner decision): with no explicit choice (ini value or env) the globe opens the
   Multiplayer window when sc3mp.dll is loaded; without it the default stays Simtropolis. Decided once, lazily, because
   sc3mp.dll loads after sc3resize.dll (exb_config runs in DllMain). SC3RESIZE_MPDEFAULT=0 keeps Simtropolis. */
static void exb_resolve_default(void) {
    char v[8];
    if (g_exb_defdone) return;
    g_exb_defdone = 1;
    if (g_exb_explicit || !g_mpui) return;
    if (GetEnvironmentVariableA("SC3RESIZE_MPDEFAULT", v, sizeof(v)) && v[0] == '0') return;
    if (GetModuleHandleA("sc3mp.dll")) { g_exb = 3; logf("EXCHBTN> no explicit choice and sc3mp.dll is loaded: default = multiplayer"); }
}

static DWORD WINAPI exb_open_thread(LPVOID arg) {
    const char *url = (const char *)arg;
    typedef HRESULT (WINAPI *CO_INIT)(LPVOID, DWORD);
    typedef void (WINAPI *CO_UNINIT)(void);
    typedef HINSTANCE (WINAPI *SH_EXEC)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    HMODULE ole = LoadLibraryA("ole32.dll"), sh = LoadLibraryA("shell32.dll");
    CO_INIT ci = ole ? (CO_INIT)GetProcAddress(ole, "CoInitializeEx") : NULL;
    CO_UNINIT cu = ole ? (CO_UNINIT)GetProcAddress(ole, "CoUninitialize") : NULL;
    SH_EXEC se = sh ? (SH_EXEC)GetProcAddress(sh, "ShellExecuteA") : NULL;
    int com = ci && ci(NULL, 0x2 | 0x4) >= 0;   /* COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE, as MSDN asks for ShellExecute */
    INT_PTR r = se ? (INT_PTR)se(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL) : 0;
    logf("EXCHBTN> ShellExecuteA(open, %s) = %ld (%s)", url, (long)r, r > 32 ? "browser started" : "failed");
    if (com && cu) cu();
    return 0;
}

static void exb_open(const char *url) {   /* url: a k_exb_act string literal (lives for the process) */
    DWORD now = GetTickCount();
    HANDLE t;
    if (!url || _strnicmp(url, "https://", 8)) { logf("EXCHBTN> not a fixed https URL: nothing opened"); return; }
    if (g_exb_last && now - g_exb_last < 2000) { logf("EXCHBTN> click again within 2 s: ignored"); return; }
    g_exb_last = now;
    if (g_exb_test) { logf("EXCHBTN> click: would open %s (SC3RESIZE_EXCHBTN_TEST=1, no browser)", url); return; }
    if ((t = CreateThread(NULL, 0, exb_open_thread, (LPVOID)url, 0, NULL)) != NULL) CloseHandle(t);
    else logf("EXCHBTN> no thread for the browser: nothing opened");
}

typedef DWORD (__fastcall *EXB_MSG)(void *, void *, int *);
static DWORD __fastcall exb_msg(void *self, void *edx, int *m) {
    const EXB_ACT *a = exb_act(g_exb);
    if (a->kind != EXB_K_STOCK && m && !IsBadReadPtr(m, 12) && m[0] == 3 && m[1] == 1 && (DWORD)m[2] == EXB_ID) {
        logf("EXCHBTN> globe button clicked (mode %s): stock confirm / SimCity.com flow skipped", a->ini);
        if (a->kind == EXB_K_URL) exb_open(a->url);
        else if (a->kind == EXB_K_FN && a->fn) a->fn();
        return 1;
    }
    return ((EXB_MSG)g_exb_msg_orig)(self, edx, m);
}

/* the button's cIGZWinBtn (own reference) or NULL */
static void *exb_btn(void *rci) {
    void *b = NULL;
    if (!(ho_v(rci, 0x80, 3, EXB_ID, EXB_IID_BTN, (DWORD)&b, 0, 0) & 0xff)) return NULL;
    return b;
}

static void exb_settip(void *b, const char *t) {
    BYTE s[0x20];
    ho_str(s, t);
    ho_v(b, 0x8c, 1, (DWORD)s, 0, 0, 0, 0);   /* SetTipText */
    ho_str_free(s);
}

/* Hide: rows [0, RCB_TOP) of the RCI raster +0xa8 = the globe tab plate (rcibars measured them in a frame dump). Each
   column there gets column 0 (keyed: outside the tab), copied with the key bits masked so the key pixels themselves
   are copied (the rcibars recipe, GZGraphicD 0x10018c58 passes the source flags +0xdc to Blt). The stock rows go to
   g_exb_tab first, so showing the button again puts them back without reopening the city. */
static int exb_keybits(void *R, DWORD *ofl, int mask) {
    BYTE *os = *(BYTE **)((BYTE *)R + 0x44);
    if (!os || IsBadWritePtr(os, 0xe0) || *(DWORD *)os != (DWORD)GetModuleHandleA("GZGraphicD.dll") + GZ_RVA_VT_SURFACE) return 0;
    if (mask) { *ofl = *(DWORD *)(os + 0xdc); *(DWORD *)(os + 0xdc) = *ofl & ~0x18000u; }
    else *(DWORD *)(os + 0xdc) = *ofl;
    return 1;
}

static void exb_cp(void *dst, void *src, LONG sx0, LONG sy0, LONG sx1, LONG sy1, LONG dx0, LONG dy0) {
    LONG s[4], d[4];
    s[0] = sx0; s[1] = sy0; s[2] = sx1; s[3] = sy1; d[0] = dx0; d[1] = dy0; d[2] = dx0 + sx1 - sx0; d[3] = dy0 + sy1 - sy0;
    ho_v(dst, 0x118, 4, (DWORD)src, (DWORD)s, (DWORD)d, 0, 0);
}

static void exb_tab_art(BYTE *rci, int hide) {
    void *R = *(void **)(rci + 0xa8);
    LONG W, H, k;
    DWORD f1, f2;
    if (!R) return;
    W = (LONG)ho_v(R, 0x38, 0, 0, 0, 0, 0, 0); H = (LONG)ho_v(R, 0x3c, 0, 0, 0, 0, 0, 0);
    if (H != RCB_NATH || (W != RCB_NATW && W != RCB_NATW + RCB_EXTRA)) { logf("EXCHBTN> RCI art %ldx%ld unknown: tab art left alone", W, H); return; }
    if (g_exb_tab && g_exb_tab_rci != rci) { ho_v(g_exb_tab, 0x08, 0, 0, 0, 0, 0, 0); g_exb_tab = NULL; }   /* another city's RCI */
    if (hide) {
        if (g_exb_tab) return;   /* already cleared */
        if (!(g_exb_tab = rcb_newraster(rci, W, RCB_TOP))) { logf("EXCHBTN> no raster to keep the tab: tab art left"); return; }
        if (!exb_keybits(R, &f1, 1)) { ho_v(g_exb_tab, 0x08, 0, 0, 0, 0, 0, 0); g_exb_tab = NULL; logf("EXCHBTN> RCI surface not the known class: tab art left"); return; }
        exb_cp(g_exb_tab, R, 0, 0, W, RCB_TOP, 0, 0);                  /* keep the stock rows */
        for (k = 1; k < W; k++) exb_cp(R, R, 0, 0, 1, RCB_TOP, k, 0);  /* column 0 over the tab */
        exb_keybits(R, &f1, 0);
        g_exb_tab_rci = rci; g_exb_tab_w = W;
        logf("EXCHBTN> globe tab art cleared (rows 0..%d of the %ldx%ld RCI raster)", RCB_TOP - 1, W, H);
    } else {
        if (!g_exb_tab || g_exb_tab_w != W) return;
        if (exb_keybits(g_exb_tab, &f2, 1)) { exb_cp(R, g_exb_tab, 0, 0, W, RCB_TOP, 0, 0); exb_keybits(g_exb_tab, &f2, 0); }
        ho_v(g_exb_tab, 0x08, 0, 0, 0, 0, 0, 0); g_exb_tab = NULL;
        logf("EXCHBTN> globe tab art put back");
    }
    ho_v(rci, 0x154, 0, 0, 0, 0, 0, 0);   /* invalidate */
}

/* the current mode on this RCI: tooltip, visibility, tab art */
static void exb_apply(BYTE *rci, const char *why) {
    const EXB_ACT *act = exb_act(g_exb);
    int es = ho_spanish();
    void *w = (void *)ho_v(rci, 0x78, 1, EXB_ID, 0, 0, 0, 0), *b;
    LONG *a;
    if (!w || IsBadReadPtr(w, 0xa4)) { logf("EXCHBTN> %s: RCI 0x%08lX has no 0x7d1 button", why, (DWORD)rci); return; }
    if ((b = exb_btn(rci)) != NULL) {
        if (!g_exb_tip0_ok) {   /* the stock text, once (cIGZString: begin +4, end +8) */
            BYTE s[0x20];
            const char *tb, *te;
            ho_str(s, NULL);
            if (ho_v(b, 0x90, 1, (DWORD)s, 0, 0, 0, 0) & 0xff) {
                tb = *(const char **)(s + 4); te = *(const char **)(s + 8);
                if (tb && te >= tb && te - tb < (int)sizeof(g_exb_tip0) && !IsBadReadPtr(tb, (UINT_PTR)(te - tb) + 1)) {
                    memcpy(g_exb_tip0, tb, te - tb); g_exb_tip0[te - tb] = 0; g_exb_tip0_ok = 1;
                }
            }
            ho_str_free(s);
        }
        if (act->tip.key) exb_settip(b, sc3lang_txt(es, &act->tip));
        else if (g_exb_tip0_ok) exb_settip(b, g_exb_tip0);
        ho_v(b, 0x08, 0, 0, 0, 0, 0, 0);
    }
    ho_v(w, 0xf4, 2, 1, act->kind == EXB_K_HIDE ? 0 : 1, 0, 0, 0);   /* visible flag (mp_vis) */
    __try { exb_tab_art(rci, act->kind == EXB_K_HIDE); } __except (EXCEPTION_EXECUTE_HANDLER) { logf("EXCHBTN> fault 0x%08lX in the tab art", GetExceptionCode()); }
    a = (LONG *)((BYTE *)w + 0x14);
    logf("EXCHBTN> %s: mode %s, button 0x7d1 abs [%ld %ld %ld %ld] %s, tooltip \"%s\"", why, act->ini, a[0], a[1], a[2], a[3],
         (*(DWORD *)((BYTE *)w + 0xa0) & 1) ? "visible" : "hidden", act->tip.key ? sc3lang_txt(es, &act->tip) : g_exb_tip0_ok ? g_exb_tip0 : "?");
}

typedef DWORD (__fastcall *EXB_FN0)(void *);
static DWORD __fastcall exb_init(void *self) {
    DWORD r = ((EXB_FN0)g_exb_init_orig)(self);
    if ((r & 0xff) && g_exb) {
        __try { exb_apply((BYTE *)self, "RCI Init"); }
        __except (EXCEPTION_EXECUTE_HANDLER) { logf("EXCHBTN> fault 0x%08lX after the RCI Init", GetExceptionCode()); }
    }
    return r;
}

/* the live RCI (the rz_repaint_rci finder), NULL when no city is up */
static BYTE *exb_find_rci(void) {
    DWORD sui = (DWORD)GetModuleHandleA("SIMUI.DLL"), gz = (DWORD)GetModuleHandleA("GZGraphicD.dll");
    DWORD *w, *sk;
    void *rt;
    int budget = 3000;
    if (!sui || !gz || IsBadReadPtr((void *)(gz + 0x6cdb8), 4)) return NULL;
    w = *(DWORD **)(gz + 0x6cdb8);
    sk = (w && !IsBadReadPtr(w, 0x34)) ? (DWORD *)w[0x30 / 4] : NULL;
    rt = (sk && !IsBadReadPtr(sk, 0x3c)) ? (void *)sk[0x38 / 4] : NULL;
    return rt ? (BYTE *)rz_find_by_vt(rt, sui + 0xab274, 0, &budget) : NULL;
}

/* the mods page: save, and apply to the RCI that is up (if the hooks are in) */
static void exb_set(int m) {
    char p[MAX_PATH];
    BYTE *rci;
    if (exb_parse(exb_name(m)) != m) return;   /* not a row number */
    ho_ini_path(p, sizeof(p));
    WritePrivateProfileStringA("interface", "exchange_button", exb_name(m), p);
    if (g_exb_env >= 0) logf("EXCHBTN> saved %s; SC3RESIZE_EXCHBTN=%d in the environment wins at the next start", exb_name(m), g_exb_env);
    g_exb = m;
    if (!g_exb_on) { logf("EXCHBTN> saved %s for the next start (hooks not in this run)", exb_name(m)); return; }
    __try { if ((rci = exb_find_rci()) != NULL) exb_apply(rci, "mods page"); else logf("EXCHBTN> saved %s (no city up)", exb_name(m)); }
    __except (EXCEPTION_EXECUTE_HANDLER) { logf("EXCHBTN> fault 0x%08lX applying from the mods page", GetExceptionCode()); }
}

static void exb_install(HMODULE suim) {
    DWORD sui = (DWORD)suim, old, *sm, *si;
    if (!sui) return;
    exb_resolve_default();
    if (g_exb_env == 0) { logf("EXCHBTN> off (SC3RESIZE_EXCHBTN=0): the stock SimCity Exchange button"); return; }
    sm = (DWORD *)(sui + 0xab274 + 0x0c);
    si = (DWORD *)(sui + 0xab274 + 0x24);
    /* DoMessage must be the stock 0x10065303; Init may already be RCIBARS' wrapper (installed just before) */
    if (IsBadReadPtr(sm, 4) || IsBadReadPtr(si, 4) || *sm != sui + 0x65303 ||
        (*si != sui + 0x64b08 && *si != (DWORD)rcb_init)) {
        logf("EXCHBTN> RCI vtable slots +0x0c / +0x24 are %08lX / %08lX, not 0x10065303 / 0x10064b08 (or RCIBARS): off", *sm, *si);
        return;
    }
    if (!VirtualProtect(sm, 0x1c, PAGE_EXECUTE_READWRITE, &old)) return;
    g_exb_msg_orig = (void *)*sm;
    g_exb_init_orig = (void *)*si;
    InterlockedExchange((LONG volatile *)sm, (LONG)(DWORD)exb_msg);
    InterlockedExchange((LONG volatile *)si, (LONG)(DWORD)exb_init);
    g_exb_on = 1;   /* no restore (task onramp): a restore can land mid-write in another mod on the same page */
    logf("EXCHBTN> on: RCI DoMessage (vt+0x0c) and Init (vt+0x24%s) wrapped, mode %s%s, %d actions%s", g_exb_init_orig == (void *)rcb_init ?
         ", after RCIBARS" : "", exb_name(g_exb), g_exb_env >= 0 ? " (env)" : "", EXB_N,
         g_exb_test ? ", TEST: no browser" : "");
}

/* The mods page row (called by mp_build / mp_close in sc3resize.c): a label and one radio per k_exb_act row. */
#define EXB_MAXR 6
static int exb_page_build(void *fac, void *win, int es, DWORD col, DWORD lbl_id, DWORD grp_id, DWORD r0, int x, int y, int w) {
    DWORD ids[EXB_MAXR], sel = 0;
    const char *tx[EXB_MAXR];
    void *gw;
    int n = 0, i, k = EXB_N < EXB_MAXR ? EXB_N : EXB_MAXR;
    exb_resolve_default();
    for (i = 0; i < k; i++) { ids[i] = r0 + i; tx[i] = sc3lang_txt(es, &k_exb_act[i].label); if (k_exb_act[i].num == g_exb) sel = ids[i]; }
    g_mp_exb0 = g_exb;
    n += ho_add_label(fac, win, lbl_id, SC3TR(es, "resize.exb_label", "Bot\xf3n del globo (Bolsa):", "Globe button (Exchange):"), x, y, w);
    /* MPUI: with 4 rows the group is made narrower than the 4th slot's start (slots are the widest caption, 83 px in
       Spanish: 216 299 382 465), so the group wraps it to a second row; then the group is 2 rows tall for input */
    n += mp_group(fac, win, grp_id, ids, tx, k, sel, x, y + 16, k > 3 ? w - 20 : w, col);
    if (k > 3 && (gw = mp_child(win, grp_id)) != NULL && !IsBadReadPtr(gw, 0xa4))
        ho_v(gw, 0xc8, 4, (DWORD)x, (DWORD)(y + 16), (DWORD)(x + w), (DWORD)(y + 16 + 36), 0);
    if ((gw = mp_child(win, grp_id)) != NULL && !IsBadReadPtr(gw, 0xa4))
        for (i = 0; i < k; i++) {   /* dialog-local rects, for the lab (exb_lab.py --pick) */
            BYTE *c = (BYTE *)ho_v(gw, 0x78, 1, ids[i], 0, 0, 0, 0);
            LONG *g = (LONG *)((BYTE *)gw + 0x80), *r = c && !IsBadReadPtr(c, 0xa4) ? (LONG *)(c + 0x80) : NULL;
            if (r) logf("EXCHBTN> page radio %s local [%ld %ld %ld %ld]%s", k_exb_act[i].ini, g[0] + r[0], g[1] + r[1], g[0] + r[2],
                        g[1] + r[3], g[0] + r[2] > 474 ? " PAST THE DIALOG EDGE" : "");
        }
    return n;
}

/* OK: the picked row, applied when it changed; returns 1 when it did */
static int exb_page_close(void *win, DWORD grp_id, DWORD r0) {
    void *o = NULL;
    DWORD se;
    int m;
    if (!(ho_v(win, 0x80, 3, grp_id, 0xa1336cc0, (DWORD)&o, 0, 0) & 0xff) || !o) return 0;
    se = ho_v(o, 0x30, 0, 0, 0, 0, 0, 0);
    ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
    m = se >= r0 && se < r0 + (DWORD)EXB_N && se < r0 + EXB_MAXR ? k_exb_act[se - r0].num : g_mp_exb0;
    if (m == g_mp_exb0) return 0;
    exb_set(m);
    return 1;
}
