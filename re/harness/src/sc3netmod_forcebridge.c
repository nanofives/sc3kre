/* sc3netmod_forcebridge.c - FORCEBRIDGE block of sc3netmod.dll (task forcebridge, round 2026-12-06).
 * Owner request 2026-12-06: "a button to force bridge, be able to build bridges on land".
 * #included by sc3netmod.c after sc3netmod_stylepick.c; watcher() calls forcebridge_install(m) once SIMNTWRK maps.
 * Off: SC3NETMOD_FORCEBRIDGE=0. Mode: sc3_force_span_get() == 2 (sc3netmod_forcespan.c, owned by stream forcetunnel;
 * env SC3NETMOD_FORCESPAN=2, F10 toggles 0 <-> 2, the road tool button of stream roadmenu calls sc3_force_span_set).
 *
 * The stock rule (SIMNTWRK, image base 0x10000000, re/analysis/FORCE_BRIDGE.md):
 *   drag commit FUN_10014a23 (manager vt+0xf0) -> for netType 1..3, when that network's Bridges vector is not empty
 *   and the path holds more than 3 cells, manager vt+0x144 = FUN_1000122a(p1, path, netType, bridges, out, out) ret
 *   0x18. FUN_1000122a walks the path: the span is the first run of cells where terrain (manager +0x30) vt+0x54
 *   IsWater(x, z) holds (call 0x100012eb -> FUN_10016d69), the run must be followed by a dry cell, no run cell may
 *   hold a surface occupant (manager +0x3c vt+0x78 at 0x10001304), and the deck base is the lowest vertex altitude
 *   of the run (FUN_1001a5b5 at 0x10001368 / 0x100013b9 = terrain vt+0x48, the water surface on water). Then the
 *   record choice, the cost question 0x28b, the approach terraform, the span lowering and the pieces.
 *   It returns 0 when there was no span (FUN_10014a23 then builds the plain road) and 1 when it handled the drag.
 *
 * FORCEBRIDGE, mode 2, road (1) and rail (2) only:
 *   1. slot +0x144 is wrapped. A straight drag of at least FB_MINCELLS cells is a forced bridge: the span ("band") is
 *      the drag minus FB_APPROACH cells at each end, so the stock ramps and approaches land inside the drag. Every band
 *      cell must be free of a surface occupant other than major type 5 (trees: the stock road test FUN_10009c65 lets
 *      a network replace those). Heights: ends = the lowest vertex of each end's 4 approach cells, the deck surface =
 *      the lower end + SC3NETMOD_FBRAISE (default -2: a stock shore stands 2 above its water, and the stock approach
 *      geometry, +1..+5 over the surface, only passes the approach builder vt+0x150 = FUN_100077e7 with that step;
 *      measured: surface = ground fails there, refusal 0x285 after a half-built near side). Span ground higher than
 *      both ends (a ridge) is refused. Every refusal comes BEFORE the stock builder runs (no terraform, no charge):
 *      the stock bridge refusal dialog vt+0x140(0x285, 0), the reason in sc3netmod.log. Not straight or shorter than 9
 *      cells: the stock path (a plain road).
 *   2. the water test call 0x100012eb answers "water" for band cells and "dry" for the rest of the drag; the occupant
 *      check 0x10001302 (`mov eax,[ecx]; call [eax+0x78]`, 5 bytes -> call) does not count trees on band cells.
 *   3. the altitude calls 0x10001368 / 0x100013b9 (walk) and 0x10001dbb / 0x10001df4 (the span-lowering loop) read
 *      the deck surface on the span, so the deck pieces stand at it and the ground under them keeps its shape.
 *   The stock builder then does everything else unchanged (record, cost, question, terraform, pieces, refusals).
 *   4. fb_forced: the drag box's vertex heights go back when the stock builder refuses after terraforming.
 * Round 2 (2026-12-06): refusal reasons in the game's Engineer's Report (force_span_dialog, sc3netmod_forcespan.c);
 * multi-row drags share one plan (export sc3_force_bridge_batch); the road tool panel asks sc3_force_bridge_blocked;
 * UNDER (section below): a road under a rail viaduct / a rail line under a road bridge on deck cells, both orders,
 * package bridge_underpass (ids 30100..30111). SC3NETMOD_FBTRACE=1: diagnostic log. Notes: re/analysis/FORCE_BRIDGE.md.
 */
#include <intrin.h>        /* _ReturnAddress */
#include "sc3netmod_forcespan.c"
#include "sc3lang.h"
#include "sc3mp_mod.h"   /* sc3mp_running(): a multiplayer session */

/* MPFORCE (stream mpforce 2026-12-09): the drag-shaping hooks (slot +0x158 deck pass, the Rail tool's predicate, the
   FBWATER compute) do not depend on the mode's owner: on the recording PC they shape the drag the record carries (its
   cells and highlight codes), at sc3mp's apply every PC runs them on the same city. So in a session they stay on unless
   the session cannot replay forced drags (SC3NETMOD_MPFORCE=0, or an sc3mp.dll without the netrows export). */
static int fb_mp_drag_off(void) { return force_span_mp_unusable(); }

#define FB_APPROACH 4         /* cells the stock builder needs before / after the span: -4..-1, +1..+4 */
#define FB_MINCELLS (2 * FB_APPROACH + 1)
#define FB_RAISE (-2)         /* deck surface = highest band vertex - 2: a stock shore sits 2 above its water */

typedef char (__fastcall *PFN_FbAlt)(void *mgr, void *edx, int x, int z, BYTE *out);     /* FUN_1001a5b5 ret 0xc */
typedef char (__fastcall *PFN_FbGet)(void *layer, void *edx, int *cell, void **obj);     /* layer vt+0x78 ret 8 */
typedef char (__fastcall *PFN_FbAsk)(void *mgr, void *edx, DWORD msg, int cost);        /* vt+0x140 ret 8 */
typedef void (__fastcall *PFN_FbRel)(void *obj, void *edx);                              /* obj vt+8 */

static DWORD g_fb_orig144, g_fb_water, g_fb_alt;
static volatile LONG g_fb_on;          /* set by fb_prepare for the FUN_1000122a call it precedes */
static int g_fb_axis, g_fb_fixed, g_fb_lo, g_fb_hi;   /* axis 0: x varies in [lo,hi], z == fixed; axis 1 swapped */
static BYTE g_fb_surf;
static int g_fb_raise = FB_RAISE;
static HWND g_fb_hwnd;
static int g_fb_armed;
static int g_fb_trace;
static volatile LONG g_fb_batch;     /* sc3_force_bridge_batch: rows of one multi-row drag */
static struct { int on, refused, axis, fixed, lo, hi; BYTE surf; } g_fb_plan;
static WNDPROC g_fb_oldproc;
static volatile LONG g_fb_n_forced, g_fb_n_refused, g_fb_n_stock, g_fb_n_water, g_fb_n_alt, g_fb_n_keep;

typedef char (__fastcall *PFN_FbMajor)(void *obj, void *edx);                           /* occupant vt+0x54 */

/* layer +0x3c vt+0x78 at a cell, filtered as the stock road test FUN_10009c65 does: an occupant of major type 5
   (vt+0x54) does not count (the network replaces it). Returns 1 = a blocking occupant. */
static int fb_blocked(void *layer, int *cell) {
    void *obj = NULL;
    char hit, major = 0;
    __try {
        hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &obj);
        if (!hit || !obj) return 0;
        major = ((PFN_FbMajor)VT(obj, 0x54))(obj, 0);
        ((PFN_FbRel)VT(obj, 8))(obj, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 1; }
    return major != 5;
}

static int fb_es(void) {
    const char *c = sc3lang_code(0);
    return c && c[0] == 'e' && c[1] == 's';
}

static int fb_in_band(int x, int z) {
    if (g_fb_axis == 0) return z == g_fb_fixed && x >= g_fb_lo && x <= g_fb_hi;
    return x == g_fb_fixed && z >= g_fb_lo && z <= g_fb_hi;
}

/* lowest / highest vertex altitude over the cells [a, b] of the drag line, both vertices across the road; -1 = off map */
static int fb_vext(BYTE *mgr, int a, int b, int want_max) {
    int i, k, best = want_max ? -1 : 256;
    for (i = a; i <= b; i++) for (k = 0; k < 2; k++) {
        int x = g_fb_axis ? g_fb_fixed + k : i, z = g_fb_axis ? i : g_fb_fixed + k;
        BYTE v = 0;
        if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v)) return -1;
        if (want_max ? v > best : v < best) best = v;
    }
    return best;
}
static int fb_vmin(BYTE *mgr, int a, int b) { return fb_vext(mgr, a, b, 0); }
static int fb_vmax(BYTE *mgr, int a, int b) { return fb_vext(mgr, a, b, 1); }

/* refuse the whole drag before anything is built or terraformed: the stock bridge refusal dialog, nothing charged */
/* refuse the whole drag before anything is built or terraformed, nothing charged: the game's own Engineer's Report with
   the reason in the game's text language (force_span_dialog, sc3netmod_forcespan.c; the stock bridge refusal text if
   the text hook is not in place), the detail in sc3netmod.log */
enum { FB_R_OCCUPIED = 1, FB_R_EDGE, FB_R_RIDGE, FB_R_COLUMN, FB_R_PIER, FB_R_UNDER, FB_R_PIPES, FB_R_BESIDE,
       FB_R_ULOOK, FB_R_UHIGH, FB_R_ULOW, FB_R_UDIG,     /* round 4 (underbridge2): under a deck */
       FB_R_PIPEFUNDS };                                 /* stream eu1024: no money to move the pipes / subway */
static const char *fb_reason(int r) {
    int es = fb_es();
    switch (r) {
    case FB_R_OCCUPIED: return SC3TR(es, "forcebridge.r_occupied",
        "No se puede forzar el puente: hay un edificio u otra red bajo el tramo",
        "Cannot force the bridge: a building or another network is under the span");
    case FB_R_EDGE: return SC3TR(es, "forcebridge.r_edge",
        "No se puede forzar el puente: el arrastre sale del mapa",
        "Cannot force the bridge: the drag leaves the map");
    case FB_R_RIDGE: return SC3TR(es, "forcebridge.r_ridge",
        "No se puede forzar el puente: el suelo supera a ambos extremos (Forzar t\xfa" "nel)",
        "Cannot force the bridge: the ground is higher than both ends (Force tunnel)");
    case FB_R_COLUMN: return SC3TR(es, "forcebridge.r_column",
        "No se puede forzar el puente: una columna caer\xed" "a sobre otra red",
        "Cannot force the bridge: a column would stand on another network");
    case FB_R_PIER: return SC3TR(es, "forcebridge.r_pier",
        "No se puede cruzar aqu\xed: una columna del puente est\xe1" " en el camino",
        "Cannot cross here: a bridge column stands in the way");
    case FB_R_UNDER: return SC3TR(es, "forcebridge.r_under",
        "No se puede pasar esta red bajo el puente aqu\xed" " (tipo de puente o nivel del suelo)",
        "Cannot pass this network under the bridge here (bridge type or ground level)");
    case FB_R_PIPES: return SC3TR(es, "forcebridge.r_pipes",
        "No se puede forzar el puente: hay tuber\xed" "as o metro bajo un acceso",
        "Cannot force the bridge: water pipes or subway under an approach");
    case FB_R_ULOOK: return SC3TR(es, "forcebridge.r_ulook",
        "No se puede pasar bajo este puente: su tipo no tiene cruce por debajo",
        "Cannot pass under this bridge: its type has no crossing underneath");
    case FB_R_UHIGH: return SC3TR(es, "forcebridge.r_uhigh",
        "No se puede pasar bajo el puente aqu\xed" ": el suelo est\xe1" " muy alto y la v\xed" "a tocar\xed" "a el tablero",
        "Cannot pass under the bridge here: the ground is too high and the line would touch the deck");
    case FB_R_ULOW: return SC3TR(es, "forcebridge.r_ulow",
        "No se puede pasar bajo el puente aqu\xed" ": el suelo est\xe1" " demasiado bajo bajo el tablero",
        "Cannot pass under the bridge here: the ground is too far below the deck");
    case FB_R_UDIG: return SC3TR(es, "forcebridge.r_udig",
        "No se puede pasar bajo el puente aqu\xed" ": algo junto al cruce impide mover el terreno",
        "Cannot pass under the bridge here: something beside the crossing blocks the earthworks");
    case FB_R_PIPEFUNDS: return SC3TR(es, "forcebridge.r_pipefunds",
        "No se puede forzar el puente: falta dinero para mover las tuber\xed" "as o el metro de un acceso",
        "Cannot force the bridge: not enough money to move the pipes or subway under an approach");
    case FB_R_BESIDE: return SC3TR(es, "forcebridge.r_beside",
        "No se puede forzar el puente: algo junto a un acceso impide mover el terreno",
        "Cannot force the bridge: something beside an approach blocks the earthworks");
    }
    return "";
}

static int g_fbx_quiet;                /* AVUNDER: the Road panel's preview asks (sc3_under_row_ok): no dialog, no count */
static int fb_refuse(BYTE *mgr, int reason, const char *detail, int a, int b) {
    char msg[256], body[400];
    int j = 0, k;
    const char *t = fb_reason(reason);
    _snprintf(msg, sizeof(msg), detail, a, b);
    msg[sizeof(msg) - 1] = 0;
    if (g_fbx_quiet) return 1;
    InterlockedIncrement(&g_fb_n_refused);
    logf("forcebridge: REFUSED, %s", msg);
    for (k = 0; t[k] && j < (int)sizeof(body) - 3; k++) {   /* the body is a printf format: double every % */
        if (t[k] == '%') body[j++] = '%';
        body[j++] = t[k];
    }
    body[j] = 0;
    force_span_dialog_later(g_fb_hwnd, mgr, body, 0x285);   /* shown after the drag (sc3netmod_forcespan.c, round 2) */
    return 1;
}

/* ---------------------------------------------------------------- UNDER: a network under a bridge deck (round 2)
 * Owner call 2026-12-06: networks may cross under a forced bridge, never on a cell where a column reaches the ground.
 * Stock: a road dragged under a bridge stops on both sides (round 1 A7): the run decomposition FUN_1000938b cuts the
 * run at any cell where manager vt+0x158 FUN_10014939 sees another network or a Protected piece, and the tiler's
 * crossing pre-pass (FUN_1001547b, predicate DAT_100323d8 = surface flag 0x800) only offers plain straights to the
 * crossing switch FUN_100167d4 (ids 0x1d, 0x2bc4, 0xe, 0xf, 0x2c, 0x5c, 0x49, 0x3acb). So the crossing is written
 * here, with the calls FUN_100167d4 makes (manager vt+0x48 new occupant {0xc14f8955, id, state}, old vt+0x74, layer
 * vt+0x48 remove, new vt+0xec position {x, z, ground}, layer vt+0x3c insert, manager +0x34 vt+0x3c notify):
 *   a. a road / rail drag (manager slot +0xf0 FUN_10014a23, wrapped) across a DECK cell of the other network: after the
 *      stock drag, when both cells beside the deck along the drag hold the dragged network, the deck cell becomes the
 *      crossing. A drag across a COLUMN cell of the other network is refused before anything is built (FB_R_PIER).
 *   b. a forced bridge over a straight of the other network running across it: the span cell must get a deck piece
 *      (the stock layout is predicted from the Bridges record, as FUN_1000122a lays it) at ground = deck surface + 2;
 *      otherwise refused before the build (FB_R_COLUMN / FB_R_UNDER). After the build the cell becomes the crossing.
 * The crossing: our variant of 69 for that deck piece (package bridge_underpass, ids 30100..30111, granted 2026-12-06),
 * at the state of the two axes (69.0 = road along x / rail along z, 69.1 = rail along x / road along z). It keeps
 * 69's class (both networks), Protected rows and save id: a game without the mod loads a stock level crossing there.
 * Off: SC3NETMOD_FBUNDER=0. Test: SC3NETMOD_FBX_STOCK=1 writes the stock 69. Not in a multiplayer session.
 *
 * Round 3, ROAD UNDER A ROAD DECK (SC3NETMOD_FBSAME=0: off). Both are ROAD, so the crossing is one road piece: variant
 * `same` of the deck piece itself (30112..30121, package bridge_underpass 0.2.0), state 0 like the deck, base = the deck
 * (a game without the mod loads the stock deck; the road under it then stops on both sides, as round 1 A7). Its lanes
 * are the X 43's four straight lanes only and its turn matrix (exemplar 310) is x- / x+, z- / z+, so LANEDENSITY
 * (ld_eval evaluates every variant, g_base[id] != 0) lets a trip leave the cell only on the side opposite the one it
 * came in: no turn, no change of level. The trip router steps between 4-neighbour road cells (LANE_DENSITY.md, the
 * AVB HOP finding of stream roadmenu): the only cell shared by the deck and the road under it is the crossing, the deck
 * cells beside it touch the under road's cells only diagonally, so the crossing cell is the only place a trip could
 * hop and its matrix closes it. A road drag passes a road deck only when it runs ACROSS the deck (the previous path
 * cell is beside the deck cell across the deck's axis; a drag along a bridge keeps the stock stop). */
/* Round 4 (stream underbridge2, 2026-12-09, SC3NETMOD_FBUNDER2=0: the round 3 rules below the stone decks etc. stay
 * off, see fbx_build). Owner: "corregir la logica para pasar caminos debajo de un puente". Measured before (ub_lab.py,
 * 160 cases): the deck table knew 12 stock ids by exact id, so every decorated / material look, every one-piece form and
 * the stock long suspension and arch decks stopped the road at the deck; a crossing was written only at a drop of 2 or
 * 3 and that check ran after the stock drag (a silent stop); the arch piers and the long towers were not columns.
 * Now: the deck table holds every stock deck piece of the 8 ROAD and the RAIL Bridges records and every variant of one
 * (g_base: decorated, material, viaduct looks, one-piece forms), built at the first drag (fbx_build); the crossing to
 * write comes from the `ubx <crossing> <deck look> <deck state> <under net> <drop>` lines of bridge_underpass 0.4.0
 * (one set of art per look, from the look's own frames, drops 0..3, 0..2 under the long suspension deck); every check
 * runs before the stock drag and refuses with a reason; the ground of a crossing cell may be cut or filled by up to
 * SC3NETMOD_UBADJ (2) units to reach a drop the look has art for; a road under a 2- or 3-row bridge crosses every row;
 * SPB treats a crossing as its look (one-piece forms of the crossings, sc3netmod_spbridge.c). */
/* Round 5 (stream underbridge3, 2026-12-10). Owner items 9 and 11.
 * RAIL UNDER A RAIL DECK (SC3NETMOD_UBRSAME=0: off): fbx_cross answered 0 for a rail drag on a rail deck (only road had
 * the same-network crossing), so the rail was built on both sides with the stock dead ends 18000 and the deck kept
 * (measured, ub_lab: "stops" on 16002 / 16003, both axes; owner_09's "tunnel portals" are those dead ends). Now, when
 * bridge_underpass 0.5.0 has `ubx` lines for the rail decks with net 2, a rail drag ACROSS a rail deck crosses it like a
 * road under a road deck: the crossing is a RAIL variant of the deck piece at the deck's state, with train lanes
 * straight on both axes (ub_art.py rail_same_spec), and a rail drag across a rail pier (90 / 91) is refused (r_pier).
 * TRIMMED PIERS (SC3NETMOD_UBTRIM=0: off): every column frame rests at the column's own height = the deck surface, and a
 * forced land bridge puts the deck surface 2 below the ground (fb_deck_rule), so a column reached 2+ units into the
 * ground; its lower part landed on the cells in front of it: painted over a first-pass road (the road under the bridge),
 * painted over by the sorted crossing cell (owner_11, reproduced on the statues bridge, 4 views). After a crossing is
 * written, each column beside it along the deck becomes the `ubp` trimmed column of its look for drop = the lowest of
 * its 4 vertices - its height (the same frames cut at that height, so nothing of it lies under the ground), written
 * at its own state and height; SPB then gives it its one-piece form (g_spb_xdeck maps it to its column look). */
typedef struct { WORD span, axis, net, look; } FbDeck;   /* span = the deck piece (stock or variant), axis 0 = along x,
                                                            net 1 road / 2 rail deck, look = the look its crossings use */
#define FBX_MAX 2048
static FbDeck g_fbx[FBX_MAX];
static int g_fbx_n = -1;                 /* -1: not built yet (fbx_build at first use, after every table is read) */
static WORD g_fbx_k[65536];              /* piece id -> deck index + 1 */
static BYTE g_fbx_isx[65536];            /* 1 = a crossing piece: a ubx line's or an SPB form of one */
typedef struct { WORD x, look; BYTE dst, unet, drop; } FbUbx;
#define UBX_MAX 4096
static FbUbx g_ubx[UBX_MAX];
static int g_ubx_n, g_ubx_legacy;
static int g_fb_adj = 2;                 /* SC3NETMOD_UBADJ: the most a crossing cell's ground is cut or filled */
static int g_fbx_same_on;
static int g_fbx_rsame_on;               /* round 5: rail under a rail deck (art present and SC3NETMOD_UBRSAME not 0) */
typedef struct { WORD x, look; BYTE drop; } FbUbp;   /* round 5: trimmed column x = column look cut at drop */
#define UBP_MAX 1024
static FbUbp g_ubp[UBP_MAX];
static int g_ubp_n, g_ubtrim_on = -1;
static WORD g_ubp_of[65536];             /* trimmed column id -> its column look */
static volatile LONG g_fbx_n_trim;
/* AVUNDER (stream avunder, round 2026-12-10 follow-up; the switch and the AVL / BV side: sc3netmod_bv.c, avu_on).
   `ubv <twin> <crossing> <t>` lines (package avenue_underpass, ubav_art.py): twin t of a road-under crossing (t 0 / 1
   avenue halves, 2 / 3 boulevard outer rows, 4 boulevard middle). A twin is a crossing like its two-way crossing (never
   a deck of the deck table, SPB counts it as the same deck look and state). */
