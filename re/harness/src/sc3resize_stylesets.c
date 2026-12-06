/* sc3resize_stylesets.c - the Styles window (stylesets, round 2026-12-06). Included by sc3resize.c after
 * sc3resize_lmlock.c. Owner: "be able to add new styles in the game other than the 3 defaults"; stream menubtn puts a
 * main-menu button on it through the export sc3_styles_open().
 *
 * Page 0: the game's list box of every building style sc3netmod knows (sc3netmod_stylesets.c: the game's three sets,
 * then the added styles of <game>\mods\styles\*.ini). The selected one shows its icon, name, source, buildings per zone
 * and a "ticked in new cities" box (the defaults the New City dialog starts from, mods\styles\_defaults.ini). Buttons:
 * New, Duplicate (any style; a duplicate is the player's), Edit / View, Rename and Delete (player styles only), a
 * Name line. In a city one more line names the city's own boxes (City Properties).
 * Page 1 (owner 2026-12-06 "full editor in game"): the zoned buildings sc3netmod's BUILDFAM scan found (filler lots left
 * out), filtered by zone, source (game set / BAT Slots / bldimport / converted BAT / other), lot class (density and
 * wealth) and size, in the game's list box ("[x] name 2x2"), the selected one in the game's building picture control
 * (GZCOM 0x580 / 0x57f, fed an occupant attrib as the catalog window does: SIMUI 0x10067620 / 0x10069029), Add / Remove,
 * All shown / None, Save. Save writes mods\styles\<file>.ini (Source=editor; [Civic] / [Rewards] and the other
 * [Style] keys of the old file kept) and calls sc3netmod_styles_reload: new cities use it at once, an open city
 * re-reads its families. Package styles (Source=stylepack or none) are read-only: View, Duplicate.
 *
 * The window is the exe's cGZWinGenDlg, built as sc3mp_ui.c builds the Multiplayer window (memory
 * project-mpui-genDlg-window): operator new 0xdc + ctor 0x00444c61, background cSC3Buffer then one composed raster
 * (style 1), SetCommandCallback (iface +0xa4, slot +0x54), flag 0x100 = draggable. Parent: *(0x004faa3c) pMainMenuWin
 * while the modal main menu runs (memory project-mpwinclose-mainmenu-modal: a root child gets no input there), else the
 * GZ root. On close the mouse capture inside it is released (cGZWin::SetFlag keeps it).
 * Exports: int sc3_styles_open(void) (1 opened / brought to front, 0 not available), int sc3_styles_available(void).
 * Both on the game UI thread. SC3RESIZE_STYLESETS=0: no window (both return 0). Test trigger: the file
 * <mods dir>\styles_open.req (any content) opens it on the next 250 ms tick. */
static BYTE *rl_city(void);                 /* sc3resize.c, RELOCATE */
static DWORD rz_thiscall_ret(void *self, void *fn, const DWORD *a, int n);   /* sc3resize.c */
__declspec(dllexport) int sc3resize_resurface(void);   /* sc3resize.c RESURFACE */
static int   g_ssw = 1;                     /* SC3RESIZE_STYLESETS */
#define SSW_OPNEW      0x004b4890
#define SSW_GENDLG     0x00444c61
#define SSW_GENDLG_VT  0x004d40b0
#define SSW_MAINMENU   0x004faa3c
#define SSW_RZ_WCM     0x0047037b
#define SSW_BUF_CTOR   0x00487553
#define SSW_BUF_DTOR   0x004875d1
#define SSW_W          600
#define SSW_H          470
#define SSW_FRAME      8
#define SSW_TITLE      30
#define SSW_ID         0x5C3D5400
#define SSW_DESC_CH    44                    /* characters per description line (panel 302 px, font 0xf) */
/* page 0 (styles) and page 1 (editor) controls; ids are what the command callback gets (non-zero, our block) */
enum { SSW_ID_TITLE = SSW_ID + 1, SSW_ID_CLOSE, SSW_ID_CITY,
       /* page 0 */
       SSW_ID_P0 = SSW_ID + 0x10, SSW_ID_LIST, SSW_ID_NAME, SSW_ID_SRC, SSW_ID_CNT1, SSW_ID_CNT2, SSW_ID_DESC, SSW_ID_DEF,
       SSW_ID_DESC2, SSW_ID_NEW, SSW_ID_DUP, SSW_ID_EDIT, SSW_ID_REN, SSW_ID_DEL, SSW_ID_NAME_L, SSW_ID_NAME_IN, SSW_ID_MSG, SSW_ID_P0END,
       /* page 1 */
       SSW_ID_P1 = SSW_ID + 0x40, SSW_ID_E_TITLE, SSW_ID_E_ZONE, SSW_ID_E_Z0, SSW_ID_E_Z1, SSW_ID_E_Z2, SSW_ID_E_Z3, SSW_ID_E_Z4,
       SSW_ID_E_SRC, SSW_ID_E_CLS, SSW_ID_E_SIZE, SSW_ID_E_LIST, SSW_ID_E_PIC, SSW_ID_E_BNAME, SSW_ID_E_BINFO, SSW_ID_E_TOGGLE,
       SSW_ID_E_ALL, SSW_ID_E_NONE, SSW_ID_E_CNT, SSW_ID_E_SAVE, SSW_ID_E_BACK, SSW_ID_E_NOTE, SSW_ID_P1END };

typedef struct {
    DWORD key; int stock, def, ticked, n[6], nmissing; char name[64], file[64], icon[MAX_PATH], author[64], desc[160];
} SSW_INFO;                                 /* = SS_INFO of sc3netmod_stylesets.c */
typedef int   (*SSW_COUNT)(void);
typedef int   (*SSW_INFOF)(int, SSW_INFO *, int, const char *);
typedef int   (*SSW_SETDEF)(int, int);
typedef DWORD (*SSW_MASK)(void);
static BYTE *g_ssw_dlg, *g_ssw_root;
static int   g_ssw_page, g_ssw_n, g_ssw_es, g_ssw_h, g_ssw_timer;
static SSW_INFO g_ssw_info[32];

