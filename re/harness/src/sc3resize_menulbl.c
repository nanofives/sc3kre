/* ======================================================================================================== MENULBL
 * (child menubtn4 2026-12-07, owner pick "game font redrawn sharp": with MENUSCALE at x1.5, Auto or any other factor the
 * main menu labels are blurred, because the 800x600 frame is resampled). #included by sc3resize.c after
 * sc3resize_menubtn.c (uses NATIVETEXT's fonts from sc3resize_ntext.c and the MENUSCALE state g_ms_*).
 * Evidence: re/sessions/STATUS_menubtn4.md, verify/menubtn/RESULTS.md "Round 4".
 *
 * The stock label [CONFIRMED, exe decomp + CodeView]:
 *  - cSC3WinMainMenuLabel (vtable 0x004d2824) GZPaint 0x0043980b (slot 0x144) draws its caption twice with the font
 *    at this+0xa4 (font slot 0x10 = SERIF17.FBF, `cSC3App::ctrlmgr_setup` 0x0040efd8), font vt+0x98(buffer this+0x5c,
 *    rect, text, length, fore, back, 1): first the drop shadow in mAreaToDrawTo (+0x24) moved by +1,+1 with the drop
 *    colours (+0xb0 / +0xb4), then the caption in place with the normal (+0xa8 / +0xac) or, when get_flag(1), the
 *    highlight colours (+0xb8 / +0xbc).
 *  - each glyph goes through GZServiceD 0x10006e54 (sc3_gzsvc_draw_font_glyph: font, buffer, x, y, char) from the text
 *    loops 0x100072e2 / 0x1000736f, which step x by the glyph advance (font vt+0x64). The 8-bit sheet holds coverage
 *    levels 1..16 and a key; the palette entries 1..16 at draw time are a ramp from the fore colour (1) to the back
 *    colour (16), so a partly covered pixel is OPAQUE and mixes fore with back (the dark rim around the gold letters).
 *  - SERIF17 is the game's only serif face and its largest font (29 px line, 15 coverage levels; the 8 FBF files are
 *    MAIN9, MAIN10, SYSTEM9, TITLE9, TITLE12, SERIF17, systemloadsave, systemloadsavebat, byte-identical in all 7
 *    language folders, re/analysis/UI_STYLE.md). There is no larger size to draw from, so the glyphs are rebuilt at the
 *    factor from their coverage levels (NATIVETEXT look B: bicubic over the coverage, contrast x 0.9 factor).
 *
 * This block, while the menu frame is presented scaled (g_ms_on):
 *  - wraps GZPaint (slot 0x144): the stock paint runs with the NATIVETEXT glyph detour in capture mode, so each glyph's
 *    position (buffer -> frame: - mAreaToDrawTo + mAreaAbsolute), char and fore / back colours are kept and the glyph is
 *    NOT drawn. Each label paints into its own buffer (measured: draw-to [0 0 w 29], mAreaAbsolute = its frame box),
 *    which the window manager lays over the menu with its key, so the frame under a label is then the clean art, and
 *    MENUSCALE's resample of it is too;
 *  - after every MENUSCALE compose of a rect box (g_ml_post), draws each label of the live menu that is a visible
 *    child at the final size: per glyph an opacity mask (the non-key pixels) and a coverage mask, both rebuilt at the
 *    factor with the sub-pixel phase of the glyph's mapped origin; colour = back..fore by coverage / opacity, laid over
 *    the composed pixel by opacity. Shadow first, then the caption, as the stock paint;
 *  - while any other window is over the menu (mlb_foreign: Preferencias, the Styles or Multiplayer window, a message
 *    box) the labels go back to the game's paint, so that window hides them exactly as it hides the stock ink;
 *  - a label whose glyphs or colours changed (hover highlight) widens the next present's box (g_ml_dirty), because its
 *    ink is no longer in the frame to show the change;
 *  - at every present (g_ml_present) the labels follow the scaled / 1:1 state: when it changes (first scaled present,
 *    back to 800x600, the menu over a city view, the switch), every label of the menu is invalidated and repaints in
 *    the other mode. At 800x600, with MENUSCALE off and over a city view nothing changes: the stock paint draws.
 * Switch: SC3RESIZE_MENULBL=0 (env) or sc3resize.ini [interface] menu_sharp_labels=0, and the mods page row next to the
 * menu buttons' one. Off at start: no hooks. SC3RESIZE_MENULBL_LOG=1: one line per label paint. */
