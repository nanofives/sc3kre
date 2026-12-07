/* ======================================================================================================== MENUBTN
 * (child menubtn 2026-12-06, owner: "add a new multiplayer button on the home screen / main menu, also a button to edit
 * styles, ... generate a texture and put them near the others so it looks like a seamless main menu"). #included by
 * sc3resize.c after sc3resize_exchbtn.c (uses rcb_newraster, mpui_open, rz_mb_stock_from_ixf, rz_mk_add, pkr_rgb).
 * Evidence: re/sessions/STATUS_menubtn.md, verify/menubtn/RESULTS.md.
 *
 * The stock menu [CONFIRMED, exe decomp + CodeView]:
 *  - cSC3MainMenu (vtable 0x004d2c20) Init 0x0043a8b9 makes each button with create_main_menu_btn 0x0043b3b2(id, x, y,
 *    &btn) (cSC3WinMainMenuBtn, vtable 0x004d2a20), gives it a 4 x 2 frame sheet with SetBuffer vt+0x1ec (art from
 *    MAIN.IXF {0x82b9b75c, 0x22729930..38}, colour key 0xff00ff set by get_buffer 0x0043b31b: vt+0x18c ColorFromRGB,
 *    vt+0xc8 SetColorKey), and adds it (ChildAdd vt+0x34). The text is a separate cSC3WinMainMenuLabel (vtable
 *    0x004d2824) made by create_main_menu_label 0x0043b436(id + 0x10000, string group, instance, &lbl), SetFontInfo
 *    vt+0x1f4(font = RZ::WCM() vt+0x14(0x10), tFontColors {fore 0xffd778, back, 0, back, high 0xffff20, back}),
 *    AutoSize vt+0x1f8, then GZWinMoveTo vt+0xcc centred on its point.
 *  - Hover: the button takes the mouse capture, its GZPaint 0x00439ca0 steps one frame every 101 ms (loop of 8) and
 *    set_label_highlight 0x0043a069 sends {3, 0x35de5228, on} to the window with id + 0x10000 (the label).
 *  - Click: GZOnMouseDownL 0x00439ed1 SendMsg {3, 1, id} to the menu -> cSC3MainMenu::GZOnCommand 0x0043b51d (vt+0x1e0):
 *    Preferences (c2) and Credits (c3) run inline, inside the menu's modal loop; the rest end the loop. Unknown ids: false.
 *
 * This block wraps Init (vt+0x24) and GZOnCommand (vt+0x1e0) of cSC3MainMenu:
 *  - after the stock Init, two more cSC3WinMainMenuBtn with ids MBT_ID_MP / MBT_ID_STY and their labels (the stock label
 *    recipe, our caption, own outline colour). Each sheet is OUR art (re/tools/menubtn_render.py -> menubtn_mp.bmp /
 *    menubtn_styles.bmp beside the DLL, 32-bit BGRA, 4 x 2 frames). Like the stock sheets, a pixel with any coverage is
 *    blended with the stock picture under it (decoded from MAIN.IXF, as MENUBG does), the rest is the colour key; the
 *    edge pixels are registered with MENUMASK so a custom menu_bg.bmp re-blends them exactly like the stock buttons.
 *  - our ids run inline (like Preferences): Multiplayer = mpui_open() (sc3mp.dll mp_ui_open, a child of the menu while
 *    it runs: sc3mp_ui.c menu_win); Styles = sc3_styles_open() exported by this DLL (stream stylesets, agreed 2026-12-06:
 *    int __cdecl sc3_styles_open(void), 1 = opened; sc3_styles_available()), looked up with GetProcAddress so the two
 *    branches merge in any order; missing or 0 -> a small stub window with the title.
 * The Multiplayer button exists only when sc3mp.dll exports mp_ui_open (and MPUI is on).
 * Switch: SC3RESIZE_MENUBTN=0 (env) or sc3resize.ini [interface] menu_buttons=0 -> no hooks, stock menu.
 * SC3RESIZE_MENUBTN_POS="x1,y1,x2,y2" moves the two sheets (frame top-left on the 800x600 menu) for layout tests. */
#define MBT_VT_MENU    0x004d2c20u
#define MBT_INIT_STOCK 0x0043a8b9u
#define MBT_CMD_STOCK  0x0043b51du
#define MBT_MKBTN      0x0043b3b2u   /* create_main_menu_btn(id, x, y, &btn) cdecl */
#define MBT_MKLBL      0x0043b436u   /* create_main_menu_label(id, group, instance, &lbl) cdecl */
#define MBT_RZWCM      0x0047037bu   /* RZ::WCM() */
#define MBT_SLBX       0x0048459fu   /* SL::BX(): the menu's click sound, vt+0x14(1, 0xd, 0, 0, 0) as GZOnCommand */
#define MBT_OPNEW      0x004b4890u
#define MBT_GENDLG     0x00444c61u
#define MBT_GENDLG_VT  0x004d40b0u
#define MBT_BUF_CTOR   0x00487553u
#define MBT_BUF_DTOR   0x004875d1u
#define MBT_MAINMENU   0x004faa3cu   /* pMainMenuWin */
#define MBT_ID_MP      0x712bf5c6u   /* next free ids after the stock 0x712bf5be..c5 */
#define MBT_ID_STY     0x712bf5c7u
#define MBT_LBL_GROUP  0x3c09affu    /* the stock labels' string group; instance 1 = "Nueva ciudad", caption replaced */
#define MBT_STUB_CLOSE 0x6d7b0c01u

typedef struct {
    DWORD id;
    const char *file;     /* beside the DLL */
    LONG x, y;            /* frame top-left on the 800x600 screen (the menu window is 640x480 at (80,60): local = x - 80) */
    LONG lx, ly;          /* label centre, relative to the frame. Round 2 (MAXIS stamp): the stamp's letters sit at
                             y ~105 of our 138-px frame (block y 89..125, x 54..106). Stock Jugar escenario (same frame
                             height) puts its label just above its block, 6 px over it: Styles does the same (ly 80, label
                             y 66..95). Multiplayer cannot go up: its label would run into "Jugar escenario" (screen
                             y 144..173, x to 576; ours from 572), so it sits under the letters (ly 128, label y 114..143,
                             over the block's bottom edge only).
                             Round 4: the block is now in the paper's near corner at frame y ~108..128 (x 72..105), so
                             Styles sits 6 px over it like Escenario (ly 87) and Multiplayer goes under the sheet's
                             corner (ly 150, label y 136..165 of the frame, screen 198..227) */
    DWORD back;           /* label outline colour (stock: one per button, 0x40601f .. 0x807860) */
    SC3TXT text;
} MBT_BTN;
static MBT_BTN g_mbt_btn[2] = {
    { MBT_ID_MP,  "menubtn_mp.bmp",     568, 62, 80, 150, 0x405a78,
      { SC3KEY("menubtn.mp"), "Multijugador", "Multiplayer" } },
    { MBT_ID_STY, "menubtn_styles.bmp",  84, 60, 74, 87, 0x786048,
      { SC3KEY("menubtn.styles"), "Estilos", "Styles" } } };

