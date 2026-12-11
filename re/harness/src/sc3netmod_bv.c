/* sc3netmod_bv.c - the BV block of sc3netmod.dll (task boulevard, 2026-10-17): automatic boulevards.
 * #included by sc3netmod.c after the DAV block; shares RBT's retile-pass and city-load hooks (rb_pass / rb_load call
 * bv_run when `bvp` lines were read). Offline twin, art and lanes: re/tools/netmod/boulevard.py (runs()),
 * boulevard_paint.py; evidence verify/boulevard/.
 *
 * Three parallel straight roads drawn side by side (stock: 11204 / 29 / 11204) become one boulevard: the outer roads
 * are the carriageways, the middle road an extra lane for each plus a wide tree median. Axis space: (s along, w
 * across); axis 0 = along x (real (s, w)), axis 1 = along z (real (-w, s): the canonical frame turned one state, so
 * every piece's state is its canonical state + 1).
 *  column    s with ROAD at (s, w0..w0+2). Clean: no ROAD at (s, w0-1), (s, w0+3). Junction: a straight single road
 *            arm at (s, w0-1) and / or (s, w0+3) (its next cell road, the cells beside the arm cell not)
 *  run       maximal consecutive columns, at least BV_MIN_COLS long. Each end: nothing beyond -> cap (the last
 *            column closes the boulevard), exactly one row going on straight (two cells) -> taper to that row over
 *            the last BV_TAPER columns, two adjacent rows going on -> narrowing to that avenue over the last
 *            BV_TAPER columns (task boulevard, 20750..), anything else -> the run is left to the stock tiler
 *  accepted  at least BV_MIN_COLS clean columns besides the end regions, no junction in or next to an end region
 *            (task avx32: a refusal about one end - incl. a bad arm, img16 - leaves that end stock, bv_run_fb;
 *            a Protected ROAD piece - level crossing, bridge, tunnel mouth - is never a boulevard cell, bv_prot;
 *            a bad arm the end cuts cannot reach splits the run there into two boulevards, bv_parts)
 *            (task avx32: a road / avenue crossing may stand next to a cap; a run ending ON a single road makes its
 *            last column a 1-column BVX box),
 *            no other ROAD 8-touching the run (junction arms and the road a taper goes on into excepted)
 *  pieces    canonical (boulevard along +x, rows 0 / 1 / 2): outer rows OUTER (row 0 state 2, row 2 state 0, = the
 *            states stock 11204 has there), middle MIDDLE / NOSE (median nose at +x, state 2 at -x) / NOSE2 (both)
 *            next to a junction or an end region; junction column JN / JM / JF; cap CAP[row]; taper TAPER[keep][col*3+row].
 *            The -x end is the +x end turned half a circle (rows 2 - row, state + 2, kept row 2 - keep).
 * Shapes refused (other streams own them): a diagonal touching the run, 3x3 blocks (any run shorter than
 * BV_MIN_RUN = 4 columns, whatever its arms: bigrbt's), the two OUTER rows going on at an end (two separate roads).
 * Avenue and boulevard junctions (2- or 3-wide spans, and a run ending on one): sc3netmod_bvx.c (task bvx), without
 * its `bvxb` lines refused as not a straight single road.
 * Write = FUN_10008919 per cell (as RBT / DAV). Revert = rect retile of a boulevard piece no run kept, done BEFORE
 * the writes (task avx32: a revert's retile reaches the run's own cells). Save: every
 * piece saves as its base (OUTER 11204 and MIDDLE 29 in the stock states, junction / end pieces 43), so a game without
 * the mod keeps the roads joined. Off: SC3NETMOD_BV=0.
 * Table lines: `bvp <outer> <middle> <nose> <nose2> <jn> <jm> <jf>`, `bvc <row0> <row1> <row2>`,
 * `bvt <keep> <9 pieces, column-major>`, `bva <first kept row 0|1> <9 pieces>` (netpack manifest "auto_boulevards").
 */

#define BV_MIN_COLS 3
#define BV_TAPER 3
#define BV_MIN_RUN 4             /* orchestrator ruling 2026-10-17: an exactly-3x3 full road block is bigrbt's */
#define BV_MAX_RUN 1024

/* g_bv_p[7] (declared in sc3netmod_rbt.c): outer middle nose nose2 jn jm jf; g_bv_p[0] != 0: BV declared */
static WORD g_bv_cap[3];
static WORD g_bv_tap[3][9];
static WORD g_bv_av[2][9];                     /* narrowing to the avenue on rows k, k+1 (k 0 / 1), column-major */
static WORD g_bv_jt[2];                        /* task bvlanes: a T's entry row / middle row (`bvj`), 0 = jn / jm */
/* task avends F2b / F3 (2026-11-09, round brief ROUND_2026-11-09_avends.md; owner's Big One (583..585,107..109)):
   F2b: a run of exactly BV_TAPER columns is a boulevard when one end bends into a diagonal boulevard (DBV's cells
   beyond, end type 5) and the other narrows into an avenue (type 3): the whole run is the narrowing (a 3 x 3 block with
   a DBV band on one side is not bigrbt's). Off: SC3NETMOD_BVSHORT=0.
   F3: a narrowing whose last two columns (the ones next to the avenue) carry an avenue arm on the KEPT side's outer
   edge (a BVX wide span of 2 columns, one side only): those 6 cells take `bvn` pieces (the narrowing with a junction
   box over its last two columns: the arm's movements, every lane of the narrowing), the arm's two first cells BVX's
   noses as for any avenue arm. Line `bvn <first kept row 0|1> <col1 row0..2> <col2 row0..2>` (canonical, +s end).
   Off: SC3NETMOD_BVNT=0. */
static WORD g_bv_at[2][6];
static int g_bvs_short = -1, g_bvnt = -1;
static int g_bvnt_skip[2] = { -0x7fffffff, -0x7fffffff };   /* the span column bvx_boxes leaves to the bvn pieces */
static int bvshort_on(void) {
    if (g_bvs_short < 0) {
        g_bvs_short = !env_off("SC3NETMOD_BVSHORT");
        logf("bv: 3-column run between a diagonal bend and a narrowing (avends F2b) %s",
             g_bvs_short ? "on" : "off (SC3NETMOD_BVSHORT=0)");
    }
    return g_bvs_short;
}
static int bvnt_on(void) {
    if (g_bvnt < 0) {
        g_bvnt = !env_off("SC3NETMOD_BVNT");
        logf("bv: avenue T on a narrowing's last two columns (avends F3) %s", g_bvnt ? "on" : "off (SC3NETMOD_BVNT=0)");
    }
    return g_bvnt;
}
static volatile LONG g_bv_n_runs, g_bv_n_cells, g_bv_n_rev;

/* task orthfix BVXING (2026-11-14, round brief ROUND_2026-11-14b_junctions.md, xsect cases 67 / 71): a boulevard that
   crosses a rail line, a power line or passes under a highway. Stock draws the three roads over the crossing as three
   Protected crossing pieces side by side (69 / 67 / 11258 / 15098, all at one state); BV used to stop at them, each side
   read "3 roads going on" as a bad end, the column next to the crossing stayed stock and AVL left the crossing row
   two-way. Now a run walks THROUGH a span of 1..BV_XSPAN crossing columns when a full boulevard column follows it: the
   span columns are kind 8, the columns beside it end their median in a nose, and the crossing cells take BV's own
   twins of the crossing piece: the two outer rows a one-way twin (lanes as AVL's avlc twins 21710.. / the boulevard
   outer row 20700), the middle row a two-way twin with the boulevard middle row's lanes (14 / 241). The twins keep the
   base's art, so the crossing looks as stock. A Protected cell keeps its piece on a rect retile, so a twin no run keeps
   gets its base written back at its state. Line `bvr <piece> <base> <side>`: side 0..3 = an outer twin whose lanes run
   toward world side <side> at state 0 (as avlc), 4 = the middle twin. Off: SC3NETMOD_BVXING=0. */
#define BV_XSPAN 4
#define BV_XMAX 2048                                        /* stream avunder: + the bridge crossing families (bvu) */
typedef struct { WORD piece, base; BYTE side, art; WORD fam; } BvX;   /* fam: stream avunder, 0 = the stock base's own */
static BvX g_bv_x[BV_XMAX];
static int g_bv_nx, g_bv_xing = -1;
/* AVUNDER (stream avunder, round 2026-12-10 follow-up; owner: "did you fix underneath bridges avenues textures?").
   An avenue / boulevard row under a bridge deck crosses it on a bridge_underpass crossing C: a variant of the deck piece
   (road under a road deck) or of 69 (under a rail viaduct), drawn as road 29, two-way. Measured (dev\avunder, statues
   deck, rows x 47 / 48): AVL read C as a foreign piece and refused the band on both sides ("[claimed] ... is not a
   U-turn pair, corner or avlj join"), BV's crossing span (BVXING) took only the stock bases 69 / 67 / 11258 / 15098.
   Package avenue_underpass (ubav_art.py) gives every C one-way twins with the avenue / boulevard surface under the deck
   frames, declared as crossing FAMILIES: `avlx <twin> <base> <side> <C>` (AVL, as avlc with a family) and `bvu <twin>
   <base> <side 0..3 | 4 middle> <C>` (BV, as bvr with a family): a cell holding C (or any twin of C) is a crossing
   row / column of C's base, the twins of C's family are written there, and C itself comes back when the band no longer
   converts. sc3netmod_forcebridge.c runs the road blocks again once its crossings are written (fbx_avu_pass). Off:
   SC3NETMOD_AVUNDER=0 (the avlx / bvu lines are not read: the crossings stay two-way, as before). */
static int g_avund_on = -1;
static volatile LONG g_bv_n_bvu, g_bv_n_bvu_off;
static int avund_on(void) {
    if (g_avund_on < 0) {
        g_avund_on = !env_off("SC3NETMOD_AVUNDER");
        logf("avunder: avenue / boulevard rows under bridge decks %s", g_avund_on ? "on" : "off (SC3NETMOD_AVUNDER=0)");
    }
    return g_avund_on;
}
static WORD g_bv_xix[65536], g_bv_xfamk[65536];             /* piece -> index + 1; family -> first entry + 1 */
static WORD avl_fam_of(WORD id);                            /* sc3netmod_avl.c (included later) */
/* task orthfix BVXART (round 2026-11-15b, owner on 67 "the crossing is not following the 3 lane layout", on 71 "there
   shouldn't be 3 tunnels below the highway"): crossing twins WITH their own art (re/tools/netmod/bvxing_paint.py: the
   level crossing in the boulevard's 3 + 3 lanes, one underpass spanning the boulevard). Line `bvq <piece> <base>
   <side>`, as bvr. When on, bv_x_want hands out an art twin before a bvr one; off, art twins are never chosen (a cell
   already holding one still counts as a twin and is rewritten to the bvr twin by the next run). Off: SC3NETMOD_BVXART=0. */
static int g_bv_xart = -1;
static int bv_xart_on(void) {
    if (g_bv_xart < 0) {
        g_bv_xart = !env_off("SC3NETMOD_BVXART");
        logf("bv: crossing twins with boulevard art (orthfix BVXART) %s", g_bv_xart ? "on" : "off (SC3NETMOD_BVXART=0)");
    }
    return g_bv_xart;
}
/* task orthfix BVOBOX (2026-11-15, xsect 39, owner "Yes, all three"): the opening box, see bv_obox. `bvo <0|1> <9 ids>`:
   0 = the avenue leaving the boulevard's +w side going +s (cell k * 3 + j = row w0 + k, j-th band cell from low s),
   1 = its mirror (going -s). Pieces from re/tools/netmod/bvdiag_build.py (package boulevard_diagonal). */
static WORD g_bv_ob[2][9];
/* task orthfix BVOBOXDB (round 2026-11-15b, xsect 43): the same opening for a diagonal BOULEVARD (band 4 cells wide):
   `bvo <2|3> <12 ids>` (2 = as set 0, 3 = as set 1; cell k * 4 + j). Off: SC3NETMOD_BVOBOXDB=0. */
static WORD g_bv_obd[2][12];
static int g_bv_oboxdb = -1;
/* task orthfix BVCORNER (xsect 26 / 37): a run may end in a corner box, the crossing avenue / boulevard on ONE side of
   it only (bv_run1 used to refuse "an end on a corner", leaving the corner and its columns stock). The box is a T box
   whose side without an arm is closed too (bvx_boxes reads 'C' there); its cells come from the bvxc table (bvlanes.py
   corner kinds BcB / BcAn / BcAs, pieces 22401..). A table without those lines refuses the corner as before, and the
   ragged-end fallback leaves that end stock. Owner call 2026-11-14: "Square, as shown". Off: SC3NETMOD_BVCORNER=0. */
static int g_bv_corner = -1;
static int bv_corner_on(void) {
    if (g_bv_corner < 0) {
        g_bv_corner = !env_off("SC3NETMOD_BVCORNER");    /* owner 2026-11-14: "Square, as shown" -> default on */
        logf("bv: boulevard ending in a corner box (orthfix BVCORNER) %s", g_bv_corner ? "on" : "off (SC3NETMOD_BVCORNER=0)");
    }
    return g_bv_corner;
}
static int bv_xing_on(void) {
    if (g_bv_xing < 0) {
        g_bv_xing = !env_off("SC3NETMOD_BVXING");
        logf("bv: boulevard over a rail / power line / under a highway (orthfix BVXING) %s, %d twin(s)",
             g_bv_xing ? "on" : "off (SC3NETMOD_BVXING=0)", g_bv_nx);
    }
    return g_bv_xing && g_bv_nx;
}
static int bv_x_is_piece(WORD id) {
    return id && g_bv_xix[id] != 0;                          /* stream avunder: indexed (was a loop) */
}
/* stream avunder: the crossing family of a cell id: C itself, one of BV's twins of C, or one of AVL's (avlx) */
static WORD bv_x_fam_of(WORD id) {
    WORD f;
    if (!id) return 0;
    if (g_bv_xfamk[id]) return id;
    if (g_bv_xix[id]) return g_bv_x[g_bv_xix[id] - 1].fam;
    f = avl_fam_of(id);
    return f && g_bv_xfamk[f] ? f : 0;
}
/* the twin of base b (of family f, 0 = the stock base's own) for the outer row travelling toward world side `dir` at cell
   state st (dir 4 = middle), 0 none */
static WORD bv_x_want_f(WORD b, int st, int dir, WORD f) {
    int k, pass;
    for (pass = (!f && bv_xart_on()) ? 1 : 0; pass >= 0; pass--)     /* task orthfix BVXART: art twins first, when on */
        for (k = 0; k < g_bv_nx; k++)
            if (g_bv_x[k].art == pass && g_bv_x[k].base == b && g_bv_x[k].fam == f &&
                (dir == 4 ? g_bv_x[k].side == 4 : g_bv_x[k].side < 4 && ((g_bv_x[k].side + st) & 3) == dir))
                return g_bv_x[k].piece;
    return 0;
}
#define bv_x_want(b, st, dir) bv_x_want_f((b), (st), (dir), 0)

enum { BV_OUTER, BV_MIDDLE, BV_NOSE, BV_NOSE2, BV_JN, BV_JM, BV_JF };
static int bv_post_avl(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who, int *rbox);   /* task bvlanes */
static int avl_post_set(int slot, int (*f)(BYTE *, int, int, int, int, const char *, int *));    /* task bvlanes */

static int bv_variant(unsigned long v) { return v && v <= 0xffff && g_base[v]; }

/* BVB (stream roadmenu round 4, 2026-12-06; orchestrator: "boulevards (3 wide) at parallel bridges: the AVB block covers
   2 rows only"). A run may END on a column of three road bridge ramps along it (the AVB ramp list, sc3netmod_avl.c),
   i.e. three parallel one-cell road bridges, stock over water or forced, from one Bulevar drag or three by hand. The
   bridges stay stock two-way pieces. The TRANSITION column is the run's last flat column before the ramps (BVS slope
   columns between, at most AVB_MAXSLOPE, go back to the stock slope pieces and are marked for AVB HOP with the ramps
   and decks). Its cells, table line `bvb <outer merge> <outer split> <middle>` (package avenue_bridge 0.3.0):
     outer rows   the half flowing into its bridge gets the MERGE (median lane -> curb slot), the half coming off it the
                  SPLIT (curb slot -> both lanes): the lanes of AVL's 21743 / 21744 (avbridge.py), BV's own ids so AVL,
                  which reverts its pieces in no avenue band, leaves them alone; so each outer bridge carries one way;
   middle row   the boulevard middle's two third lanes (z 14 with row 0, z 241 with row 2 in its state-0 frame, both
                  running with the outer row beside them) move to the stock road slots (+x lane z 80, -x lane z 175,
                  the same directions), so the middle bridge stays two-way and carries each direction's third lane.
   At the +s end: row 0 (travels +s) MERGE, row 2 SPLIT, middle at canonical state 0; the -s end is the +s end turned
   half a circle (row 0 SPLIT, row 2 MERGE, middle state 2). Load rule (as AVB): in the city-load pass the end is
   accepted only when the transition column already holds the three pieces, so an old city does not change on load.
   An end that does not qualify falls through to the old rules (the ragged end of avx32), as before this block.
   Off: SC3NETMOD_BVBRIDGE=0 (also off with SC3NETMOD_AVBRIDGE=0: the HOP marks are AVB's). */