#define MLB_VT_LABEL   0x004d2824u
#define MLB_PAINT      0x0043980bu
#define MLB_MAINMENU   0x004faa3cu
#define MLB_NMAX       24
#define MLB_GMAX       160

typedef struct { BYTE fi, ch; short x, y; WORD fg, bg; } MLB_G;   /* glyph cell origin in frame px, colours (565) */
typedef struct {
    BYTE *win, *menu;
    int   mode;            /* 0 unused, 1 painted by the game, 2 captured (drawn here) */
    int   n;
    MLB_G g[MLB_GMAX];
    LONG  r[4];            /* the label's frame box (+ 1 px right and down for the shadow) */
    DWORD sig;
} MLB_L;
static MLB_L  g_mlb[MLB_NMAX];
static int    g_mlb_on = 1, g_mlb_hooked, g_mlb_log;
static void  *g_mlb_orig;
static MLB_L *g_mlb_cur;
static LONG   g_mlb_dirtyb[4] = { 0x7fffffff, 0x7fffffff, -0x7fffffff, -0x7fffffff };
static int    g_mlb_want = -1;
static BYTE  *g_mlb_menu;
static DWORD  g_mlb_ncap, g_mlb_ndraw, g_mlb_nhid, g_mlb_beat, g_mlb_first;
static __int64 g_mlb_t;
/* masks at the current factor: per font, per glyph and phase, opacity and coverage (W x H each), mask pixel (i, j) at
   dest (floor(X) - 1 + i, floor(Y) - 1 + j), X / Y the mapped cell origin (as nt_mask_b) */
typedef struct { BYTE *o, *a; short w, h; } MLB_M;
static MLB_M *g_mlb_m[NT_FMAX];
static double g_mlb_kx, g_mlb_ky;

static void mlb_config(void) {
    char p[MAX_PATH], v[16];
    ho_ini_path(p, sizeof(p));
    g_mlb_on = GetPrivateProfileIntA("interface", "menu_sharp_labels", 1, p) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3RESIZE_MENULBL", v, sizeof(v))) g_mlb_on = atoi(v) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3RESIZE_MENULBL_LOG", v, sizeof(v))) g_mlb_log = atoi(v);
}

static void mlb_mark(const LONG *r) {
    if (r[2] <= r[0] || r[3] <= r[1]) return;
    if (r[0] < g_mlb_dirtyb[0]) g_mlb_dirtyb[0] = r[0];
    if (r[1] < g_mlb_dirtyb[1]) g_mlb_dirtyb[1] = r[1];
    if (r[2] > g_mlb_dirtyb[2]) g_mlb_dirtyb[2] = r[2];
    if (r[3] > g_mlb_dirtyb[3]) g_mlb_dirtyb[3] = r[3];
}

static void mlb_dirty(LONG *bb) {
    if (g_mlb_dirtyb[2] <= g_mlb_dirtyb[0]) return;
    if (g_mlb_dirtyb[0] < bb[0]) bb[0] = max(g_mlb_dirtyb[0], 0);
    if (g_mlb_dirtyb[1] < bb[1]) bb[1] = max(g_mlb_dirtyb[1], 0);
    if (g_mlb_dirtyb[2] > bb[2]) bb[2] = min(g_mlb_dirtyb[2], NAT_W);
    if (g_mlb_dirtyb[3] > bb[3]) bb[3] = min(g_mlb_dirtyb[3], NAT_H);
    g_mlb_dirtyb[0] = g_mlb_dirtyb[1] = 0x7fffffff; g_mlb_dirtyb[2] = g_mlb_dirtyb[3] = -0x7fffffff;
}