static int   g_mbt = 1, g_mbt_on;
static void *g_mbt_init_orig, *g_mbt_cmd_orig;
static WORD *g_mbt_bg;                    /* the stock 800x600 picture (565), ours when MENUBG did not decode it */
typedef struct { LONG i; WORD v; WORD beta; } MBT_RING;
static MBT_RING *g_mbt_ring;              /* our edge pixels for MENUMASK */
static int   g_mbt_nring, g_mbt_capring, g_mbt_ringdone;
static BYTE *g_mbt_stub;                  /* the Styles stub window (own reference) */

typedef DWORD (__fastcall *MBT_FN0)(void *self, void *edx);
typedef DWORD (__fastcall *MBT_FN2)(void *self, void *edx, DWORD a, DWORD b);

static void mbt_config(void) {
    char p[MAX_PATH], v[64];
    ho_ini_path(p, sizeof(p));
    g_mbt = GetPrivateProfileIntA("interface", "menu_buttons", 1, p) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3RESIZE_MENUBTN", v, sizeof(v))) g_mbt = atoi(v) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3RESIZE_MENUBTN_POS", v, sizeof(v))) {
        LONG a[4];
        if (sscanf(v, "%ld,%ld,%ld,%ld", &a[0], &a[1], &a[2], &a[3]) == 4) {
            g_mbt_btn[0].x = a[0]; g_mbt_btn[0].y = a[1]; g_mbt_btn[1].x = a[2]; g_mbt_btn[1].y = a[3];
        }
    }
}

/* ---- the sheet: 32-bit BMP (BI_RGB, bottom-up or top-down), straight alpha in the 4th byte. Returns BGRA top-down. */
#define MBT_NFR 8
/* round 3: the title block's surface per frame, (ns+1) x (nt+1) frame-pixel points, row-major by t ("MBTS" v2) */
typedef struct { int ns, nt; float *pts; } MBT_MESH;
static BYTE *mbt_load_bmp(const char *leaf, LONG *w, LONG *h, MBT_MESH *mesh) {
    char path[MAX_PATH];
    DWORD len = 0, off;
    BYTE *f, *out;
    LONG bw, bh, y;
    rz_mb_path(path, sizeof(path), leaf);
    f = rz_mb_readfile(path, &len);
    if (!f) { logf("MENUBTN> %s not found", path); return NULL; }
    if (len < 54 || f[0] != 'B' || f[1] != 'M' || *(WORD *)(f + 28) != 32 || *(DWORD *)(f + 30) != 0) {
        logf("MENUBTN> %s: not a 32-bit BI_RGB BMP", path); free(f); return NULL;
    }
    off = *(DWORD *)(f + 10); bw = *(LONG *)(f + 18); bh = *(LONG *)(f + 22);
    *w = bw; *h = bh < 0 ? -bh : bh;
    if (bw < 8 || *h < 4 || bw > 2048 || *h > 2048 || (bw & 3) || (*h & 1) || off + (DWORD)(bw * *h * 4) > len) {
        logf("MENUBTN> %s: %ldx%ld, not a 4 x 2 frame sheet", path, bw, bh); free(f); return NULL;
    }
    out = (BYTE *)malloc((size_t)bw * *h * 4);
    if (out) for (y = 0; y < *h; y++) memcpy(out + (size_t)y * bw * 4, f + off + (size_t)(bh < 0 ? y : *h - 1 - y) * bw * 4, (size_t)bw * 4);
    mesh->ns = mesh->nt = 0; mesh->pts = NULL;
    {   /* the stamp map menubtn_render.py appends after the pixels: "MBTS", 2, frames, ns, nt, then per frame
           (ns+1)*(nt+1) points of 2 float32. Version 1 (round 2, 3 corners per frame) is no longer read. */
        DWORD t = off + (DWORD)(bw * *h * 4), ns, nt, n;
        if (t + 20 <= len && !memcmp(f + t, "MBTS", 4) && *(DWORD *)(f + t + 4) == 2 && *(DWORD *)(f + t + 8) == MBT_NFR) {
            ns = *(DWORD *)(f + t + 12); nt = *(DWORD *)(f + t + 16);
            n = (ns + 1) * (nt + 1) * 2 * MBT_NFR;
            if (ns >= 1 && nt >= 1 && ns <= 64 && nt <= 64 && t + 20 + n * 4 <= len && (mesh->pts = (float *)malloc(n * 4)) != NULL) {
                memcpy(mesh->pts, f + t + 20, n * 4);
                mesh->ns = (int)ns; mesh->nt = (int)nt;
            }
        } else if (t + 8 <= len && !memcmp(f + t, "MBTS", 4))
            logf("MENUBTN> %s: stamp map version %lu, expected 2 (rebuild the art with menubtn_render.py)", path, *(DWORD *)(f + t + 4));
    }
    free(f);
    return out;
}

static void mbt_ring_add(LONG i, WORD v, WORD beta) {
    if (g_mbt_nring == g_mbt_capring) {
        int cap = g_mbt_capring ? g_mbt_capring * 2 : 4096;
        MBT_RING *n = (MBT_RING *)realloc(g_mbt_ring, cap * sizeof(MBT_RING));
        if (!n) return;
        g_mbt_ring = n; g_mbt_capring = cap;
    }
    g_mbt_ring[g_mbt_nring].i = i; g_mbt_ring[g_mbt_nring].v = v; g_mbt_ring[g_mbt_nring].beta = beta;
    g_mbt_nring++;
}

/* MENUMASK hook: called at the end of rz_mk_build (and here when that already ran). Our ring pixels were blended with
   the stock picture exactly as Maxis blended theirs, so the same correction applies: beta = the stock picture's share. */
static void mbt_mask_add(void) {
    int k, n = 0;
    if (g_mbt_ringdone || g_mk_state != 1 || !g_mbt_nring) return;
    for (k = 0; k < g_mbt_nring; k++) n += rz_mk_add(g_mbt_ring[k].i, g_mbt_ring[k].v, g_mbt_ring[k].beta);
    g_mbt_ringdone = 1;
    logf("MENUBTN> %d of %d edge pixels registered with MENUMASK", n, g_mbt_nring);
}

