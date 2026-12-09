/* sc3netmod_forcetunnel.c - FORCETUNNEL: "Force tunnel" mode for road and rail drags (round 2026-12-06, stream
 * forcetunnel). #included by sc3netmod.c; installed from the watcher right after tmpl_install. Off: SC3NETMOD_FORCETUNNEL=0.
 *
 * Stock rule (SIMNTWRK, Ghidra VAs, image base 0x10000000), re/analysis/FORCE_TUNNEL.md:
 *   The drag build is manager vt+0xf0 = FUN_10014a23 (manager vtable 0x1002c7bc). After the bridge attempt it calls
 *   vt+0x13c = FUN_1001c102 (road / rail, netType 1 / 2) at 0x10014fa3, or vt+0x138 = FUN_1001ca1a (highway) at
 *   0x10014f1a, with the drag's FIRST, LAST and SECOND-TO-LAST cells. FUN_1001c102 tries a tunnel only at the LAST cell:
 *   that cell's corners must rise by >= 4 along the drag (two edge rises summed), then it walks forward while every
 *   corner of the next cell stays >= h + 4 (h = the entry cell's lowest corner); the first cell below that is the exit;
 *   entry..exit must be >= 3 cells. Cost price(0x3e86) x (cells - 1) via the question vt+0x140(0x253, cost), money
 *   withdrawn from budget (manager +0x38) vt+0x14. Portals: 10 vertex heights set with FUN_10009613 (h / h + 4, and the
 *   two vertices past the exit at h), pieces from DAT_10031fd8 (road) / DAT_10031fe8 (rail) indexed by direction
 *   {-x:0, -z:1, +x:2, +z:3}, written with FUN_10008919(occ mgr, cell, id, h, dir, length). On success the caller pops
 *   the last cell from the path and pushes the cell past the exit, so the road continues on the far side.
 *   [CONFIRMED @ 0x1001c102, 0x10014a23, 0x10009613]
 *
 * Forced mode (sc3_force_span_get() == 1, sc3netmod_forcespan.c):
 *   A straight drag of n >= 5 cells P0..Pn-1 along x or z becomes: road at P0, entry portal at P1, tunnel under
 *   P2..Pn-3, exit portal at Pn-2, road at Pn-1 (the same shape as a stock tunnel, both ends inside the drag).
 *   Portal level h = the lower of the lowest corners of P1 and Pn-2. Vertex edges along the run (edge k = near edge of
 *   cell k): e0, e1 = h; e2 = h + 4; e3..en-3 >= h + 4 (raised where lower: the cover a tunnel needs, the same test the
 *   stock walk makes); en-2 = h + 4; en-1, en = h. Every vertex that changes spreads the change to its 8 neighbours so
 *   no two neighbours differ by more than DirtBag MaxAltitudeDelta (4) (raises spread everywhere; lowers do not dig
 *   into the run's covered band). Every moved vertex must pass the stock portal rule of FUN_10009613 (the 4 cells
 *   around it hold nothing, flora, or a network piece this network may replace and that is not Protected), must not
 *   touch water, must be on the map, and the spread must stay within FT_R cells of the run. Otherwise: refused with a
 *   reason, nothing built, nothing charged.
 *   Cost = stock tunnel price(0x3e86) x (tunnel cells - 1) + earthworks (raised units x GetCost(9) + lowered units x
 *   GetCost(10)) / 4 (the DirtBag Raise/LowerTerrain prices, SIMDIRT 0x1000bc90 / 0x1000c130) + the road price of the
 *   two road cells only. Asked once with the game's own "Engineer's Report" question.
 *   Terrain is set with FUN_10009613 (the call the stock portals use: occupancy test, SetVertexAltitude, flora removal).
 *
 * Hooks: manager slot +0xf0 (validate, ask or refuse, then call through with the road cost of 2 cells) and slot +0x13c
 * (place the planned tunnel instead of the stock search, rewrite the path to [P0, Pn-1]). Both chain: the value found
 * in the slot at install is called through. A third patch (force_span_dialog_install, shared with forcebridge in
 * sc3netmod_forcespan.c) retargets the body-text copy at 0x100060dc inside the question (FUN_10006018) to our text.
 * Exports: sc3_force_span_set/get (forcespan.c), sc3_force_span_batch(begin): one question per avenue (roadmenu).
 * Round 3: sc3_force_span_rows (sc3netmod_forcerows.c) plans every row of an avenue / boulevard before row 1 is built
 * (ftr_plan_rows below): a refusal of any row builds nothing, charges nothing and shows one reason; one question for
 * all rows; the rows are then built from the stored plans (ft_drag). Off: SC3NETMOD_FORCEROWS=0 (round 2 behaviour).
 * Temporary key: F9 toggles mode 1 (until the road panel buttons land). Highway (vt+0x138) is not forced: stock.
 */
#include "sc3netmod_forcespan.c"
#include "sc3lang.h"
#include "sc3mp_mod.h"   /* sc3mp_running(): a multiplayer session */

#define FT_MAXN   256          /* longest forced drag (cells) */
#define FT_R      24           /* how far (cells) the earthworks may spread from the run */
#define FT_GW     (FT_MAXN + 2 * FT_R + 2)
#define FT_GH     (2 * FT_R + 3)
#define FT_PRICE  0x3e86UL     /* tunnel price id the stock builders use */
#define FT_MAXMOVE 200         /* most terrain vertices a forced tunnel may move */

typedef char  (__fastcall *PFN_FtDrag)(void *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5,
                                       DWORD *pts, DWORD cnt, DWORD a8);
typedef char  (__fastcall *PFN_FtTun)(void *mgr, void *edx, DWORD occ, DWORD cnt, DWORD net,
                                      DWORD f0, DWORD f1, DWORD f2, DWORD l0, DWORD l1, DWORD l2,
                                      DWORD p0, DWORD p1, DWORD p2, DWORD *out, DWORD q1, DWORD q2);
typedef char  (__fastcall *PFN_Ft2)(void *o, void *edx, DWORD a, DWORD b);
typedef void  (__fastcall *PFN_FtAlt)(void *o, void *edx, DWORD x, DWORD z, BYTE *out);
typedef BYTE  (__fastcall *PFN_FtB0)(void *o, void *edx);
typedef DWORD (__fastcall *PFN_FtU1)(void *o, void *edx, DWORD a);
typedef DWORD (__fastcall *PFN_FtU0)(void *o, void *edx);
typedef __int64 (__fastcall *PFN_FtFunds)(void *o, void *edx);
typedef char  (__fastcall *PFN_FtLayerAt)(void *o, void *edx, DWORD *pt, void **occ);
typedef char  (__fastcall *PFN_FtObj0)(void *o, void *edx);
typedef DWORD (__fastcall *PFN_FtRel)(void *o, void *edx);
typedef char  (__fastcall *PFN_FtPlace)(void *mgr, void *edx, DWORD x, DWORD z, DWORD h, DWORD net);
typedef void  (__fastcall *PFN_FtPiece)(void *mgr, void *edx, DWORD occ, DWORD *pt, DWORD id, DWORD h, DWORD dir, DWORD len);
typedef char  (__fastcall *PFN_FtDlg)(void *mgr, void *edx, DWORD msg, int cost);
typedef DWORD (__stdcall *PFN_FtId)(void *occ);
typedef void  (__fastcall *PFN_FtList)(void *list, void *edx);
typedef void  (__fastcall *PFN_FtPush)(void *list, void *edx, DWORD *pt);

#define FTV(o, off) (*(DWORD *)(*(BYTE **)(o) + (off)))

static BYTE *g_ft_m;
static DWORD g_ft_orig_drag, g_ft_orig_tun;
static int g_ft_on = -1;
static volatile LONG g_ft_n_ask, g_ft_n_yes, g_ft_n_no, g_ft_n_refused, g_ft_n_built;

/* the plan made in the +0xf0 wrapper and executed by the +0x13c wrapper */
static struct {
    int armed, net, x0, z0, dx, dz, n, L, dir, nv;
    BYTE h;
    DWORD up, down, c_tun, c_earth, c_road;
    short vx[FT_GW * FT_GH], vz[FT_GW * FT_GH];
    BYTE vto[FT_GW * FT_GH];
} g_ft;

/* batch (roadmenu avenue rows): -1 no batch, 0 = rows declined / refused, 1 = accepted, 2 = batch open, not asked */
static volatile LONG g_ft_batch = -1;

/* rows already built in this batch (roadmenu avenue / boulevard: one vt+0xf0 per row, dragged row first, the next one
   cell to the side). Later rows reuse the first row's portal level, never move an earlier row's run vertices (portal
   edges and tunnel cover; its slope spread may be re-shaped), and may sit next to the earlier rows' road / portal cells. */
#define FTB_MAXV 8192
#define FTB_MAXC 64
static struct { int rows, h, nv, nc; short vx[FTB_MAXV], vz[FTB_MAXV]; short cx[FTB_MAXC], cz[FTB_MAXC]; } g_ftb;

