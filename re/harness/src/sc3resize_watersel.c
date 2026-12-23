/* ================= WATERSEL (child/watersel 2026-12-22): water colour list on "Opciones de mods"
 * Owner pick (2026-12-22, from verify/waterpal): Original (default), Deep ocean, Clear blue, River teal. Lagoon is out.
 * No game file is touched and no colour of the game is copied: every colour here is ours. The ramps are the same stops and
 * monotone cubic as re/tools/waterpal/waterpal.py (verify/waterpal/RESULTS.md), computed at start.
 *
 * Where the colours go [static reads, cited in sc3resize_natworld.c and re/analysis/WATER_LOOK.md]:
 *   palette id 6 = palWater.bmp, 1 x 256: water corner colour = palWater[depth] (SIMDIRT 0x10013fab)
 *   palette ids 7 / 8 = palEdgeL / palEdgeD.bmp, 1 x 512: rows 0..255 = the map-edge water wall by depth, rows 256..511 the
 *     ground wall (SIMDIRT 0x10015acf). Only rows 0..255 are written, the ground half stays the player's own (or Natural World's).
 * The writes ride NATWORLD's palette-load hook (SIMDIRT 0x10016cce, nw_after_load): after the stock load and after
 * Natural World's own colours, so a chosen water look wins over Natural World's water and its land stays. Original writes
 * nothing, so with Original every table is the stock load (or Natural World's), byte for byte as before this block.
 * A change on the mods page applies on OK through NATWORLD's reload (ids 4, 6, 7, 8 reloaded from the files, then the
 * refresh FUN_10016c45 posts), the same path as the Natural World switch.
 * Saved as sc3resize.ini [water] look=stock|deep_ocean|clear_blue|river_teal. It is NOT an environment switch: sc3mp
 * compares the SC3... switches and would refuse players whose water differs; the water is drawing only (palWater is read
 * by the water and shore Draw code alone, SIMDIRT 0x10013fab / 0x1001461d).
 * SC3RESIZE_WATERSEL=0: no row and nothing written (the ini key is ignored). */

static int g_watersel = 1;    /* SC3RESIZE_WATERSEL=0 off */
static int g_ws_look;         /* index in k_ws, 0 = Original */
static int g_ws_page0;        /* the look shown when the mods page was built */
#define WS_N 4
typedef struct { const char *ini; SC3TXT label; int n; BYTE st[6][4]; } WS_LOOK;   /* stops: depth, R, G, B */
static const WS_LOOK k_ws[WS_N] = {
    { "stock",      { SC3KEY("resize.ws_stock"), "Original", "Original" }, 0, { { 0 } } },
    { "deep_ocean", { SC3KEY("resize.ws_deep"), "Oc\xe9" "ano", "Deep ocean" }, 6,
      { { 0, 48, 96, 142 }, { 8, 32, 76, 128 }, { 25, 20, 54, 104 }, { 60, 12, 36, 78 }, { 110, 9, 28, 64 }, { 255, 7, 22, 52 } } },
    { "clear_blue", { SC3KEY("resize.ws_clear"), "Azul claro", "Clear blue" }, 6,
      { { 0, 88, 146, 186 }, { 7, 62, 122, 178 }, { 22, 42, 94, 156 }, { 50, 30, 70, 128 }, { 90, 24, 58, 110 }, { 255, 18, 46, 92 } } },
    { "river_teal", { SC3KEY("resize.ws_teal"), "Turquesa", "River teal" }, 6,
      { { 0, 62, 122, 116 }, { 8, 42, 100, 98 }, { 25, 26, 76, 80 }, { 60, 16, 54, 62 }, { 110, 13, 44, 52 }, { 255, 10, 34, 42 } } },
};
static int ws_active(void) { return g_watersel && g_ws_look > 0; }
static int ws_row(void) { return g_watersel && g_nw_orig_load != NULL; }
static BYTE g_ws_rgb[3][256][3];   /* [0 surface, 1 lit wall, 2 dark wall][depth] for the current look */
static int  g_ws_rgb_look = -1;