/* ---- MAXIS stamp (round 2, owner: "they have the maxis logo at the bottom the same way the others do"; round 3, owner:
 * "la hoja de maxis en la animacion no sigue el estilo de la hoja").
 * Every stock sheet has a title block in the paper's near corner: its bottom side is the inset border, its right heavy
 * side lies on the right border, a heavy left side and a thin top side close it, and inside it the MAXIS ring with the
 * five letters M A X I S along its centre line. Our sheets draw the block (re/tools/menubtn_render.py) and leave it
 * empty: the ring and letters are copied here, at run time, from the game's own Cargar sheet (MAIN.IXF {0x82b9b75c,
 * 0x22729932}, 1092x436, frame 0, the largest stock block: 46 x 26 px), so no EA mark ships in our files.
 * Measured on that frame: block corner TL (155.5,160.5), long side (41,20.5), short side (-13.5,22.5) px; the logo
 * window is s 0.05..0.96 along the long side, t 0.12..0.90 along the short one (it keeps the block's own strokes out).
 * Round 3 transfer (round 2 mapped 3 corners affinely, which missed our curved paper by 1.2..3.9 px per frame, and
 * multiplied our colour by stock / paper white, which carried Cargar's cloud blotches in as grey smudges):
 *  - source: ink coverage per Cargar pixel, a = (P - R) / (P - 41) with P the brightest red in its 7 x 7 neighbourhood
 *    (the paper there) and 41 the red of the stock heavy strokes; then ((a - 0.10) / 0.70)^1.4, clamped, drops the
 *    paper haze (median coverage in the window 0.10). Round 4: the block is now the stock share of the paper (24 x 14
 *    px, Terreno's and Preferencias' size, about half of Cargar's 46 x 26), and at that size the stock stamps print
 *    lighter: rectified through their own blocks, Terreno / Preferencias carry mean ink 0.234 / 0.232 on the crescent,
 *    0.231 / 0.246 on the letters, 0.149 / 0.152 on the top arc; round 3's (a - 0.11) / 0.45 gave ours 0.305 / 0.297 /
 *    0.177, this curve 0.240 / 0.230 / 0.144 (Styles sheet). The "faint right arc" of round 3 is not a loss: the stamp
 *    has no right arc on any stock sheet (Cargar, Terreno, Preferencias, Nueva, rectified), its top arc ends at 0.7 of
 *    the block on all of them and on ours;
 *  - map: the generator sends the block's surface per frame as a grid of frame-pixel points (MBT_MESH, the same surface
 *    it draws the paper with, 0.01 px apart); each grid triangle is rasterized at 4 x 4 sub-samples, the sub-sample's
 *    (s, t) is interpolated, and the source coverage is read there (bilinear, through Cargar's block corners);
 *  - ink: our pixel times (1 - a * (1 - K)), K = our block ink (36,46,150) over our paper (244,248,255), so the letters
 *    are the same ink as the block strokes and take the paper's light and ripple like them.
 * SC3RESIZE_MENUBTN_STAMP=0: no copy (the block stays empty). */
#define MBT_STAMP_INST 0x22729932u
static float *g_mbt_src;          /* Cargar frame 0 ink coverage 0..1, MBT_SRC_W x MBT_SRC_H; NULL = not read (yet) */
static int    g_mbt_src_state;    /* 0 not tried, 1 ok, -1 failed */
#define MBT_SRC_W 273
#define MBT_SRC_H 218
static const float k_mbt_stl[2] = { 155.5f, 160.5f }, k_mbt_su[2] = { 41.0f, 20.5f }, k_mbt_sv[2] = { -13.5f, 22.5f };
static const float k_mbt_ink[3] = { 36.0f / 244.0f, 46.0f / 248.0f, 150.0f / 255.0f };
#define MBT_S0 0.05f
#define MBT_S1 0.96f
#define MBT_T0 0.12f
#define MBT_T1 0.90f
#define MBT_RINK 41.0f
#define MBT_A_LO 0.10f
#define MBT_A_SPAN 0.70f
#define MBT_A_GAM 1.4f   /* round 4 */
double __cdecl pow(double, double);   /* not <math.h>: it declares logf, which clashes with the logger */
#define MBT_SS 4

static double mbt_ms(void) {
    LARGE_INTEGER q, f;
    QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f);
    return (double)q.QuadPart * 1000.0 / (double)f.QuadPart;
}

static LONG mbt_floor(float v) { LONG i = (LONG)v; return (float)i > v ? i - 1 : i; }

static float mbt_src_a(float x, float y) {
    int x0, y0;
    float ax, ay;
    const float *a;
    if (x < 0) x = 0; if (y < 0) y = 0;
    if (x > MBT_SRC_W - 1.001f) x = MBT_SRC_W - 1.001f; if (y > MBT_SRC_H - 1.001f) y = MBT_SRC_H - 1.001f;
    x0 = (int)x; y0 = (int)y; ax = x - x0; ay = y - y0;
    a = g_mbt_src + y0 * MBT_SRC_W + x0;
    return (a[0] * (1 - ax) + a[1] * ax) * (1 - ay) + (a[MBT_SRC_W] * (1 - ax) + a[MBT_SRC_W + 1] * ax) * ay;
}

static int mbt_src_load(void) {
    char path[MAX_PATH], *sl, v[8];
    HANDLE h;
    DWORD rec[5], got, magic = 0, n = 0, off = 0, size = 0;
    BYTE *pay = NULL;
    WORD *px = NULL;
    BYTE *red = NULL;
    LONG dec, w, hh, x, y;
    double t0 = mbt_ms();
    if (g_mbt_src_state) return g_mbt_src_state > 0;
    g_mbt_src_state = -1;
    if (GetEnvironmentVariableA("SC3RESIZE_MENUBTN_STAMP", v, sizeof(v)) && v[0] == '0') { logf("MENUBTN> stamp copy off (SC3RESIZE_MENUBTN_STAMP=0)"); return 0; }
    if (!GetModuleFileNameA(NULL, path, sizeof(path))) return 0;
    sl = strrchr(path, '\\'); if (sl) sl[1] = 0; else path[0] = 0;
    lstrcatA(path, "Res\\UI\\Shared\\MAIN.IXF");
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { logf("MENUBTN> stamp: cannot open %s", path); return 0; }
    if (ReadFile(h, &magic, 4, &got, NULL) && got == 4 && magic == 0x80c381d7)
        while (n++ < 100000 && ReadFile(h, rec, 20, &got, NULL) && got == 20) {
            if (!rec[0] && !rec[1] && !rec[2]) break;
            if (rec[3] == 0xFFFFFFFF || rec[4] == 0xFFFFFFFF) continue;
            if (rec[0] == 0x82b9b75c && rec[1] == MBT_STAMP_INST && rec[2] == 0x62b9da24) { off = rec[3]; size = rec[4]; break; }
        }
    if (size >= 0x20 && size <= 0x200000 && (pay = (BYTE *)malloc(size)) != NULL &&
        SetFilePointer(h, (LONG)off, NULL, FILE_BEGIN) == off && ReadFile(h, pay, size, &got, NULL) && got == size) {
        w = (LONG)((DWORD *)pay)[2]; hh = (LONG)((DWORD *)pay)[3];
        if (((DWORD *)pay)[4] == 7 && w == MBT_SRC_W * 4 && hh == MBT_SRC_H * 2 && (px = (WORD *)malloc((size_t)w * hh * 2)) != NULL) {
            dec = rz_qfs_decode(pay + 0x18, size - 0x18, (BYTE *)px, (DWORD)w * hh * 2);
            if (dec == w * hh * 2 && (red = (BYTE *)malloc(MBT_SRC_W * MBT_SRC_H)) != NULL &&
                (g_mbt_src = (float *)malloc(MBT_SRC_W * MBT_SRC_H * sizeof(float))) != NULL) {
                for (y = 0; y < MBT_SRC_H; y++)
                    for (x = 0; x < MBT_SRC_W; x++) {
                        LONG c[3];
                        rz_mk_rgb(px[y * w + x], c);
                        red[y * MBT_SRC_W + x] = (BYTE)c[0];
                    }
                for (y = 0; y < MBT_SRC_H; y++)
                    for (x = 0; x < MBT_SRC_W; x++) {
                        int i, j, pmax = 0;
                        float a, r = red[y * MBT_SRC_W + x];
                        for (j = -3; j <= 3; j++)
                            for (i = -3; i <= 3; i++) {
                                LONG xx = x + i, yy = y + j, q;
                                if (xx < 0) xx = 0; if (yy < 0) yy = 0; if (xx >= MBT_SRC_W) xx = MBT_SRC_W - 1; if (yy >= MBT_SRC_H) yy = MBT_SRC_H - 1;
                                q = red[yy * MBT_SRC_W + xx]; if (q > pmax) pmax = q;
                            }
                        a = (pmax - r) / (pmax - MBT_RINK > 1.0f ? pmax - MBT_RINK : 1.0f);
                        if (a < 0) a = 0; if (a > 1) a = 1;
                        a = (a - MBT_A_LO) / MBT_A_SPAN;
                        a = a < 0 ? 0 : a > 1 ? 1 : a;
                        g_mbt_src[y * MBT_SRC_W + x] = a > 0 ? (float)pow(a, MBT_A_GAM) : 0;
                    }
            } else logf("MENUBTN> stamp: sheet 0x%08lX decode gave %ld", MBT_STAMP_INST, dec);
        } else logf("MENUBTN> stamp: sheet 0x%08lX is %ldx%ld format %lu, not the measured %dx%d", MBT_STAMP_INST, w, hh,
                    ((DWORD *)pay)[4], MBT_SRC_W * 4, MBT_SRC_H * 2);
    } else logf("MENUBTN> stamp: sheet 0x%08lX not read from %s", MBT_STAMP_INST, path);
    CloseHandle(h);
    free(pay); free(px); free(red);
    if (!g_mbt_src) return 0;
    g_mbt_src_state = 1;
    logf("MENUBTN> stamp source: MAIN.IXF sheet 0x%08lX frame 0, ink coverage built in %.1f ms", MBT_STAMP_INST, mbt_ms() - t0);
    return 1;
}