static int ssw_api(SSW_COUNT *c, SSW_INFOF *f, SSW_SETDEF *d, SSW_MASK *m) {
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    *c = nm ? (SSW_COUNT)GetProcAddress(nm, "sc3netmod_styles_count") : NULL;
    *f = nm ? (SSW_INFOF)GetProcAddress(nm, "sc3netmod_styles_info") : NULL;
    *d = nm ? (SSW_SETDEF)GetProcAddress(nm, "sc3netmod_styles_set_default") : NULL;
    *m = nm ? (SSW_MASK)GetProcAddress(nm, "sc3netmod_styles_mask") : NULL;
    return *c && *f && *d && *m;
}
static int ssw_exe_ok(void) {
    static int done, ok;
    static const BYTE k_gendlg[] = { 0x56, 0x8b, 0xf1, 0xe8, 0x2d, 0xb6, 0xff, 0xff, 0x33, 0xc0 };
    static const BYTE k_bufc[]   = { 0x55, 0x8b, 0xec, 0x51, 0x51, 0x56, 0x8b, 0xf1, 0x57, 0x83 };
    static const BYTE k_rzwcm[]  = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x8c, 0xac, 0x4f, 0x00 };
    if (done) return ok;
    done = 1;
    ok = (DWORD)GetModuleHandleA(NULL) == 0x400000 && !IsBadReadPtr((void *)SSW_GENDLG, 16) &&
         !memcmp((void *)SSW_GENDLG, k_gendlg, sizeof(k_gendlg)) && !memcmp((void *)SSW_BUF_CTOR, k_bufc, sizeof(k_bufc)) &&
         !memcmp((void *)SSW_RZ_WCM, k_rzwcm, sizeof(k_rzwcm)) && !IsBadReadPtr((void *)SSW_OPNEW, 2) && *(WORD *)SSW_OPNEW == 0x25ff;
    if (!ok) logf("STYLES> SC3U.exe is not the anchor build at the window class addresses: no Styles window");
    return ok;
}
static void *ssw_fac(void) { return ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x85065))(); }
static DWORD ssw_col(int r, int g, int b) {
    void *cs = ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x85039))();
    return cs ? (ho_v(cs, 0x84, 3, r, g, b, 0, 0) & 0xffff) : 0;
}
static void *ssw_root(void) {
    BYTE *gz = (BYTE *)GetModuleHandleA("GZGraphicD.dll");
    DWORD *w, *sk;
    if (!gz || IsBadReadPtr(gz + 0x6cdb8, 4)) return NULL;
    w = *(DWORD **)(gz + 0x6cdb8);
    sk = (w && !IsBadReadPtr(w, 0x34)) ? (DWORD *)w[0x30 / 4] : NULL;
    return (sk && !IsBadReadPtr(sk, 0x3c)) ? (void *)sk[0x38 / 4] : NULL;
}
static int ssw_is_child(void *p, void *c) {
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
static void *ssw_menu(void) {           /* the modal main menu window while it runs (sc3mp_ui.c menu_win) */
    void *rt = ssw_root(), *m;
    if (!rt || IsBadReadPtr((void *)SSW_MAINMENU, 4)) return NULL;
    m = *(void **)SSW_MAINMENU;
    if (!m || IsBadReadPtr(m, 0xa4) || !(*(DWORD *)((BYTE *)m + 0xa0) & 1) || !ssw_is_child(rt, m)) return NULL;
    return m;
}
static void *ssw_want_parent(void) { void *m = ssw_menu(); return m ? m : ssw_root(); }
static int ssw_alive(void) { return g_ssw_dlg && g_ssw_root && ssw_is_child(g_ssw_root, g_ssw_dlg); }

static void *ssw_label(DWORD id, const char *text, int x, int y, int w, DWORD colour, DWORD font, int h) {
    BYTE s[0x20];
    void *f = ssw_fac(), *lbl, *lw = NULL;
    ho_str(s, text);
    lbl = (void *)ho_v(f, 0x44, 2, id, (DWORD)s, 0, 0, 0);
    if (lbl) {
        ho_v(lbl, 0x40, 1, ho_v(f, 0x14, 1, font, 0, 0, 0, 0), 0, 0, 0, 0);
        ho_v(lbl, 0x24, 1, colour, 0, 0, 0, 0);
        lw = (void *)ho_v(lbl, 0x0c, 0, 0, 0, 0, 0, 0);
        ho_v(lw, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
        ho_v(lw, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + h), 0);
        ho_v(lbl, 0x44, 1, 1, 0, 0, 0, 0);
        if (!(ho_v(g_ssw_dlg, 0x34, 1, (DWORD)lw, 0, 0, 0, 0) & 0xff)) { ho_v(lw, 0x28, 0, 0, 0, 0, 0, 0); lw = NULL; }
        ho_v(lbl, 0x08, 0, 0, 0, 0, 0, 0);
    }
    ho_str_free(s);
    return lw;
}
static void ssw_caption(DWORD id, const char *text) {
    BYTE s[0x20];
    void *w = (void *)ho_v(g_ssw_dlg, 0x78, 1, id, 0, 0, 0, 0);
    if (!w) return;
    ho_str(s, text);
    ho_v(w, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
    ho_v(w, 0x154, 0, 0, 0, 0, 0, 0);
}
static void ssw_show(DWORD id, int on) { void *w = (void *)ho_v(g_ssw_dlg, 0x78, 1, id, 0, 0, 0, 0); if (w) ho_v(w, 0xf4, 2, 1, on ? 1 : 0, 0, 0, 0); }
static void ssw_check(DWORD id, int on) {
    void *o = NULL;
    if ((ho_v(g_ssw_dlg, 0x80, 3, id, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) { ho_v(o, 0x34, 1, on ? 1 : 0, 0, 0, 0, 0); ho_v(o, 0x08, 0, 0, 0, 0, 0, 0); }
}
static int ssw_checked(DWORD id) {
    void *o = NULL;
    int on = -1;
    if ((ho_v(g_ssw_dlg, 0x80, 3, id, 0x8810, (DWORD)&o, 0, 0) & 0xff) && o) { on = (ho_v(o, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0; ho_v(o, 0x08, 0, 0, 0, 0, 0, 0); }
    return on;
}

/* ---- background: body tile, then one raster with the frame, the title plate and the icons ---- */
static void ssw_body_bg(BYTE *p) {
    void *wcm = ((void *(__cdecl *)(void))SSW_RZ_WCM)(), *sys = wcm ? (void *)ho_v(wcm, 0x24, 1, 8, 0, 0, 0, 0) : NULL;
    static const DWORD k_ids[2][2] = { { 0x82b9b75b, 0xe2b14588 }, { 0xe2b14588, 0x82b9b75b } };
    DWORD buf[2], ct[2], a[4];
    int k;
    if (sys) return;
    for (k = 0; k < 2 && !*(DWORD *)(p + 0xb4); k++) {
        ct[0] = 4; ct[1] = 0x10;
        a[0] = k_ids[k][0]; a[1] = k_ids[k][1]; a[2] = 0; a[3] = (DWORD)ct;
        buf[0] = buf[1] = 0;
        rz_thiscall_ret(buf, (void *)SSW_BUF_CTOR, a, 4);
        if (buf[1]) { ho_v((void *)buf[1], 0x04, 0, 0, 0, 0, 0, 0); *(DWORD *)(p + 0xb4) = buf[1]; }
        rz_thiscall_ret(buf, (void *)SSW_BUF_DTOR, NULL, 0);
    }
}
/* a 24-bit BMP icon (32x32, bottom-up) -> pixels, 0 if unreadable */
static int ssw_icon_load(const char *path, BYTE rgb[32][32][3]) {
    HANDLE h;
    BYTE hdr[54], row[32 * 3 + 4];
    DWORD got, off;
    LONG w, ht;
    int y;
    if (!path || !path[0] || (h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL)) == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(h, hdr, 54, &got, NULL) || got != 54 || hdr[0] != 'B' || hdr[1] != 'M' || *(WORD *)(hdr + 28) != 24) { CloseHandle(h); return 0; }
    off = *(DWORD *)(hdr + 10); w = *(LONG *)(hdr + 18); ht = *(LONG *)(hdr + 22);
    if (w != 32 || (ht != 32 && ht != -32)) { CloseHandle(h); return 0; }
    SetFilePointer(h, off, NULL, FILE_BEGIN);
    for (y = 0; y < 32; y++) {
        int x, dy = ht > 0 ? 31 - y : y;
        if (!ReadFile(h, row, 96, &got, NULL) || got != 96) { CloseHandle(h); return 0; }
        for (x = 0; x < 32; x++) { rgb[dy][x][0] = row[x * 3 + 2]; rgb[dy][x][1] = row[x * 3 + 1]; rgb[dy][x][2] = row[x * 3]; }
    }
    CloseHandle(h);
    return 1;
}
/* the three stock styles: a small house in the set's roof colour (no game art is copied) */
static void ssw_icon_stock(int i, BYTE rgb[32][32][3]) {
    static const BYTE roof[3][3] = { { 0x40, 0x5a, 0x9a }, { 0xa8, 0x40, 0x30 }, { 0x30, 0x80, 0x58 } };
    int x, y;
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
        const BYTE *c;
        static const BYTE bg[3] = { 0xd8, 0xe0, 0xf8 }, wall[3] = { 0xe8, 0xdc, 0xc0 }, door[3] = { 0x60, 0x40, 0x28 };
        int dx = x < 16 ? 16 - x : x - 15;
        if (y >= 4 && y < 16 && dx <= (y - 4) + 2 && x >= 3 && x <= 28) c = roof[i];
        else if (y >= 16 && y < 29 && x >= 6 && x <= 25) c = (x >= 14 && x <= 17 && y >= 21) ? door : wall;
        else c = bg;
        rgb[y][x][0] = c[0]; rgb[y][x][1] = c[1]; rgb[y][x][2] = c[2];
    }
}
/* ---- background raster: body tile, frame, title plate, and the selected style's icon ---- */
static int g_ssw_icon_x = -1, g_ssw_icon_y, g_ssw_icon_i = -1;   /* where the icon goes (page 0), which style */
static void ssw_compose(void) {
    void *gfx = ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x85039))(), *R = NULL, *tile = *(void **)(g_ssw_dlg + 0xb4);
    DWORD a[7], fmt[2], *fp;
    LONG tw, th, x, y, r[4], d[4], h = SSW_H;
    int j;
    static void *s_tile;               /* the body tile, kept for every recompose */
    if (!s_tile && tile) { s_tile = tile; ho_v(s_tile, 0x04, 0, 0, 0, 0, 0, 0); }
    tile = s_tile;
    if (!gfx || !tile) return;
    ho_v(gfx, 0x14, 1, (DWORD)&R, 0, 0, 0, 0);
    if (!R) return;
    fp = (DWORD *)ho_v(gfx, 0x28, 2, (DWORD)fmt, 0, 0, 0, 0);
    a[0] = SSW_W; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (ho_v(g_ssw_dlg, 0xf0, 1, 0x100000, 0, 0, 0, 0) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(rz_thiscall_ret(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) { ho_v(R, 0x08, 0, 0, 0, 0, 0, 0); return; }
    tw = (LONG)ho_v(tile, 0x38, 0, 0, 0, 0, 0, 0); th = (LONG)ho_v(tile, 0x3c, 0, 0, 0, 0, 0, 0);
    for (y = 0; tw > 0 && th > 0 && y < h; y += th)
        for (x = 0; x < SSW_W; x += tw) {
            r[0] = 0; r[1] = 0; r[2] = tw; r[3] = th; d[0] = x; d[1] = y; d[2] = x + tw; d[3] = y + th;
            ho_v(R, 0x118, 4, (DWORD)tile, (DWORD)r, (DWORD)d, 0, 0);
        }
#define SSW_FILL(x0, y0, x1, y1, c) (r[0] = (x0), r[1] = (y0), r[2] = (x1), r[3] = (y1), ho_v(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
    {   DWORD cl = ssw_col(0x7b, 0x8a, 0xff);
        const DWORD cs[4] = { ssw_col(0x84, 0x82, 0x84), ssw_col(0xff, 0xff, 0xff), ssw_col(0xc6, 0xc7, 0xff), cl };
        const int t0[4] = { 0, 1, 2, 7 }, t1[4] = { 1, 2, 7, 8 };
        for (j = 0; j < 4; j++) {
            SSW_FILL(t0[j], t0[j], SSW_W - t0[j], t1[j], cs[j]);
            SSW_FILL(t0[j], h - t1[j], SSW_W - t0[j], h - t0[j], cs[j]);
            SSW_FILL(t0[j], t1[j], t1[j], h - t1[j], cs[j]);
            SSW_FILL(SSW_W - t1[j], t1[j], SSW_W - t0[j], h - t1[j], cs[j]);
        }
        SSW_FILL(SSW_FRAME, SSW_FRAME, SSW_W - SSW_FRAME, SSW_FRAME + SSW_TITLE, ssw_col(0x7b, 0x92, 0xff));
        SSW_FILL(SSW_FRAME, SSW_FRAME + SSW_TITLE, SSW_W - SSW_FRAME, SSW_FRAME + SSW_TITLE + 1, cl);
    }
    if (g_ssw_page == 0 && g_ssw_icon_i >= 0 && g_ssw_icon_i < g_ssw_n) {   /* the selected style's icon, pixels as fills */
        BYTE rgb[32][32][3];
        int px, py, ok = g_ssw_info[g_ssw_icon_i].stock ? (ssw_icon_stock(g_ssw_icon_i, rgb), 1) : ssw_icon_load(g_ssw_info[g_ssw_icon_i].icon, rgb);
        if (ok) {
            SSW_FILL(g_ssw_icon_x - 1, g_ssw_icon_y - 1, g_ssw_icon_x + 33, g_ssw_icon_y + 33, ssw_col(0x7b, 0x8a, 0xff));
            for (py = 0; py < 32; py++) for (px = 0; px < 32; px++)
                SSW_FILL(g_ssw_icon_x + px, g_ssw_icon_y + py, g_ssw_icon_x + px + 1, g_ssw_icon_y + py + 1, ssw_col(rgb[py][px][0], rgb[py][px][1], rgb[py][px][2]));
        }
    }
#undef SSW_FILL
    {   void *old = *(void **)(g_ssw_dlg + 0xb4);
        *(void **)(g_ssw_dlg + 0xb4) = R;
        *(DWORD *)(g_ssw_dlg + 0xd4) = 1;
        if (old) ho_v(old, 0x08, 0, 0, 0, 0, 0, 0);   /* the dialog's reference (the tile: s_tile keeps its own) */
    }
    ho_v(g_ssw_dlg, 0x154, 0, 0, 0, 0, 0, 0);
}

/* ---- the game's list box and building picture, as the catalog window builds them (SIMUI 0x10067620) ---- */
static void *ssw_svc(void) { return ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x8489d))(); }
static void *ssw_listbox(DWORD id, int x, int y, int w, int h) {
    void *svc = ssw_svc(), *lb = NULL, *lw, *f = ssw_fac();
    LONG r[4];
    if (!svc || !(ho_v(svc, 0x0c, 3, 0x598, 0x4132242b, (DWORD)&lb, 0, 0) & 0xff) || !lb) return NULL;
    ho_v(lb, 0xb0, 1, 1, 0, 0, 0, 0);                                   /* SetDrawSunkenRect(1) */
    lw = (void *)ho_v(lb, 0x0c, 0, 0, 0, 0, 0, 0);
    ho_v(lw, 0x178, 1, ho_v(f, 0x80, 1, 1, 0, 0, 0, 0), 0, 0, 0, 0);       /* fill = DefaultColor(1) */
    ho_v(lb, 0x94, 1, ho_v(lw, 0x184, 3, 0, 0, 0xff, 0, 0), 0, 0, 0, 0);   /* SetHighlightColor(blue) */
    r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
    ho_v(lw, 0xc4, 1, (DWORD)r, 0, 0, 0, 0);
    ho_v(lb, 0x84, 1, ho_v(f, 0x14, 1, 0xf, 0, 0, 0, 0), 0, 0, 0, 0);      /* SetFont(SystemFont(0xf)) */
    ho_v(lw, 0xec, 1, id, 0, 0, 0, 0);
    if (!(ho_v(g_ssw_dlg, 0x34, 1, (DWORD)lw, 0, 0, 0, 0) & 0xff)) { ho_v(lb, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    return lb;                                                          /* our reference stays */
}
static void ssw_lb_clear(void *lb) { if (lb) ho_v(lb, 0x18, 0, 0, 0, 0, 0, 0); }
static void ssw_lb_add(void *lb, const char *t, int at) { BYTE s[0x20]; ho_str(s, t); ho_v(lb, 0x1c, 2, (DWORD)s, (DWORD)at, 0, 0, 0); ho_str_free(s); }
static void ssw_lb_set(void *lb, const char *t, int at) { BYTE s[0x20]; ho_str(s, t); ho_v(lb, 0x20, 2, (DWORD)s, (DWORD)at, 0, 0, 0); ho_str_free(s); }
static int  ssw_lb_sel(void *lb) { return lb ? (int)ho_v(lb, 0x2c, 0, 0, 0, 0, 0, 0) : -1; }
static void ssw_lb_select(void *lb, int i) { if (lb) { ho_v(lb, 0x28, 2, (DWORD)i, 1, 0, 0, 0); ho_v(lb, 0x5c, 1, (DWORD)i, 0, 0, 0, 0); } }
static void *ssw_picture(DWORD id, int x, int y, int w, int h) {
    void *svc = ssw_svc(), *pic = NULL, *pw;
    LONG r[4];
    if (!svc || !(ho_v(svc, 0x0c, 3, 0x580, 0x57f, (DWORD)&pic, 0, 0) & 0xff) || !pic) return NULL;
    pw = (void *)ho_v(pic, 0x50, 0, 0, 0, 0, 0, 0);
    r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
    ho_v(pw, 0xc4, 1, (DWORD)r, 0, 0, 0, 0);
    ho_v(pic, 0x5c, 1, 1, 0, 0, 0, 0);
    ho_v(pic, 0x64, 1, 1, 0, 0, 0, 0);
    ho_v(pw, 0xec, 1, id, 0, 0, 0, 0);
    if (!(ho_v(g_ssw_dlg, 0x34, 1, (DWORD)pw, 0, 0, 0, 0) & 0xff)) { ho_v(pic, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    return pic;
}
/* the occupant attrib of {0x207EDC0E, 0x57E, id}, AddRef'd: the resource manager the family parser asks (SIMGEOM
   0x10001250: FUN_1001be55() vt+0x14(key, 0x21183b00, &attrib)), the interface whose +0xbc flag AddFamily reads
   (SIMRCI 0x100274bb); else the SIMUI occupant attrib manager the catalog window asks (FUN_1008e985 vt+0x18). */
static void *ssw_attrib(DWORD id) {
    BYTE *geom = (BYTE *)GetModuleHandleA("SIMGEOM.DLL");
    void *rm = geom ? ((void *(__cdecl *)(void))(geom + 0x1be55))() : NULL, *a = NULL, *m;
    DWORD key[3];
    static int nfb, nmiss;
    key[0] = 0x207EDC0E; key[1] = 0x57E; key[2] = id;
    if (rm && (ho_v(rm, 0x14, 3, (DWORD)key, 0x21183b00, (DWORD)&a, 0, 0) & 0xff) && a) return a;
    m = ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x8e985))();
    a = NULL;
    if (m && (ho_v(m, 0x18, 2, (DWORD)key, (DWORD)&a, 0, 0, 0) & 0xff) && a) { if (!nfb++) logf("STYLES> attrib %lu from the SIMUI manager", id); return a; }
    if (nmiss++ < 8) logf("STYLES> no attrib for building %lu", id);
    return NULL;
}

/* ---- the editor's building catalog ---- */
#define SSW_MAXB 2048
typedef struct { DWORD id, lu; BYTE sx, sz, src, in; char name[48]; } SSW_BLD;
static SSW_BLD *g_ssw_b;                /* every growable sc3netmod's BUILDFAM scan found, with name and size */
static int      g_ssw_nb;
static int      g_ssw_vis[SSW_MAXB], g_ssw_nvis;   /* the editor list: indexes into g_ssw_b, in list order */
static void    *g_ssw_lb, *g_ssw_elb, *g_ssw_pic;
static int      g_ssw_sel = -1, g_ssw_esel = -1, g_ssw_edit = -1, g_ssw_dirty, g_ssw_ro;
static int      g_ssw_fz = 4, g_ssw_fsrc, g_ssw_fcls, g_ssw_fsize;   /* filters: zone (4 = all), source, class, size */
static char     g_ssw_msg[160];
enum { SRC_NA, SRC_EU, SRC_AS, SRC_NACOPY, SRC_BAT, SRC_IMPORT, SRC_BATCONV, SRC_OTHER, SRC_N };
static int ssw_src_of(DWORD id) {
    if (id >= 400000 && id < 465536) return SRC_EU;
    if (id >= 1500000 && id < 1565536) return SRC_AS;
    if (id >= 2600000 && id < 2665536) return SRC_NACOPY;
    if (id < 12000) return SRC_NA;
    if (id >= 36100 && id <= 36121) return SRC_BAT;
    if (id >= 38000 && id <= 38999) return SRC_IMPORT;
    if (id >= 37000 && id <= 37999) return SRC_BATCONV;
    return SRC_OTHER;
}
static const char *ssw_src_name(int s) {
    switch (s) {
    case SRC_NA: return SC3TR(g_ssw_es, "resize.ssw_s_na", "Juego: Norteamericano", "Game: North American");
    case SRC_EU: return SC3TR(g_ssw_es, "resize.ssw_s_eu", "Juego: Europeo", "Game: European");
    case SRC_AS: return SC3TR(g_ssw_es, "resize.ssw_s_as", "Juego: Asi\xe1tico", "Game: Asian");
    case SRC_NACOPY: return SC3TR(g_ssw_es, "resize.ssw_s_nac", "Copias norteamericanas", "North American copies");
    case SRC_BAT: return SC3TR(g_ssw_es, "resize.ssw_s_bat", "Ranuras BAT", "BAT Slots");
    case SRC_IMPORT: return SC3TR(g_ssw_es, "resize.ssw_s_imp", "Importados (bldimport)", "Imported (bldimport)");
    case SRC_BATCONV: return SC3TR(g_ssw_es, "resize.ssw_s_batc", "BAT convertidos", "Converted BAT");
    }
    return SC3TR(g_ssw_es, "resize.ssw_s_other", "Otros paquetes", "Other packages");
}
static int ssw_zone(DWORD lu) { return (lu >= 3100 && lu <= 4700) ? 0 : (lu >= 5100 && lu <= 6700) ? 1 : (lu >= 8100 && lu <= 9300) ? 2 : 3; }
static const char *ssw_class_name(DWORD lu) {
    switch (lu) {
    case 3100: return SC3TR(g_ssw_es, "resize.ssw_c3100", "Res. baja, pobre", "Res. light, low wealth");
    case 3300: return SC3TR(g_ssw_es, "resize.ssw_c3300", "Res. baja, media", "Res. light, mid wealth");
    case 3500: return SC3TR(g_ssw_es, "resize.ssw_c3500", "Res. baja, rica", "Res. light, high wealth");
    case 3700: return SC3TR(g_ssw_es, "resize.ssw_c3700", "Res. media, pobre", "Res. medium, low wealth");
    case 3900: return SC3TR(g_ssw_es, "resize.ssw_c3900", "Res. media, media", "Res. medium, mid wealth");
    case 4100: return SC3TR(g_ssw_es, "resize.ssw_c4100", "Res. media, rica", "Res. medium, high wealth");
    case 4300: return SC3TR(g_ssw_es, "resize.ssw_c4300", "Res. densa, pobre", "Res. dense, low wealth");
    case 4500: return SC3TR(g_ssw_es, "resize.ssw_c4500", "Res. densa, media", "Res. dense, mid wealth");
    case 4700: return SC3TR(g_ssw_es, "resize.ssw_c4700", "Res. densa, rica", "Res. dense, high wealth");
    case 5100: return SC3TR(g_ssw_es, "resize.ssw_c5100", "Com. baja, pobre", "Comm. light, low wealth");
    case 5500: return SC3TR(g_ssw_es, "resize.ssw_c5500", "Com. baja, rica", "Comm. light, high wealth");
    case 5700: return SC3TR(g_ssw_es, "resize.ssw_c5700", "Com. media, pobre", "Comm. medium, low wealth");
    case 6100: return SC3TR(g_ssw_es, "resize.ssw_c6100", "Com. media, rica", "Comm. medium, high wealth");
    case 6300: return SC3TR(g_ssw_es, "resize.ssw_c6300", "Com. densa, pobre", "Comm. dense, low wealth");
    case 6700: return SC3TR(g_ssw_es, "resize.ssw_c6700", "Com. densa, rica", "Comm. dense, high wealth");
    case 8100: return SC3TR(g_ssw_es, "resize.ssw_c8100", "Ind. sucia, baja", "Ind. dirty, light");
    case 8300: return SC3TR(g_ssw_es, "resize.ssw_c8300", "Ind. sucia, media", "Ind. dirty, medium");
    case 8500: return SC3TR(g_ssw_es, "resize.ssw_c8500", "Ind. sucia, densa", "Ind. dirty, dense");
    case 8700: return SC3TR(g_ssw_es, "resize.ssw_c8700", "Ind. limpia, baja", "Ind. clean, light");
    case 8900: return SC3TR(g_ssw_es, "resize.ssw_c8900", "Ind. limpia, media", "Ind. clean, medium");
    case 9100: return SC3TR(g_ssw_es, "resize.ssw_c9100", "Ind. limpia, densa", "Ind. clean, dense");
    case 9300: return SC3TR(g_ssw_es, "resize.ssw_c9300", "Granja", "Farm");
    }
    return SC3TR(g_ssw_es, "resize.ssw_cother", "Otra clase", "Other class");
}
static const DWORD k_ssw_classes[] = { 0, 3100, 3300, 3500, 3700, 3900, 4100, 4300, 4500, 4700, 5100, 5500, 5700, 6100, 6300, 6700,
                                       8100, 8300, 8500, 8700, 8900, 9100, 9300 };
#define SSW_NCLS ((int)(sizeof(k_ssw_classes) / sizeof(k_ssw_classes[0])))
static void ssw_catalog(void) {        /* once per open: ids from sc3netmod, names and sizes from the attribs */
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    int (*bl)(DWORD *, DWORD *, int) = nm ? (int (*)(DWORD *, DWORD *, int))GetProcAddress(nm, "sc3netmod_styles_buildings") : NULL;
    static DWORD ids[SSW_MAXB], lus[SSW_MAXB];
    int n, i;
    DWORD t0 = GetTickCount(), fill = 0;
    if (!bl) return;
    if (!g_ssw_b) g_ssw_b = (SSW_BLD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(SSW_BLD) * SSW_MAXB);
    if (!g_ssw_b) return;
    n = bl(ids, lus, SSW_MAXB);
    if (n > SSW_MAXB) n = SSW_MAXB;
    g_ssw_nb = 0;
    for (i = 0; i < n; i++) {
        SSW_BLD *b = &g_ssw_b[g_ssw_nb];
        void *a = ssw_attrib(ids[i]);
        BYTE s[0x20];
        if (!a) continue;
        if (ho_v(a, 0xbc, 0, 0, 0, 0, 0, 0) & 0x100) { ho_v(a, 0x08, 0, 0, 0, 0, 0, 0); fill++; continue; }   /* filler lots: not styled */
        memset(b, 0, sizeof(*b));
        b->id = ids[i]; b->lu = lus[i]; b->src = (BYTE)ssw_src_of(ids[i]);
        b->sx = (BYTE)ho_v(a, 0x40, 0, 0, 0, 0, 0, 0); b->sz = (BYTE)ho_v(a, 0x44, 0, 0, 0, 0, 0, 0);
        ho_str(s, NULL);
        {   /* the name: the SIMUI attrib manager's object answers GetName for stock and imported buildings (the catalog
               window's source); the resource manager's object gave empty names for bldimport ones (measured) */
            void *m = ((void *(__cdecl *)(void))((BYTE *)GetModuleHandleA("SIMUI.DLL") + 0x8e985))(), *ua = NULL;
            DWORD key[3];
            key[0] = 0x207EDC0E; key[1] = 0x57E; key[2] = ids[i];
            if (m && (ho_v(m, 0x18, 2, (DWORD)key, (DWORD)&ua, 0, 0, 0) & 0xff) && ua) { ho_v(ua, 0x3c, 1, (DWORD)s, 0, 0, 0, 0); ho_v(ua, 0x08, 0, 0, 0, 0, 0, 0); }
            if (*(const char **)(s + 4) == *(const char **)(s + 8)) ho_v(a, 0x3c, 1, (DWORD)s, 0, 0, 0, 0);   /* GetName(cIGZString &) */
        }
        {   const char *p = *(const char **)(s + 4), *e = *(const char **)(s + 8);
            int l = (p && e >= p && !IsBadReadPtr(p, (UINT_PTR)(e - p) + 1)) ? (int)(e - p) : 0;
            if (l > 47) l = 47;
            if (l) memcpy(b->name, p, l);
            b->name[l] = 0;
            if (!l) wsprintfA(b->name, "#%lu", b->id);
        }
        ho_str_free(s);
        ho_v(a, 0x08, 0, 0, 0, 0, 0, 0);
        g_ssw_nb++;
    }
    logf("STYLES> catalog: %d growable(s) of %d BUILDFAM id(s) (%lu filler lot(s) left out), %lu ms", g_ssw_nb, n, fill, GetTickCount() - t0);
}

/* ---- page switching ---- */
static void ssw_show_page(int page) {
    DWORD id;
    g_ssw_page = page;
    for (id = SSW_ID_P0 + 1; id < SSW_ID_P0END; id++) ssw_show(id, page == 0);
    for (id = SSW_ID_P1 + 1; id < SSW_ID_P1END; id++) ssw_show(id, page == 1);
    ssw_show(SSW_ID_CLOSE, page == 0); ssw_show(SSW_ID_CITY, page == 0);
    if (page == 0 && g_ssw_pic) ho_v(g_ssw_pic, 0x18, 1, 0, 0, 0, 0, 0);
    ssw_compose();
}

/* ---- page 0: the styles ---- */
static void ssw_load_info(void) {
    SSW_COUNT cnt; SSW_INFOF inf; SSW_SETDEF sd; SSW_MASK mk;
    const char *lang = sc3lang_code(g_ssw_es);
    int i;
    if (!ssw_api(&cnt, &inf, &sd, &mk)) return;
    g_ssw_n = cnt(); if (g_ssw_n > 32) g_ssw_n = 32;
    for (i = 0; i < g_ssw_n; i++) if (!inf(i, &g_ssw_info[i], sizeof(SSW_INFO), lang)) memset(&g_ssw_info[i], 0, sizeof(SSW_INFO));
}
static int ssw_source(int i) {
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    int (*f)(int) = nm ? (int (*)(int))GetProcAddress(nm, "sc3netmod_styles_source") : NULL;
    return f ? f(i) : (i < 3 ? 0 : 1);
}
static const char *ssw_sname(int i) { return g_ssw_info[i].stock ? spx_stock_name(g_ssw_es, i) : g_ssw_info[i].name; }
static void ssw_detail(void) {
    int i = g_ssw_sel, src;
    char t[200];
    SSW_INFO *in;
    if (i < 0 || i >= g_ssw_n) { g_ssw_icon_i = -1; return; }
    in = &g_ssw_info[i];
    src = ssw_source(i);
    ssw_caption(SSW_ID_NAME, ssw_sname(i));
    if (src == 0) lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_src_game", "Conjunto del juego", "The game's own set"), sizeof(t));
    else _snprintf(t, sizeof(t) - 1, "%s: %s", src == 2 ? SC3TR(g_ssw_es, "resize.ssw_src_mine", "Creado en el juego", "Made in the game")
                                                       : SC3TR(g_ssw_es, "resize.ssw_src_pack", "Paquete", "Package"), in->file);
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_SRC, t);
    _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_cnt1", "Resid. %d, comerc. %d, indust. %d, otros %d",
              "Resid. %d, comm. %d, indust. %d, other %d"), in->n[0], in->n[1], in->n[2], in->n[3]);
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_CNT1, t);
    if (in->stock) lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_cnt_stock", "(l\xedneas de familia de BUILDFAM)", "(BUILDFAM family lines)"), sizeof(t));
    else if (in->nmissing > 0) _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_cnt_miss", "C\xedvicos %d, recompensas %d; %d no instalado(s)",
              "Civic %d, rewards %d; %d not installed"), in->n[4], in->n[5], in->nmissing);
    else _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_cnt2", "C\xedvicos %d, recompensas %d", "Civic %d, rewards %d"), in->n[4], in->n[5]);
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_CNT2, t);
    {   /* the description on two lines of the panel width (about 44 characters each at font 0xf; the 12-06 picture
           clipped one line), broken at a space; a longer text stops at the end of the second line */
        char l1[96], l2[96];
        const char *d = in->desc;
        int n = lstrlenA(d), cut = n;
        l1[0] = l2[0] = 0;
        if (n > SSW_DESC_CH) { for (cut = SSW_DESC_CH; cut > 0 && d[cut] != ' '; cut--) { } if (!cut) cut = SSW_DESC_CH; }
        lstrcpynA(l1, d, cut + 1 < (int)sizeof(l1) ? cut + 1 : (int)sizeof(l1));
        if (cut < n) {
            const char *r = d + cut;
            int m;
            while (*r == ' ') r++;
            m = lstrlenA(r);
            if (m > SSW_DESC_CH) { for (m = SSW_DESC_CH; m > 0 && r[m] != ' '; m--) { } if (!m) m = SSW_DESC_CH; }
            lstrcpynA(l2, r, m + 1 < (int)sizeof(l2) ? m + 1 : (int)sizeof(l2));
        }
        ssw_caption(SSW_ID_DESC, l1);
        ssw_caption(SSW_ID_DESC2, l2);
    }
    ssw_check(SSW_ID_DEF, in->def);
    ssw_show(SSW_ID_REN, src == 2); ssw_show(SSW_ID_DEL, src == 2); ssw_show(SSW_ID_DUP, 1);
    ssw_caption(SSW_ID_EDIT, src == 2 ? SC3TR(g_ssw_es, "resize.ssw_edit", "Editar...", "Edit...") : SC3TR(g_ssw_es, "resize.ssw_view", "Ver...", "View..."));
    g_ssw_icon_i = i;
}
static void ssw_fill_list(void) {
    int i;
    char t[160];
    SSW_MASK mk; SSW_COUNT cnt; SSW_INFOF inf; SSW_SETDEF sd;
    ssw_load_info();
    ssw_lb_clear(g_ssw_lb);
    for (i = 0; i < g_ssw_n; i++) {
        int src = ssw_source(i);
        _snprintf(t, sizeof(t) - 1, "%s%s", ssw_sname(i), src == 2 ? SC3TR(g_ssw_es, "resize.ssw_mine_tag", "  (m\xedo)", "  (mine)") : "");
        t[sizeof(t) - 1] = 0;
        ssw_lb_add(g_ssw_lb, t, i);
    }
    if (g_ssw_sel < 0 || g_ssw_sel >= g_ssw_n) g_ssw_sel = 0;
    ssw_lb_select(g_ssw_lb, g_ssw_sel);
    ssw_detail();
    if (rl_city() && ssw_api(&cnt, &inf, &sd, &mk)) {
        DWORD m = mk();
        int n = 0;
        char list[160];
        list[0] = 0;
        for (i = 0; i < g_ssw_n; i++)
            if (m & (1u << i)) { const char *nmx = ssw_sname(i); if (lstrlenA(list) + lstrlenA(nmx) + 3 < (int)sizeof(list)) { if (n++) lstrcatA(list, ", "); lstrcatA(list, nmx); } }
        _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_city", "Esta ciudad: %s (Opciones de ciudad)", "This city: %s (City Properties)"), list);
        t[sizeof(t) - 1] = 0;
    } else lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_menu", "Marque los estilos con los que empiezan las ciudades nuevas.", "Tick the styles new cities start with."), sizeof(t));
    ssw_caption(SSW_ID_CITY, t);
    ssw_caption(SSW_ID_MSG, g_ssw_msg);
}