/* the menu's children, as mbt_inval walks them: list head at +0x34, node = { next, prev, win } */
static int mlb_children(BYTE *menu, BYTE **out, int cap) {
    BYTE *head, *nd;
    int n = 0, guard = 0;
    if (!menu || IsBadReadPtr(menu, 0xa4)) return 0;
    head = *(BYTE **)(menu + 0x34);
    nd = (head && !IsBadReadPtr(head, 4)) ? *(BYTE **)head : NULL;
    while (nd && nd != head && guard++ < 400 && !IsBadReadPtr(nd, 0x0c)) {
        BYTE *w = *(BYTE **)(nd + 8);
        if (w && n < cap) out[n++] = w;
        nd = *(BYTE **)nd;
    }
    return n;
}

static int mlb_is_label(BYTE *w) { return w && !IsBadReadPtr(w, 0xc4) && *(DWORD *)w == MLB_VT_LABEL; }

static void mlb_reset(BYTE *menu) {
    int i;
    for (i = 0; i < MLB_NMAX; i++) if (g_mlb[i].menu != menu) { g_mlb[i].win = NULL; g_mlb[i].menu = NULL; g_mlb[i].mode = 0; g_mlb[i].n = 0; }
}

static MLB_L *mlb_slot(BYTE *win, BYTE *menu) {
    int i, fr = -1;
    for (i = 0; i < MLB_NMAX; i++) {
        if (g_mlb[i].win == win && g_mlb[i].menu == menu) return &g_mlb[i];
        if (!g_mlb[i].win && fr < 0) fr = i;
    }
    if (fr < 0) return NULL;
    g_mlb[fr].win = win; g_mlb[fr].menu = menu; g_mlb[fr].mode = 0; g_mlb[fr].n = 0; g_mlb[fr].sig = 0;
    return &g_mlb[fr];
}

/* ---- capture (called by the NATIVETEXT glyph detour on the game thread) */
static int mlb_capture(BYTE *font, BYTE *dst, LONG x, LONG y, BYTE ch) {
    MLB_L *L = g_mlb_cur;
    BYTE *pal;
    const WORD *pe;
    const LONG *dt, *ab;
    int fi;
    MLB_G *g;
    if (!L || dst != *(BYTE **)(L->win + 0x5c)) return 0;
    pal = *(BYTE **)(font + 0x20);
    if (!pal || IsBadReadPtr(pal, 0x14) || *(LONG *)(pal + 0xc) != 16 || *(LONG *)(pal + 8) < 17 ||
        IsBadReadPtr(*(void **)(pal + 0x10), 34) || !g_nt_csok) return 0;
    EnterCriticalSection(&g_nt_cs);
    fi = nt_font(font);
    LeaveCriticalSection(&g_nt_cs);
    if (fi < 0 || L->n >= MLB_GMAX) return 0;
    pe = *(const WORD **)(pal + 0x10);
    dt = (const LONG *)(L->win + 0x24); ab = (const LONG *)(L->win + 0x14);
    g = &L->g[L->n++];
    g->fi = (BYTE)fi; g->ch = ch; g->x = (short)(x - dt[0] + ab[0]); g->y = (short)(y - dt[1] + ab[1]);
    g->fg = pe[1]; g->bg = pe[16];
    return 1;
}

/* a window over the menu (Preferencias, Creditos, the Styles or Multiplayer window, the stub, a message box): a visible
   menu child that is neither a main menu button nor a label, or a visible window after the menu in its parent's list
   that overlaps it. Then the game draws the labels, so that window hides them as it hides the stock ink. */
#define MLB_VT_BTN 0x004d2a20u
#define MLB_ID_CITYVIEW 0x6104489au   /* full-screen window after the menu in the root list, visible at the menu and drawing
                                         nothing there (measured 2026-12-07: vtable SC3U+0xd32d0, [0 0 800 600]; also
                                         re/analysis/LAUNCH_CONTROL.md 31.8) */