/* round 3: every row planned before row 1 is built (ftr_plan_rows, called by sc3_force_span_rows). While planning, a
   later row sees the terrain the earlier PLANNED rows will leave (g_ftr_planning: ftr_overlay / ft_alt_v), as round 2's
   row-by-row build saw the earlier BUILT rows. Once accepted (g_ftr_on), each row's vt+0xf0 builds its stored plan. */
#define FTR_MAX 8
typedef struct {
    int net, x0, z0, dx, dz, n, L, dir, nv, used;
    BYTE h;
    DWORD up, down, c_tun, c_earth, c_road;
    short vx[FT_MAXMOVE], vz[FT_MAXMOVE];
    BYTE vto[FT_MAXMOVE];
} FtRow;
static FtRow g_ftr[FTR_MAX];
static int g_ftr_n, g_ftr_planning;
static volatile LONG g_ftr_on;

__declspec(dllexport) void __cdecl sc3_force_span_batch(int begin) {
    InterlockedExchange(&g_ft_batch, begin ? 2 : -1);
    g_ftb.rows = g_ftb.nv = g_ftb.nc = 0; g_ftb.h = -1;
    InterlockedExchange(&g_ftr_on, 0);
    g_ftr_n = 0; g_ftr_planning = 0;
}

/* a vertex altitude as the planned rows will leave it (only while planning), else the live one */
static void ft_alt_v(void *dirt, int vx, int vz, BYTE *b) {
    int r, k;
    ((PFN_FtAlt)FTV(dirt, 0x48))(dirt, 0, vx, vz, b);
    if (!g_ftr_planning) return;
    for (r = g_ftr_n - 1; r >= 0; r--)
        for (k = 0; k < g_ftr[r].nv; k++)
            if (g_ftr[r].vx[k] == vx && g_ftr[r].vz[k] == vz) { *b = g_ftr[r].vto[k]; return; }
}

static int ftb_has_cell(int cx, int cz) {
    int k;
    for (k = 0; k < g_ftb.nc; k++) if (g_ftb.cx[k] == cx && g_ftb.cz[k] == cz) return 1;
    return 0;
}

/* after a row is built inside a batch: remember its level, its run-edge vertices, its moved vertices, its 4 end cells */
static void ftb_add_row(void) {
    int i, s, k;
    if (g_ft_batch < 0) return;
    g_ftb.h = g_ft.h; g_ftb.rows++;
    for (i = 0; i <= g_ft.n; i++) {
        int ex = g_ft.x0 + i * g_ft.dx + (g_ft.dx < 0 ? 1 : 0), ez = g_ft.z0 + i * g_ft.dz + (g_ft.dz < 0 ? 1 : 0);
        for (s = 0; s < 2 && g_ftb.nv < FTB_MAXV; s++) {
            g_ftb.vx[g_ftb.nv] = (short)(g_ft.dx ? ex : g_ft.x0 + s); g_ftb.vz[g_ftb.nv] = (short)(g_ft.dx ? g_ft.z0 + s : ez);
            g_ftb.nv++;
        }
    }
    (void)k;   /* its slope spread is not kept: a later row may re-shape it (measured: row 1's spread had set a vertex of
                  row 2's apron to 74, row 2 needs 70); the run vertices (portal edges, cover) stay fixed */
    for (i = 0; i < g_ft.n && g_ftb.nc < FTB_MAXC; i++)
        if (i <= 1 || i >= g_ft.n - 2) { g_ftb.cx[g_ftb.nc] = (short)(g_ft.x0 + i * g_ft.dx); g_ftb.cz[g_ftb.nc] = (short)(g_ft.z0 + i * g_ft.dz); g_ftb.nc++; }
}

static int ft_es(void) {
    const char *c = sc3lang_code(0);
    return c && c[0] == 'e' && c[1] == 's';
}

/* the game's own Engineer's Report with our text (force_span_dialog, sc3netmod_forcespan.c); cost < 1 = OK only */
static int ft_dialog(void *mgr, const char *body, int cost) {
    return force_span_dialog(mgr, body, cost, cost >= 1 ? 0x253 : 0x284);
}

/* text with one %s (money) kept when `money`, every other % doubled */
static void ft_fmt_money(char *dst, int cap, const char *src, int money) {
    int j = 0, k, ms = !money;
    for (k = 0; src[k] && j < cap - 3; k++) {
        if (src[k] == '%') {
            if (src[k + 1] == 's' && !ms) { dst[j++] = '%'; dst[j++] = 's'; k++; ms = 1; continue; }
            dst[j++] = '%'; dst[j++] = '%';
        } else dst[j++] = src[k];
    }
    dst[j] = 0;
}

/* Refusals are NOT shown inside the drag: they happen inside the Road tool's mouse-up Apply (and inside roadmenu's
   per-row loop), and a modal dialog there let the click that closes it reach the line-selection handler again
   (measured 2026-12-06: Avenue, row 2 refused, OK clicked -> fault at SIMNTWRK+0x2597F in the mouse-up handler on a freed
   object, game closed). The text is kept and posted to the game window; ft_wndproc shows it once the Apply has returned.
   The Yes / No question stays synchronous, before the build, as the stock tunnel question is. */
static HWND g_ft_hwnd;

static void ft_refuse(void *mgr, const char *why) {
    char b[400], f[400];
    InterlockedIncrement(&g_ft_n_refused);
    logf("forcetunnel: refused: %s", why);
    if (g_ft_batch == 0) return;                      /* this batch already showed a reason or was declined */
    _snprintf(b, sizeof(b), SC3TR(ft_es(), "forcetunnel.refused", "No se puede forzar el túnel: %s", "Cannot force a tunnel: %s"), why);
    b[sizeof(b) - 1] = 0;
    ft_fmt_money(f, sizeof(f), b, 0);                 /* no money in a refusal: every % doubled */
    if (g_ft_batch >= 1) InterlockedExchange(&g_ft_batch, 0);
    force_span_dialog_later(g_ft_hwnd, mgr, f, 0x284); /* shown after the drag (sc3netmod_forcespan.c) */
}

/* ---------------------------------------------------------------- plan */

static BYTE g_ft_cur[FT_GW * FT_GH], g_ft_tgt[FT_GW * FT_GH], g_ft_fl[FT_GW * FT_GH], g_ft_wat[FT_GW * FT_GH];
#define FL_VALID 1
#define FL_PIN   2       /* exact height, never moved by the spread */
#define FL_COVER 4       /* the run's covered band: >= h + 4, never lowered by the spread */
#define FL_Q     8
static int g_ft_q[FT_GW * FT_GH * 4];

/* the stock portal occupancy rule of FUN_10009613 for one cell; 1 = may move its corners. strict (every cell but the
   run's two road and two portal cells, which the drag rebuilds): only nothing or flora, so the cover is never raised
   under a building or another network (stock lets a network piece this network may replace through). */
static int ft_cell_free(void *mgr, int net, int cx, int cz, int strict, char *why, int cap) {
    void *dirt = *(void **)((BYTE *)mgr + 0x30), *occ;
    DWORD pt[3];
    int L, ok = 1;
    if (!((PFN_Ft2)FTV(dirt, 0xd0))(dirt, 0, cx, cz)) return 1;          /* off the map: nothing there */
    if (((PFN_Ft2)FTV(dirt, 0x54))(dirt, 0, cx, cz)) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.water", "hay agua en el camino", "there is water in the way"));
        logf("forcetunnel: water at cell %d,%d", cx, cz);
        return 0;
    }
    for (L = 0; L < 3 && ok; L++) {
        void *layer = *(void **)((BYTE *)mgr + 0x3c + 4 * L);
        occ = NULL;
        pt[0] = (DWORD)cx << 8; pt[1] = (DWORD)cz << 8; pt[2] = 0;
        if (!layer || !((PFN_FtLayerAt)FTV(layer, 0x78))(layer, 0, pt, &occ) || !occ) continue;
        if ((BYTE)((PFN_FtObj0)FTV(occ, 0x54))(occ, 0) != 5) {
            DWORD id = ((PFN_FtId)(g_ft_m + 0x1a93d))(occ);
            if (strict || !((PFN_Ft2)FTV(mgr, 0x14c))(mgr, 0, net, (DWORD)occ) ||
                ((PFN_Ft2)(g_ft_m + 0x1a7f7))(mgr, 0, net, id)) {
                _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.occupied", "hay un edificio u otra red donde habría que mover el terreno",
                          "a building or another network is where the ground would have to move"));
                logf("forcetunnel: occupied cell %d,%d (occupant type %d)", cx, cz, (int)(BYTE)((PFN_FtObj0)FTV(occ, 0x54))(occ, 0));
                ok = 0;
            }
        }
        ((PFN_FtRel)FTV(occ, 8))(occ, 0);
    }
    return ok;
}

/* the window and run for ft_try (set by ft_plan) */
static struct { void *mgr, *dirt; int net, x0, z0, dx, dz, n, gx0, gz0, gw, gh, D; } g_ftc;