/* ---- writing style files (UTF-8, as stylepack.py writes them) ---- */
static void ssw_to_utf8(const char *in, char *out, int cap) {
    WCHAR w[256];
    int n = MultiByteToWideChar(1252, 0, in, -1, w, 256);
    if (n <= 0 || !WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL)) lstrcpynA(out, in, cap);
}
static int ssw_dir(char *out, int cap) {
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    int (*f)(char *, int) = nm ? (int (*)(char *, int))GetProcAddress(nm, "sc3netmod_styles_dir") : NULL;
    out[0] = 0;
    return f ? f(out, cap) : 0;
}
static int ssw_reload(void) {
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    int (__cdecl *f)(void) = nm ? (int (__cdecl *)(void))GetProcAddress(nm, "sc3netmod_styles_reload") : NULL;
    return f ? f() : 0;
}
static void ssw_ranges(char *out, int cap, const DWORD *ids, int n) {   /* sorted ids -> "a-b, c" */
    int i = 0, len = 0;
    out[0] = 0;
    while (i < n && len < cap - 24) {
        int j = i;
        while (j + 1 < n && ids[j + 1] == ids[j] + 1) j++;
        if (j > i) len += _snprintf(out + len, cap - len, "%s%lu-%lu", len ? ", " : "", ids[i], ids[j]);
        else len += _snprintf(out + len, cap - len, "%s%lu", len ? ", " : "", ids[i]);
        i = j + 1;
    }
}
static int ssw_cmp_dw(const void *a, const void *b) { DWORD x = *(const DWORD *)a, y = *(const DWORD *)b; return x < y ? -1 : x > y; }
/* (re)write <dir><file>: [Style] from name/key/extra keys kept from the old file, the growables from g_ssw_b[].in,
   [Civic] / [Rewards] copied from the old file as they were */