/* px: BGRA top-down sheet (4 x 2 frames); mesh: per frame the block's surface (see MBT_MESH) */
static int mbt_stamp(BYTE *px, LONG w, LONG h, const MBT_MESH *mesh) {
    LONG fw = w / 4, fh = h / 2, f, n = 0;
    int ns = mesh->ns, nt = mesh->nt, np = (ns + 1) * (nt + 1);
    float *sub = NULL;
    if (!mbt_src_load() || !mesh->pts) return 0;
    for (f = 0; f < MBT_NFR; f++) {
        const float *M = mesh->pts + (size_t)f * np * 2;
        float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
        LONG bx0, by0, bx1, by1, bw, bh, ox = (f % 4) * fw, oy = (f / 4) * fh, x, y;
        int i, j, k;
        for (k = 0; k < np; k++) {
            if (M[2 * k] < minx) minx = M[2 * k]; if (M[2 * k] > maxx) maxx = M[2 * k];
            if (M[2 * k + 1] < miny) miny = M[2 * k + 1]; if (M[2 * k + 1] > maxy) maxy = M[2 * k + 1];
        }
        bx0 = (LONG)minx - 1; by0 = (LONG)miny - 1; bx1 = (LONG)maxx + 2; by1 = (LONG)maxy + 2;
        if (bx0 < 0) bx0 = 0; if (by0 < 0) by0 = 0; if (bx1 > fw) bx1 = fw; if (by1 > fh) by1 = fh;
        if (bx1 <= bx0 || by1 <= by0) continue;
        bw = bx1 - bx0; bh = by1 - by0;
        free(sub);
        if (!(sub = (float *)calloc((size_t)bw * bh * MBT_SS * MBT_SS, sizeof(float)))) return (int)n;
        /* rasterize every grid triangle, as draw_paper splits its quads: (00,01,11) and (00,11,10) */
        for (j = 0; j < nt; j++)
            for (i = 0; i < ns; i++) {
                int q[4][2] = { { j, i }, { j, i + 1 }, { j + 1, i + 1 }, { j + 1, i } }, tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } }, tt;
                for (tt = 0; tt < 2; tt++) {
                    float P[3][2], ST[3][2], ar, x0f = 1e9f, x1f = -1e9f, y0f = 1e9f, y1f = -1e9f;
                    LONG sx0, sx1, sy0, sy1, sx, sy;
                    for (k = 0; k < 3; k++) {
                        int jj = q[tri[tt][k]][0], ii = q[tri[tt][k]][1];
                        P[k][0] = (M[2 * (jj * (ns + 1) + ii)] - bx0) * MBT_SS;
                        P[k][1] = (M[2 * (jj * (ns + 1) + ii) + 1] - by0) * MBT_SS;
                        ST[k][0] = (float)ii / ns; ST[k][1] = (float)jj / nt;
                        if (P[k][0] < x0f) x0f = P[k][0]; if (P[k][0] > x1f) x1f = P[k][0];
                        if (P[k][1] < y0f) y0f = P[k][1]; if (P[k][1] > y1f) y1f = P[k][1];
                    }
                    ar = (P[1][0] - P[0][0]) * (P[2][1] - P[0][1]) - (P[2][0] - P[0][0]) * (P[1][1] - P[0][1]);
                    if (ar > -1e-6f && ar < 1e-6f) continue;
                    sx0 = mbt_floor(x0f); sx1 = mbt_floor(x1f) + 1; sy0 = mbt_floor(y0f); sy1 = mbt_floor(y1f) + 1;
                    if (sx0 < 0) sx0 = 0; if (sy0 < 0) sy0 = 0;
                    if (sx1 > bw * MBT_SS - 1) sx1 = bw * MBT_SS - 1; if (sy1 > bh * MBT_SS - 1) sy1 = bh * MBT_SS - 1;
                    for (sy = sy0; sy <= sy1; sy++)
                        for (sx = sx0; sx <= sx1; sx++) {
                            float gx = sx + 0.5f, gy = sy + 0.5f, w0, w1, w2, s, t;
                            w0 = ((P[1][0] - gx) * (P[2][1] - gy) - (P[2][0] - gx) * (P[1][1] - gy)) / ar;
                            w1 = ((P[2][0] - gx) * (P[0][1] - gy) - (P[0][0] - gx) * (P[2][1] - gy)) / ar;
                            w2 = 1.0f - w0 - w1;
                            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                            s = w0 * ST[0][0] + w1 * ST[1][0] + w2 * ST[2][0];
                            t = w0 * ST[0][1] + w1 * ST[1][1] + w2 * ST[2][1];
                            if (s < MBT_S0 || s > MBT_S1 || t < MBT_T0 || t > MBT_T1) continue;
                            sub[sy * bw * MBT_SS + sx] = mbt_src_a(k_mbt_stl[0] + s * k_mbt_su[0] + t * k_mbt_sv[0],
                                                                   k_mbt_stl[1] + s * k_mbt_su[1] + t * k_mbt_sv[1]);
                        }
                }
            }
        for (y = 0; y < bh; y++)
            for (x = 0; x < bw; x++) {
                float a = 0;
                int sx, sy;
                BYTE *d;
                for (sy = 0; sy < MBT_SS; sy++)
                    for (sx = 0; sx < MBT_SS; sx++) a += sub[(y * MBT_SS + sy) * bw * MBT_SS + x * MBT_SS + sx];
                a /= (float)(MBT_SS * MBT_SS);
                if (a <= 0) continue;
                d = px + ((size_t)(oy + by0 + y) * w + ox + bx0 + x) * 4;
                if (!d[3]) continue;
                for (k = 0; k < 3; k++) d[2 - k] = (BYTE)(d[2 - k] * (1.0f - a * (1.0f - k_mbt_ink[k])) + 0.5f);   /* BGRA */
                n++;
            }
    }
    free(sub);
    return (int)n;
}