static WORD g_bvb[3];                                       /* merge, split, middle */
/* stream bvdeck (round 2026-12-11): OWB one-way decks (sc3netmod_spbridge.c). An accepted BVB end goes ONE-WAY when the
   three bridges can carry the one-way forms (owb_capable) and BV takes the far side's transition column too (bv_takes);
   at a city load when the three ramps hold one-way forms. Then no merge / split / squeeze: the transition column gets
   the normal boulevard pieces, the slope columns up to the ramps the sloped outer (BVS) on the outer rows and on the
   middle row a twin of BVS's sloped middle (its art: grass median and trees) whose third lanes stay at z 14 / 241
   (`bvbw <twin> <slope piece>`, package avenue_bridge 0.5.0, ids 33612..33615), and the ramps are marked for SPB. */
static WORD g_bvbw_m[4];                                    /* BVS_BASE order (11202 11201 32 31) -> one-way middle twin */
static int owb_on(void);
static int owb_capable(BYTE *mgr, int x, int z, int axis, int nrows);
static int owb_ramp_holds(BYTE *mgr, int x, int z);
static void owb_set(int x, int z, int on);
static int g_owb_depth;
static int bv_takes(BYTE *mgr, int x, int z);
static volatile LONG g_bv_n_bvbow;
static int bvbw_is(WORD id) {
    int k;
    if (!id) return 0;
    for (k = 0; k < 4; k++) if (g_bvbw_m[k] == id) return 1;
    return 0;
}
/* the one-way sloped middle twin at the cell's slope state, or BV's flat middle where the cell is flat */
static DWORD bvbw_map(BYTE *mgr, int x, int z, DWORD want) {
    int st, k = bvs_slope_at(mgr, x, z, &st);
    if (k < 0 || !g_bvbw_m[k]) return ((DWORD)g_bv_p[1] << 8) | (want & 3);
    return ((DWORD)g_bvbw_m[k] << 8) | (DWORD)st;
}
static int g_bvb_on = -1, g_bv_inload;
static volatile LONG g_bv_n_bvb;
#define AVB_MAXSLOPE 4                                      /* sc3netmod_avl.c (included later) uses the same two */
#define AVB_MAXSPAN 1024
static int avb_on(void);                                    /* sc3netmod_avl.c (included later) */
static void avb_hon(int x, int z, int on);
static int avb_ramp(WORD id, int axis);
static int avb_slope(WORD id);
static int bvb_on(void) {
    if (g_bvb_on < 0) {
        g_bvb_on = g_bvb[0] && !env_off("SC3NETMOD_BVBRIDGE") && avb_on();
        logf("bv: BVB (boulevards ending at three parallel road bridges) %s, pieces %u / %u / %u", g_bvb_on ? "on" :
             !g_bvb[0] ? "off (no bvb line: package avenue_bridge 0.3.0)" : "off (SC3NETMOD_BVBRIDGE=0 or AVB off)",
             g_bvb[0], g_bvb[1], g_bvb[2]);
    }
    return g_bvb_on;
}
static int bvb_is(WORD id) { return id && (id == g_bvb[0] || id == g_bvb[1] || id == g_bvb[2]); }

static void bv_line(const char *path, const char *line) {
    unsigned long v[10];
    int k;
    if (!strncmp(line, "bvs ", 4)) { bvs_line(path, line); return; }                  /* task avslope */
    if (!strncmp(line, "bvbw ", 5)) {                                                 /* stream bvdeck: OWB */
        unsigned long tw, b;
        int k;
        if (sscanf(line + 5, "%lu %lu", &tw, &b) != 2 || !bv_variant(tw) || (k = bvs_k((WORD)b)) < 0 || g_base[tw] != (WORD)b) {
            logf("### bv: %s: bad one-way slope middle line (bvbw <variant of 31 / 32 / 11201 / 11202> <its base>): '%s'",
                 path, line);
            return;
        }
        g_bvbw_m[k] = (WORD)tw;
        return;
    }
    if (!strncmp(line, "bvb ", 4)) {                                                  /* roadmenu round 4: BVB */
        unsigned long m, sp, md;
        if (sscanf(line + 4, "%lu %lu %lu", &m, &sp, &md) != 3 || !bv_variant(m) || !bv_variant(sp) || !bv_variant(md) ||
            g_base[m] != 11204 || g_base[sp] != 11204 || g_base[md] != 29) {
            logf("### bv: %s: bad bridge end line (merge / split variants of 11204, middle a variant of 29): '%s'", path, line);
            return;
        }
        g_bvb[0] = (WORD)m; g_bvb[1] = (WORD)sp; g_bvb[2] = (WORD)md;
        logf("bv: %s: bridge end pieces merge %lu split %lu middle %lu (BVB)", path, m, sp, md);
        return;
    }
    if (!strncmp(line, "bvo ", 4)) {                                                  /* task orthfix BVOBOX */
        unsigned long ch, q[12];
        if (sscanf(line + 4, "%lu", &ch) == 1 && (ch == 2 || ch == 3)) {                /* task orthfix BVOBOXDB */
            if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", &ch, &q[0], &q[1], &q[2], &q[3],
                       &q[4], &q[5], &q[6], &q[7], &q[8], &q[9], &q[10], &q[11]) != 13) {
                logf("### bv: %s: bad opening box line '%s'", path, line);
                return;
            }
            for (k = 0; k < 12; k++)
                if (!bv_variant(q[k])) { logf("### bv: %s: opening box piece %lu is not a variant", path, q[k]); return; }
            for (k = 0; k < 12; k++) g_bv_obd[ch - 2][k] = (WORD)q[k];
            logf("bv: %s: opening box for a diagonal boulevard %s = pieces %lu..%lu", path, ch == 3 ? "(mirror)" : "",
                 q[0], q[11]);
            return;
        }
        if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", &ch, &q[0], &q[1], &q[2], &q[3], &q[4], &q[5],
                   &q[6], &q[7], &q[8]) != 10 || ch > 1) {
            logf("### bv: %s: bad opening box line '%s'", path, line);
            return;
        }
        for (k = 0; k < 9; k++)
            if (!bv_variant(q[k])) { logf("### bv: %s: opening box piece %lu is not a variant", path, q[k]); return; }
        for (k = 0; k < 9; k++) g_bv_ob[ch][k] = (WORD)q[k];
        logf("bv: %s: opening box %s = pieces %lu..%lu", path, ch ? "(mirror)" : "", q[0], q[8]);
        return;
    }
    if (!strncmp(line, "bvr ", 4) || !strncmp(line, "bvq ", 4) || !strncmp(line, "bvu ", 4)) {   /* task orthfix BVXING, BVXART */
        int art = line[2] == 'q', ux = line[2] == 'u';                              /* stream avunder: bvu */
        v[3] = 0;
        if (sscanf(line + 4, "%lu %lu %lu %lu", &v[0], &v[1], &v[2], &v[3]) != (ux ? 4 : 3) || !bv_variant(v[0]) ||
            g_base[v[0]] != v[1] || v[2] > 4 || g_bv_nx >= BV_XMAX ||
            (ux && (!v[3] || v[3] > 0xffff || g_base[v[3]] != v[1]))) {
            logf("### bv: %s: bad crossing twin line (or not a variant of its base, or too many): '%s'", path, line);
            return;
        }
        if (ux && !avund_on()) { InterlockedIncrement(&g_bv_n_bvu_off); return; }
        g_bv_x[g_bv_nx].piece = (WORD)v[0]; g_bv_x[g_bv_nx].base = (WORD)v[1]; g_bv_x[g_bv_nx].side = (BYTE)v[2];
        g_bv_x[g_bv_nx].art = (BYTE)art;
        g_bv_x[g_bv_nx].fam = (WORD)v[3];
        if (!g_bv_xix[v[0]]) g_bv_xix[v[0]] = (WORD)(g_bv_nx + 1);
        if (v[3] && !g_bv_xfamk[v[3]]) g_bv_xfamk[v[3]] = (WORD)(g_bv_nx + 1);
        g_bv_nx++;
        if (ux) { InterlockedIncrement(&g_bv_n_bvu); return; }   /* about 1,000 lines: counted, not logged one by one */
        logf("bv: %s: crossing twin%s %lu on base %lu, %s", path, art ? " (own art)" : "", v[0], v[1], v[2] == 4 ? "middle row (two-way)" :
             v[2] == 0 ? "outer row, lanes toward N at state 0" : v[2] == 1 ? "outer row, lanes toward E at state 0" :
             v[2] == 2 ? "outer row, lanes toward S at state 0" : "outer row, lanes toward W at state 0");
        return;
    }
    if (!strncmp(line, "bvp ", 4)) {
        if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) != 7) {
            logf("### bv: %s: bad line '%s'", path, line);
            return;
        }
        for (k = 0; k < 7; k++)
            if (!bv_variant(v[k])) { logf("### bv: %s: piece %lu is not a variant: '%s'", path, v[k], line); return; }
        if (g_bv_p[0]) { logf("### bv: %s: a second boulevard set - ignored", path); return; }
        for (k = 0; k < 7; k++) g_bv_p[k] = (WORD)v[k];
        avl_post_set(1 /* AVL_POST_BV */, bv_post_avl);                           /* task bvlanes */
        logf("bv: %s: boulevard pieces outer %u, middle %u, nose %u / %u, junction %u %u %u", path, g_bv_p[0], g_bv_p[1],
             g_bv_p[2], g_bv_p[3], g_bv_p[4], g_bv_p[5], g_bv_p[6]);
    } else if (!strncmp(line, "bvc ", 4)) {
        if (sscanf(line + 4, "%lu %lu %lu", &v[0], &v[1], &v[2]) != 3 || !bv_variant(v[0]) || !bv_variant(v[1]) ||
            !bv_variant(v[2])) {
            logf("### bv: %s: bad cap line '%s'", path, line);
            return;
        }
        for (k = 0; k < 3; k++) g_bv_cap[k] = (WORD)v[k];
        logf("bv: %s: end cap pieces %u %u %u", path, g_bv_cap[0], g_bv_cap[1], g_bv_cap[2]);
    } else if (!strncmp(line, "bvt ", 4)) {
        if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6],
                   &v[7], &v[8], &v[9]) != 10 || v[0] > 2) {
            logf("### bv: %s: bad taper line '%s'", path, line);
            return;
        }
        for (k = 1; k < 10; k++)
            if (!bv_variant(v[k])) { logf("### bv: %s: taper piece %lu is not a variant", path, v[k]); return; }
        for (k = 0; k < 9; k++) g_bv_tap[v[0]][k] = (WORD)v[k + 1];
        logf("bv: %s: taper to row %lu = pieces %lu..%lu", path, v[0], v[1], v[9]);
    } else if (!strncmp(line, "bvj ", 4)) {                                        /* task bvlanes */
        if (sscanf(line + 4, "%lu %lu", &v[0], &v[1]) != 2 || !bv_variant(v[0]) || !bv_variant(v[1])) {
            logf("### bv: %s: bad T junction line '%s'", path, line);
            return;
        }
        g_bv_jt[0] = (WORD)v[0];
        g_bv_jt[1] = (WORD)v[1];
        logf("bv: %s: T junction pieces entry %u, middle %u", path, g_bv_jt[0], g_bv_jt[1]);
    } else if (!strncmp(line, "bva ", 4)) {
        if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6],
                   &v[7], &v[8], &v[9]) != 10 || v[0] > 1) {
            logf("### bv: %s: bad avenue-narrowing line '%s'", path, line);
            return;
        }
        for (k = 1; k < 10; k++)
            if (!bv_variant(v[k])) { logf("### bv: %s: narrowing piece %lu is not a variant", path, v[k]); return; }
        for (k = 0; k < 9; k++) g_bv_av[v[0]][k] = (WORD)v[k + 1];
        logf("bv: %s: narrowing to the avenue on rows %lu, %lu = pieces %lu..%lu", path, v[0], v[0] + 1, v[1], v[9]);
    } else if (!strncmp(line, "bvn ", 4)) {                                          /* task avends F3 */
        if (sscanf(line + 4, "%lu %lu %lu %lu %lu %lu %lu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) != 7 ||
            v[0] > 1) {
            logf("### bv: %s: bad narrowing + T line '%s'", path, line);
            return;
        }
        for (k = 1; k < 7; k++)
            if (!bv_variant(v[k])) { logf("### bv: %s: narrowing + T piece %lu is not a variant", path, v[k]); return; }
        for (k = 0; k < 6; k++) g_bv_at[v[0]][k] = (WORD)v[k + 1];
        logf("bv: %s: narrowing to the avenue on rows %lu, %lu with an avenue T = pieces %lu..%lu", path, v[0], v[0] + 1,
             v[1], v[6]);
    }
}

static int bvx_is_piece(WORD id);                                        /* task bvx: sc3netmod_bvx.c */
/* task bvlanes: the post-AVL phase (AVENUE_LANES.md 5, slot AVL_POST_BV = 1 in sc3netmod_avl.c). After each avl_run:
   (1) the box of every cell BV wrote or reverted since the last call goes back to AVL as a re-run box, so the avenue
   a narrowing / avenue arm meets is re-decided with the boulevard as it now stands; (2) every recorded attachment
   (boulevard end cell, avenue cell beyond it) whose avenue AVL left two-way (avl_dir -1) while the boulevard piece is
   still there gets its run re-decided (avl_band_ok then refuses it -> stock, program rule), e.g. after a T drawn far
   down the avenue, outside BV's own pass box. */
static int avl_dir(int x, int z);
#define BV_ATT_MAX 512
static int g_bv_att[BV_ATT_MAX][5], g_bv_natt;   /* boulevard end x z, avenue cell x z, side toward the avenue */
static int g_bv_dirty[4] = { 0x7fffffff, 0x7fffffff, -1, -1 };
static void bv_dirty(int x, int z) {
    if (x - 2 < g_bv_dirty[0]) g_bv_dirty[0] = x - 2;
    if (z - 2 < g_bv_dirty[1]) g_bv_dirty[1] = z - 2;
    if (x + 2 > g_bv_dirty[2]) g_bv_dirty[2] = x + 2;
    if (z + 2 > g_bv_dirty[3]) g_bv_dirty[3] = z + 2;
}
static void bv_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who);
static void bv_att_add(const int *a) {
    int k;
    for (k = 0; k < g_bv_natt; k++)
        if (g_bv_att[k][0] == a[0] && g_bv_att[k][1] == a[1] && g_bv_att[k][2] == a[2] && g_bv_att[k][3] == a[3]) return;
    if (g_bv_natt < BV_ATT_MAX) { memcpy(g_bv_att[g_bv_natt], a, sizeof g_bv_att[0]); g_bv_natt++; }
}
static int avl_band_ok(int x, int z, int away);                          /* task bvlanes: sc3netmod_avl.c */
/* task avx32: bv_takes() runs bv_run1 as a dry run on the geometry only, with the AVL band checks taken as passed */
static int g_bv_dry;
#define BV_BAND_OK(x, z, away) (g_bv_dry || avl_band_ok((x), (z), (away)))
/* task bvlanes: the real side (0 N 1 E 2 S 3 W) of axis-space direction +s (dir 1) / -s (-1) / +w (2) / -w (-2) */
static int bv_side(int axis, int dir) {
    if (dir == 1) return axis ? 2 : 1;
    if (dir == -1) return axis ? 0 : 3;
    if (dir == 2) return axis ? 3 : 2;
    return axis ? 1 : 0;
}
static int bv_is_piece(WORD id) {
    int k, j;
    if (!id || !g_bv_p[0]) return 0;
    for (k = 0; k < 7; k++) if (g_bv_p[k] == id) return 1;
    for (k = 0; k < 3; k++) if (g_bv_cap[k] == id) return 1;
    if (g_bv_jt[0] == id || g_bv_jt[1] == id) return 1;                    /* task bvlanes */
    for (k = 0; k < 3; k++) for (j = 0; j < 9; j++) if (g_bv_tap[k][j] == id) return 1;
    for (k = 0; k < 2; k++) for (j = 0; j < 9; j++) if (g_bv_av[k][j] == id) return 1;
    for (k = 0; k < 2; k++) for (j = 0; j < 6; j++) if (g_bv_at[k][j] == id) return 1;   /* task avends F3 */
    if (bvx_is_piece(id)) return 1;                       /* task bvx */
    if (bvs_is_piece(id)) return 1;                       /* task avslope: the sloped outer / middle */
    if (bvb_is(id)) return 1;                             /* roadmenu round 4: BVB transition column */
    if (bvbw_is(id)) return 1;                            /* stream bvdeck: OWB sloped middle */
    if (bv_x_is_piece(id)) return 1;                      /* task orthfix BVXING: the crossing twins */
    for (k = 0; k < 2; k++) for (j = 0; j < 9; j++) if (g_bv_ob[k][j] == id) return 1;   /* task orthfix BVOBOX */
    return 0;
}