static BYTE *g_mlb_fw;   /* the last window found (log) */
static int mlb_foreign(BYTE *menu) {
    BYTE *kids[256], *par;
    int n, k, seen = 0;
    const LONG *mr = (const LONG *)(menu + 0x14);
    if (!(ho_v(menu, 0x100, 0, 0, 0, 0, 0, 0) & 0xff)) { g_mlb_fw = menu; return 1; }   /* the menu itself hidden */
    if (g_mlb_log >= 2) {   /* diag: the root's children every 2 s */
        static DWORD lt;
        if (GetTickCount() - lt > 2000) {
            BYTE *rk[64];
            int rn, q;
            lt = GetTickCount();
            rn = mlb_children(*(BYTE **)(menu + 0x3c), rk, 64);
            for (q = 0; q < rn; q++)
                if (!IsBadReadPtr(rk[q], 0xa4))
                    logf("MENULBL> diag root child %d: 0x%08lX vt 0x%08lX id 0x%08lX vis %lu [%ld %ld %ld %ld]%s", q, (DWORD)rk[q], *(DWORD *)rk[q],
                         ho_v(rk[q], 0xe8, 0, 0, 0, 0, 0, 0), ho_v(rk[q], 0x100, 0, 0, 0, 0, 0, 0) & 0xff, ((LONG *)(rk[q] + 0x14))[0],
                         ((LONG *)(rk[q] + 0x14))[1], ((LONG *)(rk[q] + 0x14))[2], ((LONG *)(rk[q] + 0x14))[3], rk[q] == menu ? " (the menu)" : "");
        }
    }
    n = mlb_children(menu, kids, 256);
    for (k = 0; k < n; k++) {
        DWORD vt;
        if (IsBadReadPtr(kids[k], 0xa4)) continue;
        vt = *(DWORD *)kids[k];
        if (vt == MLB_VT_LABEL || vt == MLB_VT_BTN) continue;
        if (ho_v(kids[k], 0x100, 0, 0, 0, 0, 0, 0) & 0xff) { g_mlb_fw = kids[k]; return 1; }
    }
    par = *(BYTE **)(menu + 0x3c);
    n = mlb_children(par, kids, 256);
    for (k = 0; k < n; k++) {
        const LONG *r;
        if (kids[k] == menu) { seen = 1; continue; }
        if (!seen || IsBadReadPtr(kids[k], 0xa4) || !(ho_v(kids[k], 0x100, 0, 0, 0, 0, 0, 0) & 0xff)) continue;
        if (ho_v(kids[k], 0xe8, 0, 0, 0, 0, 0, 0) == MLB_ID_CITYVIEW) continue;   /* the city view window, in the menu tree too */
        r = (const LONG *)(kids[k] + 0x14);
        if (r[0] < mr[2] && mr[0] < r[2] && r[1] < mr[3] && mr[1] < r[3]) { g_mlb_fw = kids[k]; return 1; }
    }
    return 0;
}
static int g_mlb_clear;   /* no foreign window at the last present */

static int mlb_want_now(void) {
    return g_mlb_on && g_menuscale && g_ms_on && g_ms_out && g_nt_hooked && g_nt_capture && g_mlb_clear;
}