/* the sheet as a game raster in the display format: covered pixels over the stock picture, the rest keyed */
static void *mbt_raster(BYTE *menu, MBT_BTN *b) {
    BYTE *px, *bits;
    LONG w, h, fw, fh, x, y, pitch;
    DWORD fmt[2] = { 0, 0 }, key;
    WORD keyv;
    void *R;
    int locked = 0;
    MBT_MESH mesh;
    int nst;
    double t0 = mbt_ms(), t1, t2;   /* QPC: GetTickCount in this process is not wall time (measured: 0 ms over 1.1 s) */
    if (!(px = mbt_load_bmp(b->file, &w, &h, &mesh))) return NULL;
    fw = w / 4; fh = h / 2;
    t1 = mbt_ms();
    nst = mesh.pts ? mbt_stamp(px, w, h, &mesh) : 0;
    free(mesh.pts);
    t2 = mbt_ms();
    if (mesh.ns) logf("MENUBTN> %s: read in %.1f ms, MAXIS stamp copied into %d pixels in %.1f ms", b->file, t1 - t0, nst, t2 - t1);
    else logf("MENUBTN> %s: no stamp map (an older sheet), block left as drawn", b->file);
    if (!(R = rcb_newraster(menu, w, h))) { logf("MENUBTN> no raster %ldx%ld", w, h); free(px); return NULL; }
    __try {
        ho_v(R, 0x4c, 1, (DWORD)fmt, 0, 0, 0, 0);
        if (fmt[1] != 16 || (fmt[0] != 7 && fmt[0] != 5)) { logf("MENUBTN> raster format {%lu,%lu}: not 16-bit", fmt[0], fmt[1]); __leave; }
        keyv = pkr_rgb(255, 0, 255, fmt[0]);
        if (!(ho_v(R, 0x1c, 1, 0x40, 0, 0, 0, 0) & 0xff)) { logf("MENUBTN> raster lock failed"); __leave; }
        locked = 1;
        bits = (BYTE *)ho_v(R, 0x1a8, 0, 0, 0, 0, 0, 0); pitch = (LONG)ho_v(R, 0x1ac, 0, 0, 0, 0, 0, 0);
        if (!bits || pitch < w * 2) { logf("MENUBTN> raster bits %p pitch %ld", bits, pitch); __leave; }
        for (y = 0; y < h; y++) {
            WORD *row = (WORD *)(bits + y * pitch);
            for (x = 0; x < w; x++) {
                const BYTE *s = px + ((size_t)y * w + x) * 4;
                LONG a = s[3], mx = b->x + x % fw, my = b->y + y % fh, c[3] = { 0, 0, 0 };
                WORD v;
                if (!a || mx < 0 || my < 0 || mx >= NAT_W || my >= NAT_H) { row[x] = keyv; continue; }
                if (a < 255 && g_mbt_bg) rz_mk_rgb(g_mbt_bg[my * NAT_W + mx], c);
                v = pkr_rgb((s[2] * a + c[0] * (255 - a)) / 255, (s[1] * a + c[1] * (255 - a)) / 255, (s[0] * a + c[2] * (255 - a)) / 255, fmt[0]);
                if (v == keyv) v ^= 1;                        /* never the key by accident */
                row[x] = v;
                if (a < 255 && g_mbt_bg && fmt[0] == 7 && !g_mbt_ringdone) mbt_ring_add(my * NAT_W + mx, v, (WORD)(((255 - a) * 256 + 127) / 255));
            }
        }
        ho_v(R, 0x20, 1, 0x40, 0, 0, 0, 0); locked = 0;
        key = ho_v(R, 0x18c, 3, 0xff, 0x00, 0xff, 0, 0);     /* ColorFromRGB, then SetColorKey: as get_buffer 0x0043b31b */
        ho_v(R, 0xc8, 1, key & 0xffff, 0, 0, 0, 0);
        free(px); px = NULL;
        logf("MENUBTN> %s: %ldx%ld sheet (frames %ldx%ld) at (%ld,%ld), format %lu, key 0x%04lX, filled in %.1f ms", b->file, w, h,
             fw, fh, b->x, b->y, fmt[0], key & 0xffff, mbt_ms() - t2);
        return R;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> fault 0x%08lX filling %s", GetExceptionCode(), b->file); }
    if (locked) ho_v(R, 0x20, 1, 0x40, 0, 0, 0, 0);
    ho_v(R, 0x08, 0, 0, 0, 0, 0, 0);
    free(px);
    return NULL;
}

#define MBT_LBL_MARGIN 4
/* test only (child menubtn 2026-12-06): SC3RESIZE_MENUBTN_MEASURE="text|text|..." logs the label width of each text in
   the label font (caption + AutoSize), then puts the real caption back. Used to check all 7 languages in one run. */
static void mbt_measure(void *lbl, BYTE *cur) {
    char v[1024], *t, *n;
    BYTE s[0x20];
    if (!GetEnvironmentVariableA("SC3RESIZE_MENUBTN_MEASURE", v, sizeof(v))) return;
    for (t = v; t && *t; t = n) {
        n = strchr(t, '|');
        if (n) *n++ = 0;
        ho_str(s, t);
        ho_v(lbl, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
        ho_str_free(s);
        ho_v(lbl, 0x1f8, 0, 0, 0, 0, 0, 0);
        logf("MENUBTN> measure \"%s\" = %ld px", t, (LONG)ho_v(lbl, 0x90, 0, 0, 0, 0, 0, 0));
    }
    (void)cur;
}

static int mbt_add_one(BYTE *menu, MBT_BTN *b, int es) {
    void *btn = NULL, *lbl = NULL, *R, *wcm, *font;
    DWORD col[6];
    BYTE s[0x20];
    LONG lw, lh, ox = ((LONG *)(menu + 0x80))[0], oy = ((LONG *)(menu + 0x80))[1];   /* the menu window's origin on screen */
    if (ho_v(menu, 0x78, 1, b->id, 0, 0, 0, 0)) return 0;   /* already there (Init ran twice) */
    if (!(R = mbt_raster(menu, b))) return 0;
    if (!(((BYTE (__cdecl *)(DWORD, LONG, LONG, void **))MBT_MKBTN)(b->id, b->x - ox, b->y - oy, &btn) & 0xff) || !btn) {
        ho_v(R, 0x08, 0, 0, 0, 0, 0, 0); logf("MENUBTN> button 0x%08lX not made", b->id); return 0;
    }
    ho_v(btn, 0x1ec, 1, (DWORD)R, 0, 0, 0, 0);               /* SetBuffer (takes its own reference, sets the size) */
    ho_v(R, 0x08, 0, 0, 0, 0, 0, 0);
    if (!(ho_v(menu, 0x34, 1, (DWORD)btn, 0, 0, 0, 0) & 0xff)) { ho_v(btn, 0x08, 0, 0, 0, 0, 0, 0); logf("MENUBTN> menu refused 0x%08lX", b->id); return 0; }
    ho_v(btn, 0x08, 0, 0, 0, 0, 0, 0);
    /* the label, as the stock ones */
    if ((((BYTE (__cdecl *)(DWORD, DWORD, DWORD, void **))MBT_MKLBL)(b->id + 0x10000, MBT_LBL_GROUP, 1, &lbl) & 0xff) && lbl) {
        ho_str(s, sc3lang_txt(es, &b->text));
        ho_v(lbl, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);           /* SetCaption */
        ho_str_free(s);
        wcm = ((void *(__cdecl *)(void))MBT_RZWCM)();
        font = wcm ? (void *)ho_v(wcm, 0x14, 1, 0x10, 0, 0, 0, 0) : NULL;
        col[0] = 0xffd778; col[1] = b->back; col[2] = 0; col[3] = b->back; col[4] = 0xffff20; col[5] = b->back;
        ho_v(lbl, 0x1f4, 2, (DWORD)font, (DWORD)col, 0, 0, 0);   /* SetFontInfo */
        if (GetEnvironmentVariableA("SC3RESIZE_MENUBTN_MEASURE", NULL, 0)) {   /* test only, then the real caption again */
            mbt_measure(lbl, NULL);
            ho_str(s, sc3lang_txt(es, &b->text));
            ho_v(lbl, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
            ho_str_free(s);
        }
        ho_v(lbl, 0x1f8, 0, 0, 0, 0, 0, 0);                  /* AutoSize */
        lw = (LONG)ho_v(lbl, 0x90, 0, 0, 0, 0, 0, 0); lh = (LONG)ho_v(lbl, 0x94, 0, 0, 0, 0, 0, 0);
        {   /* centred on its point, then kept inside the menu window (640 wide) whatever the language's width:
               "Flerspelarlage" (sv) ran 10 px past the right edge when only centred */
            LONG mw = ((LONG *)(menu + 0x80))[2] - ox, lx = b->x - ox + b->lx - lw / 2, l0 = lx;
            if (lx + lw > mw - MBT_LBL_MARGIN) lx = mw - MBT_LBL_MARGIN - lw;
            if (lx < MBT_LBL_MARGIN) lx = MBT_LBL_MARGIN;
            if (lx != l0) logf("MENUBTN> label 0x%08lX %ld px wide moved %ld px to stay inside the menu window", b->id + 0x10000, lw, lx - l0);
            ho_v(lbl, 0xcc, 2, (DWORD)lx, (DWORD)(b->y - oy + b->ly - lh / 2), 0, 0, 0);
            lw = lx + ox;   /* for the log: screen x */
        }
        if (!(ho_v(menu, 0x34, 1, (DWORD)lbl, 0, 0, 0, 0) & 0xff)) logf("MENUBTN> label 0x%08lX refused", b->id + 0x10000);
        ho_v(lbl, 0x08, 0, 0, 0, 0, 0, 0);
        logf("MENUBTN> button 0x%08lX at local (%ld,%ld) + label \"%s\" %ldx%ld at screen (%ld,%ld)", b->id, b->x - ox, b->y - oy,
             sc3lang_txt(es, &b->text), (LONG)ho_v(lbl, 0x90, 0, 0, 0, 0, 0, 0), lh, lw, b->y + b->ly - lh / 2);
    } else logf("MENUBTN> label for 0x%08lX not made (button stays)", b->id);
    return 1;
}

static int mbt_mp_ok(void) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    return g_mpui && m && GetProcAddress(m, "mp_ui_open") != NULL;
}

/* where the stock labels sit (log only: the layout reference) */
static void mbt_log_stock(BYTE *menu) {
    DWORD id;
    for (id = 0x712bf5be; id <= 0x712bf5c5; id++) {
        BYTE *bw = (BYTE *)ho_v(menu, 0x78, 1, id, 0, 0, 0, 0), *lw = (BYTE *)ho_v(menu, 0x78, 1, id + 0x10000, 0, 0, 0, 0);
        LONG *br = bw && !IsBadReadPtr(bw, 0x90) ? (LONG *)(bw + 0x80) : NULL, *lr = lw && !IsBadReadPtr(lw, 0x90) ? (LONG *)(lw + 0x80) : NULL;
        if (br) logf("MENUBTN> stock 0x%08lX btn [%ld %ld %ld %ld] label %s[%ld %ld %ld %ld]", id, br[0], br[1], br[2], br[3],
                     lr ? "" : "(none) ", lr ? lr[0] : 0, lr ? lr[1] : 0, lr ? lr[2] : 0, lr ? lr[3] : 0);
    }
}

static DWORD __fastcall mbt_init(void *self, void *edx) {
    DWORD r = ((MBT_FN0)g_mbt_init_orig)(self, edx);
    if ((r & 0xff) && g_mbt_stub && (void *)ho_v(g_mbt_stub, 0x2c, 0, 0, 0, 0, 0, 0) != self) {   /* stub of an earlier menu: drop our reference */
        BYTE *st = g_mbt_stub;
        g_mbt_stub = NULL;
        __try { ho_v(st, 0x08, 0, 0, 0, 0, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { }
        logf("MENUBTN> stub of an earlier menu released at the new menu Init");
    }
    if (!(r & 0xff) || !g_mbt) return r;
    __try {
        BYTE *menu = (BYTE *)self;
        LONG *mr = (LONG *)(menu + 0x80);
        int es = ho_spanish(), n = 0;
        if (!g_mbt_bg) g_mbt_bg = g_mb_orig ? g_mb_orig : rz_mb_stock_from_ixf();
        logf("MENUBTN> menu Init 0x%08lX:", (DWORD)menu);
        logf("MENUBTN> menu Init: window [%ld %ld %ld %ld], %s labels", mr[0], mr[1], mr[2], mr[3], es ? "Spanish" : "English");
        mbt_log_stock(menu);
        if (mbt_mp_ok()) n += mbt_add_one(menu, &g_mbt_btn[0], es);
        else logf("MENUBTN> no Multiplayer button: sc3mp.dll / mp_ui_open missing or MPUI off");
        n += mbt_add_one(menu, &g_mbt_btn[1], es);
        mbt_mask_add();
        logf("MENUBTN> %d button(s) added; menu 0x%08lX has %lu children", n, (DWORD)menu, ho_v(menu, 0x6c, 0, 0, 0, 0, 0, 0));
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> fault 0x%08lX after the menu Init", GetExceptionCode()); }
    return r;
}

/* ---- Styles stub: a small game window with the title, until stream stylesets' sc3_styles_open() is in this DLL */
static void mbt_inval(BYTE *w, int depth) {
    BYTE *head, *nd;
    int guard = 0;
    if (!w || depth > 8 || IsBadReadPtr(w, 0xa4)) return;
    ho_v(w, 0x150, 0, 0, 0, 0, 0, 0);                        /* InvalidateSelf */
    head = *(BYTE **)(w + 0x34);
    nd = (head && !IsBadReadPtr(head, 4)) ? *(BYTE **)head : NULL;
    while (nd && nd != head && guard++ < 400 && !IsBadReadPtr(nd, 0x0c)) {
        mbt_inval(*(BYTE **)(nd + 8), depth + 1);
        nd = *(BYTE **)nd;
    }
}

static void __cdecl mbt_stub_cmd(DWORD cmd, DWORD win, void *ctx) {
    (void)ctx;
    __try {
        if (cmd == 0x10 && win && ho_v((void *)win, 0xe8, 0, 0, 0, 0, 0, 0) == MBT_STUB_CLOSE && g_mbt_stub) {
            BYTE *mgr = *(BYTE **)(g_mbt_stub + 4), *menu = *(BYTE **)MBT_MAINMENU;
            ho_v(g_mbt_stub, 0xf4, 2, 1, 0, 0, 0, 0);          /* hide */
            if (mgr && !IsBadReadPtr(mgr, 4) && ho_v(mgr, 0x70, 0, 0, 0, 0, 0, 0)) ho_v(mgr, 0x78, 1, ho_v(mgr, 0x70, 0, 0, 0, 0, 0, 0), 0, 0, 0, 0);
            if (menu) mbt_inval(menu, 0);                    /* the menu repaints only what is marked (mpwinclose) */
            logf("MENUBTN> styles stub closed");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> fault 0x%08lX in the stub", GetExceptionCode()); }
}

static void mbt_stub_open(BYTE *menu, int es) {
    void *fac, *btn;
    BYTE s[0x20], *p;
    DWORD a, buf[2], ct[2], ba[4];
    HMODULE sui = GetModuleHandleA("SIMUI.DLL");
    LONG x = 250, y = 220, W = 300, H = 130;
    if (g_mbt_stub && (void *)ho_v(g_mbt_stub, 0x2c, 0, 0, 0, 0, 0, 0) != (void *)menu) {
        /* built in an earlier menu, which is gone (measured 2026-12-06: city -> menu -> city -> menu, with the switch off
           at the second Init, the Styles click re-showed that orphan and nothing appeared) */
        BYTE *st = g_mbt_stub;
        g_mbt_stub = NULL;
        ho_v(st, 0x08, 0, 0, 0, 0, 0, 0);
        logf("MENUBTN> stub of an earlier menu released at open");
    }
    if (g_mbt_stub) {                                        /* reopen */
        ho_v(g_mbt_stub, 0xf4, 2, 1, 1, 0, 0, 0);
        ho_v(g_mbt_stub, 0x50, 0, 0, 0, 0, 0, 0);            /* PullToFront */
        return;
    }
    if (!sui || IsBadReadPtr((void *)MBT_GENDLG, 4)) return;
    p = ((BYTE *(__cdecl *)(unsigned))MBT_OPNEW)(0xdc);
    if (!p) return;
    memset(p, 0, 0xdc);
    a = 0;
    rz_thiscall_ret(p, (void *)MBT_GENDLG, &a, 1);           /* cGZWinGenDlg(style 0) */
    if (*(DWORD *)p != MBT_GENDLG_VT) { logf("MENUBTN> stub vtable 0x%08lX: no stub", *(DWORD *)p); return; }
    ho_str(s, SC3TR(es, "menubtn.styles_title", "Estilos", "Styles"));
    ho_v(p, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
    ho_v(p + 0xa4, 0x54, 2, (DWORD)mbt_stub_cmd, 0, 0, 0, 0);   /* SetCommandCallback */
    ct[0] = 4; ct[1] = 0x10;                                 /* the window body tile, as sc3mp_ui.c body_bg */
    ba[0] = 0x82b9b75b; ba[1] = 0xe2b14588; ba[2] = 0; ba[3] = (DWORD)ct;
    buf[0] = buf[1] = 0;
    rz_thiscall_ret(buf, (void *)MBT_BUF_CTOR, ba, 4);
    if (!buf[1]) { ba[0] = 0xe2b14588; ba[1] = 0x82b9b75b; rz_thiscall_ret(buf, (void *)MBT_BUF_DTOR, NULL, 0); buf[0] = buf[1] = 0; rz_thiscall_ret(buf, (void *)MBT_BUF_CTOR, ba, 4); }
    if (buf[1]) { ho_v((void *)buf[1], 0x04, 0, 0, 0, 0, 0, 0); *(DWORD *)(p + 0xb4) = buf[1]; }
    rz_thiscall_ret(buf, (void *)MBT_BUF_DTOR, NULL, 0);
    ho_v(p, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + W), (DWORD)(y + H), 0);
    if (!(ho_v(menu, 0x34, 1, (DWORD)p, 0, 0, 0, 0) & 0xff)) { logf("MENUBTN> menu refused the stub"); return; }
    ho_v(p, 0x04, 0, 0, 0, 0, 0, 0);
    g_mbt_stub = p;
    fac = ((void *(__cdecl *)(void))((BYTE *)sui + 0x85065))();
    g_ho_lblcol = 0;
    ho_add_label(fac, p, 0x6d7b0c02, SC3TR(es, "menubtn.styles_title", "Estilos", "Styles"), 20, 14, 200);
    ho_add_label(fac, p, 0x6d7b0c03, SC3TR(es, "menubtn.styles_stub", "Disponible con el mod de estilos.",
                                       "Available with the styles mod."), 20, 44, W - 40);
    ho_str(s, SC3TR(es, "menubtn.close", "Cerrar", "Close"));
    btn = fac ? (void *)ho_v(fac, 0x2c, 5, MBT_STUB_CLOSE, (DWORD)s, 0, 0, 0) : NULL;   /* CreateButton */
    if (btn) {
        void *bw;
        ho_v(btn, 0x24, 2, 4, 1, 0, 0, 0);
        ho_v(btn, 0x24, 2, 0x20, 0, 0, 0, 0);
        bw = (void *)ho_v(btn, 0x1c, 0, 0, 0, 0, 0, 0);
        ho_v(bw, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
        ho_v(bw, 0xc8, 4, (DWORD)(W - 110), (DWORD)(H - 40), (DWORD)(W - 20), (DWORD)(H - 14), 0);
        ho_v(bw, 0xf4, 2, 2, 1, 0, 0, 0);
        if (!(ho_v(p, 0x34, 1, (DWORD)bw, 0, 0, 0, 0) & 0xff)) ho_v(bw, 0x28, 0, 0, 0, 0, 0, 0);
        ho_v(btn, 0x08, 0, 0, 0, 0, 0, 0);
    }
    ho_str_free(s);
    logf("MENUBTN> styles stub window opened");
}

static void mbt_styles(BYTE *menu) {
    int (__cdecl *op)(void) = (int (__cdecl *)(void))GetProcAddress(g_self, "sc3_styles_open");
    int (__cdecl *av)(void) = (int (__cdecl *)(void))GetProcAddress(g_self, "sc3_styles_available");
    if (op && (!av || av()) && op()) { logf("MENUBTN> sc3_styles_open() opened the Styles window"); return; }
    logf("MENUBTN> sc3_styles_open %s: stub window", op ? "returned 0" : "not in this build");
    mbt_stub_open(menu, ho_spanish());
}

static DWORD __fastcall mbt_cmd(void *self, void *edx, DWORD a, DWORD b) {
    if (a == 1 && (b == MBT_ID_MP || b == MBT_ID_STY)) {
        __try {
            void *bx = ((void *(__cdecl *)(void))MBT_SLBX)();
            if (bx) ho_v(bx, 0x14, 5, 1, 0xd, 0, 0, 0);       /* the stock click sound */
            if (b == MBT_ID_MP) { logf("MENUBTN> Multiplayer clicked"); mpui_open(); }
            else { logf("MENUBTN> Styles clicked"); mbt_styles((BYTE *)self); }
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> fault 0x%08lX in a click", GetExceptionCode()); }
        return 1;
    }
    return ((MBT_FN2)g_mbt_cmd_orig)(self, edx, a, b);
}

/* Test only (SC3RESIZE_MENUBTN_TEST=1): the stock game offers no way from a city back to the main menu that posted input
   reaches (cSC3CmdMainMenu, command 0xc124039a, is only made by cSC3CmdFactory::CreateCommand 0x00411523; no hotkey binds
   it). A thread timer on the game thread (set in DllMain, dispatched by the game's own message loop) watches
   <mods dir>\mbt_tomenu and, when it appears, deletes it and runs cSC3CmdMainMenu::Execute 0x004119bc
   (SL::SC3()->vt+0x70()->DoMainMenu vt+0x24; `this` is not read). Never set for players. */
#define MBT_CMD_MAINMENU 0x004119bcu
static void CALLBACK mbt_test_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    char p[MAX_PATH];
    static const BYTE k_exec[] = { 0xe8, 0x60, 0x29, 0x07, 0x00, 0x8b, 0x10, 0x8b, 0xc8, 0xff, 0x52, 0x70 };
    (void)h; (void)m; (void)id; (void)t;
    rz_mb_path(p, sizeof(p), "mbt_tomenu");
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileA(p);
    if (memcmp((void *)MBT_CMD_MAINMENU, k_exec, sizeof(k_exec))) { logf("MENUBTN> TEST: cSC3CmdMainMenu::Execute differs, not called"); return; }
    logf("MENUBTN> TEST: back to the main menu (cSC3CmdMainMenu::Execute)");
    __try { ((DWORD (__fastcall *)(void *, void *))MBT_CMD_MAINMENU)(NULL, NULL); }
    __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> TEST: fault 0x%08lX", GetExceptionCode()); }
}

static void mbt_install(void) {
    DWORD *si = (DWORD *)(MBT_VT_MENU + 0x24), *sc = (DWORD *)(MBT_VT_MENU + 0x1e0), old;
    static const BYTE k_btn[] = { 0xb8, 0x82, 0x55, 0x4c, 0x00, 0xe8 }, k_lbl[] = { 0xb8, 0x9e, 0x55, 0x4c, 0x00, 0xe8 };
    if (!g_mbt) { logf("MENUBTN> off (SC3RESIZE_MENUBTN=0 or [interface] menu_buttons=0): stock main menu"); return; }
    if (IsBadReadPtr(si, 4) || IsBadReadPtr(sc, 4) || *si != MBT_INIT_STOCK || *sc != MBT_CMD_STOCK ||
        IsBadReadPtr((void *)MBT_MKBTN, 6) || memcmp((void *)MBT_MKBTN, k_btn, 6) || memcmp((void *)MBT_MKLBL, k_lbl, 6)) {
        logf("MENUBTN> cSC3MainMenu vt+0x24 / +0x1e0 = %08lX / %08lX or the helpers differ: off", IsBadReadPtr(si, 4) ? 0 : *si,
             IsBadReadPtr(sc, 4) ? 0 : *sc);
        return;
    }
    if (!VirtualProtect(si, 0x1c0, PAGE_EXECUTE_READWRITE, &old)) return;
    g_mbt_init_orig = (void *)*si;
    g_mbt_cmd_orig = (void *)*sc;
    InterlockedExchange((LONG volatile *)si, (LONG)(DWORD)mbt_init);
    InterlockedExchange((LONG volatile *)sc, (LONG)(DWORD)mbt_cmd);
    {   char v[8];
        if (GetEnvironmentVariableA("SC3RESIZE_MENUBTN_TEST", v, sizeof(v)) && v[0] == '1' && SetTimer(NULL, 0, 500, mbt_test_timer))
            logf("MENUBTN> TEST: back-to-menu trigger file mbt_tomenu armed");
    }
    g_mbt_on = 1;   /* no restore (task onramp: a restore can land mid-write in another mod on the same page) */
    logf("MENUBTN> on: cSC3MainMenu Init (vt+0x24) and GZOnCommand (vt+0x1e0) wrapped; sheets at (%ld,%ld) and (%ld,%ld)",
         g_mbt_btn[0].x, g_mbt_btn[0].y, g_mbt_btn[1].x, g_mbt_btn[1].y);
}

/* ---- live switch (mods page). Off at the menu hides our buttons and labels at once; on shows them (or adds them when the
   menu was built without them). Without the hooks in this run (switched off at start) it is saved for the next start. */
static int g_mbt_page0;
static void mbt_show(BYTE *menu, int on) {
    int k;
    for (k = 0; k < 2; k++) {
        void *b = (void *)ho_v(menu, 0x78, 1, g_mbt_btn[k].id, 0, 0, 0, 0);
        void *l = (void *)ho_v(menu, 0x78, 1, g_mbt_btn[k].id + 0x10000, 0, 0, 0, 0);
        if (b) ho_v(b, 0xf4, 2, 1, on ? 1 : 0, 0, 0, 0);
        if (l) ho_v(l, 0xf4, 2, 1, on ? 1 : 0, 0, 0, 0);
    }
    mbt_inval(menu, 0);
}

static void mbt_set(int on) {
    char p[MAX_PATH];
    BYTE *menu = IsBadReadPtr((void *)MBT_MAINMENU, 4) ? NULL : *(BYTE **)MBT_MAINMENU;
    ho_ini_path(p, sizeof(p));
    WritePrivateProfileStringA("interface", "menu_buttons", on ? "1" : "0", p);
    g_mbt = on;
    if (!g_mbt_on) { logf("MENUBTN> saved menu_buttons=%d for the next start (hooks not in this run)", on); return; }
    if (!menu || IsBadReadPtr(menu, 0xa4)) { logf("MENUBTN> saved menu_buttons=%d (menu not up)", on); return; }
    __try {
        if (on && !ho_v(menu, 0x78, 1, MBT_ID_STY, 0, 0, 0, 0)) {
            int es = ho_spanish();
            if (!g_mbt_bg) g_mbt_bg = g_mb_orig ? g_mb_orig : rz_mb_stock_from_ixf();
            if (mbt_mp_ok()) mbt_add_one(menu, &g_mbt_btn[0], es);
            mbt_add_one(menu, &g_mbt_btn[1], es);
            mbt_mask_add();
            mbt_inval(menu, 0);
        } else mbt_show(menu, on);
        logf("MENUBTN> menu buttons %s from the mods page; menu 0x%08lX has %lu children", on ? "on" : "off", (DWORD)menu,
             ho_v(menu, 0x6c, 0, 0, 0, 0, 0, 0));
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("MENUBTN> fault 0x%08lX switching from the mods page", GetExceptionCode()); }
}

static int mbt_page_build(void *fac, void *win, int es, DWORD col, DWORD id, int x, int y, int w) {
    g_mbt_page0 = g_mbt;
    return mp_checkbox(fac, win, id, SC3TR(es, "menubtn.page_box", "Botones Multijugador y Estilos en el men\xfa",
                                           "Multiplayer and Styles buttons on the menu"), g_mbt, x, y, w, col);
}

static int mbt_page_close(void *win, DWORD id) {
    int v = pp_read_box(win, id);
    if (v < 0 || v == g_mbt_page0) return 0;
    mbt_set(v);
    return 1;
}