/* One portal level h: pins, cover, spread, then the occupancy test of every moved vertex. Returns the number of
   moved vertices (and *units = height units moved), or -1 with `why` (when given). fill = copy the result to g_ft. */
static int ft_try(int h, DWORD *units, char *why, int cap, int fill) {
    int x0 = g_ftc.x0, z0 = g_ftc.z0, dx = g_ftc.dx, dz = g_ftc.dz, n = g_ftc.n, gx0 = g_ftc.gx0, gz0 = g_ftc.gz0;
    int gw = g_ftc.gw, gh = g_ftc.gh, D = g_ftc.D, i, k, qh = 0, qt = 0, nv = 0;
    void *dirt = g_ftc.dirt;
    DWORD up = 0, down = 0;
    char dummy[8];
    if (!why) { why = dummy; cap = sizeof(dummy); }
    for (k = 0; k < gw * gh; k++) { g_ft_tgt[k] = g_ft_cur[k]; g_ft_fl[k] &= FL_VALID; }
#define FTI(vx, vz) (((vz) - gz0) * gw + ((vx) - gx0))
    /* the run's edges: edge e (0..n) = near edge of cell e; its two vertices */
    for (i = 0; i <= n; i++) {
        int ex = x0 + i * dx + (dx < 0 ? 1 : 0), ez = z0 + i * dz + (dz < 0 ? 1 : 0), s, t;
        int val = (i <= 1 || i >= n - 1) ? h : h + 4, cover = (i >= 3 && i <= n - 3);
        for (s = 0; s < 2; s++) {
            int vx = dx ? ex : x0 + s, vz = dx ? z0 + s : ez;
            t = FTI(vx, vz);
            if (!(g_ft_fl[t] & FL_VALID)) {
                _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.edge", "el túnel sale del mapa", "the tunnel leaves the map"));
                return -1;
            }
            if (cover) { g_ft_fl[t] |= FL_COVER; if (g_ft_tgt[t] < h + 4) g_ft_tgt[t] = (BYTE)(h + 4); }
            else { g_ft_fl[t] |= FL_PIN; g_ft_tgt[t] = (BYTE)val; }
            if (g_ft_tgt[t] != g_ft_cur[t] && !(g_ft_fl[t] & FL_Q)) { g_ft_fl[t] |= FL_Q; g_ft_q[qt++] = t; }
        }
    }
    if (g_ft_batch >= 0 && g_ftb.rows) {   /* earlier rows of this batch: their vertices stay where they are */
        for (k = 0; k < g_ftb.nv; k++) {
            int vx = g_ftb.vx[k], vz = g_ftb.vz[k], t;
            if (vx < gx0 || vz < gz0 || vx >= gx0 + gw || vz >= gz0 + gh) continue;
            t = FTI(vx, vz);
            if (!(g_ft_fl[t] & FL_VALID)) continue;
            if ((g_ft_fl[t] & (FL_PIN | FL_COVER)) && g_ft_tgt[t] != g_ft_cur[t] &&
                !((g_ft_fl[t] & FL_COVER) && g_ft_cur[t] >= h + 4)) {
                _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.rows", "las filas de la avenida necesitan terrenos distintos",
                          "the avenue's rows need different ground"));
                logf("forcetunnel: batch row %d: vertex %d,%d set to %d by an earlier row, this row wants %d", g_ftb.rows + 1,
                     vx, vz, g_ft_cur[t], g_ft_tgt[t]);
                return -1;
            }
            g_ft_tgt[t] = g_ft_cur[t];
            g_ft_fl[t] = (BYTE)((g_ft_fl[t] & ~(FL_COVER | FL_Q)) | FL_PIN);
        }
        {   int j = 0;                              /* drop queued vertices the pins put back to their height */
            for (k = 0; k < qt; k++) if (g_ft_tgt[g_ft_q[k]] != g_ft_cur[g_ft_q[k]]) g_ft_q[j++] = g_ft_q[k];
                                     else g_ft_fl[g_ft_q[k]] &= ~FL_Q;
            qt = j;
        }
    }
#undef FTI
    /* spread: no two neighbours (8-connected) differ by more than D next to a changed vertex */
    while (qh < qt) {
        int u = g_ft_q[qh++], ux = u % gw, uz = u / gw, ox, oz;
        g_ft_fl[u] &= ~FL_Q;
        for (oz = -1; oz <= 1; oz++)
            for (ox = -1; ox <= 1; ox++) {
                int wx = ux + ox, wz = uz + oz, w, nt;
                if (!ox && !oz) continue;
                if (wx < 0 || wz < 0 || wx >= gw || wz >= gh) {
                    /* past the window: only a problem if that vertex would have to move */
                    int vx = gx0 + wx, vz = gz0 + wz;
                    BYTE b;
                    if (vx < 0 || vz < 0 || !((PFN_Ft2)FTV(dirt, 0xd8))(dirt, 0, vx, vz)) continue;
                    ft_alt_v(dirt, vx, vz, &b);
                    if ((int)b < (int)g_ft_tgt[u] - D || (int)b > (int)g_ft_tgt[u] + D) {
                        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.toomuch", "habría que mover el terreno a más de %d celdas del túnel",
                                  "the ground would have to move more than %d cells away from the tunnel"), FT_R);
                        return -1;
                    }
                    continue;
                }
                w = wz * gw + wx;
                if (!(g_ft_fl[w] & FL_VALID) || (g_ft_fl[w] & FL_PIN)) continue;
                nt = g_ft_tgt[w];
                if (nt < (int)g_ft_tgt[u] - D) nt = g_ft_tgt[u] - D;
                else if (nt > (int)g_ft_tgt[u] + D && !(g_ft_fl[w] & FL_COVER)) nt = g_ft_tgt[u] + D;
                if (nt == g_ft_tgt[w]) continue;
                g_ft_tgt[w] = (BYTE)nt;
                if (!(g_ft_fl[w] & FL_Q)) {
                    if (qt >= (int)(sizeof(g_ft_q) / sizeof(g_ft_q[0]))) {
                        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.toomuch", "habría que mover el terreno a más de %d celdas del túnel",
                                  "the ground would have to move more than %d cells away from the tunnel"), FT_R);
                        return -1;
                    }
                    g_ft_fl[w] |= FL_Q; g_ft_q[qt++] = w;
                }
            }
    }
    /* the moved vertices: occupancy, units */
    for (k = 0; k < gw * gh; k++) {
        int vx, vz, c;
        if (!(g_ft_fl[k] & FL_VALID) || g_ft_tgt[k] == g_ft_cur[k]) continue;
        vx = gx0 + k % gw; vz = gz0 + k / gw;
        if (nv > FT_MAXMOVE * 4) return -1;                      /* far past the limit: not worth testing */
        if (g_ft_tgt[k] < g_ft_cur[k] && g_ft_tgt[k] <= g_ft_wat[k]) {
            /* dug to or below the water table the pit floods (measured: a cut to 80 under water level 82 filled both
               portal pits, verify/forcetunnel/RESULTS.md) */
            _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.watertable", "habría que cavar por debajo del nivel del agua",
                      "it would have to dig below the water level"));
            return -1;
        }
        for (c = 0; c < 4; c++) {
            int cx = vx - 1 + (c & 1), cz = vz - 1 + (c >> 1), i2 = g_ftc.dx ? (cx - x0) * g_ftc.dx : (cz - z0) * g_ftc.dz;
            int onrun = (g_ftc.dx ? cz == z0 : cx == x0) && (i2 == 0 || i2 == 1 || i2 == n - 2 || i2 == n - 1);
            if (!onrun && g_ft_batch >= 0 && ftb_has_cell(cx, cz)) continue;   /* an earlier row's road / portal cell */
            if (!ft_cell_free(g_ftc.mgr, g_ftc.net, cx, cz, !onrun, why, cap)) return -1;
        }
        if (g_ft_tgt[k] > g_ft_cur[k]) up += g_ft_tgt[k] - g_ft_cur[k]; else down += g_ft_cur[k] - g_ft_tgt[k];
        if (fill) { g_ft.vx[nv] = (short)vx; g_ft.vz[nv] = (short)vz; g_ft.vto[nv] = g_ft_tgt[k]; }
        nv++;
    }
    if (units) *units = up + down;
    if (fill) { g_ft.nv = nv; g_ft.up = up; g_ft.down = down; }
    return nv;
}

/* An existing tunnel on the run's line: its cells between the portals hold no occupant, so the occupancy test sees them
   free (measured 2026-12-06: a forced run 57..78,87 was built inside the stock tunnel 56..79). Portals = any piece whose
   id is in the live tunnel tables (road, rail, 4 highway: SIMNTWRK 0x10031fd8..0x10032037, entries id << 8 | state, read
   live: 0x4000 = piece 64 state 0; netramp variants included).
   Inside = an odd number of portals before the run, or a portal on it. 1 = overlap. */