static WORD g_ubv_of[65536];             /* twin -> its two-way crossing */
static BYTE g_ubv_mask[65536];           /* crossing -> bits 1 << t of its twins */
static int g_ubv_n;
static volatile LONG g_avu_rows;         /* rows of the multi-row Road panel drag in progress (sc3_force_span_rows), 0 none */
static volatile LONG g_avu_n_pass, g_avu_n_plan, g_avu_n_plan_ref, g_avu_n_drop2, g_avu_n_twoway;
static const WORD g_fb_decks[][3] = {    /* the stock deck pieces of the Bridges records: id, axis, network */
    {88, 0, 1}, {11268, 0, 1}, {11269, 0, 1}, {82, 0, 1}, {81, 0, 1}, {11266, 0, 1}, {11301, 0, 1}, {11302, 0, 1},
    {11303, 0, 1}, {11304, 0, 1}, {18069, 0, 1}, {18059, 0, 1}, {18061, 0, 1}, {18063, 0, 1}, {18065, 0, 1},
    {11271, 1, 1}, {11270, 1, 1}, {11272, 1, 1}, {11274, 1, 1}, {11273, 1, 1}, {16048, 1, 1}, {16050, 1, 1},
    {16051, 1, 1}, {16052, 1, 1}, {16053, 1, 1}, {18070, 1, 1}, {18060, 1, 1}, {18062, 1, 1}, {18064, 1, 1},
    {18066, 1, 1}, {16002, 0, 2}, {16003, 1, 2},
};
#define FB_NDECKS ((int)(sizeof(g_fb_decks) / sizeof(g_fb_decks[0])))
/* piers and towers (they reach the ground): rail 90 / 91, plain 87 / 11265, suspension 83 / 11275, round 4: long
   suspension towers 11300 / 16049 and arch abutment piers 18057 / 18067 / 18058 / 18068 (frames: the underside of
   every other deck piece is 3.4..5.3 units above the deck surface, these reach below it, ub_art.py notes) */