typedef struct { int x, z; DWORD want; } BvCell;

typedef struct {
    RbBuf b;
    int axis;
    BvCell *cell;
    int n;
    int natt, att[8][5];        /* task bvlanes: (boulevard end cell, attached avenue cell, side) of the run decided */
    int bja, bjb;               /* task avx32 (img16 split): columns of the bad arm bv_run1 refused, -1 none */
    BYTE *xd;                   /* task orthfix BVDIAG: road cells a diagonal band passes through (window), NULL none */
    int dn[2][3];               /* task orthfix BVDIAG: a diagonal end's extra cells per row at the +s / -s end */
    int ovon, ovw0, ovc[2][3];  /* task orthfix BVBEND: the run's band-overlap cut per row (+s / -s end), see bv_ovl */
    int bvbr[2], bvbt[2];       /* roadmenu round 4 BVB: ramp / transition column of an accepted bridge end (+s / -s) */
    int bvow[2];                /* stream bvdeck: that end in one-way mode (OWB) */
} BvPass;
#define BVB_NONE (-0x7fffffff)
static int bvx_spans(BvPass *p, int sa, int sb, int w0, BYTE *kind, const char **why, int *bad_e);  /* task bvx */
static int bvx_boxes(BvPass *p, int sa, int sb, int w0, const BYTE *kind, int lo_tee, int hi_tee, int lo_av,
                     int hi_av);                                                       /* task bvx, avx32 */
static int bvx_cells_on(void);                                     /* task avx32: bvxc box cells declared */

/* axis space -> real */
static int bv_rx(int axis, int s, int w) { return axis ? -w : s; }
static int bv_rz(int axis, int s, int w) { return axis ? s : w; }
/* task orthfix BVDIAG (2026-11-15, diagfix asks for xsect 38 / 39 / 40 / 42 / 44): a boulevard meeting a diagonal
   avenue or boulevard. The diagonal band's own cells (DAV pieces, DBV's claimed cells) and the road cells a diagonal
   band passes through (xd, bv_xd_build: road between two diagonal cells on one 45-degree line, at most 3 apart) are
   not BV's: bv_road does not see them, so they are neither boulevard cells nor "road beside the run" (an arm read
   "shorter than 2" before), and the junction cells stay with DAV / DBV. A run that meets a diagonal band ends there
   (end type 8, bv_dend): each row goes on 0..2 cells to the band's stair, those cells take the plain boulevard
   pieces, the median ends in a nose on its last cell, no cap. Bends (the diagonal ends at the boulevard: no diagonal
   cell on the far side) keep the old reading. Off: SC3NETMOD_BVDIAG=0. */
static int g_bv_diag = -1;
static int bv_diag_on(void) {
    if (g_bv_diag < 0) {
        g_bv_diag = !env_off("SC3NETMOD_BVDIAG");
        logf("bv: boulevard meeting a diagonal avenue / boulevard (orthfix BVDIAG) %s",
             g_bv_diag ? "on" : "off (SC3NETMOD_BVDIAG=0)");
    }
    return g_bv_diag;
}
static int dav_is_mid(WORD id);                                          /* sc3netmod_dav.c */
static WORD dav_twin_piece(WORD id);
static int dbv_is_piece(WORD id);                                        /* sc3netmod_dbv.c */
static int bv_dgcell(DWORD v, int x, int z) {                            /* a diagonal band's own cell */
    WORD id = (WORD)(v & 0xffff);
    /* DBV's claims hold the bands of its last pass only: a pass over a wide window (BVGROW) also needs its pieces */
    return v && (dbv_claimed(x, z) || dbv_is_piece(id) || dav_is_mid(id) || dav_twin_piece(id) != 0);
}
static int bv_dgr(BvPass *p, int x, int z) {
    DWORD v;
    int i, j;
    if (!bv_diag_on()) return 0;
    v = rb_at(&p->b, x, z);
    if (!v) return 0;
    if (bv_dgcell(v, x, z)) return 1;
    i = x - p->b.x0; j = z - p->b.z0;
    return p->xd && i >= 0 && j >= 0 && i < p->b.w && j < p->b.h && p->xd[j * p->b.w + i];
}
static int bv_dg(BvPass *p, int s, int w) {
    if (p->ovon && w >= p->ovw0 && w <= p->ovw0 + 2 &&                    /* task orthfix BVBEND: the overlap */
        (s >= p->ovc[0][w - p->ovw0] || s <= p->ovc[1][w - p->ovw0])) return 1;
    return bv_dgr(p, bv_rx(p->axis, s, w), bv_rz(p->axis, s, w));
}
static int bv_rraw(BvPass *p, int s, int w) { return rb_at(&p->b, bv_rx(p->axis, s, w), bv_rz(p->axis, s, w)) != 0; }
static int bv_road(BvPass *p, int s, int w) { return bv_rraw(p, s, w) && !bv_dg(p, s, w); }
/* the xd mask of the pass window: walk from every diagonal cell along both 45-degree lines; road cells (not
   diagonal) followed, within 4 steps, by another diagonal cell are on a band that passes through them */
static void bv_xd_build(BvPass *P) {
    static const int DX[4] = { 1, 1, -1, -1 }, DZ[4] = { 1, -1, 1, -1 };
    int x, z, d, j, k, w = P->b.w, h = P->b.h;
    if (!P->xd || !bv_diag_on()) return;
    ZeroMemory(P->xd, (SIZE_T)w * h);
    for (z = 0; z < h; z++)
        for (x = 0; x < w; x++) {
            int X = P->b.x0 + x, Z = P->b.z0 + z;
            if (!bv_dgcell(P->b.c[z * w + x], X, Z)) continue;
            for (d = 0; d < 4; d++) {
                for (j = 1; j <= 4; j++) {
                    DWORD v = rb_at(&P->b, X + DX[d] * j, Z + DZ[d] * j);
                    if (!v) break;
                    if (bv_dgcell(v, X + DX[d] * j, Z + DZ[d] * j)) {
                        for (k = 1; k < j; k++) {
                            int cx = x + DX[d] * k, cz = z + DZ[d] * k;
                            if (cx >= 0 && cz >= 0 && cx < w && cz < h) P->xd[cz * w + cx] = 1;
                        }
                        break;
                    }
                }
            }
        }
}
static int bv_cl(BvPass *p, int s, int w) { return dbv_claimed(bv_rx(p->axis, s, w), bv_rz(p->axis, s, w)); } /* task diagbv */
/* task avx32 (img16): a ROAD piece the game keeps out of re-tiling (ROAD_GRND_Protected: level crossings 67 / 69,
   road x highway 11258, tunnel mouths 63 / 64, bridges 81.. / 11265..; netpack variants inherit their base's
   membership, templates are added) is never a boulevard cell: BV would overwrite it. FUN_1001a7f7(net 1 = ROAD, id),
   answers cached per id (0 not asked, 1 no, 2 yes) */
static BYTE g_bv_pk[65536];
static int bv_prot(BvPass *p, int s, int w) {
    DWORD v = rb_at(&p->b, bv_rx(p->axis, s, w), bv_rz(p->axis, s, w)), id = v & 0xffff;
    if (!v) return 0;
    if (!g_bv_pk[id]) g_bv_pk[id] = ((PFN_Prot)(g_rb_m + 0x1a7f7))(1, id) ? 2 : 1;
    return g_bv_pk[id] == 2;
}
static int bv_full(BvPass *p, int s, int w) {
    return bv_road(p, s, w) && bv_road(p, s, w + 1) && bv_road(p, s, w + 2) &&
           !bv_cl(p, s, w) && !bv_cl(p, s, w + 1) && !bv_cl(p, s, w + 2) &&   /* task diagbv: a diagonal boulevard's */
           !bv_prot(p, s, w) && !bv_prot(p, s, w + 1) && !bv_prot(p, s, w + 2);              /* task avx32 (img16) */
}

/* BVB (roadmenu round 4): column s, rows w0..w0+2 of the read window */
static WORD bvb_id(BvPass *p, int s, int w) { return (WORD)(rb_at(&p->b, bv_rx(p->axis, s, w), bv_rz(p->axis, s, w)) & 0xffff); }
static int bvb_ramps(BvPass *p, int s, int w0) {            /* three road bridge ramps along the run (AVB axis = 1 - BV axis) */
    int k;
    for (k = 0; k < 3; k++) if (!avb_ramp(bvb_id(p, s, w0 + k), 1 - p->axis)) return 0;
    return 1;
}
static int bvb_slopes(BvPass *p, int s, int w0) {           /* three road slopes (stock or a BVS sloped piece) */
    int k;
    for (k = 0; k < 3; k++) if (!avb_slope(bvb_id(p, s, w0 + k))) return 0;
    return 1;
}
/* the run's last column se (st = +1 at the +s end, -1 at the -s end): -> 1 a bridge end, *ktr = its transition column
   (the first column in from the ramps that is not three slopes); 0 not one (the old end rules decide) */
static int g_bvbs_on = -1;                                      /* stream bridgeends2: BVBSHORT (see bvbs_case) */
static int bvbs_enabled(void) {
    if (g_bvbs_on < 0) {
        g_bvbs_on = !env_off("SC3NETMOD_BVBSHORT");
        logf("bv: BVBSHORT (a capped boulevard of 1..3 columns whose slope columns reach the bridge) %s",
             g_bvbs_on ? "on" : "off (SC3NETMOD_BVBSHORT=0)");
    }
    return g_bvbs_on;
}
/* BVBSHORT's load rule, read by bvb_end: a 1-column end converted before the save holds the three cap pieces where
   BVB's load rule looks for its transition pieces (measured 2026-12-10: without this the load pass refused the end and
   gave the caps back to the stock 11203 / 39 / 11203) */
static int bvbs_capped(BvPass *p, int c, int w0) {
    int k;
    if (!bvbs_enabled() || !g_bv_cap[0]) return 0;
    for (k = 0; k < 3; k++) {
        WORD id = bvb_id(p, c, w0 + k);
        if (id != g_bv_cap[0] && id != g_bv_cap[1] && id != g_bv_cap[2]) return 0;
    }
    return 1;
}
/* stream bvdeck: OWB, the one-way decision for the end whose ramp column is rc (st = the step toward the bridge) */
static int owload_on(void);                                 /* stream owload (sc3netmod_spbridge.c) */
static void owload_note(const char *what, int x, int z);
static int bvb_ow(BvPass *p, int rc, int st, int w0, int conv) {
    BYTE *mgr = (BYTE *)g_rb_mgr;
    void *lay;
    int W, H, n, k, c, ok, sax = p->axis ? 2 : 1;
    if (!owb_on() || g_owb_depth || !mgr || g_bv_dry) return 0;
    lay = *(void **)(mgr + 0x3c);
    W = (*(int *)(mgr + 0x5c) >> 8) + 1; H = (*(int *)(mgr + 0x60) >> 8) + 1;
    if (g_bv_inload) {
        for (k = 0; k < 3; k++)
            if (!owb_ramp_holds(mgr, bv_rx(p->axis, rc, w0 + k), bv_rz(p->axis, rc, w0 + k))) break;
        if (k == 3) return 1;
        if (!conv || !owload_on()) return 0;                   /* stream owload: an end accepted in merge mode: edit rule */
    }
    if (!owb_capable(mgr, bv_rx(p->axis, rc, w0), bv_rz(p->axis, rc, w0), sax, 3)) return 0;
    for (n = 1; n <= AVB_MAXSPAN; n++) {                       /* the far ramp column */
        int ramps = 0, any0 = 0;
        for (k = 0; k < 3; k++) {
            DWORD v = rb_read(mgr, lay, bv_rx(p->axis, rc + st * n, w0 + k), bv_rz(p->axis, rc + st * n, w0 + k), W, H);
            if (!v) any0 = 1;
            else if (avb_ramp((WORD)(v & 0xffff), 1 - p->axis)) ramps++;
        }
        if (any0) return 0;
        if (ramps == 3) break;
    }
    if (n > AVB_MAXSPAN) return 0;
    for (c = rc + st * (n + 1), k = 0; k <= AVB_MAXSLOPE; k++, c += st) {   /* past the far slope columns */
        int sl = 1, j;
        for (j = 0; j < 3; j++) {
            DWORD v = rb_read(mgr, lay, bv_rx(p->axis, c, w0 + j), bv_rz(p->axis, c, w0 + j), W, H);
            if (!v || !avb_slope((WORD)(v & 0xffff))) sl = 0;
        }
        if (!sl) break;
    }
    g_owb_depth++;
    ok = bv_takes(mgr, bv_rx(p->axis, c, w0 + 1), bv_rz(p->axis, c, w0 + 1));
    g_owb_depth--;
    if (ok && g_bv_inload)                                     /* stream owload */
        owload_note("boulevard", bv_rx(p->axis, rc, w0), bv_rz(p->axis, rc, w0));
    return ok;
}
static int bvb_end(BvPass *p, int se, int st, int w0, int e, int *ktr) {
    int c = se, n = 0;
    if (!bvb_ramps(p, se + st, w0)) return 0;
    while (n < AVB_MAXSLOPE && bvb_slopes(p, c, w0)) { c -= st; n++; }
    if (bvb_slopes(p, c, w0)) {
        if (!g_bv_dry) logf("bv: run axis %d row %d: bridge end at column %d: more than %d slope columns before the ramps, "
                            "not a BVB end", p->axis, w0, se + st, AVB_MAXSLOPE);
        return 0;
    }
    if (bv_road(p, c, w0 - 1) || bv_road(p, c, w0 + 3)) return 0;      /* a junction on the transition column */
    p->bvow[e] = bvb_ow(p, se + st, st, w0, 0);                         /* stream bvdeck: OWB */
    if (g_bv_inload && !(bvb_id(p, c, w0) == g_bvb[e ? 1 : 0] && bvb_id(p, c, w0 + 2) == g_bvb[e ? 0 : 1] &&
                         bvb_id(p, c, w0 + 1) == g_bvb[2]) &&
        !bvbs_capped(p, c, w0) && !p->bvow[e]) {                   /* stream bridgeends2: BVBSHORT's cap column */
        static volatile LONG nlog;
        if (InterlockedIncrement(&nlog) <= 50)
            logf("bv: load: run axis %d row %d: bridge end at column %d not converted before this save (BVB load rule: a "
                 "road edit there converts it)", p->axis, w0, se + st);
        return 0;
    }
    if (g_bv_inload && !p->bvow[e] && bvb_ow(p, se + st, st, w0, 1)) p->bvow[e] = 1;   /* stream owload */
    *ktr = c;
    return 1;
}
/* AVB HOP marks (LANEDENSITY obeys the stock straight matrix there): the slope columns past the transition column kt,
   the ramp column rc, every deck column and the far ramp column, three rows. Read from the layer (a long bridge leaves
   the read window). No far ramp column: nothing marked. */
static int bvb_mark(BYTE *mgr, void *lay, int W, int H, int axis, int kt, int rc, int st, int w0) {
    int c, n, k, kf = BVB_NONE;
    for (n = 1; n <= AVB_MAXSPAN; n++) {
        int ok = 1, any0 = 0;
        for (k = 0; k < 3; k++) {
            DWORD v = rb_read(mgr, lay, bv_rx(axis, rc + st * n, w0 + k), bv_rz(axis, rc + st * n, w0 + k), W, H);
            if (!v) any0 = 1;
            if (!avb_ramp((WORD)(v & 0xffff), 1 - axis)) ok = 0;
        }
        if (any0) break;
        if (ok) { kf = rc + st * n; break; }
    }
    if (kf == BVB_NONE) return 0;
    for (c = kt + st; c != kf + st; c += st)
        for (k = 0; k < 3; k++) avb_hon(bv_rx(axis, c, w0 + k), bv_rz(axis, c, w0 + k), 1);
    return (kf - kt) * st;
}

