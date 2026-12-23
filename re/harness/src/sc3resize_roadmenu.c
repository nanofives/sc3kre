/* ======================================================================================================== ROADMENU
 * (stream roadmenu, round 2026-12-06, owner: "add dropdown to select multiple roads, create avenues or 3 wide avenues").
 * #included by sc3resize.c after ROTPLACE. Evidence: re/sessions/STATUS_roadmenu.md, verify/roadmenu/RESULTS.md.
 *
 * What it does: the Road tool gets a width pick, Road / Avenue (2 rows) / Boulevard (3 rows). With Avenue or Boulevard
 * one drag lays the 2 or 3 parallel rows, each one exactly the drag the player would have made by hand one cell over,
 * so sc3netmod turns them into its avenue / boulevard like hand-drawn parallel roads.
 *
 * The stock drag [CONFIRMED @ SIMNTWRK, re/analysis/ROADOVER.md 1]:
 *  - the road tool (vtable 0x1002bef8) owns a path object at tool+0x114 (ctor 0x10010be8, vtable 0x1002c3e8). Mouse move
 *    and mouse up (cSLCityViewLineSelectionHandler 0x10025c93 / 0x10025b3c) call tool vt+0x54 0x1000e845, which calls the
 *    path's compute vt+0xc 0x1000488d(start*, end*, &out iface, bounds*) (ret 0x10). The compute clears the drag
 *    highlighter (path+0x50 = city view vt+0x8c, vt+0x40), walks the cells from start to end, tests each one
 *    (0x10010731: slope 0x100108da, water path+0x54 vt+0x54, occupant through the drag predicate path+0x40 vt+0xc),
 *    pushes it into the point vector path+8..+0xc (12-byte {x<<8, z<<8, y}) and paints it 0x23 (valid) or 0x24 (red)
 *    with highlighter vt+0x2c(point*, code) (0x100047dd). It returns 1 when at least one cell is 0x23, else the tool
 *    sets +0x38 and Apply posts refusal 0x1e. Funds short of 0x23 cells x path+0x94: every cell 0x24.
 *  - then the cost: tool vt+0x50 0x1000e6f9 -> network manager vt+0x78(path iface = path+4, &cost) sums the path vector,
 *    CheckBudget 0x100259b8 sets +0x39 (the cost label and the "no funds" refusal).
 *  - Apply vt+0x48 0x1000e72a -> network manager vt+0x94 0x100146aa (road, ret 0x10) -> vt+0xec(iface, 1, ...) reads the
 *    vector through the iface (vt+0x14 rewind, vt+0xc read 0x500 points, 0x10020ed0: begin path+8, end path+0xc,
 *    cursor path+0x14) -> vt+0xf0 0x10014a23 builds the points the highlighter marks 0x23 (one commit per call).
 *
 * The block (two SIMNTWRK vtable slots, chained: the slot value found at install is what it calls):
 *  1. path vtable 0x1002c3e8 slot +0xc, ONLY for a road tool's path (its drag predicate path+0x40 has the road predicate
 *     vtable 0x1002c590): with Avenue / Boulevard picked, the stock compute runs once per extra row (start and end
 *     shifted one cell sideways, its own out iface released), the cells and codes of that row are kept, then the stock
 *     compute runs for the dragged row (the caller's out and bounds), and the kept rows are appended to the vector and
 *     painted with their own codes. A row off the map, or any 0x24 cell in any row, paints every cell 0x24 and returns 0
 *     (the stock refusal), with the reason kept for the cost label. Funds are tested again over all rows like the stock
 *     tail. The highlighter is pushed (vt+0x58) over the union of the rows and the path's previous rect (path+0x78) is
 *     set to that union, so the next move clears every old row.
 *  2. network manager vtable 0x1002c7bc slot +0x94 (road build): when the path is the one laid out above (same object,
 *     same point count), the stock +0x94 runs once per row with the vector narrowed to that row and the row's codes put
 *     back in the highlighter first. Each row is one vt+0xf0 commit: one hand drag (bridge / tunnel question per row,
 *     ROADOVER and sc3netmod unchanged), all inside one tool Apply (sc3undo: one undo step). In a multiplayer session
 *     the rows are ONE record (stream mpforce: sc3mp_net_group around the row loop, class netrows in sc3mp_cmd.c): one
 *     session undo entry, the forced rows planned together at apply, the recording PC's force mode carried.
 *
 * Side rule (round 4, owner "always centred"): the extra rows are offset across the drag's major axis (x-major when
 * |dx| >= |dz|, so an exact 45 degree drag takes the z offset). Boulevard = the dragged row in the middle, one row each
 * side. Avenue (2 rows, no middle row) = the dragged row + the row on the side of the press point within its cell:
 * the band's middle line is the cell edge nearest to where the player pressed (rdm_side). Fixed for the whole drag
 * (the press point does not move) and the same in all four view rotations (a world position). Round 1's screen-right
 * rule stays behind SC3RESIZE_ROADMENU_SIDE=0.
 *
 * TAB (round 4, owner "TAB when road is selected to switch between modes"): while the city view's current tool is the
 * Road tool, TAB (no Ctrl / Alt, no text field focused) steps Road -> Avenue -> Boulevard -> Road, Shift+TAB back
 * (rdm_key, rz_wndproc after ROTPLACE's rp_key). ROTPLACE takes TAB only for a building tool and this block only for
 * the Road tool (SIMNTWRK vtable 0x1002bef8), so one press can never reach both; any other tool or a text field gets
 * TAB as before. The panel's radio row follows the key (rdm_tick), and the cost label line names the width with
 * "(TAB)". SC3RESIZE_ROADMENU_TAB=0: no key.
 *
 * Switches: sc3resize.ini [roads] widthmenu=0 or SC3RESIZE_ROADMENU=0: nothing installed (stock road tool).
 * SC3RESIZE_ROADMENU_MODE=0|1|2 starts in Road / Avenue / Boulevard (tests). SC3RESIZE_ROADMENU_LOG=1: one line per
 * compute. The pick lives for the session (default Road). */
/* TOOLPANEL (round 2026-12-09, sc3resize_toolpanel.c, #included after this file): kinds 3 (a plopped building) and 4 (the
   airport / seaport zone tool) of this panel. Kinds 1 / 2 (Road / Rail) are untouched by it. */
static int  tbp_on(void);
static int  tbp_kind(BYTE *t, int *changed);
static int  tbp_build(void *fac, BYTE *p, DWORD txt);
static void tbp_layout(int kind, int emb, int w, int h);
static int  tbp_cmd(DWORD id);
static void tbp_tick(BYTE *t);
static int  tbp_width(int emb);
static int  tbp_height_f(void);
static void tbp_ini(void);
static void tbp_after_build(void);
static void tbp_plan(int kind, int emb, int w, int h);
static void tbp_bevels(void *R);
#define RDM_NLAY 16                      /* layouts: (kind - 1) * 4 + why * 2 + floating, kinds 1..4 */
static int g_rdm_fw = 236;               /* the floating window's width (RDM_W, wider for a toolpanel kind that needs it) */
static int   g_rdm = 1, g_rdm_log, g_rdm_tab = 1;   /* g_rdm_tab: round 4 TAB key */
static volatile LONG g_rdm_mode;             /* 0 road, 1 avenue (2 rows), 2 boulevard (3 rows) */
static BYTE *g_rdm_nt;                       /* SIMNTWRK base */
static DWORD g_rdm_cmp_orig, g_rdm_b94_orig, g_rdm_ask_orig;
/* ONEASK (round 2): while rdm_build94 builds the rows of one drag, the manager's question slot vt+0x140 (FUN_10006018,
   thiscall (msg, cost) ret 8: bridge 0x28b, tunnel 0x253, refusal notice 0x285, stock and the forcebridge / forcetunnel
   blocks) is answered once: the first question of each message id is asked with its price times the number of rows
   still to build, and the same answer is given to that id for the rest of the drag without a dialog. */
static volatile LONG g_rdm_inb;           /* rows of the drag being built, 0 = not in a multi-row build */
static int   g_rdm_ask_n;
static DWORD g_rdm_ask_msg[4], g_rdm_ask_ans[4];
static int   g_rdm_ask_rows_left;
/* BPTOTAL (stream bptotal 12-09 part 3): sc3netmod's bridge question for a multi-row drag already holds the whole drag's
   price (every row's bridge + drag cost), so rdm_ask must not multiply it by the rows (sc3resize_rdm_ask_whole). */
static volatile LONG g_rdm_ask_whole;
__declspec(dllexport) void __cdecl sc3resize_rdm_ask_whole(int on) { InterlockedExchange(&g_rdm_ask_whole, on ? 1 : 0); }
/* round 2026-12-09 (roadpanel2), defined with the panel below */
static DWORD g_rdm_f0_orig;
static int   g_rdm_dockon = 1, g_rdm_untick = 1;   /* SC3RESIZE_ROADPANEL_DOCK / _UNTICK */
static int   g_rdm_embed = 1;                      /* SC3RESIZE_ROADPANEL_EMBED=0: round 2026-12-09 docked window (roadpanel3) */
static DWORD __fastcall rdm_drag_f0(BYTE *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5, DWORD pts, DWORD cnt, DWORD a8);
static int   rdm_tab_reopen(BYTE *t);
static BYTE *g_rdm_path;                     /* path of the last multi-row layout (NULL = none) */
static int   g_rdm_nrows, g_rdm_total;
static int   g_rdm_rb[4], g_rdm_re[4];       /* point ranges per row in the vector (row 0 = dragged) */
static char  g_rdm_why[200];                 /* refusal reason of the last layout, "" = none */
static int   g_rdm_refused;
static LONG  g_rdm_ncells;                   /* 0x23 cells of the last layout */

#define RDM_MAXP 4096                        /* points per row we keep (the stock path stops at 0x200) */
typedef struct { LONG p[3]; DWORD code; } rdm_pt;
static rdm_pt g_rdm_keep[3][RDM_MAXP];
static int    g_rdm_nkeep[3];

static const char *rdm_mode_name(int es, int m) {
    if (m == 1) return SC3TR(es, "resize.roadmenu_avenue", "Avenida", "Avenue");
    if (m == 2) return SC3TR(es, "resize.roadmenu_boulevard", "Bulevar (3 filas)", "Boulevard (3 wide)");
    return SC3TR(es, "resize.roadmenu_road", "Calle", "Road");
}

/* the road tool's path: its drag predicate (path+0x40) is the road predicate (vtable SIMNTWRK 0x1002c590; the slot +0xc
   inside may be wrapped by ROADOVER / sc3netmod CROSS, the vtable pointer stays) */
static int rdm_is_road_path(BYTE *path) {
    BYTE *pred;
    if (!path || IsBadReadPtr(path, 0x98) || *(DWORD *)path != (DWORD)g_rdm_nt + 0x2c3e8) return 0;
    pred = *(BYTE **)(path + 0x40);
    return pred && !IsBadReadPtr(pred, 4) && *(DWORD *)pred == (DWORD)g_rdm_nt + 0x2c590;
}

static DWORD rdm_code(BYTE *hl, const LONG *p) {
    DWORD k = 0;
    ho_v(hl, 0x30, 2, (DWORD)p, (DWORD)&k, 0, 0, 0);
    return k;
}

/* the side offset for a drag from s to e (world units, cells << 8), see the header.
   Round 4 (owner "always centred"): Avenue = the two rows whose shared edge is the cell edge nearest the press point
   across the drag. The handler snaps its start to the cell (+0x40 low byte 0, measured: every press read 0x00), so the
   press point inside the cell is measured at the mouse-down itself (rdm_down / rdm_probe below): the view's own pick
   (handler +0xc vt+0x8c, SIMSPR sc3_cityviewiso_perform_pick 0x1001d698: whole cells) is asked a few pixels out along
   the four screen diagonals, each of which crosses one edge of the cell's diamond; of two opposite edges the one
   reached in fewer pixels is the nearer. That uses no projection numbers, so zoom, rotation and terrain height do not
   enter, and it is fixed for the whole drag (the press does not move). The cursor's own cell is always one of the two
   rows. A press not measured (another tool's start, a probe that found no edge): +z / +x. SC3RESIZE_ROADMENU_SIDE=0:
   the round 1 rule (screen-right). */
static int  g_rdm_centre = 1;
static LONG g_rdm_pcx = -1, g_rdm_pcz = -1;   /* press cell of the last measured mouse-down */
static int  g_rdm_psx, g_rdm_psz;             /* its nearer edge across x / across z: +1, -1, 0 = unknown */
static void rdm_side(const LONG *st, const LONG *en, LONG *ox, LONG *oz) {
    LONG sx = st[0] >> 8, sz = st[1] >> 8, dx = (en[0] >> 8) - sx, dz = (en[1] >> 8) - sz;
    LONG ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
    if (g_rdm_centre) {
        int known = sx == g_rdm_pcx && sz == g_rdm_pcz;
        if (ax >= az) { *ox = 0; *oz = known && g_rdm_psz ? g_rdm_psz : 1; }
        else          { *ox = known && g_rdm_psx ? g_rdm_psx : 1; *oz = 0; }
        return;
    }
    /* measured 2026-12-06 at rotation 0 (Roadless Paradise, drag (46,24)->(56,24) drawn down-left on screen): row +z drew
       below-right of it = the drag's LEFT, so the right is -z. The views are rotations (no mirror), so this holds in all four. */
    if (ax >= az) { *ox = 0; *oz = dx >= 0 ? -1 : 1; }
    else          { *ox = dz > 0 ? 1 : -1; *oz = 0; }
}

/* the view's pick at window point (x, y) -> cell, 0 = no cell there */
static int rdm_pick(BYTE *t, LONG x, LONG y, LONG *cx, LONG *cz) {
    void *v = *(void **)(t + 0xc);
    LONG pt[3];
    DWORD a[4];
    if (!v || IsBadReadPtr(v, 4)) return 0;
    pt[0] = pt[1] = pt[2] = 0x7fffffff;
    a[0] = (DWORD)x; a[1] = (DWORD)y; a[2] = (DWORD)pt; a[3] = 0;
    if (!(rz_thiscall_ret(v, (void *)(*(DWORD **)v)[0x8c / 4], a, 4) & 0xff)) return 0;
    *cx = pt[0] >> 8; *cz = pt[1] >> 8;
    return 1;
}

static void rdm_probe(BYTE *t, LONG x, LONG y) {
    static const int dir[4][2] = { { 2, 1 }, { -2, -1 }, { 2, -1 }, { -2, 1 } };
    LONG cx, cz, kx[2], kz[2];   /* pixels to the -1 / +1 edge across x and across z, 0 = not found */
    int d, k;
    g_rdm_pcx = g_rdm_pcz = -1; g_rdm_psx = g_rdm_psz = 0;
    if (!rdm_pick(t, x, y, &cx, &cz)) return;
    kx[0] = kx[1] = kz[0] = kz[1] = 0;
    for (d = 0; d < 4; d++)
        for (k = 1; k <= 160; k++) {   /* 160 px: half a cell at zoom 5 is 128 px across */
            LONG nx, nz;
            if (!rdm_pick(t, x + dir[d][0] * k, y + dir[d][1] * k / 2, &nx, &nz)) break;
            if (nx == cx && nz == cz) continue;
            if (nz == cz && (nx == cx + 1 || nx == cx - 1)) { LONG *q = &kx[nx > cx]; if (!*q || k < *q) *q = k; }
            else if (nx == cx && (nz == cz + 1 || nz == cz - 1)) { LONG *q = &kz[nz > cz]; if (!*q || k < *q) *q = k; }
            else if ((nx == cx + 1 || nx == cx - 1) && (nz == cz + 1 || nz == cz - 1)) {   /* through a corner: both edges */
                LONG *q = &kx[nx > cx], *w = &kz[nz > cz];
                if (!*q || k < *q) *q = k;
                if (!*w || k < *w) *w = k;
            }
            break;
        }
    g_rdm_pcx = cx; g_rdm_pcz = cz;
    if (kx[0] && kx[1]) g_rdm_psx = kx[1] <= kx[0] ? 1 : -1;
    if (kz[0] && kz[1]) g_rdm_psz = kz[1] <= kz[0] ? 1 : -1;
    if (g_rdm_log)
        logf("ROADMENU> press (%ld,%ld) cell (%ld,%ld): px to edge -x %ld +x %ld -z %ld +z %ld -> nearer x %+d z %+d",
             x, y, cx, cz, kx[0], kx[1], kz[0], kz[1], g_rdm_psx, g_rdm_psz);
}

/* road tool vtable 0x1002bef8 slot +0x20 CVOnMouseDownL (stock 0x10025aa9): the stock press, then the probe */
static DWORD g_rdm_down_orig;
static DWORD __fastcall rdm_down(BYTE *t, void *edx, LONG x, LONG y, DWORD fl) {
    DWORD a[3], r;
    (void)edx;
    a[0] = (DWORD)x; a[1] = (DWORD)y; a[2] = fl;
    r = rz_thiscall_ret(t, (void *)g_rdm_down_orig, a, 3);
    if (g_rdm && g_rdm_centre && g_rdm_mode == 1)
        __try { rdm_probe(t, x, y); } __except (EXCEPTION_EXECUTE_HANDLER) { g_rdm_pcx = -1; }
    return r;
}