static int ssw_write_style(const char *file, const char *name1252, DWORD key, const char *oldpath) {
    char dir[MAX_PATH], path[MAX_PATH], tmp[MAX_PATH], nameu[192], *buf, *old = NULL;
    static DWORD zid[4][SSW_MAXB];
    int zn[4] = { 0, 0, 0, 0 }, i, len = 0, cap = 1 << 20, z;
    HANDLE h;
    DWORD wr;
    static const char *zs[4] = { "Residential", "Commercial", "Industrial", "Other" };
    const char *lang = sc3lang_code(g_ssw_es);
    if (!ssw_dir(dir, sizeof(dir))) return 0;
    CreateDirectoryA(dir, NULL);
    _snprintf(path, sizeof(path), "%s%s", dir, file);
    if (!(buf = (char *)HeapAlloc(GetProcessHeap(), 0, cap))) return 0;
    if (oldpath) {
        HANDLE oh = CreateFileA(oldpath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (oh != INVALID_HANDLE_VALUE) {
            DWORD sz = GetFileSize(oh, NULL), got = 0;
            if (sz < (1u << 20) && (old = (char *)HeapAlloc(GetProcessHeap(), 0, sz + 1)) != NULL) { ReadFile(oh, old, sz, &got, NULL); old[got] = 0; }
            CloseHandle(oh);
        }
    }
    ssw_to_utf8(name1252, nameu, sizeof(nameu));
    len += _snprintf(buf + len, cap - len, "; building style made in the game's Styles window (sc3resize, stylesets 2026-12-06)\r\n[Style]\r\nName=%s\r\nName.%s=%s\r\nId=0x%08lX\r\nSource=editor\r\n",
                     nameu, lang, nameu, key);
    if (old) {   /* keep the other [Style] keys (Icon, Default, Author, Description, other languages' names) and [Civic] / [Rewards] */
        char *line, *next, sec[32] = "";
        for (line = old; line && *line; line = next) {
            char *e, *t = line;
            next = strchr(line, '\n');
            if (next) *next++ = 0;
            while (*t == ' ' || *t == '\t' || (BYTE)*t == 0xEF || (BYTE)*t == 0xBB || (BYTE)*t == 0xBF) t++;
            if ((e = strchr(t, '\r')) != NULL) *e = 0;
            if (*t == '[') { lstrcpynA(sec, t + 1, sizeof(sec)); if ((e = strchr(sec, ']')) != NULL) *e = 0;
                             if (!lstrcmpiA(sec, "Civic") || !lstrcmpiA(sec, "Rewards")) len += _snprintf(buf + len, cap - len, "\r\n[%s]\r\n", sec); continue; }
            if (!*t || *t == ';') continue;
            if (!lstrcmpiA(sec, "Style")) {
                char k[32];
                int kl = (int)(strchr(t, '=') ? strchr(t, '=') - t : 0);
                if (kl <= 0 || kl >= (int)sizeof(k)) continue;
                memcpy(k, t, kl); k[kl] = 0;
                while (kl && k[kl - 1] == ' ') k[--kl] = 0;
                if (!lstrcmpiA(k, "Name") || !lstrcmpiA(k, "Id") || !lstrcmpiA(k, "Source") || !_strnicmp(k, "Name.", 5)) continue;   /* the player's name in every language */
                len += _snprintf(buf + len, cap - len, "%s\r\n", t);
            } else if (!lstrcmpiA(sec, "Civic") || !lstrcmpiA(sec, "Rewards")) len += _snprintf(buf + len, cap - len, "%s\r\n", t);
        }
        HeapFree(GetProcessHeap(), 0, old);
    }
    for (i = 0; i < g_ssw_nb; i++) if (g_ssw_b[i].in) { z = ssw_zone(g_ssw_b[i].lu); zid[z][zn[z]++] = g_ssw_b[i].id; }
    for (z = 0; z < 4; z++) {
        static char rl[16384];
        if (!zn[z]) continue;
        qsort(zid[z], zn[z], sizeof(DWORD), ssw_cmp_dw);
        ssw_ranges(rl, sizeof(rl), zid[z], zn[z]);
        len += _snprintf(buf + len, cap - len, "\r\n[%s]\r\nIds=%s\r\n", zs[z], rl);
    }
    _snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { HeapFree(GetProcessHeap(), 0, buf); return 0; }
    WriteFile(h, buf, (DWORD)len, &wr, NULL);
    CloseHandle(h);
    HeapFree(GetProcessHeap(), 0, buf);
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); return 0; }
    logf("STYLES> wrote %s (%d R, %d C, %d I, %d other)", path, zn[0], zn[1], zn[2], zn[3]);
    return 1;
}
static DWORD ssw_new_key(void) {        /* unique, stable once written */
    LARGE_INTEGER q;
    DWORD k;
    int i, clash;
    QueryPerformanceCounter(&q);
    k = (q.LowPart ^ (q.HighPart << 7) ^ GetTickCount() * 2654435761u) | 0x01000000u;
    do { clash = 0; for (i = 0; i < g_ssw_n; i++) if (g_ssw_info[i].key == k) { clash = 1; k = k * 1103515245u + 12345u; } } while (clash);
    return k;
}