/* task orthfix BVXING: is column s (rows w..w+2) a crossing column? The three cells hold one Protected crossing base
   at one state (stock, AVL's one-way variant of it, or our twin; never another block's variant), the base's road runs
   along the run, and twins for both outer directions and the middle are declared. -> the base, 0 not */
static int avl_own(WORD id);                                             /* sc3netmod_avl.c */
static WORD bv_xcol(BvPass *p, int s, int w) {
    WORD b = 0, fam[3], bks[3];
    int k, st = -1, t0, t2, mixed = 0;
    if (!bv_xing_on()) return 0;
    for (k = 0; k < 3; k++) {
        DWORD v = rb_at(&p->b, bv_rx(p->axis, s, w + k), bv_rz(p->axis, s, w + k));
        WORD id = (WORD)(v & 0xffff), bk;
        fam[k] = 0;
        if (!v || bv_cl(p, s, w + k)) return 0;
        if (!bv_prot(p, s, w + k)) {
            static volatile LONG nwarn;
            if (bv_x_is_piece(id) && InterlockedIncrement(&nwarn) <= 4)
                logf("### bv: crossing twin %u is not in ROAD_GRND_Protected (the stock tiler may retile it)", id);
            return 0;
        }
        bk = id < 20000 ? id : g_base[id];
        fam[k] = bv_x_fam_of(id);                                         /* stream avunder: a bridge crossing family */
        if (id >= 20000 && !bv_x_is_piece(id) && !avl_own(id) && !fam[k]) return 0;
        if (k && (int)((v >> 16) & 3) != st) return 0;
        if (k && bk != b) mixed = 1;
        b = bk; st = (int)((v >> 16) & 3); bks[k] = bk;
    }
    /* stream avunder: one base for the column, except under a bridge whose deck cells are different pieces (the stock
       arch 18059..18070, the long suspension 11301..11304: measured, a Bulevar under the arch at x 125..127 crossed
       18065 / 18063 / 18061 and the run stopped at the crossing column): there each cell is a bridge crossing family
       and takes the twin of its own crossing */
    if (mixed && !(fam[0] && fam[1] && fam[2])) return 0;
    /* rows w (canonical state 2) and w + 2 (state 0) run toward (state + axis + 3) & 3; both must have a twin. The
       base's road runs along the run when an outer twin's lanes point along it */
    t0 = (2 + p->axis + 3) & 3; t2 = (p->axis + 3) & 3;
    if (!bv_x_want_f(bks[0], st, t0, fam[0]) || !bv_x_want_f(bks[1], st, 4, fam[1]) || !bv_x_want_f(bks[2], st, t2, fam[2]))
        return 0;
    return bks[0];
}
/* stream avunder: column s is a crossing column under a bridge (every cell a bridge crossing family). The deck goes on
   beside it (road on both sides at w - 1 / w + 3), which the run classification read as junction arms: measured, a
   Bulevar under the stock arch got BV's junction pieces 20710 / 20711 on the crossing cells, replacing the deck there.
   Such a column is a crossing column (kind 8), never a junction. */
static int bv_xbridge(BvPass *p, int s, int w) {
    int k;
    if (!bv_xing_on() || !g_bv_n_bvu) return 0;
    for (k = 0; k < 3; k++) {
        DWORD v = rb_at(&p->b, bv_rx(p->axis, s, w + k), bv_rz(p->axis, s, w + k));
        if (!v || !bv_x_fam_of((WORD)(v & 0xffff))) return 0;
    }
    return bv_xcol(p, s, w) != 0;
}
/* the number of crossing columns from s on in direction dir (1 / -1), when a full boulevard column follows them;
   0 none (or not followed by one) */
static int bv_xspan(BvPass *p, int s, int w, int dir) {
    int n;
    if (!bv_xing_on()) return 0;
    for (n = 0; n < BV_XSPAN && bv_xcol(p, s + dir * n, w); n++) ;
    return n && bv_full(p, s + dir * n, w) ? n : 0;
}

/* task orthfix BVBEND (2026-11-15, xsect 41, verify/diagfix/ORTHFIX_ASKS_41.md): a diagonal avenue / boulevard
   whose first rows ARE the boulevard's last cells (the boulevard bends 135 degrees into it). Those cells hold road
   (BV's own pieces before), so BV took them for its run. A cell of row k is an OVERLAP cell when one of its 45-degree
   lines, walked out of the boulevard's rows over road, reaches a diagonal cell and the band goes on past it, while the
   line's other way out of the rows has no diagonal cell (a crossing band is bv_xd_build's). A run whose end region
   holds overlap cells ends before them, per row (a staircase, no cap, the median nose on its last cell: end type 8);
   the overlap is DAV's / DBV's bend set. Default on since diagfix's bend sets (DAVBBEND 22370..22387 for a DA,
   DBVBBEND 22388..22399 for a DB); off: SC3NETMOD_BVBEND=0. */
static int g_bv_bend = -1;
static int bv_bend_on(void) {
    if (g_bv_bend < 0) {
        g_bv_bend = !env_off("SC3NETMOD_BVBEND");        /* default on since diagfix's bend sets (DAVBBEND / DBVBBEND) */
        logf("bv: boulevard ending in a diagonal band's first rows (orthfix BVBEND) %s",
             g_bv_bend ? "on" : "off (SC3NETMOD_BVBEND=0)");
    }
    return g_bv_bend;
}
static int bv_ovl(BvPass *p, int s, int w0, int k) {
    int ds, dwi, i;
    if (!bv_road(p, s, w0 + k)) return 0;
    for (dwi = 0; dwi < 2; dwi++) {
        int dw = dwi ? -1 : 1, steps = dw > 0 ? 3 - k : k + 1, back = dw > 0 ? k + 1 : 3 - k;
        for (ds = -1; ds <= 1; ds += 2) {
            int ok = 1;
            for (i = 1; i < steps && ok; i++) if (!bv_rraw(p, s + ds * i, w0 + k + dw * i)) ok = 0;   /* road or band */
            if (!ok || !bv_dg(p, s + ds * steps, w0 + k + dw * steps) ||
                !bv_dg(p, s + ds * (steps + 1), w0 + k + dw * (steps + 1))) continue;
            if (bv_dg(p, s - ds * back, w0 + k - dw * back)) continue;
            return 1;
        }
    }
    return 0;
}
/* the run sa..sb's end e (0 +s, 1 -s): trim it before the overlap. -> 1 trimmed (*ps = the new end column, the cut
   kept in p->ovc for bv_dg), 0 not such an end */
static int bv_ovl_trim(BvPass *p, int sa, int sb, int w0, int e, int *ps) {
    int st = e ? -1 : 1, se = e ? sa : sb, k, j, f[3], lo = 0x7fffffff, hi = -0x7fffffff, any = 0;
    if (!bv_diag_on() || !bv_bend_on()) return 0;
    for (k = 0; k < 3; k++) {
        f[k] = 0x7fffffff;
        for (j = -3; j <= 2; j++) {                          /* from 3 columns inside the end to 2 beyond it */
            int s = se + st * j;
            if ((e ? s > sb : s < sa)) continue;
            if (bv_ovl(p, s, w0, k)) { f[k] = s; any = 1; break; }
            if (bv_dg(p, s, w0 + k)) { f[k] = s; break; }    /* the row meets the band's own cell first */
        }
    }
    if (!any) return 0;
    for (k = 0; k < 3; k++) {
        if (f[k] == 0x7fffffff) return 0;                    /* every row meets the band */
        if (f[k] - st < lo) lo = f[k] - st;
        if (f[k] - st > hi) hi = f[k] - st;
        for (j = 0; j <= 3; j++) {                           /* past the cut: overlap or diagonal, then nothing */
            int s = f[k] + st * j;
            if (!bv_rraw(p, s, w0 + k)) break;
            if (!bv_dg(p, s, w0 + k) && !bv_ovl(p, s, w0, k)) return 0;
        }
    }
    if (hi - lo > 2) return 0;
    for (k = 0; k < 3; k++) p->ovc[e][k] = f[k];
    p->ovon = 1;
    p->ovw0 = w0;
    *ps = e ? hi : lo;                                       /* the last column every row holds */
    return 1;
}

/* task orthfix BVDIAG: a diagonal band crossing the run or leaving through one side while the boulevard goes on (xsect
   38 / 39): the columns from s on (dir) whose cells are diagonal or plain road (no road beside a plain outer cell), at
   most BV_XSPAN, followed by a full boulevard column. -> their number, 0 none. Such columns are kind 16: BV writes its
   plain cells (outer rows, the middle with a nose against the band), the diagonal cells stay DAV's / DBV's */
static int bv_dspan(BvPass *p, int s, int w, int dir) {
    int n, k;
    if (!bv_diag_on()) return 0;
    for (n = 0; n < BV_XSPAN; n++) {
        int c = s + dir * n, dg = 0, ok = 1;
        for (k = 0; k < 3; k++) {
            if (bv_dg(p, c, w + k)) dg++;
            else if (!bv_road(p, c, w + k) || bv_prot(p, c, w + k) || bv_cl(p, c, w + k)) ok = 0;
        }
        if (ok && !bv_dg(p, c, w) && bv_road(p, c, w - 1)) ok = 0;
        if (ok && !bv_dg(p, c, w + 2) && bv_road(p, c, w + 3)) ok = 0;
        if (!ok || !dg) break;
    }
    return n && bv_full(p, s + dir * n, w) ? n : 0;
}

/* task orthfix BVDIAG: does the run end at column se (going on in direction st) against a diagonal band? Each row k
   goes on n[k] = 0..2 plain road cells (no road beside them) and then meets a diagonal cell; adjacent rows differ by
   at most one (the band's 45-degree stair). -> the most extra cells of a row (0..2), -1 not such an end */
static int bv_dend(BvPass *p, int se, int st, int w0, int *n) {
    int k, j, mx = 0;
    if (!bv_diag_on()) return -1;
    for (k = 0; k < 3; k++) {
        for (j = 1; j <= 3; j++) {
            int s = se + st * j;
            if (bv_dg(p, s, w0 + k)) break;
            if (!bv_road(p, s, w0 + k) || bv_prot(p, s, w0 + k) || bv_cl(p, s, w0 + k)) return -1;
        }
        if (j > 3) return -1;
        n[k] = j - 1;
        if (n[k] > mx) mx = n[k];
    }
    if (n[0] - n[1] > 1 || n[1] - n[0] > 1 || n[1] - n[2] > 1 || n[2] - n[1] > 1) return -1;
    for (j = 1; j <= n[0]; j++) if (bv_road(p, se + st * j, w0 - 1)) return -1;
    for (j = 1; j <= n[2]; j++) if (bv_road(p, se + st * j, w0 + 3)) return -1;
    for (k = 0; k < 3; k++)                                  /* nothing past a row's last extra cell but the band */
        if (n[k] && bv_road(p, se + st * (n[k] + 1), w0 + k)) return -1;
    return mx;
}

static void bv_put(BvPass *p, int s, int w, WORD piece, int st) {
    if (p->n >= DAV_MAX_CELLS) return;
    p->cell[p->n].x = bv_rx(p->axis, s, w);
    p->cell[p->n].z = bv_rz(p->axis, s, w);
    p->cell[p->n].want = ((DWORD)piece << 8) | (DWORD)((st + p->axis) & 3);
    p->n++;
}

/* task orthfix BVOBOX: a diagonal avenue that leaves the run through one side while the boulevard goes on (xsect 39):
   the avenue's three cells in the row just outside the run (we), its band going on outward (row we + side shifted
   one cell, d = +1 / -1 along s), and nothing of it on the run's other side (a crossing box is DAV's). The band's nine
   cells in the run's rows become the opening box (all BV's: DAV keeps off BV pieces, DAVBVBEND); the middle-row cells
   beside it lose their nose (the box art draws it). Mapping: side +w, d +1 = set 0 as painted; side +w, d -1 = set 1;
   side -w = the same sets turned half a circle (row k -> 2 - k, j -> 2 - j, state 2), set 0 when d == side.
   Off: SC3NETMOD_BVOBOX=0. -> boxes written into p->cell */
static int g_bv_obox = -1;
static int bv_obox_on(void) {
    if (g_bv_obox < 0) {
        g_bv_obox = !env_off("SC3NETMOD_BVOBOX");
        logf("bv: opening box where a diagonal avenue leaves a boulevard (orthfix BVOBOX) %s",
             g_bv_obox ? (g_bv_ob[0][0] ? "on" : "on, but no bvo lines (package boulevard_diagonal)") :
                         "off (SC3NETMOD_BVOBOX=0)");
    }
    return g_bv_obox && g_bv_ob[0][0] && g_bv_ob[1][0];
}
static int bv_hdg(BvPass *p, int s, int w) {                             /* a diagonal band's own cell, no cut */
    int x = bv_rx(p->axis, s, w), z = bv_rz(p->axis, s, w);
    return bv_dgcell(rb_at(&p->b, x, z), x, z);
}
static void bv_cellput(BvPass *p, int s, int w, WORD piece, int st) {   /* replace this cell's want, or add it */
    int k, x = bv_rx(p->axis, s, w), z = bv_rz(p->axis, s, w);
    DWORD want = ((DWORD)piece << 8) | (DWORD)((st + p->axis) & 3);
    for (k = 0; k < p->n; k++)
        if (p->cell[k].x == x && p->cell[k].z == z) { p->cell[k].want = want; return; }
    bv_put(p, s, w, piece, st);
}
static int bv_oboxdb_on(void) {
    if (g_bv_oboxdb < 0) {
        g_bv_oboxdb = !env_off("SC3NETMOD_BVOBOXDB");
        logf("bv: opening box where a diagonal boulevard leaves a boulevard (orthfix BVOBOXDB) %s",
             g_bv_oboxdb ? (g_bv_obd[0][0] ? "on" : "on, but no bvo 2 / 3 lines (package boulevard_diagonal 0.2)") :
                           "off (SC3NETMOD_BVOBOXDB=0)");
    }
    return g_bv_oboxdb && g_bv_obd[0][0] && g_bv_obd[1][0];
}
static int bv_obox(BvPass *p, int sa, int sb, int w0) {
    int side, a, d, m, j, nbox = 0, nb;
    if (!bv_diag_on()) return 0;
    for (side = 1; side >= -1; side -= 2) {
        int we = side > 0 ? w0 + 3 : w0 - 1, wn = we + side;
        for (a = sa - 4; a <= sb + 1; a++) {
            int ok = 1, ch, rot;
            const WORD *set;
            /* task orthfix BVOBOXDB: the band is exactly nb wide in the row outside the run: 3 a DA, 4 a DB */
            for (nb = 0; nb < 5 && bv_hdg(p, a + nb, we); nb++) ;
            if (nb != 3 && nb != 4) continue;
            if (bv_hdg(p, a - 1, we)) continue;
            if (nb == 3 ? !bv_obox_on() : !bv_oboxdb_on()) continue;
            d = 1;
            for (j = 1; j <= nb; j++) if (!bv_hdg(p, a + j, wn)) d = 0;
            if (!d) {
                d = -1;
                for (j = -1; j <= nb - 2; j++) if (!bv_hdg(p, a + j, wn)) d = 0;
            }
            if (!d) continue;
            for (j = 0; j < nb; j++)                      /* the run's other side: no band there (a crossing) */
                if (bv_hdg(p, a - 4 * d + j, we - 4 * side)) ok = 0;
            for (m = 1; m <= 3 && ok; m++)                /* the band's cells in the rows: road, inside the run */
                for (j = 0; j < nb; j++) {
                    int sc = a - d * m + j;
                    if (!bv_rraw(p, sc, we - side * m) || sc < sa - 2 || sc > sb + 2) ok = 0;
                }
            if (!ok) continue;
            ch = d == side ? 0 : 1;
            rot = side > 0 ? 0 : 2;
            set = nb == 3 ? g_bv_ob[ch] : g_bv_obd[ch];
            for (m = 1; m <= 3; m++) {
                int w = we - side * m, ka = w - w0;
                for (j = 0; j < nb; j++) {
                    int kc = rot ? 2 - ka : ka, jc = rot ? nb - 1 - j : j;
                    bv_cellput(p, a - d * m + j, w, set[kc * nb + jc], rot);
                }
                if (ka == 1) {                            /* the median beside the box: plain, the box draws the nose */
                    bv_cellput(p, a - d * m - 1, w, g_bv_p[BV_MIDDLE], 0);
                    bv_cellput(p, a - d * m + nb, w, g_bv_p[BV_MIDDLE], 0);
                }
            }
            nbox++;
            a += nb - 1;
        }
    }
    return nbox;
}