static int ft_tunnel_overlap(void *mgr, int x0, int z0, int dx, int dz, int n) {
    void *dirt = *(void **)((BYTE *)mgr + 0x30);
    DWORD *tab = (DWORD *)(g_ft_m + 0x31fd8), pt[3];
    int len = dx ? (int)((PFN_FtU0)FTV(dirt, 0xa8))(dirt, 0) : (int)((PFN_FtU0)FTV(dirt, 0xac))(dirt, 0);
    int a = dx ? (dx > 0 ? x0 : x0 - (n - 1)) : (dz > 0 ? z0 : z0 - (n - 1)), b = a + n - 1, t, L, k, before = 0;
    for (t = 0; t < len && t < 4096; t++) {
        int cx = dx ? t : x0, cz = dx ? z0 : t, portal = 0;
        for (L = 0; L < 3 && !portal; L++) {
            void *layer = *(void **)((BYTE *)mgr + 0x3c + 4 * L), *occ = NULL;
            pt[0] = (DWORD)cx << 8; pt[1] = (DWORD)cz << 8; pt[2] = 0;
            if (!layer || !((PFN_FtLayerAt)FTV(layer, 0x78))(layer, 0, pt, &occ) || !occ) continue;
            {
                DWORD id = ((PFN_FtId)(g_ft_m + 0x1a93d))(occ);
                for (k = 0; k < 24; k++) if (tab[k] && (tab[k] >> 8) == id) { portal = 1; break; }   /* entries are id << 8 | state */
            }
            ((PFN_FtRel)FTV(occ, 8))(occ, 0);
        }
        if (!portal) continue;
        if (t >= a && t <= b) { logf("forcetunnel: tunnel portal at %d,%d on the run", cx, cz); return 1; }
        if (t < a) before++;
    }
    if (before & 1) { logf("forcetunnel: the run lies between the portals of an existing tunnel"); return 1; }
    return 0;
}

/* returns 1 with g_ft filled, 0 with `why` set */
static int ft_plan(void *mgr, int net, DWORD *pts, DWORD cnt, DWORD road_cost, char *why, int cap) {
    void *dirt = *(void **)((BYTE *)mgr + 0x30), *bud = *(void **)((BYTE *)mgr + 0x38);
    int n = (int)cnt, i, k, x0, z0, dx, dz, gx0, gz0, gw, gh, cx, cz, D;
    BYTE h, lo1 = 255, lo2 = 255, a;
    __int64 funds;

    why[0] = 0;
    if (n < 5) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.short", "el arrastre debe tener al menos 5 celdas (calle, boca, túnel, boca, calle)",
                  "the drag must be at least 5 cells long (road, portal, tunnel, portal, road)"));
        return 0;
    }
    if (n > FT_MAXN) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.long", "el arrastre tiene más de %d celdas", "the drag is longer than %d cells"), FT_MAXN);
        return 0;
    }
    x0 = (int)pts[0] >> 8; z0 = (int)pts[1] >> 8;
    if (n >= 6) {   /* over relief the mouse-up can add one cell beside the run's end (measured: 43..52,39 then 52,38): drop it */
        int ax = (int)pts[3 * (n - 2)] >> 8, az = (int)pts[3 * (n - 2) + 1] >> 8, bx = (int)pts[3 * (n - 1)] >> 8,
            az0 = ((int)pts[3 * (n - 3) + 1] >> 8), ax0 = ((int)pts[3 * (n - 3)] >> 8), bz = (int)pts[3 * (n - 1) + 1] >> 8;
        int run_x = az0 == az && ax0 != ax, run_z = ax0 == ax && az0 != az;
        if ((run_x && bx == ax && abs(bz - az) == 1) || (run_z && bz == az && abs(bx - ax) == 1)) {
            logf("forcetunnel: dropped the off-axis last cell %d,%d of the drag", bx, bz);
            n--;
        }
    }
    dx = ((int)pts[3 * (n - 1)] >> 8) - x0; dz = ((int)pts[3 * (n - 1) + 1] >> 8) - z0;
    if ((dx && dz) || (abs(dx) + abs(dz)) != n - 1) goto bent;
    dx = dx > 0 ? 1 : dx < 0 ? -1 : 0; dz = dz > 0 ? 1 : dz < 0 ? -1 : 0;
    for (i = 0; i < n; i++)
        if (((int)pts[3 * i] >> 8) != x0 + i * dx || ((int)pts[3 * i + 1] >> 8) != z0 + i * dz) goto bent;

    for (i = 0; i < n; i++) {
        cx = x0 + i * dx; cz = z0 + i * dz;
        if (!((PFN_Ft2)FTV(dirt, 0xd0))(dirt, 0, cx, cz)) {
            _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.edge", "el túnel sale del mapa", "the tunnel leaves the map"));
            return 0;
        }
        if (((PFN_Ft2)FTV(dirt, 0x54))(dirt, 0, cx, cz)) {
            _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.water", "hay agua en el camino", "there is water in the way"));
        logf("forcetunnel: water at cell %d,%d", cx, cz);
            return 0;
        }
    }
    if (ft_tunnel_overlap(mgr, x0, z0, dx, dz, n)) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.tunnel", "ya hay un túnel en esa línea", "there is already a tunnel on that line"));
        return 0;
    }
    D = ((PFN_FtB0)FTV(dirt, 0xec))(dirt, 0);
    if (D < 1 || D > 16) D = 4;

    /* window: the run's box grown by FT_R, in vertices */
    gx0 = (dx >= 0 ? x0 : x0 - (n - 1)) - FT_R; gz0 = (dz >= 0 ? z0 : z0 - (n - 1)) - FT_R;
    gw = (dx ? n : 1) + 2 * FT_R + 1; gh = (dz ? n : 1) + 2 * FT_R + 1;
    if (gw > FT_GW || gh > FT_GW || gw * gh > FT_GW * FT_GH) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.long", "el arrastre tiene más de %d celdas", "the drag is longer than %d cells"), FT_MAXN);
        return 0;
    }
    for (k = 0; k < gw * gh; k++) {
        int vx = gx0 + k % gw, vz = gz0 + k / gw;
        g_ft_fl[k] = 0; g_ft_cur[k] = g_ft_tgt[k] = 0;
        if (vx < 0 || vz < 0 || !((PFN_Ft2)FTV(dirt, 0xd8))(dirt, 0, vx, vz)) continue;
        ((PFN_FtAlt)FTV(dirt, 0x48))(dirt, 0, vx, vz, &a);
        g_ft_cur[k] = g_ft_tgt[k] = a; g_ft_fl[k] = FL_VALID;
        ((PFN_FtAlt)FTV(dirt, 0x50))(dirt, 0, vx, vz, &a);   /* GetVertexAltitudeWater: the water table here */
        g_ft_wat[k] = a;
    }
    if (g_ftr_planning) {   /* round 3: the earlier planned rows' moved vertices, in plan order (a later one wins) */
        int r, j;
        for (r = 0; r < g_ftr_n; r++)
            for (j = 0; j < g_ftr[r].nv; j++) {
                int vx = g_ftr[r].vx[j], vz = g_ftr[r].vz[j], t;
                if (vx < gx0 || vz < gz0 || vx >= gx0 + gw || vz >= gz0 + gh) continue;
                t = (vz - gz0) * gw + (vx - gx0);
                if (g_ft_fl[t] & FL_VALID) g_ft_cur[t] = g_ft_tgt[t] = g_ftr[r].vto[j];
            }
    }
#define FTI(vx, vz) (((vz) - gz0) * gw + ((vx) - gx0))
    /* portal level: every level from 4 below the lower portal cell's lowest corner up to the higher one's is tried,
       the one that moves the fewest vertices wins (ties: fewer height units, then the higher level). On a hill that is
       the stock level (the lower lowest corner); on flat land a cut (portals 4 below the ground, the ground is the
       cover) moves fewer vertices than a mound over the tunnel (verify/forcetunnel/RESULTS.md). */
    for (k = 0; k < 4; k++) {
        cx = x0 + dx + (k & 1); cz = z0 + dz + (k >> 1);
        if (g_ft_cur[FTI(cx, cz)] < lo1) lo1 = g_ft_cur[FTI(cx, cz)];
        cx = x0 + (n - 2) * dx + (k & 1); cz = z0 + (n - 2) * dz + (k >> 1);
        if (g_ft_cur[FTI(cx, cz)] < lo2) lo2 = g_ft_cur[FTI(cx, cz)];
    }