/* ---- page 1: the editor ---- */
static void *g_ssw_li;                  /* the name line input (cIGZWinLineInput, own reference) */
static void ssw_input_text(char *out, int cap) {
    BYTE s[0x20];
    out[0] = 0;
    if (!g_ssw_li) return;
    ho_str(s, NULL);
    ho_v(g_ssw_li, 0x54, 1, (DWORD)s, 0, 0, 0, 0);                      /* GetText(cIGZString &) */
    {   const char *p = *(const char **)(s + 4), *e = *(const char **)(s + 8);
        int l = (p && e >= p && !IsBadReadPtr(p, (UINT_PTR)(e - p) + 1)) ? (int)(e - p) : 0;
        if (l > cap - 1) l = cap - 1;
        if (l) memcpy(out, p, l);
        out[l] = 0;
    }
    ho_str_free(s);
    {   char *c;   /* the ini cannot hold these */
        for (c = out; *c; c++) if (*c == '=' || *c == ';' || *c == '[' || *c == ']' || *c == '\r' || *c == '\n') *c = ' ';
    }
}
static DWORD ssw_member(DWORD id) {
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    DWORD (*f)(DWORD) = nm ? (DWORD (*)(DWORD))GetProcAddress(nm, "sc3netmod_styles_member") : NULL;
    return f ? f(id) : 0;
}
static void ssw_members_of(int style) {   /* g_ssw_b[].in = the buildings of style `style` now */
    int i;
    for (i = 0; i < g_ssw_nb; i++) {
        SSW_BLD *b = &g_ssw_b[i];
        if (style == 0) b->in = b->src == SRC_NA || b->src == SRC_NACOPY || b->src == SRC_BAT;
        else if (style == 1) b->in = b->src == SRC_EU;
        else if (style == 2) b->in = b->src == SRC_AS;
        else b->in = (ssw_member(b->id) >> style) & 1;
    }
}
static int ssw_visible(const SSW_BLD *b) {
    if (g_ssw_fz < 4 && ssw_zone(b->lu) != g_ssw_fz) return 0;
    if (g_ssw_fsrc >= 1 && g_ssw_fsrc <= SRC_N && b->src != g_ssw_fsrc - 1) return 0;
    if (g_ssw_fsrc == SRC_N + 1 && !b->in) return 0;
    if (g_ssw_fcls > 0 && b->lu != k_ssw_classes[g_ssw_fcls]) return 0;
    if (g_ssw_fsize > 0 && b->sx != g_ssw_fsize) return 0;
    return 1;
}
static void ssw_row_text(const SSW_BLD *b, char *t, int cap) {
    if (b->sx == b->sz) _snprintf(t, cap - 1, "[%c] %s  %dx%d", b->in ? 'x' : ' ', b->name, b->sx, b->sz);
    else _snprintf(t, cap - 1, "[%c] %s  %dx%d", b->in ? 'x' : ' ', b->name, b->sx, b->sz);
    t[cap - 1] = 0;
}
static void ssw_filter_captions(void) {
    char t[96];
    static const char *const zk[5] = { "resize.ssw_z_r", "resize.ssw_z_c", "resize.ssw_z_i", "resize.ssw_z_o", "resize.ssw_z_all" };
    static const char *const ze[5] = { "Residencial", "Comercial", "Industrial", "Otros", "Todas" };
    static const char *const zn[5] = { "Residential", "Commercial", "Industrial", "Other", "All" };
    _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_f_zone", "Zona: %s", "Zone: %s"), SC3TR(g_ssw_es, zk[g_ssw_fz], ze[g_ssw_fz], zn[g_ssw_fz]));
    t[sizeof(t) - 1] = 0; ssw_caption(SSW_ID_E_ZONE, t);
    if (g_ssw_fsrc == 0) lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_f_src_all", "Origen: todos", "Source: all"), sizeof(t));
    else if (g_ssw_fsrc == SRC_N + 1) lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_f_src_in", "Solo los del estilo", "Only the style's"), sizeof(t));
    else lstrcpynA(t, ssw_src_name(g_ssw_fsrc - 1), sizeof(t));
    ssw_caption(SSW_ID_E_SRC, t);
    ssw_caption(SSW_ID_E_CLS, g_ssw_fcls ? ssw_class_name(k_ssw_classes[g_ssw_fcls]) : SC3TR(g_ssw_es, "resize.ssw_f_cls_all", "Clase: todas", "Class: all"));
    if (g_ssw_fsize) wsprintfA(t, "%dx%d", g_ssw_fsize, g_ssw_fsize); else lstrcpynA(t, SC3TR(g_ssw_es, "resize.ssw_f_size_all", "Tama\xf1o: todos", "Size: all"), sizeof(t));
    ssw_caption(SSW_ID_E_SIZE, t);
}
static void ssw_counts(void) {
    int n[4] = { 0, 0, 0, 0 }, i;
    char t[160];
    for (i = 0; i < g_ssw_nb; i++) if (g_ssw_b[i].in) n[ssw_zone(g_ssw_b[i].lu)]++;
    _snprintf(t, sizeof(t) - 1, SC3TR(g_ssw_es, "resize.ssw_e_cnt", "En el estilo: residencial %d, comercial %d, industrial %d, otros %d%s",
              "In the style: residential %d, commercial %d, industrial %d, other %d%s"), n[0], n[1], n[2], n[3],
              g_ssw_dirty ? SC3TR(g_ssw_es, "resize.ssw_e_unsaved", " (sin guardar)", " (not saved)") : "");
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_E_CNT, t);
}
static void ssw_fill_editor(void) {
    int i;
    char t[160];
    DWORD t0 = GetTickCount();
    ssw_filter_captions();
    ssw_lb_clear(g_ssw_elb);
    g_ssw_nvis = 0;
    for (i = 0; i < g_ssw_nb && g_ssw_nvis < SSW_MAXB; i++) {
        if (!ssw_visible(&g_ssw_b[i])) continue;
        ssw_row_text(&g_ssw_b[i], t, sizeof(t));
        ssw_lb_add(g_ssw_elb, t, g_ssw_nvis);
        g_ssw_vis[g_ssw_nvis++] = i;
    }
    g_ssw_esel = -2;                    /* the poll shows the picture of the selection */
    if (g_ssw_nvis) ssw_lb_select(g_ssw_elb, 0);
    ssw_counts();
    logf("STYLES> editor list: %d of %d shown (zone %d source %d class %d size %d), %lu ms", g_ssw_nvis, g_ssw_nb,
         g_ssw_fz, g_ssw_fsrc, g_ssw_fcls, g_ssw_fsize, GetTickCount() - t0);
}
static void ssw_show_building(int vis) {
    char t[160];
    SSW_BLD *b;
    if (vis < 0 || vis >= g_ssw_nvis) { if (g_ssw_pic) { ho_v(g_ssw_pic, 0x18, 1, 0, 0, 0, 0, 0); } ssw_caption(SSW_ID_E_BNAME, ""); ssw_caption(SSW_ID_E_BINFO, ""); return; }
    b = &g_ssw_b[g_ssw_vis[vis]];
    if (g_ssw_pic) {
        void *a = ssw_attrib(b->id);
        ho_v(g_ssw_pic, 0x18, 1, (DWORD)a, 0, 0, 0, 0);                  /* as the catalog window (SIMUI 0x10069029) */
        if (a) { ho_v(g_ssw_pic, 0x34, 0, 0, 0, 0, 0, 0); ho_v(a, 0x08, 0, 0, 0, 0, 0, 0); }
    }
    _snprintf(t, sizeof(t) - 1, "%s  (%lu)", b->name, b->id);
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_E_BNAME, t);
    _snprintf(t, sizeof(t) - 1, "%s %dx%d, %s", ssw_class_name(b->lu), b->sx, b->sz, ssw_src_name(b->src));
    t[sizeof(t) - 1] = 0;
    ssw_caption(SSW_ID_E_BINFO, t);
    ssw_caption(SSW_ID_E_TOGGLE, b->in ? SC3TR(g_ssw_es, "resize.ssw_e_out", "Quitar del estilo", "Remove from the style")
                                       : SC3TR(g_ssw_es, "resize.ssw_e_in", "A\xf1" "adir al estilo", "Add to the style"));
}
static void ssw_open_editor(int style) {
    char t[160];
    if (style < 0 || style >= g_ssw_n) return;
    if (!g_ssw_nb) ssw_catalog();
    g_ssw_edit = style;
    g_ssw_ro = ssw_source(style) != 2;
    g_ssw_dirty = 0;
    ssw_members_of(style);
    _snprintf(t, sizeof(t) - 1, g_ssw_ro ? SC3TR(g_ssw_es, "resize.ssw_e_view", "Ver: %s (solo lectura: dupl\xedquelo para cambiarlo)", "View: %s (read-only: duplicate it to change it)")
                                         : SC3TR(g_ssw_es, "resize.ssw_e_title", "Editar: %s", "Edit: %s"), ssw_sname(style));
    t[sizeof(t) - 1] = 0;
    ssw_show_page(1);
    ssw_caption(SSW_ID_E_TITLE, t);
    ssw_show(SSW_ID_E_TOGGLE, !g_ssw_ro); ssw_show(SSW_ID_E_ALL, !g_ssw_ro); ssw_show(SSW_ID_E_NONE, !g_ssw_ro); ssw_show(SSW_ID_E_SAVE, !g_ssw_ro);
    ssw_caption(SSW_ID_E_NOTE, g_ssw_ro ? "" : SC3TR(g_ssw_es, "resize.ssw_e_note", "Al guardar se aplica enseguida, sin reiniciar.",
                                                    "Saved changes apply at once, no restart."));
    ssw_fill_editor();
    logf("STYLES> editor opened on style %d (%s)%s", style, ssw_sname(style), g_ssw_ro ? ", read-only" : "");
}

