/* ======================================================================================================= BRIDGEPICK
 * (stream bridgepick, round 2026-12-09, owner item 6). #included by sc3resize.c after ROADMENU. The window half of the
 * bridge type chooser: sc3netmod's BRIDGEPICK block (sc3netmod_bridgepick.c) replaces the stock bridge question with a
 * call to the export below when the span fits 2 or more bridge types. Evidence: verify/bridgepick/RESULTS.md.
 *
 *   int sc3resize_bridgepick_ask(int net, int cells, const SC3BP_ITEM *items, int n, int *pick)
 *     -> 1 Yes (*pick = the row picked), 0 No, -1 the window could not open (the caller asks the stock question).
 *
 * The window is the exe's plain cGZWinGenDlg (ctor 0x00444c61 style 0, vtable 0x004d40b0, the sc3mp_ui.c / ROADMENU
 * recipe), so DLGSCALE scales it and the dialog poll centres it. It runs MODAL, like the stock question it replaces:
 * cIGZWinMgr::DoModalWin(main, win) (SIMUI 0x10085091 manager, vt+0x9c -> vt+0xa0 = GZWIND 0x10020971
 * sc3_gzwin_run_modal_loop [CONFIRMED @ GZWIND 0x10020971]: it adds the window to the main window (vt+0x34), pumps
 * messages until 0x700 (GZ message 0xd) arrives with wParam = the window, removes it (vt+0x38) and returns lParam).
 * Yes / No post that message with cIGZWinMgr::GZWinMsgPost(0xd, win, answer) (vt+0x44), as the cheat code dialog does.
 * Init (from that ChildAdd) needs the background, so it is composed before; the controls are added on the first frame
 * of the modal loop (bpw_tick, the per-frame heartbeat keeps running there, as CIVDLG's cd_tick).
 *
 * Contents: one row per type (a check box used as a radio row: name and price), the selected type's picture
 * (mods\netmod\bridgepick\<look>.bmp, 24-bit, drawn into the background raster; "No picture" when the file is missing),
 * the question with the price (times the rows of an avenue / boulevard drag: ROADMENU's g_rdm_inb / g_rdm_ask_rows_left)
 * and Yes / No. The stock pick is selected when the window opens, so Yes with no change builds what the game builds.
 * BRIDGEPRICE (stream bridgeprice 12-09): every row carries its own price (the stock price x the type's factor, sc3netmod
 * sc3netmod_bridgeprice.c), the question line follows the selected row, the note says so when the prices differ.
 * Off: SC3NETMOD_BRIDGEPICK=0 (sc3netmod never calls it).
 *
 * BPFPS (stream bpfps 12-09 part 2: the city redrew at 2-6 fps behind this window, the stock question about 10). Measured
 * with sysmem=0 (SC3PERF_LOCKLOG=1, verify/bpfps/RESULTS.md): 99.6% of the frame's surface Locks came from GZGraphicD
 * 0x100148f8 <- GZServiceD 0x10006ea2, the glyph copy of sc3_gzsvc_draw_font_glyph 0x10006e54 (one converting Blt + Lock
 * per glyph), about 800 a frame: every label and check box caption repaints its text on every frame the city under the
 * window redraws. So the text is drawn ONCE into the window's background raster with the game's own font call
 * (cIGZFont::DrawTextA vt+0x8c, GZServiceD 0x1000736f, font from the factory vt+0x14 as the labels use), and per frame the
 * window blits one raster. A selection change copies the caption and question boxes back from a clean copy (g_bpw_R0) and
 * draws their new text. The check boxes have no caption (their box and click rect stay), Si / No stay buttons (3 glyphs).
 * NATIVETEXT keeps it sharp at the dialog scale: its glyph records follow 1:1 Blts from the raster (as the RCI letters).
 * SC3RESIZE_BPFPS=0: the labels and captions as before.
 *
 * BPTOTAL (stream bptotal 12-09 part 3; pendtests: the boulevard showed $11,220 and took $11,970). The money a drag over
 * water takes is ONE withdrawal: the bridge price plus the drag's own cost (the cost the drag label shows: road cells,
 * approaches, every row), SIMNTWRK FUN_10014a23 0x10014dce..0x100151bc (sc3netmod_bridgepick.c BPTOTAL block). sc3netmod
 * calls sc3resize_bridgepick_total before the window opens with, per type, the bridge price of the whole drag (every row)
 * and the drag cost. Layout then: each row shows its type's bridge price for the whole drag; under the note one line
 * "Puente $A + calle $B = $C" (calle / avenida / bulevar / via) for the selected type; the question "Construir por $C?"
 * (with the rows); both redrawn on a selection change (text in the raster, as BPFPS). Without the call (old sc3netmod,
 * SC3NETMOD_BPTOTAL=0): the window as before. */
typedef struct { const char *name; const char *thumb; LONG price; int minlen; int dflt; } SC3BP_ITEM;

#define BPW_W      540
#define BPW_FRAME  8
#define BPW_TITLE  26
#define BPW_ROWDY  20
#define BPW_PICW   176
#define BPW_PICH   112
#define BPW_MAXN   24
#define BPW_CBX    16             /* BPFPS: a row's text right of its check box (the check box caption's offset, measured) */
#define BPW_LPAD   2              /* BPFPS: a label's text starts 2 px into its box (measured against the label build) */
#define BPW_ID     0x42505700     /* "BPW" */
enum { BPW_ID_TITLE = BPW_ID + 1, BPW_ID_HEAD, BPW_ID_ASK, BPW_ID_NOTE, BPW_ID_YES, BPW_ID_NO, BPW_ID_CAP, BPW_ID_CAP2, BPW_ID_TOTAL, BPW_ID_ROW0 = BPW_ID + 0x40 };
#define WM_BPW_ENDMODAL 0x700