/* BVBSHORT (stream bridgeends2, round 2026-12-10, owner item 7, owner_07): a boulevard dragged onto a bridge from open
   ground has no or few flat columns between its dead end and the bridge: FORCEBRIDGE keeps 4 approach cells at each end
   of the drag, so the stock tiler lays the end column (11203 / 39 / 11203), then the slope columns of the climb, then
   the three ramps. BVB takes the slope columns off the run, and the run left (1 column there, measured 2026-12-10: no
   "bv:" line at all for the edit) fell under BV_MIN_COLS / BV_MIN_RUN (the 3 x 3 block rule is bigrbt's, for a block
   with nothing past it, not a run ending on three ramps), so nothing converted and the land showed three plain roads
   with yellow lines and U-turn caps. Rule: a run that BVB cut down to 1..3 columns at one end, whose other end has
   nothing beyond it (no road on any of the five cells across) and no road beside it or beside its slope columns up to
   the ramps, is a capped boulevard ending on the bridge:
     1 column   the column takes BV's cap pieces (as any capped run's end column) and no transition pieces (no room):
                the cap's middle row meets the middle bridge's stock slots directly. Load rule as BVB: at load only when
                the column already holds the cap pieces.
     2, 3       the normal pieces with the rule's minimum lengths waived: the cap, BVB's transition column, between them
                (3 columns) a middle column with its median ended in noses on both sides.
   The slope columns stay stock and AVB HOP marks them with the ramps and decks (as BVB); ABT draws them as the
   boulevard. Off: SC3NETMOD_BVBSHORT=0 (also off with BVB). -> 1 this case, 0 not (the old rules decide). */
static int bvbs_case(BvPass *p, int sa, int sb, int w0) {
    int eb, stb, c, k, s;
    if (!bvbs_enabled() || !g_bv_cap[0] || !g_bv_cap[1] || !g_bv_cap[2] || sb < sa || sb - sa > 2 ||
        (p->bvbr[0] != BVB_NONE) == (p->bvbr[1] != BVB_NONE)) return 0;
    eb = p->bvbr[0] != BVB_NONE ? 0 : 1; stb = eb ? -1 : 1;
    c = eb ? sb : sa;                                                                /* the capped end column */
    for (k = -1; k <= 3; k++) if (bv_rraw(p, c - stb, w0 + k)) return 0;           /* nothing beyond it */
    for (s = c; s != p->bvbr[eb]; s += stb)                                          /* nothing beside, up to the ramps */
        if (bv_rraw(p, s, w0 - 1) || bv_rraw(p, s, w0 + 3) || bv_cl(p, s, w0) || bv_cl(p, s, w0 + 1) || bv_cl(p, s, w0 + 2))
            return 0;
    if (g_bv_inload && sa == sb && !bvbs_capped(p, c, w0)) return 0;              /* (bvb_end refused it already) */
    return 1;
}

/* one run starting at column sa, rows w0..w0+2. -> 1 accepted (cells in p->cell), 0 refused (*why; *bad_e = the end
   the refusal is about, 0 +s / 1 -s, or -1). Task avx32: cut_hi / cut_lo > 0 = a RAGGED end: that many columns at the
   +s / -s end stay with the stock tiler and the run ends on a plain column there, its median in a nose (end type 7) */