/* ---- actions ---- */
static int ssw_find_key(DWORD key) { int i; for (i = 0; i < g_ssw_n; i++) if (g_ssw_info[i].key == key) return i; return -1; }
static void ssw_after_write(DWORD key, const char *what) {
    ssw_reload();
    ssw_load_info();
    g_ssw_sel = ssw_find_key(key);
    lstrcpynA(g_ssw_msg, what, sizeof(g_ssw_msg));
    ssw_fill_list();
}
static void ssw_action(DWORD id) {
    char name[64], file[64], dir[MAX_PATH], path[MAX_PATH], msg[160];
    int i = g_ssw_sel, src = (i >= 0 && i < g_ssw_n) ? ssw_source(i) : -1;
    DWORD key;
    g_ssw_msg[0] = 0;
    if (id == SSW_ID_NEW || id == SSW_ID_DUP || id == SSW_ID_REN || id == SSW_ID_DEL || id == SSW_ID_E_SAVE) {
        /* in a multiplayer session every PC must keep the same styles (the join check compares them once): no edits */
        HMODULE mp = GetModuleHandleA("sc3mp.dll");
        int (__cdecl *run)(void) = mp ? (int (__cdecl *)(void))GetProcAddress(mp, "sc3mp_session_running") : NULL;
        if (run && run()) {
            lstrcpynA(g_ssw_msg, SC3TR(g_ssw_es, "resize.ssw_mp_refuse", "No se editan estilos durante una partida multijugador",
                                       "Styles cannot be edited during a multiplayer session"), sizeof(g_ssw_msg));
            logf("STYLES> edit refused: multiplayer session running");
            if (g_ssw_page == 1) ssw_caption(SSW_ID_E_NOTE, g_ssw_msg); else ssw_caption(SSW_ID_MSG, g_ssw_msg);
            return;
        }
    }
    switch (id) {
    case SSW_ID_NEW:
    case SSW_ID_DUP:
        if (!g_ssw_nb) ssw_catalog();
        key = ssw_new_key();
        ssw_input_text(name, sizeof(name));
        if (id == SSW_ID_DUP && i >= 0) {
            if (!name[0] || !lstrcmpA(name, ssw_sname(i))) _snprintf(name, sizeof(name) - 1, SC3TR(g_ssw_es, "resize.ssw_copy", "%s (copia)", "%s (copy)"), ssw_sname(i));
            ssw_members_of(i);
        } else {
            if (!name[0]) wsprintfA(name, SC3TR(g_ssw_es, "resize.ssw_newname", "Mi estilo %d", "My style %d"), g_ssw_n - 2);
            { int k; for (k = 0; k < g_ssw_nb; k++) g_ssw_b[k].in = 0; }
        }
        name[sizeof(name) - 1] = 0;
        wsprintfA(file, "mine_%08lx.ini", key);
        ssw_dir(dir, sizeof(dir));
        _snprintf(path, sizeof(path), "%s%s", dir, g_ssw_info[i >= 0 ? i : 0].file);
        if (!ssw_write_style(file, name, key, (id == SSW_ID_DUP && src == 1) ? path : NULL)) { lstrcpynA(g_ssw_msg, SC3TR(g_ssw_es, "resize.ssw_err_write", "No se pudo escribir el archivo del estilo", "The style file could not be written"), sizeof(g_ssw_msg)); ssw_fill_list(); return; }
        _snprintf(msg, sizeof(msg) - 1, SC3TR(g_ssw_es, "resize.ssw_made", "Estilo \"%s\" creado (%s)", "Style \"%s\" made (%s)"), name, file);
        msg[sizeof(msg) - 1] = 0;
        ssw_after_write(key, msg);
        if (id == SSW_ID_NEW && g_ssw_sel >= 0) ssw_open_editor(g_ssw_sel);
        break;
    case SSW_ID_REN:
        if (src != 2) return;
        ssw_input_text(name, sizeof(name));
        if (!name[0]) { lstrcpynA(g_ssw_msg, SC3TR(g_ssw_es, "resize.ssw_need_name", "Escriba el nombre nuevo en la l\xednea Nombre", "Type the new name in the Name line"), sizeof(g_ssw_msg)); ssw_caption(SSW_ID_MSG, g_ssw_msg); return; }
        if (!g_ssw_nb) ssw_catalog();
        ssw_members_of(i);
        key = g_ssw_info[i].key;
        ssw_dir(dir, sizeof(dir));
        _snprintf(path, sizeof(path), "%s%s", dir, g_ssw_info[i].file);
        ssw_write_style(g_ssw_info[i].file, name, key, path);
        _snprintf(msg, sizeof(msg) - 1, SC3TR(g_ssw_es, "resize.ssw_renamed", "Renombrado: %s", "Renamed: %s"), name);
        msg[sizeof(msg) - 1] = 0;
        ssw_after_write(key, msg);
        break;
    case SSW_ID_DEL:
        if (src != 2) return;
        ssw_dir(dir, sizeof(dir));
        _snprintf(path, sizeof(path), "%s%s", dir, g_ssw_info[i].file);
        _snprintf(msg, sizeof(msg) - 1, SC3TR(g_ssw_es, "resize.ssw_deleted", "Borrado: %s", "Deleted: %s"), ssw_sname(i));
        msg[sizeof(msg) - 1] = 0;
        logf("STYLES> delete %s: %s", path, DeleteFileA(path) ? "ok" : "FAILED");
        ssw_after_write(0, msg);
        g_ssw_sel = 0; ssw_fill_list();
        break;
    case SSW_ID_EDIT:
        ssw_open_editor(i);
        break;
    case SSW_ID_E_SAVE:
        if (g_ssw_ro || g_ssw_edit < 0) return;
        key = g_ssw_info[g_ssw_edit].key;
        ssw_dir(dir, sizeof(dir));
        _snprintf(path, sizeof(path), "%s%s", dir, g_ssw_info[g_ssw_edit].file);
        lstrcpynA(name, ssw_sname(g_ssw_edit), sizeof(name));
        if (ssw_write_style(g_ssw_info[g_ssw_edit].file, name, key, path)) {
            g_ssw_dirty = 0;
            _snprintf(msg, sizeof(msg) - 1, SC3TR(g_ssw_es, "resize.ssw_saved", "Guardado: %s", "Saved: %s"), name);
            msg[sizeof(msg) - 1] = 0;
            ssw_show_page(0);
            ssw_after_write(key, msg);
        }
        break;
    case SSW_ID_E_BACK:
        if (g_ssw_dirty) lstrcpynA(g_ssw_msg, SC3TR(g_ssw_es, "resize.ssw_discard", "Cambios descartados", "Changes discarded"), sizeof(g_ssw_msg));
        g_ssw_dirty = 0;
        ssw_show_page(0);
        ssw_fill_list();
        break;
    case SSW_ID_E_TOGGLE: {
        int v = ssw_lb_sel(g_ssw_elb);
        char t[160];
        if (g_ssw_ro || v < 0 || v >= g_ssw_nvis) return;
        g_ssw_b[g_ssw_vis[v]].in ^= 1;
        g_ssw_dirty = 1;
        ssw_row_text(&g_ssw_b[g_ssw_vis[v]], t, sizeof(t));
        ssw_lb_set(g_ssw_elb, t, v);
        ssw_show_building(v);
        ssw_counts();
        break; }
    case SSW_ID_E_ALL:
    case SSW_ID_E_NONE: {
        int v;
        char t[160];
        if (g_ssw_ro) return;
        for (v = 0; v < g_ssw_nvis; v++) {
            SSW_BLD *b = &g_ssw_b[g_ssw_vis[v]];
            BYTE want = id == SSW_ID_E_ALL;
            if (b->in == want) continue;
            b->in = want; g_ssw_dirty = 1;
            ssw_row_text(b, t, sizeof(t));
            ssw_lb_set(g_ssw_elb, t, v);
        }
        ssw_show_building(ssw_lb_sel(g_ssw_elb));
        ssw_counts();
        logf("STYLES> %s on %d shown building(s)", id == SSW_ID_E_ALL ? "all" : "none", g_ssw_nvis);
        break; }
    case SSW_ID_E_ZONE: g_ssw_fz = (g_ssw_fz + 1) % 5; ssw_fill_editor(); break;
    case SSW_ID_E_SRC: g_ssw_fsrc = (g_ssw_fsrc + 1) % (SRC_N + 2); ssw_fill_editor(); break;
    case SSW_ID_E_CLS: g_ssw_fcls = (g_ssw_fcls + 1) % SSW_NCLS; ssw_fill_editor(); break;
    case SSW_ID_E_SIZE: g_ssw_fsize = (g_ssw_fsize + 1) % 5; ssw_fill_editor(); break;
    }
}
static void ssw_close(void) {
    BYTE *mgr, *cap, *p;
    int guard = 0;
    if (!g_ssw_dlg) return;
    ho_v(g_ssw_dlg, 0xf4, 2, 1, 0, 0, 0, 0);
    mgr = *(BYTE **)(g_ssw_dlg + 4);           /* release a capture held inside it (memory project-mpwinclose-mainmenu-modal) */
    if (mgr && !IsBadReadPtr(mgr, 4)) {
        cap = (BYTE *)ho_v(mgr, 0x70, 0, 0, 0, 0, 0, 0);
        for (p = cap; p && p != g_ssw_dlg && guard++ < 32 && !IsBadReadPtr(p, 0x40); p = *(BYTE **)(p + 0x3c)) { }
        if (cap && p == g_ssw_dlg) ho_v(mgr, 0x78, 1, (DWORD)cap, 0, 0, 0, 0);
    }
    if (g_ssw_root) ho_v(g_ssw_root, 0x154, 0, 0, 0, 0, 0, 0);
    logf("STYLES> window closed");
}