static BYTE  *g_bpw_dlg;               /* the window while the modal loop runs */
static void  *g_bpw_R;                 /* its background raster (ours) */
static int    g_bpw_built, g_bpw_n, g_bpw_sel, g_bpw_rows, g_bpw_cells, g_bpw_h, g_bpw_ylist, g_bpw_ybot;
static const SC3BP_ITEM *g_bpw_it;
static int    g_bpw_lastchk[BPW_MAXN];
static int    g_bpw_drawn = -1;
static volatile LONG g_bpw_ending;   /* Yes / No posted: the modal loop removes the window, the tick leaves it alone */
static int    g_bpw_bake = 1;        /* BPFPS: text in the raster (SC3RESIZE_BPFPS=0: labels) */
static void  *g_bpw_R0;              /* BPFPS: the raster with the fixed text only, the source of the redrawn boxes */
static LONG   g_bpw_tot[BPW_MAXN];   /* BPTOTAL: per type, the bridge price of the whole drag (every row) */
static LONG   g_bpw_drag;            /* BPTOTAL: the drag's own cost (every row) */
static int    g_bpw_tset, g_bpw_tnet, g_bpw_trows;   /* set by sc3resize_bridgepick_total for the next window */
static int    g_bpw_hastot, g_bpw_yask;              /* this window: totals shown; y of the question / buttons */
#define BPW_TOTDY 20

/* BPTOTAL: sc3netmod, right before sc3resize_bridgepick_ask: bridge[i] = type i's bridge price for the whole drag,
   drag = the drag's own cost (what FUN_10014a23 adds), net 1 road / 2 rail, rows = the drag's rows */
__declspec(dllexport) void __cdecl sc3resize_bridgepick_total(const LONG *bridge, int n, LONG drag, int net, int rows) {
    int i;
    g_bpw_tset = 0;
    if (!bridge || n < 1 || n > BPW_MAXN || drag < 0) return;
    for (i = 0; i < n; i++) g_bpw_tot[i] = bridge[i];
    g_bpw_drag = drag; g_bpw_tnet = net; g_bpw_trows = rows > 0 ? rows : 1; g_bpw_tset = n;
}

static BYTE *bpw_sui(void) { return (BYTE *)GetModuleHandleA("SIMUI.DLL"); }
static void *bpw_fac(void) { BYTE *s = bpw_sui(); return s ? ((void *(__cdecl *)(void))(s + 0x85065))() : NULL; }
static DWORD bpw_col(int r, int g, int b) {
    BYTE *s = bpw_sui();
    void *cs = s ? ((void *(__cdecl *)(void))(s + 0x85039))() : NULL;
    return cs ? (ho_v(cs, 0x84, 3, (DWORD)r, (DWORD)g, (DWORD)b, 0, 0) & 0xffff) : 0;
}
static int bpw_exe_ok(void) {   /* the exe functions used, as shipped (ROADMENU's check, kept here) */
    static const BYTE k_gendlg[] = { 0x56, 0x8b, 0xf1, 0xe8, 0x2d, 0xb6, 0xff, 0xff, 0x33, 0xc0 };
    static const BYTE k_bufc[]   = { 0x55, 0x8b, 0xec, 0x51, 0x51, 0x56, 0x8b, 0xf1, 0x57, 0x83 };
    static const BYTE k_bufd[]   = { 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0xc7, 0x06, 0xac, 0xa5 };
    static const BYTE k_rzwcm[]  = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x8c, 0xac, 0x4f, 0x00 };
    return (DWORD)GetModuleHandleA(NULL) == 0x400000 && !memcmp((void *)0x00444c61, k_gendlg, sizeof(k_gendlg)) &&
           !memcmp((void *)0x00487553, k_bufc, sizeof(k_bufc)) && !memcmp((void *)0x004875d1, k_bufd, sizeof(k_bufd)) &&
           !memcmp((void *)0x0047037b, k_rzwcm, sizeof(k_rzwcm)) && *(const BYTE *)0x004b4890 == 0xff;
}
static void *bpw_wm(void) { BYTE *s = bpw_sui(); return s ? ((void *(__cdecl *)(void))(s + 0x85091))() : NULL; }