static int bv_run1(BvPass *p, int sa, int w0, int *psb, const char **why, BYTE *kind, int cut_hi, int cut_lo,
                   int *bad_e) {
    int sb = sa, s, k, e, n, ncl = 0, endtyp[2], endkeep[2], endlo, endhi, normlo, normhi, teew[2] = { 0, 0 };
    int shortrun = 0, f3[2] = { 0, 0 };                                  /* task avends F2b / F3 */
    int bvbs = 0;                                                        /* stream bridgeends2: BVBSHORT */
    int corner_e = -1;                                                   /* task orthfix BVCORNER */
    *why = "";
    *bad_e = -1;
    p->ovon = 0;                                                         /* task orthfix BVBEND: no cut from a last run */
    p->bja = p->bjb = -1;                                                /* task avx32 (img16 split) */
    p->natt = 0;                                                         /* task bvlanes */
    for (;;) {                                           /* task orthfix BVXING: on through a crossing span */
        int nx;
        if (sb - sa >= BV_MAX_RUN - 1 - BV_XSPAN) break;
        if (bv_full(p, sb + 1, w0)) sb++;
        else if ((nx = bv_xspan(p, sb + 1, w0, 1)) > 0) sb += nx;
        else if ((nx = bv_dspan(p, sb + 1, w0, 1)) > 0) sb += nx;            /* task orthfix BVDIAG */
        else break;
    }
    *psb = sb;
    sa += cut_lo;                                                        /* task avx32 */
    sb -= cut_hi;
    p->bvbr[0] = p->bvbr[1] = BVB_NONE;                                  /* roadmenu round 4: BVB bridge ends */
    p->bvow[0] = p->bvow[1] = 0;                                         /* stream bvdeck: OWB */
    for (e = 0; e < 2 && bvb_on(); e++) {
        int se = e ? sa : sb, st = e ? -1 : 1, ktr;
        if ((e ? cut_lo : cut_hi) || !bvb_end(p, se, st, w0, e, &ktr)) { p->bvow[e] = 0; continue; }
        if ((ktr - (e ? sb : sa)) * st < 0) { p->bvow[e] = 0; continue; }   /* the slopes ate the whole run */
        p->bvbr[e] = se + st; p->bvbt[e] = ktr;
        if (e) sa = ktr; else sb = ktr;
    }
    for (k = 0; k < 3; k++) { p->ovc[0][k] = 0x7fffffff; p->ovc[1][k] = -0x7fffffff; }
    {
        int ns;
        if (!cut_hi && bv_ovl_trim(p, sa, sb, w0, 0, &ns)) sb = ns;
        if (!cut_lo && bv_ovl_trim(p, sa, sb, w0, 1, &ns)) sa = ns;
    }
    n = sb - sa + 1;
    bvbs = !cut_hi && !cut_lo && bvbs_case(p, sa, sb, w0);              /* stream bridgeends2: BVBSHORT */
    if (bvbs && n == 1) {                                                /* the cap column alone (see bvbs_case) */
        int ec = p->bvbr[0] != BVB_NONE ? 1 : 0, row;
        p->bvow[0] = p->bvow[1] = 0;                                     /* stream bvdeck: no one-way deck here */
        p->n = 0;
        for (row = 0; row < 3; row++)
            bv_put(p, sa, w0 + (ec ? 2 - row : row), g_bv_cap[row], ec ? 2 : 0);
        return 1;
    }
    if (n < BV_MIN_COLS && !bvbs) {
        /* task orthfix BVDIAG: a stem of 2 full columns that ends on a diagonal band with extra cells on its stair (the
           sweep's 6-cell arms: xsect 42 / 44 east halves) is a boulevard too; anything else this short is not */
        int dnx[3], ok2 = 0;
        for (e = 0; e < 2 && n == 2 && !cut_hi && !cut_lo; e++)
            if (bv_dend(p, e ? sa : sb, e ? -1 : 1, w0, dnx) >= 1) ok2 = 1;
        if (!ok2) return 0;
    }
    if (n < BV_MIN_RUN) {
        /* task avends F2b: one end bends into a diagonal boulevard (decided with the end types below) */
        int bend = 0;
        for (e = 0; e < 2 && n == BV_TAPER && bvshort_on() && !cut_hi && !cut_lo; e++) {
            int se = e ? sa - 1 : sb + 1, g = 0, c = 0;
            for (k = 0; k < 3; k++) { g += bv_rraw(p, se, w0 + k); c += bv_rraw(p, se, w0 + k) && bv_cl(p, se, w0 + k); }
            if (g && c == g) bend = 1;
        }
        for (e = 0; e < 2 && n <= BV_TAPER && !bend && !cut_hi && !cut_lo; e++) {   /* task orthfix BVDIAG */
            int dnx[3];
            if (bv_dend(p, e ? sa : sb, e ? -1 : 1, w0, dnx) >= 0) bend = 2;
        }
        if (bvbs) bend = 3;                              /* stream bridgeends2: BVBSHORT, 2 or 3 columns */
        if (!bend) { *why = "3-column run: a 3x3 block (bigrbt's)"; return 0; }
        shortrun = bend;
    }
    g_bvnt_skip[0] = g_bvnt_skip[1] = -0x7fffffff;                        /* task avends F3 */
    /* task avx32 (img16): a ragged end on a column with road beside it is refused before the spans, so bv_run_fb
       keeps cutting that end (a span further in must not be read as the other end's refusal first) */
    for (e = 0; e < 2; e++) {
        int se = e ? sa : sb;
        if ((e ? cut_lo : cut_hi) && (bv_road(p, se, w0 - 1) || bv_road(p, se, w0 + 3)))
            { *why = "ragged end on a junction column"; *bad_e = e; return 0; }
    }
    /* kind: 0 clean, 1 arm N, 2 arm S, 3 both; | 4 = a wide span column (task bvx: an avenue / boulevard arm) */
    if (!bvx_spans(p, sa, sb, w0, kind, why, bad_e)) return 0;  /* task bvx; avx32: a bad arm names its end */
    for (s = sa; s <= sb; s++) {
        int no = bv_road(p, s, w0 - 1), so = bv_road(p, s, w0 + 3);
        if (kind[s - sa] & 4) continue;                  /* task bvx */
        if (bv_xbridge(p, s, w0)) { kind[s - sa] = 8; continue; }   /* stream avunder: the deck beside is not an arm */
        kind[s - sa] = (BYTE)(no | (so << 1));
        /* task avx32 (owner img16, a 1x1 stub): about the run end nearer to the column (bv_run_fb may leave it stock) */
        if (no && !(bv_road(p, s, w0 - 2) && !bv_road(p, s - 1, w0 - 1) && !bv_road(p, s + 1, w0 - 1)))
            { *why = "road beside the boulevard is not a straight single road"; *bad_e = s - sa <= sb - s;
              p->bja = p->bjb = s; return 0; }
        if (so && !(bv_road(p, s, w0 + 4) && !bv_road(p, s - 1, w0 + 3) && !bv_road(p, s + 1, w0 + 3)))
            { *why = "road beside the boulevard is not a straight single road"; *bad_e = s - sa <= sb - s;
              p->bja = p->bjb = s; return 0; }
    }
    for (s = sa; s <= sb && bv_xing_on(); s++)          /* task orthfix BVXING: crossing columns (no road beside) */
        if (!kind[s - sa] && !bv_full(p, s, w0) && bv_xcol(p, s, w0)) kind[s - sa] = 8;
    for (s = sa; s <= sb && bv_diag_on(); s++)          /* task orthfix BVDIAG: diagonal span columns */
        if (!kind[s - sa] && (bv_dg(p, s, w0) || bv_dg(p, s, w0 + 1) || bv_dg(p, s, w0 + 2))) kind[s - sa] = 16;
    if (shortrun == 2)                                   /* a short stem on a diagonal has nothing beside it: a 3 x 3 */
        for (s = sa; s <= sb; s++)                       /* block with road beside lies inside another boulevard */
            if (kind[s - sa] & 7) { *why = "3-column run: a 3x3 block (bigrbt's)"; return 0; }
    /* ends: e 0 = the +s end (column sb), e 1 = the -s end (column sa) */
    for (e = 0; e < 2; e++) {
        int se = e ? sa : sb, st = e ? -1 : 1, got = 0, row = -1, first = -1, nclm = 0, graw = 0;
        for (k = 0; k < 3; k++) if (bv_road(p, se + st, w0 + k)) { got++; row = k; if (first < 0) first = k; }
        for (k = 0; k < 3; k++) nclm += bv_rraw(p, se + st, w0 + k) && bv_cl(p, se + st, w0 + k);   /* task diagbv */
        for (k = 0; k < 3; k++) graw += bv_rraw(p, se + st, w0 + k);           /* orthfix BVDIAG: DBV cells are hidden */
        if (p->bvbr[e] != BVB_NONE) { endtyp[e] = 9; endkeep[e] = -1; continue; }   /* roadmenu round 4: BVB */
        if (e ? cut_lo : cut_hi) {                                        /* task avx32: ragged end */
            if (kind[se - sa]) { *why = "ragged end on a junction column"; *bad_e = e; return 0; }
            endtyp[e] = 7; endkeep[e] = -1;
            continue;
        }
        if (graw && nclm == graw) { endtyp[e] = 5; endkeep[e] = -1; continue; }  /* task diagbv: 5 = bends into a DBV */
        if (bv_dend(p, se, st, w0, p->dn[e]) >= 0) { endtyp[e] = 8; endkeep[e] = -1; continue; }   /* orthfix BVDIAG */
        if (!got && (kind[se - sa] & 4)) {                 /* task bvx: the run ends on an avenue / boulevard (T) */
            if ((kind[se - sa] & 3) != 3) {
                if (!bv_corner_on() || !bvx_cells_on())
                    { *why = "an end on a corner (road on one side only)"; *bad_e = e; return 0; }
                corner_e = e;                                /* task orthfix BVCORNER: a corner box */
            }
            for (k = 0; k < 3 && se - st * k >= sa && se - st * k <= sb && (kind[se - st * k - sa] & 4); k++) ;
            endtyp[e] = 4; endkeep[e] = -9; teew[e] = k;
        }
        else if (got == 2 && row == first + 1 && (kind[se - sa] & 4) && bv_road(p, se + 2 * st, w0 + first) &&
                 bv_road(p, se + 2 * st, w0 + row) &&
                 !(bvnt_on() && (kind[se - sa] & 3) != 3)) {   /* task avends F3: an arm on one side = narrowing + T */
            /* task avx32: the run ends in a box and an avenue goes on past it (the crossing road is a boulevard on one
               side, an avenue on the other: owner img7); the box side is 'L' / 'H'. Its noses come from the run that
               has this avenue beside it (bvx_boxes, side arm) */
            if ((kind[se - sa] & 3) != 3) { *why = "an end on a corner (road on one side only)"; *bad_e = e; return 0; }
            for (k = 0; k < 3 && se - st * k >= sa && se - st * k <= sb && (kind[se - st * k - sa] & 4); k++) ;
            endtyp[e] = 6; endkeep[e] = first; teew[e] = k;
            if (!BV_BAND_OK(bv_rx(p->axis, se + 2 * st, w0 + first), bv_rz(p->axis, se + 2 * st, w0 + first),
                             bv_side(p->axis, st)))
                { *why = "the avenue past the box would stay two-way"; return 0; }
            if (p->natt < 8) {
                p->att[p->natt][0] = bv_rx(p->axis, se + st, w0 + first); p->att[p->natt][1] = bv_rz(p->axis, se + st, w0 + first);
                p->att[p->natt][2] = bv_rx(p->axis, se + 2 * st, w0 + first);
                p->att[p->natt][3] = bv_rz(p->axis, se + 2 * st, w0 + first);
                p->att[p->natt][4] = bv_side(p->axis, st);
                p->natt++;
            }
            continue;
        }
        else if (!got && kind[se - sa] == 3 && bvx_cells_on()) {
            /* task avx32 (owner img12): the run ends ON a single road crossing its last column (a T, the boulevard
               the stem): that column is a 1-column box, its far side closed (bvx_boxes, hi_tee / lo_tee) */
            kind[se - sa] |= 4;
            endtyp[e] = 4; endkeep[e] = -9; teew[e] = 1;
        }
        else if (!got) { endtyp[e] = 1; endkeep[e] = -1; }
        else if (got == 1 && bv_road(p, se + 2 * st, w0 + row)) { endtyp[e] = 2; endkeep[e] = row; }
        else if (got == 2 && row == first + 1 && bv_road(p, se + 2 * st, w0 + first) && bv_road(p, se + 2 * st, w0 + row))
            { endtyp[e] = 3; endkeep[e] = first; }          /* task boulevard: two rows go on = the avenue */
        else { *why = "an end where the roads going on are not one road or an avenue"; *bad_e = e; return 0; }
        if (endtyp[e] == 1 && !g_bv_cap[0]) { *why = "no cap pieces declared"; *bad_e = e; return 0; }
        if (endtyp[e] == 2 && !g_bv_tap[e ? 2 - row : row][0])
            { *why = "no taper pieces declared"; *bad_e = e; return 0; }
        if (endtyp[e] == 3 && !g_bv_av[e ? 1 - first : first][0])
            { *why = "no avenue-narrowing pieces declared"; *bad_e = e; return 0; }
        /* task bvlanes (AVENUE_LANES.md program rule): the narrowing is one-way, so the avenue it goes on into must
           convert; else the whole run stays stock */
        if (endtyp[e] == 3 && !BV_BAND_OK(bv_rx(p->axis, se + st, w0 + first), bv_rz(p->axis, se + st, w0 + first),
                                           bv_side(p->axis, st)))
            { *why = "the avenue it narrows into would stay two-way"; return 0; }
        if (endtyp[e] == 3 && p->natt < 8) {
            p->att[p->natt][0] = bv_rx(p->axis, se, w0 + first); p->att[p->natt][1] = bv_rz(p->axis, se, w0 + first);
            p->att[p->natt][2] = bv_rx(p->axis, se + st, w0 + first); p->att[p->natt][3] = bv_rz(p->axis, se + st, w0 + first);
            p->att[p->natt][4] = bv_side(p->axis, st);
            p->natt++;
        }
    }
    if (shortrun == 2 && endtyp[0] != 8 && endtyp[1] != 8)                 /* orthfix BVDIAG: 3 columns + a diagonal end */
        { *why = "3-column run: a 3x3 block (bigrbt's)"; return 0; }
    if (shortrun == 1 && !((endtyp[0] == 3 && endtyp[1] == 5) || (endtyp[1] == 3 && endtyp[0] == 5)))   /* avends F2b */
        { *why = "3-column run: a 3x3 block (bigrbt's)"; return 0; }
    for (e = 0; e < 2; e++) {                                            /* task avends F3: a T on the narrowing */
        int c1 = e ? sa : sb - 1, c2 = e ? sa + 1 : sb, ci = e ? sa + 2 : sb - 2, want;
        if (endtyp[e] != 3 || !bvnt_on()) continue;
        if (!(kind[c1 - sa] & 4) && !(kind[c2 - sa] & 4)) continue;
        /* the kept outer row: first 0 -> row w0 (arm on the -w side, bit 1); first 1 -> row w0 + 2 (+w side, bit 2) */
        want = 4 | (endkeep[e] == 0 ? 1 : 2);
        if (kind[c1 - sa] != want || kind[c2 - sa] != want || (ci >= sa && ci <= sb && kind[ci - sa]))
            { *why = "an avenue T on a narrowing that is not on its last two columns, kept side"; *bad_e = e; return 0; }
        if (!g_bv_at[e ? 1 - endkeep[e] : endkeep[e]][0])
            { *why = "no narrowing + T pieces declared"; *bad_e = e; return 0; }
        f3[e] = 1;
        g_bvnt_skip[e] = c1;
    }
    /* bvx: 4 = T, diagbv: 5 = DBV, avx32: 6 = box + avenue, 7 = ragged, roadmenu round 4: 9 = bridge (BVB, 1 column) */
    endhi = endtyp[0] == 1 || endtyp[0] == 9 ? 1 : endtyp[0] == 4 || endtyp[0] == 6 ? teew[0] : endtyp[0] >= 5 ? 0 : BV_TAPER;
    endlo = endtyp[1] == 1 || endtyp[1] == 9 ? 1 : endtyp[1] == 4 || endtyp[1] == 6 ? teew[1] : endtyp[1] >= 5 ? 0 : BV_TAPER;
    normlo = sa + endlo;
    normhi = sb - endhi;
    if (normhi < normlo && !(shortrun && normhi == normlo - 1)) { *why = "run too short for its ends"; return 0; }
    for (s = normlo; s <= normhi; s++) ncl += kind[s - sa] == 0;
    if (ncl < BV_MIN_COLS && !shortrun) { *why = "fewer than 3 boulevard columns"; return 0; }
    for (s = sa; s < normlo; s++)
        if (kind[s - sa] && endtyp[1] != 4 && endtyp[1] != 6 && !f3[1])
            { *why = "a junction inside an end region"; *bad_e = 1; return 0; }
    for (s = normhi + 1; s <= sb; s++)
        if (kind[s - sa] && endtyp[0] != 4 && endtyp[0] != 6 && !f3[0])
            { *why = "a junction inside an end region"; *bad_e = 0; return 0; }
    /* task avx32: a road or an avenue crossing may stand next to a cap (the boulevard crosses it and stops one column
       on). Not a boulevard (3 wide): its own run reads the one-column stub as an arm shorter than 2 */
    for (e = 0; e < 2 && !shortrun; e++) {                   /* task avends F2b: a short run has no normal column */
        int s0 = e ? normlo : normhi, st = e ? 1 : -1, wd = 0;
        if (!kind[s0 - sa]) continue;
        if (kind[s0 - sa] & 4)
            for (; s0 + st * wd >= sa && s0 + st * wd <= sb && (kind[s0 + st * wd - sa] & 4); wd++) ;
        if (endtyp[e] != 1 || wd > 2) { *why = "a junction next to an end region"; *bad_e = e; return 0; }
    }
    /* isolated: every ROAD cell 8-touching the run is the run, a junction arm or the road a taper goes on into */
    for (s = sa - 1; s <= sb + 1; s++)
        for (k = -1; k <= 3; k++) {
            int in = s >= sa && s <= sb && k >= 0 && k <= 2, ok;
            if (in || !bv_road(p, s, w0 + k)) continue;
            ok = (s >= sa && s <= sb && k == -1 && (kind[s - sa] & 1)) || (s >= sa && s <= sb && k == 3 && (kind[s - sa] & 2)) ||
                 (s == sb + 1 && endtyp[0] >= 2 && (k == endkeep[0] || ((endtyp[0] == 3 || endtyp[0] == 6) && k == endkeep[0] + 1))) ||
                 (s == sa - 1 && endtyp[1] >= 2 && (k == endkeep[1] || ((endtyp[1] == 3 || endtyp[1] == 6) && k == endkeep[1] + 1))) ||
                 bv_cl(p, s, w0 + k) ||                              /* task diagbv */
                 (s == sb + 1 && endtyp[0] == 7) || (s == sa - 1 && endtyp[1] == 7) ||  /* task avx32: the stock rest */
                 (s == sb + 1 && endtyp[0] == 9 && k >= 0 && k <= 2) ||               /* roadmenu round 4: BVB slopes / */
                 (s == sa - 1 && endtyp[1] == 9 && k >= 0 && k <= 2) ||               /* ramps past the transition */
                 (s == sb + 1 && endtyp[0] == 8 && k >= 0 && k <= 2 && p->dn[0][k] >= 1) ||   /* orthfix BVDIAG */
                 (s == sa - 1 && endtyp[1] == 8 && k >= 0 && k <= 2 && p->dn[1][k] >= 1) ||
                 (s >= sa && s <= sb && (k == -1 || k == 3) && kind[s - sa] == 8 && bv_xbridge(p, s, w0));   /* avunder: the deck */
            if (!ok) { *why = "touches road"; return 0; }
        }
    /* pieces */
    p->n = 0;
    for (e = 0; e < 2; e++) {
        int col, row;
        if (endtyp[e] == 8) {                                /* orthfix BVDIAG: the extra cells up to the band */
            int j;
            for (row = 0; row < 3; row++)
                for (j = 1; j <= p->dn[e][row]; j++) {
                    int sc = e ? sa - j : sb + j;
                    if (row != 1) bv_put(p, sc, w0 + row, g_bv_p[BV_OUTER], row ? 0 : 2);
                    else if (j < p->dn[e][1]) bv_put(p, sc, w0 + 1, g_bv_p[BV_MIDDLE], 0);
                    else bv_put(p, sc, w0 + 1, g_bv_p[BV_NOSE], e ? 2 : 0);
                }
            continue;
        }
        if (endtyp[e] == 9 && p->bvow[e]) {                  /* stream bvdeck: OWB, one-way deck: no merge / squeeze */
            int c = e ? sa : sb, st = e ? -1 : 1, cs;
            bv_put(p, c, w0, g_bv_p[BV_OUTER], 2);
            bv_put(p, c, w0 + 2, g_bv_p[BV_OUTER], 0);
            bv_put(p, c, w0 + 1, g_bv_p[BV_MIDDLE], 0);
            for (cs = c + st; cs != p->bvbr[e]; cs += st) {   /* the slope columns up to the ramps */
                bv_put(p, cs, w0, g_bv_p[BV_OUTER], 2);       /* -> the sloped outer (bvs_map) */
                bv_put(p, cs, w0 + 2, g_bv_p[BV_OUTER], 0);
                bv_put(p, cs, w0 + 1, g_bvbw_m[3] ? g_bvbw_m[3] : g_bv_p[BV_MIDDLE], 0);   /* -> bvbw_map */
            }
            InterlockedIncrement(&g_bv_n_bvbow);
            continue;
        }
        if (endtyp[e] == 9) {                                /* roadmenu round 4: BVB transition column */
            int c = e ? sa : sb;
            bv_put(p, c, w0, g_bvb[e ? 1 : 0], 2);           /* row 0 travels +s: merges at the +s end, splits at -s */
            bv_put(p, c, w0 + 2, g_bvb[e ? 0 : 1], 0);       /* row 2 travels -s */
            bv_put(p, c, w0 + 1, g_bvb[2], e ? 2 : 0);
            continue;
        }
        if (endtyp[e] >= 4) continue;  /* task bvx: the T's box comes with bvx_boxes; diagbv: DBV; avx32: box + avenue */
        if (endtyp[e] == 1) {
            for (row = 0; row < 3; row++)
                bv_put(p, e ? sa : sb, w0 + (e ? 2 - row : row), g_bv_cap[row], e ? 2 : 0);
        } else {
            /* taper (2): canonical kept row 2 - row at the -s end; avenue (3): canonical first row 1 - first */
            WORD *set = endtyp[e] == 2 ? g_bv_tap[e ? 2 - endkeep[e] : endkeep[e]] : g_bv_av[e ? 1 - endkeep[e] : endkeep[e]];
            for (col = 0; col < BV_TAPER; col++)
                for (row = 0; row < 3; row++)
                    bv_put(p, e ? sa + BV_TAPER - 1 - col : sb - BV_TAPER + 1 + col, w0 + (e ? 2 - row : row),
                           f3[e] && col >= 1 ? g_bv_at[e ? 1 - endkeep[e] : endkeep[e]][3 * (col - 1) + row] :
                           set[3 * col + row], e ? 2 : 0);                 /* task avends F3 */
        }
    }
    for (s = normlo; s <= normhi; s++) {
        int kd = kind[s - sa];
        if (!kd) {
            /* the median ends in a nose next to a junction, a cap or a taper; it goes on into an avenue narrowing */
            int hi = (s == normhi && endtyp[0] != 3 && endtyp[0] != 5 && !(endtyp[0] == 8 && p->dn[0][1]) &&
                      !(endtyp[0] == 9 && p->bvow[0])) ||                                  /* stream bvdeck: OWB */
                     (s < sb && kind[s + 1 - sa] && !((kind[s + 1 - sa] & 16) && !bv_dg(p, s + 1, w0 + 1))),
                lo = (s == normlo && endtyp[1] != 3 && endtyp[1] != 5 && !(endtyp[1] == 8 && p->dn[1][1]) &&
                      !(endtyp[1] == 9 && p->bvow[1])) ||                                  /* stream bvdeck: OWB */
                     (s > sa && kind[s - 1 - sa] && !((kind[s - 1 - sa] & 16) && !bv_dg(p, s - 1, w0 + 1)));   /* task diagbv; orthfix BVDIAG: the nose on the extra cells */
            bv_put(p, s, w0, g_bv_p[BV_OUTER], 2);
            bv_put(p, s, w0 + 2, g_bv_p[BV_OUTER], 0);
            bv_put(p, s, w0 + 1, g_bv_p[hi && lo ? BV_NOSE2 : hi || lo ? BV_NOSE : BV_MIDDLE], lo && !hi ? 2 : 0);
        } else if (kd & 4) {                                /* task bvx: the box, below */
        } else if (kd & 16) {                               /* task orthfix BVDIAG: the plain cells of a diagonal span */
            int ph = bv_dg(p, s + 1, w0 + 1), pl = bv_dg(p, s - 1, w0 + 1);
            if (!bv_dg(p, s, w0)) bv_put(p, s, w0, g_bv_p[BV_OUTER], 2);
            if (!bv_dg(p, s, w0 + 2)) bv_put(p, s, w0 + 2, g_bv_p[BV_OUTER], 0);
            if (!bv_dg(p, s, w0 + 1))
                bv_put(p, s, w0 + 1, g_bv_p[ph && pl ? BV_NOSE2 : ph || pl ? BV_NOSE : BV_MIDDLE], pl && !ph ? 2 : 0);
        } else if (kd & 8) {                                /* task orthfix BVXING: the crossing twins */
            DWORD v = rb_at(&p->b, bv_rx(p->axis, s, w0), bv_rz(p->axis, s, w0));
            WORD id = (WORD)(v & 0xffff), b = id < 20000 ? id : g_base[id];
            int st = (int)((v >> 16) & 3), cs = (st - p->axis) & 3;
            WORD i1 = (WORD)(rb_at(&p->b, bv_rx(p->axis, s, w0 + 1), bv_rz(p->axis, s, w0 + 1)) & 0xffff),
                 i2 = (WORD)(rb_at(&p->b, bv_rx(p->axis, s, w0 + 2), bv_rz(p->axis, s, w0 + 2)) & 0xffff);
            WORD f0 = bv_x_fam_of(id), f1 = bv_x_fam_of(i1), f2 = bv_x_fam_of(i2);   /* stream avunder: each cell's own */
            WORD b1 = i1 < 20000 ? i1 : g_base[i1], b2 = i2 < 20000 ? i2 : g_base[i2];      /* family and base */
            bv_put(p, s, w0, bv_x_want_f(b, st, (2 + p->axis + 3) & 3, f0), cs);
            bv_put(p, s, w0 + 1, bv_x_want_f(b1, st, 4, f1), cs);
            bv_put(p, s, w0 + 2, bv_x_want_f(b2, st, (p->axis + 3) & 3, f2), cs);
        } else {
            /* task bvlanes: a T's entry and middle rows carry their own one-way lanes; the T from +w is the T from -w
               turned half a circle */
            WORD jn = kd == 3 || !g_bv_jt[0] ? g_bv_p[BV_JN] : g_bv_jt[0];
            WORD jm = kd == 3 || !g_bv_jt[1] ? g_bv_p[BV_JM] : g_bv_jt[1];
            bv_put(p, s, w0 + 1, jm, kd == 2 && g_bv_jt[1] ? 2 : 0);
            if (kd == 1) { bv_put(p, s, w0, jn, 0); bv_put(p, s, w0 + 2, g_bv_p[BV_JF], 0); }
            else if (kd == 2) { bv_put(p, s, w0, g_bv_p[BV_JF], 2); bv_put(p, s, w0 + 2, jn, 2); }
            else { bv_put(p, s, w0, jn, 0); bv_put(p, s, w0 + 2, jn, 2); }
        }
    }
    if (!bvx_boxes(p, sa, sb, w0, kind, endtyp[1] == 4, endtyp[0] == 4, endtyp[1] == 6 ? 1 + endkeep[1] : 0,
                   endtyp[0] == 6 ? 1 + endkeep[0] : 0))                  /* task bvx, avx32 */
        { *why = corner_e >= 0 ? "a corner box with no declared piece" : "a box cell with no declared piece";
          *bad_e = corner_e; return 0; }                                 /* task orthfix BVCORNER: that end stock */
    bv_obox(p, sa, sb, w0);                                              /* task orthfix BVOBOX */
    return 1;
}

/* task avx32 (orchestrator 2026-10-21): an end the rule cannot build does not take the whole run stock. Its columns stay
   with the stock tiler (cut 1, 2, ... from that end until the run converts), the rest converts, middle boxes included.
   Refusals not about one end (touching road, road 4+ wide, the AVL program rule) still refuse the run; a bad arm (task
   avx32, owner img16: a 2x1 or 1x1 stub beside the run) is about the end nearer to it. -> as bv_run1;
   base[] = the columns already left stock at the +s / -s end (a piece of a split run, bv_parts), cut[] = base + the
   ragged cuts, *why = the first refusal when an end was cut, *sja / *sjb = the bad arm of the first refusal (-1 none).
   Twin: boulevard.runs() fb() */
