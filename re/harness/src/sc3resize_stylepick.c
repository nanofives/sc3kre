/* sc3resize_stylepick.c - SPMIX (task stylepick 2026-11-21): the "Mix all three styles" box in City Properties.
 * Included by sc3resize.c after the QUERYID block. The game logic is sc3netmod's STYLEPICK (sc3netmod_stylepick.c):
 * with it on, the building style picked in Options > City Properties (and in the New City dialog, the same window)
 * decides which style NEW buildings grow and standing buildings keep their look. This box adds the fourth choice,
 * all three styles at random (the style mix). The box shows sc3netmod's current state (sc3netmod_stylepick_state) and
 * on OK hands its value over (sc3netmod_stylepick_pending_mix) before the dialog's command calls SetCityScheme
 * (SIMUI 0x10011bc5 calls it after the modal loop returns, so the value is in place). Cancel / Escape send nothing.
 * Dialog messages: SIMUI FUN_1005bb2e (cIGZWinProc slot 0xc of vtable 0x100aa878): 0xa2bf8ace builds the controls
 * (FUN_1005e570), command 3 / 1 with id 0x2552483d is OK [CONFIRMED @ SIMUI 0x1005bb2e, 0x1005e3a1].
 * No box when sc3netmod is not loaded or STYLEPICK is off. SC3RESIZE_SPMIX=0: no detour, no box. */
static int   g_spmix = 1;
static int   g_spcheck = 1;   /* STYLESETS (2026-12-06): one box per style instead of the mode radios; SC3RESIZE_SPCHECK=0 = radios */
static void *g_orig_bb2e;
#define SPX_BOX 0x5C3D5350   /* the style-mode radio group (STYLEPAIRS); its buttons SPX_R0 + mode */
#define SPX_R0  0x5C3D5360
#define SPX_LBL 0x5C3D5358
#define SPX_OK  0x2552483d
typedef int  (*SPX_STATE)(DWORD *, int *);
typedef void (*SPX_PEND)(int);

static int spx_api(SPX_STATE *st, SPX_PEND *pd) {
    HMODULE m = GetModuleHandleA("sc3netmod.dll");
    *st = m ? (SPX_STATE)GetProcAddress(m, "sc3netmod_stylepick_state") : NULL;
    *pd = m ? (SPX_PEND)GetProcAddress(m, "sc3netmod_stylepick_pending_mix") : NULL;
    return *st && *pd;
}

/* lowest child bottom edge inside [x0, x1) -> where the box goes (layout read from the dialog itself) */
static void spx_add(void *win) {
    HMODULE sui = GetModuleHandleA("SIMUI.DLL");
    SPX_STATE st; SPX_PEND pd;
    DWORD set, col;
    int mix, ok, es = ho_spanish();
    void *fac;
    LONG *l;
    static int dumped;
    if (!win || IsBadReadPtr(win, 0xa4)) return;
    if (!spx_api(&st, &pd) || !st(&set, &mix)) {
        logf("SPMIX> no box: sc3netmod %s", GetModuleHandleA("sc3netmod.dll") ? "has STYLEPICK off" : "is not loaded");
        return;
    }
    if (ho_v(win, 0x78, 1, SPX_BOX, 0, 0, 0, 0)) return;
    fac = ((void *(__cdecl *)(void))((BYTE *)sui + 0x85065))();
    if (!fac || IsBadReadPtr(fac, 4)) { logf("SPMIX> no widget factory"); return; }
    if (!dumped++) qi_dump_children(win);
    col = ho_v(fac, 0x80, 1, 0x62e56a2e, 0, 0, 0, 0);
    l = (LONG *)((BYTE *)win + 0x80);
    {   /* STYLEPAIRS (2026-12-02): one row, the picked style / all three / the three pairs. Mode = 0..4 as sc3netmod's */
        DWORD ids[5];
        const char *tx[5];
        int i;
        for (i = 0; i < 5; i++) ids[i] = SPX_R0 + i;
        tx[0] = SC3TR(es, "resize.sp_one", "Elegido", "Picked");
        tx[1] = SC3TR(es, "resize.sp_all", "Los 3", "All 3");
        tx[2] = SC3TR(es, "resize.sp_ne", "NA+EU", "NA+EU");
        tx[3] = SC3TR(es, "resize.sp_na", "NA+Asia", "NA+Asia");
        tx[4] = SC3TR(es, "resize.sp_ea", "EU+Asia", "EU+Asia");
        ok = mp_group(fac, win, SPX_BOX, ids, tx, 5, SPX_R0 + (mix >= 0 && mix <= 4 ? mix : 1), SPX_X1, SPX_Y, 390, col);
    }
    logf("SPMIX> City Properties %ldx%ld: style row %s at (%d, %d), mode %d, style %08lX", l[2] - l[0], l[3] - l[1],
         ok ? "added" : "FAILED", SPX_X1, SPX_Y, mix, set);
}