/* a raster of w x h in the screen format (sc3mp_ui.c compose_bg recipe); NULL on failure */
static void *bpw_raster(BYTE *p, int w, int h) {
    void *gfx = ((void *(__cdecl *)(void))(bpw_sui() + 0x85039))(), *R = NULL;
    DWORD a[7], fmt[2], *fp;
    if (!gfx) return NULL;
    ho_v(gfx, 0x14, 1, (DWORD)&R, 0, 0, 0, 0);
    if (!R) return NULL;
    fp = (DWORD *)ho_v(gfx, 0x28, 2, (DWORD)fmt, 0, 0, 0, 0);
    a[0] = (DWORD)w; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (ho_v(p, 0xf0, 1, 0x100000, 0, 0, 0, 0) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(rz_thiscall_ret(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) { ho_v(R, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    return R;
}

/* the body tile, then a raster of the window's size with the frame bands, the title plate and the picture well
   (ROADMENU rdm_bg / sc3mp_ui.c compose_bg, kept here so the panel's own layout can change freely) */
static void bpw_bg(BYTE *p, int w, int h, int px, int py) {
    void *wcm = ((void *(__cdecl *)(void))0x0047037b)(), *R = NULL, *tile;
    static const DWORD k_ids[2][2] = { { 0x82b9b75b, 0xe2b14588 }, { 0xe2b14588, 0x82b9b75b } };
    DWORD buf[2], ct[2], a[7];
    LONG tw, th, x, y, r[4], d[4];
    int k, j;
    if (wcm && ho_v(wcm, 0x24, 1, 8, 0, 0, 0, 0)) return;   /* the framework has its own background */
    for (k = 0; k < 2 && !*(DWORD *)(p + 0xb4); k++) {
        ct[0] = 4; ct[1] = 0x10;
        a[0] = k_ids[k][0]; a[1] = k_ids[k][1]; a[2] = 0; a[3] = (DWORD)ct;
        buf[0] = buf[1] = 0;
        rz_thiscall_ret(buf, (void *)0x00487553, a, 4);
        if (buf[1]) { ho_v((void *)buf[1], 0x04, 0, 0, 0, 0, 0, 0); *(DWORD *)(p + 0xb4) = buf[1]; }
        rz_thiscall_ret(buf, (void *)0x004875d1, NULL, 0);
    }
    tile = *(void **)(p + 0xb4);
    if (!tile || !(R = bpw_raster(p, w, h))) return;
    tw = (LONG)ho_v(tile, 0x38, 0, 0, 0, 0, 0, 0); th = (LONG)ho_v(tile, 0x3c, 0, 0, 0, 0, 0, 0);
    for (y = 0; tw > 0 && th > 0 && y < h; y += th)
        for (x = 0; x < w; x += tw) {
            r[0] = 0; r[1] = 0; r[2] = tw; r[3] = th; d[0] = x; d[1] = y; d[2] = x + tw; d[3] = y + th;
            ho_v(R, 0x118, 4, (DWORD)tile, (DWORD)r, (DWORD)d, 0, 0);
        }
    {   DWORD cl = bpw_col(0x7b, 0x8a, 0xff), cs[4];
        static const int t0[4] = { 0, 1, 2, 7 }, t1[4] = { 1, 2, 7, 8 };
        cs[0] = bpw_col(0x84, 0x82, 0x84); cs[1] = bpw_col(0xff, 0xff, 0xff); cs[2] = bpw_col(0xc6, 0xc7, 0xff); cs[3] = cl;
#define BPW_FILL(x0, y0, x1, y1, c) (r[0] = (x0), r[1] = (y0), r[2] = (x1), r[3] = (y1), ho_v(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
        for (j = 0; j < 4; j++) {
            BPW_FILL(t0[j], t0[j], w - t0[j], t1[j], cs[j]);
            BPW_FILL(t0[j], h - t1[j], w - t0[j], h - t0[j], cs[j]);
            BPW_FILL(t0[j], t1[j], t1[j], h - t1[j], cs[j]);
            BPW_FILL(w - t1[j], t1[j], w - t0[j], h - t1[j], cs[j]);
        }
        BPW_FILL(BPW_FRAME, BPW_FRAME, w - BPW_FRAME, BPW_FRAME + BPW_TITLE, bpw_col(0x7b, 0x92, 0xff));
        BPW_FILL(BPW_FRAME, BPW_FRAME + BPW_TITLE, w - BPW_FRAME, BPW_FRAME + BPW_TITLE + 1, cl);
        BPW_FILL(px - 2, py - 2, px + BPW_PICW + 2, py + BPW_PICH + 2, cs[0]);          /* the picture well */
        BPW_FILL(px - 1, py - 1, px + BPW_PICW + 1, py + BPW_PICH + 1, cs[1]);
#undef BPW_FILL
    }
    *(void **)(p + 0xb4) = R;
    *(DWORD *)(p + 0xd4) = 1;   /* style 1: blit the raster once (sc3mp_ui.c, measured) */
    ho_v(tile, 0x08, 0, 0, 0, 0, 0, 0);
}

static void *bpw_label(void *fac, BYTE *win, DWORD id, const char *text, int x, int y, int w, int h, DWORD colour, DWORD font) {
    BYTE s[0x20];
    void *lbl, *lw = NULL;
    ho_str(s, text);
    lbl = (void *)ho_v(fac, 0x44, 2, id, (DWORD)s, 0, 0, 0);
    if (lbl) {
        ho_v(lbl, 0x40, 1, ho_v(fac, 0x14, 1, font, 0, 0, 0, 0), 0, 0, 0, 0);
        ho_v(lbl, 0x24, 1, colour, 0, 0, 0, 0);
        lw = (void *)ho_v(lbl, 0x0c, 0, 0, 0, 0, 0, 0);
        ho_v(lw, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
        ho_v(lw, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + h), 0);
        ho_v(lbl, 0x44, 1, 1, 0, 0, 0, 0);
        if (!(ho_v(win, 0x34, 1, (DWORD)lw, 0, 0, 0, 0) & 0xff)) { ho_v(lw, 0x28, 0, 0, 0, 0, 0, 0); lw = NULL; }
        ho_v(lbl, 0x08, 0, 0, 0, 0, 0, 0);
    }
    ho_str_free(s);
    return lw;
}

/* BPFPS: one line of text into raster R with the factory's font `font` (the labels' fonts: 0xd title, 0xf body) in the
   box (x, y, w, h): the font's line (+0x1c) centred in h, glyphs past x + w left out (DrawTextA vt+0x8c clips per glyph).
   Colours as cGZWinText::GZPaint (GZWIND 0x1000ef09) passes them to DrawTextPara (GZServiceD 0x10007c20): the text
   colour and an antialias end colour, set with SetFontColorAndAntialiasColor vt+0x38 (GZServiceD 0x100071b2). A label's
   end colour is GetFontAntialiasColor vt+0x30 at its SetFont (cGZWinText::SetFont GZWIND 0x1000ed8c), and that getter
   reads palette entry 16 of the shared font (GZServiceD 0x10006e2d), so it is whatever the font's last user left:
   aa = 0 takes that too (the body font, 0 pixels different from the label build at x1 and 150 %), the title passes its
   plate colour (its anti-aliased edge, 77 px, differed from the label build). Both colours are put back. */
static void bpw_text(void *R, DWORD font, DWORD colour, DWORD aa, const char *t, int x, int y, int w, int h) {
    void *fac = bpw_fac(), *f;
    LONG fh = 0, rc[4];
    DWORD oc, oa;
    if (!R || !fac || !t || !t[0] || !(f = (void *)ho_v(fac, 0x14, 1, font, 0, 0, 0, 0))) return;
    if (!IsBadReadPtr((BYTE *)f + 0x1c, 4)) fh = *(LONG *)((BYTE *)f + 0x1c);
    if (fh > 0 && fh < h) y += (h - fh) / 2;
    x += BPW_LPAD; w -= BPW_LPAD;
    rc[0] = x; rc[1] = 0; rc[2] = x + w; rc[3] = g_bpw_h;
    oc = ho_v(f, 0x2c, 0, 0, 0, 0, 0, 0);                                   /* GetFontColor */
    oa = ho_v(f, 0x30, 0, 0, 0, 0, 0, 0);                                   /* GetFontAntialiasColor */
    if (!(ho_v(f, 0x38, 2, colour, aa ? aa : oa, 0, 0, 0) & 0xff)) return;  /* SetFontColorAndAntialiasColor */
    {   DWORD a[6];
        a[0] = (DWORD)R; a[1] = (DWORD)x; a[2] = (DWORD)y; a[3] = (DWORD)t; a[4] = (DWORD)lstrlenA(t); a[5] = (DWORD)rc;
        rz_thiscall_ret(f, (void *)(*(DWORD **)f)[0x8c / 4], a, 6);         /* DrawTextA(buffer, x, y, s, n, clip) */
    }
    ho_v(f, 0x38, 2, oc, oa, 0, 0, 0);
}

/* BPFPS: box (x, y, w, h) of the raster back to the clean copy (fixed text only) */
static void bpw_restore(int x, int y, int w, int h) {
    LONG r[4];
    if (!g_bpw_R || !g_bpw_R0) return;
    r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
    ho_v(g_bpw_R, 0x118, 4, (DWORD)g_bpw_R0, (DWORD)r, (DWORD)r, 0, 0);
}

/* a 24-bit BI_RGB .bmp (bottom-up or top-down) into *px (RGB, top-down); 0 = no file / not that format */
static int bpw_bmp(const char *path, BYTE **px, int *w, int *h) {
    HANDLE f;
    DWORD got, sz;
    BYTE *b;
    int W, H, top, stride, y;
    *px = NULL;
    if (!path || !path[0]) return 0;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(f, NULL);
    b = sz > 54 && sz < (4u << 20) ? (BYTE *)malloc(sz) : NULL;
    if (!b || !ReadFile(f, b, sz, &got, NULL) || got != sz) { CloseHandle(f); free(b); return 0; }
    CloseHandle(f);
    W = *(LONG *)(b + 18); H = *(LONG *)(b + 22); top = H < 0; if (top) H = -H;
    if (b[0] != 'B' || b[1] != 'M' || *(WORD *)(b + 28) != 24 || *(DWORD *)(b + 30) != 0 || W <= 0 || H <= 0 || W > 1024 || H > 1024) { free(b); return 0; }
    stride = (W * 3 + 3) & ~3;
    if (*(DWORD *)(b + 10) + (DWORD)stride * H > sz) { free(b); return 0; }
    *px = (BYTE *)malloc(W * H * 3);
    for (y = 0; y < H; y++) {
        const BYTE *s = b + *(DWORD *)(b + 10) + stride * (top ? y : H - 1 - y);
        BYTE *d = *px + y * W * 3;
        int x;
        for (x = 0; x < W; x++) { d[3 * x] = s[3 * x + 2]; d[3 * x + 1] = s[3 * x + 1]; d[3 * x + 2] = s[3 * x]; }
    }
    free(b);
    *w = W; *h = H;
    return 1;
}

/* the selected row's picture into the raster's well, scaled down to fit (nearest), on the well colour */
static void bpw_draw_pic(int i) {
    BYTE *px = NULL;
    int w = 0, h = 0, x, y, px0 = BPW_W - BPW_FRAME - 10 - BPW_PICW, py0 = g_bpw_ylist;
    void *R = g_bpw_R;
    LONG r[4];
    DWORD bg, last = 0xffffffff, lc = 0;
    double s;
    if (!R || i < 0 || i >= g_bpw_n) return;
    bg = bpw_col(0x31, 0x34, 0x5a);
    r[0] = px0; r[1] = py0; r[2] = px0 + BPW_PICW; r[3] = py0 + BPW_PICH;
    ho_v(R, 0x7c, 3, bg, (DWORD)r, 0, 0, 0);
    if (bpw_bmp(g_bpw_it[i].thumb, &px, &w, &h)) {
        int ow, oh, ox, oy;
        s = (double)BPW_PICW / w; if ((double)BPW_PICH / h < s) s = (double)BPW_PICH / h; if (s > 1.0) s = 1.0;
        ow = (int)(w * s); oh = (int)(h * s); ox = px0 + (BPW_PICW - ow) / 2; oy = py0 + (BPW_PICH - oh) / 2;
        for (y = 0; y < oh; y++) {   /* Fill (vt+0x7c, no lock needed, as the frame bands) per run of one colour: SetPixel
                                          (vt+0xb8) faulted on this raster (measured 2026-12-09, it needs a Lock) */
            int x0 = 0;
            for (x = 0; x <= ow; x++) {
                DWORD key = 0xffffffff;
                if (x < ow) { const BYTE *c = px + ((int)(y / s) * w + (int)(x / s)) * 3; key = (c[0] << 16) | (c[1] << 8) | c[2]; }
                if (x == ow || (x > x0 && key != last)) {
                    LONG rr[4];
                    rr[0] = ox + x0; rr[1] = oy + y; rr[2] = ox + x; rr[3] = oy + y + 1;
                    if (x > x0) ho_v(R, 0x7c, 3, lc, (DWORD)rr, 0, 0, 0);
                    x0 = x;
                }
                if (x < ow && key != last) { last = key; lc = bpw_col((int)(key >> 16), (int)((key >> 8) & 0xff), (int)(key & 0xff)); }
            }
            last = 0xffffffff;
        }
        free(px);
    }
    g_bpw_drawn = i;
}

static void bpw_set_caption(DWORD id, const char *t) {
    BYTE s[0x20];
    void *c = mp_child(g_bpw_dlg, id);
    if (!c) return;
    ho_str(s, t); ho_v(c, 0x10c, 1, (DWORD)s, 0, 0, 0, 0); ho_str_free(s);
    ho_v(c, 0x154, 0, 0, 0, 0, 0, 0);
}

/* the bridge price row i shows: BPTOTAL the whole drag's, else its price times the rows */
static LONG bpw_bridge(int i) {
    return g_bpw_hastot ? g_bpw_tot[i] : g_bpw_it[i].price * (g_bpw_rows > 0 ? g_bpw_rows : 1);
}

/* BPTOTAL: "Puente $A + calle $B = $C" for row i */
static void bpw_total_text(char *t, int cap, int i) {
    char a[24], b[24], c[24];
    int es = ho_spanish();
    const char *part = g_bpw_tnet == 2 ? SC3TR(es, "bridgepick.part_rail", "v\xed" "a", "track")
                     : g_bpw_trows >= 3 ? SC3TR(es, "bridgepick.part_blvd", "bulevar", "boulevard")
                     : g_bpw_trows == 2 ? SC3TR(es, "bridgepick.part_avenue", "avenida", "avenue")
                     : SC3TR(es, "bridgepick.part_road", "calle", "road");
    cd_money(a, g_bpw_tot[i]); cd_money(b, g_bpw_drag); cd_money(c, g_bpw_tot[i] + g_bpw_drag);
    _snprintf(t, cap, SC3TR(es, "bridgepick.total_line", "Puente $%s + %s $%s = $%s", "Bridge $%s + %s $%s = $%s"), a, part, b, c);
    t[cap - 1] = 0;
}

/* the question line for row i: its price times the rows (BRIDGEPRICE: each type has its own price); BPTOTAL: the total */
static void bpw_ask_text(char *t, int cap, int i) {
    char m[24];
    int es = ho_spanish();
    if (g_bpw_hastot) {
        cd_money(m, g_bpw_tot[i] + g_bpw_drag);
        if (g_bpw_trows > 1)
            _snprintf(t, cap, SC3TR(es, "bridgepick.ask_total_rows", "\xbf" "Construir por $%s (%d filas)?", "Build it for $%s (%d rows)?"), m, g_bpw_trows);
        else _snprintf(t, cap, SC3TR(es, "bridgepick.ask_total", "\xbf" "Construir por $%s?", "Build it for $%s?"), m);
        t[cap - 1] = 0;
        return;
    }
    cd_money(m, g_bpw_it[i].price * (g_bpw_rows > 0 ? g_bpw_rows : 1));
    if (g_bpw_rows > 1)
        _snprintf(t, cap, SC3TR(es, "bridgepick.ask_rows", "\xbf" "Construir el puente por $%s (%d filas)?",
                                "Build the bridge for $%s (%d rows)?"), m, g_bpw_rows);
    else _snprintf(t, cap, SC3TR(es, "bridgepick.ask", "\xbf" "Construir el puente por $%s?", "Build the bridge for $%s?"), m);
    t[cap - 1] = 0;
}

static void bpw_select(int i) {
    int k, es = ho_spanish();
    if (i < 0 || i >= g_bpw_n) return;
    g_bpw_sel = i;
    for (k = 0; k < g_bpw_n; k++) {
        void *o = NULL;
        if ((ho_v(g_bpw_dlg, 0x80, 3, BPW_ID_ROW0 + k, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) {
            int on = (ho_v(o, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0;
            if (on != (k == i)) ho_v(o, 0x34, 1, k == i ? 1 : 0, 0, 0, 0, 0);
            g_bpw_lastchk[k] = k == i;
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
        }
    }
    if (g_bpw_drawn != i) bpw_draw_pic(i);
    {   /* the caption under the picture on two lines (a label does not wrap): split at the last space that fits */
        char t[160], a[96], b[96];
        int k, cut = -1, fit = 26;
        if (g_bpw_it[i].thumb) lstrcpynA(t, g_bpw_it[i].name, sizeof(t));
        else _snprintf(t, sizeof(t), "%s (%s)", g_bpw_it[i].name, SC3TR(es, "bridgepick.nopic", "sin imagen", "no picture"));
        t[sizeof(t) - 1] = 0;
        if (lstrlenA(t) <= fit) { lstrcpynA(a, t, sizeof(a)); b[0] = 0; }
        else {
            for (k = 0; t[k] && k <= fit; k++) if (t[k] == ' ') cut = k;
            if (cut < 0) cut = fit;
            lstrcpynA(a, t, cut + 1 < (int)sizeof(a) ? cut + 1 : (int)sizeof(a));
            lstrcpynA(b, t + cut + (t[cut] == ' '), sizeof(b));
        }
        if (g_bpw_bake && g_bpw_R0) {                      /* BPFPS: redraw the two caption boxes and the question box */
            int px0 = BPW_W - BPW_FRAME - 10 - BPW_PICW;
            DWORD txt = bpw_col(0x31, 0x34, 0x7b);
            bpw_restore(px0, g_bpw_ylist + BPW_PICH + 4, BPW_PICW, 32);
            bpw_text(g_bpw_R, 0xf, txt, 0, a, px0, g_bpw_ylist + BPW_PICH + 4, BPW_PICW, 16);
            bpw_text(g_bpw_R, 0xf, txt, 0, b, px0, g_bpw_ylist + BPW_PICH + 20, BPW_PICW, 16);
            if (g_bpw_hastot) {                            /* BPTOTAL: the total line under the note */
                bpw_total_text(t, sizeof(t), i);
                bpw_restore(16, g_bpw_ybot + BPW_TOTDY, BPW_W - 32, 16);
                bpw_text(g_bpw_R, 0xf, txt, 0, t, 16, g_bpw_ybot + BPW_TOTDY, BPW_W - 32, 16);
            }
            bpw_ask_text(t, sizeof(t), i);
            bpw_restore(16, g_bpw_yask + 4, BPW_W - 32 - 2 * 96, 16);
            bpw_text(g_bpw_R, 0xf, txt, 0, t, 16, g_bpw_yask + 4, BPW_W - 32 - 2 * 96, 16);
        } else {
        bpw_set_caption(BPW_ID_CAP, a);
        bpw_set_caption(BPW_ID_CAP2, b);
        if (g_bpw_built) {                                 /* BRIDGEPRICE: the question follows the selected type's price */
            if (g_bpw_hastot) { bpw_total_text(t, sizeof(t), i); bpw_set_caption(BPW_ID_TOTAL, t); }   /* BPTOTAL */
            bpw_ask_text(t, sizeof(t), i);
            bpw_set_caption(BPW_ID_ASK, t);
        } } }
    ho_v(g_bpw_dlg, 0x154, 0, 0, 0, 0, 0, 0);
}

static void bpw_end(int answer) {
    void *wm = bpw_wm();
    if (!g_bpw_dlg || !wm) return;
    InterlockedExchange(&g_bpw_ending, 1);
    ho_v(wm, 0x44, 3, 0xd, (DWORD)g_bpw_dlg, (DWORD)answer, 0, 0);   /* GZWinMsgPost(0xd, win, answer): ends DoModalWin */
}

/* every child notification of the window (cGZWinGenDlg::GZOnCommand 0x00445022, no NULL test of the callback) */
static void __cdecl bpw_cmd(DWORD cmd, DWORD win, void *ctx) {
    DWORD id = 0;
    (void)ctx;
    __try {
        if (!g_bpw_dlg || !g_bpw_built || g_bpw_ending) return;
        if (win && !IsBadReadPtr((void *)win, 4)) id = ho_v((void *)win, 0xe8, 0, 0, 0, 0, 0, 0);   /* GetID */
        if (id >= BPW_ID_ROW0 && id < BPW_ID_ROW0 + (DWORD)g_bpw_n) { bpw_select((int)(id - BPW_ID_ROW0)); return; }
        if (cmd != 0x10) return;
        if (id == BPW_ID_YES) { logf("BRIDGEPICK> Yes, row %d (%s)", g_bpw_sel + 1, g_bpw_it[g_bpw_sel].name); bpw_end(1); }
        else if (id == BPW_ID_NO) { logf("BRIDGEPICK> No"); bpw_end(0); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("BRIDGEPICK> fault 0x%08lX in a click", GetExceptionCode()); }
}

/* BPFPS: the fixed text into the raster (title, head line, row names and prices, note), then the clean copy g_bpw_R0 */
static int bpw_bake_static(BYTE *p) {
    DWORD txt = bpw_col(0x31, 0x34, 0x7b), grey = bpw_col(0x79, 0x7d, 0xb5);
    char t[200], m[24];
    int es = ho_spanish(), i, y, px0 = BPW_W - BPW_FRAME - 10 - BPW_PICW, listw = px0 - 16 - 12, same = 1;
    LONG r[4];
    if (!g_bpw_R || !(g_bpw_R0 = bpw_raster(p, BPW_W, g_bpw_h))) return 0;   /* no copy: the labels, nothing drawn */
    bpw_text(g_bpw_R, 0xd, bpw_col(0xde, 0xdf, 0xff), bpw_col(0x7b, 0x92, 0xff), SC3TR(es, "bridgepick.title", "Puente", "Bridge"), BPW_FRAME + 8,
             BPW_FRAME + 2, BPW_W - 2 * BPW_FRAME - 16, 22);
    _snprintf(t, sizeof(t), SC3TR(es, "bridgepick.head", "Este tramo cruza %d celdas. Tipos de puente que caben:",
                                  "This span crosses %d cells. Bridge types that fit:"), g_bpw_cells);
    t[sizeof(t) - 1] = 0;
    bpw_text(g_bpw_R, 0xf, txt, 0, t, 16, BPW_FRAME + BPW_TITLE + 8, BPW_W - 32, 16);
    for (i = 0, y = g_bpw_ylist; i < g_bpw_n; i++, y += BPW_ROWDY) {
        cd_money(m, bpw_bridge(i));
        _snprintf(t, sizeof(t), "%s  $%s", g_bpw_it[i].name, m);
        t[sizeof(t) - 1] = 0;
        bpw_text(g_bpw_R, 0xf, txt, 0, t, 16 + BPW_CBX - BPW_LPAD, y, listw - BPW_CBX + BPW_LPAD, 16);
    }
    for (i = 1; i < g_bpw_n; i++) if (g_bpw_it[i].price != g_bpw_it[0].price) same = 0;
    bpw_text(g_bpw_R, 0xf, grey, 0, same ? SC3TR(es, "bridgepick.note", "Marcado al abrir: el que el juego elige solo. Mismo precio para todos.",
                                              "Ticked when it opens: the one the game picks by itself. Same price for all.")
                                      : SC3TR(es, "bridgepick.note_price", "Marcado: el que el juego elige solo. Más estructura, más caro.",
                                              "Ticked: the one the game picks by itself. More structure costs more."),
             16, g_bpw_ybot, BPW_W - 32, 16);
    r[0] = 0; r[1] = 0; r[2] = BPW_W; r[3] = g_bpw_h;
    ho_v(g_bpw_R0, 0x118, 4, (DWORD)g_bpw_R, (DWORD)r, (DWORD)r, 0, 0);
    return 1;
}

/* the controls, on the first frame of the modal loop (the window is initialized by then) */
static void bpw_build_controls(void) {
    void *fac = bpw_fac();
    BYTE *p = g_bpw_dlg;
    DWORD txt = bpw_col(0x31, 0x34, 0x7b), grey = bpw_col(0x79, 0x7d, 0xb5);
    char t[200], m[24];
    int es = ho_spanish(), i, y, n = 0, px0 = BPW_W - BPW_FRAME - 10 - BPW_PICW, listw = px0 - 16 - 12, same = 1;
    if (!fac || !p) return;
    if (g_bpw_bake && g_bpw_R0) {   /* BPFPS: the text is in the raster already: caption-less check boxes and Si / No only */
        for (i = 0, y = g_bpw_ylist; i < g_bpw_n; i++, y += BPW_ROWDY) {
            BYTE *c;
            n += mp_checkbox(fac, p, BPW_ID_ROW0 + i, "", i == g_bpw_sel, 16, y, listw, txt);
            g_bpw_lastchk[i] = i == g_bpw_sel;
            /* no caption = the box's own size: widen it to the row, so a click on the row's text (drawn in the raster
               under it) still picks the row, as the captioned box did */
            if ((c = (BYTE *)mp_child(p, BPW_ID_ROW0 + i)) && !IsBadReadPtr(c + 0x80, 16)) {
                LONG *l = (LONG *)(c + 0x80), b0 = l[0], b1 = l[1], b2 = l[2], b3 = l[3];
                ho_v(c, 0xc8, 4, (DWORD)b0, (DWORD)b1, (DWORD)(16 + listw), (DWORD)(b3 > b1 ? b3 : b1 + 16), 0);
                if (!i) logf("BRIDGEPICK> row box [%ld %ld %ld %ld] -> [%ld %ld %ld %ld]", b0, b1, b2, b3, l[0], l[1], l[2], l[3]);
            }
        }
        y = g_bpw_yask;
        n += mp_button(fac, p, BPW_ID_YES, SC3TR(es, "bridgepick.yes", "Sí", "Yes"), BPW_W - 16 - 2 * 90 - 8, y, 90, 24);
        n += mp_button(fac, p, BPW_ID_NO, SC3TR(es, "bridgepick.no", "No", "No"), BPW_W - 16 - 90, y, 90, 24);
        g_bpw_built = 1;
        g_bpw_drawn = -1;
        bpw_select(g_bpw_sel);
        logf("BRIDGEPICK> window controls built: %d of %d (text in the window raster)", n, g_bpw_n + 2);
        return;
    }
    (void)same;
    bpw_label(fac, p, BPW_ID_TITLE, SC3TR(es, "bridgepick.title", "Puente", "Bridge"), BPW_FRAME + 8, BPW_FRAME + 2,
              BPW_W - 2 * BPW_FRAME - 16, 22, bpw_col(0xde, 0xdf, 0xff), 0xd);
    _snprintf(t, sizeof(t), SC3TR(es, "bridgepick.head", "Este tramo cruza %d celdas. Tipos de puente que caben:",
                                  "This span crosses %d cells. Bridge types that fit:"), g_bpw_cells);
    t[sizeof(t) - 1] = 0;
    bpw_label(fac, p, BPW_ID_HEAD, t, 16, BPW_FRAME + BPW_TITLE + 8, BPW_W - 32, 16, txt, 0xf);
    y = g_bpw_ylist;
    for (i = 0; i < g_bpw_n; i++, y += BPW_ROWDY) {
        cd_money(m, bpw_bridge(i));
        _snprintf(t, sizeof(t), "%s  $%s", g_bpw_it[i].name, m);
        t[sizeof(t) - 1] = 0;
        n += mp_checkbox(fac, p, BPW_ID_ROW0 + i, t, i == g_bpw_sel, 16, y, listw, txt);
        g_bpw_lastchk[i] = i == g_bpw_sel;
    }
    bpw_label(fac, p, BPW_ID_CAP, "", px0, g_bpw_ylist + BPW_PICH + 4, BPW_PICW, 16, txt, 0xf);    /* two lines */
    bpw_label(fac, p, BPW_ID_CAP2, "", px0, g_bpw_ylist + BPW_PICH + 20, BPW_PICW, 16, txt, 0xf);
    y = g_bpw_ybot;
    for (i = 1; i < g_bpw_n; i++) if (g_bpw_it[i].price != g_bpw_it[0].price) same = 0;
    if (same)   /* BRIDGEPRICE off (or every factor equal): the stock price for every type */
        bpw_label(fac, p, BPW_ID_NOTE, SC3TR(es, "bridgepick.note", "Marcado al abrir: el que el juego elige solo. Mismo precio para todos.",
                                             "Ticked when it opens: the one the game picks by itself. Same price for all."),
                  16, y, BPW_W - 32, 16, grey, 0xf);
    else
        bpw_label(fac, p, BPW_ID_NOTE, SC3TR(es, "bridgepick.note_price", "Marcado: el que el juego elige solo. M\xe1s estructura, m\xe1s caro.",
                                             "Ticked: the one the game picks by itself. More structure costs more."),
                  16, y, BPW_W - 32, 16, grey, 0xf);
    if (g_bpw_hastot) bpw_label(fac, p, BPW_ID_TOTAL, "", 16, y + BPW_TOTDY, BPW_W - 32, 16, txt, 0xf);   /* BPTOTAL */
    y = g_bpw_yask;
    bpw_ask_text(t, sizeof(t), g_bpw_sel);
    bpw_label(fac, p, BPW_ID_ASK, t, 16, y + 4, BPW_W - 32 - 2 * 96, 16, txt, 0xf);
    n += mp_button(fac, p, BPW_ID_YES, SC3TR(es, "bridgepick.yes", "S\xed", "Yes"), BPW_W - 16 - 2 * 90 - 8, y, 90, 24);
    n += mp_button(fac, p, BPW_ID_NO, SC3TR(es, "bridgepick.no", "No", "No"), BPW_W - 16 - 90, y, 90, 24);
    g_bpw_built = 1;
    g_bpw_drawn = -1;
    bpw_select(g_bpw_sel);
    logf("BRIDGEPICK> window controls built: %d of %d", n, g_bpw_n + 2);
}

/* the per-frame heartbeat (sc3resize.c, after rdm_tick) */
static void bpw_tick(void) {
    static int busy;
    if (!g_bpw_dlg || busy || g_bpw_ending) return;
    busy = 1;
    __try {
        if (!*(void **)(g_bpw_dlg + 0x3c)) __leave;          /* no parent: not added yet, or removed when the loop ended */
        if (!g_bpw_built) bpw_build_controls();             /* parent set: added by DoModalWin */
        else {   /* a click on the selected row unticks it: a radio row stays ticked */
            int k;
            for (k = 0; k < g_bpw_n; k++) {
                void *o = NULL;
                int on = -1;
                if ((ho_v(g_bpw_dlg, 0x80, 3, BPW_ID_ROW0 + k, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) {
                    on = (ho_v(o, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0; ho_v(o, 0x08, 0, 0, 0, 0, 0, 0); }
                if (on >= 0 && on != g_bpw_lastchk[k]) { bpw_select(on ? k : g_bpw_sel); break; }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("BRIDGEPICK> fault 0x%08lX in the window tick", GetExceptionCode()); }
    busy = 0;
}

__declspec(dllexport) int __cdecl sc3resize_bridgepick_ask(int net, int cells, const SC3BP_ITEM *items, int n, int *pick) {
    BYTE *p;
    BYTE s[0x20];
    void *wm, *mw;
    DWORD a = 0, r;
    LONG *mr, x, y, h;
    int es = ho_spanish(), nl, res = -1;
    (void)net;
    if (!items || n < 1 || n > BPW_MAXN || g_bpw_dlg || !bpw_exe_ok() || !bpw_fac() || !(wm = bpw_wm())) return -1;
    if (GetWindowThreadProcessId(g_hwnd, NULL) != GetCurrentThreadId()) return -1;
    __try {
        mw = (void *)ho_v(wm, 0xc, 0, 0, 0, 0, 0, 0);                            /* GetMainWindow */
        if (!mw) return -1;
        g_bpw_it = items; g_bpw_n = n; g_bpw_cells = cells; g_bpw_built = 0; g_bpw_drawn = -1;
        InterlockedExchange(&g_bpw_ending, 0);
        g_bpw_sel = pick && *pick >= 0 && *pick < n ? *pick : 0;
        g_bpw_rows = g_rdm_inb ? (g_rdm_ask_rows_left > 0 ? g_rdm_ask_rows_left : 1) : 1;
        g_bpw_hastot = g_bpw_tset == n;                 /* BPTOTAL: totals given for this window */
        g_bpw_tset = 0;
        if (g_bpw_hastot) g_bpw_rows = g_bpw_trows;
        nl = n * BPW_ROWDY; if (nl < BPW_PICH + 38) nl = BPW_PICH + 38;
        g_bpw_ylist = BPW_FRAME + BPW_TITLE + 30;
        g_bpw_ybot = g_bpw_ylist + nl + 6;
        g_bpw_yask = g_bpw_ybot + 22 + (g_bpw_hastot ? BPW_TOTDY : 0);
        h = g_bpw_yask + 24 + 10 + BPW_FRAME;
        g_bpw_h = (int)h;
        p = ((BYTE *(__cdecl *)(unsigned))0x004b4890)(0xdc);
        if (!p) return -1;
        memset(p, 0, 0xdc);
        rz_thiscall_ret(p, (void *)0x00444c61, &a, 1);
        if (*(DWORD *)p != 0x004d40b0) { logf("BRIDGEPICK> window vtable 0x%08lX, not the plain dialog: stock question", *(DWORD *)p); return -1; }
        ho_str(s, SC3TR(es, "bridgepick.title", "Puente", "Bridge"));
        ho_v(p, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
        ho_str_free(s);
        ho_v(p + 0xa4, 0x54, 2, (DWORD)bpw_cmd, 0, 0, 0, 0);                    /* SetCommandCallback */
        bpw_bg(p, BPW_W, (int)h, BPW_W - BPW_FRAME - 10 - BPW_PICW, g_bpw_ylist);
        g_bpw_R = *(DWORD *)(p + 0xd4) == 1 ? *(void **)(p + 0xb4) : NULL;
        {   char v[8];   /* BPFPS: SC3RESIZE_BPFPS=0 = the labels (the text repainted every frame) */
            g_bpw_bake = !(GetEnvironmentVariableA("SC3RESIZE_BPFPS", v, sizeof(v)) && v[0] == '0');
        }
        if (g_bpw_bake && !bpw_bake_static(p)) logf("BRIDGEPICK> no raster for the text: labels");
        mr = (LONG *)((BYTE *)mw + 0x80);
        x = ((mr[2] - mr[0]) - BPW_W) / 2; y = ((mr[3] - mr[1]) - h) / 2;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        ho_v(p, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + BPW_W), (DWORD)(y + h), 0);
        ho_v(p, 0xf4, 2, 0x100, 1, 0, 0, 0);                                     /* draggable */
        g_bpw_dlg = p;
        logf("BRIDGEPICK> window for %d cells, %d types, %d row(s), stock pick %d: modal%s", cells, n, g_bpw_rows, g_bpw_sel + 1,
             g_bpw_hastot ? ", with the drag cost and the total (BPTOTAL)" : "");
        r = ho_v(wm, 0x9c, 2, (DWORD)mw, (DWORD)p, 0, 0, 0);                     /* DoModalWin(main, win) */
        if (r == 0x80000000 || r == 0x80000001) {
            logf("BRIDGEPICK> modal loop returned 0x%08lX (%s): No", r, r == 0x80000001 ? "WM_QUIT" : "not shown");
            res = r == 0x80000000 && !g_bpw_built ? -1 : 0;
        } else res = r ? 1 : 0;
        if (pick) *pick = g_bpw_sel;
        g_bpw_dlg = NULL; g_bpw_built = 0; g_bpw_R = NULL;
        if (g_bpw_R0) { ho_v(g_bpw_R0, 0x08, 0, 0, 0, 0, 0, 0); g_bpw_R0 = NULL; }   /* BPFPS: the clean copy */
        ho_v(wm, 0x28, 1, (DWORD)p, 0, 0, 0, 0);                                 /* DestroyWindow */
        ho_v(p, 0x08, 0, 0, 0, 0, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("BRIDGEPICK> fault 0x%08lX in the window: stock question", GetExceptionCode());
        g_bpw_dlg = NULL; g_bpw_built = 0; g_bpw_R = NULL; g_bpw_R0 = NULL;
        res = -1;
    }
    logf("BRIDGEPICK> answer %d, row %d", res, pick ? *pick + 1 : 0);
    return res;
}