#undef FTI
    g_ftc.mgr = mgr; g_ftc.dirt = dirt; g_ftc.net = net; g_ftc.x0 = x0; g_ftc.z0 = z0; g_ftc.dx = dx; g_ftc.dz = dz;
    g_ftc.n = n; g_ftc.gx0 = gx0; g_ftc.gz0 = gz0; g_ftc.gw = gw; g_ftc.gh = gh; g_ftc.D = D;
    {
        int hlo = (lo1 < lo2 ? lo1 : lo2) - 4, hhi = lo1 > lo2 ? lo1 : lo2, hc, best = -1, bestn = 0x7fffffff;
        DWORD bestu = 0xffffffff;
        char w1[300];
        if (hlo < 0) hlo = 0;
        if (hhi > 255 - 4) hhi = 255 - 4;
        if (hhi - hlo > 24) hhi = hlo + 24;
        if (g_ft_batch >= 0 && g_ftb.rows && g_ftb.h >= 0) hlo = hhi = g_ftb.h;   /* later rows of an avenue: the first row's level */
        {   /* test switch (pictures for the mound / cut owner call): SC3NETMOD_FORCETUNNEL_LEVEL=stock tries only the stock
               level (the lower portal corner, a mound on flat land), =cut only that level minus 4 */
            char e[16];
            if (GetEnvironmentVariableA("SC3NETMOD_FORCETUNNEL_LEVEL", e, sizeof(e))) {
                if (!strcmp(e, "stock")) hhi = hlo = (lo1 < lo2 ? lo1 : lo2);
                else if (!strcmp(e, "cut")) hhi = hlo;
            }
        }
        w1[0] = 0;
        for (hc = hhi; hc >= hlo; hc--) {
            DWORD u = 0;
            int nv = ft_try(hc, &u, w1[0] ? NULL : w1, sizeof(w1), 0);
            if (nv < 0) continue;
            if (nv < bestn || (nv == bestn && u < bestu)) { best = hc; bestn = nv; bestu = u; }
        }
        if (best < 0) {
            if (!w1[0]) _snprintf(w1, sizeof(w1), SC3TR(ft_es(), "forcetunnel.high", "el terreno es demasiado alto", "the ground is too high"));
            _snprintf(why, cap, "%s", w1);
            return 0;
        }
        if (bestn > FT_MAXMOVE) {
            _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.toomany", "habría que mover el terreno en %d puntos (el límite es %d)",
                      "the ground would have to move at %d points (the limit is %d)"), bestn, FT_MAXMOVE);
            return 0;
        }
        h = (BYTE)best;
        ft_try(best, NULL, NULL, 0, 1);
    }
    g_ft.net = net; g_ft.x0 = x0; g_ft.z0 = z0; g_ft.dx = dx; g_ft.dz = dz; g_ft.n = n; g_ft.h = h; g_ft.L = n - 2;
    g_ft.dir = dx < 0 ? 0 : dz < 0 ? 1 : dx > 0 ? 2 : 3;
    g_ft.c_tun = ((PFN_FtU1)FTV(bud, 0x54))(bud, 0, FT_PRICE) * (DWORD)(g_ft.L - 1);
    g_ft.c_earth = (g_ft.up * ((PFN_FtU1)FTV(bud, 0x58))(bud, 0, 9) + g_ft.down * ((PFN_FtU1)FTV(bud, 0x58))(bud, 0, 10)) / 4;
    g_ft.c_road = (DWORD)(((unsigned __int64)road_cost * 2) / (DWORD)n);
    funds = ((PFN_FtFunds)FTV(bud, 0x10))(bud, 0);
    if (funds < (__int64)g_ft.c_tun + g_ft.c_earth + g_ft.c_road) {
        _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.money", "no alcanza el dinero", "there is not enough money"));
        return 0;
    }
    return 1;
bent:
    {   char b[400]; int k2, o = 0;
        for (k2 = 0; k2 < n && k2 < 24 && o < 360; k2++)
            o += _snprintf(b + o, sizeof(b) - o, " %d,%d", (int)pts[3 * k2] >> 8, (int)pts[3 * k2 + 1] >> 8);
        b[sizeof(b) - 1] = 0;
        logf("forcetunnel: not a straight run, %d point(s):%s", n, b);
    }
    _snprintf(why, cap, SC3TR(ft_es(), "forcetunnel.straight", "el túnel debe ir en línea recta sobre la cuadrícula",
              "a tunnel must run in a straight line along the grid"));
    return 0;
}

/* ---------------------------------------------------------------- guards */

/* Another DLL detoured the rail/road tunnel builder (thronekidd's MoonRailNative.dll returns "no tunnel" there for
   network 2 while its Lay Moonrail tool is on; SC3KU v2026.12.03 Source/Moonrail/MoonrailNative.c build_tunnel). We cannot
   see that tool state, so rail stays stock while the prologue is not the shipped one; roads are not affected. */
static int ft_rail_detoured(void) {
    static const BYTE pro[6] = { 0x55, 0x8b, 0xec, 0x83, 0xec, 0x3c };
    static int logged;
    BYTE *f = g_ft_m + 0x1c102;
    if (!memcmp(f, pro, sizeof(pro))) return 0;
    if (!logged) {
        char mod[MAX_PATH] = "?";
        HMODULE h = NULL;
        DWORD to = f[0] == 0xE9 ? (DWORD)(f + 5) + *(DWORD *)(f + 1) : 0;
        if (to && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                     (LPCSTR)to, &h)) GetModuleFileNameA(h, mod, sizeof(mod));
        logf("forcetunnel: SIMNTWRK+0x1c102 (tunnel builder) is detoured (first byte 0x%02X, to 0x%08lX in %s): rail drags "
             "stay stock (monorail), roads are still forced", f[0], to, mod);
        logged = 1;
    }
    return 1;
}

/* NULL = force tunnel usable now; else the reason (for the road panel's tooltip, roadmenu) */
static const char *ft_blocked_why(void) {
    if (g_ft_on != 1) return SC3TR(ft_es(), "forcetunnel.off", "Túnel forzado desactivado (SC3NETMOD_FORCETUNNEL=0)",
                                   "Force tunnel is turned off (SC3NETMOD_FORCETUNNEL=0)");
    if (force_span_mp_unusable()) return SC3TR(ft_es(), "forcetunnel.mp", "El túnel forzado no está disponible en una partida multijugador",
                                      "Force tunnel is not available in a multiplayer session");
    return NULL;
}
__declspec(dllexport) const char *__cdecl sc3_force_tunnel_blocked(int net) {
    if (net == 2 && g_ft_m && ft_rail_detoured())
        return SC3TR(ft_es(), "forcetunnel.monorail", "Otro mod maneja los túneles de tren (monorriel)",
                     "Another mod handles rail tunnels (monorail)");
    return ft_blocked_why();
}

/* ---------------------------------------------------------------- the drag highlighter across the question */
/* The stock drag build keeps only the cells the drag highlighter still marks valid (FUN_10014a23: SIMNTWRK
   FUN_10021b37()->vt+0x8c vt+0x30 answers 0x23 when the cell's grid byte has low nibble 1; grid rows at
   [[[obj+0x6c]+0xc]+0xc], the code at obj+0x2c; re/tools/netmod/nb_drive.py). Our question is modal and comes BEFORE
   that filter (the stock tunnel question comes after it): moving the mouse to answer it redraws the highlighter, then
   no cell is valid and the build returns 0 (measured 2026-12-06 with the real Road tool: "Si", nothing built, funds
   unchanged). So the cells we pass and the code are saved before the question and put back after it. */