#define BV_RAG_MAX 12
static int bv_run_fb(BvPass *p, int sa, int w0, int *psb, const char **why, BYTE *kind, const int *base, int *cut,
                     int *sja, int *sjb) {
    int bad, r, round, e, c, sb2, b2;
    const char *why0, *w2;
    cut[0] = base[0]; cut[1] = base[1];
    r = bv_run1(p, sa, w0, psb, why, kind, base[0], base[1], &bad);
    why0 = *why;
    *sja = p->bja; *sjb = p->bjb;
    for (round = 0; round < 4 && !r && bad >= 0; round++) {           /* task avx32 (img16): 4 rounds, cuts grow */
        int cc[2], next = 0;
        e = bad;
        for (c = cut[e] + 1; c <= base[e] + BV_RAG_MAX; c++) {
            cc[0] = cut[0]; cc[1] = cut[1]; cc[e] = c;
            if (*psb - sa + 1 - cc[0] - cc[1] < BV_MIN_RUN) break;
            r = bv_run1(p, sa, w0, &sb2, &w2, kind, cc[0], cc[1], &b2);
            if (r || (b2 >= 0 && b2 != e)) { cut[0] = cc[0]; cut[1] = cc[1]; bad = b2; next = 1; break; }
        }
        if (!next) { r = 0; break; }
    }
    if (!r) { cut[0] = base[0]; cut[1] = base[1]; *why = why0; return 0; }
    *why = (cut[0] != base[0] || cut[1] != base[1]) ? why0 : "";
    return 1;
}

/* task avx32 (owner 2026-10-22, img16 middle split): a run the end cuts cannot save, refused for a bad arm, is split at
   the arm's columns: each side is a run of its own (base cut = the columns from the arm on, so the split ends are
   ragged), tried by bv_run_fb the same way; sides shorter than BV_MIN_RUN stay stock. part() is called for every piece
   that converts, with p->cell / p->n / p->natt holding its cells and cut[] its stock columns at the +s / -s end of the
   whole run sa..*psb; -> the number of pieces. *why = the first refusal (of the whole run). Twin: boulevard.runs() segs */
#define BV_SEG_MAX 16
typedef void (*BvPart)(void *ctx, BvPass *p, int sa, int sb, int w0, const int *cut, const char *why, int split);
static int bv_parts(BvPass *p, int sa, int w0, int *psb, const char **why, BYTE *kind, BvPart part, void *ctx) {
    int seg[BV_SEG_MAX][2], nseg = 1, head = 0, nparts = 0, failed = 0, cut[2], sja, sjb, k;
    const char *w1, *first = "";
    seg[0][0] = seg[0][1] = 0;
    while (head < nseg) {
        int *base = seg[head++];
        int okr = bv_run_fb(p, sa, w0, psb, &w1, kind, base, cut, &sja, &sjb);
        p->ovon = 0;                                       /* task orthfix BVBEND: the cut belongs to that run only */
        if (!okr) {
            if (!failed) first = w1;
            failed = 1;
            if (sja < 0) continue;
            for (k = 0; k < 2; k++) {                       /* the -s side (arm and beyond cut at +s), the +s side */
                int nb0 = k ? base[0] : *psb - sja + 1, nb1 = k ? sjb - sa + 1 : base[1];
                if (*psb - sa + 1 - nb0 - nb1 < BV_MIN_RUN || nseg >= BV_SEG_MAX) continue;
                seg[nseg][0] = nb0; seg[nseg][1] = nb1; nseg++;
            }
            continue;
        }
        if (!failed && !nparts) first = w1;
        part(ctx, p, sa, *psb, w0, cut, failed ? first : w1, failed);
        nparts++;
    }
    *why = first;
    return nparts;
}

/* task avx32: would BV's run rule put one of its pieces on cell (x, z)? bv_run1 on the cells as they stand, the AVL
   band checks taken as passed (geometry only: whatever a pass wrote into an avenue arm before must not change the
   answer). For AVX, which runs before BV: a box whose crossing roads are a boulevard BV builds is BV's, so AVX and BV
   use one definition of a boulevard. Reads a window of BV_TAKES_R cells round (x, z); a run longer than that is cut
   at the window (an end there reads as a cap). */
#define BV_TAKES_R 48
typedef struct { int x, z, hit; } BvTakes;
static void bv_takes_part(void *ctx, BvPass *p, int sa, int sb, int w0, const int *cut, const char *why, int split) {
    BvTakes *t = (BvTakes *)ctx;
    int k;
    (void)sa; (void)sb; (void)w0; (void)cut; (void)why; (void)split;
    for (k = 0; k < p->n && !t->hit; k++) t->hit = p->cell[k].x == t->x && p->cell[k].z == t->z;
}
static int bv_takes(BYTE *mgr, int x, int z) {
    void *lay = *(void **)(mgr + 0x3c);
    int W = (*(int *)(mgr + 0x5c) >> 8) + 1, H = (*(int *)(mgr + 0x60) >> 8) + 1;
    int x0 = x - BV_TAKES_R, z0 = z - BV_TAKES_R, x1 = x + BV_TAKES_R, z1 = z + BV_TAKES_R, axis, k, hit = 0;
    BvTakes T;
    BvPass P;
    BYTE *mem, *kind;
    SIZE_T nbuf;
    if (!g_bv_p[0] || !mgr || W < 4 || H < 4 || W > 4096 || H > 4096) return 0;
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (z1 > H - 1) z1 = H - 1;
    ZeroMemory(&P, sizeof(P));
    P.b.x0 = x0; P.b.z0 = z0; P.b.w = x1 - x0 + 1; P.b.h = z1 - z0 + 1;
    nbuf = (SIZE_T)P.b.w * P.b.h;
    mem = (BYTE *)VirtualAlloc(NULL, nbuf * 4 + DAV_MAX_CELLS * sizeof(BvCell) + BV_MAX_RUN, MEM_COMMIT, PAGE_READWRITE);
    if (!mem) return 0;
    P.b.c = (DWORD *)mem;
    P.cell = (BvCell *)(mem + nbuf * 4);
    kind = (BYTE *)(P.cell + DAV_MAX_CELLS);
    for (k = 0; k < (int)nbuf; k++) P.b.c[k] = rb_read(mgr, lay, x0 + k % P.b.w, z0 + k / P.b.w, W, H);
    g_bv_dry = 1;
    for (axis = 0; axis < 2 && !hit; axis++) {
        int s = axis ? z : x, w = axis ? -x : z, w0;
        P.axis = axis;
        for (w0 = w - 2; w0 <= w && !hit; w0++) {
            const char *why = "";
            int sa = s, sb;
            if (!bv_full(&P, s, w0)) continue;
            for (;;) {                                   /* task orthfix BVXING: back through a crossing span */
                int nx;
                if (s - sa >= BV_MAX_RUN - 1 - BV_XSPAN) break;
                if (bv_full(&P, sa - 1, w0)) sa--;
                else if ((nx = bv_xspan(&P, sa - 1, w0, -1)) > 0) sa -= nx;
                else if ((nx = bv_dspan(&P, sa - 1, w0, -1)) > 0) sa -= nx;   /* task orthfix BVDIAG */
                else break;
            }
            T.x = x; T.z = z; T.hit = 0;
            bv_parts(&P, sa, w0, &sb, &why, kind, bv_takes_part, &T);       /* task avx32: + ragged ends, splits */
            hit = T.hit;
        }
    }
    g_bv_dry = 0;
    VirtualFree(mem, 0, MEM_RELEASE);
    return hit;
}

typedef struct {
    BYTE *mgr; void *lay; int x0, z0, x1, z1, W, H; const char *who; BYTE *keep; int write, border, nruns, nw;
    int sides;                  /* task avslow: the read-window sides a cut run reached (bv_bside bits) */
} BvDecide;

/* task avslow: the read-window sides (1 x0, 2 z0, 4 x1, 8 z1) a cell is on or one in from, 0 none. A run with a cell
   there is cut by the window (the old test, per side) */
static int bv_bside(const BvDecide *d, int cx, int cz) {
    return (cx <= d->x0 + 1 && d->x0 > 0 ? 1 : 0) | (cz <= d->z0 + 1 && d->z0 > 0 ? 2 : 0) |
           (cx >= d->x1 - 1 && d->x1 < d->W - 1 ? 4 : 0) | (cz >= d->z1 - 1 && d->z1 < d->H - 1 ? 8 : 0);
}

/* one converting piece of a run (bv_parts): border check, then keep[] (write 0) or the pieces + log (write 1) */
static void bv_decide_part(void *ctx, BvPass *P, int sa, int sb, int w, const int *cut, const char *why, int split) {
    BvDecide *d = (BvDecide *)ctx;
    int k, nw = 0, axis = P->axis;
    if (cut[0] || cut[1]) {
        /* task avx32: a ragged run whose full extent reaches the read border may be cut by the window, not by its own
           end: the whole-map pass decides it */
        int ec[2], j, hit = 0;
        ec[0] = sa; ec[1] = sb;
        for (j = 0; j < 2; j++)
            for (k = 0; k < 3; k++) hit |= bv_bside(d, bv_rx(axis, ec[j], w + k), bv_rz(axis, ec[j], w + k));
        if (hit) { d->border = 1; d->sides |= hit; return; }                 /* task avslow: + the sides */
        if (d->write && split)
            logf("bv: %s: run axis %d from (%d,%d): split at a bad arm, columns %d..%d convert, the rest of %d..%d left to "
                 "the stock tiler: %s", d->who, axis, bv_rx(axis, sa, w), bv_rz(axis, sa, w), sa + cut[1], sb - cut[0],
                 sa, sb, why);
        else if (d->write)
            logf("bv: %s: run axis %d from (%d,%d): ragged end(s), %d column(s) at +s and %d at -s left to the stock "
                 "tiler: %s", d->who, axis, bv_rx(axis, sa, w), bv_rz(axis, sa, w), cut[0], cut[1], why);
    }
    {                                                /* the run or its ring at the read border: seen cut, not written */
        int sd = 0;
        for (k = 0; k < P->n; k++) sd |= bv_bside(d, P->cell[k].x, P->cell[k].z);
        if (sd) { d->border = 1; d->sides |= sd; return; }                   /* task avslow: + the sides */
    }
    if (!d->write) {
        if (d->keep)
            for (k = 0; k < P->n; k++) d->keep[(P->cell[k].z - d->z0) * P->b.w + (P->cell[k].x - d->x0)] = 1;
        return;
    }
    d->nruns++;
    for (k = 0; k < P->natt; k++) bv_att_add(P->att[k]);                                /* task bvlanes */
    for (k = 0; k < P->n; k++) {
        int cx = P->cell[k].x, cz = P->cell[k].z, pos[3];
        DWORD cur = rb_at(&P->b, cx, cz);
        DWORD want = bv_x_is_piece((WORD)(P->cell[k].want >> 8)) ? P->cell[k].want :          /* task orthfix BVXING */
                     bvbw_is((WORD)(P->cell[k].want >> 8)) ? bvbw_map(d->mgr, cx, cz, P->cell[k].want) :   /* bvdeck */
                     bvs_map(d->mgr, cx, cz, P->cell[k].want, g_bv_p);                  /* task avslope: on a slope */
        if ((((cur & 0xffff) << 8) | ((cur >> 16) & 3)) == want) continue;
        pos[0] = cx << 8; pos[1] = cz << 8; pos[2] = 0;
        ((PFN_Put)(g_rb_m + 0x8919))(d->mgr, 0, d->lay, pos, want, -1, 8, 0);
        nw++;
        bv_dirty(cx, cz);                                                               /* task bvlanes */
    }
    if (nw || !strcmp(d->who, "load"))
        logf("bv: %s: boulevard axis %d, columns %d..%d at row %d, %d cell(s), %d written", d->who, axis, sa, sb, w, P->n,
             nw);
    for (k = 0; k < 2; k++)                                                             /* stream bvdeck: OWB marks */
        if (P->bvbr[k] != BVB_NONE) {
            int j;
            for (j = 0; j < 3; j++) owb_set(bv_rx(axis, P->bvbr[k], w + j), bv_rz(axis, P->bvbr[k], w + j), P->bvow[k]);
        }
    for (k = 0; k < 2; k++)                                                             /* roadmenu round 4: BVB */
        if (P->bvbr[k] != BVB_NONE) {
            int span = bvb_mark(d->mgr, d->lay, d->W, d->H, axis, P->bvbt[k], P->bvbr[k], k ? -1 : 1, w);
            InterlockedIncrement(&g_bv_n_bvb);
            if (nw || !strcmp(d->who, "load"))
                logf("bv: %s: boulevard axis %d row %d: %s end on three bridge ramps (column %d), %s column %d, "
                     "HOP %s", d->who, axis, w, k ? "-s" : "+s", P->bvbr[k],
                     P->bvbt[k] == (k ? sb : sa) ? "capped end (BVBSHORT), cap" : "transition", P->bvbt[k],
                     span ? "marked to the far ramps" : "not marked (no far ramp column)");
            (void)span;
        }
    d->nw += nw;
}

/* task orthfix BVQUAD (2026-11-14, xsect case 63, owner call "option A"): four parallel straight roads side by side
   are TWO avenues side by side, rows w / w+1 and w+2 / w+3, kerbs back to back in the middle. The stock tiler draws
   them as an avenue's outer halves with a grid of crossing boxes between (39 / 43) and no BV run takes them (a
   boulevard is three rows: "road more than 3 wide"). Rule: a run of at least BV_QUAD_MIN columns where exactly four
   rows are road (none beside), no road anywhere round it (a clean end on both sides: every row stops), no cell claimed
   by DBV or Protected. Pieces: the stock avenue, rows w / w+2 11204 state 2 and w+1 / w+3 state 0 (canonical, turned
   with the axis), each end column the stock U-turn pair 11203 (+s end 0 / 1, -s end 3 / 2); AVL, which runs after BV,
   then makes each a one-way avenue like any other. A cell already holding a variant of the wanted base at the wanted
   state (AVL's 21700 / 21701) is left alone, so the two blocks do not undo each other. Junctions on such a run are
   not handled: it stays with the stock tiler. Off: SC3NETMOD_BVQUAD=0. */
#define BV_QUAD_MIN 5                    /* longer than wide, so a 4 x 4 block is not read as either axis */
static int g_bv_quad = -1;
static volatile LONG g_bv_n_quad;
static int bv_quad_on(void) {
    if (g_bv_quad < 0) {
        g_bv_quad = !env_off("SC3NETMOD_BVQUAD");
        logf("bv: four parallel roads as two avenues side by side (orthfix BVQUAD) %s",
             g_bv_quad ? "on" : "off (SC3NETMOD_BVQUAD=0)");
    }
    return g_bv_quad;
}
static int bv_qcol(BvPass *p, int s, int w) {
    int k;
    for (k = 0; k < 4; k++) if (!bv_road(p, s, w + k) || bv_cl(p, s, w + k) || bv_prot(p, s, w + k)) return 0;
    return !bv_road(p, s, w - 1) && !bv_road(p, s, w + 4);
}
static void bv_quads(BvPass *P, BvDecide *d, int axis) {
    int s0 = axis ? d->z0 : d->x0, s1 = axis ? d->z1 : d->x1, wl = axis ? -d->x1 : d->z0, wh = axis ? -d->x0 : d->z1;
    int s, w, sa, sb, k, c;
    if (!bv_quad_on()) return;
    P->axis = axis;
    for (w = wl; w <= wh; w++)
        for (s = s0; s <= s1; s++) {
            int ok = 1, sd = 0, nw = 0;
            if (!bv_qcol(P, s, w) || bv_qcol(P, s - 1, w)) continue;
            for (sa = sb = s; bv_qcol(P, sb + 1, w) && sb - sa < BV_MAX_RUN; sb++) ;
            s = sb;
            if (sb - sa + 1 < BV_QUAD_MIN) continue;
            for (c = sa; c <= sb; c++)                      /* a run at the read border: decided by a wider pass */
                for (k = 0; k < 4; k++) sd |= bv_bside(d, bv_rx(axis, c, w + k), bv_rz(axis, c, w + k));
            if (sd) { d->border = 1; d->sides |= sd; continue; }
            for (k = -1; k <= 4 && ok; k++)                 /* both ends clean: every row stops, nothing beyond */
                if (bv_road(P, sa - 1, w + k) || bv_road(P, sb + 1, w + k)) ok = 0;
            if (!ok) {
                if (d->write)
                    logf("bv: %s: four parallel roads axis %d from (%d,%d), %d column(s) left to the stock tiler: an end "
                         "that is not all four roads stopping (BVQUAD)", d->who, axis, bv_rx(axis, sa, w),
                         bv_rz(axis, sa, w), sb - sa + 1);
                continue;
            }
            if (!d->write) continue;
            for (c = sa; c <= sb; c++)
                for (k = 0; k < 4; k++) {
                    int top = !(k & 1), st, cx = bv_rx(axis, c, w + k), cz = bv_rz(axis, c, w + k), pos[3];
                    DWORD cur = rb_at(&P->b, cx, cz);
                    WORD base, cid = (WORD)(cur & 0xffff);
                    if (c == sb) { base = 11203; st = top ? 0 : 1; }
                    else if (c == sa) { base = 11203; st = top ? 3 : 2; }
                    else { base = 11204; st = top ? 2 : 0; }
                    st = (st + axis) & 3;
                    if ((cid == base || (cid >= 20000 && g_base[cid] == base)) && (int)((cur >> 16) & 3) == st) continue;
                    pos[0] = cx << 8; pos[1] = cz << 8; pos[2] = 0;
                    ((PFN_Put)(g_rb_m + 0x8919))(d->mgr, 0, d->lay, pos, ((DWORD)base << 8) | (DWORD)st, -1, 8, 0);
                    nw++;
                    bv_dirty(cx, cz);
                }
            d->nruns++;
            d->nw += nw;
            InterlockedIncrement(&g_bv_n_quad);
            if (nw || !strcmp(d->who, "load"))
                logf("bv: %s: four parallel roads axis %d, columns %d..%d at row %d -> two avenues side by side "
                     "(BVQUAD), %d written", d->who, axis, sa, sb, w, nw);
        }
}