typedef DWORD (__fastcall *MLB_FN0)(void *self, void *edx);
static DWORD __fastcall mlb_paint(BYTE *self, void *edx) {
    BYTE *menu;
    MLB_L *L;
    DWORD r, sig;
    LONG old[4];
    int i;
    if (!g_mlb_on) return ((MLB_FN0)g_mlb_orig)(self, edx);
    nt_install();   /* the glyph detour (no-op once installed; GZServiceD is loaded by the time a label paints) */
    menu = IsBadReadPtr((void *)MLB_MAINMENU, 4) ? NULL : *(BYTE **)MLB_MAINMENU;
    if (!menu || *(BYTE **)(self + 0x3c) != menu) return ((MLB_FN0)g_mlb_orig)(self, edx);
    if (menu != g_mlb_menu) { mlb_reset(menu); g_mlb_menu = menu; g_mlb_want = -1; }
    L = mlb_slot(self, menu);
    if (!L || !mlb_want_now()) {
        if (L) { if (L->mode == 2) mlb_mark(L->r); L->mode = 1; }
        return ((MLB_FN0)g_mlb_orig)(self, edx);
    }
    memcpy(old, L->r, sizeof(old));
    {   const LONG *ab = (const LONG *)(self + 0x14);   /* the label's frame box, + 1 px right and down for the shadow */
        L->r[0] = max(ab[0], 0); L->r[1] = max(ab[1], 0); L->r[2] = min(ab[2] + 1, NAT_W); L->r[3] = min(ab[3] + 1, NAT_H);
    }
    L->n = 0;
    g_mlb_cur = L;
    __try { r = ((MLB_FN0)g_mlb_orig)(self, edx); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_mlb_cur = NULL; logf("MENULBL> fault 0x%08lX in a label paint", GetExceptionCode()); L->mode = 1; return 1; }
    g_mlb_cur = NULL;
    g_mlb_ncap++;
    if (!L->n) { L->mode = 1; return r; }   /* nothing taken (not the SERIF17 path): the game drew it */
    sig = 2166136261u;
    for (i = 0; i < L->n; i++) {
        const MLB_G *g = &L->g[i];
        sig = (sig ^ (DWORD)(g->x | g->y << 16)) * 16777619u;
        sig = (sig ^ (DWORD)(g->ch | g->fi << 8 | (DWORD)g->fg << 16)) * 16777619u;
        sig = (sig ^ g->bg) * 16777619u;
    }
    for (i = 0; i < 4; i++) sig = (sig ^ (DWORD)L->r[i]) * 16777619u;
    if (sig != L->sig || L->mode != 2) { mlb_mark(old); mlb_mark(L->r); }
    L->sig = sig; L->mode = 2;
    if (g_mlb_log || !g_mlb_first) {
        char t[MLB_GMAX + 1];
        int k, m = 0;
        for (k = L->n / 2; k < L->n && m < MLB_GMAX; k++) t[m++] = (char)L->g[k].ch;   /* the second (caption) pass */
        t[m] = 0;
        g_mlb_first = 1;
        logf("MENULBL> label 0x%08lX \"%s\": %d glyphs taken, area [%ld %ld %ld %ld] draw-to [%ld %ld %ld %ld] -> frame box [%ld %ld %ld %ld], fore %04X back %04X",
             ho_v(self, 0xe8, 0, 0, 0, 0, 0, 0), t, L->n, ((LONG *)(self + 0x14))[0], ((LONG *)(self + 0x14))[1], ((LONG *)(self + 0x14))[2],
             ((LONG *)(self + 0x14))[3], ((LONG *)(self + 0x24))[0], ((LONG *)(self + 0x24))[1], ((LONG *)(self + 0x24))[2], ((LONG *)(self + 0x24))[3],
             L->r[0], L->r[1], L->r[2], L->r[3], L->g[L->n - 1].fg, L->g[L->n - 1].bg);
    }
    return r;
}