/* ---- STYLESETS: the box row (round 2026-12-06, owner: "on game start there should be a checkbox for the styles i want
 * to add in the game"). One checkbox under each of the three Buildings icons (the icon is its label), the added styles
 * (sc3netmod_stylesets.c, mods\styles\*.ini) as labelled boxes on the row below, as many as fit before the right edge
 * of the panel. On OK the boxes go to sc3netmod as a mask (sc3netmod_styles_pending_mask), before SetCityScheme.
 * New City (dialog mode 1..3, dialog +0xec, SIMUI ctor 0x1005b6f4) starts from the Styles window defaults, City
 * Properties (mode 0) from the city's boxes. A style that does not fit keeps its bit. None ticked = the picked icon's
 * style (sc3netmod sp_set_mask). */
#define SPX_CB0   0x5C3D5370   /* box of style i = SPX_CB0 + i (32 ids) */
#define SPX_NMAX  32
typedef struct {
    DWORD key; int stock, def, ticked, n[6], nmissing; char name[64], file[64], icon[MAX_PATH], author[64], desc[160];
} SPX_INFO;                     /* = SS_INFO of sc3netmod_stylesets.c */
typedef int   (*SPX_COUNT)(void);
typedef int   (*SPX_INFOF)(int, SPX_INFO *, int, const char *);
typedef int   (*SPX_DMASK)(int, DWORD *);
typedef void  (*SPX_PMASK)(DWORD);
static DWORD g_spx_shown;      /* boxes added to the open dialog (bit i = style i) */
static DWORD g_spx_mask0;      /* the mask the dialog opened with */
static int   spx_api2(SPX_COUNT *c, SPX_INFOF *f, SPX_DMASK *d, SPX_PMASK *p) {
    HMODULE m = GetModuleHandleA("sc3netmod.dll");
    *c = m ? (SPX_COUNT)GetProcAddress(m, "sc3netmod_styles_count") : NULL;
    *f = m ? (SPX_INFOF)GetProcAddress(m, "sc3netmod_styles_info") : NULL;
    *d = m ? (SPX_DMASK)GetProcAddress(m, "sc3netmod_styles_dialog_mask") : NULL;
    *p = m ? (SPX_PMASK)GetProcAddress(m, "sc3netmod_styles_pending_mask") : NULL;
    return *c && *f && *d && *p;
}
static const char *spx_stock_name(int es, int i) {
    return i == 0 ? SC3TR(es, "resize.ss_na", "Norteamericano", "North American")
         : i == 1 ? SC3TR(es, "resize.ss_eu", "Europeo", "European")
                  : SC3TR(es, "resize.ss_as", "Asi\xe1tico", "Asian");
}
/* the dialog's children inside a local rect band -> their rects (icons, the preview picture, the user-made row) */
static int spx_children(void *win, LONG out[][4], DWORD *ids, int cap) {
    BYTE *w = (BYTE *)win;
    void *head = *(void **)(w + 0x34), *n;
    int k = 0, guard = 0;
    n = (head && !IsBadReadPtr(head, 4)) ? *(void **)head : NULL;
    while (n && n != head && guard++ < 64 && k < cap && !IsBadReadPtr(n, 0x0c)) {
        BYTE *ch = *(BYTE **)((BYTE *)n + 8);
        if (ch && !IsBadReadPtr(ch, 0xa4)) {
            LONG *cl = (LONG *)(ch + 0x80);
            memcpy(out[k], cl, 16);
            ids[k] = ho_v(ch, 0xe8, 0, 0, 0, 0, 0, 0);
            k++;
        }
        n = *(void **)n;
    }
    return k;
}
static void spx_add_boxes(void *win, int newcity) {
    HMODULE sui = GetModuleHandleA("SIMUI.DLL");
    SPX_COUNT cnt; SPX_INFOF inf; SPX_DMASK dm; SPX_PMASK pm;
    LONG rc[64][4], *l = (LONG *)((BYTE *)win + 0x80);
    DWORD ids[64], mask = 0, col;
    int nc, i, n, icx[3], nic = 0, es = ho_spanish(), x = SPX_X1, y = SPX_Y + 17, xmax, pv = -1, ok = 0, rows = 0;
    const char *lang = sc3lang_code(es);
    void *fac;
    char shown[256];
    if (!spx_api2(&cnt, &inf, &dm, &pm) || !dm(newcity, &mask)) {
        logf("SPMIX> no boxes: sc3netmod %s", GetModuleHandleA("sc3netmod.dll") ? "has STYLEPICK off or no stylesets exports" : "is not loaded");
        return;
    }
    if (ho_v(win, 0x78, 1, SPX_CB0, 0, 0, 0, 0)) return;
    fac = ((void *(__cdecl *)(void))((BYTE *)sui + 0x85065))();
    if (!fac || IsBadReadPtr(fac, 4)) { logf("SPMIX> no widget factory"); return; }
    col = ho_v(fac, 0x80, 1, 0x62e56a2e, 0, 0, 0, 0);
    nc = spx_children(win, rc, ids, 64);
    /* the three Buildings icons: the children ending between 20 and 2 px above the row, inside [SPX_X1, SPX_X1 + 200) */
    for (i = 0; i < nc && nic < 3; i++)
        if (rc[i][3] <= SPX_Y - 2 && rc[i][3] >= SPX_Y - 20 && rc[i][0] >= SPX_X1 && rc[i][2] <= SPX_X1 + 200 && rc[i][2] - rc[i][0] <= 60)
            icx[nic++] = (int)(rc[i][0] + rc[i][2]) / 2;
    if (nic == 3) {                     /* left to right */
        int a, b;
        for (a = 0; a < 3; a++) for (b = a + 1; b < 3; b++) if (icx[b] < icx[a]) { int t = icx[a]; icx[a] = icx[b]; icx[b] = t; }
    } else { icx[0] = 265; icx[1] = 319; icx[2] = 370; }   /* City Properties at 800x600, measured on sp_load_ne_en.png */
    /* the preview picture: the biggest child right of the icons */
    for (i = 0; i < nc; i++)
        if (rc[i][0] > SPX_X1 + 150 && rc[i][2] - rc[i][0] > 120 && rc[i][3] - rc[i][1] > 120) pv = i;
    xmax = (int)(l[2] - l[0]) - 14;
    n = cnt(); if (n > SPX_NMAX) n = SPX_NMAX;
    g_spx_shown = 0; g_spx_mask0 = mask;
    shown[0] = 0;
    for (i = 0; i < n; i++) {
        SPX_INFO in;
        int on, w;
        if (!inf(i, &in, sizeof(in), lang)) continue;
        on = (mask >> i) & 1;
        if (i < 3) {                    /* under its icon, no label */
            if (mp_checkbox(fac, win, SPX_CB0 + i, "", on, icx[i] - 7, SPX_Y, 16, col)) { ok++; g_spx_shown |= 1u << i; }
            continue;
        }
        /* added styles: the row under the stock boxes, from the panel's left */
        if (!rows) { rows = 1; x = SPX_X1; y = SPX_Y + 17; }
        w = 22 + 7 * lstrlenA(in.name);
        if (w > 180) w = 180;
        if (x + w > xmax) break;        /* no more room: the rest keep their bit (the Styles window lists them all) */
        if (mp_checkbox(fac, win, SPX_CB0 + i, in.name, on, x, y, w, col)) {
            ok++; g_spx_shown |= 1u << i;
            if (lstrlenA(shown) < 200) { lstrcatA(shown, " "); lstrcatA(shown, in.name); }
        }
        x += w + 6;
    }
    logf("SPMIX> %s %ldx%ld: %d box(es) of %d style(s), mask %08lX, icons %s at x %d/%d/%d, preview %s [%ld %ld %ld %ld], added:%s%s",
         newcity ? "New City" : "City Properties", l[2] - l[0], l[3] - l[1], ok, n, mask, nic == 3 ? "found" : "NOT found (fixed x)",
         icx[0], icx[1], icx[2], pv >= 0 ? "at" : "not found", pv >= 0 ? rc[pv][0] : 0, pv >= 0 ? rc[pv][1] : 0,
         pv >= 0 ? rc[pv][2] : 0, pv >= 0 ? rc[pv][3] : 0, shown[0] ? shown : " (none)", i < n ? " (row full: the rest keep their bit)" : "");
    {   static int dumped;
        if (dumped++ < 2) for (i = 0; i < nc; i++)
            logf("SPMIX>   child id %08lX local [%ld %ld %ld %ld]", ids[i], rc[i][0], rc[i][1], rc[i][2], rc[i][3]);
    }
}
static int spx_read_boxes(void *win, DWORD *mask) {
    DWORD m = g_spx_mask0;
    int i, got = 0;
    for (i = 0; i < SPX_NMAX; i++) {
        void *o = NULL;
        if (!(g_spx_shown & (1u << i))) continue;
        if ((ho_v(win, 0x80, 3, SPX_CB0 + i, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) {
            if (ho_v(o, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) m |= 1u << i; else m &= ~(1u << i);
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
            got++;
        }
    }
    *mask = m;
    return got;
}

/* ---- TREEBOX (task treemix 2026-12-17, Simtropolis NicoMT: "mix tree styles, much like you can already do with
 * building styles"). One checkbox under each icon of the dialog's Trees row (children E558C351 + landscapes + i, the
 * i-th of scheme GetFloraSetIds, SIMUI 0x1005da98), the icon is its label. The game logic is sc3netmod TREEMIX
 * (sc3netmod_treemix.c): the ticked styles are what new trees are, at random among them; none ticked = the picked
 * icon's style. On OK the ticked icons' flora set ids go to sc3netmod_trees_pending before the dialog's SetCityScheme.
 * No boxes when sc3netmod is not loaded, TREEMIX is off or the tree_mix package is not installed (sc3netmod_trees_dialog
 * returns 0). SC3RESIZE_TREEBOX=0: no boxes. ---- */
static int   g_treebox = 1;
#define TBX_CB0  0x5C3D53A0     /* box of icon i = TBX_CB0 + i */
#define TBX_NMAX 8
static DWORD g_tbx_ids[TBX_NMAX];
static DWORD g_tbx_shown, g_tbx_mask0;
static int   g_tbx_n;
typedef int  (__cdecl *TBX_DLG)(int, DWORD *, int, DWORD *);
typedef void (__cdecl *TBX_PEND)(const DWORD *, int);
typedef DWORD (__cdecl *TBX_BASE)(void);
static void tbx_add(void *win, int newcity) {
    HMODULE m = GetModuleHandleA("sc3netmod.dll"), sui = GetModuleHandleA("SIMUI.DLL");
    TBX_DLG dlg = m ? (TBX_DLG)GetProcAddress(m, "sc3netmod_trees_dialog") : NULL;
    TBX_BASE ib = m ? (TBX_BASE)GetProcAddress(m, "sc3netmod_trees_icon_base") : NULL;
    LONG rc[64][4];
    DWORD ids[64], ticked = 0, base, col;
    int nc, n, i, k, ok = 0;
    void *fac;
    g_tbx_n = 0; g_tbx_shown = 0;
    if (!g_treebox || !dlg || !ib || !sui) return;
    n = dlg(newcity, g_tbx_ids, TBX_NMAX, &ticked);
    if (n <= 0) { logf("TREEBOX> no tree boxes: TREEMIX off or the tree_mix package is not installed"); return; }
    if (ho_v(win, 0x78, 1, TBX_CB0, 0, 0, 0, 0)) return;
    fac = ((void *(__cdecl *)(void))((BYTE *)sui + 0x85065))();
    if (!fac || IsBadReadPtr(fac, 4)) { logf("TREEBOX> no widget factory"); return; }
    col = ho_v(fac, 0x80, 1, 0x62e56a2e, 0, 0, 0, 0);
    base = ib();
    nc = spx_children(win, rc, ids, 64);
    g_tbx_n = n; g_tbx_mask0 = ticked;
    for (i = 0; i < n; i++) {
        for (k = 0; k < nc && ids[k] != base + (DWORD)i; k++) ;
        if (k == nc) continue;            /* icon not found: the style keeps its tick */
        if (mp_checkbox(fac, win, TBX_CB0 + i, "", (ticked >> i) & 1, (int)(rc[k][0] + rc[k][2]) / 2 - 7, (int)rc[k][3] + 2, 16, col)) {
            ok++; g_tbx_shown |= 1u << i;
        }
    }
    logf("TREEBOX> %s: %d tree box(es) of %d style(s) (icons from %08lX), ticked %02lX", newcity ? "New City" : "City Properties",
         ok, n, base, ticked);
}
static void tbx_ok(void *win) {
    HMODULE m = GetModuleHandleA("sc3netmod.dll");
    TBX_PEND pd = m ? (TBX_PEND)GetProcAddress(m, "sc3netmod_trees_pending") : NULL;
    DWORD sel[TBX_NMAX], mk = g_tbx_mask0;
    int i, n = 0;
    if (!pd || !g_tbx_n || !ho_v(win, 0x78, 1, TBX_CB0, 0, 0, 0, 0)) return;
    for (i = 0; i < g_tbx_n; i++) {
        void *o = NULL;
        if (!(g_tbx_shown & (1u << i))) continue;
        if ((ho_v(win, 0x80, 3, TBX_CB0 + i, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) {
            if (ho_v(o, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) mk |= 1u << i; else mk &= ~(1u << i);
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
        }
    }
    for (i = 0; i < g_tbx_n; i++) if ((mk >> i) & 1) sel[n++] = g_tbx_ids[i];
    pd(sel, n);
    logf("TREEBOX> OK: tree boxes %02lX (opened with %02lX)%s", mk, g_tbx_mask0, n ? "" : " - none ticked: the picked icon's style");
}

static DWORD __fastcall spx_msg(void *self, void *edx, DWORD win, DWORD msg, DWORD p3, DWORD p4, DWORD p5) {
    DWORD a[5], r;
    (void)edx;
    if (msg == 3 && p3 == 1 && p4 == SPX_OK && win) tbx_ok((void *)win);   /* TREEBOX */
    if (msg == 3 && p3 == 1 && p4 == SPX_OK && win && g_spcheck && ho_v((void *)win, 0x78, 1, SPX_CB0, 0, 0, 0, 0)) {
        SPX_COUNT cnt; SPX_INFOF inf; SPX_DMASK dm; SPX_PMASK pm;
        DWORD m;
        if (spx_read_boxes((void *)win, &m) && spx_api2(&cnt, &inf, &dm, &pm)) {
            pm(m);
            logf("SPMIX> OK: boxes %08lX (opened with %08lX)%s", m, g_spx_mask0, m ? "" : " - none ticked: the picked icon's style");
        }
    } else if (msg == 3 && p3 == 1 && p4 == SPX_OK && win) {
        SPX_STATE st; SPX_PEND pd;
        void *o = NULL;
        int v = -1;
        if ((ho_v((void *)win, 0x80, 3, SPX_BOX, 0xa1336cc0, (DWORD)&o, 0, 0) & 0xff) && o) {
            DWORD sel = ho_v(o, 0x30, 0, 0, 0, 0, 0, 0);
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
            if (sel >= SPX_R0 && sel < SPX_R0 + 5) v = (int)(sel - SPX_R0);
        }
        if (v >= 0 && spx_api(&st, &pd)) { pd(v); logf("SPMIX> OK: style mode %d", v); }
    }
    a[0] = win; a[1] = msg; a[2] = p3; a[3] = p4; a[4] = p5;
    r = rz_thiscall_ret(self, g_orig_bb2e, a, 5);
    if (msg == 0xa2bf8ace && (r & 0xff) && win) {
        SPX_COUNT cnt; SPX_INFOF inf; SPX_DMASK dm; SPX_PMASK pm;
        int mode = (self && !IsBadReadPtr((BYTE *)self + 8, 4)) ? *(int *)((BYTE *)self + 8) : 0;   /* dialog +0xec, self = +0xe4 */
        if (g_spcheck && spx_api2(&cnt, &inf, &dm, &pm)) spx_add_boxes((void *)win, mode >= 1 && mode <= 3);
        else spx_add((void *)win);      /* the stylepairs radio row (SC3RESIZE_SPCHECK=0 or an older sc3netmod) */
        tbx_add((void *)win, mode >= 1 && mode <= 3);   /* TREEBOX */
    }
    return r;
}

static void spx_install(HMODULE sui) {
    static const BYTE ebb2e[6] = { 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x0c };   /* push ebp; mov ebp,esp; mov eax,[ebp+0xc] */
    if (!g_spmix) { logf("SPMIX> off (SC3RESIZE_SPMIX=0): no Mix box in City Properties"); return; }
    if (ho_hook(sui, 0x5bb2e, ebb2e, 6, (void *)spx_msg, &g_orig_bb2e, "City Properties messages FUN_1005bb2e"))
        logf("SPMIX> on: \"Mix all three styles\" box in City Properties (needs sc3netmod STYLEPICK)");
}