/* monotone cubic (Fritsch-Carlson) through the stops of one channel, sampled at 0..255 (waterpal.py pchip) */
static void ws_pchip(const WS_LOOK *L, int ch, BYTE *out, int stride) {
    double d[5], m[6];
    int i, x, k = 0, n = L->n;
    for (i = 0; i < n - 1; i++) d[i] = (double)(L->st[i + 1][ch] - L->st[i][ch]) / (L->st[i + 1][0] - L->st[i][0]);
    m[0] = d[0]; m[n - 1] = d[n - 2];
    for (i = 1; i < n - 1; i++) m[i] = d[i - 1] * d[i] <= 0 ? 0 : 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]);
    for (x = 0; x < 256; x++) {
        double h, t, y;
        int v;
        while (k < n - 2 && x > L->st[k + 1][0]) k++;
        h = L->st[k + 1][0] - L->st[k][0];
        t = (x - L->st[k][0]) / h;
        y = (1 + 2 * t) * (1 - t) * (1 - t) * L->st[k][ch] + t * (1 - t) * (1 - t) * h * m[k]
          + t * t * (3 - 2 * t) * L->st[k + 1][ch] + t * t * (t - 1) * h * m[k + 1];
        v = (int)floor(y + 0.5);
        out[x * stride] = (BYTE)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}

/* the current look's surface ramp and both wall ramps (waterpal.py wall: a little greyer, 0.95 lit / 0.60 dark) */
static int ws_ramps(void) {
    const WS_LOOK *L;
    int c, dpt, s;
    if (g_ws_look <= 0 || g_ws_look >= WS_N) return 0;
    if (g_ws_rgb_look == g_ws_look) return 1;
    L = &k_ws[g_ws_look];
    for (c = 0; c < 3; c++) ws_pchip(L, c + 1, &g_ws_rgb[0][0][c], 3);
    for (dpt = 0; dpt < 256; dpt++) {
        const BYTE *v = g_ws_rgb[0][dpt];
        double gr = (v[0] + v[1] + v[2]) / 3.0;
        for (s = 1; s <= 2; s++) {
            double k = s == 1 ? 0.95 : 0.60, mm = s == 1 ? 0.12 : 0.05;
            for (c = 0; c < 3; c++) g_ws_rgb[s][dpt][c] = (BYTE)(int)floor(k * (v[c] * (1 - mm) + gr * mm) + 0.5);
        }
    }
    g_ws_rgb_look = g_ws_look;
    return 1;
}

/* called by nw_after_load after the stock load (and Natural World's colours) of palette id 6, 7 or 8 */
static void ws_after_load(BYTE *e, int id) {
    WORD **rows;
    int h, y, s = id - 6;
    if (!g_watersel || id < 6 || id > 8 || g_nw_fmt < 0 || !ws_ramps()) return;
    h = (int)*(WORD *)(e + 2) + 1;
    rows = *(WORD ***)(e + 4);
    if (h != (id == 6 ? 256 : 512) || !rows || IsBadReadPtr(rows, h * 4)) {
        logf("WATERSEL> palette %d has %d rows, expected %d: not written", id, h, id == 6 ? 256 : 512);
        return;
    }
    for (y = 0; y < 256; y++) {   /* top-down row y = depth y (water rows of the edge files: 0..255) */
        WORD *r = rows[(g_nw_fmt & 2) ? h - 1 - y : y];
        if (!r || IsBadWritePtr(r, 2)) return;
        r[0] = nw_pack(g_ws_rgb[s][y], g_nw_fmt);
    }
    logf("WATERSEL> palette %d: water %s written (256 rows of %d)", id, k_ws[g_ws_look].ini, h);
}

static int ws_find(const char *s) {
    int i;
    for (i = 0; i < WS_N; i++) if (!_stricmp(s, k_ws[i].ini)) return i;
    return 0;
}