/* every run of the read window, decided; write = 0: only mark keep[] and find the border; write = 1: put the pieces
   (and log). -> 1 when an accepted run reached the read border (the caller re-runs over the whole map) */
static int bv_decide(BvPass *P, BYTE *mgr, void *lay, int x0, int z0, int x1, int z1, int W, int H, const char *who,
                     BYTE *keep, BYTE *kind, int write, int *pnruns, int *pnw, int *psides) {
    int axis;
    BvDecide d;
    d.mgr = mgr; d.lay = lay; d.x0 = x0; d.z0 = z0; d.x1 = x1; d.z1 = z1; d.W = W; d.H = H; d.who = who; d.keep = keep;
    d.write = write; d.border = 0; d.nruns = 0; d.nw = 0; d.sides = 0;
    for (axis = 0; axis < 2; axis++) {
        int s0 = axis ? z0 : x0, s1 = axis ? z1 : x1, wl = axis ? -x1 : z0, wh = axis ? -x0 : z1, s, w;
        P->axis = axis;
        for (w = wl; w <= wh; w++)
            for (s = s0; s <= s1; s++) {
                const char *why = "";
                int sb;
                if (!bv_full(P, s, w) || bv_full(P, s - 1, w)) continue;
                if (bv_xspan(P, s - 1, w, -1)) continue;     /* task orthfix BVXING: the run began before a crossing */
                if (bv_dspan(P, s - 1, w, -1)) continue;     /* task orthfix BVDIAG: ... or before a diagonal band */
                if (!bv_parts(P, s, w, &sb, &why, kind, bv_decide_part, &d)) {   /* task avx32: + ragged ends, splits */
                    if (!write && sb > s) {              /* task avslow: a refused run holding our pieces, cut */
                        int c, r, sd = 0, ours = 0;
                        for (c = s; c <= sb; c++)
                            for (r = 0; r < 3; r++) {
                                int cx = bv_rx(axis, c, w + r), cz = bv_rz(axis, c, w + r);
                                sd |= bv_bside(&d, cx, cz);
                                ours |= bv_is_piece((WORD)(rb_at(&P->b, cx, cz) & 0xffff));
                            }
                        if (ours) d.sides |= sd;
                    }
                    if (write && *why && sb - s + 1 < 2 * BV_MIN_COLS && env_on("SC3NETMOD_BVDBG"))   /* avends: debug */
                        logf("bv: dbg: %s: run axis %d from (%d,%d), %d column(s) refused: %s", who, axis,
                             bv_rx(axis, s, w), bv_rz(axis, s, w), sb - s + 1, why);
                    if (write && *why && sb - s + 1 >= 2 * BV_MIN_COLS)
                        logf("bv: %s: run axis %d from (%d,%d), %d column(s) left to the stock tiler: %s", who, axis,
                             bv_rx(axis, s, w), bv_rz(axis, s, w), sb - s + 1, why);
                }
            }
        bv_quads(P, &d, axis);                                                   /* task orthfix BVQUAD */
    }
    *pnruns += d.nruns;
    *pnw += d.nw;
    if (psides) *psides = d.sides;                                               /* task avslow */
    return d.border;
}

/* -> 1 when an accepted run reached the read border (the caller re-runs over the whole map).
   task avx32 (img16): decide (keep), revert, re-read, THEN write. Writing first let a revert's stock retile overwrite
   pieces just written (in game: a run cut by a rail crossing, its far side reverted, 4 written columns came back
   stock until the next edit) */
static int g_bv_grow = -1;                       /* task avslow: BVGROW on (SC3NETMOD_BVGROW=0 off), see bv_run */
static volatile LONG g_bv_n_grow, g_bv_n_full;
static int bv_pass(BYTE *mgr, int x0, int z0, int x1, int z1, int W, int H, const char *who, BYTE *keep, int *psides) {
    void *lay = *(void **)(mgr + 0x3c);
    BvPass P;
    BYTE *mem, kind[BV_MAX_RUN];
    SIZE_T nbuf;
    int x, z, border, nruns = 0, nwall = 0, nrev = 0;
    ZeroMemory(&P, sizeof(P));                                           /* task orthfix BVBEND: ovon / xd start clear */
    P.b.x0 = x0; P.b.z0 = z0; P.b.w = x1 - x0 + 1; P.b.h = z1 - z0 + 1;
    nbuf = (SIZE_T)P.b.w * P.b.h;
    mem = (BYTE *)VirtualAlloc(NULL, nbuf * 5 + DAV_MAX_CELLS * sizeof(BvCell), MEM_COMMIT, PAGE_READWRITE);
    if (!mem) return 0;
    P.b.c = (DWORD *)mem;
    P.cell = (BvCell *)(mem + nbuf * 4);
    P.xd = mem + nbuf * 4 + DAV_MAX_CELLS * sizeof(BvCell);                   /* task orthfix BVDIAG */
    for (z = 0; z < P.b.h; z++)
        for (x = 0; x < P.b.w; x++) P.b.c[z * P.b.w + x] = rb_read(mgr, lay, x0 + x, z0 + z, W, H);
    bv_xd_build(&P);
    border = bv_decide(&P, mgr, lay, x0, z0, x1, z1, W, H, who, keep, kind, 0, &nruns, &nwall, psides);
    if (psides && g_bv_grow) {                       /* task avslow: a cut run: no revert, no write, the caller grows */
        int sd;
        for (z = z0; z <= z1; z++)                   /* + any boulevard piece on the border ring */
            for (x = x0; x <= x1; x++) {
                BvDecide rd;
                rd.x0 = x0; rd.z0 = z0; rd.x1 = x1; rd.z1 = z1; rd.W = W; rd.H = H;
                sd = bv_bside(&rd, x, z);
                if (sd & ~*psides) {
                    DWORD v = rb_at(&P.b, x, z);
                    if (v && bv_is_piece((WORD)(v & 0xffff))) *psides |= sd;
                }
                if (!sd && x1 - 2 > x) x = x1 - 2;   /* the inside of the row holds no ring cell */
            }
        if (*psides) {
            VirtualFree(mem, 0, MEM_RELEASE);
            return 1;
        }
    }
    /* boulevard pieces (one cell in from the read border) that no run kept: back to stock */
    if (keep)
        for (z = z0 + 1; z < z1; z++)
            for (x = x0 + 1; x < x1; x++) {
                DWORD v = rb_at(&P.b, x, z);
                int rect[6];
                if (!v || !bv_is_piece((WORD)(v & 0xffff)) || keep[(z - z0) * P.b.w + (x - x0)]) continue;
                if (bv_x_is_piece((WORD)(v & 0xffff))) {     /* task orthfix BVXING: Protected, a retile keeps it */
                    int pos[3];
                    WORD fb = g_bv_x[g_bv_xix[v & 0xffff] - 1].fam, back = fb ? fb : g_base[v & 0xffff];   /* stream avunder: C */
                    pos[0] = x << 8; pos[1] = z << 8; pos[2] = 0;
                    ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, ((DWORD)back << 8) | ((v >> 16) & 3), -1, 8, 0);
                    nrev++;
                    bv_dirty(x, z);
                    logf("bv: %s: (%d,%d) crossing twin %lu no longer in a run -> %s %u", who, x, z, v & 0xffff,
                         fb ? "two-way crossing" : "base", back);
                    continue;
                }
                rect[0] = x << 8; rect[1] = z << 8; rect[2] = 0; rect[3] = x << 8; rect[4] = z << 8; rect[5] = 0;
                ((PFN_Retile)VT(mgr, 0xb0))(mgr, 0, rect, 3);
                nrev++;
                bv_dirty(x, z);                                                         /* task bvlanes */
                logf("bv: %s: (%d,%d) boulevard piece %lu no longer in a run -> stock retile", who, x, z, v & 0xffff);
            }
    if (nrev) {                                      /* task avx32: the retiles may have changed cells: read again */
        for (z = 0; z < P.b.h; z++)
            for (x = 0; x < P.b.w; x++) P.b.c[z * P.b.w + x] = rb_read(mgr, lay, x0 + x, z0 + z, W, H);
        bv_xd_build(&P);                                                         /* task orthfix BVDIAG */
    }
    bv_decide(&P, mgr, lay, x0, z0, x1, z1, W, H, who, NULL, kind, 1, &nruns, &nwall, NULL);
    VirtualFree(mem, 0, MEM_RELEASE);
    InterlockedExchangeAdd(&g_bv_n_runs, nruns);
    InterlockedExchangeAdd(&g_bv_n_cells, nwall);
    InterlockedExchangeAdd(&g_bv_n_rev, nrev);
    return border;
}

/* task avslow (BVGROW, owner 2026-10-30 "placing road after a 3-lane avenue takes much longer"): the edit box + M is
   read; a boulevard run cut by that window used to cost, on every edit near a long boulevard, a stock retile of each
   cut cell in the window (~8.5 ms each) and then a whole-map bv_pass (~0.4-0.5 s on a 1024 map) that wrote the same
   pieces back. Now a pass that finds a cut run writes nothing (bv_pass with psides), and the window grows only on the
   sides a cut run reached (an accepted run at the border, a refused run holding boulevard pieces at the border, or a
   boulevard piece on the border ring), by 64 cells and then doubling, until no run is cut (the whole map last). The
   pass that writes sees every run touching the window whole, as the whole-map pass did. A refused cut run used to get
   its pieces reverted with no whole-map pass at all (avdiagbreak's DAV case, same code shape here).
   Off: SC3NETMOD_BVGROW=0 (old way). */
static LONG g_bv_davmark;                         /* task orthfix BVDIAG: DAV's written + reverted cells after bv_run */
static void bv_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    int W = (*(int *)(mgr + 0x5c) >> 8) + 1, H = (*(int *)(mgr + 0x60) >> 8) + 1, M = 24, full, sides = 0, step = 64;
    int round;
    BYTE *keep;
    if (!g_bv_p[0] || W < 4 || H < 4 || W > 4096 || H > 4096) return;
    g_bv_inload = who && !strcmp(who, "load");                                     /* roadmenu round 4: BVB load rule */
    if (g_bv_grow < 0) {
        g_bv_grow = !env_off("SC3NETMOD_BVGROW");
        logf("bv: BVGROW %s (SC3NETMOD_BVGROW)", g_bv_grow ? "on" : "off");
    }
    x0 -= M; z0 -= M; x1 += M; z1 += M;
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (z1 > H - 1) z1 = H - 1;
    for (round = 0; ; round++) {
        full = x0 == 0 && z0 == 0 && x1 == W - 1 && z1 == H - 1;
        keep = (BYTE *)VirtualAlloc(NULL, (SIZE_T)(x1 - x0 + 1) * (z1 - z0 + 1), MEM_COMMIT, PAGE_READWRITE);
        if (!keep) return;
        if (!bv_pass(mgr, x0, z0, x1, z1, W, H, who, keep, full ? NULL : &sides) || full) break;
        VirtualFree(keep, 0, MEM_RELEASE);
        if (!g_bv_grow) {                                                    /* the old way */
            logf("bv: %s: a boulevard reached the read border - whole-map pass", who);
            x0 = 0; z0 = 0; x1 = W - 1; z1 = H - 1;
            continue;
        }
        if (!sides) sides = 15;                                              /* never: a cut run names its side */
        if (sides & 1) x0 = max(0, x0 - step);
        if (sides & 2) z0 = max(0, z0 - step);
        if (sides & 4) x1 = min(W - 1, x1 + step);
        if (sides & 8) z1 = min(H - 1, z1 + step);
        step *= 2;
        InterlockedIncrement(&g_bv_n_grow);
        if (x0 == 0 && z0 == 0 && x1 == W - 1 && z1 == H - 1) InterlockedIncrement(&g_bv_n_full);
        if (round < 12)
            logf("bv: %s: a boulevard reached the read border (side%s%s%s%s) - window grown to (%d,%d)-(%d,%d)", who,
                 sides & 1 ? " x-" : "", sides & 2 ? " z-" : "", sides & 4 ? " x+" : "", sides & 8 ? " z+" : "", x0, z0,
                 x1, z1);
    }
    VirtualFree(keep, 0, MEM_RELEASE);
    g_bv_davmark = g_dav_n_cells + g_dav_n_rev;                                    /* task orthfix BVDIAG */
}

/* task bvlanes: AVL_POST_BV (see bv_dirty above). -> 1 with rbox = the box AVL must re-decide */
static int bv_post_avl(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who, int *rbox) {
    int W = (*(int *)(mgr + 0x5c) >> 8) + 1, H = (*(int *)(mgr + 0x60) >> 8) + 1, k, n0 = g_bv_natt;
    void *lay = *(void **)(mgr + 0x3c);
    static int redo[BV_ATT_MAX][2];
    int nredo = 0;
    if (!g_bv_p[0]) return 0;
    /* task orthfix BVDIAG: DAV's post-AVL pass (slot AVL_POST_DAV, just before this one) wrote or reverted diagonal
       cells after BV decided this edit (a diagonal it judges against AVL's band map, e.g. a band bending into or leaving
       a boulevard): BV decides the window again, so a run that meets the diagonal sees its final cells */
    if (bv_diag_on() && g_dav_n_cells + g_dav_n_rev != g_bv_davmark) {
        static volatile LONG nlog;
        if (InterlockedIncrement(&nlog) <= 20)
            logf("bv: %s: diagonal cells changed after BV (DAV post-AVL pass) - boulevards re-decided (BVDIAG)", who);
        bv_run(mgr, x0, z0, x1, z1, who);
    }
    for (k = n0 - 1; k >= 0; k--) {                 /* only the entries there at entry (bv_run below adds new ones) */
        int *a = g_bv_att[k];
        DWORD v = rb_read(mgr, lay, a[0], a[1], W, H);
        if (!v || !bv_is_piece((WORD)(v & 0xffff))) { memcpy(a, g_bv_att[--g_bv_natt], sizeof g_bv_att[0]); continue; }
        if (avl_dir(a[2], a[3]) >= 0) continue;
        if (avl_band_ok(a[2], a[3], a[4])) { bv_dirty(a[2], a[3]); continue; }   /* it would convert: AVL decides it */
        logf("bv: %s: post-avl: the avenue at (%d,%d) would stay two-way - re-deciding the boulevard at (%d,%d)", who,
             a[2], a[3], a[0], a[1]);
        redo[nredo][0] = a[0]; redo[nredo][1] = a[1]; nredo++;
        memcpy(a, g_bv_att[--g_bv_natt], sizeof g_bv_att[0]);
    }
    for (k = 0; k < nredo; k++) bv_run(mgr, redo[k][0], redo[k][1], redo[k][0], redo[k][1], who);   /* -> stock */
    if (g_bv_dirty[2] < g_bv_dirty[0]) return 0;
    memcpy(rbox, g_bv_dirty, sizeof g_bv_dirty);
    g_bv_dirty[0] = g_bv_dirty[1] = 0x7fffffff;
    g_bv_dirty[2] = g_bv_dirty[3] = -1;
    return 1;
}

static void bv_stats(void) {
    static LONG last;
    LONG n = g_bv_n_runs + g_bv_n_cells + g_bv_n_rev + g_bv_n_grow;
    if (!g_bv_p[0] || n == last) return;
    last = n;
    logf("stats: bv runs seen=%ld, cells written=%ld, cells reverted=%ld, windows grown=%ld (to the whole map %ld)",
         g_bv_n_runs, g_bv_n_cells, g_bv_n_rev, g_bv_n_grow, g_bv_n_full);                 /* task avslow */
}