static const WORD g_fb_cols[] = { 90, 91, 87, 11265, 83, 11275, 11300, 16049, 18057, 18067, 18058, 18068 };
static const BYTE g_fb_col_net[] = { 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
#define FB_DROP 2                  /* ground vertex - deck surface, the art's assumption (fb_underart.py DECK_DROP) */
#define FB_DROP3_OFF 22            /* 0.3.0: the drop-3 ids = drop-2 id + 22 */

static void fbx_ubx_add(DWORD x, DWORD look, DWORD dst, DWORD unet, DWORD drop) {
    if (g_ubx_n >= UBX_MAX || !x || x > 0xffff || !look || look > 0xffff || !g_base[x]) return;
    g_ubx[g_ubx_n].x = (WORD)x; g_ubx[g_ubx_n].look = (WORD)look; g_ubx[g_ubx_n].dst = (BYTE)dst;
    g_ubx[g_ubx_n].unet = (BYTE)unet; g_ubx[g_ubx_n].drop = (BYTE)drop;
    g_ubx_n++;
}
static void fbx_read_ubx(void) {      /* the ubx lines of every table (table_read skips them) */
    char pat[MAX_PATH], path[MAX_PATH], line[256];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    if (!g_rootlen) return;
    _snprintf(pat, sizeof(pat), "%smods\\netmod\\tables\\*.txt", g_root);
    pat[sizeof(pat) - 1] = 0;
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        FILE *f;
        _snprintf(path, sizeof(path), "%smods\\netmod\\tables\\%s", g_root, fd.cFileName);
        path[sizeof(path) - 1] = 0;
        if (!(f = fopen(path, "r"))) continue;
        while (fgets(line, sizeof(line), f)) {
            unsigned long x, look, dst, unet, drop;
            char *q = line;
            while (*q == ' ' || *q == '\t') q++;
            if (!strncmp(q, "ubp ", 4)) {   /* round 5: ubp <trimmed column> <column look> <drop> */
                if (sscanf(q + 4, "%lu %lu %lu", &x, &look, &drop) != 3 || !x || x > 0xffff || !g_base[x] || !look ||
                    look > 0xffff || drop < 1 || drop > 7)
                    logf("### forcebridge under: %s: bad ubp line '%s'", fd.cFileName, q);
                else if (g_ubp_n < UBP_MAX) {
                    g_ubp[g_ubp_n].x = (WORD)x; g_ubp[g_ubp_n].look = (WORD)look; g_ubp[g_ubp_n].drop = (BYTE)drop;
                    g_ubp_of[x] = (WORD)look;
                    g_ubp_n++;
                }
                continue;
            }
            if (!strncmp(q, "ubv ", 4)) {   /* AVUNDER: ubv <twin> <crossing> <t> */
                if (sscanf(q + 4, "%lu %lu %lu", &x, &look, &drop) != 3 || !x || x > 0xffff || !look || look > 0xffff ||
                    drop > 4 || g_base[x] != g_base[look] || !g_base[x])
                    logf("### forcebridge under: %s: bad ubv line '%s'", fd.cFileName, q);
                else if (avund_on()) {
                    g_ubv_of[x] = (WORD)look;
                    g_ubv_mask[look] |= (BYTE)(1 << drop);
                    g_ubv_n++;
                }
                continue;
            }
            if (strncmp(q, "ubx ", 4)) continue;
            if (sscanf(q + 4, "%lu %lu %lu %lu %lu", &x, &look, &dst, &unet, &drop) != 5 || dst > 3 ||
                (unet != 1 && unet != 2) || drop > 7 || !x || x > 0xffff || !g_base[x])
                logf("### forcebridge under: %s: bad ubx line '%s'", fd.cFileName, q);
            else fbx_ubx_add(x, look, dst, unet, drop);
        }
        fclose(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
/* build the deck table once every table and SPB line is read (first use, on the game thread) */
static void fbx_build(void) {
    int i, j, id, n0;
    if (g_fbx_n >= 0) return;
    g_fbx_n = 0;
    if (!env_off("SC3NETMOD_FBUNDER2")) fbx_read_ubx();
    n0 = g_ubx_n;
    if (!g_ubx_n) {   /* bridge_underpass 0.3.0 (or FBUNDER2 off): the 44 fixed ids, stock decks only */
        static const WORD lx[22][3] = {   /* crossing (drop 2), deck, under net */
            {30100, 16002, 1}, {30101, 16003, 1}, {30102, 88, 2}, {30103, 11268, 2}, {30104, 11269, 2}, {30105, 82, 2},
            {30106, 81, 2}, {30107, 11271, 2}, {30108, 11270, 2}, {30109, 11272, 2}, {30110, 11274, 2}, {30111, 11273, 2},
            {30112, 88, 1}, {30113, 11268, 1}, {30114, 11269, 1}, {30115, 82, 1}, {30116, 81, 1}, {30117, 11271, 1},
            {30118, 11270, 1}, {30119, 11272, 1}, {30120, 11274, 1}, {30121, 11273, 1}};
        for (i = 0; i < 22; i++) {
            fbx_ubx_add(lx[i][0], lx[i][1], 0, lx[i][2], FB_DROP);
            if (g_base[lx[i][0] + FB_DROP3_OFF] == g_base[lx[i][0]])
                fbx_ubx_add(lx[i][0] + FB_DROP3_OFF, lx[i][1], 0, lx[i][2], FB_DROP + 1);
        }
        g_ubx_legacy = 1;
    }
    for (i = 0; i < g_ubx_n; i++) g_fbx_isx[g_ubx[i].x] = 1;
    for (id = 1; id < 65536; id++) if (g_ubv_of[id]) g_fbx_isx[id] = 1;              /* AVUNDER: the twins too */
    for (id = 1; id < 65536; id++) if (g_spb_base[id] && g_fbx_isx[g_spb_base[id]]) g_fbx_isx[id] = 1;
    for (id = 1; id < 65536 && g_fbx_n < FBX_MAX; id++) {
        WORD root = g_base[id] ? g_base[id] : (WORD)id;
        if (g_fbx_isx[id] || (!g_base[id] && id >= 20000)) continue;
        if (g_ubx_legacy && g_base[id]) continue;          /* round 3 rules: the stock ids only */
        for (j = 0; j < FB_NDECKS; j++) if (g_fb_decks[j][0] == root) break;
        if (j == FB_NDECKS) continue;
        g_fbx[g_fbx_n].span = (WORD)id; g_fbx[g_fbx_n].axis = g_fb_decks[j][1]; g_fbx[g_fbx_n].net = g_fb_decks[j][2];
        g_fbx[g_fbx_n].look = g_spb_base[id] ? g_spb_base[id] : (WORD)id;
        g_fbx_k[id] = (WORD)++g_fbx_n;
    }
    for (i = 0; i < g_ubx_n; i++) {   /* SPB: a crossing counts as its deck look (twins, axis, one-piece forms) */
        int k = (int)g_fbx_k[g_ubx[i].look] - 1;
        if (k < 0) continue;
        g_spb_xdeck[g_ubx[i].x] = g_ubx[i].look;
        g_spb_xst[g_ubx[i].x] = (BYTE)(g_ubx[i].unet != g_fbx[k].net ? g_ubx[i].dst + 1 : 0);
        if (g_fbx[k].net == 2 && g_ubx[i].unet == 2) g_fbx_rsame_on = 1;   /* round 5: rail-under-rail art present */
    }
    for (id = 1; id < 65536; id++)                          /* AVUNDER: a twin = its crossing's look and state for SPB */
        if (g_ubv_of[id] && g_spb_xdeck[g_ubv_of[id]]) {
            g_spb_xdeck[id] = g_spb_xdeck[g_ubv_of[id]];
            g_spb_xst[id] = g_spb_xst[g_ubv_of[id]];
        }
    if (g_ubv_n) logf("avunder: %d crossing twin(s) (ubv lines), %ld avlx / %ld bvu line(s) read", g_ubv_n, g_avl_n_avlx,
                      g_bv_n_bvu);
    else if (!avund_on()) logf("avunder: off (SC3NETMOD_AVUNDER=0): %ld avlx / %ld bvu line(s) not read", g_avl_n_avlx_off,
                             g_bv_n_bvu_off);
    if (g_fbx_rsame_on && env_off("SC3NETMOD_UBRSAME")) g_fbx_rsame_on = 0;
    for (i = 0; i < g_ubp_n; i++) g_spb_xdeck[g_ubp[i].x] = g_ubp[i].look;   /* round 5: a trimmed column = its look */
    g_ubtrim_on = g_ubp_n && !env_off("SC3NETMOD_UBTRIM");
    logf("forcebridge under: rail under a rail deck %s; trimmed columns beside a crossing %s (%d ubp line(s))",
         g_fbx_rsame_on ? "on" : env_off("SC3NETMOD_UBRSAME") ? "off (SC3NETMOD_UBRSAME=0)" : "off (no art: bridge_underpass < 0.5.0)",
         g_ubtrim_on ? "on" : g_ubp_n ? "off (SC3NETMOD_UBTRIM=0)" : "off (no ubp lines)", g_ubp_n);
    logf("forcebridge under: %d deck piece(s) (stock decks and their variants), %d crossing(s) from %s", g_fbx_n, g_ubx_n,
         n0 ? "the ubx lines (bridge_underpass 0.4.0)" : "the fixed 0.3.0 ids (no ubx lines: stock decks only)");
}
/* the crossing to write on deck k laid at state dst, crossed by unet (1 road, 2 rail), ground - deck surface = drop;
   0 = none. A road under a road deck is written at the deck's state with the state-0 art (straight road, both halves) */
static DWORD fbx_cross_id(int k, int dst, int unet, int drop) {
    int i, same;
    WORD look;
    if (k < 0 || k >= g_fbx_n || drop < 0 || drop > 7) return 0;
    look = g_fbx[k].look;
    same = unet == g_fbx[k].net;
    for (i = 0; i < g_ubx_n; i++)
        if (g_ubx[i].look == look && g_ubx[i].unet == unet && g_ubx[i].drop == drop &&
            (same ? g_ubx[i].dst == 0 : g_ubx[i].dst == (BYTE)dst)) return g_ubx[i].x;
    return 0;
}
static int fbx_has_art(int k, int dst, int unet) {
    int d;
    for (d = 0; d < 8; d++) if (fbx_cross_id(k, dst, unet, d)) return 1;
    return 0;
}
/* the nearest drop within SC3NETMOD_UBADJ of drop that the look has a crossing for (smaller changes first, a cut
   before a fill), -99 = none */
static int fbx_drop_fit(int k, int dst, int unet, int drop) {
    int a;
    for (a = 0; a <= g_fb_adj; a++) {
        if (fbx_cross_id(k, dst, unet, drop - a)) return drop - a;
        if (a && fbx_cross_id(k, dst, unet, drop + a)) return drop + a;
    }
    return -99;
}
static int fbx_drop_ok(int drop, DWORD vid) {   /* compatibility (round 3 callers): vid's look has art at drop */
    int i, j;
    for (i = 0; i < g_ubx_n; i++) if (g_ubx[i].x == vid)
        for (j = 0; j < g_ubx_n; j++)
            if (g_ubx[j].look == g_ubx[i].look && g_ubx[j].unet == g_ubx[i].unet && g_ubx[j].dst == g_ubx[i].dst &&
                g_ubx[j].drop == drop) return 1;
    return 0;
}
#define FB_UNDERMAX 32
typedef char (__fastcall *PFN_FbMk)(void *mgr, void *edx, void **out, DWORD cls, DWORD id, DWORD st);
typedef char (__fastcall *PFN_Fb0)(void *o, void *edx);
typedef char (__fastcall *PFN_Fb1)(void *o, void *edx, void *a);
typedef char (__fastcall *PFN_Fb2)(void *o, void *edx, DWORD net, void *occ);           /* manager vt+0x14c */
typedef void (__fastcall *PFN_FbNote)(void *o, void *edx, int x, int z, BYTE *f);
typedef DWORD (__stdcall *PFN_FbId)(void *occ);                                       /* FUN_1001a93d */
typedef DWORD (__fastcall *PFN_FbV)(void *o, void *edx);
typedef char (__fastcall *PFN_FtDrag)(void *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5,
                                      DWORD *pts, DWORD cnt, DWORD a8);
static DWORD g_fbx_id, g_fbx_orig_drag;
static int g_fbx_on, g_fbx_stock;
static struct { int x, z, k, same, unet; } g_fb_under[FB_UNDERMAX];   /* unet (round 4): the network under */
static int g_fb_nunder;
static volatile LONG g_fbx_n_made, g_fbx_n_fail, g_fbx_n_pier;

static int fbx_find(DWORD id) {
    fbx_build();
    return id < 65536 ? (int)g_fbx_k[id] - 1 : -1;
}
/* deck k can be crossed by a drag of net: 1 = the other network (variant var), 2 = a road under a road deck (same) */
static int fbx_cross(int k, DWORD net) {
    if (k < 0) return 0;
    if (g_fbx[k].net != net) return 1;
    return ((net == 1 && g_fbx_same_on) || (net == 2 && g_fbx_rsame_on)) ? 2 : 0;   /* round 5: rail under rail */
}
/* the step from cell (px, pz) to deck cell (x, z) of deck k runs across the deck (not along it) */
static int fbx_across(int k, int px, int pz, int x, int z) {
    return g_fbx[k].axis ? (pz == z && (px == x - 1 || px == x + 1)) : (px == x && (pz == z - 1 || pz == z + 1));
}
/* VARCOL (stream viaduct, 2026-12-07; SC3NETMOD_FBVARCOL=0: off): a variant of a column is that column (g_base), so
   the viaduct's concrete piers 31800 / 31801 (package bridge_viaduct, bases 87 / 11265) and bridgemat's material
   towers refuse a drag across them (FB_R_PIER) and a forced span over a network (FB_R_COLUMN) like the stock piece */
static int g_fb_varcol = -1;
static const BYTE g_fb_col_axis[] = { 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1 };   /* round 4: the bridge's axis at the column */
static int fb_col_axis(DWORD id) {            /* 0 = a bridge along x, 1 = along z, -1 = not a column */
    int i;
    if (id < 65536 && g_base[id]) id = g_base[id];
    for (i = 0; i < (int)(sizeof(g_fb_cols) / sizeof(g_fb_cols[0])); i++) if (g_fb_cols[i] == id) return g_fb_col_axis[i];
    return -1;
}
static int fb_col_net(DWORD id) {             /* the network of a column piece, 0 = not a column */
    int i;
    if (g_fb_varcol < 0) g_fb_varcol = !env_off("SC3NETMOD_FBVARCOL");
    if (g_fb_varcol && id < 65536 && g_base[id]) id = g_base[id];
    for (i = 0; i < (int)(sizeof(g_fb_cols) / sizeof(g_fb_cols[0])); i++) if (g_fb_cols[i] == id) return g_fb_col_net[i];
    return 0;
}
/* the surface occupant's id at a cell (-1 = none); *occ keeps a reference when occ != NULL */
static long fbx_cell(BYTE *mgr, int x, int z, void **occ) {
    void *layer = *(void **)(mgr + 0x3c), *o = NULL;
    int cell[3];
    long id = -1;
    cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
    __try {
        if (((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &o) && o) {
            id = (long)(((PFN_FbId)g_fbx_id)(o) & 0xffff);
            if (occ) *occ = o; else ((PFN_FbRel)VT(o, 8))(o, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { id = -1; }
    return id;
}
/* the occupant at (x, z) belongs to network net (manager vt+0x14c, the stock network test) */
static int fbx_is_net(BYTE *mgr, int x, int z, int net) {
    void *o = NULL;
    char r = 0;
    if (fbx_cell(mgr, x, z, &o) < 0 || !o) return 0;
    __try { r = ((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, (DWORD)net, o); } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; }
    ((PFN_FbRel)VT(o, 8))(o, 0);
    return r != 0;
}

/* round 5: the trimmed column of column look `look` for drop (the deepest one at or below drop), 0 = none */
static DWORD fbx_trim_id(WORD look, int drop, int *dp) {
    int i, best = 0;
    DWORD id = 0;
    for (i = 0; i < g_ubp_n; i++)
        if (g_ubp[i].look == look && g_ubp[i].drop <= drop && g_ubp[i].drop > best) { best = g_ubp[i].drop; id = g_ubp[i].x; }
    if (dp) *dp = best;
    return id;
}
/* round 5: the columns beside crossing cell (x, z) along the deck axis become trimmed columns cut at the ground */
static void fbx_trim(BYTE *mgr, int x, int z, int axis) {
    int s;
    if (g_ubtrim_on <= 0) return;
    for (s = -1; s <= 1; s += 2) {
        int cx = axis ? x : x + s, cz = axis ? z + s : z, c, lo = 255, h = -1, dp = 0, ok = 0;
        void *layer = *(void **)(mgr + 0x3c), *old = NULL, *nw = NULL, *note = *(void **)(mgr + 0x34);
        long id = fbx_cell(mgr, cx, cz, &old);
        WORD look;
        DWORD tid = 0, st = 0;
        BYTE f = 0;
        int pos[3];
        if (id < 0 || !old) continue;
        if (!fb_col_net((DWORD)id)) { ((PFN_FbRel)VT(old, 8))(old, 0); continue; }
        look = g_spb_base[id] ? g_spb_base[id] : (WORD)id;        /* a one-piece form -> its look */
        if (g_ubp_of[look]) look = g_ubp_of[look];                /* already trimmed -> its column look */
        __try {
            h = (int)(((PFN_FbV)VT(old, 0xc0))(old, 0) & 0xff);
            st = *(DWORD *)((BYTE *)old + 0x10) >> 30;
            for (c = 0; c < 4; c++) {
                BYTE b = 0;
                if (((PFN_FbAlt)g_fb_alt)(mgr, 0, cx + (c & 1), cz + (c >> 1), &b) && b < lo) lo = b;
            }
            tid = lo < 255 && lo - h >= 1 ? fbx_trim_id(look, lo - h, &dp) : 0;
            if (!tid || tid == (DWORD)id || (g_spb_base[id] && g_spb_base[id] == tid)) tid = 0;
            else if (!((PFN_FbMk)VT(mgr, 0x48))(mgr, 0, &nw, 0xc14f8955, tid, st) || !nw) {
                logf("### forcebridge under: (%d,%d) trimmed column %lu.%lu not made", cx, cz, tid, st);
            } else if (!((PFN_Fb0)VT(old, 0x74))(old, 0)) {
                logf("### forcebridge under: (%d,%d) column %ld not removable", cx, cz, id);
            } else {
                ((PFN_Fb1)VT(layer, 0x48))(layer, 0, old);
                pos[0] = cx << 8; pos[1] = cz << 8; pos[2] = h << 8;
                ((PFN_Fb1)VT(nw, 0xec))(nw, 0, pos);
                ok = ((PFN_Fb1)VT(layer, 0x3c))(layer, 0, nw) != 0;
                ((PFN_FbNote)VT(note, 0x3c))(note, 0, cx, cz, &f);
            }
            if (nw) ((PFN_FbRel)VT(nw, 8))(nw, 0);
            ((PFN_FbRel)VT(old, 8))(old, 0);
        } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; tid = 1; logf("### forcebridge under: (%d,%d) column trim faulted", cx, cz); }
        if (tid) {
            if (ok) InterlockedIncrement(&g_fbx_n_trim);
            logf("forcebridge under: (%d,%d) column %ld.%lu (height %d, ground %d) -> trimmed %lu (cut %d) %s", cx, cz, id, st,
                 h, lo, tid, dp, ok ? "written" : "NOT written");
        }
    }
}

/* write the crossing on deck cell (x, z); deck = the deck surface (-1: the occupant's own height). Round 4: the crossing
   follows the piece the cell holds NOW (its look and state, so a family switched after the order-b check, a one-piece
   form or any decorated look is handled), the network under (same = a road under a road deck) and the drop */
static int fbx_make(BYTE *mgr, int x, int z, int k, int deck, int same) {
    void *layer = *(void **)(mgr + 0x3c), *old = NULL, *nw = NULL, *note = *(void **)(mgr + 0x34);
    DWORD vid = 0, st = 0, ost = 0;
    BYTE alt = 0, f = 0;
    int pos[3], ok = 0, kk, unet = 1;
    long id = fbx_cell(mgr, x, z, &old);
    if (id < 0 || !old) return 0;
    kk = fbx_find((DWORD)id);
    if (kk < 0) kk = k;
    __try {
        if (kk >= 0) {
            const FbDeck *d = &g_fbx[kk];
            ost = *(DWORD *)((BYTE *)old + 0x10) >> 30;
            if (deck < 0) deck = (int)(((PFN_FbV)VT(old, 0xc0))(old, 0) & 0xff);
            ((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &alt);
            unet = same ? d->net : (d->net == 1 ? 2 : 1);   /* round 5: same = the deck's network (rail under rail) */
            vid = g_fbx_stock ? 69 : fbx_cross_id(kk, (int)ost, unet, (int)alt - deck);
            st = same ? ost : (DWORD)(d->axis ^ (d->net == 2));
        }
        if (!vid) {
            logf("forcebridge under: (%d,%d) piece %ld, ground %u, deck %d: no crossing for that look / drop", x, z, id, alt, deck);
        } else if (!((PFN_FbMk)VT(mgr, 0x48))(mgr, 0, &nw, 0xc14f8955, vid, st) || !nw) {
            logf("### forcebridge under: (%d,%d) piece %lu.%lu not made", x, z, vid, st);
        } else if (!((PFN_Fb0)VT(old, 0x74))(old, 0)) {
            logf("### forcebridge under: (%d,%d) occupant %ld not removable", x, z, id);
        } else {
            ((PFN_Fb1)VT(layer, 0x48))(layer, 0, old);
            pos[0] = x << 8; pos[1] = z << 8; pos[2] = alt << 8;
            ((PFN_Fb1)VT(nw, 0xec))(nw, 0, pos);
            ok = ((PFN_Fb1)VT(layer, 0x3c))(layer, 0, nw) != 0;
            ((PFN_FbNote)VT(note, 0x3c))(note, 0, x, z, &f);
        }
        if (nw) ((PFN_FbRel)VT(nw, 8))(nw, 0);
        ((PFN_FbRel)VT(old, 8))(old, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; logf("### forcebridge under: (%d,%d) write faulted", x, z); }
    InterlockedIncrement(ok ? &g_fbx_n_made : &g_fbx_n_fail);
    logf("forcebridge under: (%d,%d) %ld.%lu -> crossing %lu.%lu (ground %u, deck %d) %s", x, z, id, ost, vid, st, alt, deck,
         ok ? "written" : "NOT written");
    if (ok && kk >= 0) fbx_trim(mgr, x, z, g_fbx[kk].axis);      /* round 5: the columns beside it end at the ground */
    return ok;
}
/* SPB pass over the crossings just written (one-piece forms of the crossings, the twin rows) */
static void fbx_spb(BYTE *mgr, int net, int x0, int z0, int x1, int z1) {
    __try { spb_run_net(mgr, net, x0, z0, x1, z1, "under"); }
    __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge under: SPB pass faulted"); }
}

/* FUN_10014a23 keeps only the path cells marked in SIMSPR's drag-highlight grid (FUN_10021b37() -> vt+0x8c, rows at
   [[grid+0x6c]+0xc]+0xc, low nibble 1 = marked; nb_drive.py build documents it). The road / rail tool marks its path
   only up to a bridge cell, so the far side of a drag under a bridge would be dropped. On = mark every path cell,
   remembering the bytes; off = put the bytes back as they were (cells marked here were never pushed to the view). */
#define FB_MARKMAX 4096
static BYTE *g_fbx_mark_at[FB_MARKMAX];
static BYTE g_fbx_mark_old[FB_MARKMAX];
static int g_fbx_nmark;
static BYTE *g_fb_m;
static DWORD g_fbx_orig158;
typedef char (__fastcall *PFN_FbBlk)(void *mgr, void *edx, DWORD net, int x, int z, int y);
static void fbx_mark(BYTE *mgr, DWORD net, DWORD *pts, DWORD cnt, int on) {
    int i, seen;
    if (!on) {
        for (i = g_fbx_nmark - 1; i >= 0; i--) *g_fbx_mark_at[i] = g_fbx_mark_old[i];
        g_fbx_nmark = 0;
        return;
    }
    g_fbx_nmark = 0;
    seen = 0;
    __try {
        void *g0 = ((void *(__cdecl *)(void))(g_fb_m + 0x21b37))(), *g;
        BYTE **rows;
        if (!g0) return;
        g = ((void *(__fastcall *)(void *, void *))VT(g0, 0x8c))(g0, 0);
        if (!g) return;
        rows = *(BYTE ***)(*(BYTE **)(*(BYTE **)((BYTE *)g + 0x6c) + 0xc) + 0xc);
        for (i = 0; i < (int)cnt && g_fbx_nmark < FB_MARKMAX; i++) {
            int x = (int)pts[3 * i] >> 8, z = (int)pts[3 * i + 1] >> 8, k;
            long id;
            BYTE *a = rows[x] + z;
            /* stop where the stock run would stop for any other reason (vt+0x158 true and not a deck of the other
               network): only the bridge we cross under is passed */
            if (((PFN_FbBlk)g_fbx_orig158)(mgr, 0, net, (int)pts[3 * i], (int)pts[3 * i + 1], (int)pts[3 * i + 2])) {
                if ((id = fbx_cell(mgr, x, z, NULL)) >= 0 && (k = fbx_find((DWORD)id)) >= 0 && fbx_cross(k, net)
                    && (fbx_cross(k, net) == 1 || (i > 0 && fbx_across(k, (int)pts[3 * (i - 1)] >> 8,
                                                                       (int)pts[3 * (i - 1) + 1] >> 8, x, z)))) seen = 1;
                else if (seen) break;
            }
            if ((*a & 0x0f) == 1) continue;
            g_fbx_mark_at[g_fbx_nmark] = a; g_fbx_mark_old[g_fbx_nmark++] = *a;
            *a = (BYTE)((*a & 0xf0) | 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge under: highlight grid not reached"); }
    if (g_fb_trace) logf("forcebridge trace: %d path cell(s) marked past the bridge", g_fbx_nmark);
}

/* round 3: a road drag that runs ACROSS a road bridge column (the next cell in the drag's direction is not a bridge
   piece) is refused as the other network's columns are; a drag along the bridge keeps the stock stop */
static int fbx_bridgeish(BYTE *mgr, int x, int z) {
    long id = fbx_cell(mgr, x, z, NULL);
    return id >= 0 && (fbx_find((DWORD)id) >= 0 || fb_col_net((DWORD)id));
}
static int fbx_col_across(BYTE *mgr, DWORD net, DWORD *pts, DWORD cnt, DWORD i) {
    int x, z, dx, dz, j;
    if (!((net == 1 && g_fbx_same_on) || (net == 2 && g_fbx_rsame_on)) || cnt < 2) return 0;   /* round 5: rail */
    j = i > 0 ? (int)i - 1 : (int)i + 1;
    x = (int)pts[3 * i] >> 8; z = (int)pts[3 * i + 1] >> 8;
    dx = x - ((int)pts[3 * j] >> 8); dz = z - ((int)pts[3 * j + 1] >> 8);
    if (i == 0) { dx = -dx; dz = -dz; }
    if (dx * dx + dz * dz != 1) return 0;
    if (g_fbx_n >= 0 && !g_ubx_legacy) {   /* round 4: the column's own axis (the twin pier of a one-piece avenue bridge
                                              is a bridge piece beside it, so the neighbour test read "along") */
        long id = fbx_cell(mgr, x, z, NULL);
        int a = fb_col_axis((DWORD)id);
        if (a >= 0) return dx ? a == 1 : a == 0;
    }
    return !fbx_bridgeish(mgr, x + dx, z + dz) && !fbx_bridgeish(mgr, x - dx, z - dz);
}

/* round 4: may vertex (vx, vz) move for a crossing cut / fill: its 4 cells hold nothing but bridge pieces, crossings,
   trees (major type 5) or the dragged network, and no pipe or subway */
static int fb_layer_hit(BYTE *mgr, int off, int x, int z);
typedef void (__fastcall *PFN_FbSetAltU)(void *mgr, void *edx, int x, int z, DWORD h);   /* FUN_1001a581 ret 0xc */
static DWORD g_fb_setalt;                 /* (defined with FBWATER below) */
static int fbx_vtx_ok(BYTE *mgr, DWORD net, int vx, int vz) {
    int cx, cz;
    for (cx = vx - 1; cx <= vx; cx++) for (cz = vz - 1; cz <= vz; cz++) {
        void *o = NULL;
        long id;
        int ok = 1;
        if (fb_layer_hit(mgr, 0x40, cx, cz) || fb_layer_hit(mgr, 0x44, cx, cz)) return 0;
        id = fbx_cell(mgr, cx, cz, &o);
        if (id < 0 || !o) continue;
        __try {
            ok = fbx_find((DWORD)id) >= 0 || fb_col_net((DWORD)id) || (id < 65536 && g_fbx_isx[id]) ||
                 ((PFN_FbMajor)VT(o, 0x54))(o, 0) == 5 || ((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, net, o);
        } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
        ((PFN_FbRel)VT(o, 8))(o, 0);
        if (!ok) return 0;
    }
    return 1;
}

/* order a: slot +0xf0, the drag commit. Columns of the other network on the path refuse the drag; deck cells crossed
   with the dragged network on both sides become crossings after the stock drag. Round 4: a run of consecutive deck cells
   (the rows of an avenue / boulevard bridge) is one crossing; before the stock drag every crossing is checked (the look
   has a crossing for this network, the ground fits a drop it has art for, after a cut / fill of at most
   SC3NETMOD_UBADJ units of the crossing cells' vertices) and the drag is refused with the reason when one fails. */
/* AVUNDER: the checks of fbx_drag, also run DRY for every row of a multi-row drag before row 1 (avu_plan_rows): dry =
   the vertex moves go to an overlay (g_fbx_vo) that later rows read, nothing in the city changes. */
typedef struct { int i, x, z, k, h, same, st, run; } FbxD;
typedef struct { int x, z; BYTE old; } FbxM;
#define FBX_VO_MAX 1024
static struct { int x, z; BYTE h; } g_fbx_vo[FBX_VO_MAX];
static int g_fbx_nvo, g_fbx_dry;
static int fbx_alt(BYTE *mgr, int x, int z, BYTE *b) {
    int i;
    if (g_fbx_dry)
        for (i = g_fbx_nvo - 1; i >= 0; i--) if (g_fbx_vo[i].x == x && g_fbx_vo[i].z == z) { *b = g_fbx_vo[i].h; return 1; }
    return ((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, b) != 0;
}
static void fbx_setalt(BYTE *mgr, int x, int z, int h) {
    if (g_fbx_dry) {
        if (g_fbx_nvo < FBX_VO_MAX) { g_fbx_vo[g_fbx_nvo].x = x; g_fbx_vo[g_fbx_nvo].z = z; g_fbx_vo[g_fbx_nvo].h = (BYTE)h; g_fbx_nvo++; }
        return;
    }
    ((PFN_FbSetAltU)g_fb_setalt)(mgr, 0, x, z, (DWORD)h);
}
/* AVUNDER: the twins a Road panel drag of g_avu_rows rows needs on its crossings (avenue: t 0 / 1, boulevard: t 2..4),
   0 = no preference. Not in a multiplayer session: the other PCs replay the rows without the panel, so every PC must
   choose the drop from the cells alone. */
/* MPUNDER (stream mpunder, round 2026-12-11, switch SC3NETMOD_MPUNDER, default on): in a session the Road panel's rows
   are ONE netrows record (sc3mp_cmd.c, class 32) and sc3mp's apply calls sc3_force_span_rows with the record's row count
   on every PC before row 1 (netrows_apply), so g_avu_rows is the same on every PC inside the apply. The drop preference
   then decides from the cells and the recorded row count alone, as in single player. Outside an apply nothing of a
   session builds (sc3mp swallows the tool's vt+0xf0), so the record-time plan on the recording PC (dry) takes no
   preference: pass 1 accepts every drop pass 0 accepts, so its yes / no is the apply's. Off (=0): the old rule, no
   preference and the panel's red-row answer 0 in a session (rows under a bridge refused, as before). */
static int g_avu_mp = -1;
static int avu_mp_on(void) {
    if (g_avu_mp < 0) {
        g_avu_mp = !env_off("SC3NETMOD_MPUNDER");
        logf("avunder: multiplayer rows under a bridge %s", g_avu_mp ? "on (MPUNDER: panel rows, plan and drop choice in "
             "a session)" : "off (SC3NETMOD_MPUNDER=0: a session refuses rows under a bridge)");
    }
    return g_avu_mp;
}
/* 1 = AVUNDER's row checks may run now: not a session, or sc3mp's apply of a record, or (MPUNDER) a session that
   replays the rows (MPFORCE on, sc3mp with the netrows group) asking at record time */
static int avu_mp_ok(void) {
    if (!sc3mp_running() || g_fs_mp_on) return 1;
    return avu_mp_on() && !force_span_mp_unusable();
}
static int avu_rows_want(void) {
    if (!g_ubv_n || !avund_on()) return 0;
    if (sc3mp_running() && (!avu_mp_on() || !g_fs_mp_on)) return 0;   /* MPUNDER: only inside sc3mp's apply */
    return g_avu_rows == 2 ? 0x03 : g_avu_rows == 3 ? 0x1c : 0;
}

static int fbx_check(BYTE *mgr, DWORD net, DWORD *pts, DWORD cnt, FbxD *deck, int *pnd, FbxM *moved, int *pnm, int mcap) {
    int nd = 0, nm = 0, j, want = avu_rows_want();
    DWORD i;
    for (i = 0; i < cnt; i++) {
        int x = (int)pts[3 * i] >> 8, z = (int)pts[3 * i + 1] >> 8, k, cn;
        void *o = NULL;
        long id = fbx_cell(mgr, x, z, NULL);
        if (id < 0) continue;
        if ((cn = fb_col_net((DWORD)id)) != 0 && (cn != (int)net || fbx_col_across(mgr, net, pts, cnt, i))) {
            if (!g_fbx_quiet) InterlockedIncrement(&g_fbx_n_pier);
            fb_refuse(mgr, FB_R_PIER, "drag across a bridge column at (%d,%d)", x, z);
            return 0;
        }
        if ((k = fbx_find((DWORD)id)) >= 0 && fbx_cross(k, net) && nd < FB_UNDERMAX
            && (fbx_cross(k, net) == 1 || (i > 0 && fbx_across(k, (int)pts[3 * (i - 1)] >> 8, (int)pts[3 * (i - 1) + 1] >> 8, x, z))
                || (i + 1 < cnt && fbx_across(k, (int)pts[3 * (i + 1)] >> 8, (int)pts[3 * (i + 1) + 1] >> 8, x, z)))) {
            deck[nd].i = (int)i; deck[nd].x = x; deck[nd].z = z; deck[nd].k = k; deck[nd].h = -1; deck[nd].st = 0;
            deck[nd].same = fbx_cross(k, net) == 2;
            deck[nd].run = nd && deck[nd - 1].i == (int)i - 1 ? deck[nd - 1].run : nd;
            if (fbx_cell(mgr, x, z, &o) >= 0 && o) {
                __try {
                    deck[nd].h = (int)(((PFN_FbV)VT(o, 0xc0))(o, 0) & 0xff);
                    deck[nd].st = (int)(*(DWORD *)((BYTE *)o + 0x10) >> 30);
                } __except (EXCEPTION_EXECUTE_HANDLER) {}
                ((PFN_FbRel)VT(o, 8))(o, 0);
            }
            nd++;
        }
    }
    *pnd = nd;
    /* round 4: the checks, per run, before anything is built */
    for (j = 0; j < nd;) {
        int j1 = j, q, lo = 255, hi = -1, t, best = -99, bcost = 99, h = deck[j].h, unet = (int)net, v, c, pass;
        while (j1 + 1 < nd && deck[j1 + 1].run == deck[j].run) j1++;
        if (deck[j].i == 0 || deck[j1].i == (int)cnt - 1 || h < 0) {   /* the drag stops on the bridge: stock */
            for (q = j; q <= j1; q++) deck[q].run = -1;
            j = j1 + 1;
            continue;
        }
        for (q = j; q <= j1; q++) {
            int c0;
            if (!fbx_has_art(deck[q].k, deck[q].st, unet)) {
                if (!g_fbx_quiet) logf("forcebridge under: (%d,%d) deck piece %u (look %u, state %d) has no crossing for net %d",
                     deck[q].x, deck[q].z, g_fbx[deck[q].k].span, g_fbx[deck[q].k].look, deck[q].st, unet);
                fb_refuse(mgr, FB_R_ULOOK, "no crossing art for the bridge look at (%d,%d)", deck[q].x, deck[q].z);
                *pnm = nm;
                return 0;
            }
            if (deck[q].h != h) {
                fb_refuse(mgr, FB_R_UNDER, "decks of different heights in one crossing at (%d,%d)", deck[q].x, deck[q].z);
                *pnm = nm;
                return 0;
            }
            for (c0 = 0; c0 < 4; c0++) {
                BYTE b = 0;
                if (!fbx_alt(mgr, deck[q].x + (c0 & 1), deck[q].z + (c0 >> 1), &b)) continue;
                if (b < lo) lo = b;
                if (b > hi) hi = b;
            }
        }
        if (hi < 0) { j = j1 + 1; continue; }
        /* AVUNDER: a multi-row avenue / boulevard drag takes, when it can, a drop whose crossings have the twins it needs
           (pass 0); else any drop as before (pass 1: the row crosses two-way, AVL / BV leave the band two-way) */
        for (pass = want && unet == 1 ? 0 : 1; pass < 2; pass++) {
            best = -99; bcost = 99;
            for (t = 0; t < 8; t++) {   /* the drop every cell of the run has art for, moving the vertices least */
                int ok = 1, c1 = lo - h - t, c2 = hi - h - t, cst;
                c1 = c1 < 0 ? -c1 : c1; c2 = c2 < 0 ? -c2 : c2;
                cst = c1 > c2 ? c1 : c2;
                for (q = j; q <= j1 && ok; q++) {
                    DWORD cid = fbx_cross_id(deck[q].k, deck[q].st, unet, t);
                    if (!cid || (!pass && cid < 65536 && (g_ubv_mask[cid] & want) != want)) ok = 0;
                }
                if (ok && cst < bcost) { bcost = cst; best = t; }
            }
            if (best >= 0 && bcost <= g_fb_adj) break;
        }
        if (want && unet == 1 && !g_fbx_quiet) {
            if (pass == 0) InterlockedIncrement(&g_avu_n_drop2);
            else {
                InterlockedIncrement(&g_avu_n_twoway);
                logf("avunder: (%d,%d) ground %d..%d, deck %d: no drop within %d has the %s twins installed: this row "
                     "crosses two-way", deck[j].x, deck[j].z, lo, hi, h, g_fb_adj, want == 0x03 ? "avenue" : "boulevard");
            }
        }
        if (best < 0 || bcost > g_fb_adj) {
            int maxd = -1;
            for (t = 0; t < 8; t++) if (fbx_cross_id(deck[j].k, deck[j].st, unet, t)) maxd = t;
            if (!g_fbx_quiet) logf("forcebridge under: (%d,%d) ground %d..%d, deck %d: no crossing drop within %d (art drops up to %d)",
                 deck[j].x, deck[j].z, lo, hi, h, g_fb_adj, maxd);
            fb_refuse(mgr, hi - h > maxd ? FB_R_UHIGH : FB_R_ULOW, "ground %d above the deck at a crossing (x %d)",
                      hi - h, deck[j].x);
            *pnm = nm;
            return 0;
        }
        if (bcost) {   /* cut / fill: every vertex of the run's cells to deck + best */
            for (q = j; q <= j1; q++) for (c = 0; c < 4; c++) {
                int vx = deck[q].x + (c & 1), vz = deck[q].z + (c >> 1);
                BYTE b = 0;
                if (!fbx_alt(mgr, vx, vz, &b) || (int)b == h + best) continue;
                if (!fbx_vtx_ok(mgr, net, vx, vz)) {
                    for (v = nm - 1; v >= 0; v--) fbx_setalt(mgr, moved[v].x, moved[v].z, moved[v].old);
                    fb_refuse(mgr, FB_R_UDIG, "crossing vertex (%d,%d) must move and something on its 4 cells stops it", vx, vz);
                    *pnm = 0;
                    return 0;
                }
                if (nm >= mcap) continue;
                moved[nm].x = vx; moved[nm].z = vz; moved[nm].old = b; nm++;
                fbx_setalt(mgr, vx, vz, h + best);
            }
            if (!g_fbx_quiet) logf("forcebridge under: %s(%d,%d) ground %d..%d -> %d (deck %d + %d): crossing cell%s levelled",
                 g_fbx_dry ? "plan: " : "", deck[j].x, deck[j].z, lo, hi, h + best, h, best, j1 > j ? "s" : "");
        }
        j = j1 + 1;
    }
    *pnm = nm;
    return 1;
}

/* AVUNDER: the road blocks again around crossings just written (ax, az / bx, bz = the drag's cells just before and just
   after the run of deck cells). The stock drag tiled those cells while the deck was still a deck (the road ended there),
   so the stock pieces beside a crossing can be a bend / T instead of the straight halves of an avenue (measured, lamp
   viaduct, row 2 of an avenue: (12,36) / (13,36) became AVL's "U-turn with a road" ends and the crossing row stayed a
   band of its own, two-way). Each side's cells, 2 across, are retiled now that the crossing stands (the ROAD retile
   pass then runs the road blocks over them, rb_pass), then the road blocks run over the whole box once more. */
static void fbx_avu_pass(BYTE *mgr, int ax, int az, int bx, int bz) {
    int x0 = ax < bx ? ax : bx, z0 = az < bz ? az : bz, x1 = ax > bx ? ax : bx, z1 = az > bz ? az : bz, side;
    int along_x = az == bz;                                     /* the drag runs along x: "across" = z */
    if (!g_ubv_n || !avund_on() || g_rb_busy) return;
    for (side = 0; side < 2; side++) {
        int cx = side ? bx : ax, cz = side ? bz : az, rect[6];
        rect[0] = (along_x ? cx : cx - 2) << 8; rect[1] = (along_x ? cz - 2 : cz) << 8; rect[2] = 0;
        rect[3] = (along_x ? cx : cx + 2) << 8; rect[4] = (along_x ? cz + 2 : cz) << 8; rect[5] = 0;
        __try { ((PFN_Retile)VT(mgr, 0xb0))(mgr, 0, rect, 3); }
        __except (EXCEPTION_EXECUTE_HANDLER) { logf("### avunder: exception 0x%08lX in a retile", GetExceptionCode()); }
    }
    g_rb_mgr = mgr;
    InterlockedIncrement(&g_rb_busy);
    logf("avunder: road pass over (%d,%d)-(%d,%d) after the crossings (both sides retiled)", x0 - 3, z0 - 3, x1 + 3, z1 + 3);
    __try { rb_road_blocks(mgr, x0 - 3, z0 - 3, x1 + 3, z1 + 3, "edit"); }   /* "edit": the blocks' edit-pass rules */
    __except (EXCEPTION_EXECUTE_HANDLER) { logf("### avunder: exception 0x%08lX in the road pass", GetExceptionCode()); }
    InterlockedDecrement(&g_rb_busy);
    InterlockedIncrement(&g_avu_n_pass);
}

/* AVUNDER: the Road panel (sc3resize ROADMENU, Avenue / Boulevard widths) refuses the whole band when any row's cell is
   not valid in the stock drag compute FUN_1000488d. The compute marks a row that runs through a road deck red (measured
   2026-12-10, statues avenue bridge at z 45 / 46, an Avenida drag at x 129 / 130 from z 40 to 50: "No se puede: fila 2,
   celda 130,40 (regla de la calle)", the same for a drag starting at x 130, flat empty ground, the deck pass slot +0x158
   answering 0 on every cell), while the single-road tool ignores that colour: its commit keeps the marked cells and
   fbx_mark marks the cells past the deck. So an Avenue / Boulevard could never be dragged under a bridge with the panel.
   The panel asks here, per red row: 1 = the row crosses at least one bridge deck and passes UNDER's checks (fbx_check,
   dry and quiet: no ground moved, no dialog), deckmask[i] = 1 for the deck cells it crosses (the panel tests the other
   cells with the stock single-cell tests); 0 = not a crossing, or refused (the panel keeps the stock refusal). mgr NULL =
   the manager of the last road pass. */
__declspec(dllexport) int __cdecl sc3_under_row_ok(void *mgr, int net, const DWORD *pts, int n, BYTE *deckmask) {
    FbxD deck[FB_UNDERMAX];
    FbxM moved[4 * FB_UNDERMAX + 8];
    int nd = 0, nm = 0, ok = 0, q, live;
    BYTE *m = (BYTE *)(mgr ? mgr : g_rb_mgr);
    if (!m || !pts || n < 3 || n > 4096 || (net != 1 && net != 2) || !g_fbx_on || !avund_on() || !avu_mp_ok())
        return 0;   /* MPUNDER: in a session the panel asks at record time; the rows replay as one netrows record */
    fbx_build();
    live = g_fbx_dry;                            /* a row plan in progress keeps its overlay */
    if (!live) { g_fbx_dry = 1; g_fbx_nvo = 0; }
    g_fbx_quiet = 1;
    __try {
        ok = fbx_check(m, (DWORD)net, (DWORD *)pts, (DWORD)n, deck, &nd, moved, &nm, (int)(sizeof(moved) / sizeof(moved[0])));
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
    g_fbx_quiet = 0;
    if (!live) { g_fbx_dry = 0; g_fbx_nvo = 0; }
    for (q = 0; q < nd; q++) if (deck[q].run < 0) ok = 0;            /* the row stops on the bridge: stock */
    if (!nd) ok = 0;
    if (deckmask) {
        memset(deckmask, 0, (size_t)n);
        for (q = 0; q < nd; q++) if (deck[q].i >= 0 && deck[q].i < n) deckmask[deck[q].i] = 1;
    }
    return ok;
}

static char __fastcall fbx_drag(BYTE *mgr, void *edx, DWORD a1, DWORD a2, DWORD net, DWORD cost, DWORD a5, DWORD *pts,
                                DWORD cnt, DWORD a8) {
    FbxD deck[FB_UNDERMAX];
    FbxM moved[4 * FB_UNDERMAX + 8];
    int nd = 0, nm = 0, j;
    char r;
    (void)edx;
    if (!g_fbx_on || (net != 1 && net != 2) || !pts || !cnt || cnt > 4096 || force_span_mp_off())
        return ((PFN_FtDrag)g_fbx_orig_drag)(mgr, 0, a1, a2, net, cost, a5, pts, cnt, a8);
    fbx_build();
    if (g_fb_trace) logf("forcebridge trace: drag net %lu, %lu cells (%d,%d) .. (%d,%d)", net, cnt, (int)pts[0] >> 8,
                         (int)pts[1] >> 8, (int)pts[3 * (cnt - 1)] >> 8, (int)pts[3 * (cnt - 1) + 1] >> 8);
    if (!fbx_check(mgr, net, pts, cnt, deck, &nd, moved, &nm, (int)(sizeof(moved) / sizeof(moved[0])))) {
        for (j = nm - 1; j >= 0; j--) fbx_setalt(mgr, moved[j].x, moved[j].z, moved[j].old);   /* AVUNDER: an earlier run's cut */
        return 0;
    }
    if (nd) fbx_mark(mgr, net, pts, cnt, 1);       /* the path counts as dragged past the bridge we cross under */
    r = ((PFN_FtDrag)g_fbx_orig_drag)(mgr, 0, a1, a2, net, cost, a5, pts, cnt, a8);
    if (nd) fbx_mark(mgr, net, pts, cnt, 0);
    if (!r && nm) {                                 /* nothing built: the ground goes back */
        for (j = nm - 1; j >= 0; j--) ((PFN_FbSetAltU)g_fb_setalt)(mgr, 0, moved[j].x, moved[j].z, moved[j].old);
        logf("forcebridge under: the drag built nothing, %d crossing vertex(es) put back", nm);
    }
    for (j = 0; j < nd;) {
        int j1 = j, q, ip, in, x0, z0, x1, z1;
        while (j1 + 1 < nd && deck[j1 + 1].run == deck[j].run) j1++;
        if (deck[j].run < 0) { j = j1 + 1; continue; }
        ip = deck[j].i - 1; in = deck[j1].i + 1;
        x0 = (int)pts[3 * ip] >> 8; z0 = (int)pts[3 * ip + 1] >> 8; x1 = (int)pts[3 * in] >> 8; z1 = (int)pts[3 * in + 1] >> 8;
        if (fbx_is_net(mgr, x0, z0, (int)net) && fbx_is_net(mgr, x1, z1, (int)net)) {
            int dnet = g_fbx[deck[j].k].net;
            for (q = j; q <= j1; q++) fbx_make(mgr, deck[q].x, deck[q].z, deck[q].k, deck[q].h, deck[q].same);
            fbx_spb(mgr, dnet, x0 < x1 ? x0 : x1, z0 < z1 ? z0 : z1, x0 > x1 ? x0 : x1, z0 > z1 ? z0 : z1);
            /* round 5: the slope ends beside the crossing (SLE) were chosen during the stock drag, while the deck cell
               was still a deck (road ends there): measured, 27007 / 27010 at (13,21) / (13,23) beside a road under a
               rail deck, SLE's load pass then laid 11201 (road both ends). The pass again now that the crossing is road */
            if (g_sle_on) sle_run(mgr, x0 < x1 ? x0 : x1, z0 < z1 ? z0 : z1, x0 > x1 ? x0 : x1, z0 > z1 ? z0 : z1, "under");
            fbx_avu_pass(mgr, x0, z0, x1, z1);                                                         /* AVUNDER */
        } else logf("forcebridge under: (%d,%d) deck crossed but the network is not on both sides after the drag: no "
                    "crossing", deck[j].x, deck[j].z);
        j = j1 + 1;
    }
    return r;
}

/* manager slot +0x158 FUN_10014939(net, x << 8, z << 8, y) ret 0x10: "this cell stops a run of net" (another
   network's piece, or a Protected piece of net). The road / rail tool's drag path and the run split FUN_1000938b both
   stop at a bridge cell, so nothing beyond it is built (measured with the tool's own drag). A deck cell of the OTHER
   network does not stop the tool's path here, so the drag reaches past the bridge; the run split keeps the stock
   answer (measured: passing it there too makes the straight-run builder stop at the deck and drop the far side), so
   both sides are built and fbx_drag then writes the crossing on the deck cell. */
static volatile LONG g_fbx_n_pass;
static DWORD g_fbx_split0, g_fbx_split1;         /* FUN_1000938b, the run split: keeps the stock answer */
static int g_fbx_px = -9, g_fbx_pz = -9;         /* the previous cell asked (game thread): the drag's direction */
static char __fastcall fbx_blocked(BYTE *mgr, void *edx, DWORD net, int x, int z, int y) {
    char r = ((PFN_FbBlk)g_fbx_orig158)(mgr, edx, net, x, z, y);
    DWORD ret = (DWORD)_ReturnAddress();
    long id;
    int k, px = g_fbx_px, pz = g_fbx_pz, c;
    g_fbx_px = x >> 8; g_fbx_pz = z >> 8;
    if (!r || !g_fbx_on || (net != 1 && net != 2) || fb_mp_drag_off()) return r;
    if (ret >= g_fbx_split0 && ret < g_fbx_split1) return r;   /* the split cuts at the deck, both sides get built */
    id = fbx_cell(mgr, x >> 8, z >> 8, NULL);
    if (id < 0 || (k = fbx_find((DWORD)id)) < 0 || !(c = fbx_cross(k, net))) return r;
    if (c == 2 && !fbx_across(k, px, pz, x >> 8, z >> 8)) return r;   /* a road along a road bridge: stock stop */
    InterlockedIncrement(&g_fbx_n_pass);
    if (g_fb_trace) logf("forcebridge trace: run of net %lu passes the deck %ld at (%d,%d)", net, id, x >> 8, z >> 8);
    return 0;
}

/* round 4 (underbridge2): the Rail tool's path. Its cell test FUN_10010731 asks the drag predicate (path +0x40 vt+0xc)
   for the cell's occupant; the rail path's predicate is FUN_1001ade7 (vtable 0x1002c57c, "flags 0x20800 or id 0xe /
   0xf", wrapped by CROSS), which refuses every road bridge piece, so a real Rail tool drag stopped one cell before a road
   deck and never reached slot +0x158 or the commit (measured: Frida on FUN_10010731, cell (13,11) = deck 88 -> 0). Only
   inside FUN_10010731 (return address 0x10010731..0x100107d1), a road deck or road column answers 1, so the path reaches
   the deck: the commit then writes the crossing or refuses with the reason (column, look, height), as for the Road tool.
   Off: SC3NETMOD_UBRAIL=0. */
typedef char (__fastcall *PFN_FbPredT)(void *pred, void *edx, void *occ);
static DWORD g_ub_rpred_orig, g_ub_cell0, g_ub_cell1;
static volatile LONG g_ub_n_rpass;
static char __fastcall ub_rail_pred(void *pred, void *edx, void *occ) {
    char r = ((PFN_FbPredT)g_ub_rpred_orig)(pred, edx, occ);
    DWORD ret = (DWORD)_ReturnAddress(), id;
    int k;
    if (r || !occ || ret < g_ub_cell0 || ret >= g_ub_cell1 || !g_fbx_on || fb_mp_drag_off()) return r;
    __try { id = ((PFN_FbId)g_fbx_id)(occ) & 0xffff; } __except (EXCEPTION_EXECUTE_HANDLER) { return r; }
    k = fbx_find(id);
    if ((k >= 0 && g_fbx[k].net == 1) || fb_col_net(id) == 1 ||
        (g_fbx_rsame_on && ((k >= 0 && g_fbx[k].net == 2) || fb_col_net(id) == 2))) {   /* round 5: rail under rail */
        InterlockedIncrement(&g_ub_n_rpass);
        return 1;
    }
    return r;
}

/* order b, in fb_prepare: a span cell holding a straight of the other network that runs across the span is kept for
   a crossing (1), anything else blocks (0) */
static int fbx_keep(BYTE *mgr, int x, int z, int net) {
    void *o = NULL;
    long id;
    DWORD st = 0;
    int other = net == 1 ? 2 : 1, ok = 0, same = 0;
    if (!g_fbx_on || g_fb_nunder >= FB_UNDERMAX) return 0;
    id = fbx_cell(mgr, x, z, &o);
    if (id < 0 || !o) return 0;
    __try {
        st = (DWORD)(*(DWORD *)((BYTE *)o + 0x10) >> 30);        /* state: word0 bits 30-31 (nb_drive walk) */
        ok = (id == (other == 1 ? 29 : 44)) && st == (DWORD)(1 - g_fb_axis)
             && ((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, (DWORD)other, o);
        if (!ok && net == 1 && g_fbx_same_on && id == 29 && st == (DWORD)(1 - g_fb_axis)   /* round 3: road under road */
            && ((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, 1, o)) ok = same = 1;
        if (!ok && net == 2 && g_fbx_rsame_on && id == 44 && st == (DWORD)(1 - g_fb_axis)  /* round 5: rail under rail */
            && ((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, 2, o)) ok = same = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
    ((PFN_FbRel)VT(o, 8))(o, 0);
    if (!ok) return 0;
    g_fb_under[g_fb_nunder].x = x; g_fb_under[g_fb_nunder].z = z; g_fb_under[g_fb_nunder].k = -1;
    g_fb_under[g_fb_nunder].same = same;
    g_fb_under[g_fb_nunder].unet = same ? net : other;
    g_fb_nunder++;
    return 1;
}
static int fbx_kept(int x, int z) {
    int i;
    for (i = 0; i < g_fb_nunder; i++) if (g_fb_under[i].x == x && g_fb_under[i].z == z) return 1;
    return 0;
}

/* the piece FUN_1000122a writes on span cell i (0 = the first span cell) of a span of L cells: the first Bridges
   record with this axis and minLen <= L; B[0] x ac, C x k, D[0] x a0 (k = L / nC, ac = (L - k nC) / 2, a0 = the rest).
   Record = {count (itself included), axis, minLen, nA, A.., nB, B.., nC, C.., nD, D.., nE, E..}, values id << 8 | state */
static long fbx_layout(DWORD *vec, int axis, int L, int i) {
    DWORD *p, *end;
    if (!vec || !vec[0] || vec[0] == vec[1]) return -1;
    for (p = (DWORD *)vec[0], end = (DWORD *)vec[1]; p + 3 < end && p[0] >= 3; p += p[0]) {
        DWORD *q = p + 3, *lst[5], n[5];
        int j, k, ac, a0;
        if ((int)p[1] != axis || (int)p[2] > L) continue;
        for (j = 0; j < 5; j++) { n[j] = q[0]; lst[j] = q + 1; q += 1 + q[0]; if (q > end) return -1; }
        if (!n[1] || !n[2] || !n[3]) return -1;
        k = L / (int)n[2];
        ac = (L - k * (int)n[2]) >> 1;
        a0 = L - k * (int)n[2] - ac;
        (void)a0;
        if (i < ac) return (long)(lst[1][0] >> 8);
        if (i < ac + k * (int)n[2]) return (long)(lst[2][(i - ac) % n[2]] >> 8);
        return (long)(lst[3][0] >> 8);
    }
    return -1;
}

/* round 4: as fbx_layout, the list value itself (id << 8 | state) */
static long fbx_layout2(DWORD *vec, int axis, int L, int i) {
    DWORD *p, *end;
    if (!vec || !vec[0] || vec[0] == vec[1]) return -1;
    for (p = (DWORD *)vec[0], end = (DWORD *)vec[1]; p + 3 < end && p[0] >= 3; p += p[0]) {
        DWORD *q = p + 3, *lst[5], n[5];
        int j, k, ac;
        if ((int)p[1] != axis || (int)p[2] > L) continue;
        for (j = 0; j < 5; j++) { n[j] = q[0]; lst[j] = q + 1; q += 1 + q[0]; if (q > end) return -1; }
        if (!n[1] || !n[2] || !n[3]) return -1;
        k = L / (int)n[2];
        ac = (L - k * (int)n[2]) >> 1;
        if (i < ac) return (long)lst[1][0];
        if (i < ac + k * (int)n[2]) return (long)lst[2][(i - ac) % n[2]];
        return (long)lst[3][0];
    }
    return -1;
}

/* a refusal that also closes the rest of a batch: the first refused row shows the dialog, later rows are skipped */
static int fb_refuse_row(BYTE *mgr, int reason, const char *detail, int a, int b) {
    if (g_fb_batch) {
        if (g_fb_plan.on && g_fb_plan.refused) { logf("forcebridge: row skipped (the batch was refused)"); return 1; }
        g_fb_plan.on = 1; g_fb_plan.refused = 1; g_fb_plan.axis = g_fb_axis; g_fb_plan.fixed = g_fb_fixed;
        g_fb_plan.lo = g_fb_lo; g_fb_plan.hi = g_fb_hi;
    }
    return fb_refuse(mgr, reason, detail, a, b);
}

/* ---------------------------------------------------------------- FBPIPES: the approach earthworks (round 3)
 * Measured on Europolis 1024 (round 3, SC3NETMOD_FBTRACE + fb_probe.py under): the stock builder FUN_1000122a moves
 * these vertices of a drag lo..hi (span lo+4..hi-4), on both vertex lines across the road: lo+3 / hi-2 to deck + 5,
 * lo+4 / hi-3 to deck + 3 (validate 0x1000986f, then place 0x10009613), and the approach road (manager vt+0x150
 * FUN_100077e7, SIMDIRT CanPrepareForRoad 0x1000add0) grades lo+2 / hi-1 between the end and deck + 5 (at most 2 per
 * vertex); lo, lo+1, hi, hi+1 stay at the end height. validate refuses to move a vertex when one of its 4 cells holds,
 * on the surface (+0x3c), pipe (+0x40) or subway (+0x44) layer, an occupant that is not major type 5 and not an
 * unprotected piece of the dragged network [CONFIRMED @ 0x1000986f]; FUN_100077e7 applies the same rule to the cells
 * around every vertex the grade moves [CONFIRMED @ 0x100077e7]. Europolis has a water pipe line every 10 to 12 cells
 * under the whole city, so almost every forced drag there was refused (validate(774,962) h=78: pipe piece 334 on
 * cells (774,961) / (774,962)), while a drag whose 6 approach cells per side miss the pipes built (776..789, z 962,
 * family 18052, default deck rule). Not a map-size or coordinate limit. The stock rule stays (a forced bridge does not
 * dig up the player's pipes); this asks validate itself, before anything is terraformed, and names the reason.
 * Off: SC3NETMOD_FBPIPES=0 (the stock builder then refuses with its own 0x285, terrain put back by fb_forced). */
typedef char (__fastcall *PFN_FbVal)(void *mgr, void *edx, int x, int z, DWORD h, DWORD net);   /* 0x1000986f ret 0x10 */
static DWORD g_fb_val;
static int g_fb_pipes_on;
static volatile LONG g_fb_n_pipes;

static int fb_layer_hit(BYTE *mgr, int off, int x, int z) {     /* an occupant on layer mgr+off at cell (x, z) */
    void *layer = *(void **)(mgr + off), *obj = NULL;
    int cell[3];
    char hit;
    cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
    __try {
        hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &obj);
        if (!hit || !obj) return 0;
        ((PFN_FbRel)VT(obj, 8))(obj, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}

/* ---------------------------------------------------------------- FBPIPEMOVE: pipes under an approach (stream eu1024, 2026-12-09)
 * Owner (release 2026-12-08 known issue): "On Europolis 1024 most forced bridges are refused": the map has a water pipe
 * line along z every 10 to 12 cells (96 lines across z 600..603) plus diagonal subway lines, and FBPIPES refused every
 * approach vertex the stock builder must move over one. A drag along z on or beside a pipe line has the pipe under its
 * whole approach, so no other ramp position or deck height avoids it.
 * The stock tests: validate 0x1000986f (each vertex the builder moves) and the approach road FUN_100077e7 (each vertex
 * its grade moves, terrain vt+0x144, which also reaches the vertex lines beside the road: measured, (395,516) for a road
 * on z 517) look at the 4 cells of the vertex on the surface (+0x3c), pipe (+0x40) and subway (+0x44) layers and refuse
 * any occupant there that is not a tree or an unprotected piece of the dragged network; validate only when the height
 * changes (`if (local_6 != (char)param_3)` [CONFIRMED @ 0x1000986f], pipe lookup 0x100099ce, subway 0x10009a58;
 * FUN_100077e7 pipe 0x100079b3, subway 0x10007a12; and place 0x10009613 tests the same 3 layers again with one lookup
 * at 0x1000970e before it moves a vertex [CONFIRMED @ disassembly; measured: place(306,495) h=78 -> 0 with validate
 * passing, a road along a pipe line]).
 * Rule (the pipes stay where they are and keep working; the ground may move over them; measured step by step in game):
 *   1. during a forced run of the stock builder (game thread), those five pipe / subway lookups answer "nothing" for a
 *      pipe or subway piece that is not Protected for its own network (PIPE / SUBW_GRND_Protected.txt, FUN_1001a7f7) on a
 *      cell near the drag, and the cell is recorded. Surface occupants keep the stock rule (r_beside / the stock 0x285).
 *   2. the builder refuses: fb_forced_core puts the ground back, the pipes never moved, nothing to do.
 *   3. the bridge is built: every recorded piece stays where it is, the SAME object with its id and state, so the water
 *      and subway networks keep every cell and every join they had. A piece whose cell corner (x, z) changed height is
 *      re-seated at the new height: a new occupant of the same id and state (manager vt+0x48) replaces it with the
 *      layer's own calls (layer vt+0x48 remove, vt+0xec position {x, z, ground}, layer vt+0x3c insert, manager +0x34
 *      vt+0x3c notify: the sequence fbx_make and the stock crossing switch FUN_100167d4 use), which sc3undo journals.
 *      Charged: the pipe tool's price per cell whose ground changed (cost table vt+0x54(0x4394) = $5, subway 0x43f8 = $150, the prices register_layer_net5 0x100100bc
 *      / net6 0x1000f2c7 give their tools), budget vt+0x14 WithdrawFunds as FUN_10014a23 does at 0x100151bc.
 *      Then (FBPIPESLOPE, SC3NETMOD_FBPIPESLOPE=0 off) the pipe tool's commit FUN_10014a23 runs over each run of those
 *      cells whose new ground is planar (tilted along one axis): it swaps in the stock slope pieces (11649 / 11647 along
 *      the pipe, 11650 across it, measured at (306,493..496)) on the pieces in place. A cell with one raised corner keeps
 *      its flat piece: the commit removes the piece there (measured (493,460)); a piece it drops anyway is put back.
 *      Tried first and dropped (measured, Europolis 1024 (492..504, z 461)): lifting the pieces (the bulldozer's call)
 *      and laying them again with the pipe commit FUN_10014a23 net 5. The commit lays nothing on a cell with one raised
 *      corner, as the pipe tool would refuse it, so the approach edges (493,460) / (493,462) were left without pipe and
 *      the water line was cut.
 *   Before the builder (fb_prepare): the cells FBPIPES finds are priced; funds short of that -> r_pipefunds, nothing done.
 * Off: SC3NETMOD_FBPIPEMOVE=0 (round 3: FBPIPES refuses). */
#define FBPM_MAX 128
#define FBPM_SNAP 8192
typedef LONGLONG (__fastcall *PFN_FbFundsB)(void *b, void *edx);                             /* budget vt+0x10 */
typedef void (__fastcall *PFN_FbWithdraw)(void *b, void *edx, int amount);                   /* budget vt+0x14 */
typedef int (__fastcall *PFN_FbPrice)(void *b, void *edx, DWORD id);                         /* budget vt+0x54 */
typedef BYTE (__stdcall *PFN_FbProt)(int net, int id);                                       /* FUN_1001a7f7 ret 8 */
typedef char (__fastcall *PFN_FbCommit)(void *mgr, void *edx, void *layer, DWORD a2, DWORD net, DWORD cost, DWORD *box,
                                         DWORD *cells, DWORD n, DWORD a8);                    /* FUN_10014a23 */
static int g_fbpm_on, g_fbpm_slope;
/* FBPIPEHOLD2 (stream mptrees 2026-12-21, SC3NETMOD_FBPIPEHOLD2=0 = the old window: a run cell and its 4 neighbours):
   the slope commit ends in the tiling rules pass, which goes on from every piece it changed to that piece's neighbours,
   and it removes a piece that stands on ground with one raised corner. Such cells lie along both sides of the approaches,
   so a commit can drop pieces well outside its run: the axis-1 commit on (102,50) dropped the diagonal (101,49) / (101,51)
   of paired pipe lines, and row 2 of an avenue (z 43) dropped (101,41) on the far side of row 1
   (verify/mptrees/RESULTS.md). With it on, every piece of the layer in the run's box grown by FBPM_HOLD_R cells is held
   for the commit, and a cell the commit left empty gets its piece back. Game thread only (the static lists). */
#define FBPM_HOLD_R 16
#define FBPM_HOLD_N ((32 + 2 * FBPM_HOLD_R) * (1 + 2 * FBPM_HOLD_R))
static int g_fbpm_hold2;
static void *g_fbpm_old[FBPM_HOLD_N];
static int g_fbpm_ox[FBPM_HOLD_N], g_fbpm_oz[FBPM_HOLD_N];
static volatile LONG g_fbpm_rec;                  /* 1 while a forced run of the stock builder records (fb_forced) */
static DWORD g_fbpm_tid;
static BYTE *g_fbpm_m, *g_fbpm_mgr;
static struct { int x, z, sub; DWORD id; } g_fbpm_c[FBPM_MAX];   /* pipe (sub 0) / subway (sub 1) cells and their piece */
static int g_fbpm_n, g_fbpm_over, g_fbpm_price;
static int g_fbpm_b[4];                           /* the recording box (cells): x0, z0, x1, z1 */
static BYTE g_fbpm_snap[FBPM_SNAP];
static int g_fbpm_sv[4];                          /* the snapshot box (vertices) */
static volatile LONG g_fbpm_n_moves, g_fbpm_n_cells, g_fbpm_n_fail, g_fbpm_n_hidden;

static int fbpm_prot(int sub, DWORD id) {
    int r = 1;
    __try { r = ((PFN_FbProt)(g_fbpm_m + 0x1a7f7))(sub ? 6 : 5, (int)id) != 0; } __except (EXCEPTION_EXECUTE_HANDLER) { r = 1; }
    return r;
}

/* the piece on the pipe (sub 0) or subway (sub 1) layer at (x, z): 1 and its id, else 0 */
static int fbpm_piece(BYTE *mgr, int sub, int x, int z, DWORD *id) {
    void *layer = *(void **)(mgr + (sub ? 0x44 : 0x40)), *o = NULL;
    int cell[3], r = 0;
    cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
    __try {
        if (((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &o) && o) {
            if (id) *id = ((PFN_FbId)(g_fbpm_m + 0x1a93d))(o) & 0xffff;
            ((PFN_FbRel)VT(o, 8))(o, 0);
            r = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; }
    return r;
}

/* validate refuses vertex (vx, vz) only because of pipe / subway pieces that may move: the surface rule (major type 5,
   or the dragged network's unprotected piece: manager vt+0x14c and FUN_1001a7f7) holds on all 4 cells, and no pipe /
   subway piece there is Protected for its own network */
static int fbpm_movable(BYTE *mgr, DWORD net, int vx, int vz) {
    int cx, cz, sub;
    for (cx = vx - 1; cx <= vx; cx++) for (cz = vz - 1; cz <= vz; cz++) {
        void *o = NULL;
        long id = fbx_cell(mgr, cx, cz, &o);
        if (id >= 0 && o) {
            int ok = 0;
            __try {
                ok = ((PFN_FbMajor)VT(o, 0x54))(o, 0) == 5 ||
                     (((PFN_Fb2)VT(mgr, 0x14c))(mgr, 0, net, o) && !((PFN_FbProt)(g_fbpm_m + 0x1a7f7))((int)net, (int)id));
            } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
            ((PFN_FbRel)VT(o, 8))(o, 0);
            if (!ok) return 0;
        }
        for (sub = 0; sub < 2; sub++) {
            DWORD pid = 0;
            if (fbpm_piece(mgr, sub, cx, cz, &pid) && fbpm_prot(sub, pid)) return 0;
        }
    }
    return 1;
}

static int fbpm_in(int x, int z, int sub) {
    int i;
    for (i = 0; i < g_fbpm_n; i++) if (g_fbpm_c[i].x == x && g_fbpm_c[i].z == z && g_fbpm_c[i].sub == sub) return 1;
    return 0;
}
static int fbpm_add(int x, int z, int sub, DWORD id) {
    if (fbpm_in(x, z, sub)) return 1;
    if (g_fbpm_n >= FBPM_MAX) { g_fbpm_over = 1; return 0; }
    g_fbpm_c[g_fbpm_n].x = x; g_fbpm_c[g_fbpm_n].z = z; g_fbpm_c[g_fbpm_n].sub = sub; g_fbpm_c[g_fbpm_n++].id = id;
    return 1;
}

/* fb_approach_check: the pipe / subway cells of vertex (vx, vz), for the price check before the builder */
static void fbpm_note(BYTE *mgr, int vx, int vz) {
    int cx, cz, sub;
    for (cx = vx - 1; cx <= vx; cx++) for (cz = vz - 1; cz <= vz; cz++) for (sub = 0; sub < 2; sub++) {
        DWORD id = 0;
        if (fbpm_piece(mgr, sub, cx, cz, &id)) fbpm_add(cx, cz, sub, id);
    }
}

/* the lookups 0x100099ce / 0x10009a58 (validate), 0x100079b3 / 0x10007a12 (approach road) and 0x1000970e (place
   0x10009613, one call for the surface, pipe and subway layers in turn; the surface layer is always the stock answer),
   each `mov eax,[ecx]; push edx; call [eax+0x78]` (6 bytes) -> `push edx; call fbpm_look_thunk`. Stack at entry: [ret][cell*][obj**], ecx =
   the layer, ret 8, al = found. While a forced run records (game thread), a movable pipe / subway piece on a cell of the
   recording box reads as none and is recorded; anything else, or a full list, is the stock answer. */
static char __stdcall fbpm_look_c(void *layer, int *cell, void **out) {
    char hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, out);
    if (hit && *out && g_fbpm_rec && g_fbpm_mgr && GetCurrentThreadId() == g_fbpm_tid) {
        int x = cell[0] >> 8, z = cell[1] >> 8, sub = -1;
        DWORD id = 0;
        __try {
            if (layer == *(void **)(g_fbpm_mgr + 0x40)) sub = 0;
            else if (layer == *(void **)(g_fbpm_mgr + 0x44)) sub = 1;
            if (sub >= 0) id = ((PFN_FbId)(g_fbpm_m + 0x1a93d))(*out) & 0xffff;
        } __except (EXCEPTION_EXECUTE_HANDLER) { sub = -1; }
        if (sub >= 0 && x >= g_fbpm_b[0] && x <= g_fbpm_b[2] && z >= g_fbpm_b[1] && z <= g_fbpm_b[3] && !fbpm_prot(sub, id)
            && fbpm_add(x, z, sub, id)) {
            ((PFN_FbRel)VT(*out, 8))(*out, 0);
            *out = NULL;
            InterlockedIncrement(&g_fbpm_n_hidden);
            return 0;
        }
    }
    return hit;
}
static __declspec(naked) void fbpm_look_thunk(void) {
    __asm {
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        push ecx
        call fbpm_look_c
        ret 8
    }
}

static int fbpm_prices(BYTE *mgr, int *pp, int *ps, LONGLONG *funds) {
    void *bud = *(void **)(mgr + 0x38);
    __try {
        *pp = ((PFN_FbPrice)VT(bud, 0x54))(bud, 0, 0x4394);
        *ps = ((PFN_FbPrice)VT(bud, 0x54))(bud, 0, 0x43f8);
        if (funds) *funds = ((PFN_FbFundsB)VT(bud, 0x10))(bud, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}

/* fb_prepare, after FBPIPES passed: the cells it found are priced against the funds. 0 = go on (the list is cleared for
   the recording), else FB_R_PIPEFUNDS / FB_R_PIPES. */
static int fbpm_precheck(BYTE *mgr) {
    int i, pp = 0, ps = 0, np = 0, ns = 0, price;
    LONGLONG funds = 0;
    if (g_fbpm_over) return FB_R_PIPES;
    if (!g_fbpm_n) return 0;
    for (i = 0; i < g_fbpm_n; i++) { if (g_fbpm_c[i].sub) ns++; else np++; }
    if (!fbpm_prices(mgr, &pp, &ps, &funds)) return FB_R_PIPES;
    price = np * pp + ns * ps;
    logf("forcebridge pipemove: the approaches stand on %d pipe + %d subway cell(s): they move with the bridge, about $%d "
         "(funds $%I64d)", np, ns, price, funds);
    if (funds < (LONGLONG)price) return FB_R_PIPEFUNDS;
    g_fbpm_n = 0;
    return 0;
}

/* fb_forced, before the stock builder: the vertex heights of the box the earthworks can reach, and the recording box */
static int fbpm_begin(BYTE *mgr) {
    int a0 = g_fb_lo - FB_APPROACH - 2, a1 = g_fb_hi + FB_APPROACH + 3, c0 = g_fb_fixed - 3, c1 = g_fb_fixed + 4, a, c, ok;
    g_fbpm_n = 0; g_fbpm_over = 0;
    g_fbpm_mgr = mgr;
    g_fbpm_b[0] = g_fb_axis ? c0 : a0; g_fbpm_b[2] = g_fb_axis ? c1 - 1 : a1 - 1;
    g_fbpm_b[1] = g_fb_axis ? a0 : c0; g_fbpm_b[3] = g_fb_axis ? a1 - 1 : c1 - 1;
    g_fbpm_sv[0] = g_fbpm_b[0]; g_fbpm_sv[1] = g_fbpm_b[1]; g_fbpm_sv[2] = g_fbpm_b[2] + 1; g_fbpm_sv[3] = g_fbpm_b[3] + 1;
    ok = (a1 - a0 + 1) * (c1 - c0 + 1) <= FBPM_SNAP;
    if (ok)
        for (a = g_fbpm_sv[1]; a <= g_fbpm_sv[3]; a++) for (c = g_fbpm_sv[0]; c <= g_fbpm_sv[2]; c++) {
            BYTE v = 0xff;
            if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, c, a, &v)) v = 0xff;
            g_fbpm_snap[(a - g_fbpm_sv[1]) * (g_fbpm_sv[2] - g_fbpm_sv[0] + 1) + (c - g_fbpm_sv[0])] = v;
        }
    g_fbpm_tid = GetCurrentThreadId();
    InterlockedExchange(&g_fbpm_rec, 1);
    return ok;
}

/* a corner of cell (x, z) differs from the snapshot (outside it, or no snapshot: counted as changed) */
static int fbpm_moved(BYTE *mgr, int x, int z, int snap) {
    int k, w = g_fbpm_sv[2] - g_fbpm_sv[0] + 1;
    for (k = 0; k < 4; k++) {
        int vx = x + (k & 1), vz = z + (k >> 1);
        BYTE v = 0;
        if (!snap || vx < g_fbpm_sv[0] || vx > g_fbpm_sv[2] || vz < g_fbpm_sv[1] || vz > g_fbpm_sv[3]) return 1;
        if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, vx, vz, &v) || v != g_fbpm_snap[(vz - g_fbpm_sv[1]) * w + (vx - g_fbpm_sv[0])])
            return 1;
    }
    return 0;
}

/* re-seat the piece of listed cell i at the height of its corner (x, z) now: a NEW occupant of the same piece id and
   state (manager vt+0x48, class 0xc14f8955) takes the old one's place, as fbx_make does, so sc3undo's journal (layer
   insert / remove) puts the untouched old object back on undo. Measured: moving the old object itself (vt+0xec on it)
   left the re-seated height in the save after undo (2 records 75 -> 76). 1 = moved, 0 = already there, -1 = failed */
static int fbpm_reseat(BYTE *mgr, int i) {
    void *layer = *(void **)(mgr + (g_fbpm_c[i].sub ? 0x44 : 0x40)), *note = *(void **)(mgr + 0x34), *o = NULL, *nw = NULL;
    int cell[3], pos[3], x = g_fbpm_c[i].x, z = g_fbpm_c[i].z, r = -1;
    DWORD st;
    BYTE alt = 0, f = 0, h;
    cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
    __try {
        if (!((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &o) || !o) return -1;
        if ((((PFN_FbId)(g_fbpm_m + 0x1a93d))(o) & 0xffff) != g_fbpm_c[i].id) { ((PFN_FbRel)VT(o, 8))(o, 0); return -1; }
        h = (BYTE)(((PFN_FbV)VT(o, 0xc0))(o, 0) & 0xff);
        st = *(DWORD *)((BYTE *)o + 0x10) >> 30;
        if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &alt)) alt = h;
        if (alt == h) r = 0;
        else if (!((PFN_FbMk)VT(mgr, 0x48))(mgr, 0, &nw, 0xc14f8955, g_fbpm_c[i].id, st) || !nw) r = -1;
        else if (!((PFN_Fb0)VT(o, 0x74))(o, 0)) r = -1;
        else {
            ((PFN_Fb1)VT(layer, 0x48))(layer, 0, o);
            pos[0] = x << 8; pos[1] = z << 8; pos[2] = alt << 8;
            ((PFN_Fb1)VT(nw, 0xec))(nw, 0, pos);
            r = ((PFN_Fb1)VT(layer, 0x3c))(layer, 0, nw) ? 1 : -1;
            ((PFN_FbNote)VT(note, 0x3c))(note, 0, x, z, &f);
        }
        if (g_fb_trace && r != 0) logf("forcebridge pipemove: (%d,%d) %s %lu.%lu re-seated %u -> %u%s", x, z,
                                       g_fbpm_c[i].sub ? "subway" : "pipe", g_fbpm_c[i].id, st, h, alt, r > 0 ? "" : " FAILED");
        if (nw) ((PFN_FbRel)VT(nw, 8))(nw, 0);
        ((PFN_FbRel)VT(o, 8))(o, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = -1; logf("### forcebridge pipemove: (%d,%d) re-seat faulted", x, z); }
    return r;
}

/* the cell's 4 corners form a plane tilted along one axis (or flat): c00 = c10 and c01 = c11, or c00 = c01 and c10 = c11.
   Measured: the pipe commit run over a pipe in place swaps in the stock slope piece on such a cell (11649 / 11647 along
   the pipe, 11650 across it) and keeps the cell; on a cell with one raised corner it removes the piece. */
static int fbpm_planar(BYTE *mgr, int x, int z) {
    BYTE c[4] = { 0, 0, 0, 0 };
    int k;
    for (k = 0; k < 4; k++) if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x + (k & 1), z + (k >> 1), &c[k])) return 0;
    return (c[0] == c[1] && c[2] == c[3]) || (c[0] == c[2] && c[1] == c[3]);
}

/* FBPIPESLOPE: the pipe tool's own commit FUN_10014a23 (layer +0x40 / +0x44, net 5 / 6, cost 0) run over each run of
   consecutive listed cells whose ground moved and is planar, on the pieces in place (nothing lifted), the cells
   highlighted 0x23 for the call as the tool's drag has them. Safety: every old piece is held, and a cell the commit left
   empty gets its old piece back (layer vt+0x3c insert); a vertex the commit moved is put back (FUN_1001a581). */
static void fbpm_slopes(BYTE *mgr, const BYTE *moved) {
    void *g = NULL, *note = *(void **)(mgr + 0x34);
    BYTE **rows = NULL;
    DWORD code = 0;
    int i, ax, back = 0, nrun = 0, vback = 0;
    __try {
        void *g0 = ((void *(__cdecl *)(void))(g_fbpm_m + 0x21b37))();
        g = g0 ? ((void *(__fastcall *)(void *, void *))VT(g0, 0x8c))(g0, 0) : NULL;
        if (g) { rows = *(BYTE ***)(*(BYTE **)(*(BYTE **)((BYTE *)g + 0x6c) + 0xc) + 0xc); code = *(DWORD *)((BYTE *)g + 0x2c); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { rows = NULL; }
    if (!rows) { logf("### forcebridge pipemove: highlight grid not reached: pipes stay flat"); return; }
    for (ax = 0; ax < 2; ax++) for (i = 0; i < g_fbpm_n; i++) {
        int x = g_fbpm_c[i].x, z = g_fbpm_c[i].z, sub = g_fbpm_c[i].sub, dx = ax ? 0 : 1, dz = ax ? 1 : 0, n = 0, k, j, nm = 0;
        int run[32];
        DWORD cells[3 * 32], box[6] = { 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff };
        void **old = g_fbpm_old;
        int *ox = g_fbpm_ox, *oz = g_fbpm_oz, no = 0;
        BYTE *at[32], ob[32], vh[33][2];
        char r = 0;
        void *layer = *(void **)(mgr + (sub ? 0x44 : 0x40));
#define FBPM_OK(J) (moved[J] && fbpm_planar(mgr, g_fbpm_c[J].x, g_fbpm_c[J].z))
        if (!FBPM_OK(i)) continue;
        /* the pipe runs along this axis here (a neighbour piece on it), or along x when it has none on either */
        if (!(fbpm_piece(mgr, sub, x - dx, z - dz, NULL) || fbpm_piece(mgr, sub, x + dx, z + dz, NULL) ||
              (ax == 0 && !fbpm_piece(mgr, sub, x, z - 1, NULL) && !fbpm_piece(mgr, sub, x, z + 1, NULL)))) continue;
        for (j = 0; j < g_fbpm_n; j++)       /* the first cell of its run: no listed OK cell just before it */
            if (g_fbpm_c[j].sub == sub && g_fbpm_c[j].x == x - dx && g_fbpm_c[j].z == z - dz && FBPM_OK(j)) break;
        if (j < g_fbpm_n) continue;
        run[n++] = i;
        for (;;) {
            int nx = x + n * dx, nz = z + n * dz;
            for (j = 0; j < g_fbpm_n; j++)
                if (g_fbpm_c[j].sub == sub && g_fbpm_c[j].x == nx && g_fbpm_c[j].z == nz && FBPM_OK(j)) break;
            if (j >= g_fbpm_n || n >= 32) break;
            run[n++] = j;
        }
#undef FBPM_OK
        for (k = 0; k < n; k++) {
            int cx = g_fbpm_c[run[k]].x, cz = g_fbpm_c[run[k]].z, q;
            cells[3 * k] = (DWORD)(cx << 8); cells[3 * k + 1] = (DWORD)(cz << 8); cells[3 * k + 2] = 0;
            for (q = 0; q < 5 && !g_fbpm_hold2; q++) {   /* the cell and its 4 neighbours: the retile can remove a neighbour */
                int px = cx + (q == 1) - (q == 2), pz = cz + (q == 3) - (q == 4), cell[3], t;
                for (t = 0; t < no; t++) if (ox[t] == px && oz[t] == pz) break;
                if (t < no) continue;
                cell[0] = px << 8; cell[1] = pz << 8; cell[2] = 0; old[no] = NULL;
                __try { if (!((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &old[no])) old[no] = NULL; }
                __except (EXCEPTION_EXECUTE_HANDLER) { old[no] = NULL; }
                if (old[no]) { ox[no] = px; oz[no] = pz; no++; }
            }
        }
        if (g_fbpm_hold2) {                /* FBPIPEHOLD2: every piece of the run's box grown by FBPM_HOLD_R */
            int px, pz;
            for (px = x - FBPM_HOLD_R; px <= x + (n - 1) * dx + FBPM_HOLD_R; px++)
                for (pz = z - FBPM_HOLD_R; pz <= z + (n - 1) * dz + FBPM_HOLD_R; pz++) {
                    int cell[3];
                    if (px < 0 || pz < 0 || no >= FBPM_HOLD_N) continue;
                    cell[0] = px << 8; cell[1] = pz << 8; cell[2] = 0; old[no] = NULL;
                    __try { if (!((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &old[no])) old[no] = NULL; }
                    __except (EXCEPTION_EXECUTE_HANDLER) { old[no] = NULL; }
                    if (old[no]) { ox[no] = px; oz[no] = pz; no++; }
                }
        }
        for (k = 0; k <= n; k++) {
            ((PFN_FbAlt)g_fb_alt)(mgr, 0, x + k * dx, z + k * dz, &vh[k][0]);
            ((PFN_FbAlt)g_fb_alt)(mgr, 0, x + k * dx + dz, z + k * dz + dx, &vh[k][1]);
        }
        __try {
            *(DWORD *)((BYTE *)g + 0x2c) = 0x23;
            for (k = 0; k < n; k++) {
                BYTE *a = rows[(int)cells[3 * k] >> 8] + ((int)cells[3 * k + 1] >> 8);
                if ((*a & 0x0f) == 1) continue;
                at[nm] = a; ob[nm++] = *a;
                *a = (BYTE)((*a & 0xf0) | 1);
            }
            r = ((PFN_FbCommit)(g_fbpm_m + 0x14a23))(mgr, 0, layer, 0, sub ? 6 : 5, 0, box, cells, (DWORD)n, 0);
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge pipemove: slope commit faulted"); }
        for (k = nm - 1; k >= 0; k--) *at[k] = ob[k];
        *(DWORD *)((BYTE *)g + 0x2c) = code;
        for (k = 0; k <= n; k++) {           /* a vertex the commit moved goes back */
            BYTE a = 0, b = 0;
            ((PFN_FbAlt)g_fb_alt)(mgr, 0, x + k * dx, z + k * dz, &a);
            ((PFN_FbAlt)g_fb_alt)(mgr, 0, x + k * dx + dz, z + k * dz + dx, &b);
            if (a != vh[k][0]) { ((PFN_FbSetAltU)g_fb_setalt)(mgr, 0, x + k * dx, z + k * dz, vh[k][0]); vback++; }
            if (b != vh[k][1]) { ((PFN_FbSetAltU)g_fb_setalt)(mgr, 0, x + k * dx + dz, z + k * dz + dx, vh[k][1]); vback++; }
        }
        for (k = 0; k < no; k++) {
            int cx = ox[k], cz = oz[k];
            DWORD id = 0;
            if (!fbpm_piece(mgr, sub, cx, cz, &id)) {   /* the commit dropped it: the old piece goes back */
                BYTE f = 0;
                __try {
                    ((PFN_Fb1)VT(layer, 0x3c))(layer, 0, old[k]);
                    ((PFN_FbNote)VT(note, 0x3c))(note, 0, cx, cz, &f);
                } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge pipemove: (%d,%d) put back faulted", cx, cz); }
                back++;
                logf("forcebridge pipemove: (%d,%d) the slope commit left no piece there: the old piece is back%s", cx, cz,
                     fbpm_piece(mgr, sub, cx, cz, NULL) ? "" : " (NOT)");
            } else if (g_fb_trace) logf("forcebridge pipemove: (%d,%d) %s -> %lu (slope commit)", cx, cz, sub ? "subway" : "pipe", id);
            ((PFN_FbRel)VT(old[k], 8))(old[k], 0);
        }
        nrun++;
        logf("forcebridge pipemove: %s commit over (%d,%d)..(%d,%d), %d cell(s): %d", sub ? "subway" : "pipe", x, z,
             x + (n - 1) * dx, z + (n - 1) * dz, n, (int)r);
    }
    if (vback) logf("### forcebridge pipemove: the slope commits moved %d vertex(es): put back", vback);
    if (nrun || back) logf("forcebridge pipemove: slope pieces: %d run(s), %d piece(s) put back", nrun, back);
}

/* fb_forced, after the stock builder: built = the bridge stands. The recorded pieces stay; the ones whose cell's ground
   changed are re-seated and charged. Not built: fb_forced_core put the ground back, nothing changed. */
static void fbpm_end(BYTE *mgr, int built, int snap) {
    int i, pp = 0, ps = 0, np = 0, ns = 0, seated = 0, failed = 0, same = 0;
    BYTE moved[FBPM_MAX];
    InterlockedExchange(&g_fbpm_rec, 0);
    if (!g_fbpm_n) return;
    if (!built) {
        logf("forcebridge pipemove: no bridge built: the %d pipe / subway cell(s) the earthworks met are as they were",
             g_fbpm_n);
        g_fbpm_n = 0;
        return;
    }
    for (i = 0; i < g_fbpm_n; i++) {
        int r;
        moved[i] = 0;
        if (!fbpm_moved(mgr, g_fbpm_c[i].x, g_fbpm_c[i].z, snap)) { same++; continue; }
        moved[i] = 1;
        if (g_fbpm_c[i].sub) ns++; else np++;
        r = fbpm_reseat(mgr, i);
        if (r > 0) seated++;
        else if (r < 0) { failed++; logf("### forcebridge pipemove: (%d,%d) %s %lu not re-seated", g_fbpm_c[i].x,
                                         g_fbpm_c[i].z, g_fbpm_c[i].sub ? "subway" : "pipe", g_fbpm_c[i].id); }
    }
    if (failed) InterlockedIncrement(&g_fbpm_n_fail);
    if (g_fbpm_slope && np + ns) fbpm_slopes(mgr, moved);   /* FBPIPESLOPE: the stock slope pieces where they fit */
    fbpm_prices(mgr, &pp, &ps, NULL);
    g_fbpm_price = np * pp + ns * ps;
    if (g_fbpm_price) {
        void *bud = *(void **)(mgr + 0x38);
        __try { ((PFN_FbWithdraw)VT(bud, 0x14))(bud, 0, g_fbpm_price); }
        __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge pipemove: WithdrawFunds faulted"); }
    }
    if (np + ns) { InterlockedIncrement(&g_fbpm_n_moves); InterlockedExchangeAdd(&g_fbpm_n_cells, np + ns); }
    logf("forcebridge pipemove: bridge built over %d pipe + %d subway cell(s) whose ground moved ($%d; %d re-seated at the "
         "new height, %d failed), %d more met with the ground unchanged", np, ns, g_fbpm_price, seated, failed, same);
    g_fbpm_n = 0;
}

/* 0 = the earthworks can be done, else FB_R_PIPES / FB_R_BESIDE with the vertex in *vx, *vz. FBPIPEMOVE: a vertex
   stopped only by movable pipe / subway pieces is noted in the plan (g_fbpm_*) instead, and the check goes on. */
static int fb_approach_check(BYTE *mgr, DWORD net, int lo, int hi, int *vx, int *vz) {
    int side, line, j;
    int s5 = g_fb_surf + 5 > 255 ? 255 : g_fb_surf + 5, s3 = g_fb_surf + 3 > 255 ? 255 : g_fb_surf + 3;
    g_fbpm_n = g_fbpm_over = 0;
    if (!g_fb_pipes_on) return 0;
    for (side = 0; side < 2; side++) for (line = 0; line < 2; line++) {
        int kend = side ? hi : lo + 1, dir = side ? -1 : 1;   /* end vertex, then toward the span */
        int ks[3], hs[3];
        BYTE e = 0, v = 0;
#define FB_VXZ(K, X, Z) { X = g_fb_axis ? g_fb_fixed + line : (K); Z = g_fb_axis ? (K) : g_fb_fixed + line; }
        { int x, z; FB_VXZ(kend, x, z) if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &e)) continue; }
        ks[0] = kend + dir; ks[1] = kend + 2 * dir; ks[2] = kend + 3 * dir;      /* graded, deck + 5, deck + 3 */
        hs[1] = s5; hs[2] = s3;
        {   /* the grade keeps the vertex when it is within 2 of both the end and deck + 5 */
            int x, z, wlo = (e > s5 ? e : s5) - 2, whi = (e < s5 ? e : s5) + 2;
            FB_VXZ(ks[0], x, z)
            if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v)) continue;
            if (wlo > whi) wlo = whi = (e + s5) / 2;                   /* more than 4 apart: some move anyway */
            hs[0] = (v >= wlo && v <= whi) ? -1 : (v < wlo ? wlo : whi);
            if (hs[0] > 255) hs[0] = 255;
        }
        for (j = 0; j < 3; j++) {
            int x, z, cx, cz, pipes = 0;
            if (hs[j] < 0) continue;
            FB_VXZ(ks[j], x, z)
            if (((PFN_FbVal)g_fb_val)(mgr, 0, x, z, (DWORD)hs[j], net)) continue;
            for (cx = x - 1; cx <= x; cx++) for (cz = z - 1; cz <= z; cz++)
                pipes |= fb_layer_hit(mgr, 0x40, cx, cz) | fb_layer_hit(mgr, 0x44, cx, cz);
            if (pipes && g_fbpm_on && fbpm_movable(mgr, net, x, z)) {   /* FBPIPEMOVE: noted, priced in fb_prepare */
                if (g_fb_trace) logf("forcebridge trace: vertex (%d,%d) -> %d needs pipes / subway moved", x, z, hs[j]);
                fbpm_note(mgr, x, z);
                continue;
            }
            *vx = x; *vz = z;
            return pipes ? FB_R_PIPES : FB_R_BESIDE;
        }
#undef FB_VXZ
    }
    return 0;
}

/* FBPIPES for one planned row (sc3netmod_forcerows.c, the bridge pass before row 1): the row's axis / fixed line are
   in g_fb_axis / g_fb_fixed, its drag is lo..hi, surf its deck surface. 0 = passes, else it refused (dialog shown). */
static int fb_pipes_row(BYTE *mgr, DWORD net, int lo, int hi, BYTE surf, int row, int nrows) {
    BYTE s_surf = g_fb_surf;
    int vx = 0, vz = 0, r;
    g_fb_surf = surf;
    r = fb_approach_check(mgr, net, lo, hi, &vx, &vz);
    g_fb_surf = s_surf;
    if (!r) return 0;
    InterlockedIncrement(&g_fb_n_pipes);
    logf("forcerows: bridge row %d of %d refused before row 1: nothing built", row, nrows);
    fb_refuse(mgr, r, r == FB_R_PIPES ? "approach vertex (%d,%d) must move and a pipe or subway lies on one of its 4 "
              "cells (validate 0x1000986f)" : "approach vertex (%d,%d) must move and an occupant on one of its 4 cells "
              "stops it (validate 0x1000986f)", vx, vz);
    return r;
}

/* ---------------------------------------------------------------- FBWATER: forced bridges across water (stream lowbank)
 * Owner report (release 2026-12-08, known issue 4): with Force bridge on, a drag across water where the stock game offers
 * no bridge did not cross (a road stopped at the bank, the road panel refused an avenue). Measured (verify/lowbank):
 *  1. The stock drag compute (road / rail path vtable 0x1002c3e8 +0xc = FUN_1000488d) marks every cell of the drag 0x23
 *     (valid) or 0x24 (red) before any build; FUN_10014a23 builds only the 0x23 cells, so the bridge builder (manager
 *     vt+0x144, which FORCEBRIDGE wraps) never sees a span the compute refused. On a drag that crosses water the compute
 *     refuses (a) when the drag holds fewer than 4 land cells before or after the water, (b) when a sloped cell's fall
 *     line does not run along the drag (the slope test sets the step direction, 0x100050b1..0x100052d8, the shore cells
 *     one unit above the water are sloped), (c) a second water run. FORCEBRIDGE's land path ran only because the compute
 *     accepts flat land.
 *  2. fb_prepare's ridge test compared the ground under the span with the ENDS: a bank one unit above the water (ends 81,
 *     water 80, the land beside the water 82) read as a ridge, and the deck rule (lower end - 2 = 79) put the deck
 *     below the water surface (80).
 * The block, with Force bridge on (mode 2), road and rail, not in a multiplayer session:
 *  a. FUN_1000488d is detoured at its entry (the 5-byte `mov eax, imm32` before its EH_prolog call; roadmenu's per-row
 *     calls reach it too). After the stock compute, a straight drag of at least FB_MINCELLS cells that crosses water,
 *     starts and ends on a dry cell, whose point vector is exactly that line, with no cell blocked by an occupant (the
 *     stock occupant rule of 0x10010731: the drag predicate path+0x40 vt+0xc, and no occupant on a water cell), and that
 *     the city can pay (cells x path+0x94 <= budget vt+0x10) has every cell painted 0x23. Apply then hands the whole
 *     line to FUN_10014a23 and FORCEBRIDGE plans it as a forced bridge (span = drag minus 4 cells each end).
 *  b. fb_deck_rule: deck surface = lower end - 2 (the land rule), raised to the water surface when the span holds water
 *     (FUN_1001a5b5 on a water vertex = the water surface, the stock deck rule), and the ground under the span may reach
 *     deck + 2 (the land rule's own clearance: lower end = deck + 2) before it counts as a ridge.
 * Off: SC3NETMOD_FBWATER=0 (both parts; the stock compute and the round 3 deck rule). */
typedef char (__fastcall *PFN_FbW)(void *t, void *edx, int x, int z);                       /* terrain vt+0x54 / +0xd0 */
typedef char (__fastcall *PFN_FbVP)(void *mgr, void *edx, int x, int z, DWORD h, DWORD net);    /* validate / place */
typedef void (__fastcall *PFN_FbSetAlt)(void *mgr, void *edx, int x, int z, DWORD h);          /* FUN_1001a581 ret 0xc */
static DWORD g_fb_setalt;
static BYTE *g_fb_m0w;
typedef char (__fastcall *PFN_FbWc)(void *mgr, void *edx, int *cell);                       /* FUN_10016d69 ret 4 */
static int g_fbw_on;

/* the water surface under the band (-1: no water cell in the band): the lowest vertex altitude of the band's water cells
   (FUN_1001a5b5 = terrain vt+0x48 reads the water surface on a submerged vertex), the stock walk's deck rule over its run */
static int fb_water_top(BYTE *mgr) {
    int i, k, top = 256;
    for (i = g_fb_lo; i <= g_fb_hi; i++) {
        int cell[3], x = g_fb_axis ? g_fb_fixed : i, z = g_fb_axis ? i : g_fb_fixed;
        cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
        if (!((PFN_FbWc)g_fb_water)(mgr, 0, cell)) continue;
        for (k = 0; k < 4; k++) {
            BYTE v = 0;
            if (((PFN_FbAlt)g_fb_alt)(mgr, 0, x + (k & 1), z + (k >> 1), &v) && (int)v < top) top = v;
        }
    }
    return top > 255 ? -1 : top;
}

/* deck surface for ends ea / eb (lowest vertex of each end's 4 approach cells); *ridge = the highest ground the span
   may hold. Land (round 1): lower end + SC3NETMOD_FBRAISE, ridge = the higher end. FBWATER: not below the water surface,
   ridge at least deck + 2. */
static int fb_deck_rule(BYTE *mgr, int ea, int eb, int *ridge) {
    int lowend = ea < eb ? ea : eb, hiend = ea > eb ? ea : eb, s = lowend + g_fb_raise, w;
    *ridge = hiend;
    if (g_fbw_on && (w = fb_water_top(mgr)) >= 0) {
        if (s < w) {
            logf("forcebridge: water under the span (surface %d): deck surface %d -> %d", w, s, w);
            s = w;
        }
        if (s + 2 > *ridge) *ridge = s + 2;
    }
    return s < 0 ? 0 : s > 250 ? 250 : s;
}

typedef char (__fastcall *PFN_FbCmp)(void *path, void *edx, LONG *st, LONG *en, void **out, LONG *bounds);
typedef char (__fastcall *PFN_FbHl2)(void *hl, void *edx, void *pt, DWORD code);           /* highlighter vt+0x2c */
typedef char (__fastcall *PFN_FbHlGet)(void *hl, void *edx, void *pt, DWORD *code);        /* highlighter vt+0x30 */
typedef char (__fastcall *PFN_FbHlRect)(void *hl, void *edx, void *rect);                  /* highlighter vt+0x58 */
typedef char (__fastcall *PFN_FbPred)(void *pred, void *edx, void *obj);                   /* drag predicate vt+0xc */
typedef LONGLONG (__fastcall *PFN_FbFunds)(void *bud, void *edx);                           /* budget vt+0x10 */
static BYTE *g_fbw_tramp, *g_fbw_m;
static volatile LONG g_fbw_n_lift, g_fbw_n_kept;
static LONG g_fbw_last[4] = { -1, -1, -1, -1 };

static int fbw_net(BYTE *path) {   /* the drag predicate's vtable (path+0x40): 1 road, 2 rail, 0 any other tool */
    BYTE *p = *(BYTE **)(path + 0x40);
    DWORD vt;
    if (!p || IsBadReadPtr(p, 4)) return 0;
    vt = *(DWORD *)p;
    return vt == (DWORD)g_fbw_m + 0x2c590 ? 1 : vt == (DWORD)g_fbw_m + 0x2c57c ? 2 : 0;
}

static void fbw_say(LONG x0, LONG z0, LONG x1, LONG z1, const char *what, int a, int b) {
    if (g_fbw_last[0] == x0 && g_fbw_last[1] == z0 && g_fbw_last[2] == x1 && g_fbw_last[3] == z1) return;  /* hover spam */
    g_fbw_last[0] = x0; g_fbw_last[1] = z0; g_fbw_last[2] = x1; g_fbw_last[3] = z1;
    logf("forcebridge water: drag (%ld,%ld)..(%ld,%ld): %s (%d, %d)", x0, z0, x1, z1, what, a, b);
}

/* WPREVIEW (stream wpreview 2026-12-09): the FBWATER test split from its compute detour, so the road preview can ask it
   why a row stays red (export sc3_force_bridge_water_why, read-only). The detour's decision is unchanged: the same
   tests in the same order. Codes (FBW_*); cx / cz = the cell the reason names (-1 = none). */
#define FBW_NONE     0   /* nothing to lift: every cell valid already, or the line does not cross water */
#define FBW_LIFT     1   /* the detour lifts it in mode 2 (all conditions hold) */
#define FBW_NOTNET   2   /* not a road / rail path */
#define FBW_BENT     3   /* start and end do not share a row / column, or the point vector is not that line */
#define FBW_SHORT    4   /* fewer than FB_MINCELLS cells */
#define FBW_OFFMAP   5
#define FBW_ENDWATER 6   /* the first or last cell is water */
#define FBW_OCCUPANT 7   /* an occupant the drag predicate refuses, or any occupant on a water cell */
#define FBW_FUNDS    8   /* cells x path+0x94 > budget */
#define FBW_FAULT    9
static int fbw_check(BYTE *path, LONG *st, LONG *en, int say, LONG *cx, LONG *cz) {
    LONG x0, z0, x1, z1;
    int i, n, L, dx, dz, red = 0, water = 0, wline = 0;
    *cx = *cz = -1;
    __try {
        BYTE *b, *e, *hl, *terr, *lay, *pred;
        if (!fbw_net(path)) return FBW_NOTNET;
        x0 = st[0] >> 8; z0 = st[1] >> 8; x1 = en[0] >> 8; z1 = en[1] >> 8;
        b = *(BYTE **)(path + 8); e = *(BYTE **)(path + 0xc);
        hl = *(BYTE **)(path + 0x50); terr = *(BYTE **)(path + 0x54); lay = *(BYTE **)(path + 0x3c); pred = *(BYTE **)(path + 0x40);
        if (!b || !hl || !terr || !lay || !pred) return FBW_NOTNET;
        n = (int)((e - b) / 12);
        /* a red cell and a water cell in the vector: without both the detour keeps the stock answer (it tests both
           after its loop; tested first here so a dry or valid drag gives no reason and no log line) */
        for (i = 0; i < n; i++) {
            LONG *p = (LONG *)(b + 12 * i);
            DWORD k = 0;
            int x = (int)(p[0] >> 8), z = (int)(p[1] >> 8);
            if (((PFN_FbW)VT(terr, 0xd0))(terr, 0, x, z) && ((PFN_FbW)VT(terr, 0x54))(terr, 0, x, z)) wline++;
            ((PFN_FbHlGet)VT(hl, 0x30))(hl, 0, p, &k);
            if ((k & 0xff) != 0x23) red++;
        }
        if (!wline || !red) return FBW_NONE;
        red = 0;
        if (x0 != x1 && z0 != z1) return FBW_BENT;
        L = (int)(labs(x1 - x0) + labs(z1 - z0)) + 1;
        if (L < FB_MINCELLS) return FBW_SHORT;
        dx = x1 > x0 ? 1 : x1 < x0 ? -1 : 0; dz = z1 > z0 ? 1 : z1 < z0 ? -1 : 0;
        for (i = 0; i < n; i++) {
            LONG *p = (LONG *)(b + 12 * i);
            DWORD k = 0;
            int x = (int)(p[0] >> 8), z = (int)(p[1] >> 8), w, cell[3];
            void *o = NULL;
            if (n != L || x != x0 + dx * i || z != z0 + dz * i) {
                if (say) fbw_say(x0, z0, x1, z1, "path is not the straight line, stock", n, L);
                return FBW_BENT;
            }
            if (!((PFN_FbW)VT(terr, 0xd0))(terr, 0, x, z)) { *cx = x; *cz = z; return FBW_OFFMAP; }
            ((PFN_FbHlGet)VT(hl, 0x30))(hl, 0, p, &k);
            if ((k & 0xff) != 0x23) red++;
            w = ((PFN_FbW)VT(terr, 0x54))(terr, 0, x, z) != 0;
            water += w;
            if (w && (i == 0 || i == n - 1)) {
                if (say && red) fbw_say(x0, z0, x1, z1, "an end cell is water, stock", x, z);
                *cx = x; *cz = z; return FBW_ENDWATER;
            }
            cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
            if (((PFN_FbGet)VT(lay, 0x78))(lay, 0, cell, &o) && o) {      /* the stock occupant rule of 0x10010731 */
                char ok = !w && ((PFN_FbPred)VT(pred, 0xc))(pred, 0, o);
                ((PFN_FbRel)VT(o, 8))(o, 0);
                if (!ok) {
                    if (say && red) fbw_say(x0, z0, x1, z1, "an occupant blocks a cell, stock", x, z);
                    *cx = x; *cz = z; return FBW_OCCUPANT;
                }
            }
        }
        if (!red || !water) return FBW_NONE;
        {   LONGLONG funds = ((PFN_FbFunds)VT(*(BYTE **)(path + 0x58), 0x10))(*(BYTE **)(path + 0x58), 0);
            if ((LONGLONG)n * *(LONG *)(path + 0x94) > funds) {
                if (say) fbw_say(x0, z0, x1, z1, "funds short, stock", n, *(LONG *)(path + 0x94));
                return FBW_FUNDS;
            } }
        return FBW_LIFT;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge water: check fault 0x%08lX", GetExceptionCode()); }
    return FBW_FAULT;
}

static char __stdcall fbw_compute(BYTE *path, LONG *st, LONG *en, void **out, LONG *bounds) {
    char r = ((PFN_FbCmp)g_fbw_tramp)(path, 0, st, en, out, bounds);
    LONG x0, z0, x1, z1, cx, cz;
    int i, n, red = 0, water = 0;
    if (!g_fbw_on || sc3_force_span_get() != 2 || !st || !en || fb_mp_drag_off()) return r;
    if (fbw_check(path, st, en, 1, &cx, &cz) != FBW_LIFT) return r;
    __try {
        BYTE *b = *(BYTE **)(path + 8), *e = *(BYTE **)(path + 0xc), *hl = *(BYTE **)(path + 0x50), *terr = *(BYTE **)(path + 0x54);
        x0 = st[0] >> 8; z0 = st[1] >> 8; x1 = en[0] >> 8; z1 = en[1] >> 8;
        n = (int)((e - b) / 12);
        for (i = 0; i < n; i++) {   /* the log line's counts, as before the split */
            LONG *p = (LONG *)(b + 12 * i);
            DWORD k = 0;
            ((PFN_FbHlGet)VT(hl, 0x30))(hl, 0, p, &k);
            if ((k & 0xff) != 0x23) red++;
            water += ((PFN_FbW)VT(terr, 0x54))(terr, 0, (int)(p[0] >> 8), (int)(p[1] >> 8)) != 0;
        }
        for (i = 0; i < n; i++) ((PFN_FbHl2)VT(hl, 0x2c))(hl, 0, b + 12 * i, 0x23);
        {   LONG rr[6];
            rr[0] = (x0 < x1 ? x0 : x1) << 8; rr[1] = (z0 < z1 ? z0 : z1) << 8; rr[2] = 0;
            rr[3] = ((x0 > x1 ? x0 : x1) + 1) << 8; rr[4] = ((z0 > z1 ? z0 : z1) + 1) << 8; rr[5] = 0;
            ((PFN_FbHlRect)VT(hl, 0x58))(hl, 0, rr); }
        InterlockedIncrement(&g_fbw_n_lift);
        fbw_say(x0, z0, x1, z1, "stock compute refused cells across water: all cells valid, the forced bridge plans it (red, water)", red, water);
        r = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge water: compute fault 0x%08lX", GetExceptionCode()); }
    return r;
}

/* WPREVIEW: what the detour decides (or would decide in mode 2) for the path's current point vector, right after a
   compute from st to en. -1: FBWATER off or not detoured, -2: a multiplayer session (Force bridge greyed, the detour
   stays out). Read-only: paints nothing, logs nothing. Game thread (inside the road tool's compute). */
__declspec(dllexport) int __cdecl sc3_force_bridge_water_why(void *path, const LONG *st, const LONG *en, LONG *cx, LONG *cz) {
    LONG dx, dz;
    if (!cx) cx = &dx;
    if (!cz) cz = &dz;
    *cx = *cz = -1;
    if (!g_fbw_on || !g_fbw_tramp || !path || !st || !en) return -1;
    if (fb_mp_drag_off()) return -2;
    return fbw_check((BYTE *)path, (LONG *)st, (LONG *)en, 0, cx, cz);
}

static __declspec(naked) void fbw_thunk(void) {
    __asm {
        push dword ptr [esp + 0x10]     ; bounds
        push dword ptr [esp + 0x10]     ; out
        push dword ptr [esp + 0x10]     ; end
        push dword ptr [esp + 0x10]     ; start
        push ecx                        ; path
        call fbw_compute
        ret 0x10
    }
}

static void fbw_install(BYTE *m) {
    BYTE *at = m + 0x488d, *t;
    DWORD rel;
    if (env_off("SC3NETMOD_FBWATER")) { logf("forcebridge water: off (SC3NETMOD_FBWATER=0)"); return; }
    g_fbw_on = 1;                                         /* the deck rule (part b) even if the detour does not go in */
    g_fbw_m = m;
    g_fb_m0w = m;
    if (IsBadReadPtr(at, 10) || at[0] != 0xB8 || at[5] != 0xE8) {
        logf("### forcebridge water: FUN_1000488d entry is not mov eax / call EH_prolog: compute not detoured");
        return;
    }
    rel = *(DWORD *)(at + 6);
    if ((DWORD)(at + 10) + rel != (DWORD)m + 0x266d4) {
        logf("### forcebridge water: FUN_1000488d entry calls 0x%08lX, not EH_prolog: compute not detoured", (DWORD)(at + 10) + rel);
        return;
    }
    t = (BYTE *)VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return;
    memcpy(t, at, 5);                                     /* mov eax, imm32 (relocated in place) */
    t[5] = 0xE9; *(DWORD *)(t + 6) = (DWORD)(at + 5) - (DWORD)(t + 10);   /* jmp to the EH_prolog call */
    FlushInstructionCache(GetCurrentProcess(), t, 16);
    g_fbw_tramp = t;
    if (!write_rel(at, 0xE9, (void *)fbw_thunk, 5)) { g_fbw_tramp = NULL; logf("### forcebridge water: detour not written"); return; }
    logf("forcebridge water: on (drag compute FUN_1000488d detoured at its entry; deck rule clears the water)");
}

/* FBWATER part c, multi-row drags (sc3netmod_forcerows.c calls it once every row passed, before row 1). Measured
   (verify/lowbank, boulevard over a low bank): the approach road FUN_100077e7 of a later row graded a vertex on the line it
   shares with the row built before it, and that vertex's cells hold the earlier row's ramp, a Protected piece, so it
   refused (the occupant test with sc3_ntwrk_is_protected_piece [CONFIRMED @ 0x100077e7]) and only some rows were built.
   It moves a shared vertex when the row's two vertex lines differ at the approach ends. So before row 1 the end vertices
   (drag positions lo, lo+1, lo+2 and hi-1, hi, hi+1) of every line of the rows are set to one height per position: the
   height most of those lines already have (fewest points moved; a tie takes the higher), through the stock vertex calls
   validate 0x1000986f / place 0x10009613. A vertex validate refuses ends the batch: the moved vertices go back and the
   drag is refused with the FBPIPES reason. Returns 0 = done (or nothing to do), else the reason (refused, dialog shown). */
static int fb_level_batch(BYTE *mgr, DWORD net, int axis, int lo, int hi, int l0, int l1) {
    static const int dp[6] = { 0, 1, 2, -2, -1, 0 };
    int moved_x[64], moved_z[64], nm = 0, k, line, n0 = 0;
    BYTE moved_h[64];
    if (!g_fbw_on || l1 - l0 + 1 > 8 || l1 < l0 + 2) return 0;
    for (k = 0; k < 6; k++) {
        int p = k < 3 ? lo + dp[k] : hi + 1 + dp[k], cnt[256], best = -1, i;
        BYTE hv[8];
        memset(cnt, 0, sizeof(cnt));
        for (line = l0; line <= l1; line++) {
            BYTE v = 0;
            int x = axis ? line : p, z = axis ? p : line;
            if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v)) return 0;
            hv[line - l0] = v; cnt[v]++;
        }
        for (i = 255; i >= 0; i--) if (cnt[i] && (best < 0 || cnt[i] > cnt[best])) best = i;
        for (line = l0; line <= l1; line++) {
            int x = axis ? line : p, z = axis ? p : line;
            if (hv[line - l0] == best) continue;
            n0++;
            if (nm >= 64 || !((PFN_FbVal)g_fb_val)(mgr, 0, x, z, (DWORD)best, net)) {
                int pipes = 0, cx, cz, j;
                for (cx = x - 1; cx <= x; cx++) for (cz = z - 1; cz <= z; cz++)
                    pipes |= fb_layer_hit(mgr, 0x40, cx, cz) | fb_layer_hit(mgr, 0x44, cx, cz);
                for (j = nm - 1; j >= 0; j--) ((PFN_FbSetAlt)g_fb_setalt)(mgr, 0, moved_x[j], moved_z[j], moved_h[j]);
                logf("forcebridge water: rows' approach ends not levelled: vertex (%d,%d) %u -> %d refused, %d put back", x, z,
                     hv[line - l0], best, nm);
                InterlockedIncrement(&g_fb_n_pipes);
                fb_refuse(mgr, pipes ? FB_R_PIPES : FB_R_BESIDE, pipes ? "rows' approach vertex (%d,%d) must move and a pipe "
                          "or subway lies on one of its 4 cells" : "rows' approach vertex (%d,%d) must move and an occupant on "
                          "one of its 4 cells stops it", x, z);
                return pipes ? FB_R_PIPES : FB_R_BESIDE;
            }
            moved_x[nm] = x; moved_z[nm] = z; moved_h[nm] = hv[line - l0]; nm++;
            ((PFN_FbVP)((DWORD)g_fb_m0w + 0x9613))(mgr, 0, x, z, (DWORD)best, net);
        }
    }
    if (n0) logf("forcebridge water: rows' approach ends levelled before row 1: %d vertex(es) on lines %d..%d", n0, l0, l1);
    return 0;
}

/* 0 = stock, 1 = refused (return 1 to FUN_10014a23: nothing built), 2 = forced (run the stock builder) */
static int __stdcall fb_prepare(BYTE *mgr, int **path, int net) {
    int *head, *n, cnt = 0, x0 = 0, z0 = 0, xmin = 1 << 30, xmax = -(1 << 30), zmin = 1 << 30, zmax = -(1 << 30);
    int sx = 1, sz = 1, i, lo, hi;
    InterlockedExchange(&g_fb_on, 0);
    g_fb_nunder = 0;
    if (sc3_force_span_get() != 2 || (net != 1 && net != 2) || !path) return 0;
    if (force_span_mp_off()) {
        /* a session: only sc3mp's apply reaches here with the RECORDED mode (MPFORCE, sc3netmod_forcespan.c); anything
           else in a session builds stock, as before */
        static int said;
        if (!said) { logf("forcebridge: multiplayer session: forced mode ignored, drags build stock"); said = 1; }
        return 0;
    }
    __try {
        head = *path;
        for (n = (int *)*head; n != head && cnt < 4096; n = (int *)*n, cnt++) {
            int x = n[2] >> 8, z = n[3] >> 8;
            if (!cnt) { x0 = x; z0 = z; }
            if (x != x0) sx = 0;
            if (z != z0) sz = 0;
            if (x < xmin) xmin = x; if (x > xmax) xmax = x;
            if (z < zmin) zmin = z; if (z > zmax) zmax = z;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge: path walk faulted"); return 0; }
    if (!(sx ^ sz) || cnt < FB_MINCELLS) {
        InterlockedIncrement(&g_fb_n_stock);
        logf("forcebridge: drag of %d cell(s) is %s: stock path", cnt,
             !(sx ^ sz) ? "not one straight row" : "shorter than 9 cells");
        return 0;
    }
    if (sz) { g_fb_axis = 0; g_fb_fixed = z0; lo = xmin; hi = xmax; }
    else    { g_fb_axis = 1; g_fb_fixed = x0; lo = zmin; hi = zmax; }
    if (hi - lo + 1 != cnt) {
        InterlockedIncrement(&g_fb_n_stock);
        logf("forcebridge: drag of %d cell(s) spans %d: not contiguous, stock path", cnt, hi - lo + 1);
        return 0;
    }
    g_fb_lo = lo + FB_APPROACH;
    g_fb_hi = hi - FB_APPROACH;
    /* refusal: a surface occupant on a band cell (the stock walk would fall back to a plain road over it) */
    for (i = g_fb_lo; i <= g_fb_hi; i++) {
        int cell[3], x = g_fb_axis ? g_fb_fixed : i, z = g_fb_axis ? i : g_fb_fixed;
        cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
        if (fb_blocked(*(void **)(mgr + 0x3c), cell) && !fbx_keep(mgr, x, z, net))
            return fb_refuse_row(mgr, FB_R_OCCUPIED, "cell (%d,%d) under the span holds a "
                                                                      "surface occupant (not major type 5)", x, z);
    }
    /* a multi-row drag (road tool panel: avenue / boulevard rows, sc3_force_bridge_batch): rows after the first one on
       the same axis and span, on a line next to the first, reuse its deck surface. Measured (roadmenu, 2026-12-06): row
       1's approach terraform raises the vertex line row 2 shares, so row 2's own height test saw a ridge. */
    if (g_fb_batch && g_fb_plan.on && g_fb_plan.axis == g_fb_axis && g_fb_plan.lo == g_fb_lo && g_fb_plan.hi == g_fb_hi
        && g_fb_fixed >= g_fb_plan.fixed - 3 && g_fb_fixed <= g_fb_plan.fixed + 3) {
        if (g_fb_plan.refused) { logf("forcebridge: row %s %d skipped (the batch's first row was refused)",
                                      g_fb_axis ? "x =" : "z =", g_fb_fixed); return 1; }
        g_fb_surf = g_fb_plan.surf;
        logf("forcebridge: batch row, deck surface %d from the first row (%s %d)", g_fb_surf, g_fb_axis ? "x =" : "z =",
             g_fb_plan.fixed);
    } else {
        /* heights: the two vertices across the road at every cell, ends = the four approach cells inside the drag */
        int ea = fb_vmin(mgr, lo, lo + FB_APPROACH - 1), eb = fb_vmin(mgr, hi - FB_APPROACH + 1, hi);
        int bmax = fb_vmax(mgr, g_fb_lo, g_fb_hi + 1), s, ridge;
        if (g_fb_batch) {
            g_fb_plan.on = 1; g_fb_plan.refused = 1; g_fb_plan.axis = g_fb_axis; g_fb_plan.fixed = g_fb_fixed;
            g_fb_plan.lo = g_fb_lo; g_fb_plan.hi = g_fb_hi;
        }
        if (ea < 0 || eb < 0 || bmax < 0) return fb_refuse(mgr, FB_R_EDGE, "a cell of the drag is outside the map", 0, 0);
        s = fb_deck_rule(mgr, ea, eb, &ridge);       /* FBWATER (stream lowbank): the deck clears the water */
        if (bmax > ridge)
            return fb_refuse(mgr, FB_R_RIDGE, "the ground under the span (%d) is higher than both ends (%d): a ridge, not a "
                                  "valley (Force tunnel)", bmax, ridge);
        g_fb_surf = (BYTE)s;
        if (g_fb_batch) { g_fb_plan.refused = 0; g_fb_plan.surf = g_fb_surf; }
        logf("forcebridge: ends %d / %d, span ground max %d -> deck surface %d (lower end %+d)", ea, eb, bmax,
             g_fb_surf, g_fb_raise);
    }
    {   /* FBPIPES (round 3): the stock builder's approach earthworks, asked of validate before anything moves */
        int vx = 0, vz = 0, r = fb_approach_check(mgr, (DWORD)net, lo, hi, &vx, &vz);
        if (r) {
            InterlockedIncrement(&g_fb_n_pipes);
            return fb_refuse_row(mgr, r, r == FB_R_PIPES ? "approach vertex (%d,%d) must move and a pipe or subway lies on "
                                 "one of its 4 cells (validate 0x1000986f)" : "approach vertex (%d,%d) must move and an "
                                 "occupant on one of its 4 cells stops it (validate 0x1000986f)", vx, vz);
        }
        if (g_fbpm_on && (r = fbpm_precheck(mgr)) != 0) {   /* FBPIPEMOVE (stream eu1024): the price of the move */
            InterlockedIncrement(&g_fb_n_pipes);
            return fb_refuse_row(mgr, r, r == FB_R_PIPEFUNDS ? "not enough money to move the pipes / subway under the "
                                 "approaches (%d, %d)" : "too many pipe / subway cells under the approaches (%d, %d)", 0, 0);
        }
    }
    InterlockedIncrement(&g_fb_n_forced);
    logf("forcebridge: net %d drag (%d..%d) %s %d, span %d..%d (%d cells), deck surface %d: stock builder runs",
         net, lo, hi, g_fb_axis ? "x =" : "z =", g_fb_fixed, g_fb_lo, g_fb_hi, g_fb_hi - g_fb_lo + 1, g_fb_surf);
    InterlockedExchange(&g_fb_on, 1);
    return 2;
}

/* A forced run of the stock builder. FUN_1000122a returns 1 when it handled the drag without building a bridge (the
   question declined, or a refusal 0x285 after a validate / place / approach failure: the stock builder leaves what it
   already terraformed, measured on Europolis 1024) and 0 when the bridge was built (FUN_10014a23 then builds the rest
   of the drag). On 1 every vertex of the drag's box (+1 around) goes back to its height before the run, through the
   game's own setter (FUN_1001a581 -> DirtBag vt+0x84), so a forced refusal leaves the ground as it was. */
typedef char (__fastcall *PFN_FbBuild)(void *mgr, void *edx, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6);
#define FB_SNAPMAX 4096
static BYTE g_fb_snap[FB_SNAPMAX];
static volatile LONG g_fb_n_restored;

static char fb_forced_core(BYTE *mgr, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6);
static char __stdcall fb_forced(BYTE *mgr, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    int snap = g_fbpm_on ? fbpm_begin(mgr) : 0;   /* FBPIPEMOVE: pipes / subway the earthworks meet are recorded */
    char r = fb_forced_core(mgr, a1, a2, a3, a4, a5, a6);
    if (g_fbpm_on) fbpm_end(mgr, r == 0, snap);     /* built (0): the cells whose ground moved get their pieces again */
    return r;
}
static char fb_forced_core(BYTE *mgr, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    int x0 = (g_fb_axis ? g_fb_fixed : g_fb_lo - FB_APPROACH) - 1, x1 = (g_fb_axis ? g_fb_fixed + 1 : g_fb_hi + FB_APPROACH + 1) + 1;
    int z0 = (g_fb_axis ? g_fb_lo - FB_APPROACH : g_fb_fixed) - 1, z1 = (g_fb_axis ? g_fb_hi + FB_APPROACH + 1 : g_fb_fixed + 1) + 1;
    int w = x1 - x0 + 1, n = w * (z1 - z0 + 1), x, z, k, changed = 0, snap = n <= FB_SNAPMAX;
    char r;
    if (snap)
        for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
            BYTE v = 0xff;
            if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v)) v = 0xff;
            g_fb_snap[(z - z0) * w + (x - x0)] = v;
        }
    for (k = 0; k < g_fb_nunder; k++) {          /* order b: what the stock layout puts on each kept cell */
        int c = (g_fb_axis ? g_fb_under[k].z : g_fb_under[k].x) - g_fb_lo, L = g_fb_hi - g_fb_lo + 1, kk;
        long piece = fbx_layout((DWORD *)a4, g_fb_axis, L, c);
        BYTE alt = 0;
        ((PFN_FbAlt)g_fb_alt)(mgr, 0, g_fb_under[k].x, g_fb_under[k].z, &alt);
        if (piece >= 0 && fb_col_net((DWORD)piece)) {
            InterlockedExchange(&g_fb_on, 0);
            return (char)fb_refuse(mgr, FB_R_COLUMN, "the column %d would stand on the network at cell %d of the span",
                                   (int)piece, c);
        }
        {   /* round 4: the look the record lays there (id and state) must have a crossing at this drop */
            long lv = fbx_layout2((DWORD *)a4, g_fb_axis, L, c);
            int pst = lv < 0 ? 0 : (int)(lv & 3), unet = g_fb_under[k].unet, drop = (int)alt - g_fb_surf, maxd = -1, t;
            kk = piece < 0 ? -1 : fbx_find((DWORD)piece);
            if (kk < 0 || !fbx_has_art(kk, pst, unet)) {
                InterlockedExchange(&g_fb_on, 0);
                return (char)fb_refuse(mgr, FB_R_ULOOK, "span cell %d: piece %d has no crossing for the network under it",
                                       c, (int)piece);
            }
            if (!fbx_cross_id(kk, pst, unet, drop)) {
                for (t = 0; t < 8; t++) if (fbx_cross_id(kk, pst, unet, t)) maxd = t;
                InterlockedExchange(&g_fb_on, 0);
                return (char)fb_refuse(mgr, drop > maxd ? FB_R_UHIGH : FB_R_ULOW, "span cell %d: the ground under it "
                                       "stands %d above the deck surface (no crossing art there)", c, drop);
            }
        }
        g_fb_under[k].k = kk;
    }
    r = ((PFN_FbBuild)g_fb_orig144)(mgr, 0, a1, a2, a3, a4, a5, a6);
    if (!r && g_fb_nunder) {
        for (k = 0; k < g_fb_nunder; k++) fbx_make(mgr, g_fb_under[k].x, g_fb_under[k].z, g_fb_under[k].k, g_fb_surf, g_fb_under[k].same);
        fbx_spb(mgr, (int)g_fbx[g_fb_under[0].k].net, x0, z0, x1, z1);
        if (g_sle_on) sle_run(mgr, x0, z0, x1, z1, "under");   /* round 5: slope ends beside the crossings */
    }
    if (r && snap) {
        for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
            BYTE v = 0, old = g_fb_snap[(z - z0) * w + (x - x0)];
            if (old == 0xff || !((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v) || v == old) continue;
            ((PFN_FbSetAlt)g_fb_setalt)(mgr, 0, x, z, old);
            changed++;
        }
        if (changed) {
            InterlockedIncrement(&g_fb_n_restored);
            logf("forcebridge: the stock builder refused after terraforming: %d vertices put back", changed);
        }
    }
    k = r;
    InterlockedExchange(&g_fb_on, 0);
    return (char)k;
}

static __declspec(naked) void fb_build_wrap(void) {
    __asm {
        push ecx                        ; [esp+0xc] = path, [esp+0x10] = netType
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push ecx
        call fb_prepare
        pop ecx
        cmp eax, 1
        je refused
        cmp eax, 2
        je forced
        jmp dword ptr [g_fb_orig144]
    refused:
        mov eax, 1
        ret 0x18
    forced:
        push dword ptr [esp + 0x18]     ; the six arguments again, a6 .. a1
        push dword ptr [esp + 0x18]
        push dword ptr [esp + 0x18]
        push dword ptr [esp + 0x18]
        push dword ptr [esp + 0x18]
        push dword ptr [esp + 0x18]
        push ecx
        call fb_forced
        ret 0x18
    }
}

static int __stdcall fb_water(int *cell) {
    InterlockedIncrement(&g_fb_n_water);
    return fb_in_band(cell[0] >> 8, cell[1] >> 8);
}

/* call 0x100012eb: FUN_10016d69 __thiscall(mgr, cell*) ret 4, al = water */
static __declspec(naked) void fb_water_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 4]
        call fb_water
        ret 4
    stock:
        jmp dword ptr [g_fb_water]
    }
}

static int __stdcall fb_alt_c(BYTE *mgr, int x, int z, BYTE *out) {
    if (fb_in_band(x, z)) { InterlockedIncrement(&g_fb_n_alt); *out = g_fb_surf; return 1; }
    return (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, out);
}

/* calls 0x10001368 / 0x100013b9: FUN_1001a5b5 __thiscall(mgr, x, z, BYTE *out) ret 0xc, al = in bounds */
static __declspec(naked) void fb_alt_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push ecx
        call fb_alt_c
        ret 0xc
    stock:
        jmp dword ptr [g_fb_alt]
    }
}

/* 0x10001302 `mov eax,[ecx]; call [eax+0x78]` (5 bytes) -> `call fb_occ_thunk`: the walk's occupant check on a span
   cell. Stack at entry as the original call had it: [ret][cell*][obj**], ecx = layer, ret 8, al = occupant found.
   On a band cell an occupant of major type 5 (trees) reads as none, as the stock road test FUN_10009c65 treats it. */
static char __stdcall fb_occ_c(void *layer, int *cell, void **out) {
    char hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, out);
    if (hit && *out && g_fb_on && fb_in_band(cell[0] >> 8, cell[1] >> 8)
        && (((PFN_FbMajor)VT(*out, 0x54))(*out, 0) == 5 || fbx_kept(cell[0] >> 8, cell[1] >> 8))) {
        ((PFN_FbRel)VT(*out, 8))(*out, 0);
        *out = NULL;
        return 0;
    }
    return hit;
}

static __declspec(naked) void fb_occ_thunk(void) {
    __asm {
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        push ecx
        call fb_occ_c
        ret 8
    }
}

/* calls 0x10001dbb / 0x10001df4: the span-lowering loop reads both vertices across the road, (x, z) and the one +1 on
   the other axis, and lowers each one above the deck surface down to it. On a forced bridge every vertex of a band
   cell reads as the deck surface, so the ground under the deck keeps its shape. */
static int fb_in_vband(int x, int z) {
    if (g_fb_axis == 0) return (z == g_fb_fixed || z == g_fb_fixed + 1) && x >= g_fb_lo && x <= g_fb_hi + 1;
    return (x == g_fb_fixed || x == g_fb_fixed + 1) && z >= g_fb_lo && z <= g_fb_hi + 1;
}

static int __stdcall fb_alt2_c(BYTE *mgr, int x, int z, BYTE *out) {
    if (fb_in_vband(x, z)) {
        BYTE a = 0;
        int r = (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &a);
        if (r && a > g_fb_surf) InterlockedIncrement(&g_fb_n_keep);
        *out = g_fb_surf;
        return r;
    }
    return (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, out);
}

static __declspec(naked) void fb_alt2_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push ecx
        call fb_alt2_c
        ret 0xc
    stock:
        jmp dword ptr [g_fb_alt]
    }
}

/* ---------------------------------------------------------------- trace (SC3NETMOD_FBTRACE=1, diagnosis only)
   While a forced drag runs, log every validate (0x1000986f) / place (0x10009613) call of FUN_1000122a and the approach
   road call manager vt+0x150 (FUN_100077e7), with arguments and result: which stock check refuses a forced bridge. */
typedef char (__fastcall *PFN_FbAppr)(void *mgr, void *edx, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7);
static DWORD g_fb_validate, g_fb_place, g_fb_orig150;
static BYTE *g_fb_m0;

static char __stdcall fb_tr_vp(void *mgr, int which, int x, int z, DWORD h, DWORD net) {
    char r = ((PFN_FbVP)(which ? g_fb_place : g_fb_validate))(mgr, 0, x, z, h, net);
    if (g_fb_on) {
        BYTE a = 0;
        ((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &a);
        logf("forcebridge trace: %s(%d,%d) h=%lu now %u -> %d", which ? "place" : "validate", x, z, h & 0xff, a, r);
    }
    return r;
}
static __declspec(naked) void fb_tr_validate(void) {
    __asm {
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push 0
        push ecx
        call fb_tr_vp
        ret 0x10
    }
}
static __declspec(naked) void fb_tr_place(void) {
    __asm {
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push 1
        push ecx
        call fb_tr_vp
        ret 0x10
    }
}
static char __stdcall fb_tr_appr_c(void *mgr, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7) {
    char r = ((PFN_FbAppr)g_fb_orig150)(mgr, 0, a1, a2, a3, a4, a5, a6, a7);
    if (g_fb_on && !r) {   /* stream lowbank: which part of FUN_100077e7 refused (its terrain call vt+0x104(a2, rect, a4) first,
                              then the occupants around every vertex terrain vt+0x144 marks in the rect) */
        __try {
            BYTE *t = *(BYTE **)((BYTE *)mgr + 0x30);
            int *rc = (int *)a3, x, z, k;
            char cp = ((char (__fastcall *)(void *, void *, DWORD, DWORD, DWORD))VT(t, 0x104))(t, 0, a2, a3, a4);
            logf("forcebridge trace: approach refused: rect (%d,%d)..(%d,%d), terrain vt+0x104 -> %d", rc[0] >> 8, rc[1] >> 8,
                 rc[3] >> 8, rc[4] >> 8, cp);
            for (x = rc[0] >> 8; x <= rc[3] >> 8; x++) for (z = rc[1] >> 8; z <= rc[4] >> 8; z++) {
                if (!((char (__fastcall *)(void *, void *, int, int))VT(t, 0x144))(t, 0, x, z)) continue;
                for (k = 0; k < 4; k++) {
                    int cx = x - (k & 1), cz = z - (k >> 1), off;
                    for (off = 0x3c; off <= 0x44; off += 4) {
                        void *lay = *(void **)((BYTE *)mgr + off), *o = NULL;
                        int cell[3];
                        cell[0] = cx << 8; cell[1] = cz << 8; cell[2] = 0;
                        if (((PFN_FbGet)VT(lay, 0x78))(lay, 0, cell, &o) && o) {
                            logf("forcebridge trace:   vertex (%d,%d) moves: cell (%d,%d) layer +0x%x id %lu major %d", x, z, cx, cz,
                                 off, ((PFN_FbId)((DWORD)g_fb_m0 + 0x1a93d))(o) & 0xffff, ((PFN_FbMajor)VT(o, 0x54))(o, 0));
                            ((PFN_FbRel)VT(o, 8))(o, 0);
                        }
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("forcebridge trace: approach detail faulted"); }
    }
    if (g_fb_on) logf("forcebridge trace: approach vt+0x150 net %lu -> %d", a1, r);
    return r;
}
static __declspec(naked) void fb_tr_appr(void) {
    __asm {
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push dword ptr [esp + 0x1c]
        push ecx
        call fb_tr_appr_c
        ret 0x1c
    }
}
static const DWORD g_fb_vsites[] = { 0x177b, 0x17a9, 0x17d7, 0x1809, 0x1831, 0x1859, 0x1877, 0x189b,
                                     0x196b, 0x198f, 0x19c1, 0x19eb, 0x1a13, 0x1a39, 0x1a5b, 0x1a83 };
static const DWORD g_fb_psites[] = { 0x1aa1, 0x1acf, 0x1b03, 0x1b35, 0x1b69, 0x1b95, 0x1bb7, 0x1bdf, 0x1de0, 0x1e19,
                                     0x1eec, 0x1f10, 0x1f36, 0x1f60, 0x1f94, 0x1fba, 0x1fdc, 0x2004 };
static void fb_trace_install(BYTE *m) {
    DWORD *s150 = (DWORD *)(m + 0x2c7bc + 0x150), v = (DWORD)fb_tr_appr;
    int i, nv = 0, np = 0;
    if (!env_on("SC3NETMOD_FBTRACE")) return;
    g_fb_validate = (DWORD)m + 0x986f;
    g_fb_m0 = m;
    g_fb_place = (DWORD)m + 0x9613;
    for (i = 0; i < (int)(sizeof(g_fb_vsites) / 4); i++) nv += retarget_call(m, g_fb_vsites[i], 0x986f, (void *)fb_tr_validate) != 0;
    for (i = 0; i < (int)(sizeof(g_fb_psites) / 4); i++) np += retarget_call(m, g_fb_psites[i], 0x9613, (void *)fb_tr_place) != 0;
    if (*s150 == (DWORD)m + 0x77e7) { g_fb_orig150 = *s150; write_code((BYTE *)s150, &v, 4); }
    g_fb_trace = 1;
    logf("forcebridge trace: ON, validate sites %d/16, place sites %d/18, vt+0x150 %s", nv, np, g_fb_orig150 ? "wrapped" : "NOT wrapped");
}

/* ---------------------------------------------------------------- F10 key: toggle mode 2 (temporary, until roadmenu) */
static LRESULT CALLBACK fb_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (force_span_dialog_msg(m)) return 0;           /* a refusal posted from inside a drag (forcespan.c) */
    if ((m == WM_SYSKEYDOWN || m == WM_SYSKEYUP || m == WM_KEYDOWN || m == WM_KEYUP) && wp == VK_F10) {
        if ((m == WM_SYSKEYDOWN || m == WM_KEYDOWN) && !(lp & 0x40000000)) {
            sc3_force_span_set(sc3_force_span_get() == 2 ? 0 : 2);
            logf("forcebridge: key F10 -> force span mode %d", sc3_force_span_get());
        }
        return 0;
    }
    return CallWindowProcA(g_fb_oldproc, h, m, wp, lp);
}

static BOOL CALLBACK fb_enum(HWND h, LPARAM p) {
    DWORD pid = 0;
    char cls[64];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || !GetClassNameA(h, cls, sizeof(cls))) return TRUE;
    if (GetWindow(h, GW_OWNER)) return TRUE;
    *(HWND *)p = h;
    return FALSE;
}

static DWORD WINAPI fb_key_thread(LPVOID p) {
    HWND h = NULL;
    int k;
    (void)p;
    for (k = 0; k < 1200 && !h; k++) { Sleep(500); EnumWindows(fb_enum, (LPARAM)&h); }
    if (!h) { logf("### forcebridge: no game window, F10 key not hooked"); return 0; }
    g_fb_hwnd = h;
    g_fb_oldproc = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)fb_wndproc);
    logf("forcebridge: window 0x%08lX subclassed for F10", (DWORD)h);
    return 0;
}

/* UNDER install (watcher, after bridge_patch: the variant table is loaded): wrap manager slot +0xf0, chaining on
   whatever it holds now (forcetunnel wraps it too and chains the same way) */
static void forcebridge_xinstall(BYTE *m) {
    DWORD *slot = (DWORD *)(m + 0x2c7bc + 0xf0), v = (DWORD)fbx_drag;
    if (!g_fb_armed || env_off("SC3NETMOD_FBUNDER")) { logf("forcebridge under: off"); return; }
    g_fbx_id = (DWORD)m + 0x1a93d;
    g_fb_m = m;
    g_fbx_stock = env_on("SC3NETMOD_FBX_STOCK");
    if (!g_fbx_stock && g_base[30100] != 69) {
        logf("forcebridge under: package bridge_underpass not installed (no variant 30100 of 69) - UNDER off");
        return;
    }
    g_fbx_orig_drag = *slot;
    if (!write_code((BYTE *)slot, &v, 4)) { logf("### forcebridge under: slot +0xf0 not written"); return; }
    {
        DWORD *s158 = (DWORD *)(m + 0x2c7bc + 0x158), w = (DWORD)fbx_blocked;
        g_fbx_split0 = (DWORD)m + 0x938b; g_fbx_split1 = (DWORD)m + 0x9613;
        g_fbx_orig158 = *s158;
        if (!write_code((BYTE *)s158, &w, 4)) logf("### forcebridge under: slot +0x158 not written");
    }
    g_fbx_on = 1;
    if (!env_off("SC3NETMOD_UBRAIL")) {   /* round 4: the Rail tool's path reaches a road deck */
        DWORD *sp = (DWORD *)(m + 0x2c57c + 0xc), w = (DWORD)ub_rail_pred;
        g_ub_cell0 = (DWORD)m + 0x10731; g_ub_cell1 = (DWORD)m + 0x107d1;
        g_ub_rpred_orig = *sp;
        if (!g_ub_rpred_orig || !write_code((BYTE *)sp, &w, 4)) { g_ub_rpred_orig = 0; logf("### forcebridge under: rail path predicate not wrapped"); }
        else logf("forcebridge under: rail path predicate (vtable 0x1002c57c +0xc, was 0x%08lX) wrapped", g_ub_rpred_orig);
    }
    {
        char v[16];
        if (GetEnvironmentVariableA("SC3NETMOD_UBADJ", v, sizeof(v))) g_fb_adj = atoi(v) < 0 ? 0 : atoi(v) > 6 ? 6 : atoi(v);
    }
    g_fbx_same_on = !env_off("SC3NETMOD_FBSAME") && g_base[30112] == 88 && g_base[30121] == 11273;
    logf("forcebridge under: road under a road deck %s", g_fbx_same_on ? "on (30112..30121)" :
         "off (SC3NETMOD_FBSAME=0 or bridge_underpass 0.2.0 not installed)");
    logf("forcebridge under: on (slots +0xf0 / +0x158 wrapped, +0xf0 was 0x%08lX)%s", g_fbx_orig_drag, g_fbx_stock ? ", TEST: stock 69" : "");
}

/* ---------------------------------------------------------------- the road tool panel (stream roadmenu) */
/* begin 1 before the first row of a multi-row drag (avenue / boulevard), 0 after the last: rows share one plan */
static void bp_batch(int begin);   /* BRIDGEPICK (sc3netmod_bridgepick.c): one bridge type for every row */
__declspec(dllexport) void __cdecl sc3_force_bridge_batch(int begin) {
    g_fb_plan.on = 0;
    if (!begin) InterlockedExchange(&g_avu_rows, 0);   /* AVUNDER: the Road panel's rows are over */
    bp_batch(begin);
    InterlockedExchange(&g_fb_batch, begin ? 1 : 0);
}


/* NULL = the "Force bridge" button is usable on this tool (net 1 road, 2 rail), else the reason, in the game's text
   language. Read by the road tool panel through GetProcAddress, as sc3_force_tunnel_blocked. */
__declspec(dllexport) const char *__cdecl sc3_force_bridge_blocked(int net) {
    if (!g_fb_armed)
        return SC3TR(fb_es(), "forcebridge.off", "Puente forzado no disponible: los archivos del juego no son los esperados",
                     "Force bridge is not available: the game files differ from the expected version");
    if (net != 1 && net != 2)
        return SC3TR(fb_es(), "forcebridge.net", "Puente forzado: solo carreteras y v\xed" "as de tren",
                     "Force bridge: roads and rail only");
    if (force_span_mp_unusable())
        return SC3TR(fb_es(), "forcebridge.mp", "El puente forzado no est\xe1 disponible en una partida multijugador",
                     "Force bridge is not available in a multiplayer session");
    return NULL;
}

/* ---------------------------------------------------------------- install */
static int fb_is_call(BYTE *m, DWORD rva, DWORD want) {
    BYTE *p = m + rva;
    return !IsBadReadPtr(p, 5) && p[0] == 0xE8 && (DWORD)(p + 5) + *(DWORD *)(p + 1) == (DWORD)m + want;
}

static void forcebridge_install(BYTE *m) {
    DWORD *slot = (DWORD *)(m + 0x2c7bc + 0x144), nv = (DWORD)fb_build_wrap, w, a1, a2;
    char v[16];
    if (env_off("SC3NETMOD_FORCEBRIDGE")) { logf("forcebridge: off (SC3NETMOD_FORCEBRIDGE=0)"); return; }
    if (GetEnvironmentVariableA("SC3NETMOD_FBRAISE", v, sizeof(v))) g_fb_raise = atoi(v);
    if (!force_span_dialog_install(m)) logf("### forcebridge: 0x100060dc is not the shipped call: refusals show the stock text");
    if (IsBadReadPtr(slot, 4) || *slot != (DWORD)m + 0x122a) {
        logf("### forcebridge: manager vtable +0x144 != FUN_1000122a - FORCEBRIDGE OFF");
        return;
    }
    g_fb_alt = (DWORD)m + 0x1a5b5;
    g_fb_setalt = (DWORD)m + 0x1a581;
    g_fb_water = (DWORD)m + 0x16d69;
    if (!fb_is_call(m, 0x12eb, 0x16d69) || !fb_is_call(m, 0x1368, 0x1a5b5) || !fb_is_call(m, 0x13b9, 0x1a5b5)
        || !fb_is_call(m, 0x1dbb, 0x1a5b5) || !fb_is_call(m, 0x1df4, 0x1a5b5)) {
        logf("### forcebridge: FUN_1000122a walk calls differ - FORCEBRIDGE OFF");   /* all or nothing */
        return;
    }
    {
        static const BYTE occ[] = {0x8b, 0x01, 0xff, 0x50, 0x78, 0x84, 0xc0};   /* mov eax,[ecx]; call [eax+0x78]; test al,al */
        if (!bytes_are(m + 0x1302, occ, sizeof(occ))) {
            logf("### forcebridge: occupant check bytes at 0x10001302 differ - FORCEBRIDGE OFF");
            return;
        }
    }
    if (!write_rel(m + 0x1302, 0xE8, (void *)fb_occ_thunk, 5)) {
        logf("### forcebridge: occupant check patch failed - FORCEBRIDGE OFF");
        return;
    }
    w = retarget_call(m, 0x12eb, 0x16d69, (void *)fb_water_thunk);
    a1 = retarget_call(m, 0x1368, 0x1a5b5, (void *)fb_alt_thunk);
    a2 = retarget_call(m, 0x13b9, 0x1a5b5, (void *)fb_alt_thunk)
       && retarget_call(m, 0x1dbb, 0x1a5b5, (void *)fb_alt2_thunk) && retarget_call(m, 0x1df4, 0x1a5b5, (void *)fb_alt2_thunk);
    g_fb_orig144 = *slot;
    if (!w || !a1 || !a2 || !write_code((BYTE *)slot, &nv, 4)) {
        logf("### forcebridge: patch failed (water %s, alt %s/%s) - FORCEBRIDGE partly armed, mode 2 does nothing",
             w ? "ok" : "NO", a1 ? "ok" : "NO", a2 ? "ok" : "NO");
        return;
    }
    g_fb_armed = 1;
    g_fb_val = (DWORD)m + 0x986f;
    g_fb_pipes_on = !env_off("SC3NETMOD_FBPIPES") && fb_is_call(m, 0x177b, 0x986f) && fb_is_call(m, 0x1a83, 0x986f);
    logf("forcebridge: FBPIPES (approach earthworks pre-check) %s", g_fb_pipes_on ? "on" : "off");
    g_fbpm_m = m;
    {   /* the commit FUN_10014a23 as shipped: its WithdrawFunds call 0x100151b4 (mov ecx,[esi+0x38]; push [ebp-0x5c];
           mov eax,[ecx]; call [eax+0x14]) */
        static const BYTE wd[] = {0x8b, 0x4e, 0x38, 0xff, 0x75, 0xa4, 0x8b, 0x01, 0xff, 0x50, 0x14};
        static const BYTE look[] = {0x8b, 0x01, 0x52, 0xff, 0x50, 0x78};   /* mov eax,[ecx]; push edx; call [eax+0x78] */
        static const DWORD sites[5] = {0x99ce, 0x9a58, 0x79b3, 0x7a12,     /* validate pipe / subway, approach road */
                                       0x970e};                            /* place 0x10009613: one lookup, 3 layers */
        int i, ok;
        g_fbpm_on = g_fb_pipes_on && !env_off("SC3NETMOD_FBPIPEMOVE") && bytes_are(m + 0x151b4, wd, sizeof(wd));
        for (i = 0, ok = 1; i < 5; i++) ok = ok && bytes_are(m + sites[i], look, sizeof(look));
        if (g_fbpm_on && !ok) { logf("### forcebridge: FBPIPEMOVE lookup sites differ from the shipped bytes: off"); g_fbpm_on = 0; }
        for (i = 0; g_fbpm_on && i < 5; i++) {          /* push edx; call fbpm_look_thunk (6 bytes, all or nothing) */
            BYTE b[6];
            b[0] = 0x52; b[1] = 0xE8;
            *(DWORD *)(b + 2) = (DWORD)fbpm_look_thunk - (DWORD)(m + sites[i] + 6);
            if (!write_code(m + sites[i], b, 6)) {
                int k;
                for (k = 0; k < i; k++) write_code(m + sites[k], look, sizeof(look));
                logf("### forcebridge: FBPIPEMOVE patch failed at 0x%08lX: off", 0x10000000 + sites[i]);
                g_fbpm_on = 0;
            }
        }
    }
    g_fbpm_slope = g_fbpm_on && !env_off("SC3NETMOD_FBPIPESLOPE");
    g_fbpm_hold2 = g_fbpm_slope && !env_off("SC3NETMOD_FBPIPEHOLD2");   /* FBPIPEHOLD2 (mptrees) */
    logf("forcebridge: FBPIPEHOLD2 (slope commits hold every pipe / subway piece within 16 cells) %s", g_fbpm_hold2 ? "on" : "off");
    logf("forcebridge: FBPIPEMOVE (pipes / subway under an approach stay, re-seated on the new ground) %s, slope pieces %s",
         g_fbpm_on ? "on" : "off", g_fbpm_slope ? "on" : "off (SC3NETMOD_FBPIPESLOPE=0)");
    logf("forcebridge: armed (slot +0x144 wrapped, walk calls 0x100012eb/0x10001302/0x10001368/0x100013b9, lowering loop 0x10001dbb/0x10001df4), deck = lower end %+d, mode %d",
         g_fb_raise, sc3_force_span_get());
    fb_trace_install(m);
    fbw_install(m);                       /* FBWATER (stream lowbank) */
    if (!env_off("SC3NETMOD_FORCEBRIDGE_KEYS")) CreateThread(NULL, 0, fb_key_thread, NULL, 0, NULL);
}

static void forcebridge_stats(void) {
    if (g_fb_n_forced || g_fb_n_refused || g_fb_n_stock)
        logf("stats(forcebridge): forced=%ld refused=%ld stock=%ld water-answers=%ld alt-answers=%ld ground-kept=%ld restored=%ld"
             " under-crossings=%ld under-failed=%ld pier-refusals=%ld approach-refusals=%ld water-drags-lifted=%ld",
             g_fb_n_forced, g_fb_n_refused, g_fb_n_stock, g_fb_n_water, g_fb_n_alt, g_fb_n_keep, g_fb_n_restored, g_fbx_n_made,
             g_fbx_n_fail, g_fbx_n_pier, g_fb_n_pipes, g_fbw_n_lift);
    if (g_fbx_n_trim)   /* round 5 (underbridge3) */
        logf("stats(forcebridge under): trimmed-columns=%ld", g_fbx_n_trim);
    if (g_avu_n_pass || g_avu_n_plan || g_avu_n_plan_ref || g_avu_n_twoway)   /* AVUNDER */
        logf("stats(avunder): road-passes=%ld rows-planned=%ld rows-refused=%ld twin-drops=%ld two-way-drops=%ld",
             g_avu_n_pass, g_avu_n_plan, g_avu_n_plan_ref, g_avu_n_drop2, g_avu_n_twoway);
    if (g_fbpm_n_moves || g_fbpm_n_fail)
        logf("stats(forcebridge pipemove): bridges-with-moved-pipes=%ld cells-moved=%ld relay-incomplete=%ld",
             g_fbpm_n_moves, g_fbpm_n_cells, g_fbpm_n_fail);
}