/* ---- masks at the factor (look B, after nt_mask_b, plus the opacity of the non-key pixels) */
static float mlb_op(const NT_FONT *f, BYTE ch, LONG x, LONG y) {
    const LONG *c = f->cell[ch];
    if (x < 0 || y < 0 || x >= c[2] - c[0] || y >= c[3] - c[1]) return 0.0f;
    return f->pix[(c[1] + y) * f->w + c[0] + x] == f->key ? 0.0f : 1.0f;
}
static float mlb_bicubic(float (*fn)(const NT_FONT *, BYTE, LONG, LONG), const NT_FONT *f, BYTE ch, float u, float v) {
    LONG xb = (LONG)(u < 0 ? u - 1 : u), yb = (LONG)(v < 0 ? v - 1 : v), k;
    float tx = u - (float)xb, ty = v - (float)yb, col[4];
    for (k = 0; k < 4; k++)
        col[k] = nt_cubic(fn(f, ch, xb - 1, yb - 1 + k), fn(f, ch, xb, yb - 1 + k), fn(f, ch, xb + 1, yb - 1 + k), fn(f, ch, xb + 2, yb - 1 + k), tx);
    return nt_cubic(col[0], col[1], col[2], col[3], ty);
}
static float mlb_covf(const NT_FONT *f, BYTE ch, LONG x, LONG y) { return nt_cov(f, ch, x, y); }
static MLB_M *mlb_mask(int fi, BYTE ch, int ph) {
    NT_FONT *f = &g_nt_f[fi];
    MLB_M *m;
    const LONG *c = f->cell[ch];
    double fx = ((ph % NT_PH) + 0.5) / NT_PH, fy = ((ph / NT_PH) + 0.5) / NT_PH;
    LONG gw = c[2] - c[0], gh = c[3] - c[1], W, H, i, j;
    float g = (float)(g_mlb_kx < g_mlb_ky ? g_mlb_kx : g_mlb_ky) * 0.9f;
    if (!g_mlb_m[fi] && !(g_mlb_m[fi] = (MLB_M *)calloc(256 * NT_PH * NT_PH, sizeof(MLB_M)))) return NULL;
    m = &g_mlb_m[fi][ch * NT_PH * NT_PH + ph];
    if (m->o) return m;
    if (gw <= 0 || gh <= 0) return NULL;
    if (g < 1.0f) g = 1.0f;
    if (g > 4.0f) g = 4.0f;
    W = (LONG)(gw * g_mlb_kx + 0.999) + 3; H = (LONG)(gh * g_mlb_ky + 0.999) + 3;
    if (!(m->o = (BYTE *)malloc(W * H)) || !(m->a = (BYTE *)malloc(W * H))) { free(m->o); m->o = NULL; return NULL; }
    for (j = 0; j < H; j++) {
        float v = (float)((j - 1 + 0.5 - fy) / g_mlb_ky - 0.5);
        for (i = 0; i < W; i++) {
            float u = (float)((i - 1 + 0.5 - fx) / g_mlb_kx - 0.5);
            float o = (mlb_bicubic(mlb_op, f, ch, u, v) - 0.5f) * g + 0.5f, a = (mlb_bicubic(mlb_covf, f, ch, u, v) - 0.5f) * g + 0.5f;
            if (a > o) a = o;   /* coverage never past the opaque area */
            m->o[j * W + i] = (BYTE)(o <= 0.0f ? 0 : o >= 1.0f ? 255 : (int)(o * 255.0f + 0.5f));
            m->a[j * W + i] = (BYTE)(a <= 0.0f ? 0 : a >= 1.0f ? 255 : (int)(a * 255.0f + 0.5f));
        }
    }
    m->w = (short)W; m->h = (short)H;
    return m;
}
static void mlb_masks_free(void) {
    int i, k;
    for (i = 0; i < NT_FMAX; i++) if (g_mlb_m[i]) {
        for (k = 0; k < 256 * NT_PH * NT_PH; k++) { free(g_mlb_m[i][k].o); free(g_mlb_m[i][k].a); }
        free(g_mlb_m[i]); g_mlb_m[i] = NULL;
    }
}