/* why stock refused cell (x, z) of a row: the parts of 0x10010731, in its order */
static void rdm_reason(BYTE *path, int row, LONG x, LONG z, int es) {
    char what[80];
    LONG pt[3];
    pt[0] = x << 8; pt[1] = z << 8; pt[2] = 0;
    lstrcpyA(what, SC3TR(es, "resize.roadmenu_why_rule", "regla de la calle", "road rule"));
    __try {
        DWORD pa[1];
        pa[0] = (DWORD)pt;
        if (!path[0x65] && !(rz_thiscall_ret(path, g_rdm_nt + 0x108da, pa, 1) & 0xff))   /* slope */
            lstrcpyA(what, SC3TR(es, "resize.roadmenu_why_slope", "pendiente", "slope"));
        else if (*(DWORD *)(path + 0x60) && (ho_v(*(void **)(path + 0x54), 0x54, 2, (DWORD)x, (DWORD)z, 0, 0, 0) & 0xff))
            lstrcpyA(what, SC3TR(es, "resize.roadmenu_why_water", "agua", "water"));
        else {
            DWORD a[2]; a[0] = (DWORD)x; a[1] = (DWORD)z;
            if (!(rz_thiscall_ret(path, g_rdm_nt + 0x10731, a, 2) & 0xff))
                lstrcpyA(what, SC3TR(es, "resize.roadmenu_why_block", "algo construido en el camino", "something built in the way"));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    wsprintfA(g_rdm_why, SC3TR(es, "resize.roadmenu_refused", "No se puede: fila %d, celda %ld,%ld (%s)",
                               "Cannot build: row %d, cell %ld,%ld (%s)"), row, x, z, what);
}

/* WPREVIEW (stream wpreview, round 2026-12-09 part 3; pendtests finding 7: "the Avenue / Boulevard preview over water is
 * red until the mouse-up even when the commit will bridge it; an end on the water edge or a slope is refused with
 * 'agua' / 'regla de la calle'"). Measured (verify/wpreview/RESULTS.md): the preview and the commit already use one rule.
 * Each row is the stock compute FUN_1000488d (lifted by sc3netmod FBWATER in Force bridge mode), the band is refused
 * when any row holds a 0x24 cell, and the commit then builds nothing (tool +0x38, refusal 0x1e); a valid band builds.
 * The red seen mid-drag is the drag END over water or fewer than 4 land cells past it (stock rule a of FBWATER's
 * header), or a side row that starts / ends on water where the shore runs at an angle. What misled was the reason:
 * rdm_reason names the terrain of the FIRST red cell, so a water cell refused by the 4-land-cells rule read "agua" and a
 * dry cell after a sideways-sloped first cell (rule b: the slope test sets the step direction, later cells are pushed
 * refused) read "regla de la calle"; a single road showed no reason at all.
 * This block states the rule that refused the row, from the row's own point vector right after its compute:
 *   - the row crosses water: it starts / ends on water (a bridge needs land at both ends); an occupant on the line;
 *     Force bridge on: fewer than 9 cells, not one straight line, funds short (sc3netmod sc3_force_bridge_water_why,
 *     FBWATER's own test, read-only); otherwise the stock bank rule: fewer than 4 land cells before / after the water,
 *     or a bank cell sloped across the drag, plus "Force bridge builds it" when FBWATER's test would lift that row;
 *   - no water: the first cell, up to the first red one, sloped across the drag.
 * Anything else keeps rdm_reason. A single road (Road width) gets the same reason on its cost label line when part of
 * the drag is red: "the red cells are not built: ...". Codes and painting are untouched (preview = commit already).
 * Multiplayer: the label is local; in a session Force bridge is greyed and the hint is not given (the export says -2).
 * Off: SC3RESIZE_WPREVIEW=0 (rdm_reason only, no single-road line). */
static int   g_wpv = 1;
static char  g_wpv_why1[200];      /* Road width: the reason of the last compute with a red cell, "" = none */
static BYTE *g_wpv_path1;          /* its path */
typedef int (__cdecl *WPV_WHY)(void *, const LONG *, const LONG *, LONG *, LONG *);
typedef int (__cdecl *WPV_GET)(void);
/* sc3netmod FBWATER codes (sc3netmod_forcebridge.c, FBW_*) */
#define WPV_LIFT 1
#define WPV_BENT 3
#define WPV_SHORT 4
#define WPV_OCC 7
#define WPV_FUNDS 8

static int wpv_water(BYTE *dirt, LONG x, LONG z) {
    return (ho_v(dirt, 0xd0, 2, (DWORD)x, (DWORD)z, 0, 0, 0) & 0xff) && (ho_v(dirt, 0x54, 2, (DWORD)x, (DWORD)z, 0, 0, 0) & 0xff);
}
static int wpv_alt(BYTE *dirt, LONG x, LONG z) {   /* vertex altitude, terrain vt+0x4c(x, z, &byte) */
    BYTE b = 0;
    ho_v(dirt, 0x4c, 3, (DWORD)x, (DWORD)z, (DWORD)&b, 0, 0);
    return b;
}
/* a cell whose fall line is not along the drag: along x, a vertex pair across the row (z, z+1) differs */
static int wpv_side_slope(BYTE *dirt, LONG x, LONG z, int alongx) {
    int a = wpv_alt(dirt, x, z), b = wpv_alt(dirt, x + 1, z), c = wpv_alt(dirt, x, z + 1), d = wpv_alt(dirt, x + 1, z + 1);
    return alongx ? (a != c || b != d) : (a != b || c != d);
}

/* the first dry cell of the vector the stock cell test 0x10010731 refuses (an occupant the drag may not cross), -1 none */
static int wpv_blocked(BYTE *path, BYTE *dirt, BYTE *pb, int n, LONG *bx, LONG *bz) {
    int i;
    for (i = 0; i < n; i++) {
        LONG *p = (LONG *)(pb + 12 * i);
        DWORD a[2];
        a[0] = (DWORD)(p[0] >> 8); a[1] = (DWORD)(p[1] >> 8);
        if (wpv_water(dirt, p[0] >> 8, p[1] >> 8)) continue;
        if (!(rz_thiscall_ret(path, g_rdm_nt + 0x10731, a, 2) & 0xff)) { *bx = p[0] >> 8; *bz = p[1] >> 8; return i; }
    }
    return -1;
}

/* the reason row `row` (of nrows) is red; the path vector holds that row's points s -> e. 1 = written to out */
static int wpv_reason(BYTE *path, int row, int nrows, const LONG *s, const LONG *e, int es, char *out, int cap) {
    BYTE *hl = *(BYTE **)(path + 0x50), *dirt = *(BYTE **)(path + 0x54), *pb = *(BYTE **)(path + 8), *pe = *(BYTE **)(path + 0xc);
    int n, i, fr = -1, nw = 0, fw = -1, lw = -1, ok = 0, ss = -1, alongx, mode = 0, why = -1;
    LONG cx = -1, cz = -1, wx = 0, wz = 0;
    char what[180];
    const char *hint = "";
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    if (!g_wpv || !hl || !dirt || !pb || pe <= pb) return 0;
    n = (int)((pe - pb) / 12);
    {   LONG dx = (e[0] >> 8) - (s[0] >> 8), dz = (e[1] >> 8) - (s[1] >> 8);
        alongx = (dx < 0 ? -dx : dx) >= (dz < 0 ? -dz : dz); }
    for (i = 0; i < n; i++) {
        LONG *p = (LONG *)(pb + 12 * i), x = p[0] >> 8, z = p[1] >> 8;
        if (rdm_code(hl, p) != 0x23) { if (fr < 0) fr = i; } else ok++;
        if (wpv_water(dirt, x, z)) { nw++; if (fw < 0) fw = i; lw = i; }
    }
    if (fr < 0) return 0;
    if (nm) {
        WPV_GET g = (WPV_GET)GetProcAddress(nm, "sc3_force_span_get");
        WPV_WHY w = (WPV_WHY)GetProcAddress(nm, "sc3_force_bridge_water_why");
        mode = g ? g() : 0;
        why = w ? w(path, s, e, &cx, &cz) : -1;
    }
    what[0] = 0;
    if (nw) {
        if (fw == 0 || lw == n - 1) {
            LONG *p = (LONG *)(pb + 12 * (fw == 0 ? 0 : n - 1));
            wx = p[0] >> 8; wz = p[1] >> 8;
            wsprintfA(what, fw == 0 ? SC3TR(es, "resize.wpreview_start_water", "empieza en el agua (celda %ld,%ld): un puente necesita tierra en los dos extremos",
                                            "starts on water (cell %ld,%ld): a bridge needs land at both ends")
                                    : SC3TR(es, "resize.wpreview_end_water", "termina en el agua (celda %ld,%ld): un puente necesita tierra en los dos extremos",
                                            "ends on water (cell %ld,%ld): a bridge needs land at both ends"), wx, wz);
        } else if (why == WPV_OCC && cx >= 0) {
            wsprintfA(what, SC3TR(es, "resize.wpreview_occupant", "algo construido en la celda %ld,%ld", "something built on cell %ld,%ld"), cx, cz);
        } else if (mode == 2 && why == WPV_SHORT) {
            lstrcpyA(what, SC3TR(es, "resize.wpreview_short", "Forzar puente necesita un arrastre de al menos 9 celdas", "Force bridge needs a drag of at least 9 cells"));
        } else if (mode == 2 && why == WPV_BENT) {
            lstrcpyA(what, SC3TR(es, "resize.wpreview_bent", "Forzar puente cruza solo en l\xednea recta", "Force bridge only crosses in a straight line"));
        } else if (mode == 2 && why == WPV_FUNDS) {
            lstrcpyA(what, SC3TR(es, "resize.wpreview_funds", "no alcanza el dinero", "not enough money"));
        } else {
            int before = fw, after = n - 1 - lw;
            for (i = 0; i < n && ss < 0; i++) {
                LONG *p = (LONG *)(pb + 12 * i), x = p[0] >> 8, z = p[1] >> 8;
                if (!wpv_water(dirt, x, z) && wpv_side_slope(dirt, x, z, alongx)) { ss = i; wx = x; wz = z; }
            }
            if (before < 4 || after < 4)
                wsprintfA(what, SC3TR(es, "resize.wpreview_banks", "un puente necesita 4 celdas de tierra antes y despu\xe9s del agua (hay %d y %d)",
                                      "a bridge needs 4 land cells before and after the water (%d and %d here)"), before, after);
            else if (ss >= 0)
                wsprintfA(what, SC3TR(es, "resize.wpreview_bank_slope", "la celda %ld,%ld tiene pendiente de costado",
                                      "cell %ld,%ld slopes across the drag"), wx, wz);
            else if (wpv_blocked(path, dirt, pb, n, &wx, &wz) >= 0)
                wsprintfA(what, SC3TR(es, "resize.wpreview_occupant", "algo construido en la celda %ld,%ld", "something built on cell %ld,%ld"), wx, wz);
            else return 0;
            if (mode != 2 && why == WPV_LIFT)
                hint = SC3TR(es, "resize.wpreview_hint_force", " (se puede con Forzar puente)", " (Force bridge can build it)");
        }
    } else {
        for (i = 0; i <= fr && i < n && ss < 0; i++) {
            LONG *p = (LONG *)(pb + 12 * i), x = p[0] >> 8, z = p[1] >> 8;
            if (wpv_side_slope(dirt, x, z, alongx)) { ss = i; wx = x; wz = z; }
        }
        if (ss < 0) {
            if (wpv_blocked(path, dirt, pb, n, &wx, &wz) < 0) return 0;
            wsprintfA(what, SC3TR(es, "resize.wpreview_occupant", "algo construido en la celda %ld,%ld", "something built on cell %ld,%ld"), wx, wz);
        } else wsprintfA(what, SC3TR(es, "resize.wpreview_side_slope", "pendiente de costado en la celda %ld,%ld: la calle tiene que ir a lo largo de la pendiente",
                              "slope across the drag at cell %ld,%ld: the road has to run along the slope"), wx, wz);
    }
    if (nrows > 1)
        _snprintf(out, cap, SC3TR(es, "resize.wpreview_row", "No se puede: fila %d: %s%s", "Cannot build: row %d: %s%s"), row, what, hint);
    else if (ok)
        _snprintf(out, cap, SC3TR(es, "resize.wpreview_part", "Las celdas rojas no se construyen: %s%s", "The red cells are not built: %s%s"), what, hint);
    else
        _snprintf(out, cap, SC3TR(es, "resize.wpreview_none", "No se puede: %s%s", "Cannot build: %s%s"), what, hint);
    out[cap - 1] = 0;
    return 1;
}

/* the reason of a red row: WPREVIEW first, else rdm_reason (cell x, z = the row's first red cell) */
static void rdm_why(BYTE *path, int row, int nrows, const LONG *s, const LONG *e, LONG x, LONG z, int es) {
    int done = 0;
    __try { done = wpv_reason(path, row, nrows, s, e, es, g_rdm_why, sizeof(g_rdm_why)); } __except (EXCEPTION_EXECUTE_HANDLER) { done = 0; }
    if (!done) rdm_reason(path, row, x, z, es);
}

/* Road width: the stock compute, then the reason line when part of the drag is red */
static DWORD wpv_road(BYTE *path, LONG *st, LONG *en, void **out, LONG *bounds) {
    DWORD a[4], r;
    char w[200];
    a[0] = (DWORD)st; a[1] = (DWORD)en; a[2] = (DWORD)out; a[3] = (DWORD)bounds;
    r = rz_thiscall_ret(path, (void *)g_rdm_cmp_orig, a, 4);
    w[0] = 0;
    __try { if (!wpv_reason(path, 1, 1, st, en, ho_spanish(), w, sizeof(w))) w[0] = 0; } __except (EXCEPTION_EXECUTE_HANDLER) { w[0] = 0; }
    if (g_rdm_log && w[0] && lstrcmpA(w, g_wpv_why1))
        logf("WPREVIEW> road drag (%ld,%ld)->(%ld,%ld): %s", st[0] >> 8, st[1] >> 8, en[0] >> 8, en[1] >> 8, w);
    lstrcpyA(g_wpv_why1, w);
    g_wpv_path1 = w[0] ? path : NULL;
    return r;
}

/* DIAGSNAP (stream diagpanel, round 2026-12-10; owner: "try to create roads with avenues with diagonals, i ended up with
 * this" / "or this", verify/round1210/owner_01 and owner_02). The stock drag compute FUN_1000488d lays a drag that is
 * not along an axis as a straight part from the start (|major| - |minor| cells) and then a 45 degree staircase to the
 * end: its step loop steps along the larger remaining difference, and alternates x / z steps once both are equal
 * [CONFIRMED @ SIMNTWRK 0x1000488d, and every point list measured]. Each Avenue / Boulevard row is that same drag one
 * cell over, so the rows are what a player lays by hand. sc3netmod converts the straight part (AVL / BV), the bend
 * (DAV bend 1 / 2, DBV stamps bendbv / bendbvm) and the diagonal part (DAV / DBV) only when each part is long enough.
 * Measured in game 2026-12-10 (verify/diagpanel/RESULTS.md section 1):
 *   avenue     straight 2: DAV junction stub; 3: DAVTWO, the straight stays two-way (stock 11203 / 11204); 4..6 convert.
 *              Diagonal 2, 3: the stock 43 / 11203 ladder beside an AVX box; 4 converts.
 *   boulevard  straight 2: the whole band stays stock (DBV "junctions or ends too close together"); 3, 4: DBV "top
 *              end: the roads past the band are not an end this package knows", the straight masked to stock
 *              (DBVTOUCH); 5: BV converts part, stock 29 / 39 / 11204 left at the joint; 6, 8 convert. Diagonal 2, 3:
 *              stock ladder; 4..6 convert.
 * Those leftovers are the owner's pictures: two-way yellow lines, plain grey joints, stubs past the corner. So with
 * Avenue / Boulevard picked, a drag whose straight part is shorter than k_dps_lmin (4 / 6) or whose diagonal part is
 * shorter than k_dps_dmin (4) is laid as the nearer pure shape: the 45 degree drag through the cursor's projection
 * ((|dx| + |dz| + 1) / 2 cells each way) when the straight part is not longer than the diagonal part, else the
 * straight drag along the major axis. Preview, cost label, funds test and build all read the computed rows, so they
 * follow. Road width, drags along an axis and exact 45 degree drags are unchanged. Multiplayer: the rows are recorded
 * as built (one netrows record), the other PC replays the cells. Off: SC3RESIZE_DIAGSNAP=0. */
static int g_dps = 1;
static const int k_dps_lmin[3] = { 0, 4, 6 }, k_dps_dmin[3] = { 0, 4, 4 };
static LONG g_dps_last[4] = { -1, -1, -1, -1 };
static int dps_snap(BYTE *path, int mode, const LONG *st, const LONG *en, LONG *out) {
    LONG sx = st[0] >> 8, sz = st[1] >> 8, dx = (en[0] >> 8) - sx, dz = (en[1] >> 8) - sz;
    LONG ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, mj = ax > az ? ax : az, mn = ax > az ? az : ax;
    LONG L = mj - mn, nx, nz, w = 0, h = 0;
    BYTE *dirt = *(BYTE **)(path + 0x54);
    if (!g_dps || mode < 1 || mode > 2 || !L || !mn) return 0;
    if (L >= k_dps_lmin[mode] && mn >= k_dps_dmin[mode]) return 0;
    if (L <= mn) {   /* the 45 degree drag, clamped to the map (dirt vt+0xa8 / +0xac: cells along x / z, as the stock compute reads them) */
        LONG t = (ax + az + 1) / 2;
        __try { w = (LONG)ho_v(dirt, 0xa8, 0, 0, 0, 0, 0, 0); h = (LONG)ho_v(dirt, 0xac, 0, 0, 0, 0, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { w = h = 0; }
        if (w > 0 && t > (dx < 0 ? sx : w - 1 - sx)) t = dx < 0 ? sx : w - 1 - sx;
        if (h > 0 && t > (dz < 0 ? sz : h - 1 - sz)) t = dz < 0 ? sz : h - 1 - sz;
        if (t < 1) return 0;
        nx = sx + (dx < 0 ? -t : t); nz = sz + (dz < 0 ? -t : t);
    } else if (ax >= az) { nx = sx + dx; nz = sz; }
    else { nx = sx; nz = sz + dz; }
    out[0] = (nx << 8) | (en[0] & 0xff); out[1] = (nz << 8) | (en[1] & 0xff); out[2] = en[2];
    if (g_rdm_log && (g_dps_last[0] != sx || g_dps_last[1] != sz || g_dps_last[2] != (en[0] >> 8) || g_dps_last[3] != (en[1] >> 8))) {
        logf("DIAGSNAP> %s drag (%ld,%ld)->(%ld,%ld): straight %ld, diagonal %ld (needs %d / %d): laid as the %s (%ld,%ld)->(%ld,%ld)",
             rdm_mode_name(0, mode), sx, sz, en[0] >> 8, en[1] >> 8, L, mn, k_dps_lmin[mode], k_dps_dmin[mode],
             L <= mn ? "45 degree drag" : "straight drag", sx, sz, nx, nz);
        g_dps_last[0] = sx; g_dps_last[1] = sz; g_dps_last[2] = en[0] >> 8; g_dps_last[3] = en[1] >> 8;
    }
    return 1;
}

/* DIAGSNAP, the avenue's side on a bent drag: the second row goes on the INNER side of the turn (the side the diagonal
 * part goes to: sign of dz on an x-major drag, of dx on a z-major one). Measured 2026-12-10 (RESULTS.md section 1): with
 * the second row on the outer side, the bend never converts (straight 4, 5, 6, 8, all four outer directions): DAV
 * bend 1 / 2 is found at the band's far end, then AVL refuses the straight avenue ("forward end ... is not a U-turn
 * pair, corner or avlj join", sc3netmod_avl.c avl_end) and DAV leaves the 43 / 11203 ladder ("the straight avenue it
 * bends into stays two-way (post-AVL)"). On the inner side all four directions convert from straight 4. Straight and
 * exact 45 degree drags keep the press-point side (round 4). SC3RESIZE_DIAGSNAP=0 turns this off too. */
static int dps_inner(const LONG *st, const LONG *en, LONG *ox, LONG *oz) {
    LONG dx = (en[0] >> 8) - (st[0] >> 8), dz = (en[1] >> 8) - (st[1] >> 8);
    LONG ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, nx, nz;
    if (!g_dps || !ax || !az || ax == az) return 0;
    if (ax > az) { nx = 0; nz = dz > 0 ? 1 : -1; } else { nx = dx > 0 ? 1 : -1; nz = 0; }
    if (nx == *ox && nz == *oz) return 0;
    *ox = nx; *oz = nz;
    return 1;
}

/* AVUNDER (stream avunder, round 2026-12-10 follow-up; owner: "did you fix underneath bridges avenues textures?"). The
 * stock drag compute FUN_1000488d marks a row that runs through a road bridge deck red (measured 2026-12-10, statues
 * avenue bridge at z 45 / 46: an Avenida drag at x 129 / 130 from z 40 to 50 read "No se puede: fila 2, celda 130,40
 * (regla de la calle)" on flat empty ground, a drag starting at x 130 the same for row 1). The single-road tool ignores
 * that colour (its commit keeps the cells sc3netmod's UNDER block marks), so a road crossed under a bridge but an Avenue /
 * Boulevard never could: this panel refuses the band on any red cell. Now a red row is asked to sc3netmod
 * (sc3_under_row_ok: it crosses a bridge deck and passes UNDER's checks: columns, look, deck height, the drop within its
 * cut / fill), and every other cell of the row must pass this panel's own cell tests (rdm_reason's: the slope test, no
 * water, the stock cell test 0x10731); then the row's cells count as valid (0x23) and the commit builds the rows through
 * slot +0xf0, where sc3netmod plans every row before row 1 and writes the crossings. Off: SC3RESIZE_AVUNDER=0. */
static int g_rdm_avu = -1;
typedef int (__cdecl *RDM_UNDEROK)(void *, int, const DWORD *, int, BYTE *);
static int rdm_avu_row(BYTE *path, const LONG *pts, int stride, int n) {   /* pts: n points, stride LONGs apart */
    static DWORD buf[3 * RDM_MAXP];
    static BYTE dm[RDM_MAXP];
    RDM_UNDEROK f;
    HMODULE nm;
    int i;
    if (g_rdm_avu < 0) {
        char v[8];
        g_rdm_avu = GetEnvironmentVariableA("SC3RESIZE_AVUNDER", v, sizeof(v)) ? atoi(v) : 1;
        logf("ROADMENU> AVUNDER (Avenue / Boulevard rows under a bridge deck) %s", g_rdm_avu ? "on" : "off (SC3RESIZE_AVUNDER=0)");
    }
    if (!g_rdm_avu || n < 3 || n > RDM_MAXP || !(nm = GetModuleHandleA("sc3netmod.dll")) ||
        !(f = (RDM_UNDEROK)GetProcAddress(nm, "sc3_under_row_ok")))
        return 0;
    for (i = 0; i < n; i++) { buf[3 * i] = (DWORD)pts[stride * i]; buf[3 * i + 1] = (DWORD)pts[stride * i + 1]; buf[3 * i + 2] = 0; }
    if (!f(NULL, 1, buf, n, dm)) return 0;
    __try {
        for (i = 0; i < n; i++) {
            LONG pt[3], x = pts[stride * i] >> 8, z = pts[stride * i + 1] >> 8;
            DWORD pa[1], a[2];
            if (dm[i]) continue;                                          /* a deck cell: sc3netmod's answer */
            pt[0] = x << 8; pt[1] = z << 8; pt[2] = 0; pa[0] = (DWORD)pt;
            if (!path[0x65] && !(rz_thiscall_ret(path, g_rdm_nt + 0x108da, pa, 1) & 0xff)) return 0;   /* slope */
            if (*(DWORD *)(path + 0x60) && (ho_v(*(void **)(path + 0x54), 0x54, 2, (DWORD)x, (DWORD)z, 0, 0, 0) & 0xff))
                return 0;                                                 /* water */
            a[0] = (DWORD)x; a[1] = (DWORD)z;
            if (!(rz_thiscall_ret(path, g_rdm_nt + 0x10731, a, 2) & 0xff)) return 0;   /* something in the way */
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}

/* path vt+0xc: the drag compute */
static DWORD __fastcall rdm_compute(BYTE *path, void *edx, LONG *st, LONG *en, void **out, LONG *bounds) {
    DWORD a[4], r;
    BYTE *hl, *dirt;
    LONG sx, sz, ex, ez, ox, oz, u[6], dps_e[3];
    int mode = g_rdm_mode, nx = 0, k, i, es, off[2], refused = 0, nrow;
    (void)edx;
    a[0] = (DWORD)st; a[1] = (DWORD)en; a[2] = (DWORD)out; a[3] = (DWORD)bounds;
    if (path == g_rdm_path) g_rdm_path = NULL;
    if (g_rdm && !mode && g_wpv && st && en && rdm_is_road_path(path))   /* WPREVIEW: Road width, the reason line */
        return wpv_road(path, st, en, out, bounds);
    if (!g_rdm || !mode || !st || !en || !rdm_is_road_path(path))
        return rz_thiscall_ret(path, (void *)g_rdm_cmp_orig, a, 4);
    if (dps_snap(path, mode, st, en, dps_e)) en = dps_e;   /* DIAGSNAP: a too-short straight / diagonal part */
    es = ho_spanish();
    hl = *(BYTE **)(path + 0x50); dirt = *(BYTE **)(path + 0x54);
    sx = st[0] >> 8; sz = st[1] >> 8; ex = en[0] >> 8; ez = en[1] >> 8;
    rdm_side(st, en, &ox, &oz);
    if (mode == 1 && dps_inner(st, en, &ox, &oz) && g_rdm_log)   /* DIAGSNAP: a bent avenue's row on the inner side */
        logf("DIAGSNAP> Avenida drag (%ld,%ld)->(%ld,%ld) bends: second row on the inner side (%ld,%ld)", st[0] >> 8, st[1] >> 8, en[0] >> 8, en[1] >> 8, ox, oz);
    if (mode == 1) { off[0] = 1; nx = 1; } else { off[0] = -1; off[1] = 1; nx = 2; }
    g_rdm_why[0] = 0;
    u[0] = u[1] = 0x7fffffff; u[3] = u[4] = (LONG)0x80000000;
    for (k = 0; k < nx; k++) {
        LONG s2[3], e2[3], b2[6];
        void *o2 = NULL;
        int n = 0;
        BYTE *pb, *pe;
        g_rdm_nkeep[k] = 0;
        s2[0] = st[0] + off[k] * ox * 256; s2[1] = st[1] + off[k] * oz * 256; s2[2] = st[2];
        e2[0] = en[0] + off[k] * ox * 256; e2[1] = en[1] + off[k] * oz * 256; e2[2] = en[2];
        __try {
            if (!(ho_v(dirt, 0xd0, 2, (DWORD)(s2[0] >> 8), (DWORD)(s2[1] >> 8), 0, 0, 0) & 0xff) ||
                !(ho_v(dirt, 0xd0, 2, (DWORD)(e2[0] >> 8), (DWORD)(e2[1] >> 8), 0, 0, 0) & 0xff)) {
                if (!refused)
                    wsprintfA(g_rdm_why, SC3TR(es, "resize.roadmenu_offmap", "No se puede: la fila %d sale del mapa",
                                               "Cannot build: row %d is off the map"), k + 2);
                refused = 1;
                continue;
            }
            a[0] = (DWORD)s2; a[1] = (DWORD)e2; a[2] = (DWORD)&o2; a[3] = (DWORD)b2;
            memset(b2, 0, sizeof(b2));
            rz_thiscall_ret(path, (void *)g_rdm_cmp_orig, a, 4);
            if (o2) ho_v(o2, 0x08, 0, 0, 0, 0, 0, 0);   /* the QI's reference (the caller would release it) */
            pb = *(BYTE **)(path + 8); pe = *(BYTE **)(path + 0xc);
            {   /* AVUNDER: a row red only because it runs under a bridge deck counts as valid */
                BYTE *b0 = pb;
                int red = 0, cnt = 0;
                for (; b0 && b0 < pe && cnt < RDM_MAXP; b0 += 12, cnt++) if (rdm_code(hl, (LONG *)b0) != 0x23) red = 1;
                if (red && rdm_avu_row(path, (const LONG *)pb, 3, cnt)) {
                    for (b0 = pb; b0 < pe; b0 += 12) ho_v(hl, 0x2c, 2, (DWORD)b0, 0x23, 0, 0, 0);
                    if (g_rdm_log) logf("ROADMENU> AVUNDER: row %d (%d cells) crosses under a bridge: valid", k + 2, cnt);
                }
            }
            for (; pb && pb < pe && n < RDM_MAXP; pb += 12, n++) {
                rdm_pt *q = &g_rdm_keep[k][n];
                memcpy(q->p, pb, 12);
                q->code = rdm_code(hl, q->p);
                if (q->code != 0x23 && !refused) { refused = 1; rdm_why(path, k + 2, nx + 1, s2, e2, q->p[0] >> 8, q->p[1] >> 8, es); }
                if ((q->p[0] >> 8) < u[0]) u[0] = q->p[0] >> 8; if ((q->p[1] >> 8) < u[1]) u[1] = q->p[1] >> 8;
                if ((q->p[0] >> 8) > u[3]) u[3] = q->p[0] >> 8; if ((q->p[1] >> 8) > u[4]) u[4] = q->p[1] >> 8;
            }
            g_rdm_nkeep[k] = n;
            if (!n && !refused) {
                refused = 1;
                wsprintfA(g_rdm_why, SC3TR(es, "resize.roadmenu_empty", "No se puede: la fila %d no tiene celdas",
                                           "Cannot build: row %d has no cells"), k + 2);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { refused = 1; logf("ROADMENU> fault 0x%08lX in row %d", GetExceptionCode(), k + 2); }
    }
    /* the dragged row last: the caller's out iface, bounds, path start / end */
    a[0] = (DWORD)st; a[1] = (DWORD)en; a[2] = (DWORD)out; a[3] = (DWORD)bounds;
    r = rz_thiscall_ret(path, (void *)g_rdm_cmp_orig, a, 4);
    __try {
        BYTE *pb = *(BYTE **)(path + 8), *pe = *(BYTE **)(path + 0xc);
        int n0 = pb && pe > pb ? (int)((pe - pb) / 12) : 0;
        LONG cnt = 0;
        int r1 = 0;   /* WPREVIEW: a red dragged row names its own reason, over a side row's (the row the player aims) */
        g_rdm_rb[0] = 0; g_rdm_re[0] = n0;
        {   /* AVUNDER: the dragged row, as the side rows above */
            int red = 0;
            for (i = 0; i < n0; i++) if (rdm_code(hl, (LONG *)(pb + 12 * i)) != 0x23) red = 1;
            if (red && rdm_avu_row(path, (const LONG *)pb, 3, n0)) {
                for (i = 0; i < n0; i++) ho_v(hl, 0x2c, 2, (DWORD)(pb + 12 * i), 0x23, 0, 0, 0);
                /* MPUNDER (stream mpunder 2026-12-11): the stock compute's low byte is "a cell of the row is 0x23" (SIMNTWRK
                   0x1000488d tail), and the Apply builds only when it is 1. A dragged row red on EVERY cell (an Avenida at
                   x 104 under the stock arch, measured) kept 0 after the repaint: the panel said ok, nothing was built */
                if (n0 && !(r & 0xff)) r = (r & 0xffffff00) | 1;
                if (g_rdm_log) logf("ROADMENU> AVUNDER: row 1 (%d cells) crosses under a bridge: valid", n0);
            }
        }
        for (i = 0; i < n0; i++) {
            LONG *p = (LONG *)(pb + 12 * i);
            if (rdm_code(hl, p) != 0x23 && (!refused || (g_wpv && !r1))) { refused = 1; r1 = 1; rdm_why(path, 1, nx + 1, st, en, p[0] >> 8, p[1] >> 8, es); }
            if ((p[0] >> 8) < u[0]) u[0] = p[0] >> 8; if ((p[1] >> 8) < u[1]) u[1] = p[1] >> 8;
            if ((p[0] >> 8) > u[3]) u[3] = p[0] >> 8; if ((p[1] >> 8) > u[4]) u[4] = p[1] >> 8;
        }
        if (!n0 && !refused) { refused = 1; lstrcpyA(g_rdm_why, SC3TR(es, "resize.roadmenu_empty1", "No se puede: la fila 1 no tiene celdas", "Cannot build: row 1 has no cells")); }
        /* append the kept rows, skipping a point the vector already holds (rows meet at diagonal bends) */
        nrow = 1;
        for (k = 0; k < nx; k++) {
            g_rdm_rb[nrow] = (int)((*(BYTE **)(path + 0xc) - *(BYTE **)(path + 8)) / 12);
            for (i = 0; i < g_rdm_nkeep[k]; i++) {
                rdm_pt *q = &g_rdm_keep[k][i];
                BYTE *b = *(BYTE **)(path + 8), *e = *(BYTE **)(path + 0xc);
                int dup = 0;
                for (; b < e; b += 12) if (((LONG *)b)[0] == q->p[0] && ((LONG *)b)[1] == q->p[1]) { dup = 1; break; }
                if (dup) continue;
                ho_v(hl, 0x2c, 2, (DWORD)q->p, q->code, 0, 0, 0);
                {   DWORD pa[1]; pa[0] = (DWORD)q->p;
                    rz_thiscall_ret(path + 8, g_rdm_nt + 0x4172, pa, 1); }   /* vector push_back */
            }
            g_rdm_re[nrow] = (int)((*(BYTE **)(path + 0xc) - *(BYTE **)(path + 8)) / 12);
            nrow++;
        }
        pb = *(BYTE **)(path + 8); pe = *(BYTE **)(path + 0xc);
        g_rdm_total = (int)((pe - pb) / 12);
        g_rdm_nrows = nrow;
        if (refused) {
            for (; pb < pe; pb += 12) ho_v(hl, 0x2c, 2, (DWORD)pb, 0x24, 0, 0, 0);
            r &= 0xffffff00;
        } else {
            /* funds over every row, as the stock tail does for one (0x23 cells x path+0x94 against budget vt+0x10) */
            LONGLONG funds;
            for (; pb < pe; pb += 12) if (rdm_code(hl, (LONG *)pb) == 0x23) cnt++;
            funds = (LONGLONG)ho_v(*(void **)(path + 0x58), 0x10, 0, 0, 0, 0, 0, 0);
            if (cnt && (LONGLONG)cnt * *(LONG *)(path + 0x94) > funds)
                for (pb = *(BYTE **)(path + 8); pb < pe; pb += 12) ho_v(hl, 0x2c, 2, (DWORD)pb, 0x24, 0, 0, 0);
        }
        g_rdm_ncells = cnt;
        g_rdm_refused = refused;
        /* push the highlighter over every row and the previous rect, and keep the union as the path's previous rect */
        {   LONG *pv = (LONG *)(path + 0x78), rr[6];
            rr[0] = u[0] << 8; rr[1] = u[1] << 8; rr[2] = 0; rr[3] = (u[3] + 1) << 8; rr[4] = (u[4] + 1) << 8; rr[5] = 0;
            if (u[0] <= u[3]) {
                LONG q[6];
                memcpy(q, rr, sizeof(q));
                if (pv[0] != 0x7fffffff && pv[3] != 0x7fffffff) {
                    if (pv[0] < q[0]) q[0] = pv[0]; if (pv[1] < q[1]) q[1] = pv[1];
                    if (pv[3] > q[3]) q[3] = pv[3]; if (pv[4] > q[4]) q[4] = pv[4];
                }
                ho_v(hl, 0x58, 1, (DWORD)q, 0, 0, 0, 0);
                if (bounds) {
                    if (rr[0] < bounds[0]) bounds[0] = rr[0]; if (rr[1] < bounds[1]) bounds[1] = rr[1];
                    if (rr[3] > bounds[3]) bounds[3] = rr[3]; if (rr[4] > bounds[4]) bounds[4] = rr[4];
                }
                memcpy(pv, rr, sizeof(rr));
            }
        }
        g_rdm_path = path;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("ROADMENU> fault 0x%08lX merging rows", GetExceptionCode()); g_rdm_path = NULL; }
    if (g_rdm_log)
        logf("ROADMENU> %s drag (%ld,%ld)->(%ld,%ld) press 0x%02lX,0x%02lX side (%ld,%ld): %d rows, %d points, %ld valid, %s%s",
             rdm_mode_name(0, mode), sx, sz, ex, ez, st[0] & 0xff, st[1] & 0xff, ox, oz, g_rdm_nrows, g_rdm_total, g_rdm_ncells, refused ? "REFUSED " : "ok", refused ? g_rdm_why : "");
    return r;
}

static DWORD __fastcall rdm_ask(BYTE *mgr, void *edx, DWORD msg, LONG cost) {
    DWORD a[2], r;
    int i;
    (void)edx;
    a[0] = msg; a[1] = (DWORD)cost;
    if (!g_rdm_inb) return rz_thiscall_ret(mgr, (void *)g_rdm_ask_orig, a, 2);
    for (i = 0; i < g_rdm_ask_n; i++)
        if (g_rdm_ask_msg[i] == msg) {
            logf("ROADMENU> question 0x%lX (price %ld) for a later row: answered %lu, as the first", msg, cost, g_rdm_ask_ans[i] & 0xff);
            return g_rdm_ask_ans[i];
        }
    if (cost > 0 && g_rdm_ask_rows_left > 1 && !g_rdm_ask_whole) a[1] = (DWORD)(cost * g_rdm_ask_rows_left);
    r = rz_thiscall_ret(mgr, (void *)g_rdm_ask_orig, a, 2);
    if (g_rdm_ask_n < 4) { g_rdm_ask_msg[g_rdm_ask_n] = msg; g_rdm_ask_ans[g_rdm_ask_n] = r; g_rdm_ask_n++; }
    logf("ROADMENU> question 0x%lX asked once for %d row(s): price %ld shown as %ld, answer %lu", msg, g_rdm_ask_rows_left,
         cost, (LONG)a[1], r & 0xff);
    return r;
}

/* optional forcetunnel export: one question for the whole avenue */
typedef void (__cdecl *RDM_BATCH)(int);
static RDM_BATCH rdm_batch_fn(void) {
    HMODULE n = GetModuleHandleA("sc3netmod.dll");
    return n ? (RDM_BATCH)GetProcAddress(n, "sc3_force_span_batch") : NULL;
}

/* TUNHL (child tunhl 2026-12-09, owner: the Road highlight colour stays on the tunnel cells of a forced Avenue /
 * Boulevard until reload). SIMSPR's drag highlighter keeps one byte per cell: low nibble = the live state, high nibble =
 * the state last drawn. Set vt+0x2c (0x1004b534) writes the low nibble only; push vt+0x58 (0x1004b779) redraws the cells
 * where the two differ and copies low into high; the tools' clear 0x1004b653 zeroes the low nibble inside +0x50 and
 * redraws nothing [CONFIRMED @ SIMSPR 0x1004b534 / 0x1004b779 / 0x1004b653]. Any other redraw of a cell (the tunnel's
 * moved vertices) asks the live state (vt+0x30, 0x1004adcd) and draws the highlight colour when the low nibble is set.
 * The forced-rows question (sc3_force_span_rows) is modal and the highlighter is cleared and pushed while it is open
 * (sc3netmod logs "the question changed the drag highlighter" and puts back only the 4 end cells of each row). The loop
 * below then paints each row back with vt+0x2c: measured in Berlin 2026-12-09, 6 of 10 cells per row live but drawn
 * plain (byte 0x01). The row's tunnel build redraws its cells highlighted, the tool's clear after the Apply turns 0x01
 * into 0x00 with nothing left to redraw, and the colour stays until a reload (grid reads 0). One row never shows it:
 * the single-drag path paints nothing back (the interior stays 0x00, so its redraw is plain).
 * Fix: push the row's cells right after the paint (GHOSTFIX hl_push keep = 0: union with +0x50, so the clear after the
 * Apply covers every row). SC3RESIZE_TUNHL=0: no push (the log line still counts the stale cells). */
static int g_rdm_tunhl = -1;
static void rdm_row_push(BYTE *hl, const rdm_pt *pt, int b, int e, int row) {
    void *g;
    LONG r[6];
    int i, stale = 0, live = 0;
    if (g_rdm_tunhl < 0) { char v[8]; g_rdm_tunhl = GetEnvironmentVariableA("SC3RESIZE_TUNHL", v, sizeof(v)) ? atoi(v) : 1; }
    if (!hl || b >= e || IsBadReadPtr(hl + 0x6c, 4)) return;
    g = *(void **)(hl + 0x6c);
    r[0] = r[1] = 0x7fffffff; r[2] = r[5] = 0; r[3] = r[4] = (LONG)0x80000000;
    for (i = b; i < e; i++) {
        LONG x = pt[i].p[0] >> 8, z = pt[i].p[1] >> 8;
        BYTE c = 0;
        if (g) {
            ho_v(g, 0x34, 3, (DWORD)x, (DWORD)z, (DWORD)&c, 0, 0);
            if (c & 0x0f) live++;
            if ((c >> 4) != (c & 0x0f)) stale++;
        }
        if ((x << 8) < r[0]) r[0] = x << 8; if ((z << 8) < r[1]) r[1] = z << 8;
        if ((x << 8) > r[3]) r[3] = x << 8; if ((z << 8) > r[4]) r[4] = z << 8;
    }
    if (stale || g_rdm_log)
        logf("TUNHL> row %d: %d cells, %d live, %d not drawn as painted%s", row, e - b, live, stale,
             !stale ? "" : g_rdm_tunhl ? ": pushed" : ": left (SC3RESIZE_TUNHL=0)");
    if (stale && g_rdm_tunhl) hl_push(hl, r, 0);
}

/* MPFORCE (stream mpforce 2026-12-09): in a multiplayer session the rows of one drag become ONE session record (class
   netrows, sc3mp_cmd.c), so the session's undo takes the whole drag and the forced rows are planned together on every
   PC. sc3mp_net_group(nrows, cell cost) before the row loop, (0, 0) after it; without sc3mp.dll (or no session) a no-op. */
typedef int (__cdecl *RDM_MPGRP)(int, LONG);
static int rdm_mp_group(int nrows, LONG cell_cost) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    RDM_MPGRP f = m ? (RDM_MPGRP)GetProcAddress(m, "sc3mp_net_group") : NULL;
    return f ? f(nrows, cell_cost) : 0;
}
/* 0 no session apply, 1 sc3mp applies another mayor's record, 2 this PC's own; -1 no session at all */
static int rdm_mp_applying(void) {
    HMODULE m = GetModuleHandleA("sc3mp.dll");
    int (__cdecl *run)(void) = m ? (int (__cdecl *)(void))GetProcAddress(m, "sc3mp_session_running") : NULL;
    int (__cdecl *app)(void) = m ? (int (__cdecl *)(void))GetProcAddress(m, "sc3mp_applying") : NULL;
    if (!run || !run()) return -1;
    return app ? app() : 1;
}

/* BPTOTAL (stream bptotal 12-09 part 3): before row 1, each row's drag cost from the game's own cost function, manager
   vt+0x78 (road: FUN_10013e24, the drag's points without a road occupant x GetCost(0x3e80); it only reads the
   highlighter), on the path narrowed to the row as the row loop narrows it. That is the value manager vt+0xec hands the
   row's commit FUN_10014a23 (0x10014820..0x10014910), which withdraws it with the bridge price. sc3netmod gets the rows
   (points, lit = code 0x23, cost) for the Puente window's total (sc3_bptotal_rows) and returns sc3_bptotal_row, called
   before each row's commit. mgr NULL = the drag is over (clears sc3netmod's rows). Off: sc3netmod SC3NETMOD_BPTOTAL=0
   (the export refuses the rows). */
typedef void (__cdecl *RDM_BPTROW)(int);
static RDM_BPTROW rdm_bptotal_rows(BYTE *mgr, BYTE *sel, BYTE *path, BYTE *b0, BYTE *e0, const rdm_pt *save, int n) {
    typedef int (__cdecl *RDM_BPT)(int, const DWORD *, const int *, const int *, const BYTE *, const LONG *);
    static BYTE lit[3 * RDM_MAXP + 0x200];
    static DWORD pts[3 * (3 * RDM_MAXP + 0x200)];
    HMODULE nm = GetModuleHandleA("sc3netmod.dll");
    RDM_BPT bt = nm ? (RDM_BPT)GetProcAddress(nm, "sc3_bptotal_rows") : NULL;
    RDM_BPTROW row = nm ? (RDM_BPTROW)GetProcAddress(nm, "sc3_bptotal_row") : NULL;
    LONG rc[4];
    int k, i, nr = g_rdm_nrows;
    if (!bt || !row) return NULL;
    if (!mgr) { bt(0, NULL, NULL, NULL, NULL, NULL); return NULL; }
    if (nr < 2 || nr > 4 || n > (int)(sizeof(lit))) return NULL;
    for (i = 0; i < n; i++) { memcpy(pts + 3 * i, save[i].p, 12); lit[i] = save[i].code == 0x23; }
    for (k = 0; k < nr; k++) {
        LONG c = 0;
        rc[k] = 0;
        if (g_rdm_re[k] <= g_rdm_rb[k]) continue;
        __try {
            *(BYTE **)(path + 8) = b0 + 12 * g_rdm_rb[k];
            *(BYTE **)(path + 0xc) = b0 + 12 * g_rdm_re[k];
            ho_v(mgr, 0x78, 2, (DWORD)sel, (DWORD)&c, 0, 0, 0);
            rc[k] = c;
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("BPTOTAL> fault 0x%08lX in the cost of row %d", GetExceptionCode(), k + 1); rc[k] = 0; }
        *(BYTE **)(path + 8) = b0; *(BYTE **)(path + 0xc) = e0;
    }
    if (!bt(nr, pts, g_rdm_rb, g_rdm_re, lit, rc)) return NULL;
    logf("BPTOTAL> %d rows, drag cost per row (manager vt+0x78): $%ld $%ld $%ld", nr, rc[0], nr > 1 ? rc[1] : 0, nr > 2 ? rc[2] : 0);
    return row;
}

/* network manager vt+0x94: road build (path iface, &cost, bounds, a4) */
static DWORD __fastcall rdm_build94(BYTE *mgr, void *edx, BYTE *sel, LONG *cost, LONG *bounds, DWORD a4) {
    DWORD a[4], r = 0;
    BYTE *path = sel ? sel - 4 : NULL, *hl, *b0, *e0;
    int k, i, n, built = 0;
    LONG sum = 0;
    RDM_BATCH bf, bb;
    RDM_BPTROW bpt = NULL;
    static rdm_pt save[3 * RDM_MAXP + 0x200];
    (void)edx;
    a[0] = (DWORD)sel; a[1] = (DWORD)cost; a[2] = (DWORD)bounds; a[3] = a4;
    if (!g_rdm || !path || path != g_rdm_path || g_rdm_nrows < 2 || g_rdm_refused || IsBadReadPtr(path, 0x98))
        return rz_thiscall_ret(mgr, (void *)g_rdm_b94_orig, a, 4);
    b0 = *(BYTE **)(path + 8); e0 = *(BYTE **)(path + 0xc);
    n = b0 && e0 > b0 ? (int)((e0 - b0) / 12) : 0;
    if (n != g_rdm_total || n > (int)(sizeof(save) / sizeof(save[0]))) {
        logf("ROADMENU> build: path holds %d points, layout %d: one stock build", n, g_rdm_total);
        g_rdm_path = NULL;
        return rz_thiscall_ret(mgr, (void *)g_rdm_b94_orig, a, 4);
    }
    hl = *(BYTE **)(path + 0x50);
    for (i = 0; i < n; i++) { memcpy(save[i].p, b0 + 12 * i, 12); save[i].code = rdm_code(hl, save[i].p); }
    bf = rdm_batch_fn();
    {   HMODULE nm = GetModuleHandleA("sc3netmod.dll");   /* forcebridge: later rows reuse the first row's deck */
        bb = nm ? (RDM_BATCH)GetProcAddress(nm, "sc3_force_bridge_batch") : NULL; }
    if (bf) bf(1);
    if (bb) bb(1);
    {   /* round 3 (forcetunnel): every forced row planned before row 1; 0 = refused or declined, build nothing */
        typedef int (__cdecl *RDM_ROWS)(void *, int, int, const DWORD *, const int *, const int *, LONG);
        HMODULE nm = GetModuleHandleA("sc3netmod.dll");
        RDM_ROWS rf = nm ? (RDM_ROWS)GetProcAddress(nm, "sc3_force_span_rows") : NULL;
        if (rf && !rf(mgr, 1, g_rdm_nrows, (const DWORD *)b0, g_rdm_rb, g_rdm_re, *(LONG *)(path + 0x94))) {
            if (bb) bb(0);
            if (bf) bf(0);
            if (cost) *cost = 0;
            logf("ROADMENU> %s: forced rows refused or declined before row 1, nothing built", rdm_mode_name(0, g_rdm_mode));
            g_rdm_path = NULL;
            return 0;
        }
    }
    g_rdm_ask_n = 0;
    bpt = rdm_bptotal_rows(mgr, sel, path, b0, e0, save, n);   /* BPTOTAL: every row's drag cost before row 1 */
    rdm_mp_group(g_rdm_nrows, *(LONG *)(path + 0x94));   /* MPFORCE: one session record for every row */
    InterlockedExchange(&g_rdm_inb, g_rdm_nrows);
    for (k = 0; k < g_rdm_nrows; k++) {
        LONG c = 0;
        if (g_rdm_re[k] <= g_rdm_rb[k]) continue;
        {   int j; g_rdm_ask_rows_left = 0;
            for (j = k; j < g_rdm_nrows; j++) if (g_rdm_re[j] > g_rdm_rb[j]) g_rdm_ask_rows_left++; }
        __try {
            for (i = g_rdm_rb[k]; i < g_rdm_re[k]; i++) ho_v(hl, 0x2c, 2, (DWORD)save[i].p, save[i].code, 0, 0, 0);
            rdm_row_push(hl, save, g_rdm_rb[k], g_rdm_re[k], k + 1);   /* TUNHL */
            *(BYTE **)(path + 8) = b0 + 12 * g_rdm_rb[k];
            *(BYTE **)(path + 0xc) = b0 + 12 * g_rdm_re[k];
            if (bpt) bpt(k);                                   /* BPTOTAL: the row being committed */
            a[1] = (DWORD)&c;
            r = rz_thiscall_ret(mgr, (void *)g_rdm_b94_orig, a, 4);
            if (r & 0xff) built++;
            sum += c;
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("ROADMENU> fault 0x%08lX building row %d", GetExceptionCode(), k + 1); }
        *(BYTE **)(path + 8) = b0; *(BYTE **)(path + 0xc) = e0;
    }
    InterlockedExchange(&g_rdm_inb, 0);
    rdm_mp_group(0, 0);                                  /* MPFORCE: send the rows (no-op outside a session) */
    if (bb) bb(0);
    if (bf) bf(0);
    if (bpt) rdm_bptotal_rows(NULL, NULL, NULL, NULL, NULL, NULL, 0);   /* BPTOTAL: the drag is over */
    if (cost) *cost = sum;
    logf("ROADMENU> %s built: %d of %d rows, %d points, cost %ld", rdm_mode_name(0, g_rdm_mode), built, g_rdm_nrows, n, sum);
    g_rdm_path = NULL;
    return built ? (r | 1) : (r & 0xffffff00);
}

/* PLACEHINTS label wrapper: the width line while the road tool is held (or the refusal reason), 0 = none */
static int rdm_label(BYTE *view, char *out, int cap) {
    BYTE *t;
    int es = ho_spanish();
    out[0] = 0;
    if (!g_rdm || !g_rdm_nt || !view) return 0;
    __try {
        if (IsBadReadPtr(view, 0x22c)) return 0;
        t = *(BYTE **)(view + 0x228);
        if (!t || IsBadReadPtr(t, 0x118) || *(DWORD *)t != (DWORD)g_rdm_nt + 0x2bef8) return 0;
        if (!g_rdm_mode) {   /* WPREVIEW: Road width, the reason line when part of the drag is red */
            if (!g_wpv || !g_wpv_why1[0] || g_wpv_path1 != *(BYTE **)(t + 0x114)) return 0;
            lstrcpynA(out, g_wpv_why1, cap);
            return out[0] != 0;
        }
        if (g_rdm_refused && g_rdm_why[0] && g_rdm_path == *(BYTE **)(t + 0x114)) lstrcpynA(out, g_rdm_why, cap);
        else { lstrcpynA(out, rdm_mode_name(es, g_rdm_mode), cap - 8); if (g_rdm_tab) lstrcatA(out, " (TAB)"); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { out[0] = 0; return 0; }
    return out[0] != 0;
}

/* round 4: TAB steps the width while the Road tool is the current tool. rz_wndproc, game window thread. 1 = ours. */
static int g_rdm_swallow;
static int rdm_key(UINT m, WPARAM wp, LPARAM lp) {
    BYTE *t, *view;
    int back, mode;
    if (!g_rdm || !g_rdm_tab || !g_rdm_nt || wp != VK_TAB) return 0;
    if (m == WM_KEYUP || m == WM_CHAR) { if (g_rdm_swallow) { if (m == WM_KEYUP) g_rdm_swallow = 0; return 1; } return 0; }
    if (m != WM_KEYDOWN) return 0;
    g_rdm_swallow = 0;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 || rz_text_focus()) return 0;
    t = rp_cur_tool(&view);
    __try {
        if (!t || IsBadReadPtr(t, 4)) return 0;
        if (*(DWORD *)t == (DWORD)g_rdm_nt + 0x2c048 || *(DWORD *)t == (DWORD)g_rdm_nt + 0x2bef8) {   /* roadpanel2: TAB reopens a closed panel */
            if (!(lp & 0x40000000) && rdm_tab_reopen(t)) { g_rdm_swallow = 1; return 1; }
        }
        if (*(DWORD *)t != (DWORD)g_rdm_nt + 0x2bef8) return 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    g_rdm_swallow = 1;
    if (lp & 0x40000000) return 1;   /* auto-repeat: one step per press */
    back = GetKeyState(VK_SHIFT) < 0;
    mode = ((int)g_rdm_mode + (back ? 2 : 1)) % 3;
    InterlockedExchange(&g_rdm_mode, mode);
    g_rdm_path = NULL;
    logf("ROADMENU> TAB%s: width %s (road tool 0x%08lX)", back ? " (Shift, back)" : "", rdm_mode_name(0, mode), (DWORD)t);
    __try { ph_repost(t); } __except (EXCEPTION_EXECUTE_HANDLER) { }   /* the drag / label are recomputed at once */
    return 1;
}

/* PARTCOST (stream panelcost, round 2026-12-11; known issue "a single road whose preview is partly red is charged for the
 * whole drag"). [CONFIRMED @ SIMNTWRK disassembly] The network manager's cost slots (vtable 0x1002c7bc: +0x78 road
 * FUN_10013e24 x GetCost(0x3e80), +0x80 rail FUN_100140a6 x 0x4268) read every point of the path, ask the highlighter for its
 * code (vt+0x30, 0x10013ec7) and DO NOT TEST the answer: a point counts when it has no occupant of the network (0x10013f05) or
 * an occupant that is not one. The same value is the label (tool vt+0x4c 0x1000e6f9 -> tool+0x34) and, through
 * FUN_10014807 (0x10014820..0x10014910), the cost handed to the commit FUN_10014a23, which builds only the points marked 0x23
 * and withdraws that cost whole. So the stock game charges the red cells (code 0x24) too. Here the slot runs the stock
 * function on the path narrowed to its 0x23 points (path+8 / +0xc swapped for a compacted copy for the call, restored
 * after, the cursor path+0x14 too), so the label, the funds test and the charge are the built cells' price. Deterministic:
 * a function of the highlighter codes only, and a session's replay passes the recorded cost to the commit without calling it.
 * SC3RESIZE_PARTCOST=0: the stock sum. Road and rail only (the other nets have the same shape in slots +0x7c, +0x84..+0x8c). */
static int   g_pcost = 1;
static DWORD g_pcost_orig[6];   /* slots +0x78 road, +0x7c highway, +0x80 rail, +0x84 subway, +0x88 pipe, +0x8c power line */
static LONG  g_pcost_logs;
static DWORD pcost_run(DWORD orig, BYTE *mgr, BYTE *sel, LONG *cost) {
    DWORD a[2], r;
    BYTE *path = sel ? sel - 4 : NULL, *hl, *b0, *e0, *cur;
    static BYTE buf[12 * (3 * RDM_MAXP + 0x200)];
    int n, i, k = 0;
    a[0] = (DWORD)sel; a[1] = (DWORD)cost;
    if (!g_pcost || !path || IsBadReadPtr(path, 0x98) || *(DWORD *)path < (DWORD)g_rdm_nt || *(DWORD *)path >= (DWORD)g_rdm_nt + 0x40000) return rz_thiscall_ret(mgr, (void *)orig, a, 2);
    hl = *(BYTE **)(path + 0x50); b0 = *(BYTE **)(path + 8); e0 = *(BYTE **)(path + 0xc); cur = *(BYTE **)(path + 0x14);
    n = b0 && e0 > b0 ? (int)((e0 - b0) / 12) : 0;
    if (!hl || IsBadReadPtr(hl, 4) || n <= 0 || n > (int)(sizeof(buf) / 12)) return rz_thiscall_ret(mgr, (void *)orig, a, 2);
    __try {
        for (i = 0; i < n; i++) if (rdm_code(hl, (LONG *)(b0 + 12 * i)) == 0x23) { memcpy(buf + 12 * k, b0 + 12 * i, 12); k++; }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return rz_thiscall_ret(mgr, (void *)orig, a, 2); }
    if (k == n) return rz_thiscall_ret(mgr, (void *)orig, a, 2);
    *(BYTE **)(path + 8) = buf; *(BYTE **)(path + 0xc) = buf + 12 * k;
    __try { r = rz_thiscall_ret(mgr, (void *)orig, a, 2); }
    __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; logf("PARTCOST> fault 0x%08lX", GetExceptionCode()); }
    *(BYTE **)(path + 8) = b0; *(BYTE **)(path + 0xc) = e0; *(BYTE **)(path + 0x14) = cur;
    if (InterlockedIncrement(&g_pcost_logs) <= 60)
        logf("PARTCOST> %d of %d path points are 0x23: cost $%ld (only the cells that get built; path vtable +0x%lx)", k, n, cost ? *cost : -1L, *(DWORD *)path - (DWORD)g_rdm_nt);
    return r;
}
#define PCOST_FN(i) static DWORD __fastcall pcost_##i(BYTE *mgr, void *edx, BYTE *sel, LONG *cost) { (void)edx; return pcost_run(g_pcost_orig[i], mgr, sel, cost); }
PCOST_FN(0) PCOST_FN(1) PCOST_FN(2) PCOST_FN(3) PCOST_FN(4) PCOST_FN(5)

static void rdm_install(void) {
    char v[16];
    HMODULE n = NULL;
    BYTE *m;
    DWORD *cs, *bs, t0 = GetTickCount();
    if (GetEnvironmentVariableA("SC3RESIZE_ROADMENU_LOG", v, sizeof(v))) g_rdm_log = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_ROADMENU_TAB", v, sizeof(v))) g_rdm_tab = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_ROADMENU_SIDE", v, sizeof(v))) g_rdm_centre = atoi(v);
    if (GetEnvironmentVariableA("SC3RESIZE_ROADMENU_MODE", v, sizeof(v))) { int x = atoi(v); g_rdm_mode = x >= 0 && x <= 2 ? x : 0; }
    if (GetEnvironmentVariableA("SC3RESIZE_ROADPANEL_DOCK", v, sizeof(v))) g_rdm_dockon = atoi(v);     /* roadpanel2 */
    if (GetEnvironmentVariableA("SC3RESIZE_ROADPANEL_UNTICK", v, sizeof(v))) g_rdm_untick = atoi(v);   /* roadpanel2 */
    if (GetEnvironmentVariableA("SC3RESIZE_ROADPANEL_EMBED", v, sizeof(v))) g_rdm_embed = atoi(v);     /* roadpanel3 */
    if (GetEnvironmentVariableA("SC3RESIZE_WPREVIEW", v, sizeof(v))) g_wpv = atoi(v);                   /* wpreview */
    if (GetEnvironmentVariableA("SC3RESIZE_DIAGSNAP", v, sizeof(v))) g_dps = atoi(v);                  /* diagpanel */
    tbp_ini();   /* TOOLPANEL: its switches (the panel runs for buildings with ROADMENU off too) */
    if (!g_rdm) { logf("ROADMENU> off (sc3resize.ini [roads] widthmenu=0 or SC3RESIZE_ROADMENU=0)"); return; }
    while (!(n = GetModuleHandleA("SIMNTWRK.DLL")) && arm_more(t0)) { }   /* ARMWAIT */
    arm_note("ROADMENU", t0, n != NULL);
    if (!n) { logf("ROADMENU> SIMNTWRK.DLL not loaded: off"); g_rdm = 0; return; }
    m = (BYTE *)n;
    cs = (DWORD *)(m + 0x2c3e8 + 0xc);
    bs = (DWORD *)(m + 0x2c7bc + 0x94);
    if (*(DWORD *)(m + 0x2c7bc + 0x140) != (DWORD)m + 0x6018)
        logf("ROADMENU> question slot (network manager vtable +0x140) holds 0x%08lX, not stock: chaining it", *(DWORD *)(m + 0x2c7bc + 0x140));
    if (memcmp(m + 0x4172, "\x56\x8b\xf1\xff\x74\x24\x08", 7) || memcmp(m + 0x108da, "\x55\x8b\xec\x8d\x45\x08", 6) ||
        memcmp(m + 0x10731, "\x55\x8b\xec\x83\xec\x1c", 6)) {
        logf("ROADMENU> SIMNTWRK 0x10004172 / 0x100108da / 0x10010731 differ from shipped: off"); g_rdm = 0; return; }
    {   DWORD *sl[2]; DWORD stock[2]; const char *nm[2]; int i;
        sl[0] = cs; sl[1] = bs; stock[0] = (DWORD)m + 0x488d; stock[1] = (DWORD)m + 0x146aa;
        nm[0] = "path compute (path vtable 0x1002c3e8 +0xc)"; nm[1] = "road build (network manager vtable 0x1002c7bc +0x94)";
        for (i = 0; i < 2; i++) if (*sl[i] != stock[i]) {   /* someone wrapped it first: chain, and say who */
            HMODULE own = NULL; char mn[MAX_PATH];
            mn[0] = 0;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)*sl[i], &own);
            if (own) GetModuleFileNameA(own, mn, sizeof(mn));
            logf("ROADMENU> %s slot holds 0x%08lX (%s), not stock: chaining it", nm[i], *sl[i], mn[0] ? mn : "no module");
        } }
    g_rdm_nt = m;
    if (!rl_patch_slot(cs, (void *)rdm_compute, &g_rdm_cmp_orig) || !rl_patch_slot(bs, (void *)rdm_build94, &g_rdm_b94_orig) ||
        !rl_patch_slot((DWORD *)(m + 0x2c7bc + 0x140), (void *)rdm_ask, &g_rdm_ask_orig) ||
        (g_rdm_centre && !rl_patch_slot((DWORD *)(m + 0x2bef8 + 0x20), (void *)rdm_down, &g_rdm_down_orig))) {
        logf("ROADMENU> VirtualProtect failed: off"); g_rdm = 0; return; }
    /* roadpanel2 UNTICK: the drag build slot +0xf0 (forcetunnel / forcebridge wrap it too: chained either way) */
    if (g_rdm_untick) {
        DWORD *fs = (DWORD *)(m + 0x2c7bc + 0xf0);
        if (*fs != (DWORD)m + 0x14a23) {
            HMODULE own = NULL; char mn[MAX_PATH]; mn[0] = 0;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)*fs, &own);
            if (own) GetModuleFileNameA(own, mn, sizeof(mn));
            logf("ROADPANEL> drag build slot (network manager vtable +0xf0) holds 0x%08lX (%s), not stock: chaining it", *fs, mn[0] ? mn : "no module");
        }
        if (!rl_patch_slot(fs, (void *)rdm_drag_f0, &g_rdm_f0_orig)) { logf("ROADPANEL> +0xf0 not wrapped: boxes stay ticked"); g_rdm_untick = 0; }
        else logf("ROADPANEL> untick on: a build that returns 1 with force tunnel / bridge on unticks both boxes (SC3RESIZE_ROADPANEL_UNTICK=0 off)");
    }
    if (GetEnvironmentVariableA("SC3RESIZE_PARTCOST", v, sizeof(v))) g_pcost = atoi(v);                  /* panelcost */
    if (g_pcost) {
        static const DWORD sl[6] = { 0x78, 0x7c, 0x80, 0x84, 0x88, 0x8c }, st[6] = { 0x13e24, 0x13f65, 0x140a6, 0x141e7, 0x14328, 0x14469 };
        void *fn[6]; int k, ok = 1;
        fn[0] = (void *)pcost_0; fn[1] = (void *)pcost_1; fn[2] = (void *)pcost_2; fn[3] = (void *)pcost_3; fn[4] = (void *)pcost_4; fn[5] = (void *)pcost_5;
        for (k = 0; k < 6; k++) {
            if (*(DWORD *)(m + 0x2c7bc + sl[k]) != (DWORD)m + st[k]) logf("PARTCOST> cost slot +0x%lx holds 0x%08lX, not stock: chaining it", sl[k], *(DWORD *)(m + 0x2c7bc + sl[k]));
            if (!rl_patch_slot((DWORD *)(m + 0x2c7bc + sl[k]), fn[k], &g_pcost_orig[k])) ok = 0;
        }
        if (!ok) { logf("PARTCOST> VirtualProtect failed: off"); g_pcost = 0; }
        else logf("PARTCOST> on: the road / highway / rail / subway / pipe / power line drag cost (manager vtable 0x1002c7bc +0x78..+0x8c) counts only the cells the highlighter marks 0x23 (SC3RESIZE_PARTCOST=0 off)");
    } else logf("PARTCOST> off (SC3RESIZE_PARTCOST=0): the stock sum over every drag cell");
    logf("WPREVIEW> %s", g_wpv ? "on: refused rows name their rule, a single road names why its red cells are not built (SC3RESIZE_WPREVIEW=0 off)"
                                : "off (SC3RESIZE_WPREVIEW=0): rdm_reason only");
    logf("DIAGSNAP> %s", g_dps ? "on: an Avenue / Boulevard drag with a straight part under 4 / 6 cells or a diagonal part under 4 is laid "
                                "as the nearer straight or 45 degree drag (SC3RESIZE_DIAGSNAP=0 off)" : "off (SC3RESIZE_DIAGSNAP=0)");
    logf("ROADMENU> on: road width pick (path compute +0xc, road build +0x94), start mode %s, TAB %s, avenue side %s",
         rdm_mode_name(0, g_rdm_mode), g_rdm_tab ? "on" : "off (SC3RESIZE_ROADMENU_TAB=0)",
         g_rdm_centre ? "nearest cell edge to the press point (road tool vtable 0x1002bef8 +0x20 wrapped)" : "screen-right (SC3RESIZE_ROADMENU_SIDE=0)");
}
static DWORD WINAPI rdm_thread(LPVOID p) { (void)p; rdm_install(); return 0; }

/* ------------------------------------------------------------------------------------------------------- the panel
 * A small window of stock controls, shown while the city view's current tool (view +0x228, rp_cur_tool) is the Road
 * tool (SIMNTWRK vtable 0x1002bef8) or the Rail tool (0x1002c048), hidden for any other tool:
 *   - title bar "Calles (TAB)" / "Roads (TAB)" or "Vias" / "Rail", the game's frame bands;
 *   - the width as a radio group (the HUDOPT recipe, SIMUI factory vt+0x48), Road tool only: Calle / Avenida /
 *     Bulevar (3 filas) in ONE column (the group flows its options top to bottom and starts a new column when the
 *     next one passes its height, GZWIND sc3_gzwin_flow_layout 0x1000337d, so a 54 px tall rect = 3 rows);
 *   - "Forzar tunel" / "Forzar puente" check boxes (mp_checkbox), exclusive: sc3_force_span_set(1 | 2 | 0) from
 *     sc3netmod.dll (streams forcetunnel / forcebridge), state read back with sc3_force_span_get() every frame so their
 *     F9 hotkey shows. Greyed (flag 2 off) when the export is missing or the stream gives a reason.
 * The window is the exe's plain cGZWinGenDlg (vtable 0x004d40b0, the sc3mp_ui.c recipe: operator new 0xdc, ctor
 * 0x00444c61 style 0, a background raster at +0xb4 with style 1), a child of the GZ root, so DLGSCALE scales it with
 * the HUD like the Multiplayer window (rz_is_dlg_vt). Controls are polled on the game thread (rdm_tick from the HUD
 * pass). SC3RESIZE_ROADMENU_PANEL=0: no panel (the pick stays at its start value).
 *
 * Round 2026-12-09 (stream roadpanel2, owner items 2 / 3 / 4):
 *  - SCALE (item 2): DLGSCALE only takes a dialog of at least 120 x 80 native px (rz_hs_pre "DLGCLASS" test, and
 *    the HUD capture at the same test skips it). The Rail layout of round 2 was 300 x 70 without the reason line, so
 *    it stayed native while the Road layout (96 / 112 tall) was enlarged: the rail panel looked smaller. Every layout
 *    here is at least RDM_MINH (82) tall, so both tools get the same factor (HUD Auto / 125 / 150 / 200, DLGSCALE).
 *  - DOCK (item 3): one compact layout RDM_W (236) wide: radio column left, force boxes stacked right. DOCKED when it
 *    fits left of the bottom bar's console art (the bar object's art rect +0x120, the ticker / city name / population
 *    / funds / date picture; with BARSPAN the bar's left part is only filler): drawn at the bottom-left corner of the
 *    client, its bottom on the client's bottom edge, title 22 px, no close box, not draggable.
 *    Width rule: with f the dialog factor (HUD factor when DLGSCALE is on, else 1), cw the client width and A the
 *    console art's native left, the art is drawn from L = cw - (cw - A) x f (HUDSCALE enlarges the bar about the
 *    client's bottom-right corner). Docked when RDM_W x f + RDM_GAP x f <= L (RDM_GAP 6 native px), else FLOATING.
 *  - FLOATING: title bar 32 px with a close box "X" at its right end, dragged by the title bar only (rdm_mouse in
 *    rz_wndproc: a left press inside the drawn title band, left of the X, moves the panel with the cursor; the game's
 *    own dialog drag, flag 0x100 / cGZWinGenDlg::GZOnMouseDownL 0x004450d1, never started because the press lands on
 *    the title label child, so the flag stays off and a press on the body never drags). First place:
 *    left of the side panel's flyout column at the Transporte button's height (round 2). A dragged position is the
 *    drawn top-left in client px, kept for the session and saved in sc3resize.ini [roads] panelx / panely (kept
 *    across restarts, clamped into the client). The DOCK rule wins whenever it fits.
 *  - CLOSE: the X hides the panel; the tool keeps its width and force mode. TAB (Road or Rail tool, no text field) or
 *    picking any tool again (the city view's current tool object changes) shows it again. A TAB that reopens does not
 *    step the width.
 *  - UNTICK (item 4): network manager vtable 0x1002c7bc slot +0xf0 (the drag build FUN_10014a23, road / rail net 1 / 2,
 *    the slot forcetunnel and forcebridge wrap, chained either way) is wrapped: a build that returns 1 while the force
 *    mode was 1 or 2 when it started arms an untick; rdm_tick then calls sc3_force_span_set(0) once no multi-row
 *    build is running (all rows of an avenue are built with the mode on). A build that returns 0 (refused, declined,
 *    no funds) keeps the mode. F9 sets the same mode, so it follows the same rule. Not armed while the stream says
 *    the mode is blocked (a multiplayer session: forced spans are ignored there, the boxes are greyed).
 * Switches: SC3RESIZE_ROADPANEL_DOCK=0 always floating, SC3RESIZE_ROADPANEL_UNTICK=0 boxes stay ticked (round 2).
 *
 * Round 2026-12-09 follow-up (stream roadpanel3, owner: "cuando el panel esta en la barra tiene que entrar en la altura
 * de la barra sin el boton de X y que no se pueda mover (incrustado en la barra justo a la izquierda del teleprompter"):
 *  - EMBEDDED (the docked case): the panel is as tall as the bar's console art (+0x120 rect, 56 native px), its top and
 *    bottom on the art's, its right edge RDM_EGAP (4) native px left of the art's left edge (the ticker is the art's top
 *    row). No title, no X, no drag. Background = the bar's own filler strip (bar +0xac, source rect +0xd0, the tile
 *    FUN_10026841 repeats across the bar), so it reads as part of the bar, plus a well outline like the info fields.
 *    Two rows: a second radio group laid out as ONE row (height 18: sc3_gzwin_flow_layout 0x1000337d starts a new
 *    column per option, x advancing by the widest option so far) "Calle  Avenida  Bulevar (3 filas)", and the two
 *    force boxes under it (Rail: the boxes alone, one row, centred). The width is measured from the group's option
 *    windows (each option is as wide as its text) and the boxes get a width from the same px-per-letter fit.
 *  - SCALE: 56 < 80 native px, so it is not a DLGSCALE dialog (DLGCLASS test) and its bottom is on the client's bottom
 *    edge, so HUDSCALE enlarges it as an edge-anchored HUD window with the bar's own map (about the client's
 *    bottom-right corner) and maps its clicks back the same way. Native left x = A - RDM_EGAP - W (A = art left), drawn
 *    left = cw - (cw - x) x s (s = HUD factor). EMBEDDED when x >= the bar's left and the drawn left >= 0, i.e.
 *    the drawn console art starts at least (W + RDM_EGAP) x s from the client's left edge. Else FLOATING, as round
 *    2026-12-09 left it (title 32, X, drag, ini spot).
 *  - Hidden with the Road / Rail tool off: the ticker keeps its stock place, the bar filler shows where the panel was.
 *  SC3RESIZE_ROADPANEL_EMBED=0: the round 2026-12-09 docked window (title 22, bottom-left corner) instead. */
#define RDM_W        236
#define RDM_FRAME    8
#define RDM_TITLE    22                  /* docked title band */
#define RDM_TITLEF   32                  /* floating title band (the drag grip) */
#define RDM_GAP      6                   /* native px kept clear between the docked panel and the console art */
#define RDM_XDX      4                   /* panelcost: the pill art is drawn this far right of its rect's left edge ... */
#define RDM_XDY      4                   /* ... and this far below its rect's top (measured at HUD 1.5: pill 3 right / 6 low, shadow 4 more) */
#define RDM_XW       46                  /* close box width (the pill art is ~46 px whatever the rect, measured: 24 / 36 clipped) */
#define RDM_MINH     82                  /* DLGSCALE takes a dialog from 80 px tall */
#define RDM_ID       0x52444D00   /* "RDM" */
enum { RDM_ID_GRP = RDM_ID + 1, RDM_ID_ROAD, RDM_ID_AVE, RDM_ID_BLV, RDM_ID_TUN, RDM_ID_BRI, RDM_ID_TITLE, RDM_ID_HDR,
       RDM_ID_CLOSE, RDM_ID_GRP2, RDM_ID_ROAD2, RDM_ID_AVE2, RDM_ID_BLV2 };
/* EMBEDDED (roadpanel3) metrics, native px relative to the panel */
#define RDM_EH       56                  /* the console art's height when the bar is not found */
#define RDM_EX       6                   /* left margin inside the well */
#define RDM_ESP      10                  /* space between two controls of a row */
#define RDM_EGAP     4                   /* native px between the embedded panel and the console art */
static int    g_rdm_eh = RDM_EH;         /* embedded height = the console art's height (measured at layout) */
static int    g_rdm_ew[2][2];            /* embedded width per [kind - 1][why], 0 = not measured yet */
static int    g_rdm_gw1;                 /* the row group's measured width (right end of its last option) */
static int    g_rdm_cbw[2];              /* box widths (tunnel, bridge) from the px-per-letter fit */
static double g_rdm_ppc = 6.5, g_rdm_pc0 = 18;   /* option width = pc0 + ppc x letters (fit from the row group) */
#define RDM_XL       14                  /* left column (radios; rail: the boxes) */
#define RDM_XR       128                 /* right column (road: the boxes) */
#define RDM_WR       (RDM_W - RDM_FRAME - 2 - RDM_XR)
static int    g_rdm_panel = 1;
static BYTE  *g_rdm_dlg;
static void  *g_rdm_root;
static int    g_rdm_shown, g_rdm_kind;   /* kind shown: 1 road, 2 rail */
static DWORD  g_rdm_selid;               /* radio id last seen */
static int    g_rdm_tun_on = -1, g_rdm_bri_on = -1, g_rdm_en[2] = { -1, -1 };
static void  *g_rdm_why_w;               /* the reason line under the controls */
static void  *g_rdm_bgk[RDM_NLAY];       /* background raster per layout: (kind - 1) * 4 + why * 2 + floating */
static void  *g_rdm_tile;                /* the body tile (cSC3Buffer), kept for the rasters made later */
static int    g_rdm_lay = -1;            /* layout shown */
static int    g_rdm_flt = -1;            /* 1 floating, 0 docked, -1 not decided */
static LONG   g_rdm_pcw, g_rdm_pch;      /* client size and HUD factor the panel was placed at */
static double g_rdm_pf, g_rdm_lart = -2;
static LONG g_rdm_dl = -1, g_rdm_dt, g_rdm_dw, g_rdm_dh;   /* drawn rect of the last placement */
static double g_rdm_df = 1.0;
static LONG   g_rdm_plx = 0x7fffffff, g_rdm_ply;   /* native top-left last placed (a different one = the player dragged) */
static LONG   g_rdm_fx = 0x7fffffff, g_rdm_fy;     /* floating: drawn top-left the player chose (client px) */
static int    g_rdm_closed;              /* closed with the X for this tool */
static void  *g_rdm_tool;                /* the tool object the panel was shown for */
static volatile LONG g_rdm_untick_arm;   /* a forced build succeeded: untick once no multi-row build runs */
static char   g_rdm_why_t[160];
typedef const char *(__cdecl *RDM_BLOCKED)(int);
typedef void (__cdecl *RDM_SPSET)(int);
typedef int  (__cdecl *RDM_SPGET)(void);

static BYTE *rdm_sui(void) { return (BYTE *)GetModuleHandleA("SIMUI.DLL"); }
static void *rdm_fac(void) { BYTE *s = rdm_sui(); return s ? ((void *(__cdecl *)(void))(s + 0x85065))() : NULL; }
static DWORD rdm_col(int r, int g, int b) {
    BYTE *s = rdm_sui();
    void *cs = s ? ((void *(__cdecl *)(void))(s + 0x85039))() : NULL;
    return cs ? (ho_v(cs, 0x84, 3, (DWORD)r, (DWORD)g, (DWORD)b, 0, 0) & 0xffff) : 0;
}
static void rdm_spfn(RDM_SPSET *set, RDM_SPGET *get) {
    HMODULE n = GetModuleHandleA("sc3netmod.dll");
    *set = n ? (RDM_SPSET)GetProcAddress(n, "sc3_force_span_set") : NULL;
    *get = n ? (RDM_SPGET)GetProcAddress(n, "sc3_force_span_get") : NULL;
}
static const char *rdm_blocked(int k, int net) {   /* k 0 tunnel, 1 bridge; NULL = usable */
    HMODULE n = GetModuleHandleA("sc3netmod.dll");
    RDM_BLOCKED b = n ? (RDM_BLOCKED)GetProcAddress(n, k ? "sc3_force_bridge_blocked" : "sc3_force_tunnel_blocked") : NULL;
    return b ? b(net) : NULL;
}

/* ---- UNTICK: network manager vt+0xf0 (the drag build; mgr, a1, a2, net, cost, a5, pts, cnt, a8; ret 0x20) ---- */
static DWORD __fastcall rdm_drag_f0(BYTE *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5,
                                    DWORD pts, DWORD cnt, DWORD a8) {
    DWORD a[8], r;
    RDM_SPSET sset; RDM_SPGET sget;
    int mode = 0;
    (void)edx;
    a[0] = a1; a[1] = a2; a[2] = net; a[3] = cost; a[4] = a5; a[5] = pts; a[6] = cnt; a[7] = a8;
    if (g_rdm && g_rdm_untick && (net == 1 || net == 2)) {
        rdm_spfn(&sset, &sget);
        mode = sget ? sget() : 0;
        if (mode && rdm_blocked(mode - 1, (int)net)) mode = 0;   /* the block refuses (also an old sc3mp in a session) */
        if (mode && rdm_mp_applying() == 1) mode = 0;   /* MPFORCE: another mayor's drag applied here: our boxes stay */
    }
    r = rz_thiscall_ret(mgr, (void *)g_rdm_f0_orig, a, 8);
    if (mode && (r & 0xff)) {
        if (!g_rdm_untick_arm)
            logf("ROADPANEL> %s build ok with force %s on (%lu cells): boxes untick after the build", net == 2 ? "rail" : "road",
                 mode == 1 ? "tunnel" : "bridge", cnt);
        InterlockedExchange(&g_rdm_untick_arm, mode);
    } else if (mode)
        logf("ROADPANEL> %s build returned 0 with force %s on: boxes stay ticked", net == 2 ? "rail" : "road", mode == 1 ? "tunnel" : "bridge");
    return r;
}

static int rdm_exe_ok(void) {
    static const BYTE k_gendlg[] = { 0x56, 0x8b, 0xf1, 0xe8, 0x2d, 0xb6, 0xff, 0xff, 0x33, 0xc0 };
    static const BYTE k_bufc[]   = { 0x55, 0x8b, 0xec, 0x51, 0x51, 0x56, 0x8b, 0xf1, 0x57, 0x83 };
    static const BYTE k_bufd[]   = { 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0xc7, 0x06, 0xac, 0xa5 };
    static const BYTE k_rzwcm[]  = { 0x55, 0x8b, 0xec, 0x51, 0x83, 0x3d, 0x8c, 0xac, 0x4f, 0x00 };
    return (DWORD)GetModuleHandleA(NULL) == 0x400000 && !memcmp((void *)0x00444c61, k_gendlg, sizeof(k_gendlg)) &&
           !memcmp((void *)0x00487553, k_bufc, sizeof(k_bufc)) && !memcmp((void *)0x004875d1, k_bufd, sizeof(k_bufd)) &&
           !memcmp((void *)0x0047037b, k_rzwcm, sizeof(k_rzwcm)) && *(const BYTE *)0x004b4890 == 0xff;
}

/* the body tile (SYS.IXF 82b9b75b:e2b14588, cSC3Buffer ctor 0x00487553 / dtor 0x004875d1), our own reference */
static void *rdm_load_tile(void) {
    static const DWORD k_ids[2][2] = { { 0x82b9b75b, 0xe2b14588 }, { 0xe2b14588, 0x82b9b75b } };
    DWORD buf[2], ct[2], a[4];
    void *t = NULL;
    int k;
    for (k = 0; k < 2 && !t; k++) {
        ct[0] = 4; ct[1] = 0x10;
        a[0] = k_ids[k][0]; a[1] = k_ids[k][1]; a[2] = 0; a[3] = (DWORD)ct;
        buf[0] = buf[1] = 0;
        rz_thiscall_ret(buf, (void *)0x00487553, a, 4);
        if (buf[1]) { ho_v((void *)buf[1], 0x04, 0, 0, 0, 0, 0, 0); t = (void *)buf[1]; }
        rz_thiscall_ret(buf, (void *)0x004875d1, NULL, 0);
    }
    return t;
}

/* a raster of w x h: the body tile, the frame bands and a title plate th tall (compose_bg of sc3mp_ui.c, UI_STYLE.md
   "Bevels and shapes"). NULL on failure. */
static void *rdm_raster(BYTE *p, int w, int h, int th) {
    void *gfx, *R = NULL, *tile = g_rdm_tile;
    DWORD a[7], fmt[2], *fp;
    LONG tw, th0, x, y, r[4], d[4];
    int j;
    gfx = ((void *(__cdecl *)(void))(rdm_sui() + 0x85039))();
    if (!tile || !gfx) return NULL;
    ho_v(gfx, 0x14, 1, (DWORD)&R, 0, 0, 0, 0);
    if (!R) return NULL;
    fp = (DWORD *)ho_v(gfx, 0x28, 2, (DWORD)fmt, 0, 0, 0, 0);
    a[0] = (DWORD)w; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (ho_v(p, 0xf0, 1, 0x100000, 0, 0, 0, 0) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(rz_thiscall_ret(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) { ho_v(R, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    tw = (LONG)ho_v(tile, 0x38, 0, 0, 0, 0, 0, 0); th0 = (LONG)ho_v(tile, 0x3c, 0, 0, 0, 0, 0, 0);
    for (y = 0; tw > 0 && th0 > 0 && y < h; y += th0)
        for (x = 0; x < w; x += tw) {
            r[0] = 0; r[1] = 0; r[2] = tw; r[3] = th0; d[0] = x; d[1] = y; d[2] = x + tw; d[3] = y + th0;
            ho_v(R, 0x118, 4, (DWORD)tile, (DWORD)r, (DWORD)d, 0, 0);
        }
    {   DWORD cl = rdm_col(0x7b, 0x8a, 0xff);
        DWORD cs[4];
        static const int t0[4] = { 0, 1, 2, 7 }, t1[4] = { 1, 2, 7, 8 };
        cs[0] = rdm_col(0x84, 0x82, 0x84); cs[1] = rdm_col(0xff, 0xff, 0xff); cs[2] = rdm_col(0xc6, 0xc7, 0xff); cs[3] = cl;
#define RDM_FILL(x0, y0, x1, y1, c) (r[0] = (x0), r[1] = (y0), r[2] = (x1), r[3] = (y1), ho_v(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
        for (j = 0; j < 4; j++) {
            RDM_FILL(t0[j], t0[j], w - t0[j], t1[j], cs[j]);
            RDM_FILL(t0[j], h - t1[j], w - t0[j], h - t0[j], cs[j]);
            RDM_FILL(t0[j], t1[j], t1[j], h - t1[j], cs[j]);
            RDM_FILL(w - t1[j], t1[j], w - t0[j], h - t1[j], cs[j]);
        }
        RDM_FILL(RDM_FRAME, RDM_FRAME, w - RDM_FRAME, RDM_FRAME + th, rdm_col(0x7b, 0x92, 0xff));
        RDM_FILL(RDM_FRAME, RDM_FRAME + th, w - RDM_FRAME, RDM_FRAME + th + 1, cl);
#undef RDM_FILL
    }
    tbp_bevels(R);   /* TOOLPANEL: raised frames under its buttons (none for Road / Rail) */
    return R;
}

/* the bottom bar (SIMUI +0xa40ec) under the root, NULL when not found */
static BYTE *rdm_bar(void *rt) {
    BYTE *sui = rdm_sui();
    int budget = 400;
    BYTE *bar = (sui && rt) ? (BYTE *)rz_find_by_vt(rt, (DWORD)sui + 0xa40ec, 0, &budget) : NULL;
    return (bar && !IsBadReadPtr(bar, 0x180)) ? bar : NULL;
}

/* EMBEDDED background, w x h: the bar's filler strip (bar +0xac, source rect +0xd0: what FUN_10026841 tiles across the
   bar, row 0 = the art's top row) repeated across, then a recessed well like the console's info fields (dark line top /
   left, white bottom / right). Falls back to the body tile when the bar's filler cannot be read. NULL on failure. */
static void *rdm_raster_bar(BYTE *p, int w, int h, BYTE *bar) {
    void *gfx, *R = NULL, *src = NULL;
    DWORD a[7], fmt[2], *fp;
    LONG sr[4], r[4], d[4], x, sw, sh;
    gfx = ((void *(__cdecl *)(void))(rdm_sui() + 0x85039))();
    if (!gfx) return NULL;
    if (bar) {
        src = *(void **)(bar + 0xac);
        memcpy(sr, bar + 0xd0, sizeof(sr));
        if (!src || IsBadReadPtr(src, 0x40) || sr[2] - sr[0] <= 0 || sr[3] - sr[1] <= 0) src = NULL;
    }
    if (!src) { logf("ROADPANEL> embedded: the bar filler is not readable, the panel tile is used"); return rdm_raster(p, w, h, 0); }
    ho_v(gfx, 0x14, 1, (DWORD)&R, 0, 0, 0, 0);
    if (!R) return NULL;
    fp = (DWORD *)ho_v(gfx, 0x28, 2, (DWORD)fmt, 0, 0, 0, 0);
    a[0] = (DWORD)w; a[1] = (DWORD)h; a[2] = fp ? fp[0] : 0; a[3] = fp ? fp[1] : 0; a[4] = 0;
    a[5] = (ho_v(p, 0xf0, 1, 0x100000, 0, 0, 0, 0) & 0xff) ? 1 : 0; a[6] = 0;
    if (!fp || !(rz_thiscall_ret(R, (void *)(*(DWORD **)R)[0x0c / 4], a, 7) & 0xff)) { ho_v(R, 0x08, 0, 0, 0, 0, 0, 0); return NULL; }
    sw = sr[2] - sr[0]; if (sw > 16) sw = 16;   /* the strip is 16 px wide natively (HUDFIT may have widened the rect) */
    sh = sr[3] - sr[1]; if (sh > h) sh = h;
    for (x = 0; x < w; x += sw) {
        r[0] = sr[0]; r[1] = sr[1]; r[2] = sr[0] + sw; r[3] = sr[1] + sh; d[0] = x; d[1] = 0; d[2] = x + sw; d[3] = sh;
        ho_v(R, 0x118, 4, (DWORD)src, (DWORD)r, (DWORD)d, 0, 0);
    }
    {   DWORD dk = rdm_col(0x31, 0x34, 0x7b), lt = rdm_col(0xff, 0xff, 0xff);
        LONG y0 = 4, y1 = h - 3, x0 = 3, x1 = w - 3;
#define RDM_FILL(a0, b0, a1, b1, c) (r[0] = (a0), r[1] = (b0), r[2] = (a1), r[3] = (b1), ho_v(R, 0x7c, 3, (c), (DWORD)r, 0, 0, 0))
        RDM_FILL(x0, y0, x1, y0 + 1, dk); RDM_FILL(x0, y0, x0 + 1, y1, dk);
        RDM_FILL(x0, y1 - 1, x1, y1, lt); RDM_FILL(x1 - 1, y0, x1, y1, lt);
#undef RDM_FILL
    }
    tbp_bevels(R);   /* TOOLPANEL: raised frames under its buttons (none for Road / Rail) */
    logf("ROADPANEL> embedded background %d x %d from the bar filler (source [%ld %ld %ld %ld])", w, h, sr[0], sr[1], sr[2], sr[3]);
    return R;
}

static void *rdm_label_win(void *fac, BYTE *win, DWORD id, const char *text, int x, int y, int w, int h, DWORD colour, DWORD font) {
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

/* the radio group of mp_group with a free height (the group flows its options down, then into the next column) */
static int rdm_group(void *fac, void *win, DWORD gid, const DWORD *ids, const char **txt, int n, DWORD sel, int x, int y, int w, int h, DWORD col) {
    BYTE s[0x20];
    void *grp, *gw;
    LONG r[4];
    int ok = 0, i;
    ho_str(s, NULL);
    grp = (void *)ho_v(fac, 0x48, 3, gid, (DWORD)s, 0, 0, 0);
    ho_str_free(s);
    if (!grp) return 0;
    ho_v(grp, 0x24, 1, ho_v(fac, 0x14, 1, 0xf, 0, 0, 0, 0), 0, 0, 0, 0);
    ho_v(grp, 0x28, 2, 2, col, 0, 0, 0);
    ho_v(grp, 0x28, 2, 3, col, 0, 0, 0);
    ho_v(grp, 0x28, 2, 4, col, 0, 0, 0);
    ho_v(grp, 0x14, 2, 1, 0, 0, 0, 0);
    ho_v(grp, 0x14, 2, 8, 0, 0, 0, 0);
    ho_v(grp, 0x18, 2, 0, 0, 0, 0, 0);
    r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
    gw = (void *)ho_v(grp, 0x0c, 0, 0, 0, 0, 0, 0);
    ho_v(gw, 0xc4, 1, (DWORD)r, 0, 0, 0, 0);
    for (i = 0; i < n; i++) { ho_str(s, txt[i]); ho_v(grp, 0x38, 5, ids[i], (DWORD)s, 0, 0, 0); ho_str_free(s); }
    if (sel) ho_v(grp, 0x34, 1, sel, 0, 0, 0, 0);
    gw = (void *)ho_v(grp, 0x0c, 0, 0, 0, 0, 0, 0);
    ho_v(gw, 0xcc, 2, (DWORD)x, (DWORD)y, 0, 0, 0);
    gw = (void *)ho_v(grp, 0x0c, 0, 0, 0, 0, 0, 0);
    ok = (int)(ho_v(win, 0x34, 1, (DWORD)gw, 0, 0, 0, 0) & 0xff);
    if (!ok) ho_v(gw, 0x28, 0, 0, 0, 0, 0, 0);
    else {
        LONG *lr = (LONG *)((BYTE *)gw + 0x80);
        logf("ROADPANEL> width group rect [%ld %ld %ld %ld] (asked %d x %d)", lr[0], lr[1], lr[2], lr[3], w, h);
        ho_v(gw, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(lr[3] > y + h ? lr[3] : y + h), 0);
    }
    ho_v(grp, 0x08, 0, 0, 0, 0, 0, 0);
    return ok;
}

/* cGZWinGenDlg::GZOnCommand 0x00445022 calls the command callback for every child notification with no NULL test
   (measured 2026-12-06: a check box click jumped to 0 from 0x0044508e). Code 0x10 with a child of non-zero id is the
   child's click (GZOnCommand: id 0 would close the dialog itself): the close box. The other controls are polled. */
static void __cdecl rdm_cmd(DWORD cmd, DWORD win, void *ctx) {
    (void)ctx;
    __try {
        if (cmd == 0x10 && win && g_rdm_shown && tbp_cmd(ho_v((void *)win, 0xe8, 0, 0, 0, 0, 0, 0))) __leave;   /* TOOLPANEL buttons */
        if (cmd == 0x10 && win && ho_v((void *)win, 0xe8, 0, 0, 0, 0, 0, 0) == RDM_ID_CLOSE && g_rdm_shown) {
            g_rdm_closed = 1;
            logf("ROADPANEL> closed with the X (the tool keeps width %s, force mode as it is): TAB or picking a tool reopens it",
                 rdm_mode_name(0, g_rdm_mode));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}

/* layout metrics */
static int rdm_th(int flt) { return flt ? RDM_TITLEF : RDM_TITLE; }
static int rdm_body_y(int flt) { return RDM_FRAME + rdm_th(flt) + 1 + 6; }
static int rdm_emb(int flt) { return !flt && g_rdm_embed; }   /* the docked case is the embedded one */
static int rdm_height(int kind, int why, int flt) {
    int h = rdm_body_y(flt) + (kind == 1 ? 54 : 36) + (why ? 4 + 16 : 0) + RDM_FRAME + 2;
    if (rdm_emb(flt)) return g_rdm_eh;
    if (kind >= 3) return tbp_height_f();   /* TOOLPANEL */
    return h < RDM_MINH ? RDM_MINH : h;
}

/* EMBEDDED widths (native px). A box is as wide as the fit says its text needs, plus 3 % and 8 px. */
static int rdm_text_w(const char *t) { int n = t ? lstrlenA(t) : 0; return (int)(g_rdm_pc0 + g_rdm_ppc * n * 1.03 + 8.5); }
static int rdm_why_w(void) { return g_rdm_why_t[0] ? rdm_text_w(g_rdm_why_t) - (int)g_rdm_pc0 : 0; }
static int rdm_emb_width(int kind, int why) {
    if (kind >= 3) return tbp_width(1);   /* TOOLPANEL */
    {
    int r2 = RDM_EX + g_rdm_cbw[0] + RDM_ESP + g_rdm_cbw[1], r1 = kind == 1 ? RDM_EX + g_rdm_gw1 : 0;
    if (why) r2 += RDM_ESP + rdm_why_w();
    return (r1 > r2 ? r1 : r2) + RDM_EX;
    }
}
/* panelcost: the FLOATING Road / Rail window takes its width from its labels too (German "Tunnel erzwingen" ran past the
   edge at 236). Road: the force boxes start right of the longest width option; the window ends right of the widest box. */
static int rdm_flt_xr(void) {
    int es = ho_spanish(), i, m = 0, x;
    for (i = 0; i < 3; i++) { int n = rdm_text_w(rdm_mode_name(es, i)); if (n > m) m = n; }
    x = RDM_XL + m + 6;
    return x > RDM_XR ? x : RDM_XR;
}
static int rdm_flt_w(int kind) {
    int cb = g_rdm_cbw[0] > g_rdm_cbw[1] ? g_rdm_cbw[0] : g_rdm_cbw[1], w;
    if (cb <= 0) return RDM_W;
    w = (kind == 1 ? rdm_flt_xr() : RDM_XL) + cb + RDM_FRAME + 4;
    return w > RDM_W ? w : RDM_W;
}
static int rdm_width(int kind, int why, int flt) { return rdm_emb(flt) ? rdm_emb_width(kind, why) : kind >= 3 ? tbp_width(0) : rdm_flt_w(kind); }

/* EMBEDDED: the flow layout steps each new column by the WIDEST option so far (sc3_gzwin_flow_layout keeps local_10
   across columns), so a short option after a long one leaves a gap ("Allee" after "Strasse": 11 px). Put the options
   side by side in x order, each at the previous one's right end (the trailing spaces are the gap). Returns the right end. */
static LONG rdm_repack_row(BYTE *gw) {
    void *head, *nd;
    BYTE *ch[3];
    LONG xs[3], x = 0;
    int n = 0, g = 0, i, j;
    if (!gw || IsBadReadPtr(gw, 0xa4)) return 0;
    head = *(void **)(gw + 0x34);
    if (!head || IsBadReadPtr(head, 4)) return 0;
    for (nd = *(void **)head; nd && nd != head && g++ < 16 && n < 3; nd = *(void **)nd) {
        BYTE *c;
        if (IsBadReadPtr(nd, 0x0c)) break;
        c = *(BYTE **)((BYTE *)nd + 8);
        if (!c || IsBadReadPtr(c, 0xa4)) continue;
        ch[n] = c; xs[n] = ((LONG *)(c + 0x80))[0]; n++;
    }
    for (i = 0; i < n; i++) for (j = i + 1; j < n; j++)
        if (xs[j] < xs[i]) { LONG t = xs[i]; BYTE *tc = ch[i]; xs[i] = xs[j]; ch[i] = ch[j]; xs[j] = t; ch[j] = tc; }
    for (i = 0; i < n; i++) {
        LONG *l = (LONG *)(ch[i] + 0x80), w = l[2] - l[0];
        if (l[0] != x) ho_v(ch[i], 0xc8, 4, (DWORD)x, (DWORD)l[1], (DWORD)(x + w), (DWORD)l[3], 0);
        x += w;
    }
    return x;
}

/* EMBEDDED: measure the row group's option windows (each as wide as its text) and fit width = pc0 + ppc x letters */
static void rdm_measure_row(BYTE *gw, const char **names) {
    void *head, *nd;
    LONG right = 0, ws[3], xs[3];
    int n = 0, g = 0, i;
    if (!gw || IsBadReadPtr(gw, 0xa4)) return;
    head = *(void **)(gw + 0x34);
    if (head && !IsBadReadPtr(head, 4))
        for (nd = *(void **)head; nd && nd != head && g++ < 16; nd = *(void **)nd) {
            BYTE *c;
            LONG *l;
            if (IsBadReadPtr(nd, 0x0c)) break;
            c = *(BYTE **)((BYTE *)nd + 8);
            if (!c || IsBadReadPtr(c, 0xa4)) continue;
            l = (LONG *)(c + 0x80);
            if (l[2] > right) right = l[2];
            if (n < 3) { ws[n] = l[2] - l[0]; xs[n] = l[0]; }
            n++;
            logf("ROADPANEL> row option %d local [%ld %ld %ld %ld]", n, l[0], l[1], l[2], l[3]);
        }
    if (right > 0) g_rdm_gw1 = (int)right;
    {   LONG r2 = rdm_repack_row(gw);
        if (r2 > 0) { logf("ROADPANEL> row options packed side by side: %ld px (flow layout gave %d)", r2, g_rdm_gw1); g_rdm_gw1 = (int)r2; } }
    if (n == 3) {   /* least squares over the three options (the child list is front first: sort them by x) */
        double sx = 0, sy = 0, sxx = 0, sxy = 0, L[3];
        int j;
        for (i = 0; i < 3; i++) for (j = i + 1; j < 3; j++)
            if (xs[j] < xs[i]) { LONG t = xs[i]; xs[i] = xs[j]; xs[j] = t; t = ws[i]; ws[i] = ws[j]; ws[j] = t; }
        for (i = 0; i < 3; i++) { L[i] = lstrlenA(names[i]); sx += L[i]; sy += ws[i]; sxx += L[i] * L[i]; sxy += L[i] * ws[i]; }
        if (3 * sxx - sx * sx > 1) {
            double b = (3 * sxy - sx * sy) / (3 * sxx - sx * sx), a0 = (sy - b * sx) / 3;
            if (b > 3 && b < 12 && a0 > 0 && a0 < 40) { g_rdm_ppc = b; g_rdm_pc0 = a0; }
        }
    }
    logf("ROADPANEL> embedded row: group %d px wide, option width = %.1f + %.2f x letters", g_rdm_gw1, g_rdm_pc0, g_rdm_ppc);
}

static int rdm_build(void *rt) {
    BYTE *p;
    BYTE s[0x20];
    void *fac = rdm_fac();
    DWORD a = 0, txt, ids[3];
    const char *names[3];
    int es = ho_spanish(), y, n = 0;
    if (!rt || !fac || !rdm_exe_ok()) return 0;
    p = ((BYTE *(__cdecl *)(unsigned))0x004b4890)(0xdc);
    if (!p) return 0;
    memset(p, 0, 0xdc);
    rz_thiscall_ret(p, (void *)0x00444c61, &a, 1);
    if (*(DWORD *)p != 0x004d40b0) { logf("ROADMENU> panel vtable 0x%08lX, not the plain dialog: no panel", *(DWORD *)p); return 0; }
    ho_str(s, SC3TR(es, "resize.roadmenu_title", "Calles", "Roads"));
    ho_v(p, 0x10c, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
    ho_v(p + 0xa4, 0x54, 2, (DWORD)rdm_cmd, 0, 0, 0, 0);   /* cIGZWinGenDlg::SetCommandCallback(fn, ctx), as sc3mp_ui.c */
    if (!g_rdm_tile) g_rdm_tile = rdm_load_tile();
    {   int k; for (k = 0; k < RDM_NLAY; k++) g_rdm_bgk[k] = NULL; }
    /* Init needs a background before ChildAdd: the raster of the floating road layout */
    g_rdm_bgk[1] = rdm_raster(p, RDM_W, rdm_height(1, 0, 1), RDM_TITLEF);
    if (!g_rdm_bgk[1]) { logf("ROADMENU> panel background could not be made: no panel"); return 0; }
    *(void **)(p + 0xb4) = g_rdm_bgk[1]; *(DWORD *)(p + 0xd4) = 1;   /* style 1: blit the raster once (sc3mp_ui.c) */
    ho_v(p, 0xc8, 4, 0, 0, RDM_W, (DWORD)rdm_height(1, 0, 1), 0);
    if (!(ho_v(rt, 0x34, 1, (DWORD)p, 0, 0, 0, 0) & 0xff)) { logf("ROADMENU> root refused the panel"); return 0; }
    ho_v(p, 0x04, 0, 0, 0, 0, 0, 0);   /* our reference */
    g_rdm_dlg = p; g_rdm_root = rt;
    txt = rdm_col(0x31, 0x34, 0x7b);
    y = rdm_body_y(1);
    ids[0] = RDM_ID_ROAD; ids[1] = RDM_ID_AVE; ids[2] = RDM_ID_BLV;
    names[0] = rdm_mode_name(es, 0); names[1] = rdm_mode_name(es, 1); names[2] = rdm_mode_name(es, 2);
    n += rdm_group(fac, p, RDM_ID_GRP, ids, names, 3, ids[g_rdm_mode], RDM_XL, y, RDM_XR - RDM_XL - 4, 54, txt);
    n += mp_checkbox(fac, p, RDM_ID_TUN, SC3TR(es, "resize.roadmenu_tunnel", "Forzar t\xfanel", "Force tunnel"), 0, RDM_XR, y, RDM_WR, txt);
    n += mp_checkbox(fac, p, RDM_ID_BRI, SC3TR(es, "resize.roadmenu_bridge", "Forzar puente", "Force bridge"), 0, RDM_XR, y + 18, RDM_WR, txt);
    if (g_rdm_embed) {   /* EMBEDDED (roadpanel3): the same three widths as one row, shown only when embedded */
        DWORD ids2[3];
        char pad[3][64];
        const char *pn[3];
        int k;
        ids2[0] = RDM_ID_ROAD2; ids2[1] = RDM_ID_AVE2; ids2[2] = RDM_ID_BLV2;
        for (k = 0; k < 3; k++) {   /* the HUDOPT way to space a one-row group: trailing spaces (not after the last) */
            lstrcpynA(pad[k], names[k], 56);
            if (k < 2) lstrcatA(pad[k], "  ");
            pn[k] = pad[k];
        }
        if (mp_group(fac, p, RDM_ID_GRP2, ids2, pn, 3, ids2[g_rdm_mode], RDM_EX, 8, 420, txt)) {
            BYTE *gw2 = (BYTE *)mp_child(p, RDM_ID_GRP2);
            n++;
            rdm_measure_row(gw2, pn);
            if (gw2) {   /* the group's own rect ends at its last option (no hit area past it) */
                LONG *l = (LONG *)(gw2 + 0x80);
                ho_v(gw2, 0xc8, 4, (DWORD)l[0], (DWORD)l[1], (DWORD)(l[0] + g_rdm_gw1), (DWORD)l[3], 0);
                ho_v(gw2, 0xf4, 2, 1, 0, 0, 0, 0);
            }
        } else g_rdm_embed = 0;
        g_rdm_cbw[0] = rdm_text_w(SC3TR(es, "resize.roadmenu_tunnel", "Forzar t\xfanel", "Force tunnel"));
        g_rdm_cbw[1] = rdm_text_w(SC3TR(es, "resize.roadmenu_bridge", "Forzar puente", "Force bridge"));
        if (!g_rdm_embed) logf("ROADPANEL> embedded row group could not be made: the docked panel stays a window");
    }
    g_rdm_why_w = rdm_label_win(fac, p, RDM_ID_HDR, "", RDM_XL, y + 58, RDM_W - RDM_XL - RDM_FRAME - 4, 16, rdm_col(0x79, 0x7d, 0xb5), 0xf);
    g_rdm_why_t[0] = 0;
    rdm_label_win(fac, p, RDM_ID_TITLE, SC3TR(es, "resize.roadmenu_title", "Calles", "Roads"), RDM_FRAME + 8, RDM_FRAME + (RDM_TITLEF - 22) / 2,
                  RDM_W - 2 * RDM_FRAME - 16 - RDM_XW - 4, 22, rdm_col(0xde, 0xdf, 0xff), 0xd);
    n += mp_button(fac, p, RDM_ID_CLOSE, "X", RDM_W - RDM_FRAME - 4 - RDM_XDX - RDM_XW, RDM_FRAME + (RDM_TITLEF - 24) / 2 - RDM_XDY, RDM_XW, 24);
    n += tbp_build(fac, p, txt);   /* TOOLPANEL: the building / zone controls, hidden */
    g_rdm_selid = ids[g_rdm_mode];
    g_rdm_tun_on = g_rdm_bri_on = -1; g_rdm_en[0] = g_rdm_en[1] = -1;
    g_rdm_lay = -1; g_rdm_flt = -1;
    logf("ROADMENU> panel built: 0x%08lX, %d controls, width %d (round 2026-12-09 layout)", (DWORD)p, n, RDM_W);
    tbp_after_build();
    return 1;
}

static void rdm_show(int on) {
    if (!g_rdm_dlg) return;
    ho_v(g_rdm_dlg, 0xf4, 2, 1, on ? 1 : 0, 0, 0, 0);
    if (!on) {   /* hidden windows keep the mouse capture (memory project-mpwinclose-mainmenu-modal) */
        void *mgr = *(void **)(g_rdm_dlg + 4), *cap = mgr ? (void *)ho_v(mgr, 0x70, 0, 0, 0, 0, 0, 0) : NULL, *w = cap;
        int up;
        for (up = 0; w && up < 4 && !IsBadReadPtr(w, 0x40); up++, w = *(void **)((BYTE *)w + 0x3c))   /* parent +0x3c */
            if (w == (void *)g_rdm_dlg) { ho_v(mgr, 0x78, 0, 0, 0, 0, 0, 0); break; }
        ho_v(g_rdm_dlg, 0xf4, 2, 0x400, 0, 0, 0, 0);   /* no drag left running */
    }
    g_rdm_shown = on;
}

/* the client size: the game window's (the root rect follows a resize a few frames late, measured 1800 -> 1200) */
static void rdm_client(void *rt, LONG *cw, LONG *ch) {
    RECT c;
    if (g_hwnd && GetClientRect(g_hwnd, &c) && c.right > 0 && c.bottom > 0) { *cw = c.right; *ch = c.bottom; return; }
    {   LONG *rr = (LONG *)((BYTE *)rt + 0x80); *cw = rr[2] - rr[0]; *ch = rr[3] - rr[1]; }
}

/* the dialog factor DLGSCALE draws the panel with: min(HUD factor, cw / w, ch / h), 1 when DLGSCALE is off */
static double rdm_factor(LONG cw, LONG ch, LONG w, LONG h) {
    double f = (g_dlgscale && g_hs_ui > 1.0) ? g_hs_ui : 1.0;
    if (cw > 0 && f > (double)cw / w) f = (double)cw / w;
    if (ch > 0 && f > (double)ch / h) f = (double)ch / h;
    return f < 1.0 ? 1.0 : f;
}

/* DOCK rule (header): 1 = the panel fits left of the console art. *lart = the art's drawn left (-1 = no bar found) */
static int rdm_dock_fits(void *rt, LONG cw, LONG ch, double f, double *lart) {
    BYTE *bar = rdm_bar(rt);
    double hf = g_hs_ui > 1.0 ? g_hs_ui : 1.0, l;
    LONG *art;
    *lart = -1;
    if (!g_rdm_dockon || !bar || !(*(DWORD *)(bar + 0xa0) & 1)) return 0;
    art = (LONG *)(bar + 0x120);
    if (art[2] - art[0] <= 0) return 0;
    l = cw - (cw - art[0]) * hf;   /* HUDSCALE enlarges the bar about the client's bottom-right corner */
    *lart = l;
    (void)ch;
    return RDM_W * f + RDM_GAP * f <= l;
}

/* EMBEDDED rule (header): 1 = the panel fits in the bar left of the console art at the HUD factor. *lart as above. */
static int rdm_embed_fits(void *rt, LONG cw, LONG ch, int kind, int why, double *lart) {
    BYTE *bar = rdm_bar(rt);
    double hf = g_hs_ui > 1.0 ? g_hs_ui : 1.0;
    LONG *art, x, w = rdm_emb_width(kind, why);
    *lart = -1;
    if (!g_rdm_dockon || !bar || !(*(DWORD *)(bar + 0xa0) & 1)) return 0;
    art = (LONG *)(bar + 0x120);
    if (art[2] - art[0] <= 0 || art[3] - art[1] < 30) return 0;
    *lart = cw - (cw - art[0]) * hf;
    x = art[0] - RDM_EGAP - w;
    /* the bar re-docks a few frames after a resize (measured: 80 to 115 ms on the old rect; its right end is not the client's yet):
       -1 = not settled, decide later */
    if (art[3] < ch - 2 || art[3] > ch + 2 || art[2] > cw + 2) return -1;
    {   LONG *bb = (LONG *)(bar + 0x14);   /* BARSPAN: the bar spans the client once it has re-docked */
        static int logs;
        if (bb[2] < cw - 2 || bb[2] > cw + 2) {
            if (logs < 40) { logs++; logf("ROADPANEL> bar not re-docked yet: bar [%ld %ld %ld %ld], art [%ld %ld %ld %ld], client %ldx%ld",
                                          bb[0], bb[1], bb[2], bb[3], art[0], art[1], art[2], art[3], cw, ch); }
            return -1;
        } }
    if (x < ((LONG *)(bar + 0x14))[0]) return 0;            /* past the bar's left end (BARSPAN off) */
    return cw - (cw - x) * hf >= 0;
}

/* docked or embedded, whichever the switch says */
static int rdm_fits(void *rt, LONG cw, LONG ch, int kind, int why, double *lart) {
    if (g_rdm_embed) return rdm_embed_fits(rt, cw, ch, kind, why, lart);
    return rdm_dock_fits(rt, cw, ch, rdm_factor(cw, ch, RDM_W, rdm_height(kind, why, 0)), lart);
}

static void rdm_ini_pos(int save) {
    char p[MAX_PATH], v[16];
    ho_ini_path(p, sizeof(p));
    if (save) {
        wsprintfA(v, "%ld", g_rdm_fx); WritePrivateProfileStringA("roads", "panelx", v, p);
        wsprintfA(v, "%ld", g_rdm_fy); WritePrivateProfileStringA("roads", "panely", v, p);
        return;
    }
    {   LONG x = (LONG)GetPrivateProfileIntA("roads", "panelx", -99999, p), y = (LONG)GetPrivateProfileIntA("roads", "panely", -99999, p);
        if (x != -99999 && y != -99999) { g_rdm_fx = x; g_rdm_fy = y; logf("ROADPANEL> floating position from sc3resize.ini: drawn top-left (%ld,%ld)", x, y); } }
}

/* where the panel goes for the current layout: docked bottom-left, or floating at the player's spot / the round 2 spot */
static void rdm_place(void *rt) {
    BYTE *sui = rdm_sui();
    LONG x, y, w = g_rdm_fw, h, cw, ch, dl, dt;
    double f, hf = g_hs_ui > 1.0 ? g_hs_ui : 1.0, dw, dh;
    rdm_client(rt, &cw, &ch);
    h = g_rdm_lay >= 0 ? rdm_height((g_rdm_lay >> 2) + 1, (g_rdm_lay >> 1) & 1, g_rdm_lay & 1) : rdm_height(1, 0, 1);
    if (rdm_emb(g_rdm_flt) && g_rdm_lay >= 0) {   /* EMBEDDED: native spot in the bar, HUDSCALE draws it with the bar */
        BYTE *bar = rdm_bar(rt);
        LONG *art = bar ? (LONG *)(bar + 0x120) : NULL;
        w = rdm_emb_width((g_rdm_lay >> 2) + 1, (g_rdm_lay >> 1) & 1);
        if (art && art[2] - art[0] > 0) { x = art[0] - RDM_EGAP - w; y = art[1]; }
        else { x = 0; y = ch - h; }
        ho_v(g_rdm_dlg, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + h), 0);
        g_rdm_plx = x; g_rdm_ply = y;
        g_rdm_dl = (LONG)(cw - (cw - x) * hf + 0.5); g_rdm_dt = (LONG)(ch - (ch - y) * hf + 0.5);
        g_rdm_dw = (LONG)(w * hf + 0.5); g_rdm_dh = (LONG)(h * hf + 0.5); g_rdm_df = hf;
        g_rdm_pcw = cw; g_rdm_pch = ch; g_rdm_pf = g_hs_ui;
        logf("ROADPANEL> embedded in the bar at native [%ld %ld %ld %ld], drawn [%ld %ld %ld %ld] (client %ldx%ld, HUD factor %.2f, "
             "console art native left %ld)", x, y, x + w, y + h, g_rdm_dl, g_rdm_dt, g_rdm_dl + g_rdm_dw, g_rdm_dt + g_rdm_dh, cw, ch, hf,
             art ? art[0] : -1);
        return;
    }
    f = rdm_factor(cw, ch, w, h);
    dw = w * f; dh = h * f;
    if (!g_rdm_flt) { dl = 0; dt = (LONG)(ch - dh + 0.5); }
    else if (g_rdm_fx != 0x7fffffff) { dl = g_rdm_fx; dt = g_rdm_fy; }
    else {   /* round 2 spot: left of the side panel's flyout column, at the Transporte button's height */
        int budget = 400;
        BYTE *side = sui ? (BYTE *)rz_find_by_vt(rt, (DWORD)sui + 0xa9834, 0, &budget) : NULL;
        double right, top;
        if (side && !IsBadReadPtr(side, 0x24)) {
            LONG *sr = (LONG *)(side + 0x14);
            right = cw - (cw - sr[0]) * hf - 44.0 * hf;   /* the flyout column is 36 px wide left of the panel */
            top = (sr[1] + 60) * hf;
        } else { right = cw - 120.0 * hf; top = 60.0 * hf; }
        dl = (LONG)(right - dw + 0.5); dt = (LONG)(top + 0.5);
    }
    if (dl + dw > cw) dl = (LONG)(cw - dw);
    if (dt + dh > ch) dt = (LONG)(ch - dh);
    if (dl < 0) dl = 0;
    if (dt < 0) dt = 0;
    /* DLGSCALE enlarges about the native rect's centre: native = drawn centre -/+ w / 2 */
    x = (LONG)(dl + dw / 2.0 - w / 2.0 + 0.5);
    y = (LONG)(dt + dh / 2.0 - h / 2.0 + 0.5);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > cw) x = cw - w;
    if (y + h > ch) y = ch - h;
    ho_v(g_rdm_dlg, 0xc8, 4, (DWORD)x, (DWORD)y, (DWORD)(x + w), (DWORD)(y + h), 0);
    g_rdm_plx = x; g_rdm_ply = y;
    g_rdm_dl = dl; g_rdm_dt = dt; g_rdm_dw = (LONG)(dw + 0.5); g_rdm_dh = (LONG)(dh + 0.5); g_rdm_df = f;
    g_rdm_pcw = cw; g_rdm_pch = ch; g_rdm_pf = g_hs_ui;
    logf("ROADPANEL> %s at native [%ld %ld %ld %ld], drawn [%ld %ld %.0f %.0f] (client %ldx%ld, dialog factor %.2f)",
         g_rdm_flt ? "floating" : "docked", x, y, x + w, y + h, dl, dt, dl + dw, dt + dh, cw, ch, f);
}
/* rz_dialogs_poll: the panel places itself */
static int rdm_is_panel(void *c) { return c && c == (void *)g_rdm_dlg; }

/* controls, title, close box, drag flag, raster and height for the tool kind, the reason line and docked / floating */
static int g_rdm_bgw[RDM_NLAY], g_rdm_bgh[RDM_NLAY];   /* size of each cached background */
static void rdm_layout(void *rt, int kind, int why, int flt) {
    int lay = (kind - 1) * 4 + (why ? 2 : 0) + (flt ? 1 : 0), th = rdm_th(flt), y = rdm_body_y(flt), h, w, emb = rdm_emb(flt);
    void *c;
    if (lay == g_rdm_lay || !g_rdm_dlg) return;
    g_rdm_lay = lay;
    if (emb) {   /* EMBEDDED: as tall as the console art */
        BYTE *bar = rdm_bar(rt);
        LONG *art = bar ? (LONG *)(bar + 0x120) : NULL;
        if (art && art[3] - art[1] >= 30 && art[3] - art[1] < 80) g_rdm_eh = (int)(art[3] - art[1]);
    }
    h = rdm_height(kind, why, flt); w = rdm_width(kind, why, flt);
    if (!emb) g_rdm_fw = w;   /* TOOLPANEL: a building kind's floating window may be wider than RDM_W */
    tbp_plan(kind, emb, w, h);   /* TOOLPANEL: control rects + button frames (nothing for Road / Rail) */
    if (kind >= 3 && g_rdm_bgk[lay]) {   /* TOOLPANEL: each context draws its own frames: a new raster, the old one released once replaced */
        void *old = g_rdm_bgk[lay], *nr = emb ? rdm_raster_bar(g_rdm_dlg, w, h, rdm_bar(rt)) : rdm_raster(g_rdm_dlg, w, h, th);
        if (nr) {
            g_rdm_bgk[lay] = nr; g_rdm_bgw[lay] = w; g_rdm_bgh[lay] = h;
            *(void **)(g_rdm_dlg + 0xb4) = nr; *(DWORD *)(g_rdm_dlg + 0xd4) = 1;
            ho_v(old, 0x08, 0, 0, 0, 0, 0, 0);
        }
    }
    if (g_rdm_bgk[lay] && (g_rdm_bgw[lay] != w || g_rdm_bgh[lay] != h)) {   /* a different size (reason text, bar height) */
        void *old = g_rdm_bgk[lay];
        g_rdm_bgk[lay] = NULL;
        if (*(void **)(g_rdm_dlg + 0xb4) != old) ho_v(old, 0x08, 0, 0, 0, 0, 0, 0);
    }
    if (!g_rdm_bgk[lay]) {
        g_rdm_bgk[lay] = emb ? rdm_raster_bar(g_rdm_dlg, w, h, rdm_bar(rt)) : rdm_raster(g_rdm_dlg, w, h, th);
        g_rdm_bgw[lay] = w; g_rdm_bgh[lay] = h;
    }
    if (g_rdm_bgk[lay]) { *(void **)(g_rdm_dlg + 0xb4) = g_rdm_bgk[lay]; *(DWORD *)(g_rdm_dlg + 0xd4) = 1; }
    if ((c = mp_child(g_rdm_dlg, RDM_ID_GRP)) != NULL) ho_v(c, 0xf4, 2, 1, kind == 1 && !emb ? 1 : 0, 0, 0, 0);   /* widths: road only */
    if ((c = mp_child(g_rdm_dlg, RDM_ID_GRP2)) != NULL) ho_v(c, 0xf4, 2, 1, kind == 1 && emb ? 1 : 0, 0, 0, 0);
    if (g_rdm_why_w) ho_v(g_rdm_why_w, 0xf4, 2, 1, why ? 1 : 0, 0, 0, 0);
    if ((c = mp_child(g_rdm_dlg, RDM_ID_TITLE)) != NULL) ho_v(c, 0xf4, 2, 1, emb ? 0 : 1, 0, 0, 0);
    mp_vis(mp_child(g_rdm_dlg, RDM_ID_TUN), kind <= 2);   /* TOOLPANEL: the force boxes belong to Road / Rail */
    mp_vis(mp_child(g_rdm_dlg, RDM_ID_BRI), kind <= 2);
    tbp_layout(kind, emb, w, h);
    if (kind >= 3) {   /* TOOLPANEL: its controls are placed; the title stays for the floating window */
        mp_move(g_rdm_dlg, RDM_ID_TITLE, RDM_FRAME + 8, RDM_FRAME + (th - 22) / 2);
    } else if (emb) {
        /* rows: 18 px controls, two rows split the well evenly; rail: one row in the middle */
        int y1 = (h - 36 - 4) / 3 + 3, y2 = h - 3 - (h - 36 - 4) / 3 - 18, yr = (h - 18) / 2 + 1, xb, yb;
        LONG *l;
        mp_move(g_rdm_dlg, RDM_ID_GRP2, RDM_EX, y1);
        rdm_repack_row((BYTE *)mp_child(g_rdm_dlg, RDM_ID_GRP2));   /* in case the group laid itself out again */
        yb = kind == 1 ? y2 : yr;
        xb = RDM_EX;
        {   static const DWORD k_box[2] = { RDM_ID_TUN, RDM_ID_BRI };
            int k;
            for (k = 0; k < 2; k++) {
                BYTE *cb = (BYTE *)mp_child(g_rdm_dlg, k_box[k]);
                if (cb && !IsBadReadPtr(cb, 0xa4)) {
                    l = (LONG *)(cb + 0x80);
                    ho_v(cb, 0xc8, 4, (DWORD)xb, (DWORD)yb, (DWORD)(xb + g_rdm_cbw[k]), (DWORD)(yb + (l[3] - l[1])), 0);
                }
                xb += g_rdm_cbw[k] + RDM_ESP;
            }
        }
        if (g_rdm_why_w) {
            BYTE *hw = (BYTE *)g_rdm_why_w;
            ho_v(hw, 0xc8, 4, (DWORD)xb, (DWORD)(yb + 1), (DWORD)(xb + rdm_why_w()), (DWORD)(yb + 17), 0);
        }
    } else {
        mp_move(g_rdm_dlg, RDM_ID_GRP, RDM_XL, y);
        {   static const DWORD k_box[2] = { RDM_ID_TUN, RDM_ID_BRI };
            int k;
            for (k = 0; k < 2; k++) {   /* the floating / docked window width (the embedded one may have changed it) */
                BYTE *cb = (BYTE *)mp_child(g_rdm_dlg, k_box[k]);
                int bx = kind == 1 ? rdm_flt_xr() : RDM_XL, by = y + 18 * k;
                if (cb && !IsBadReadPtr(cb, 0xa4)) {
                    LONG *l = (LONG *)(cb + 0x80);
                    ho_v(cb, 0xc8, 4, (DWORD)bx, (DWORD)by, (DWORD)(bx + (g_rdm_cbw[k] > 0 ? g_rdm_cbw[k] : RDM_WR)), (DWORD)(by + (l[3] - l[1])), 0);
                }
            }
        }
        if (g_rdm_why_w) {
            BYTE *hw = (BYTE *)g_rdm_why_w;
            LONG yh = y + (kind == 1 ? 54 : 36) + 4;
            ho_v(hw, 0xc8, 4, (DWORD)RDM_XL, (DWORD)yh, (DWORD)(w - RDM_FRAME - 4), (DWORD)(yh + 16), 0);
        }
        mp_move(g_rdm_dlg, RDM_ID_TITLE, RDM_FRAME + 8, RDM_FRAME + (th - 22) / 2);
    }
    mp_move(g_rdm_dlg, RDM_ID_CLOSE, w - RDM_FRAME - 4 - RDM_XDX - RDM_XW, RDM_FRAME + (th - 24) / 2 - RDM_XDY);
    if ((c = mp_child(g_rdm_dlg, RDM_ID_CLOSE)) != NULL) ho_v(c, 0xf4, 2, 1, flt ? 1 : 0, 0, 0, 0);
    ho_v(g_rdm_dlg, 0xf4, 2, 0x100, 0, 0, 0, 0);   /* not the game's drag (a press on the title lands on its label): rdm_mouse drags */
    {   LONG *l = (LONG *)(g_rdm_dlg + 0x80); ho_v(g_rdm_dlg, 0xc8, 4, (DWORD)l[0], (DWORD)l[1], (DWORD)(l[0] + w), (DWORD)(l[1] + h), 0); }
    /* the visible width group shows the current width (no stale pick read as a click) */
    {   void *o = NULL;
        DWORD gid = emb ? RDM_ID_GRP2 : RDM_ID_GRP;
        DWORD want = emb ? (g_rdm_mode == 1 ? RDM_ID_AVE2 : g_rdm_mode == 2 ? RDM_ID_BLV2 : RDM_ID_ROAD2)
                         : (g_rdm_mode == 1 ? RDM_ID_AVE : g_rdm_mode == 2 ? RDM_ID_BLV : RDM_ID_ROAD);
        if (kind == 1 && (ho_v(g_rdm_dlg, 0x80, 3, gid, 0xa1336cc0, (DWORD)&o, 0, 0) & 0xff) && o) {
            ho_v(o, 0x34, 1, want, 0, 0, 0, 0);
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
        }
        g_rdm_selid = want;
    }
    rdm_place(rt);
    ho_v(g_rdm_dlg, 0x154, 0, 0, 0, 0, 0, 0);
    logf("ROADPANEL> layout %s, %s, %s: %d x %d", kind == 1 ? "road" : kind == 2 ? "rail" : kind == 3 ? "building (toolpanel)" : "zone (toolpanel)", why ? "reason line" : "no reason line",
         emb ? "embedded in the bar (no title, no X, no drag)" : flt ? "floating (title 32, X, drag)" : "docked (title 22)", w, h);
}

/* rz_wndproc, game thread, before the game (and DLGSCALE's mouse map) sees the message: the floating panel drags by its
   title bar. The game's own dialog drag (flag 0x100, cGZWinGenDlg::GZOnMouseDownL 0x004450d1) is not used: a press on
   the title lands on the title label child, not on the dialog, so it never started (measured: two posted drags, the
   panel did not move). Here a left press inside the DRAWN title band (client px, left of the close box) starts the drag,
   moves re-place the panel by the cursor's distance, the release keeps the spot (session + sc3resize.ini). The three
   messages of a drag are swallowed (the city under the panel gets no press). 1 = taken. */
static int  g_rdm_drag;                  /* 1 while the title is held */
static LONG g_rdm_dq[2], g_rdm_d0[2];    /* press point, drawn top-left at the press */
static void rdm_place(void *rt);
static int rdm_mouse(UINT m, WPARAM wp, LPARAM lp) {
    LONG qx = (LONG)(short)LOWORD(lp), qy = (LONG)(short)HIWORD(lp);
    (void)wp;
    if (g_rdm_drag) {
        if (m == WM_MOUSEMOVE || m == WM_LBUTTONUP) {
            __try {
                g_rdm_fx = g_rdm_d0[0] + (qx - g_rdm_dq[0]);
                g_rdm_fy = g_rdm_d0[1] + (qy - g_rdm_dq[1]);
                if (g_rdm_dlg && g_rdm_root) rdm_place(g_rdm_root);
                if (m == WM_LBUTTONUP) {
                    g_rdm_drag = 0;
                    if (GetCapture() == g_hwnd) ReleaseCapture();
                    g_rdm_fx = g_rdm_dl; g_rdm_fy = g_rdm_dt;   /* as clamped */
                    rdm_ini_pos(1);
                    logf("ROADPANEL> dragged by the title bar to drawn top-left (%ld,%ld): kept (session, sc3resize.ini [roads] panelx / panely)",
                         g_rdm_fx, g_rdm_fy);
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) { g_rdm_drag = 0; }
            return 1;
        }
        return 0;
    }
    if (m != WM_LBUTTONDOWN || !g_rdm_dlg || !g_rdm_shown || g_rdm_flt != 1 || g_rdm_dl < 0) return 0;
    if (qx < g_rdm_dl || qx >= g_rdm_dl + g_rdm_dw || qy < g_rdm_dt || qy >= g_rdm_dt + (LONG)((RDM_FRAME + RDM_TITLEF) * g_rdm_df)) return 0;
    if (qx >= g_rdm_dl + (LONG)((g_rdm_fw - RDM_FRAME - 4 - RDM_XDX - RDM_XW) * g_rdm_df)) return 0;   /* the close box */
    g_rdm_drag = 1;
    g_rdm_dq[0] = qx; g_rdm_dq[1] = qy; g_rdm_d0[0] = g_rdm_dl; g_rdm_d0[1] = g_rdm_dt;
    if (g_hwnd) SetCapture(g_hwnd);
    logf("ROADPANEL> title bar pressed at (%ld,%ld): dragging", qx, qy);
    return 1;
}

/* TAB on a closed panel (Road or Rail tool) reopens it; called by rdm_key. 1 = taken. */
static int rdm_tab_reopen(BYTE *t) {
    if (!g_rdm_closed || !g_rdm_panel || !t || t != (BYTE *)g_rdm_tool) return 0;
    g_rdm_closed = 0;
    logf("ROADPANEL> TAB: panel reopened (width unchanged)");
    return 1;
}

/* the HUD pass, game thread, every frame */
static void rdm_tick(void) {
    BYTE *t, *view;
    int kind = 0, es;
    RDM_SPSET sset; RDM_SPGET sget;
    void *rt, *o;
    static int busy, posread;
    if (((!g_rdm || !g_rdm_nt) && !tbp_on()) || busy) return;   /* ChildAdd / Show paint, and the paint runs this pass */
    busy = 1;
    __try {
        /* UNTICK: after the build that armed it, once no multi-row build is running */
        if (g_rdm_untick_arm && !g_rdm_inb) {
            LONG m = InterlockedExchange(&g_rdm_untick_arm, 0);
            rdm_spfn(&sset, &sget);
            if (sset && sget && sget() == m) {
                sset(0);
                logf("ROADPANEL> force %s unticked after the build (sc3_force_span_set(0))", m == 1 ? "tunnel" : "bridge");
            }
        }
        if (!g_rdm_panel) __leave;
        t = rp_cur_tool(&view);
        if (t && !IsBadReadPtr(t, 4)) {
            if (g_rdm && g_rdm_nt && *(DWORD *)t == (DWORD)g_rdm_nt + 0x2bef8) kind = 1;
            else if (g_rdm && g_rdm_nt && *(DWORD *)t == (DWORD)g_rdm_nt + 0x2c048) kind = 2;
            else {   /* TOOLPANEL: a building or the airport / seaport zone tool; a new context lays the panel out again */
                int chg = 0;
                kind = tbp_kind(t, &chg);
                if (kind && chg && g_rdm_shown && kind == g_rdm_kind) {
                    LONG cw, ch; double la;
                    rdm_client(rz_ui_root(), &cw, &ch);
                    g_rdm_lay = -1;
                    g_rdm_flt = rdm_fits(rz_ui_root(), cw, ch, kind, 0, &la) == 1 ? 0 : 1;
                    g_rdm_lart = la;
                }
            }
        }
        if (!kind || (void *)t != g_rdm_tool) {   /* another tool, or the tool picked again: a closed panel comes back */
            if (g_rdm_closed) logf("ROADPANEL> tool changed: the closed panel will show again");
            g_rdm_closed = 0;
            g_rdm_tool = kind ? (void *)t : NULL;
        }
        if (!kind || g_rdm_closed) { if (g_rdm_shown) rdm_show(0); __leave; }
        rt = rz_ui_root();
        if (g_rdm_dlg && (rt != g_rdm_root || !rz_win_alive(g_rdm_dlg))) { g_rdm_dlg = NULL; g_rdm_shown = 0; }   /* a new root */
        if (!g_rdm_dlg && !rdm_build(rt)) { g_rdm_panel = 0; logf("ROADMENU> panel could not be built: off"); __leave; }
        if (!posread) { posread = 1; rdm_ini_pos(0); }
        es = ho_spanish();
        if (!g_rdm_shown || kind != g_rdm_kind) {
            void *tl = mp_child(g_rdm_dlg, RDM_ID_TITLE);
            BYTE s2[0x20];
            {   char tt[96];   /* round 4: the road title names the key */
                lstrcpynA(tt, kind == 1 ? SC3TR(es, "resize.roadmenu_title", "Calles", "Roads") : kind == 2 ? SC3TR(es, "resize.roadmenu_title_rail", "Ví" "as", "Rail")
                              : kind == 3 ? SC3TR(es, "resize.tbp_title_bld", "Edificio", "Building") : SC3TR(es, "resize.tbp_title_zone", "Zona", "Zone"), 80);
                if (kind == 1 && g_rdm_tab) lstrcatA(tt, " (TAB)");
                ho_str(s2, tt); }
            if (tl) ho_v(tl, 0x10c, 1, (DWORD)s2, 0, 0, 0, 0);
            ho_v(g_rdm_dlg, 0x10c, 1, (DWORD)s2, 0, 0, 0, 0);
            ho_str_free(s2);
            g_rdm_kind = kind;
            g_rdm_lay = -1;
            {   LONG cw, ch; double la;
                rdm_client(rt, &cw, &ch);
                g_rdm_flt = rdm_fits(rt, cw, ch, kind, g_rdm_why_t[0] != 0, &la) == 1 ? 0 : 1;   /* not settled: float first */
                g_rdm_lart = la; }
            rdm_layout(rt, kind, g_rdm_why_t[0] != 0, g_rdm_flt);
            rdm_show(1);
            ho_v(g_rdm_dlg, 0x50, 0, 0, 0, 0, 0, 0);   /* PullToFront */
            ho_v(g_rdm_dlg, 0x154, 0, 0, 0, 0, 0, 0);
            logf("ROADMENU> panel shown for the %s tool", kind == 1 ? "road" : kind == 2 ? "rail" : kind == 3 ? "building" : "zone");
        }
        /* width (the embedded layout reads its one-row group, ids RDM_ID_ROAD2.., the same order) */
        o = NULL;
        {   int emb = rdm_emb(g_rdm_flt);
            DWORD gid = emb ? RDM_ID_GRP2 : RDM_ID_GRP, d = emb ? RDM_ID_ROAD2 - RDM_ID_ROAD : 0;
            if (kind == 1 && (ho_v(g_rdm_dlg, 0x80, 3, gid, 0xa1336cc0, (DWORD)&o, 0, 0) & 0xff) && o) {
                DWORD id = ho_v(o, 0x30, 0, 0, 0, 0, 0, 0);
                DWORD want = (g_rdm_mode == 1 ? RDM_ID_AVE : g_rdm_mode == 2 ? RDM_ID_BLV : RDM_ID_ROAD) + d;
                if (id != g_rdm_selid && (id == RDM_ID_ROAD + d || id == RDM_ID_AVE + d || id == RDM_ID_BLV + d)) {   /* a click on the row */
                    g_rdm_selid = id;
                    id -= d;
                    InterlockedExchange(&g_rdm_mode, id == RDM_ID_AVE ? 1 : id == RDM_ID_BLV ? 2 : 0);
                    logf("ROADMENU> width picked: %s%s", rdm_mode_name(0, g_rdm_mode), emb ? " (embedded row)" : "");
                    g_rdm_path = NULL;
                    __try { ph_repost(t); } __except (EXCEPTION_EXECUTE_HANDLER) { }
                } else if (want != g_rdm_selid) {   /* round 4: TAB changed it, the row follows */
                    void *gw = mp_child(g_rdm_dlg, gid);
                    ho_v(o, 0x34, 1, want, 0, 0, 0, 0);
                    g_rdm_selid = want;
                    if (gw) ho_v(gw, 0x154, 0, 0, 0, 0, 0, 0);
                }
                ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
            } }
        /* force tunnel / bridge */
        rdm_spfn(&sset, &sget);
        {   int cur = sget ? sget() : 0, k;
            DWORD idk[2]; int *last[2];
            const char *why[2];
            /* forcetunnel / forcebridge: NULL = usable, else a reason in the game's language. net 1 road, 2 rail */
            why[0] = kind <= 2 ? rdm_blocked(0, kind) : NULL; why[1] = kind <= 2 ? rdm_blocked(1, kind) : NULL;
            if ((!sset || !sget) && kind <= 2) why[0] = why[1] = SC3TR(ho_spanish(), "resize.roadmenu_noforce", "T\xfanel y puente forzados: no instalados", "Forced tunnel and bridge: not installed");
            {   const char *w = why[0] ? why[0] : why[1] ? why[1] : "";
                if (g_rdm_why_w && lstrcmpA(w, g_rdm_why_t)) {
                    BYTE s2[0x20];
                    lstrcpynA(g_rdm_why_t, w, sizeof(g_rdm_why_t));
                    if (rdm_emb(g_rdm_flt)) g_rdm_lay = -1;   /* EMBEDDED: the width follows the reason's length */
                    ho_str(s2, g_rdm_why_t); ho_v(g_rdm_why_w, 0x10c, 1, (DWORD)s2, 0, 0, 0, 0); ho_str_free(s2);
                    ho_v(g_rdm_why_w, 0x154, 0, 0, 0, 0, 0, 0);
                    if (w[0]) logf("ROADMENU> force boxes: %s", w);
                }
                /* the client size or the factor changed: dock again if it fits now, else float */
                /* the client size or the factor changed, or every 15th frame (the bar re-docks a few frames after a
                   resize): dock again if it fits now, else float */
                {   LONG cw, ch;
                    static int every;
                    rdm_client(rt, &cw, &ch);
                    if (g_rdm_embed) {   /* EMBEDDED: decide once the client, the HUD factor, the bar and its art have held still
                                            200 ms (after a resize the bar rect, then the art, then the factor follow one by one,
                                            measured 60 to 115 ms apart: each step alone gave a wrong spot or a 0.1 s float) */
                        static DWORD sig0, t0;
                        BYTE *bar = rdm_bar(rt);
                        DWORD sig = (DWORD)cw * 2654435761u ^ (DWORD)ch * 40503u ^ (DWORD)(g_hs_ui * 1000.0) * 97u;
                        int q;
                        if (bar) for (q = 0; q < 4; q++)
                            sig = (sig ^ (DWORD)((LONG *)(bar + 0x14))[q] ^ ((DWORD)((LONG *)(bar + 0x120))[q] << 11)) * 16777619u;
                        if (sig != sig0) { sig0 = sig; t0 = GetTickCount(); goto rdm_wait; }
                        if (GetTickCount() - t0 < 200) goto rdm_wait;
                    }
                    if (cw != g_rdm_pcw || ch != g_rdm_pch || g_hs_ui != g_rdm_pf || ++every >= 15) {
                        double la;
                        int fit = rdm_fits(rt, cw, ch, kind, w[0] != 0, &la), nf = fit == 1 ? 0 : 1;
                        every = 0;
                        if (nf != g_rdm_flt || cw != g_rdm_pcw || ch != g_rdm_pch || g_hs_ui != g_rdm_pf || (LONG)la != (LONG)g_rdm_lart) {
                            logf("ROADPANEL> client %ldx%ld, HUD factor %.2f, console art drawn from x %.0f: %s", cw, ch, g_hs_ui, la,
                                 nf ? "floating" : g_rdm_embed ? "embedded" : "docked");
                            g_rdm_lart = la;
                            if (nf != g_rdm_flt) { g_rdm_flt = nf; g_rdm_lay = -1; }
                            else if (g_rdm_lay >= 0) rdm_place(rt);
                        }
                    } }
            rdm_wait:
                rdm_layout(rt, kind, w[0] != 0, g_rdm_flt); }
            idk[0] = RDM_ID_TUN; idk[1] = RDM_ID_BRI; last[0] = &g_rdm_tun_on; last[1] = &g_rdm_bri_on;
            if (kind >= 3) tbp_tick(t);   /* TOOLPANEL: its boxes, the rotation caption, the look label */
            for (k = 0; kind <= 2 && k < 2; k++) {
                void *cb = NULL, *cw = mp_child(g_rdm_dlg, idk[k]);
                int on;
                if (cw) ho_v(cw, 0xf4, 2, 2, why[k] ? 0 : 1, 0, 0, 0);   /* greyed: no export, or the stream says why not */
                if (!(ho_v(g_rdm_dlg, 0x80, 3, idk[k], 0x8810, (DWORD)&cb, 0, 0) & 0xff) || !cb) continue;
                if ((why[k] ? 0 : 1) != g_rdm_en[k]) {   /* greyed text */
                    DWORD c = why[k] ? rdm_col(0x9c, 0x9e, 0xc6) : rdm_col(0x31, 0x34, 0x7b);
                    g_rdm_en[k] = why[k] ? 0 : 1;
                    ho_v(cb, 0x64, 2, 0, c, 0, 0, 0); ho_v(cb, 0x64, 2, 2, c, 0, 0, 0); ho_v(cb, 0x64, 2, 4, c, 0, 0, 0);
                    if (cw) ho_v(cw, 0x154, 0, 0, 0, 0, 0, 0);
                    if (!g_rdm_en[k]) logf("ROADMENU> force %s greyed: %s", k ? "bridge" : "tunnel", why[k]);
                }
                on = (ho_v(cb, 0x38, 0, 0, 0, 0, 0, 0) & 0xff) ? 1 : 0;
                if (*last[k] >= 0 && on != *last[k] && sset && !why[k]) {   /* the player clicked it */
                    sset(on ? k + 1 : 0);
                    InterlockedExchange(&g_rdm_untick_arm, 0);   /* a new pick: nothing pending from an older build */
                    logf("ROADMENU> force %s %s: sc3_force_span_set(%d)", k ? "bridge" : "tunnel", on ? "on" : "off", on ? k + 1 : 0);
                    cur = sget ? sget() : 0;
                }
                {   int want = cur == k + 1;   /* follow the shared state (the other box, F9, env, the untick) */
                    if (want != on) { ho_v(cb, 0x34, 1, (DWORD)want, 0, 0, 0, 0); if (cw) ho_v(cw, 0x154, 0, 0, 0, 0, 0, 0); }
                    *last[k] = want; }
                ho_v(cb, 0x08, 0, 0, 0, 0, 0, 0);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("ROADMENU> fault 0x%08lX in the panel tick", GetExceptionCode()); g_rdm_panel = 0; }
    busy = 0;
}