/* at start, before nw_install's startup pass */
static void ws_startup(void) {
    char p[MAX_PATH], v[32];
    if (!g_watersel) { logf("WATERSEL> off (SC3RESIZE_WATERSEL=0): stock water, no row"); return; }
    nw_ini(p, sizeof(p));
    GetPrivateProfileStringA("water", "look", "stock", v, sizeof(v), p);
    g_ws_look = ws_find(v);
    logf("WATERSEL> look now %s (sc3resize.ini [water] look=%s)", k_ws[g_ws_look].ini, v);
}

/* a pick from the mods page: save, then reload the palettes so the loaded city shows it at once */
static void ws_set(int look) {
    char p[MAX_PATH];
    g_ws_look = look;
    nw_ini(p, sizeof(p));
    WritePrivateProfileStringA("water", "look", k_ws[look].ini, p);
    nw_reload();
    logf("WATERSEL> look %s from the mods page, palettes %s", k_ws[look].ini, g_nw_orig_load ? "reloaded" : "NOT reloaded (no hook)");
    logf("WATERSEL> look now %s", k_ws[look].ini);
}

/* The mods page row (mp_build / mp_close / ho_prefs_msg in sc3resize.c). The page has no free row for four radios (every
   row is taken, measured on the page picture), so the list is a button in the bottom row, between "Idioma" and the OK
   tick, the LANGSEL way: "Agua: <look>", each click shows the next look, OK applies it at once, anything else keeps.
   The slot is 138 px (Volver 74 and Idioma 194 make room): "Water: Deep ocean" needs about 128. Measured trade: the
   Idioma button's "<language> (al reiniciar)" caption, shown only after a click on it, clips its last letters for the
   longest language name (Nederlands): captions stay at 18 characters or fewer in every table. */
static int g_ws_pick;   /* the look the button shows */
static void ws_caption(char *out, int cap, int es) {
    _snprintf(out, cap, "%s: %s", SC3TR(es, "resize.ws_label", "Agua", "Water"), sc3lang_txt(es, &k_ws[g_ws_pick].label));
    out[cap - 1] = 0;
}

static int ws_page_build(void *fac, void *win, int es, int x, int y, int w, int h) {
    char t[96];
    BYTE *c;
    int n;
    if (!ws_row()) return 0;   /* no palette hook: the list could not apply */
    g_ws_page0 = g_ws_pick = g_ws_look;
    ws_caption(t, sizeof(t), es);
    n = mp_button(fac, win, MP_WS_BTN, t, x, y, w, h);
    c = (BYTE *)mp_child(win, MP_WS_BTN);
    if (c && !IsBadReadPtr(c, 0xa4))   /* dialog-local rect, for the lab (ws_lab.py pick) */
        logf("WATERSEL> page button local [%ld %ld %ld %ld], shows %s", *(LONG *)(c + 0x80), *(LONG *)(c + 0x84),
             *(LONG *)(c + 0x88), *(LONG *)(c + 0x8c), k_ws[g_ws_pick].ini);
    return n;
}

static void ws_click(void *win) {
    BYTE s[0x20];
    char t[96];
    void *c = mp_child(win, MP_WS_BTN);
    g_ws_pick = (g_ws_pick + 1) % WS_N;
    ws_caption(t, sizeof(t), ho_spanish());
    if (c && !IsBadReadPtr(c, 0xa4)) {
        ho_str(s, t); ho_v(c, 0x10c, 1, (DWORD)s, 0, 0, 0, 0); ho_str_free(s);
        ho_v(c, 0x154, 0, 0, 0, 0, 0, 0);   /* invalidate */
    }
    logf("WATERSEL> page pick: %s", k_ws[g_ws_pick].ini);
}

/* OK: apply the shown look when it changed; returns 1 when it did */
static int ws_page_close(void *win) {
    if (!g_watersel || !mp_child(win, MP_WS_BTN)) return 0;
    if (g_ws_pick == g_ws_page0) { logf("WATERSEL> mods page: no change (look %s)", k_ws[g_ws_pick].ini); return 0; }
    ws_set(g_ws_pick);
    return 1;
}