typedef void *(__cdecl *PFN_FtGet0)(void);
typedef BYTE *(__fastcall *PFN_FtHlObj)(void *o, void *edx);
static BYTE *ft_hl_obj(void) {
    __try {
        void *g0 = ((PFN_FtGet0)(g_ft_m + 0x21b37))();
        return g0 ? ((PFN_FtHlObj)FTV(g0, 0x8c))(g0, 0) : NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
static BYTE *ft_hl_byte(BYTE *g, int x, int z) {
    BYTE **rows = *(BYTE ***)(*(BYTE **)(*(BYTE **)(g + 0x6c) + 0xc) + 0xc);
    return rows[x] + z;
}
#define FT_HLMAX (4 * FTR_MAX)
static struct { BYTE *g; DWORD code; int n, x[FT_HLMAX], z[FT_HLMAX]; BYTE b[FT_HLMAX]; } g_ft_hl;
/* keep: 0 = start over, 1 = add these cells to the ones saved (the rows of one question) */
static void ft_hl_save_n(DWORD *sub, int cnt, int keep) {
    int k;
    if (!keep) {
        g_ft_hl.g = ft_hl_obj(); g_ft_hl.n = 0;
        if (!g_ft_hl.g) return;
        __try { g_ft_hl.code = *(DWORD *)(g_ft_hl.g + 0x2c); } __except (EXCEPTION_EXECUTE_HANDLER) { g_ft_hl.g = NULL; }
    }
    if (!g_ft_hl.g) return;
    __try {
        for (k = 0; k < cnt && g_ft_hl.n < FT_HLMAX; k++) {
            int i = g_ft_hl.n;
            g_ft_hl.x[i] = (int)sub[3 * k] >> 8; g_ft_hl.z[i] = (int)sub[3 * k + 1] >> 8;
            g_ft_hl.b[i] = *ft_hl_byte(g_ft_hl.g, g_ft_hl.x[i], g_ft_hl.z[i]);
            g_ft_hl.n++;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_ft_hl.n = 0; }
}
static void ft_hl_save(DWORD *sub) { ft_hl_save_n(sub, 4, 0); }
static void ft_hl_restore(void) {
    int k, changed = 0;
    if (!g_ft_hl.g || !g_ft_hl.n) return;
    __try {
        if (*(DWORD *)(g_ft_hl.g + 0x2c) != g_ft_hl.code) { *(DWORD *)(g_ft_hl.g + 0x2c) = g_ft_hl.code; changed++; }
        for (k = 0; k < g_ft_hl.n; k++) {
            BYTE *p = ft_hl_byte(g_ft_hl.g, g_ft_hl.x[k], g_ft_hl.z[k]);
            if (*p != g_ft_hl.b[k]) { *p = g_ft_hl.b[k]; changed++; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcetunnel: the drag highlighter could not be put back"); }
    if (changed) logf("forcetunnel: the question changed the drag highlighter (%d value(s)), put back", changed);
}

/* ---------------------------------------------------------------- planned rows (round 3) */
static void ftr_store(int k) {
    FtRow *r = &g_ftr[k];
    r->net = g_ft.net; r->x0 = g_ft.x0; r->z0 = g_ft.z0; r->dx = g_ft.dx; r->dz = g_ft.dz; r->n = g_ft.n; r->L = g_ft.L;
    r->dir = g_ft.dir; r->nv = g_ft.nv > FT_MAXMOVE ? FT_MAXMOVE : g_ft.nv; r->h = g_ft.h; r->used = 0;
    r->up = g_ft.up; r->down = g_ft.down; r->c_tun = g_ft.c_tun; r->c_earth = g_ft.c_earth; r->c_road = g_ft.c_road;
    memcpy(r->vx, g_ft.vx, r->nv * sizeof(short)); memcpy(r->vz, g_ft.vz, r->nv * sizeof(short)); memcpy(r->vto, g_ft.vto, r->nv);
}
static void ftr_load(int k) {
    FtRow *r = &g_ftr[k];
    g_ft.net = r->net; g_ft.x0 = r->x0; g_ft.z0 = r->z0; g_ft.dx = r->dx; g_ft.dz = r->dz; g_ft.n = r->n; g_ft.L = r->L;
    g_ft.dir = r->dir; g_ft.nv = r->nv; g_ft.h = r->h; g_ft.up = r->up; g_ft.down = r->down; g_ft.c_tun = r->c_tun;
    g_ft.c_earth = r->c_earth; g_ft.c_road = r->c_road;
    memcpy(g_ft.vx, r->vx, r->nv * sizeof(short)); memcpy(g_ft.vz, r->vz, r->nv * sizeof(short)); memcpy(g_ft.vto, r->vto, r->nv);
    r->used = 1;
}
/* the planned row this drag is (same network, first cell, last planned cell inside the drag), -1 = none */
static int ftr_match(int net, DWORD *pts, DWORD cnt) {
    int k, x = (int)pts[0] >> 8, z = (int)pts[1] >> 8;
    for (k = 0; k < g_ftr_n; k++) {
        FtRow *r = &g_ftr[k];
        if (r->used || r->net != net || r->x0 != x || r->z0 != z || (DWORD)r->n > cnt) continue;
        if (((int)pts[3 * (r->n - 1)] >> 8) != r->x0 + (r->n - 1) * r->dx || ((int)pts[3 * (r->n - 1) + 1] >> 8) != r->z0 + (r->n - 1) * r->dz)
            continue;
        return k;
    }
    return -1;
}

/* Every row of a multi-row drag, before row 1 is built (sc3_force_span_rows, roadmenu's road build vt+0x94). Rows are
   the path's 12-byte points rb[k] .. re[k]-1 in build order. Returns 2 = not forced here (build as before), 1 = every
   row planned and accepted with ONE question (total of all rows), 0 = nothing to build: a row was refused (one reason,
   shown after the Apply, nothing moved or charged) or the player said No. */
static int ftr_plan_rows(void *mgr, int net, int nrows, const DWORD *pts, const int *rb, const int *re, LONG cell_cost) {
    char why[300], b[400], q[400], f[400];
    int k, nr = 0, nvsum = 0, L = 0;
    unsigned __int64 total = 0;
    __int64 funds;
    void *bud = *(void **)((BYTE *)mgr + 0x38);
    if (force_span_load() != 1 || g_ft_on != 1 || (net != 1 && net != 2) || (net == 2 && ft_rail_detoured()) || force_span_mp_off())
        return 2;
    if (nrows > FTR_MAX) { logf("### forcetunnel: %d rows, more than %d: planned row by row", nrows, FTR_MAX); return 2; }
    if (g_ft_batch < 0) sc3_force_span_batch(1);     /* the caller opens the batch first; be safe */
    InterlockedExchange(&g_ftr_on, 0);
    g_ftr_n = 0;
    g_ftr_planning = 1;
    for (k = 0; k < nrows; k++) {
        int cnt = re[k] - rb[k];
        if (cnt <= 0) continue;
        if (!ft_plan(mgr, net, (DWORD *)(pts + 3 * rb[k]), (DWORD)cnt, (DWORD)(cell_cost * cnt), why, sizeof(why))) {
            g_ftr_planning = 0;
            logf("forcetunnel: rows: row %d of %d refused while planning: nothing built", k + 1, nrows);
            _snprintf(b, sizeof(b), SC3TR(ft_es(), "forcetunnel.rowwhy", "fila %d de %d: %s", "row %d of %d: %s"), k + 1, nrows, why);
            b[sizeof(b) - 1] = 0;
            ft_refuse(mgr, b);
            g_ftr_n = 0;
            return 0;
        }
        g_ft.c_road = (DWORD)(cell_cost > 0 ? cell_cost : 0) * 2;
        ftr_store(g_ftr_n++);
        ftb_add_row();
        total += g_ft.c_tun + g_ft.c_earth + g_ft.c_road;
        nvsum += g_ft.nv;
        if (g_ft.L > L) L = g_ft.L;
        nr++;
        logf("forcetunnel: rows: row %d of %d planned: (%d,%d)+%d x (%d,%d) h=%d, %d vertices (+%lu -%lu), cost tunnel %lu + "
             "earth %lu + road %lu", k + 1, nrows, g_ft.x0, g_ft.z0, g_ft.n, g_ft.dx, g_ft.dz, g_ft.h, g_ft.nv, g_ft.up, g_ft.down,
             g_ft.c_tun, g_ft.c_earth, g_ft.c_road);
    }
    g_ftr_planning = 0;
    if (!nr) return 2;
    funds = ((PFN_FtFunds)FTV(bud, 0x10))(bud, 0);
    if (funds < (__int64)total) {
        logf("forcetunnel: rows: %d rows cost %I64u, funds %I64d: nothing built", nr, total, funds);
        ft_refuse(mgr, SC3TR(ft_es(), "forcetunnel.money", "no alcanza el dinero", "there is not enough money"));
        g_ftr_n = 0;
        return 0;
    }
    /* one question for all rows (the stock question slot vt+0x140; roadmenu's wrapper passes it through: no row open) */
    for (k = 0; k < g_ftr_n; k++) {
        FtRow *r = &g_ftr[k];
        const DWORD *rp = NULL;
        int j;
        for (j = 0; j < nrows; j++)
            if (re[j] > rb[j] && ((int)pts[3 * rb[j]] >> 8) == r->x0 && ((int)pts[3 * rb[j] + 1] >> 8) == r->z0) { rp = pts + 3 * rb[j]; break; }
        if (rp) {
            DWORD sub[12];
            memcpy(sub, rp, 24); memcpy(sub + 6, rp + 3 * (r->n - 2), 24);
            ft_hl_save_n(sub, 4, k > 0);
        }
    }
    InterlockedIncrement(&g_ft_n_ask);
    _snprintf(q, sizeof(q), SC3TR(ft_es(), "forcetunnel.ask_rows",
              "¿Construir %d túneles de %d celdas por %%s? Incluye mover el terreno en %d puntos.",
              "Build %d tunnels of %d cells for %%s? This includes moving the ground at %d points."), nr, L, nvsum);
    q[sizeof(q) - 1] = 0;
    ft_fmt_money(f, sizeof(f), q, 1);
    if (!ft_dialog(mgr, f, total > 0x7fffffff ? 0x7fffffff : (int)total)) {
        InterlockedIncrement(&g_ft_n_no);
        logf("forcetunnel: rows: declined (%d rows, %I64u): nothing built", nr, total);
        InterlockedExchange(&g_ft_batch, 0);
        g_ftr_n = 0;
        return 0;
    }
    InterlockedIncrement(&g_ft_n_yes);
    ft_hl_restore();
    InterlockedExchange(&g_ft_batch, 1);
    InterlockedExchange(&g_ftr_on, 1);
    logf("forcetunnel: rows: %d rows accepted, %I64u (one question), funds %I64d", nr, total, funds);
    return 1;
}

/* ---------------------------------------------------------------- slot +0xf0: the drag build */
static char __fastcall ft_drag(void *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5,
                               DWORD *pts, DWORD cnt, DWORD a8) {
    char why[300], q[400], f[400];
    char r;
    DWORD sub[12];
    (void)edx;
    if (force_span_load() != 1 || (net != 1 && net != 2) || !pts || !cnt || (net == 2 && ft_rail_detoured()))
        return ((PFN_FtDrag)g_ft_orig_drag)(mgr, 0, a1, a2, net, cost, a5, pts, cnt, a8);
    if (force_span_mp_off()) {
        /* a session: only sc3mp's apply reaches here with the RECORDED mode (MPFORCE, sc3netmod_forcespan.c); anything
           else in a session (no such caller today: sc3mp swallows the tool's call) builds stock, as before */
        static int said;
        if (!said) { logf("forcetunnel: multiplayer session: forced mode ignored, drags build stock"); said = 1; }
        return ((PFN_FtDrag)g_ft_orig_drag)(mgr, 0, a1, a2, net, cost, a5, pts, cnt, a8);
    }
    if (g_ft_batch == 0) { logf("forcetunnel: row skipped (this avenue was declined or refused)"); return 0; }
    g_ft.armed = 0;
    if (g_ftr_on) {   /* round 3: the rows were planned and accepted before row 1: build this row's stored plan */
        int k = ftr_match((int)net, pts, cnt);
        if (k >= 0) {
            ftr_load(k);
            g_ft.c_road = (DWORD)(((unsigned __int64)cost * 2) / (DWORD)g_ft.n);
            logf("forcetunnel: planned row %d of %d: (%d,%d)+%d x (%d,%d) h=%d, %d vertices", k + 1, g_ftr_n, g_ft.x0, g_ft.z0,
                 g_ft.n, g_ft.dx, g_ft.dz, g_ft.h, g_ft.nv);
            memcpy(sub, pts, 24);
            memcpy(sub + 6, pts + 3 * (g_ft.n - 2), 24);
            goto build;
        }
        logf("### forcetunnel: a row (%d,%d) x %lu cells was not among the %d planned rows: planned live", (int)pts[0] >> 8,
             (int)pts[1] >> 8, cnt, g_ftr_n);
    }
    if (!ft_plan(mgr, (int)net, pts, cnt, cost, why, sizeof(why))) { ft_refuse(mgr, why); return 0; }
    logf("forcetunnel: plan net=%d cells (%d,%d)+%d x (%d,%d): h=%d, tunnel %d cells, %d vertices move (+%lu -%lu units), "
         "cost tunnel %lu + earth %lu + road %lu (stock road cost %lu)", (int)net, g_ft.x0, g_ft.z0, g_ft.n, g_ft.dx, g_ft.dz,
         g_ft.h, g_ft.L, g_ft.nv, g_ft.up, g_ft.down, g_ft.c_tun, g_ft.c_earth, g_ft.c_road, cost);
    memcpy(sub, pts, 24);
    memcpy(sub + 6, pts + 3 * (g_ft.n - 2), 24);               /* g_ft.n: a dropped off-axis last cell is not passed */
    ft_hl_save(sub);
    if (g_ft_batch != 1) {
        InterlockedIncrement(&g_ft_n_ask);
        if (g_ft.up + g_ft.down)
            _snprintf(q, sizeof(q), SC3TR(ft_es(), "forcetunnel.ask_earth",
                      "¿Construir un túnel de %d celdas por %%s? Incluye mover el terreno en %d puntos.",
                      "Build a %d-cell tunnel for %%s? This includes moving the ground at %d points."),
                      g_ft.L, g_ft.nv);
        else
            _snprintf(q, sizeof(q), SC3TR(ft_es(), "forcetunnel.ask", "¿Construir un túnel de %d celdas por %%s?",
                      "Build a %d-cell tunnel for %%s?"), g_ft.L);
        q[sizeof(q) - 1] = 0;
        ft_fmt_money(f, sizeof(f), q, 1);
        if (!ft_dialog(mgr, f, (int)(g_ft.c_tun + g_ft.c_earth + g_ft.c_road))) {
            InterlockedIncrement(&g_ft_n_no);
            logf("forcetunnel: declined");
            if (g_ft_batch == 2) InterlockedExchange(&g_ft_batch, 0);
            return 0;
        }
        InterlockedIncrement(&g_ft_n_yes);
        if (g_ft_batch == 2) InterlockedExchange(&g_ft_batch, 1);
        ft_hl_restore();
    }
build:
    g_ft.armed = 1;
    {   /* the stock drag gets only the run's four end cells (road, portal, portal, road): given every cell it consumes
           existing pieces on the cells above the tunnel (measured: a road dead end on the run line, piece 11225 at
           74,20, was gone after the build; crossings 76,26 rail and 80,26 road survived). The +0x13c hook then keeps
           only the two road cells. */
        void *bud = *(void **)((BYTE *)mgr + 0x38);
        __int64 f0 = ((PFN_FtFunds)FTV(bud, 0x10))(bud, 0), f1;
        r = ((PFN_FtDrag)g_ft_orig_drag)(mgr, 0, a1, a2, net, g_ft.c_road, a5, sub, 4, a8);
        f1 = ((PFN_FtFunds)FTV(bud, 0x10))(bud, 0);
        if (g_ft.armed) {
            /* a Yes must build or say why: the stock drag stopped before its tunnel call (no valid cell left, or the
               funds test); nothing of ours was charged (our charge is in the +0x13c hook) */
            logf("### forcetunnel: the drag build returned %d without reaching the tunnel call; funds %I64d -> %I64d",
                 (int)r, f0, f1);
            g_ft.armed = 0;
            ft_refuse(mgr, SC3TR(ft_es(), "forcetunnel.notbuilt", "el juego no aceptó el arrastre, no se construyó nada",
                                 "the game did not accept the drag, nothing was built"));
        }
    }
    g_ft.armed = 0;
    return r;
}

/* ---------------------------------------------------------------- slot +0x13c: the tunnel builder */
static DWORD g_ft_ebp, g_ft_ret;

static char __fastcall ft_tun(void *mgr, void *edx, DWORD occ, DWORD cnt, DWORD net,
                              DWORD f0, DWORD f1, DWORD f2, DWORD l0, DWORD l1, DWORD l2,
                              DWORD p0, DWORD p1, DWORD p2, DWORD *out, DWORD q1, DWORD q2) {
    BYTE *fp = (BYTE *)g_ft_ebp;
    DWORD *list, *node, first[3], last[3], id, pt[3], *tab;
    int k, bad = 0, xe, ze, xx, zx;
    (void)edx;
    if (!g_ft.armed || (int)net != g_ft.net || g_ft_ret != (DWORD)g_ft_m + 0x14fa9) goto stock;
    g_ft.armed = 0;
    list = (DWORD *)(fp - 0x14);
    node = (DWORD *)*list;                       /* sentinel */
    {   /* P0 and Pn-1 anywhere in the path: where the drag crosses a network the game appends cells (vt+0xc0) */
        DWORD *q;
        int f0 = 0, f1 = 0, nn = 0, xl = g_ft.x0 + (g_ft.n - 1) * g_ft.dx, zl = g_ft.z0 + (g_ft.n - 1) * g_ft.dz;
        for (q = (DWORD *)node[0]; q != node && nn < 4096; q = (DWORD *)q[0], nn++) {
            int qx = (int)q[2] >> 8, qz = (int)q[3] >> 8;
            if (!f0 && qx == g_ft.x0 && qz == g_ft.z0) { memcpy(first, q + 2, 12); f0 = 1; }
            if (!f1 && qx == xl && qz == zl) { memcpy(last, q + 2, 12); f1 = 1; }
        }
        if (nn != 4) logf("forcetunnel: the drag build's path holds %d cells for the 4 end cells it was given (cells the "
                          "game added); the tunnel uses its two ends", nn);
        if (!f0 || !f1) goto mismatch;
    }
    /* terrain, with the stock portal call */
    for (k = 0; k < g_ft.nv; k++)
        if (!((PFN_FtPlace)(g_ft_m + 0x9613))(mgr, 0, g_ft.vx[k], g_ft.vz[k], g_ft.vto[k], net)) bad++;
    if (bad) logf("### forcetunnel: %d of %d vertices refused by FUN_10009613 after the plan passed", bad, g_ft.nv);
    /* the two portal pieces, as FUN_1001c102 writes them */
    tab = (DWORD *)(g_ft_m + (net == 1 ? 0x31fd8 : 0x31fe8));
    xe = g_ft.x0 + g_ft.dx; ze = g_ft.z0 + g_ft.dz;
    xx = g_ft.x0 + (g_ft.n - 2) * g_ft.dx; zx = g_ft.z0 + (g_ft.n - 2) * g_ft.dz;
    if ((id = tab[g_ft.dir]) != 0) {
        pt[0] = (DWORD)xe << 8; pt[1] = (DWORD)ze << 8; pt[2] = 0x7fffffff;
        ((PFN_FtPiece)(g_ft_m + 0x8919))(mgr, 0, occ, pt, id, g_ft.h, g_ft.dir, g_ft.L);
    }
    if ((id = tab[(g_ft.dir + 2) & 3]) != 0) {
        pt[0] = (DWORD)xx << 8; pt[1] = (DWORD)zx << 8; pt[2] = 0x7fffffff;
        ((PFN_FtPiece)(g_ft_m + 0x8919))(mgr, 0, occ, pt, id, g_ft.h, (g_ft.dir + 2) & 3, g_ft.L);
    }
    {
        void *bud = *(void **)((BYTE *)mgr + 0x38);
        ((PFN_FtU1)FTV(bud, 0x14))(bud, 0, g_ft.c_tun + g_ft.c_earth);
    }
    /* the path becomes [P0, Pn-1]; the caller pops the last cell and pushes *out (= Pn-1) */
    while ((DWORD *)((DWORD *)*list)[0] != (DWORD *)*list) ((PFN_FtList)(g_ft_m + 0x1b47e))(list, 0);
    ((PFN_FtPush)(g_ft_m + 0x4136))(list, 0, first);
    ((PFN_FtPush)(g_ft_m + 0x4136))(list, 0, last);
    out[0] = last[0]; out[1] = last[1]; out[2] = last[2];
    InterlockedIncrement(&g_ft_n_built);
    if (!g_ftr_on) ftb_add_row();   /* planned rows (round 3) were added while planning */
    logf("forcetunnel: built: portals (%d,%d) and (%d,%d) at h=%d, length %d, dir %d, %d vertices moved, charged %lu",
         xe, ze, xx, zx, g_ft.h, g_ft.L, g_ft.dir, g_ft.nv, g_ft.c_tun + g_ft.c_earth);
    return 1;
mismatch:
    /* the player accepted a tunnel: never build a surface road instead. Path -> its first cell only, caller pops it and
       pushes *out = that same cell, so at most that one road cell is built (it is P0 or a cell of the drag) */
    logf("### forcetunnel: the drag build's path does not hold both ends of the planned run; nothing built but its first cell");
    if ((DWORD *)node[0] != node) {
        memcpy(first, (DWORD *)node[0] + 2, 12);
        while ((DWORD *)((DWORD *)*list)[0] != (DWORD *)*list) ((PFN_FtList)(g_ft_m + 0x1b47e))(list, 0);
        ((PFN_FtPush)(g_ft_m + 0x4136))(list, 0, first);
        out[0] = first[0]; out[1] = first[1]; out[2] = first[2];
        return 1;
    }
stock:
    return ((PFN_FtTun)g_ft_orig_tun)(mgr, 0, occ, cnt, net, f0, f1, f2, l0, l1, l2, p0, p1, p2, out, q1, q2);
}

/* the slot is called from FUN_10014a23 only (0x10014fa3): keep its frame pointer and return address */
static __declspec(naked) void ft_tun_thunk(void) {
    __asm {
        mov dword ptr [g_ft_ebp], ebp
        mov eax, dword ptr [esp]
        mov dword ptr [g_ft_ret], eax
        jmp ft_tun
    }
}

/* ---------------------------------------------------------------- temporary key F9 */
static WNDPROC g_ft_oldproc;

static LRESULT CALLBACK ft_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (force_span_dialog_msg(m)) return 0;           /* a refusal posted from inside a drag */
    if (m == WM_KEYDOWN && wp == VK_F9 && !(lp & 0x40000000)) {
        const char *why = ft_blocked_why();
        if (why && sc3_force_span_get() != 1) { logf("forcetunnel: F9 refused: %s", why); MessageBeep(MB_ICONHAND); return 0; }
        sc3_force_span_set(sc3_force_span_get() == 1 ? 0 : 1);
        logf("forcetunnel: F9 -> mode %d", sc3_force_span_get());
        MessageBeep(sc3_force_span_get() == 1 ? MB_ICONASTERISK : MB_OK);
        return 0;
    }
    if (m == WM_KEYUP && wp == VK_F9) return 0;
    return CallWindowProcA(g_ft_oldproc, h, m, wp, lp);
}

static BOOL CALLBACK ft_enum(HWND h, LPARAM p) {
    DWORD pid = 0;
    char cls[64];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || !GetClassNameA(h, cls, sizeof(cls))) return TRUE;
    if (GetWindow(h, GW_OWNER)) return TRUE;
    *(HWND *)p = h;
    return FALSE;
}

static DWORD WINAPI ft_key_thread(LPVOID p) {
    HWND h = NULL;
    int k;
    (void)p;
    for (k = 0; k < 1200 && !h; k++) { Sleep(500); EnumWindows(ft_enum, (LPARAM)&h); }
    if (!h) return 0;
    Sleep(2000);                                   /* after tmpl / rbt subclass theirs (they chain too) */
    g_ft_hwnd = h;
    g_ft_oldproc = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)ft_wndproc);
    logf("forcetunnel: window 0x%08lX subclassed for F9", (DWORD)h);
    for (;;) {
        Sleep(10000);
        if (g_ft_n_ask || g_ft_n_refused)
            logf("stats(forcetunnel): asked=%ld yes=%ld no=%ld refused=%ld built=%ld", g_ft_n_ask, g_ft_n_yes, g_ft_n_no,
                 g_ft_n_refused, g_ft_n_built);
    }
}

/* ---------------------------------------------------------------- install */
/* FTSLOTWRAP (round 12-09, stream ftberlin): a manager vtable slot we only call through (+0x138 highway tunnel, +0x140
   question) counts as shipped when it holds the stock SIMNTWRK function OR a wrapper in another module. Until 12-08b only
   the stock address passed: sc3resize's roadmenu wraps +0x140 (rdm_ask, one question per avenue) from its own thread,
   and when that thread got there before this install (measured 2026-12-09, Berlin, dev tree = sc3mods-2026-12-08b:
   +0x140 = sc3resize.dll+0x82e0) FORCETUNNEL switched itself off for the whole session: the Road panel greyed the box
   ("SC3NETMOD_FORCETUNNEL=0") and F9 did nothing. Our calls go through the vtable, so the wrapper runs as for the stock
   builders. A slot pointing elsewhere inside SIMNTWRK is another build: still refused. Off (old strict test):
   SC3NETMOD_FTSLOTWRAP=0. */
static int ft_slot_ok(BYTE *m, DWORD slot, DWORD rva) {
    DWORD v = *(DWORD *)(m + 0x2c7bc + slot);
    HMODULE own = NULL;
    char mn[MAX_PATH];
    if (v == (DWORD)m + rva) return 1;
    if (env_off("SC3NETMOD_FTSLOTWRAP")) return 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)v, &own) ||
        !own || (BYTE *)own == m)
        return 0;
    mn[0] = 0;
    GetModuleFileNameA(own, mn, sizeof(mn));
    logf("forcetunnel: slot +0x%lX already wrapped (0x%08lX in %s), calling through it", slot, v, mn);
    return 1;
}