/* ---- draw (after a MENUSCALE compose of rect box [dx0,dx1) x [dy0,dy1)) */
static void mlb_post(LONG dx0, LONG dy0, LONG dx1, LONG dy1) {
    BYTE *menu, *kids[256];
    int nk, i, k, j;
    double kx, ky;
    LARGE_INTEGER t0, t1;
    if (!mlb_want_now()) return;
    menu = *(BYTE **)MLB_MAINMENU;
    if (!menu || menu != g_mlb_menu) return;
    if (mlb_foreign(menu)) { g_mlb_nhid++; return; }   /* opened since the last present: the next one hands the labels back */
    QueryPerformanceCounter(&t0);
    kx = (double)g_ms_rw / NAT_W; ky = (double)g_ms_rh / NAT_H;
    if (kx != g_mlb_kx || ky != g_mlb_ky) { mlb_masks_free(); g_mlb_kx = kx; g_mlb_ky = ky; logf("MENULBL> glyphs rebuilt at x%.4f, x%.4f", kx, ky); }
    nk = mlb_children(menu, kids, 256);
    __try {
        for (i = 0; i < MLB_NMAX; i++) {
            MLB_L *L = &g_mlb[i];
            LONG b0, b1, b2, b3;
            if (L->mode != 2 || L->menu != menu || !L->n) continue;
            b0 = (LONG)(L->r[0] * kx) - 4; b1 = (LONG)(L->r[1] * ky) - 4; b2 = (LONG)(L->r[2] * kx) + 5; b3 = (LONG)(L->r[3] * ky) + 5;
            if (b2 <= dx0 || b0 >= dx1 || b3 <= dy0 || b1 >= dy1) continue;
            for (k = 0; k < nk && kids[k] != L->win; k++) ;
            if (k == nk || !mlb_is_label(L->win) || !(ho_v(L->win, 0x100, 0, 0, 0, 0, 0, 0) & 0xff)) continue;
            for (j = 0; j < L->n; j++) {
                const MLB_G *g = &L->g[j];
                const NT_FONT *f = &g_nt_f[g->fi];
                const LONG *c = f->cell[g->ch];
                LONG x, y, X, Y, q0, q1, q2, q3;
                double ex = g->x * kx, ey = g->y * ky;
                int ph;
                DWORD fg = g_ms_lut[g->fg], bg = g_ms_lut[g->bg];
                MLB_M *m;
                (void)c;
                ph = (int)((ex - floor(ex)) * NT_PH) + NT_PH * (int)((ey - floor(ey)) * NT_PH);
                if (ph < 0 || ph >= NT_PH * NT_PH) ph = 0;
                if (!(m = mlb_mask(g->fi, g->ch, ph))) continue;
                X = (LONG)floor(ex) - 1; Y = (LONG)floor(ey) - 1;
                q0 = max(max(X, dx0), 0); q1 = max(max(Y, dy0), 0);
                q2 = min(min(X + m->w, dx1), g_ms_rw); q3 = min(min(Y + m->h, dy1), g_ms_rh);
                for (y = q1; y < q3; y++) {
                    DWORD *o = g_ms_out + y * g_ms_rw;
                    const BYTE *mo = m->o + (y - Y) * m->w - X, *ma = m->a + (y - Y) * m->w - X;
                    for (x = q0; x < q2; x++) {
                        LONG op = mo[x], cv;
                        DWORD col;
                        if (!op) continue;
                        cv = ma[x] >= op ? 256 : (ma[x] * 256 + op / 2) / op;
                        col = rz_ms_lerp(bg, fg, cv);
                        o[x] = op == 255 ? col : rz_ms_lerp(o[x], col, op + (op >> 7));
                    }
                }
                g_mlb_ndraw++;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENULBL> fault 0x%08lX drawing the labels", GetExceptionCode()); }
    QueryPerformanceCounter(&t1);
    g_mlb_t += t1.QuadPart - t0.QuadPart;
    if (!g_mlb_beat) g_mlb_beat = GetTickCount();
    if (GetTickCount() - g_mlb_beat >= 10000 && g_freq.QuadPart) {
        logf("MENULBL> 10 s: %lu label paints taken, %lu glyphs drawn sharp, %lu composes with a window over the menu, %.3f ms drawing",
             g_mlb_ncap, g_mlb_ndraw, g_mlb_nhid, 1000.0 * (double)g_mlb_t / (double)g_freq.QuadPart);
        g_mlb_ncap = g_mlb_ndraw = g_mlb_nhid = 0; g_mlb_t = 0; g_mlb_beat = GetTickCount();
    }
}

/* ---- every present: the labels follow the scaled / 1:1 state */
static void mlb_present(void) {
    BYTE *menu, *kids[256];
    int want, nk, k, n = 0;
    menu = IsBadReadPtr((void *)MLB_MAINMENU, 4) ? NULL : *(BYTE **)MLB_MAINMENU;
    if (menu != g_mlb_menu) { mlb_reset(menu); g_mlb_menu = menu; g_mlb_want = -1; }
    if (!menu) return;
    nt_install();
    {   static int last = -1;
        __try { g_mlb_clear = !mlb_foreign(menu); } __except (EXCEPTION_EXECUTE_HANDLER) { g_mlb_clear = 0; }
        if (g_mlb_clear != last && g_ms_on) {
            last = g_mlb_clear;
            if (!g_mlb_clear && g_mlb_fw && !IsBadReadPtr(g_mlb_fw, 0x24))
                logf("MENULBL> a window is over the menu: 0x%08lX vtable 0x%08lX id 0x%08lX parent 0x%08lX [%ld %ld %ld %ld]", (DWORD)g_mlb_fw, *(DWORD *)g_mlb_fw,
                     ho_v(g_mlb_fw, 0xe8, 0, 0, 0, 0, 0, 0), *(DWORD *)(g_mlb_fw + 0x3c), ((LONG *)(g_mlb_fw + 0x14))[0], ((LONG *)(g_mlb_fw + 0x14))[1],
                     ((LONG *)(g_mlb_fw + 0x14))[2], ((LONG *)(g_mlb_fw + 0x14))[3]);
            else logf("MENULBL> no window over the menu");
        }
    }
    want = mlb_want_now();
    if (want == g_mlb_want) return;
    g_mlb_want = want;
    __try {
        nk = mlb_children(menu, kids, 256);
        for (k = 0; k < nk; k++) if (mlb_is_label(kids[k])) { ho_v(kids[k], 0x150, 0, 0, 0, 0, 0, 0); n++; }   /* InvalidateSelf */
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENULBL> fault 0x%08lX invalidating the labels", GetExceptionCode()); }
    logf("MENULBL> menu 0x%08lX: labels %s (%d invalidated)%s", (DWORD)menu, want ? "drawn sharp at the scaled size" : "drawn by the game", n,
         !g_mlb_clear && g_ms_on ? ", a window is over the menu" : "");
    if (!g_mlb_clear && g_ms_on && g_mlb_fw && !IsBadReadPtr(g_mlb_fw, 0x24))
        logf("MENULBL> the window over the menu: 0x%08lX vtable 0x%08lX id 0x%08lX [%ld %ld %ld %ld]", (DWORD)g_mlb_fw, *(DWORD *)g_mlb_fw,
             ho_v(g_mlb_fw, 0xe8, 0, 0, 0, 0, 0, 0), ((LONG *)(g_mlb_fw + 0x14))[0], ((LONG *)(g_mlb_fw + 0x14))[1], ((LONG *)(g_mlb_fw + 0x14))[2], ((LONG *)(g_mlb_fw + 0x14))[3]);
}

static void mlb_install(void) {
    DWORD *slot = (DWORD *)(MLB_VT_LABEL + 0x144), old;
    if (!g_mlb_on) { logf("MENULBL> off (SC3RESIZE_MENULBL=0 or [interface] menu_sharp_labels=0): labels drawn by the game"); return; }
    if (IsBadReadPtr(slot, 4) || *slot != MLB_PAINT || IsBadReadPtr((void *)MLB_PAINT, 6)) {
        logf("MENULBL> cSC3WinMainMenuLabel vt+0x144 = %08lX, not 0x%08lX: off", IsBadReadPtr(slot, 4) ? 0 : *slot, MLB_PAINT);
        return;
    }
    if (!VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old)) return;
    g_mlb_orig = (void *)*slot;
    InterlockedExchange((LONG volatile *)slot, (LONG)(DWORD)mlb_paint);
    g_nt_capture = mlb_capture;
    g_ml_dirty = mlb_dirty; g_ml_post = mlb_post; g_ml_present = mlb_present;
    g_mlb_hooked = 1;   /* no restore (task onramp) */
    logf("MENULBL> on: cSC3WinMainMenuLabel GZPaint (vt+0x144) wrapped; labels drawn sharp while MENUSCALE scales the menu");
}

/* ---- mods page row (beside the menu buttons' one), live */
static int g_mlb_page0;
static int mlb_page_build(void *fac, void *win, int es, DWORD col, DWORD id, int x, int y, int w) {
    g_mlb_page0 = g_mlb_on;
    return mp_checkbox(fac, win, id, SC3TR(es, "menulbl.page_box", "Textos del men\xfa n\xedtidos", "Sharp menu text"), g_mlb_on, x, y, w, col);
}
static int mlb_page_close(void *win, DWORD id) {
    char p[MAX_PATH];
    int v = pp_read_box(win, id);
    if (v < 0 || v == g_mlb_page0) return 0;
    ho_ini_path(p, sizeof(p));
    WritePrivateProfileStringA("interface", "menu_sharp_labels", v ? "1" : "0", p);
    g_mlb_on = v;
    if (!g_mlb_hooked) logf("MENULBL> saved menu_sharp_labels=%d for the next start (hooks not in this run)", v);
    else logf("MENULBL> sharp labels %s from the mods page", v ? "on" : "off");
    return 1;
}