static void ssw_fill(void) {
    if (g_ssw_page == 1) { ssw_load_info(); ssw_counts(); return; }
    ssw_fill_list();
    ssw_compose();
}
/* every 250 ms while open: the list selections (the list box notifies nothing we rely on) */
static void ssw_poll(void) {
    int s;
    if (!g_ssw_dlg || !(*(DWORD *)(g_ssw_dlg + 0xa0) & 1)) return;
    if (g_ssw_page == 0) {
        s = ssw_lb_sel(g_ssw_lb);
        if (s >= 0 && s < g_ssw_n && s != g_ssw_sel) { g_ssw_sel = s; ssw_detail(); ssw_compose(); }
    } else {
        s = ssw_lb_sel(g_ssw_elb);
        if (s != g_ssw_esel) { g_ssw_esel = s; ssw_show_building(s); }
    }
}

static void __cdecl ssw_cmd(DWORD cmd, DWORD win, void *ctx) {
    DWORD id = 0;
    (void)ctx;
    __try {
        if (win && !IsBadReadPtr((void *)win, 4)) id = ho_v((void *)win, 0xe8, 0, 0, 0, 0, 0, 0);
        if (id == SSW_ID_DEF) {
            SSW_COUNT cnt; SSW_INFOF inf; SSW_SETDEF sd; SSW_MASK mk;
            int on = ssw_checked(id), i = g_ssw_sel;
            if (on >= 0 && i >= 0 && i < g_ssw_n && on != g_ssw_info[i].def && ssw_api(&cnt, &inf, &sd, &mk)) {
                sd(i, on);
                g_ssw_info[i].def = on;
                logf("STYLES> new cities: style %d %s (cmd 0x%lX)", i, on ? "on" : "off", cmd);
            }
            return;
        }
        if (cmd == 9) return;           /* Enter in the name line: nothing */
        if (cmd != 0x10) { if (id == SSW_ID_LIST || id == SSW_ID_E_LIST) ssw_poll(); return; }
        if (id == SSW_ID_CLOSE) { ssw_close(); return; }
        ssw_action(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("STYLES> fault 0x%08lX in a click (id 0x%08lX)", GetExceptionCode(), id); }
}

static void *ssw_button(DWORD id, const char *text, int x, int y, int w, int h) {
    return mp_button(ssw_fac(), g_ssw_dlg, id, text, x, y, w, h) ? (void *)ho_v(g_ssw_dlg, 0x78, 1, id, 0, 0, 0, 0) : NULL;
}
static void *ssw_line_input(DWORD id, int limit, int x, int y, int w) {   /* cGZWinGenDlg::AddLineInput's recipe (sc3mp_ui.c add_input) */
    void *f = ssw_fac(), *li, *lw;
    li = (void *)ho_v(f, 0x5c, 2, id, 1, 0, 0, 0);
    if (!li) return NULL;
    lw = (void *)ho_v(li, 0x0c, 0, 0, 0, 0, 0, 0);
    ho_v(li, 0x10, 1, ho_v(f, 0x14, 1, 0xf, 0, 0, 0, 0), 0, 0, 0, 0);
    ho_v(lw, 0x178, 1, ho_v(f, 0x80, 1, 1, 0, 0, 0, 0), 0, 0, 0, 0);
    ho_v(li, 0x70, 1, (DWORD)limit, 0, 0, 0, 0);
    ho_v(lw, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + 18), 0);
    if (!(ho_v(g_ssw_dlg, 0x34, 1, (DWORD)lw, 0, 0, 0, 0) & 0xff)) { ho_v(lw, 0x28, 0, 0, 0, 0, 0, 0); ho_v(li, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    return li;
}
static int ssw_build(void *parent) {
    BYTE *p, s[0x20];
    DWORD a = 0, txt, lab, white;
    LONG *pr, x, y, pw, ph;
    void *f = ssw_fac();
    const int X = 282;
    if (!parent || !f || !ssw_exe_ok()) return 0;
    g_ssw_es = !lstrcmpiA(sc3lang_code(ho_spanish()), "es");
    p = ((BYTE *(__cdecl *)(unsigned))SSW_OPNEW)(0xdc);
    if (!p) return 0;
    memset(p, 0, 0xdc);
    rz_thiscall_ret(p, (void *)SSW_GENDLG, &a, 1);
    if (*(DWORD *)p != SSW_GENDLG_VT) { logf("STYLES> dialog vtable 0x%08lX, expected 0x%08lX", *(DWORD *)p, SSW_GENDLG_VT); return 0; }
    g_ssw_dlg = p;
    ho_str(s, SC3TR(g_ssw_es, "resize.ssw_title", "Estilos de edificios", "Building styles"));
    ho_v(p, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
    ho_v(p + 0xa4, 0x54, 2, (DWORD)ssw_cmd, 0, 0, 0, 0);
    ssw_body_bg(p);
    pr = (LONG *)((BYTE *)parent + 0x80);
    pw = pr[2] - pr[0]; ph = pr[3] - pr[1];
    x = (pw - SSW_W) / 2; y = (ph - SSW_H) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    ho_v(p, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + SSW_W), (DWORD)(y + SSW_H), 0);
    if (!(ho_v(parent, 0x34, 1, (DWORD)p, 0, 0, 0, 0) & 0xff)) { logf("STYLES> the parent refused the window"); g_ssw_dlg = NULL; return 0; }
    ho_v(p, 0x04, 0, 0, 0, 0, 0, 0);                  /* own reference */
    ho_v(p, 0xf4, 2, 0x100, 1, 0, 0, 0);              /* draggable */
    g_ssw_root = (BYTE *)parent;
    txt = ssw_col(0x31, 0x34, 0x7b); lab = ssw_col(0x79, 0x7d, 0xb5); white = ssw_col(0xde, 0xdf, 0xff);
    /* page 0 */
    g_ssw_lb = ssw_listbox(SSW_ID_LIST, 16, 48, 252, 330);
    g_ssw_icon_x = X; g_ssw_icon_y = 50;
    ssw_label(SSW_ID_NAME, "", X + 40, 50, SSW_W - X - 56, txt, 0xf, 16);
    ssw_label(SSW_ID_SRC, "", X + 40, 68, SSW_W - X - 56, lab, 0xf, 16);
    ssw_label(SSW_ID_CNT1, "", X, 94, SSW_W - X - 16, txt, 0xf, 16);
    ssw_label(SSW_ID_CNT2, "", X, 112, SSW_W - X - 16, txt, 0xf, 16);
    ssw_label(SSW_ID_DESC, "", X, 130, SSW_W - X - 16, lab, 0xf, 16);
    ssw_label(SSW_ID_DESC2, "", X, 145, SSW_W - X - 16, lab, 0xf, 16);
    mp_checkbox(f, p, SSW_ID_DEF, SC3TR(g_ssw_es, "resize.ssw_def", "Marcado en las ciudades nuevas", "Ticked in new cities"), 0, X, 166, SSW_W - X - 16, txt);
    ssw_button(SSW_ID_NEW, SC3TR(g_ssw_es, "resize.ssw_new", "Nuevo", "New"), X, 192, 96, 26);
    ssw_button(SSW_ID_DUP, SC3TR(g_ssw_es, "resize.ssw_dup", "Duplicar", "Duplicate"), X + 102, 192, 96, 26);
    ssw_button(SSW_ID_EDIT, SC3TR(g_ssw_es, "resize.ssw_edit", "Editar...", "Edit..."), X + 204, 192, 96, 26);
    ssw_button(SSW_ID_REN, SC3TR(g_ssw_es, "resize.ssw_ren", "Renombrar", "Rename"), X, 224, 96, 26);
    ssw_button(SSW_ID_DEL, SC3TR(g_ssw_es, "resize.ssw_del", "Borrar", "Delete"), X + 102, 224, 96, 26);
    ssw_label(SSW_ID_NAME_L, SC3TR(g_ssw_es, "resize.ssw_name", "Nombre:", "Name:"), X, 263, 60, txt, 0xf, 16);
    g_ssw_li = ssw_line_input(SSW_ID_NAME_IN, 40, X + 62, 262, SSW_W - X - 78);
    ssw_label(SSW_ID_MSG, "", X, 290, SSW_W - X - 16, txt, 0xf, 16);
    ssw_label(SSW_ID_CITY, "", 16, 392, SSW_W - 32, txt, 0xf, 16);
    ssw_button(SSW_ID_CLOSE, SC3TR(g_ssw_es, "resize.ssw_close", "Cerrar", "Close"), SSW_W - 114, 426, 94, 26);
    /* page 1 */
    ssw_label(SSW_ID_E_TITLE, "", 16, 46, SSW_W - 32, txt, 0xf, 16);
    ssw_button(SSW_ID_E_ZONE, "", 16, 68, 124, 24);
    ssw_button(SSW_ID_E_SRC, "", 146, 68, 168, 24);
    ssw_button(SSW_ID_E_CLS, "", 320, 68, 150, 24);
    ssw_button(SSW_ID_E_SIZE, "", 476, 68, 108, 24);
    g_ssw_elb = ssw_listbox(SSW_ID_E_LIST, 16, 100, 330, 288);
    g_ssw_pic = ssw_picture(SSW_ID_E_PIC, 360, 100, 224, 176);
    ssw_label(SSW_ID_E_BNAME, "", 360, 280, 230, txt, 0xf, 16);
    ssw_label(SSW_ID_E_BINFO, "", 360, 298, 230, lab, 0xf, 16);
    ssw_button(SSW_ID_E_TOGGLE, "", 360, 322, 224, 26);
    ssw_button(SSW_ID_E_ALL, SC3TR(g_ssw_es, "resize.ssw_e_all", "Todos los vistos", "All shown"), 360, 354, 110, 26);
    ssw_button(SSW_ID_E_NONE, SC3TR(g_ssw_es, "resize.ssw_e_none", "Ninguno", "None shown"), 474, 354, 110, 26);
    ssw_label(SSW_ID_E_CNT, "", 16, 394, SSW_W - 32, txt, 0xf, 16);
    ssw_label(SSW_ID_E_NOTE, "", 16, 430, SSW_W - 250, lab, 0xf, 16);
    ssw_button(SSW_ID_E_SAVE, SC3TR(g_ssw_es, "resize.ssw_e_save", "Guardar", "Save"), SSW_W - 220, 426, 100, 26);
    ssw_button(SSW_ID_E_BACK, SC3TR(g_ssw_es, "resize.ssw_e_back", "Volver", "Back"), SSW_W - 114, 426, 94, 26);
    g_ssw_sel = 0; g_ssw_msg[0] = 0;
    ssw_show_page(0);
    ssw_fill_list();
    ssw_compose();
    ssw_label(SSW_ID_TITLE, SC3TR(g_ssw_es, "resize.ssw_title", "Estilos de edificios", "Building styles"), SSW_FRAME + 10, SSW_FRAME + 4, 360, white, 0xd, 24);
    {   LONG *l = (LONG *)(p + 0x80);
        logf("STYLES> window built: 0x%08lX at [%ld %ld %ld %ld] in the %s, %d style(s), list box %s, picture %s, name line %s", (DWORD)p,
             l[0], l[1], l[2], l[3], parent == ssw_root() ? "root" : "main menu", g_ssw_n, g_ssw_lb && g_ssw_elb ? "ok" : "MISSING",
             g_ssw_pic ? "ok" : "MISSING", g_ssw_li ? "ok" : "MISSING"); }
    return 1;
}
static void CALLBACK ssw_timer(HWND h, UINT m, UINT_PTR id, DWORD t);
static int ssw_open_now(void) {
    void *par;
    if (!g_ssw) return 0;
    __try {
        par = ssw_want_parent();
        if (!par) { logf("STYLES> no window manager yet"); return 0; }
        if (g_ssw_dlg && (par != g_ssw_root || !ssw_alive())) {
            logf("STYLES> window 0x%08lX not in the %s: rebuilt", (DWORD)g_ssw_dlg, par == ssw_root() ? "root" : "main menu");
            if (ssw_alive()) ssw_close();
            ho_v(g_ssw_dlg, 0x08, 0, 0, 0, 0, 0, 0);
            g_ssw_dlg = NULL; g_ssw_lb = g_ssw_elb = g_ssw_pic = g_ssw_li = NULL;
        }
        if (!g_ssw_dlg && !ssw_build(par)) return 0;
        {   /* a text window over a running city costs 110..250 ms a frame on video-memory surfaces (measured here, and
               memory project-dialog-overlay-scale); sc3perf's live system-memory switch + one resurface pass fixes it,
               as sc3mp does for a session. Left on afterwards (sc3mp may hold it for a session: no shared count). */
            static int done;
            HMODULE pf = GetModuleHandleA("sc3perf.dll");
            int (__cdecl *sm)(int) = pf ? (int (__cdecl *)(int))GetProcAddress(pf, "sc3perf_sysmem_set") : NULL;
            char ev[8];
            if (!done && GetEnvironmentVariableA("SC3RESIZE_STYLES_SYSMEM", ev, sizeof(ev)) && ev[0] == '0') { done = 1; logf("STYLES> system-memory switch off (SC3RESIZE_STYLES_SYSMEM=0)"); }
            if (!done && sm) { int r = sm(1); done = 1; if (r == 1) sc3resize_resurface(); logf("STYLES> system-memory surfaces: sc3perf_sysmem_set(1) = %d", r); }
        }
        ssw_fill();
        ho_v(g_ssw_dlg, 0xf4, 2, 1, 1, 0, 0, 0);
        ho_v(g_ssw_dlg, 0x50, 0, 0, 0, 0, 0, 0);       /* PullToFront */
        ho_v(g_ssw_dlg, 0x154, 0, 0, 0, 0, 0, 0);
        if (!g_ssw_timer) g_ssw_timer = (int)SetTimer(NULL, 0, 250, ssw_timer);
        {   LONG *w = (LONG *)(g_ssw_dlg + 0x14);
            logf("STYLES> window shown in the %s: screen [%ld %ld %ld %ld]", g_ssw_root == ssw_root() ? "root" : "main menu", w[0], w[1], w[2], w[3]); }
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("STYLES> fault 0x%08lX opening the window", GetExceptionCode()); g_ssw_dlg = NULL; }
    return 0;
}
/* 250 ms on the UI thread: the test trigger file, and the main menu coming up / going away under an open window */
static void CALLBACK ssw_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    char req[MAX_PATH];
    (void)h; (void)m; (void)id; (void)t;
    __try {
        rz_mb_path(req, sizeof(req), "styles_open.req");
        if (GetFileAttributesA(req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(req); logf("STYLES> open requested by styles_open.req"); ssw_open_now(); }
        rz_mb_path(req, sizeof(req), "styles_close.req");
        if (GetFileAttributesA(req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(req); ssw_close(); }
        ssw_poll();
        if (g_ssw_dlg && (*(DWORD *)(g_ssw_dlg + 0xa0) & 1)) {
            if (!ssw_alive()) { logf("STYLES> window left its parent (city change)"); ho_v(g_ssw_dlg, 0x08, 0, 0, 0, 0, 0, 0); g_ssw_dlg = NULL; g_ssw_lb = g_ssw_elb = g_ssw_pic = g_ssw_li = NULL; }
            else if (ssw_want_parent() != g_ssw_root) { logf("STYLES> the main menu %s under the window: moved", g_ssw_root == ssw_root() ? "started" : "ended"); ssw_open_now(); }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("STYLES> fault 0x%08lX in the timer", GetExceptionCode()); g_ssw_dlg = NULL; }
}
/* per frame (GZGraphicD blit wrapper): starts the timer on the UI thread once */
static void ssw_tick(void) {
    static int tried;
    if (!g_ssw || g_ssw_timer || tried++) return;
    g_ssw_timer = (int)SetTimer(NULL, 0, 250, ssw_timer);
    logf("STYLES> UI timer %s", g_ssw_timer ? "started" : "### NOT started");
}

__declspec(dllexport) int __cdecl sc3_styles_available(void) {
    SSW_COUNT cnt; SSW_INFOF inf; SSW_SETDEF sd; SSW_MASK mk;
    return g_ssw && ssw_exe_ok() && ssw_api(&cnt, &inf, &sd, &mk);
}
__declspec(dllexport) int __cdecl sc3_styles_open(void) {
    if (!sc3_styles_available()) { logf("STYLES> sc3_styles_open: not available (%s)", g_ssw ? "sc3netmod has no stylesets exports" : "SC3RESIZE_STYLESETS=0"); return 0; }
    logf("STYLES> sc3_styles_open called");
    return ssw_open_now();
}