static int forcetunnel_install(BYTE *m) {
    DWORD *s_drag = (DWORD *)(m + 0x2c7bc + 0xf0), *s_tun = (DWORD *)(m + 0x2c7bc + 0x13c), v;
    int ok = 0;
    if (env_off("SC3NETMOD_FORCETUNNEL")) { logf("forcetunnel: off (SC3NETMOD_FORCETUNNEL=0)"); g_ft_on = 0; return 0; }
    if (!ft_slot_ok(m, 0x140, 0x6018) || !ft_slot_ok(m, 0x138, 0x1ca1a)) {
        logf("### forcetunnel: manager vtable 0x1002c7bc does not hold the shipped +0x138 / +0x140 - FORCETUNNEL OFF");
        g_ft_on = 0;
        return 0;
    }
    g_ft_m = m;
    if (*s_drag != (DWORD)m + 0x14a23) logf("forcetunnel: slot +0xf0 already wrapped (0x%08lX), chaining", *s_drag);
    if (*s_tun != (DWORD)m + 0x1c102) logf("forcetunnel: slot +0x13c already wrapped (0x%08lX), chaining", *s_tun);
    g_ft_orig_drag = *s_drag; g_ft_orig_tun = *s_tun;
    v = (DWORD)ft_drag;      ok += write_code((BYTE *)s_drag, &v, 4);
    v = (DWORD)ft_tun_thunk; ok += write_code((BYTE *)s_tun, &v, 4);
    if (force_span_dialog_install(m)) ok++;
    else logf("### forcetunnel: 0x100060dc is not the shipped call; questions use the stock tunnel text");
    g_ft_on = 1;
    logf("forcetunnel: on, %d of 3 patches (slot +0xf0 drag, slot +0x13c tunnel, dialog text 0x100060dc); mode %d "
         "(SC3NETMOD_FORCESPAN), key F9", ok, force_span_load());
    CreateThread(NULL, 0, ft_key_thread, NULL, 0, NULL);
    return ok;
}
