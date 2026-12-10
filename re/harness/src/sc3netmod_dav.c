/* sc3netmod_dav.c - the DAV block of sc3netmod.dll (task diagave, 2026-10-17): automatic diagonal avenues.
 * #included by sc3netmod.c after the RBT block, whose retile-pass and city-load hooks it shares (rb_pass / rb_load
 * call dav_run when `dav` lines were read). Offline twin, rule, art and lanes: re/tools/netmod/diagave.py; evidence
 * verify/diagave/.
 *
 * Two diagonal road drags JOINED side by side (the second one cell over) become one avenue. Stock diagonal 35 draws
 * only the road half of its cell, so in a band of three cells per row the middle cell holds the inner halves of both
 * roads. A package declares its middle pieces, one `dav <piece> <a> <b> <delta>` line each (netpack manifest
 * "auto_diagonal_avenues"): ROAD variants drawn as stock piece <a> (35 / 18004 / 1999) at the cell's state plus stock
 * piece <b> at state + delta, with both pieces' lanes.
 *  band row  (down-right axis) ROAD cells (a..a+2, z), no ROAD at (a-1, z) and (a+3, z); the other axis is the same
 *            with x mirrored
 *  band      a chain of band rows, each the next row's left - 1, at least DAV_MIN_ROWS rows, plus the rows above and
 *            below it that still hold ROAD at d 0..2 (the drags' ends); d = x - row left
 *  split     staircase A = d 0,1 and B = d 1,2 in band rows; in end rows d 0 is A, d 2 is B, d 1 is A, B or both:
 *            the choice with the fewest "both", then the fewest against the end's preference (top A, bottom B), that
 *            keeps every cell of both staircases a lone-staircase mask (g_dav_lone, measured with tiler.py)
 *  isolated  no other ROAD cell touches the band (8 neighbours); junctions are later work
 *  piece     a cell of one staircase gets that lone piece; a cell of both gets the declared middle piece for
 *            (A's piece, B's piece, B state - A state), in A's state. A combination nobody declared: band left alone.
 * Write = the game's piece writer FUN_10008919 per cell (as RBT). Revert: a middle piece that is no longer in a band
 * gets the rect retile FUN_100151f1 (the variants are not Protected), so the stock tiler re-places it.
 * Save: the middle pieces save as 4-way 43 (rb_save_id): stock 35 would show only one of the two roads, 43 keeps the
 * road continuous in a game without the mod (the stock ladder look). Off: SC3NETMOD_DAV=0.
 * Ends of a band (2026-10-17):
 *  merge     one staircase's two cells go on alone for two rows: its next DAV_MERGE_ROWS rows join the band, the row
 *            after is path (in the masks, not written), and the `davm` case table puts the taper pieces in
 *  bend      the band goes on as two parallel straight roads (stock avenue 11204), along x or along z: the straight
 *            cells are path, two virtual rows of both staircases past the end make the end cells middle-of-band
 *            pieces. The carriageways' edges meet the straight avenue's on one cell line, so no new art is needed.
 */

#define DAV_MIN_ROWS 3
#define DAV_MAX_CELLS 8192
#define DAV_MAX_AMB 6
#define DAV_MAX_MID 16

typedef struct { WORD piece, a, b; BYTE delta; } DavMid;
static DavMid g_dav_mid[DAV_MAX_MID];
static int g_dav_nmid;                         /* g_dav_nmid > 0: DAV declared (g_dav_inner[0] mirrors it for rbt.c) */
static DWORD g_dav_lone[256];                 /* own mask -> (piece << 8 | state) + 1, 0 = not a lone mask */
static volatile LONG g_dav_n_bands, g_dav_n_cells, g_dav_n_rev;
static const signed char DAV_DIR[8][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, -1 }, { 1, -1 }, { 1, 1 },
                                           { -1, 1 } };            /* mask bit k, tiler.py:41 */

static void dav_line(const char *path, const char *line) {
    unsigned long v, a, b, d;
    int k;
    /* b == 0: the OUTER piece (a = 35, delta 0), placed on a one-road 35 cell with the other road beside it */
    if (sscanf(line + 4, "%lu %lu %lu %lu", &v, &a, &b, &d) != 4 || !v || v > 0xffff || d > 3 ||
        (a != 35 && a != 18004 && a != 1999) || (b != 0 && b != 35 && b != 18004 && b != 1999) ||
        (b == 0 && (a != 35 || d != 0)) || g_base[v] != (WORD)a) {
        logf("### dav: %s: bad line or piece not a variant of its first stock piece: '%s'", path, line);
        return;
    }
    for (k = 0; k < g_dav_nmid; k++)
        if (g_dav_mid[k].a == a && g_dav_mid[k].b == b && g_dav_mid[k].delta == d) {
            logf("### dav: %s: middle (%lu,%lu,%lu) already declared as %u - ignored", path, a, b, d, g_dav_mid[k].piece);
            return;
        }
    if (g_dav_nmid >= DAV_MAX_MID) { logf("### dav: %s: too many middle pieces - ignored", path); return; }
    g_dav_mid[g_dav_nmid].piece = (WORD)v; g_dav_mid[g_dav_nmid].a = (WORD)a; g_dav_mid[g_dav_nmid].b = (WORD)b;
    g_dav_mid[g_dav_nmid].delta = (BYTE)d;
    g_dav_nmid++;
    g_dav_inner[0] = g_dav_mid[0].piece;
    logf("dav: %s: middle piece %lu = %lu + %lu (state + %lu)", path, v, a, b, d);
}

static void dav_init_table(void) {
    /* lone staircase of 3+ steps, stock rules (verify/diagave/RESULTS.md, diagave.py LONE) */
    static const WORD t[20][3] = {
        { 17, 18004, 2 }, { 18, 1999, 2 }, { 22, 35, 2 }, { 25, 35, 0 }, { 34, 18004, 3 }, { 35, 35, 1 },
        { 36, 1999, 3 }, { 44, 35, 3 }, { 68, 18004, 0 }, { 70, 35, 2 }, { 72, 1999, 0 }, { 73, 35, 0 },
        { 86, 35, 2 }, { 89, 35, 0 }, { 129, 1999, 1 }, { 131, 35, 1 }, { 136, 18004, 1 }, { 140, 35, 3 },
        { 163, 35, 1 }, { 172, 35, 3 } };
    int k;
    for (k = 0; k < 20; k++) g_dav_lone[t[k][0]] = (((DWORD)t[k][1] << 8) | t[k][2]) + 1;
}

static int dav_is_junc(WORD id);
static int dav_is_mrg(WORD id);
static int dav_is_s43(WORD id);

static int dav_is_x(WORD id);
static void davrj_mask(RbBuf *b);                                                   /* task diagfix 80: DAVRAMPJ */
static int davrj_keeps(DWORD cur, DWORD want);
static void davrj_post(BYTE *mgr, void *lay, int x0, int z0, int x1, int z1, int W, int H, const char *who);

/* task avdiag (avenue lane rework, verify/avdiag/PLAN.md): one-way lane roles. Every DAV piece carries one-way lanes
   (right-hand, two lanes per carriageway); the writer places three role variants on top of the band's pieces:
     `davu <a> <b>`  the middle piece 20500 as the LAST middle cell of a free end carries the two-lane U-turn: piece a
                     at the end toward -t, b toward +t (axis 0; axis 1 swapped: the corner the U-turn wraps, in 20500's
                     own frame); both save as 43
     `davn <p> <v>`  a lone / outer piece p in a cell past that U-turn: v (no lanes, p's art, saved as p's base)
     `davt <p> <v>`  junction piece p whose road arrives from one side only (a T touching one carriageway): v
     `davo <p> <v>`  a median opening (any davo line turns it on): a road meeting one carriageway goes on across the
                     median and stops at the far carriageway's outer curb (far cell: a junction piece with that curb);
                     the near cell's piece p (20510 / 20511) and the median cell's (20512 / 20513) become v. Without
                     davo lines that road is a T on the near carriageway (davt). Twin: diagave.OPENING
   And a diagonal avenue that bends into, or crosses, a straight avenue converts only when avcore's AVL would convert
   that straight band (avl_band_ok, before writing; avl_dir in the post-AVL put-back, AVENUE_LANES.md 5). */
#define DAV_MAX_ROLE 16
#define DAV_MAX_OPN 32
static WORD g_dav_u[2];
static WORD g_dav_n[DAV_MAX_ROLE][2], g_dav_t[DAV_MAX_ROLE][2], g_dav_o[DAV_MAX_ROLE][2];
static int g_dav_nn, g_dav_nt, g_dav_no;
static int g_dav_post;                          /* 1 while the post-AVL put-back pass runs: avl_dir, not avl_band_ok */
static volatile LONG g_dav_n_avl;               /* bands left to the stock tiler: the straight avenue stays two-way */
static int avl_band_ok(int x, int z, int away);                     /* sc3netmod_avl.c (included after this file) */
static int avl_dir(int x, int z);
static int avl_post_set(int slot, int (*f)(BYTE *, int, int, int, int, const char *, int *));
static int dav_post(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who, int *rbox);
static int g_dav_probe, g_dav_pq[2], g_dav_pr;   /* dav_band_ok: a dry pass, the band through cell pq, its verdict */

static void dav_oline(const char *path, const char *line) {      /* davu / davn / davt / davo */
    unsigned long a, b;
    char k = line[3];
    if (sscanf(line + 5, "%lu %lu", &a, &b) != 2 || !a || !b || a > 0xffff || b > 0xffff) {
        logf("### dav: %s: bad one-way role line '%s'", path, line);
        return;
    }
    if (k == 'u') { g_dav_u[0] = (WORD)a; g_dav_u[1] = (WORD)b; }
    else if (k == 'n' && g_dav_nn < DAV_MAX_ROLE) { g_dav_n[g_dav_nn][0] = (WORD)a; g_dav_n[g_dav_nn][1] = (WORD)b; g_dav_nn++; }
    else if (k == 't' && g_dav_nt < DAV_MAX_ROLE) { g_dav_t[g_dav_nt][0] = (WORD)a; g_dav_t[g_dav_nt][1] = (WORD)b; g_dav_nt++; }
    else if (k == 'o' && g_dav_no < DAV_MAX_ROLE) { g_dav_o[g_dav_no][0] = (WORD)a; g_dav_o[g_dav_no][1] = (WORD)b; g_dav_no++; }
    else { logf("### dav: %s: too many role lines - '%s' ignored", path, line); return; }
    avl_post_set(0 /* AVL_POST_DAV */, dav_post);
    logf("dav: %s: one-way role %c %lu -> %lu", path, k, a, b);
}

static WORD dav_role(WORD (*t)[2], int n, WORD p) {
    int k;
    for (k = 0; k < n; k++) if (t[k][0] == p) return t[k][1];
    return 0;
}

static int dav_is_role(WORD id) {
    int k;
    if (id && (id == g_dav_u[0] || id == g_dav_u[1])) return 1;
    for (k = 0; k < g_dav_nn; k++) if (g_dav_n[k][1] == id) return 1;
    for (k = 0; k < g_dav_nt; k++) if (g_dav_t[k][1] == id) return 1;
    for (k = 0; k < g_dav_no; k++) if (g_dav_o[k][1] == id) return 1;
    return 0;
}

/* task avsweep (owner sweep 2026-12-05, xsect 59 "staggered end"): DAVSQEND. Both drags of a diagonal avenue stop on
 * the same row, so the band ends on that row's three cells: the outer cell of one carriageway (20505), the middle cell
 * where one carriageway caps and the other goes on (20501 / 20502) and the far cell holding the other's cap (18004, or
 * 21803 past the U-turn). A row is a slant across the band (x + z is the band's length), so the stock caps leave the
 * two carriageways ending half a cell apart. A package declares a SQUARED-END twin per piece of that row,
 * `davq <twin> <piece>` (netpack key avenue_lines): same base, lanes and save as <piece>, art cut square across the
 * band (re/tools/netmod/davsq_paint.py). The writer puts the twins on an even free end (no bend, crossing, junction,
 * merge; no band cell past that row) and keeps each cell's state. Twins count as avenue pieces (dav_is_mid) and save as
 * their piece. Off: SC3NETMOD_DAVSQEND=0 (the stock caps, as before). */
static WORD g_davq_t[65536];                    /* piece -> its squared-end twin, 0 none */
static WORD g_davq_p[65536];                    /* twin -> its piece, 0 not a twin */
static int g_davq_n, g_davq_on = -1;
static volatile LONG g_dav_n_sq;

static void dav_qline(const char *path, const char *line) {
    unsigned long v, a;
    if (sscanf(line + 5, "%lu %lu", &v, &a) != 2 || !v || v > 0xffff || !a || a > 0xffff || v == a || !g_base[v] ||
        g_base[v] != g_base[a] || g_davq_p[a]) {
        logf("### dav: %s: bad squared-end twin line (not a variant of the piece's base): '%s'", path, line);
        return;
    }
    g_davq_t[a] = (WORD)v; g_davq_p[v] = (WORD)a; g_davq_n++;
    logf("dav: %s: squared-end twin %lu of %lu", path, v, a);
}

static int davq_on(void) {
    if (g_davq_on < 0) {
        g_davq_on = !env_off("SC3NETMOD_DAVSQEND");
        logf("dav: DAVSQEND %s (%d squared-end twin(s), SC3NETMOD_DAVSQEND)", g_davq_on ? "on" : "off", g_davq_n);
    }
    return g_davq_on && g_davq_n;
}

/* task avsweep (avjunc2 side finding, xsect case 15): DAVSTUBKEEP. DAVBENDSTUB writes its stub piece (22435 / 22441) on
 * a lone road cell in a 135-degree bend's inner corner. On the next pass that cell is DAVTOUCH-masked, so it goes to the
 * "a stub the write made" check, which skipped any cell already holding an avenue piece (dav_is_mid: the stub piece is a
 * merge piece) without marking it kept. The revert then read it as `avenue piece 22435 no longer in a band -> stock
 * retile`, the pass after wrote it again, and every edit near the bend ended with `avl: edit: post hooks still asking
 * after 4 re-runs - stopped`. Now a stub cell that already holds its stub piece and is still lone is kept (no write).
 * Off: SC3NETMOD_DAVSTUBKEEP=0 (the flip, as before). */
static int g_dav_stubkeep = -1;
static volatile LONG g_dav_n_stubkeep;

static int dav_stubkeep_on(void) {
    if (g_dav_stubkeep < 0) {
        g_dav_stubkeep = !env_off("SC3NETMOD_DAVSTUBKEEP");
        logf("dav: DAVSTUBKEEP %s (a bend stub that holds its piece stays, SC3NETMOD_DAVSTUBKEEP)",
             g_dav_stubkeep ? "on" : "off");
    }
    return g_dav_stubkeep;
}

static int dav_is_mid(WORD id) {                 /* any avenue piece: middle, outer, junction, merge or crossing */
    int k;
    if (g_davq_p[id]) return 1;                                                     /* task avsweep: DAVSQEND twins */
    for (k = 0; k < g_dav_nmid; k++) if (g_dav_mid[k].piece == id) return 1;
    return dav_is_junc(id) || dav_is_mrg(id) || dav_is_x(id) || dav_is_role(id);     /* task avdiag: roles */
}

/* save as 43: a cell holding both roads (stock 35 draws one); the OUTER piece (b == 0) saves as its base 35; merge
   pieces as their `davs` lines say */
static WORD dav_twin_piece(WORD id);

static int dav_save_43(WORD id) {
    int k;
    if (dav_twin_piece(id)) id = dav_twin_piece(id);                                 /* task avrbtchain: DAVTWO */
    if (g_davq_p[id]) id = g_davq_p[id];                                            /* task avsweep: DAVSQEND */
    for (k = 0; k < g_dav_nmid; k++) if (g_dav_mid[k].piece == id) return g_dav_mid[k].b != 0;
    if (id && (id == g_dav_u[0] || id == g_dav_u[1])) return 1;                     /* task avdiag: 20500's U-turns */
    return dav_is_s43(id);
}

static WORD dav_mid_of(WORD a, WORD b, int delta) {
    int k;
    for (k = 0; k < g_dav_nmid; k++)
        if (g_dav_mid[k].a == a && g_dav_mid[k].b == b && g_dav_mid[k].delta == delta) return g_dav_mid[k].piece;
    return 0;
}

/* task avrbtchain (owner 2026-10-31 "This is not turning into an avenue", call A 2026-11-01): DAVTWO, the diagonal
 * avenue LOOK on a band whose only refusal is "the straight avenue it bends into stays two-way". Without it that band
 * stays the stock 43/11203 ladder, which draws as a chain of circles. A package declares a two-way twin per middle
 * piece, `davw <twin> <piece>` (netpack key avenue_lines): same base and art as <piece>, the pre-avdiag two-way lanes
 * (the union of the two stock roads' lanes; the outer piece's twin has none, so stock 35's). Such a band (no junction,
 * arm, stub, merge, crossing or touching road: those stay as today) is written with the lone stock pieces and the
 * twins, without the one-way roles (U-turn ends, no-lane cells). Readers see the twin's own id, so AVL does not count
 * it as an avlj join and a straight band ending on it stays two-way too: the whole group is two-way. Twins save like
 * their piece (43 for a cell of both roads). Off: SC3NETMOD_DAVTWO=0 (the ladder, as before). */
static WORD g_davw_t[DAV_MAX_MID];              /* g_dav_mid[k]'s twin, 0 none */
static WORD g_davw_p[DAV_MAX_MID];              /* the piece of `davw` line k, kept until both tables are read */
static WORD g_davw_w[DAV_MAX_MID];
static int g_davw_n, g_dav_two = -1;
static volatile LONG g_dav_n_two, g_dav_n_two_cells;
static int g_dav_sask, g_dav_sbox[4];            /* post-AVL: one-way straights a DAVTWO band bends into */

static void dav_wline(const char *path, const char *line) {
    unsigned long v, a;
    if (sscanf(line + 5, "%lu %lu", &v, &a) != 2 || !v || v > 0xffff || !a || a > 0xffff || v == a || !g_base[v] ||
        g_base[v] != g_base[a] || g_davw_n >= DAV_MAX_MID) {
        logf("### dav: %s: bad two-way twin line (not a variant of the piece's base, or too many): '%s'", path, line);
        return;
    }
    g_davw_w[g_davw_n] = (WORD)v; g_davw_p[g_davw_n] = (WORD)a; g_davw_n++;
    logf("dav: %s: two-way twin %lu = the look of %lu on base %u", path, v, a, g_base[v]);
}

static WORD dav_twin_of(WORD piece) {           /* the middle piece's two-way twin, 0 none */
    int k, j;
    for (k = 0; k < g_dav_nmid; k++)
        if (g_dav_mid[k].piece == piece) {
            if (!g_davw_t[k])
                for (j = 0; j < g_davw_n; j++) if (g_davw_p[j] == piece) g_davw_t[k] = g_davw_w[j];
            return g_davw_t[k];
        }
    return 0;
}

static WORD dav_twin_piece(WORD id) {           /* a twin -> its middle piece, else 0 */
    int j;
    for (j = 0; id && j < g_davw_n; j++) if (g_davw_w[j] == id) return g_davw_p[j];
    return 0;
}

static int dav_two_on(void) {
    if (g_dav_two < 0) {
        g_dav_two = !env_off("SC3NETMOD_DAVTWO");
        logf("dav: DAVTWO %s (%d two-way twin(s), SC3NETMOD_DAVTWO)", g_dav_two ? "on" : "off", g_davw_n);
    }
    return g_dav_two && g_davw_n;
}

static int dav_is_mid_or_twin(WORD id) { return dav_is_mid(id) || dav_twin_piece(id) != 0; }   /* the revert pass */

/* task diagfix (round 2026-11-14b milestone 4, xsect 39 / 41: 438 revert lines over the sweep): DAVBVBEND. A diagonal
 * avenue that bends into a straight BOULEVARD (BV's pieces, one-way since bvlanes) was judged two ways in one edit: the
 * main pass asks avl_band_ok, which only knows avenues and says no, so the band was refused and its 21 cells reverted
 * (`(160,68) avenue piece 20505 no longer in a band -> stock retile`); the post-AVL pass asks avl_dir, whose map holds
 * BV's one-way cells, says yes, and wrote the 21 cells back (`kept: 7 touching road cell(s) ... 21 written`). Every
 * later edit anywhere in the window did both again, and BV, reading the junction cells half way through, flipped too
 * (41's boulevard arm ended as stock 11204). Now (1) the main pass also accepts a bend whose straight cell holds a BV
 * piece that AVL's kept map calls one-way (the post pass's own test), and (2) DAV never writes over a BV piece (the
 * cells both bands hold stay BV's, as the post pass left them). Off: SC3NETMOD_DAVBVBEND=0. */
static int bv_is_piece(WORD id);                                       /* sc3netmod_bv.c (included after this file) */

/* task diagfix (round 2026-11-14b, xsect 27 / 28 yellow): DAVXAVL. A diagonal avenue crossing a straight avenue writes
 * the crossing template, whose cells on the straight avenue beside the box are stock 11204 (davxw lines). AVL then turns
 * that straight band one-way (21700 ...), and DAV's post-AVL pass, which runs after AVL, wrote the template's 11204 back
 * over AVL's pieces: case 27 ended with x 118..120 one-way and 121..122 stock two-way, the yellow centre line up to the
 * box. Now a template cell that wants 11204 keeps an AVL piece that is a variant of 11204 at the same state.
 * Off: SC3NETMOD_DAVXAVL=0. */
static int avl_own(WORD id);                                           /* sc3netmod_avl.c */
static int g_dav_xavl = -1;
static volatile LONG g_dav_n_xavl;
static int dav_xavl_keep(DWORD want, DWORD cur) {
    WORD id = (WORD)(cur & 0xffff);
    if (!cur || (want >> 8) != 11204 || g_base[id] != 11204 || ((cur >> 16) & 3) != (want & 3)) return 0;
    if (g_dav_xavl < 0) {
        g_dav_xavl = !env_off("SC3NETMOD_DAVXAVL");
        logf("dav: DAVXAVL %s (crossing cells keep AVL's one-way 11204 variants, SC3NETMOD_DAVXAVL)",
             g_dav_xavl ? "on" : "off");
    }
    return g_dav_xavl && avl_own(id);
}
/* task avjunc (round 2026-12-10, owner item 4 "changes when creating a road that's not touching"): DAVKEEP. The main
 * pass runs BEFORE AVX / BV / AVL and asks avl_band_ok() whether the straight avenue a band crosses or bends into
 * converts. avl_band_ok() reads the grid as it stands, so when the same edit puts a stock road crossing on that straight
 * avenue far away (AVX writes its box there later in this pass), the answer is "two-way" for a band nothing touched.
 * DAV then reverted the whole diagonal (a 30-row band, 90 cells, 19 rows from the edit, verify/avjunc/RESULTS.md), AVL
 * found the crossing gone and refused the straight bands on both sides, and the post-AVL pass agreed with AVL. Now a
 * band whose cells already hold exactly what DAV would write is kept in the main pass when that prediction is the only
 * refusal; the post-AVL pass (avl_dir, AVL's real decision after every block wrote) still reverts it if the straight
 * avenue really stays two-way. A band the edit changed is judged as before. Off: SC3NETMOD_DAVKEEP=0. */
static int g_dav_keep = -1;
static volatile LONG g_dav_n_keep;
static int dav_keep_on(void) {
    if (g_dav_keep < 0) {
        g_dav_keep = !env_off("SC3NETMOD_DAVKEEP");
        logf("dav: DAVKEEP %s (an unchanged band is not reverted on the main pass's two-way prediction for its "
             "straight avenue; the post-AVL pass decides, SC3NETMOD_DAVKEEP)", g_dav_keep ? "on" : "off");
    }
    return g_dav_keep;
}
/* task avjunc: DAVDEFER (diagpanel's finding, round 2026-12-10). The same prediction fails for a NEW band: a straight
 * avenue drawn between a road (AVX boxes the crossing later in the pass) and a diagonal bend read two-way, DAV wrote
 * the DAVTWO twins, and AVL then refused the straight band because its end held twins, not a declared join. In an EDIT
 * pass a changed band whose only refusal is that prediction is now written one-way too, and the post-AVL pass (avl_dir)
 * decides: it reverts the band or gives it the DAVTWO look when AVL really leaves the straight avenue two-way, and asks
 * AVL to re-decide. Load passes keep the old order. Off: SC3NETMOD_DAVDEFER=0 (DAVKEEP alone). */
static int g_dav_defer = -1;
static volatile LONG g_dav_n_defer;
static int dav_defer_on(void) {
    if (g_dav_defer < 0) {
        g_dav_defer = !env_off("SC3NETMOD_DAVDEFER");
        logf("dav: DAVDEFER %s (a changed band in an edit is written one-way when the main pass's two-way prediction "
             "for its straight avenue is its only refusal; the post-AVL pass decides, SC3NETMOD_DAVDEFER)",
             g_dav_defer ? "on" : "off");
    }
    return g_dav_defer;
}
static int davrj_keeps(DWORD cur, DWORD want);
static int dav_same(DWORD cur, DWORD want) {     /* the cell already holds what the write loop would leave there */
    if (!cur) return 0;
    if ((((cur & 0xffff) << 8) | ((cur >> 16) & 3)) == want) return 1;
    return dav_xavl_keep(want, cur) || davrj_keeps(cur, want);
}
static int g_dav_bvbend = -1;
static volatile LONG g_dav_n_bvyield;
static int dav_bvbend_on(void) {
    if (g_dav_bvbend < 0) {
        g_dav_bvbend = !env_off("SC3NETMOD_DAVBVBEND");
        logf("dav: DAVBVBEND %s (bends into a one-way boulevard judged alike before and after AVL, BV's cells kept, "
             "SC3NETMOD_DAVBVBEND)", g_dav_bvbend ? "on" : "off");
    }
    return g_dav_bvbend;
}
/* task diagfix (round 2026-11-14b art family a, xsect 15; owner chose "taper + bend" 2026-11-14): DAVBEND135.
 * A single road meeting a diagonal avenue's end row from the side of the carriageway that starts that row (top end:
 * the road from -x, axis space; bottom end: from +x) is a 135-degree bend from a road into the avenue. Without it the
 * road was masked (DAVTOUCH) and ended square against the U-turn cap. With it the end row and the row after it hold the
 * package's bend set (`davm <axis> 2|3 ...`, pieces 22430..: the far carriageway closes, the near one turns into the
 * road at 135 degrees, painted by verify/diagfix/paint_a.py); the road's cells stay stock. Only where the package
 * declares a set for that axis and end. Off: SC3NETMOD_DAVBEND135=0. */
static int g_dav_b135 = -1;
static volatile LONG g_dav_n_b135;
static int dav_b135_on(void) {
    if (g_dav_b135 < 0) {
        g_dav_b135 = !env_off("SC3NETMOD_DAVBEND135");
        logf("dav: DAVBEND135 %s (a road into a diagonal avenue's end at 135 degrees: the end tapers and turns, "
             "SC3NETMOD_DAVBEND135)", g_dav_b135 ? "on" : "off");
    }
    return g_dav_b135;
}

static int dav_bv_oneway(RbBuf *b, int x, int z) {
    DWORD v = rb_at(b, x, z);
    return v && dav_bvbend_on() && bv_is_piece((WORD)(v & 0xffff)) && avl_dir(x, z) >= 0;
}

/* orthfix (xsect 39 drawn diagonal first): the straight cell a band bends into can hold BV's plain outer boulevard
 * piece (one-way by itself) while AVL's band map has nothing there. dav_bv_oneway() asks avl_dir(), and AVL maps only
 * its own bands: drawn boulevard first, the cell was a stock avenue AVL mapped before BV converted it; drawn diagonal
 * first, AVL refused that band (the ladder beside it was two-way), so DAV refused the bend in the post-AVL pass, BV's
 * opening box never came, and (after a post-pass accept alone) the next edit whose window reached the band reverted it.
 * So both passes also accept BV's outer piece itself (only g_bv_p[0], no box / junction / nose piece).
 * Off: SC3NETMOD_DAVBVOUTER=0. */
static int g_dav_bvouter = -1;
static int dav_bv_outer(RbBuf *b, int x, int z) {
    DWORD v = rb_at(b, x, z);
    if (g_dav_bvouter < 0) {
        g_dav_bvouter = !env_off("SC3NETMOD_DAVBVOUTER");
        logf("dav: a band bends into BV's outer boulevard piece without AVL's map (orthfix DAVBVOUTER, xsect 39) %s",
             g_dav_bvouter ? "on" : "off (SC3NETMOD_DAVBVOUTER=0)");
    }
    return g_dav_bvouter && v && g_bv_p[0] && dav_bvbend_on() && (WORD)(v & 0xffff) == g_bv_p[0];
}

/* task diagfix (round 2026-11-14b fix 1, xsect cases 68 69 72 73 80): a diagonal avenue / boulevard drawn across a
 * rail line or under a highway holds, on the rail / highway rows, the game's shared crossing pieces (69 road x rail,
 * 15098 highway over road, 11258 road x highway, 67 power over road, ... and any ROAD piece the game keeps out of
 * re-tiling, FUN_1001a7f7(1 = ROAD, id) as BV asks). DAV and DBV wrote their band pieces over them, which took the rail
 * or highway off the cell (the line was cut). Stock does the same as a plain diagonal road (case 74 / 75): the crossing
 * cells stay, the diagonal runs into them and goes on beyond. So such a cell still counts as band road (the band, its
 * masks and its neighbours' pieces are as if it went on), but no DAV / DBV write touches it. One log line per pass
 * that kept any. Off: SC3NETMOD_DAVXNET=0 (both blocks write over them, as before). */
static int g_dav_xnet = -1;
static BYTE g_dav_xnk[65536];                    /* per id: 0 not asked, 1 no, 2 a shared / protected crossing */
static volatile LONG g_dav_n_xnet;
static int dav_xnet(DWORD v) {
    WORD id = (WORD)(v & 0xffff), b;
    if (!v) return 0;
    if (g_dav_xnet < 0) {
        g_dav_xnet = !env_off("SC3NETMOD_DAVXNET");
        logf("dav: DAVXNET %s (rail / highway crossing cells kept under diagonal avenues and boulevards, "
             "SC3NETMOD_DAVXNET)", g_dav_xnet ? "on" : "off");
    }
    if (!g_dav_xnet) return 0;
    if (!g_dav_xnk[id]) {
        b = g_base[id] ? g_base[id] : id;
        g_dav_xnk[id] = (b == 69 || b == 67 || b == 11258 || b == 15098 || b == 16006 || b == 16007 ||
                         ((PFN_Prot)(g_rb_m + 0x1a7f7))(1, id)) ? 2 : 1;
    }
    return g_dav_xnk[id] == 2;
}
#include "sc3netmod_davxn.c"   /* task diagxnet: DAVXN, the crossing variants a kept cell takes (SC3NETMOD_DAVXNRAIL / _DAVXNHWY) */

/* road test in axis space: axis 1 mirrors x */
static int dav_road(RbBuf *b, int axis, int x, int z) { return rb_at(b, axis ? -x : x, z) != 0; }

static int dav_full(RbBuf *b, int axis, int a, int z) {
    return dav_road(b, axis, a, z) && dav_road(b, axis, a + 1, z) && dav_road(b, axis, a + 2, z) &&
           !(dbv_claimed(axis ? -a : a, z) && dbv_claimed(axis ? -(a + 1) : a + 1, z) &&
             dbv_claimed(axis ? -(a + 2) : a + 2, z));        /* task diagbv: a row a diagonal boulevard holds */
}

static int dav_clean(RbBuf *b, int axis, int a, int z) {
    return !dav_road(b, axis, a - 1, z) && !dav_road(b, axis, a + 3, z);
}

/* task dbvx49 (round 2026-11-17b, xsect 49 with 3..4-row arms): DAVSHORTBOX. A diagonal boulevard's crossing box
   (DBVX) claims every cell of the diagonal avenue's rows at the crossing, so those rows end the avenue's chain
   (dav_full) and split it in two. With 6-row arms each part keeps 4+ clean rows. With 3- or 4-row arms the part past the
   box has 1..2 clean rows, under the DAV_MIN_ROWS anchor, and stayed the stock 11203 / 43 / 39 ladder against the box
   (49 at 4 rows; at 3 rows it converted only while no box was drawn). Now a chain with at least one clean row is judged
   when the row just past one of its ends is a row the diagonal boulevard holds (the box): its end there runs into the
   boulevard (bend 3) as at 6 rows, the other end is judged as usual. Off: SC3NETMOD_DAVSHORTBOX=0. */
static int g_dav_shortbox = -1;
static volatile LONG g_dav_n_shortbox;
static int dav_held_row(RbBuf *b, int axis, int a, int z) {   /* road on the row's three cells, all held by DBV */
    return dav_road(b, axis, a, z) && dav_road(b, axis, a + 1, z) && dav_road(b, axis, a + 2, z) &&
           dbv_claimed(axis ? -a : a, z) && dbv_claimed(axis ? -(a + 1) : a + 1, z) &&
           dbv_claimed(axis ? -(a + 2) : a + 2, z);
}
static int dav_shortbox(RbBuf *b, int axis, int x, int z, int rows, int brun) {
    if (g_dav_shortbox < 0) {
        g_dav_shortbox = !env_off("SC3NETMOD_DAVSHORTBOX");
        logf("dav: DAVSHORTBOX %s (a diagonal avenue arm 1..2 rows long past a diagonal boulevard's box converts, "
             "SC3NETMOD_DAVSHORTBOX)", g_dav_shortbox ? "on" : "off");
    }
    if (!g_dav_shortbox || brun < 1 || rows < 1) return 0;   /* 0 clean rows (49 at 3 rows: the stub's one row has
                       the boulevard's arm beside it) stays out: tried 2026-11-17 (a5), it also took the diagonal
                       boulevard's ragged end rows as avenue stubs and broke 43 at 4 rows */
    if (!dav_held_row(b, axis, x + rows, z + rows) && !dav_held_row(b, axis, x - 1, z - 1)) return 0;
    InterlockedIncrement(&g_dav_n_shortbox);
    return 1;
}

/* junction pieces: `davj <piece> <n> <s1> <s2> <road> <far>` = the piece at state 0 draws road 29 in orientation
   <road> (0 along x, 1 along z) with the avenue's 35 halves at states s1 (and s2 when n == 2) over it as asphalt, and
   keeps its far curb <far> (0 N, 1 E, 2 S, 3 W; 255 none) for a stem. */
#define DAV_MAX_JUNC 32
typedef struct { WORD piece; BYTE n, s1, s2, o, e; } DavJunc;
static DavJunc g_dav_junc[DAV_MAX_JUNC];
static int g_dav_njunc;

static void dav_jline(const char *path, const char *line) {
    unsigned long v, n, s1, s2, o, e;
    if (sscanf(line + 5, "%lu %lu %lu %lu %lu %lu", &v, &n, &s1, &s2, &o, &e) != 6 || !v || v > 0xffff || n < 1 ||
        n > 2 || s1 > 3 || (n == 2 && s2 > 3) || o > 1 || (e > 3 && e != 255) || !g_base[v]) {
        logf("### dav: %s: bad junction line or piece not a variant: '%s'", path, line);
        return;
    }
    if (g_dav_njunc >= DAV_MAX_JUNC) { logf("### dav: %s: too many junction pieces - ignored", path); return; }
    if (n == 2 && s2 < s1) { unsigned long t = s1; s1 = s2; s2 = t; }
    g_dav_junc[g_dav_njunc].piece = (WORD)v; g_dav_junc[g_dav_njunc].n = (BYTE)n;
    g_dav_junc[g_dav_njunc].s1 = (BYTE)s1; g_dav_junc[g_dav_njunc].s2 = (BYTE)(n == 2 ? s2 : 0);
    g_dav_junc[g_dav_njunc].o = (BYTE)o; g_dav_junc[g_dav_njunc].e = (BYTE)e;
    g_dav_njunc++;
    logf("dav: %s: junction piece %lu = road %lu + 35 at %lu%s%lu, far curb %lu", path, v, o, s1, n == 2 ? "," : " ",
         n == 2 ? s2 : 0UL, e);
}

static int dav_is_junc(WORD id) {
    int k;
    for (k = 0; k < g_dav_njunc; k++) if (g_dav_junc[k].piece == id) return 1;
    return 0;
}

/* a cell's junction descriptor -> (piece << 8 | state), 0 = none declared. The table holds each piece's state-0
   descriptor; turning it by k states (35 states + k, road + k mod 2, far curb + k) gives state k. Smallest k first. */
static DWORD dav_junc_of(int n, int s1, int s2, int o, int e) {
    int k, j;
    for (k = 0; k < 4; k++) {
        int r = (4 - k) % 4, a = (s1 + r) % 4, b = (s2 + r) % 4, oo = (o + r) % 2, ee = e == 255 ? 255 : (e + r) % 4;
        if (n == 2 && b < a) { int t = a; a = b; b = t; }
        for (j = 0; j < g_dav_njunc; j++) {
            DavJunc *q = &g_dav_junc[j];
            if (q->n == n && q->s1 == a && (n == 1 || q->s2 == b) && q->o == oo && q->e == ee)
                return ((DWORD)q->piece << 8) | (DWORD)k;
        }
    }
    return 0;
}

/* merges: one carriageway ends and the other goes on as a single road. `davm <axis> <end> <cont> <dx> <dz> <piece>
   <state>` = in that case (end 0: the band's last row going on down, 1: its first row going on up; cont 1 A / 2 B, the
   staircase that goes on) the cell (dx, dz) from the end row's left cell, in axis space, gets the piece at the state.
   `davs <piece>`: the piece saves as 43 (it holds both roads, stock 35 would draw one). */
#define DAV_MERGE_ROWS 3                              /* single-road rows past the end row that the avenue writes */
#define DAV_MAX_MRG 128                             /* task diagfix: 64 -> 128 (DAVBBEND sets) */
#define DAV_MAX_S43 32
typedef struct { BYTE axis, end, cont; signed char dx, dz; WORD piece; BYTE state; } DavMrg;
static DavMrg g_dav_mrg[DAV_MAX_MRG];
static int g_dav_nmrg;
static WORD g_dav_s43[DAV_MAX_S43];
static int g_dav_ns43;

static void dav_mline(const char *path, const char *line) {
    unsigned long ax, end, cont, v, st;
    long dx, dz;
    if (sscanf(line + 5, "%lu %lu %lu %ld %ld %lu %lu", &ax, &end, &cont, &dx, &dz, &v, &st) != 7 || ax > 1 || end > 9 ||
        cont < 1 || cont > 2 || dx < -4 || dx > 4 || dz < -4 || dz > 4 || !v || v > 0xffff || st > 3 || !g_base[v]) {
        logf("### dav: %s: bad merge line or piece not a variant: '%s'", path, line);   /* end 2 / 3: DAVBEND135 */
        return;
    }
    if (g_dav_nmrg >= DAV_MAX_MRG) { logf("### dav: %s: too many merge cells - ignored", path); return; }
    g_dav_mrg[g_dav_nmrg].axis = (BYTE)ax; g_dav_mrg[g_dav_nmrg].end = (BYTE)end; g_dav_mrg[g_dav_nmrg].cont = (BYTE)cont;
    g_dav_mrg[g_dav_nmrg].dx = (signed char)dx; g_dav_mrg[g_dav_nmrg].dz = (signed char)dz;
    g_dav_mrg[g_dav_nmrg].piece = (WORD)v; g_dav_mrg[g_dav_nmrg].state = (BYTE)st;
    g_dav_nmrg++;
}

static void dav_sline(const char *path, const char *line) {
    unsigned long v;
    if (sscanf(line + 5, "%lu", &v) != 1 || !v || v > 0xffff || !g_base[v]) {
        logf("### dav: %s: bad save line or piece not a variant: '%s'", path, line);
        return;
    }
    if (g_dav_ns43 < DAV_MAX_S43) g_dav_s43[g_dav_ns43++] = (WORD)v;
}

static int dav_is_mrg(WORD id) {
    int k;
    for (k = 0; k < g_dav_nmrg; k++) if (g_dav_mrg[k].piece == id) return 1;
    return 0;
}

/* task diagfix (round 2026-11-14b art family a, xsect 41): DAVBBEND. A straight BOULEVARD (BV, three rows) meeting a
 * diagonal avenue's end row and the two rows after it from the side of the carriageway that starts that row (top end:
 * from -x, axis space; bottom end: from +x) is a 135-degree bend from the boulevard into the avenue (owner's family a
 * look, "taper + bend"). Before, DAV read the boulevard's first two rows as a straight avenue it bends into (bend 1),
 * BV took the band's first cells for its run and the lowest boulevard road ended square against the avenue's kerb.
 * Now the band's first three rows (9 cells) hold the package's bend set (`davm <axis> 8|9 ...`: the avenue's end is a
 * paved box with a rounded kerb that opens into the boulevard, its median ends in a nose; verify/diagfix/paint_41.py)
 * and BV ends its run before them (orthfix BVBEND, end type 8, the median nose on its last cell: BV's). Only where the
 * package declares a set for that axis and end, and only when none of the 9 cells holds a BV piece (BV without BVBEND
 * keeps them: then DAV does as before). Off: SC3NETMOD_DAVBBEND=0. */
static int g_dav_bb = -1;
static int dav_bbend_on(void) {
    if (g_dav_bb < 0) {
        g_dav_bb = !env_off("SC3NETMOD_DAVBBEND");
        logf("dav: DAVBBEND %s (a boulevard into a diagonal avenue's end at 135 degrees: the end is a paved bend box, "
             "SC3NETMOD_DAVBBEND)", g_dav_bb ? "on" : "off");
    }
    return g_dav_bb;
}
static int dav_bb_set(int axis, int e) {                 /* the package declares the set for this axis and end */
    int k;
    for (k = 0; k < g_dav_nmrg; k++) if (g_dav_mrg[k].axis == axis && g_dav_mrg[k].end == (e ? 8 : 9)) return 1;
    return 0;
}

static int dav_is_s43(WORD id) {
    int k;
    for (k = 0; k < g_dav_ns43; k++) if (g_dav_s43[k] == id) return 1;
    return 0;
}

/* crossings (task diagx, 2026-10-17): a diagonal avenue crossing another diagonal avenue or the straight avenue 11204,
   or ending on one (a T). `davx <id> <axis> <pax> <pdx> <pdz> <x0> <z0> <w> <h>` = a template: anchored on a band row
   of an axis-<axis> avenue (axis space, the row's left cell), a window of w x h cells from (x0, z0) relative to it;
   `davxg <id> <row> <w chars>` = one row of the window ('r' ROAD, '.' no ROAD, '-' either; table lines stay under the
   readers' 256 characters). `davxw <id> <dx> <dz> <piece> <state>` = a cell
   the template writes (its own pieces, and stock 11204 on the straight avenue's plain cells). pax 0/1: the window
   holds a band of that axis too, whose row's left cell is (pdx, pdz) from the anchor in this axis space; the crossing
   converts only when that band does (dry rounds until no band changes, then the write round); 255 none. Generated by
   diagave.py xbuild (recipe_crossings.json), offline twin diagave.py bands. A template is tried at every band row with road
   beside it; its window's road cells are not arms, do not count as touching, and a band end inside it has no stub,
   merge or bend. */
#define DAVX_MAX 128                         /* task diagfix: 64 -> 128 (the 38 / 40 boxes made 68) */
#define DAVX_MAX_W 2048
#define DAVX_MAX_GRID 400
#define DAVX_MAX_M 16                                  /* matched templates per band */
#define DAVX_MAX_CW 512                                /* cells a band's crossings write */
#define DAV_MAX_ST 2048                                /* bands per pass (round status) */
typedef struct { WORD id; BYTE axis, pax; signed char pdx, pdz, x0, z0; BYTE w, h, got; char grid[DAVX_MAX_GRID]; } DavX;
typedef struct { WORD id; signed char dx, dz; WORD piece; BYTE state; } DavXW;
static DavX g_davx[DAVX_MAX];
static int g_davx_n, g_davx_partner;
static DavXW g_davxw[DAVX_MAX_W];
static int g_davxw_n;
static volatile LONG g_dav_n_x;

static void dav_xline(const char *path, const char *line) {
    unsigned long id, ax, pax, w, h;
    long pdx, pdz, x0, z0;
    DavX *t;
    if (sscanf(line + 5, "%lu %lu %lu %ld %ld %ld %ld %lu %lu", &id, &ax, &pax, &pdx, &pdz, &x0, &z0, &w, &h) != 9 ||
        id > 0xffff || ax > 1 || (pax > 1 && pax != 255) || w < 1 || h < 1 || w > 120 || w * h > DAVX_MAX_GRID ||
        pdx < -100 || pdx > 100 || pdz < -100 || pdz > 100 || x0 < -100 || x0 > 100 || z0 < -100 || z0 > 100) {
        logf("### dav: %s: bad crossing line: '%s'", path, line);
        return;
    }
    if (g_davx_n >= DAVX_MAX) { logf("### dav: %s: too many crossing templates - ignored", path); return; }
    t = &g_davx[g_davx_n++];
    t->id = (WORD)id; t->axis = (BYTE)ax; t->pax = (BYTE)pax; t->pdx = (signed char)pdx; t->pdz = (signed char)pdz;
    t->x0 = (signed char)x0; t->z0 = (signed char)z0; t->w = (BYTE)w; t->h = (BYTE)h;
    t->got = 0;                                 /* used only once all its rows came (davxg) */
    if (pax != 255) g_davx_partner = 1;
}

static void dav_xgline(const char *path, const char *line) {
    unsigned long id, row;
    char s[128];
    int k;
    if (sscanf(line + 6, "%lu %lu %127s", &id, &row, s) == 3)
        for (k = g_davx_n - 1; k >= 0; k--)
            if (g_davx[k].id == id) {
                if (row < g_davx[k].h && strlen(s) == g_davx[k].w && row == g_davx[k].got) {
                    memcpy(g_davx[k].grid + row * g_davx[k].w, s, g_davx[k].w);
                    g_davx[k].got++;
                    return;
                }
                break;
            }
    logf("### dav: %s: bad crossing row line: '%s'", path, line);
}


static void dav_xwline(const char *path, const char *line) {
    unsigned long id, v, st;
    long dx, dz;
    if (sscanf(line + 6, "%lu %ld %ld %lu %lu", &id, &dx, &dz, &v, &st) != 5 || id > 0xffff || dx < -100 || dx > 100 ||
        dz < -100 || dz > 100 || !v || v > 0xffff || st > 3) {
        logf("### dav: %s: bad crossing cell line: '%s'", path, line);
        return;
    }
    if (g_davxw_n >= DAVX_MAX_W) { logf("### dav: %s: too many crossing cells - ignored", path); return; }
    g_davxw[g_davxw_n].id = (WORD)id; g_davxw[g_davxw_n].dx = (signed char)dx; g_davxw[g_davxw_n].dz = (signed char)dz;
    g_davxw[g_davxw_n].piece = (WORD)v; g_davxw[g_davxw_n].state = (BYTE)st;
    g_davxw_n++;
}

static int dav_is_x(WORD id) {                       /* a crossing piece (variants only: 11204 is stock) */
    int k;
    if (!g_base[id]) return 0;
    for (k = 0; k < g_davxw_n; k++) if (g_davxw[k].piece == id) return 1;
    return 0;
}

typedef struct { int x, z; BYTE pref; } DavCell;    /* x in real space; pref: ambiguous end cell, 1 = A, 2 = B */
typedef struct { int x, z; BYTE o, end; WORD piece; } DavArm;   /* a straight road cell beside the avenue -> 29 in
                                                        state o; task davtouch: end 1 = a one-cell stub -> 11225 in
                                                        state o; task diagfix: end 2 = a bend set's stub -> piece */
typedef struct { int x, z; BYTE n, s1, s2, o, e; } DavJ;   /* a junction cell and its descriptor */

#define DAV_MAX_ARMS 256
#define DAV_MAX_COLS 64
#define DAV_MAX_BAD 64                                 /* task davtouch */
#define DAV_MAX_FOR 128
#define DAV_TOUCH_TRIES 8

typedef struct { int x, z; BYTE axis, ok; } DavSt;  /* a band's start row (axis space) and whether it converted */

typedef struct {                                      /* one pass: the read buffer and per-band scratch */
    RbBuf b;
    BYTE *mark;                         /* [cell]: 1 A, 2 B, 4 band, 8 arm, 16 junction, 32 path, 64 merge */
    DavCell *cell;
    DWORD *want;
    DavArm *arm;
    DavJ *junc;
    BYTE *xmark;                        /* [cell] (task diagx): 1 road in a matched crossing window, 2 the crossing writes it */
    int *xwx, *xwz;                     /* the band's crossing writes: cell, want */
    DWORD *xww;
    DavSt *st[2];                       /* band status, previous round / this round */
    int nbad, badx[DAV_MAX_BAD], badz[DAV_MAX_BAD];       /* task davtouch: this try's touching cells (real) */
    int nfor, forx[DAV_MAX_FOR], forz[DAV_MAX_FOR];       /* task davtouch: cells masked out of the read buffer */
    DWORD forv[DAV_MAX_FOR];
} DavPass;

/* task davtouch (owner 2026-10-31: "A road touching a diagonal avenue should keep the avenue"). A road touching a band
   in a shape the rules have no junction for (a stub, a road at the end row's side, a column near an end, a road going
   on from the end cell, a corner or an angled diagonal touch) made ok = 0, and the revert loop then stock-retiled the
   whole band. Now such a band is judged again with the touching road's cells masked out of the read buffer (read as
   no road), up to DAV_TOUCH_TRIES times: every band cell stays avenue, the touching road keeps its stock pieces. A
   one-cell stub beside a band row is a junction arm instead (dead-end 11225 facing the avenue). The mask lives only
   while its band is judged and written (dav_unmask). Off: SC3NETMOD_DAVTOUCH=0. */
static int g_dav_touch = -1;
static volatile LONG g_dav_n_touch, g_dav_n_stub;

static void dav_bad(DavPass *p, int x, int z) {
    if (p->nbad < DAV_MAX_BAD) { p->badx[p->nbad] = x; p->badz[p->nbad] = z; p->nbad++; }
}

static int dav_mask(DavPass *p) {                    /* -> cells newly masked */
    int k, n = 0;
    for (k = 0; k < p->nbad && p->nfor < DAV_MAX_FOR; k++) {
        int x = p->badx[k] - p->b.x0, z = p->badz[k] - p->b.z0;
        DWORD *c;
        if (x < 0 || z < 0 || x >= p->b.w || z >= p->b.h) continue;
        c = &p->b.c[z * p->b.w + x];
        if (!*c) continue;
        p->forx[p->nfor] = p->badx[k]; p->forz[p->nfor] = p->badz[k]; p->forv[p->nfor] = *c; p->nfor++;
        *c = 0;
        n++;
    }
    p->nbad = 0;
    return n;
}

static void dav_unmask(DavPass *p) {
    while (p->nfor > 0) {
        p->nfor--;
        p->b.c[(p->forz[p->nfor] - p->b.z0) * p->b.w + (p->forx[p->nfor] - p->b.x0)] = p->forv[p->nfor];
    }
    p->nbad = 0;
}

/* orthfix (xsect 39): road in the read buffer OR a cell DAVTOUCH masked out of it (real coords x, z). A retry masks
   the touching boulevard, so dav_road alone reads it as no road. */
static int dav_road_unmasked(DavPass *p, int x, int z) {
    int k;
    if (rb_at(&p->b, x, z)) return 1;
    for (k = 0; k < p->nfor; k++) if (p->forx[k] == x && p->forz[k] == z) return 1;
    return 0;
}

static int dav_mark(DavPass *p, int x, int z) {
    x -= p->b.x0; z -= p->b.z0;
    if (x < 0 || z < 0 || x >= p->b.w || z >= p->b.h) return 0;
    return p->mark[z * p->b.w + x];
}

static BYTE *dav_markp(DavPass *p, int x, int z) {
    static BYTE dummy;
    x -= p->b.x0; z -= p->b.z0;
    if (x < 0 || z < 0 || x >= p->b.w || z >= p->b.h) { dummy = 0; return &dummy; }
    return &p->mark[z * p->b.w + x];
}

/* add a band cell; st: 1 A, 2 B, 3 both, 0 ambiguous (pref 1 / 2) */
static void dav_add(DavPass *p, int *n, int axis, int ax, int z, int st, int pref) {
    int x = axis ? -ax : ax;
    BYTE *m = dav_markp(p, x, z);
    if (*n >= DAV_MAX_CELLS || (*m & 4)) return;
    p->cell[*n].x = x; p->cell[*n].z = z; p->cell[*n].pref = (BYTE)(st ? 0 : pref);
    *m = (BYTE)((*m & 8) | 4 | st);
    (*n)++;
}

static void dav_add_arm(DavPass *p, int *na, int axis, int ax, int z, int o) {
    int x = axis ? -ax : ax;
    BYTE *m = dav_markp(p, x, z);
    if (*na >= DAV_MAX_ARMS || (*m & 8)) return;
    p->arm[*na].x = x; p->arm[*na].z = z; p->arm[*na].o = (BYTE)o; p->arm[*na].end = 0;
    *m |= 8;
    (*na)++;
}

/* task davtouch: a one-cell stub beside a band row = a junction arm drawn as the stock dead end 11225 whose open side
   faces the avenue (state 3 open to +x, 1 to -x, in real space) */
static void dav_add_stub(DavPass *p, int *na, int axis, int ax, int z, int open_ax) {
    int n0 = *na;
    dav_add_arm(p, na, axis, ax, z, 0);
    if (*na == n0) return;
    p->arm[n0].end = 1;
    p->arm[n0].o = (BYTE)((open_ax > 0) != (axis != 0) ? 3 : 1);
}

static int dav_own_mask(DavPass *p, int x, int z, int bit) {
    int j, m = 0;
    for (j = 0; j < 8; j++) if (dav_mark(p, x + DAV_DIR[j][0], z + DAV_DIR[j][1]) & bit) m |= 1 << j;
    return m;
}

static int dav_xm(DavPass *p, int x, int z) {         /* task diagx: crossing flags of a real cell */
    x -= p->b.x0; z -= p->b.z0;
    if (x < 0 || z < 0 || x >= p->b.w || z >= p->b.h) return 0;
    return p->xmark[z * p->b.w + x];
}

static void dav_xm_set(DavPass *p, int x, int z, int v) {
    x -= p->b.x0; z -= p->b.z0;
    if (x < 0 || z < 0 || x >= p->b.w || z >= p->b.h) return;
    p->xmark[z * p->b.w + x] = (BYTE)v;
}

/* template t anchored at axis-space row (a, z)? *out = 1 when part of its window lies outside the read box (inside
   the map): the caller then re-reads the whole map */
static int davx_match(DavPass *p, int axis, const DavX *t, int a, int z, int W, int H, int *out) {
    int i, j;
    if (t->got != t->h) return 0;

    for (j = 0; j < t->h; j++)
        for (i = 0; i < t->w; i++) {
            char g = t->grid[j * t->w + i];
            int ax = a + t->x0 + i, zq = z + t->z0 + j, rx = axis ? -ax : ax;
            if (g == '-') continue;
            if (rx < p->b.x0 || zq < p->b.z0 || rx >= p->b.x0 + p->b.w || zq >= p->b.z0 + p->b.h) {
                if (rx >= 0 && zq >= 0 && rx < W && zq < H) *out = 1;
                if (g == 'r') return 0;
                continue;
            }
            if ((g == 'r') != (dav_road(&p->b, axis, ax, zq) != 0)) return 0;
        }
    return 1;
}

/* every cell of both staircases a lone mask? (a crossing's own cells excepted) */
static int dav_valid(DavPass *p, int n) {
    int k;
    for (k = 0; k < n; k++) {
        int m = dav_mark(p, p->cell[k].x, p->cell[k].z);
        if (dav_xm(p, p->cell[k].x, p->cell[k].z) & 2) continue;
        if ((m & 1) && !g_dav_lone[dav_own_mask(p, p->cell[k].x, p->cell[k].z, 1)]) return 0;
        if ((m & 2) && !g_dav_lone[dav_own_mask(p, p->cell[k].x, p->cell[k].z, 2)]) return 0;
    }
    return 1;
}

/* 35's state in each band position, staircase A at d 0 / 1 and B at d 1 / 2 (diagave.py AXIS_STATES) */
static const BYTE DAV_AX_ST[2][4] = { { 2, 0, 2, 0 }, { 1, 3, 1, 3 } };     /* A0, A1, B1, B2 */

/* one pass over the cells in [x0..x1] x [z0..z1]; -> 1 when a band reached the read border (the caller re-runs it
   over the whole map). keep[cell] = 1 for every cell of a converted band (the revert skips them).
   task avdiagbreak (DAVGROW): psides != NULL -> a band reaching the border is not written here, and *psides = the
   window sides (1 x0, 2 z0, 4 x1, 8 z1) cut bands and cut stale runs reach (the caller grows the window there) */
static int g_dav_grow = -1;
static volatile LONG g_dav_n_grow, g_dav_n_full;
static int dav_pass(BYTE *mgr, int x0, int z0, int x1, int z1, int W, int H, const char *who, BYTE *keep,
                    int *psides) {
    void *lay = *(void **)(mgr + 0x3c);
    DavPass P;
    CutGuard cg;                        /* task avdiagbreak: the revert guard (sc3netmod_cut.c) */
    BYTE *mem;
    SIZE_T nbuf;
    int axis, x, z, n, k, j, border = 0, nb = 0, nwall = 0, nrev = 0, nxall = 0, round, done, dry, nst[2] = { 0, 0 };
    int allsd = 0;                      /* task avdiagbreak: DAVGROW, cut sides of the write round */
    P.b.x0 = x0; P.b.z0 = z0; P.b.w = x1 - x0 + 1; P.b.h = z1 - z0 + 1;
    nbuf = (SIZE_T)P.b.w * P.b.h;
    mem = (BYTE *)VirtualAlloc(NULL, nbuf * 6 + DAV_MAX_CELLS * (sizeof(DavCell) + 4 + sizeof(DavJ)) +
                               DAV_MAX_ARMS * sizeof(DavArm) + DAVX_MAX_CW * 12 + 2 * DAV_MAX_ST * sizeof(DavSt),
                               MEM_COMMIT, PAGE_READWRITE);
    if (!mem) return 0;
    P.b.c = (DWORD *)mem;
    P.cell = (DavCell *)(mem + nbuf * 4);
    P.want = (DWORD *)(P.cell + DAV_MAX_CELLS);
    P.junc = (DavJ *)(P.want + DAV_MAX_CELLS);
    P.arm = (DavArm *)(P.junc + DAV_MAX_CELLS);
    P.xwx = (int *)(P.arm + DAV_MAX_ARMS);
    P.xwz = P.xwx + DAVX_MAX_CW;
    P.xww = (DWORD *)(P.xwz + DAVX_MAX_CW);
    P.st[0] = (DavSt *)(P.xww + DAVX_MAX_CW);
    P.st[1] = P.st[0] + DAV_MAX_ST;
    P.mark = (BYTE *)(P.st[1] + DAV_MAX_ST);
    P.xmark = P.mark + nbuf;
    for (z = 0; z < P.b.h; z++)
        for (x = 0; x < P.b.w; x++) P.b.c[z * P.b.w + x] = rb_read(mgr, lay, x0 + x, z0 + z, W, H);
    if (keep) cut_begin(&cg, x0, z0, x1, z1, W, H); else ZeroMemory(&cg, sizeof(cg));   /* task avdiagbreak */
    P.nbad = P.nfor = 0;                                                                   /* task davtouch */
    davrj_mask(&P.b);                    /* task diagfix 80: DAVRAMPJ, ramp road ends read as no road */
    if (g_dav_touch < 0) {
        g_dav_touch = !env_off("SC3NETMOD_DAVTOUCH");
        logf("dav: DAVTOUCH %s (SC3NETMOD_DAVTOUCH)", g_dav_touch ? "on" : "off");
    }
    /* task diagx: with crossings of two diagonal avenues, dry rounds (no writes) until no band changes, each band's
       crossing needing the other band converted in the round before (round 0: assumed); then the write round */
    done = !g_davx_partner;
/* clear this band's scratch: its marks and its crossings' windows (task davtouch: also before a retry) */
#define DAV_SCRATCH_CLEAR() do { \
        for (k = 0; k < n; k++) *dav_markp(&P, P.cell[k].x, P.cell[k].z) = 0; \
        for (k = 0; k < na; k++) *dav_markp(&P, P.arm[k].x, P.arm[k].z) = 0; \
        for (k = 0; k < npath; k++) *dav_markp(&P, path[k][0], path[k][1]) = 0; \
        for (k = 0; k < nxm; k++) { \
            const DavX *q_ = &g_davx[xmt[k]]; \
            int i2, j2; \
            for (j2 = 0; j2 < q_->h; j2++) \
                for (i2 = 0; i2 < q_->w; i2++) \
                    dav_xm_set(&P, axis ? -(xma[k] + q_->x0 + i2) : xma[k] + q_->x0 + i2, xmz[k] + q_->z0 + j2, 0); \
        } \
        for (k = 0; k < nxw; k++) dav_xm_set(&P, P.xwx[k], P.xwz[k], 0); } while (0)
    for (round = 0;; round++) {
    dry = !done;
    nst[1] = 0;
    for (axis = 0; axis < 2; axis++) {
        int ax0 = axis ? -x1 : x0, ax1 = axis ? -x0 : x1;
#define RD(a, zq) dav_road(&P.b, axis, (a), (zq))
#define MK(a, zq) dav_mark(&P, axis ? -(a) : (a), (zq))
#define DCL(a, zq) dbv_claimed(axis ? -(a) : (a), (zq))      /* task diagbv: a diagonal boulevard's cell */
#define DOUT(a, zq) (RD(a, zq) && !(MK(a, zq) & 4) && !DCL(a, zq))
#define DBAD(a, zq) dav_bad(&P, axis ? -(a) : (a), (zq))       /* task davtouch: a touching cell */
        for (z = z0; z <= z1; z++)
            for (x = ax0; x <= ax1; x++) {
              int ntry = 0;                             /* task davtouch: the band judged again with touches masked */
              int nokeep = 0;                           /* task avjunc DAVKEEP: judged again without the keep rule */
              dav_unmask(&P);
              dav_retry: {
                int rows = 0, ok = 1, step, nw = 0, namb = 0, amb[DAV_MAX_AMB], combo, ncombo, best = -1, run, brun;
                int bestcost = 0x7fffffff, na = 0, nj = 0, ncn = 0, ncs = 0, colN[DAV_MAX_COLS][2], colS[DAV_MAX_COLS][2];
                int nmg = 0, mg[2][4], npath = 0, path[16][2], nmc = 0, mcx[32], mcz[32], bend[2], e;
                int nxm = 0, xmt[DAVX_MAX_M], xma[DAVX_MAX_M], xmz[DAVX_MAX_M], nxw = 0, xend[2], t, xout = 0;
                int two = 0, twx = 0, twz = 0;                    /* task avrbtchain: DAVTWO band, its straight cell */
                int sok[2] = { 0, 0 }, sox[2], soz[2];          /* task avrbtchain: bends whose straight is one-way */
                int pend = 0, pendx = 0, pendz = 0;              /* task avjunc DAVKEEP: 1 bend / 2 crossing predicted two-way */
                DWORD mcw[32];                                   /* task diagfix: 16 -> 32 (two DAVBBEND sets) */
                BYTE side[1024];
                int nop = 0, opn[DAV_MAX_OPN][6];       /* task avdiag: median openings: near, median, far cell (real) */
                int bsd = 0;                            /* task avdiagbreak: window sides this band reaches */
                int tch = 0;                            /* task davtouch: the isolation test found touching road */
                int nps = 0, psx[2], psz[2], pss[2];    /* task diagfix DAVBENDSTUB: stub cells to check after writing */
                WORD psp[2];
                const char *why = "";
                P.nbad = 0;
                if (!dav_full(&P.b, axis, x, z) || dav_full(&P.b, axis, x - 1, z - 1)) continue;
                while (dav_full(&P.b, axis, x + rows, z + rows)) rows++;
                for (k = 0, run = brun = 0; k < rows; k++)        /* anchored by MIN_ROWS clean rows (no road beside) */
                    brun += dav_clean(&P.b, axis, x + k, z + k);
                if (rows > 1024 || (brun < DAV_MIN_ROWS && !dav_shortbox(&P.b, axis, x, z, rows, brun))) continue;
                /* task diagx: crossing templates at every row with road beside it */
                for (k = 0; k < rows; k++) {
                    if (dav_clean(&P.b, axis, x + k, z + k)) continue;
                    for (t = 0; t < g_davx_n && nxm < DAVX_MAX_M; t++)
                        if (g_davx[t].axis == axis && davx_match(&P, axis, &g_davx[t], x + k, z + k, W, H, &xout)) {
                            xmt[nxm] = t; xma[nxm] = x + k; xmz[nxm] = z + k; nxm++;
                        }
                }
                if (xout) border = 1;
                for (k = 0; k < nxm; k++) {
                    const DavX *q = &g_davx[xmt[k]];
                    int i2, j2;
                    for (j2 = 0; j2 < q->h; j2++)
                        for (i2 = 0; i2 < q->w; i2++)
                            if (q->grid[j2 * q->w + i2] == 'r') {
                                int ax = xma[k] + q->x0 + i2, rx = axis ? -ax : ax, zq = xmz[k] + q->z0 + j2;
                                dav_xm_set(&P, rx, zq, dav_xm(&P, rx, zq) | 1);
                            }
                    for (j2 = 0; j2 < g_davxw_n; j2++) {
                        const DavXW *w = &g_davxw[j2];
                        int ax = xma[k] + w->dx, rx = axis ? -ax : ax, zq = xmz[k] + w->dz, m;
                        DWORD want = ((DWORD)w->piece << 8) | w->state;
                        if (w->id != q->id) continue;
                        for (m = 0; m < nxw; m++) if (P.xwx[m] == rx && P.xwz[m] == zq) break;
                        if (m < nxw) {
                            if (P.xww[m] != want) { ok = 0; why = "two crossings claim one cell"; }
                            continue;
                        }
                        if (nxw >= DAVX_MAX_CW) { ok = 0; why = "too many crossing cells"; continue; }
                        P.xwx[nxw] = rx; P.xwz[nxw] = zq; P.xww[nxw] = want; nxw++;
                        dav_xm_set(&P, rx, zq, dav_xm(&P, rx, zq) | 2);
                    }
                    if (q->pax != 255 && ok) {                 /* the other diagonal band: its start row */
                        int rx = axis ? -(xma[k] + q->pdx) : xma[k] + q->pdx, zp = xmz[k] + q->pdz;
                        int xp = q->pax ? -rx : rx, s, found = 0;
                        while (dav_full(&P.b, q->pax, xp - 1, zp - 1)) { xp--; zp--; }
                        if (round > 0) {
                            for (s = 0; s < nst[0]; s++)
                                if (P.st[0][s].axis == q->pax && P.st[0][s].x == xp && P.st[0][s].z == zp) {
                                    found = P.st[0][s].ok;
                                    break;
                                }
                            if (!found) { ok = 0; why = "the crossing diagonal avenue does not convert"; }
                        }
                    }
                }
#define XC(a, zq) dav_xm(&P, axis ? -(a) : (a), (zq))
                for (e = 0; e < 2; e++) {
                    int ar = e ? x + rows - 1 : x, zr = e ? z + rows - 1 : z;
                    xend[e] = (XC(ar, zr) | XC(ar + 1, zr) | XC(ar + 2, zr)) & 1;
                }
                /* bends: the avenue goes on as two parallel straight roads (stock avenue 11204). (u, v) = cell u right of
                   the end row's left cell, v rows past it (the top end turned half a circle: u -> 2 - u, v up). 1: along
                   x, rows v -1 and 0 go on past their d2; 2: along z, columns u 1 and 2 go on below. The carriageways'
                   edges meet the straight ones on one cell line, so the diagonal cells keep their middle-of-band pieces
                   and the straight cells stay stock. */
#define BX(u) (e ? x + rows - 1 + (u) : x + 2 - (u))
#define BZ(v) (e ? z + rows - 1 + (v) : z - (v))
                for (e = 0; e < 2; e++) {
                    bend[e] = 0;
                    if (xend[e]) continue;                         /* task diagx: the band ends in a crossing */
                    for (j = 0; j < 4 && !bend[e]; j++)          /* task diagbv: the end runs into a diagonal boulevard */
                        if (dbv_claimed(axis ? -BX(j) : BX(j), BZ(1))) bend[e] = 3;
                    if (bend[e]) continue;
                    if (rows >= 6 && RD(BX(3), BZ(0)) && RD(BX(4), BZ(0)) && RD(BX(5), BZ(0)) && RD(BX(2), BZ(-1)) &&
                        RD(BX(3), BZ(-1)) && RD(BX(4), BZ(-1)) && RD(BX(1), BZ(-2)) && RD(BX(2), BZ(-2)) &&
                        RD(BX(3), BZ(-2)) && !RD(BX(1), BZ(1)) && !RD(BX(2), BZ(1)) && !RD(BX(3), BZ(1)) &&
                        !RD(BX(4), BZ(1)) && !RD(BX(0), BZ(-3)) && !RD(BX(1), BZ(-3)) && dav_bb_set(axis, e) &&
                        !dav_road_unmasked(&P, axis ? -BX(-1) : BX(-1), BZ(0)) &&   /* orthfix: the boulevard ENDS here, it does not go on past the band's first row (xsect 39's T keeps BV's opening box); masked cells count */
                        dav_bbend_on()) {                          /* task diagfix: DAVBBEND, a boulevard's three rows */
                        int bvx = 0, kk, dd;
                        for (kk = 0; kk < 3; kk++)
                            for (dd = 0; dd < 3; dd++) {
                                int ax_ = (e ? x + rows - 1 - kk : x + kk) + dd, zq_ = e ? z + rows - 1 - kk : z + kk;
                                DWORD v_ = rb_at(&P.b, axis ? -ax_ : ax_, zq_);
                                if (v_ && bv_is_piece((WORD)(v_ & 0xffff))) bvx = 1;
                            }
                        if (!bvx) { bend[e] = 4; continue; }
                    }
                    if (rows >= 3 && RD(BX(3), BZ(0)) && RD(BX(2), BZ(-1)) && RD(BX(3), BZ(-1)) && !RD(BX(1), BZ(1)) &&
                        !RD(BX(2), BZ(1)) && !RD(BX(3), BZ(1)))
                        bend[e] = 1;
                    else if (RD(BX(1), BZ(1)) && RD(BX(2), BZ(1)) && RD(BX(1), BZ(2)) && RD(BX(2), BZ(2)) &&
                             !RD(BX(0), BZ(1)) && !RD(BX(3), BZ(1)))
                        bend[e] = 2;
                }
                n = 0;
                for (k = 0; k < rows; k++) {                     /* along x: the straight cells of the last two rows */
                    int tb = k == 0 ? 0 : k == 1 ? 1 : 9, bb = k == rows - 1 ? 0 : k == rows - 2 ? 1 : 9;
                    if (!(bend[0] == 1 && tb <= 1))
                        dav_add(&P, &n, axis, x + k, z + k, 1, 0);
                    if (!(bend[0] == 1 && tb == 0) && !(bend[1] == 1 && bb == 0))
                        dav_add(&P, &n, axis, x + k + 1, z + k, 3, 0);
                    if (!(bend[1] == 1 && bb <= 1))
                        dav_add(&P, &n, axis, x + k + 2, z + k, 2, 0);
                }
                /* side cells: straight road arms along the row (W / E) or along a column (N / S) */
                for (k = 0; k < rows && ok; k++) {
                    int aa = x + k, zz = z + k;
                    side[k] = 0;
                    if (((bend[0] == 1 && k <= 1) || (bend[0] == 4 && k <= 2)) && RD(aa - 1, zz))   /* diagfix: 4 */
                        side[k] |= 4;                                             /* the straight avenue, not an arm */
                    else if (RD(aa - 1, zz) && !(XC(aa - 1, zz) & 1) && !DCL(aa - 1, zz)) {   /* diagx, diagbv */
                        if (RD(aa - 2, zz) && !DOUT(aa - 1, zz + 1) && !DOUT(aa - 2, zz + 1) && !DOUT(aa - 2, zz - 1)) {
                            side[k] |= 1;
                            dav_add_arm(&P, &na, axis, aa - 1, zz, 0); dav_add_arm(&P, &na, axis, aa - 2, zz, 0);
                        } else if (RD(aa - 1, zz + 1) && !DOUT(aa - 2, zz) && !DOUT(aa, zz + 1) && !DOUT(aa - 2, zz + 1) &&
                                   ncs < DAV_MAX_COLS) {
                            colS[ncs][0] = aa - 1; colS[ncs][1] = zz; ncs++;
                            dav_add_arm(&P, &na, axis, aa - 1, zz, 1); dav_add_arm(&P, &na, axis, aa - 1, zz + 1, 1);
                        } else if (g_dav_touch && !RD(aa - 2, zz) && !RD(aa - 1, zz + 1) && !DOUT(aa - 2, zz + 1) &&
                                   !DOUT(aa - 2, zz - 1) && !DOUT(aa, zz + 1)) {          /* task davtouch: a stub */
                            side[k] |= 1;
                            dav_add_stub(&P, &na, axis, aa - 1, zz, 1);
                        } else { ok = 0; why = "road beside the avenue is not a straight arm"; DBAD(aa - 1, zz); }
                    }
                    if (((bend[1] == 1 && k >= rows - 2) || (bend[1] == 4 && k >= rows - 3)) && RD(aa + 3, zz))
                        side[k] |= 4;                                             /* task diagfix: DAVBBEND */
                    else if (ok && RD(aa + 3, zz) && !(XC(aa + 3, zz) & 1) && !DCL(aa + 3, zz)) {
                        if (RD(aa + 4, zz) && !DOUT(aa + 3, zz - 1) && !DOUT(aa + 4, zz + 1) && !DOUT(aa + 4, zz - 1)) {
                            side[k] |= 2;
                            dav_add_arm(&P, &na, axis, aa + 3, zz, 0); dav_add_arm(&P, &na, axis, aa + 4, zz, 0);
                        } else if (RD(aa + 3, zz - 1) && !DOUT(aa + 4, zz) && !DOUT(aa + 2, zz - 1) && !DOUT(aa + 4, zz - 1) &&
                                   ncn < DAV_MAX_COLS) {
                            colN[ncn][0] = aa + 3; colN[ncn][1] = zz; ncn++;
                            dav_add_arm(&P, &na, axis, aa + 3, zz, 1); dav_add_arm(&P, &na, axis, aa + 3, zz - 1, 1);
                        } else if (g_dav_touch && !RD(aa + 4, zz) && !RD(aa + 3, zz - 1) && !DOUT(aa + 4, zz + 1) &&
                                   !DOUT(aa + 4, zz - 1) && !DOUT(aa + 2, zz - 1)) {      /* task davtouch: a stub */
                            side[k] |= 2;
                            dav_add_stub(&P, &na, axis, aa + 3, zz, -1);
                        } else { ok = 0; why = "road beside the avenue is not a straight arm"; DBAD(aa + 3, zz); }
                    }
                }
                /* junction cells (axis-space d, then real descriptor) */
#define JADD(AX, ZQ, D, O, E) do { if (nj < DAV_MAX_CELLS) { int d_ = (D); \
                    P.junc[nj].x = axis ? -(AX) : (AX); P.junc[nj].z = (ZQ); P.junc[nj].o = (BYTE)(O); P.junc[nj].e = (BYTE)(E); \
                    if (d_ == 1) { P.junc[nj].n = 2; P.junc[nj].s1 = DAV_AX_ST[axis][1]; P.junc[nj].s2 = DAV_AX_ST[axis][2]; } \
                    else { P.junc[nj].n = 1; P.junc[nj].s1 = DAV_AX_ST[axis][d_ == 0 ? 0 : 3]; P.junc[nj].s2 = 0; } \
                    if (P.junc[nj].n == 2 && P.junc[nj].s2 < P.junc[nj].s1) { BYTE t_ = P.junc[nj].s1; \
                        P.junc[nj].s1 = P.junc[nj].s2; P.junc[nj].s2 = t_; } \
                    nj++; } } while (0)
#define OADD(AX, ZQ, D) do { opn[nop][2 * (D)] = axis ? -(AX) : (AX); opn[nop][2 * (D) + 1] = (ZQ); } while (0)
                for (k = 0; k < rows && ok; k++) {
                    int aa = x + k, zz = z + k, e = 255, s3 = side[k] & 3;
                    if (!side[k]) continue;
                    if (g_dav_no && (s3 == 1 || s3 == 2)) {        /* task avdiag: a median opening (twin diagave) */
                        int fc = s3 == 1 ? 2 : 0, end = s3 == 1 ? 1 : 3, d;
                        if ((k == 0 && s3 == 1) || (k == rows - 1 && s3 == 2)) {   /* task diagfix: DAVBEND135 */
                            int bend = 0, q2;                    /* the package's bend set for this axis and end */
                            for (q2 = 0; q2 < g_dav_nmrg; q2++)
                                if (g_dav_mrg[q2].axis == axis && g_dav_mrg[q2].end == (k ? 2 : 3)) bend = 1;
                            if (bend && dav_b135_on() && nmg < 2 && rows >= 4) {
                                /* candidate (opt-in): the road meets the carriageway whose staircase starts the end
                                   row: the end's two rows hold the bend set (`davm <axis> 2|3 ...`: the far
                                   carriageway closes, the near one turns into the road); the road stays the arm it
                                   is, its cells keep their stock pieces */
                                mg[nmg][0] = k ? 2 : 3; mg[nmg][1] = k ? 2 : 1; mg[nmg][2] = zz; mg[nmg][3] = aa; nmg++;
                                /* DAVBENDSTUB (owner 2026-11-15): a one-cell road stub in the bend's inner corner
                                   (`davm <axis> 6|7 ...` names the cell and its piece) is absorbed by the set: written
                                   with that piece as an arm, instead of left to the stock tiler (a dead-end bulb) */
                                for (q2 = 0; q2 < g_dav_nmrg; q2++) {
                                    DavMrg *sq = &g_dav_mrg[q2];
                                    int sx = aa + sq->dx, sz = zz + sq->dz, sn = 0, j2;
                                    if (sq->axis != axis || sq->end != (k ? 6 : 7) || (MK(sx, sz) & 4)) continue;
                                    if (!RD(sx, sz)) {                 /* the game's piece writer may add the stair */
                                        if (nps < 2) {                 /* partner cell when the bend is written: */
                                            psx[nps] = axis ? -sx : sx; psz[nps] = sz;   /* read it again after */
                                            psp[nps] = sq->piece; pss[nps] = sq->state; nps++;
                                        }
                                        continue;
                                    }
                                    for (j2 = 0; j2 < 8; j2++) {               /* lone: no road but the band / road */
                                        int nx = sx + DAV_DIR[j2][0], nzz = sz + DAV_DIR[j2][1];
                                        if (RD(nx, nzz) && !(MK(nx, nzz) & 4) && !(nzz == zz && (k ? nx > aa + 2 : nx < aa)))
                                            sn++;
                                    }
                                    if (sn) continue;
                                    j2 = na;
                                    dav_add_arm(&P, &na, axis, sx, sz, sq->state);
                                    if (na > j2) { P.arm[j2].end = 2; P.arm[j2].piece = sq->piece; }
                                }
                                side[k] = 0;
                                InterlockedIncrement(&g_dav_n_b135);
                                continue;
                            }
                        }
                        if (k == 0 || k == rows - 1) {
                            ok = 0; why = "a road meets one carriageway in the avenue's end row";
                            if (s3 == 1) DBAD(aa - 1, zz); else DBAD(aa + 3, zz);                  /* task davtouch */
                            break;
                        }
                        if (nop >= DAV_MAX_OPN) { ok = 0; why = "too many median openings"; break; }
                        for (d = 0; d < 3; d++) JADD(aa + d, zz, d, 0, d == fc ? (axis ? 4 - end : end) : 255);
                        OADD(aa + 2 - fc, zz, 0); OADD(aa + 1, zz, 1); OADD(aa + fc, zz, 2); nop++;
                        continue;
                    }
                    if (side[k] == 3 && (k == 0 || k == rows - 1)) e = k == 0 ? 0 : 2;   /* stem: the far curb */
                    if (side[k] & 1) JADD(aa, zz, 0, 0, e);
                    if (side[k] == 3) JADD(aa + 1, zz, 1, 0, e);
                    if (side[k] & 2) JADD(aa + 2, zz, 2, 0, e);
                }
                for (k = 0; k < ncn && ok; k++) {                    /* a column enters at (x0, zz+1), its d2 cell */
                    int x0c = colN[k][0], zz = colN[k][1], cross = 0, t;
                    for (j = 0; j < ncs; j++) if (colS[j][0] == x0c && colS[j][1] == zz + 4) cross = 1;
                    if (!cross && g_dav_no) {                    /* task avdiag: a median opening, far curb S */
                        if (zz + 3 - z >= rows - 1) {
                            ok = 0; why = "a column road meets one carriageway near the avenue's end"; DBAD(x0c, zz); break;
                        }
                        if (nop >= DAV_MAX_OPN) { ok = 0; why = "too many median openings"; break; }
                        for (t = 1; t <= 3; t++) JADD(x0c, zz + t, x0c - (x + zz + t - z), 1, t == 3 ? 2 : 255);
                        OADD(x0c, zz + 1, 0); OADD(x0c, zz + 2, 1); OADD(x0c, zz + 3, 2); nop++;
                        continue;
                    }
                    for (t = 1; t <= (cross ? 3 : 1); t++) {
                        int zr = zz + t, kr = zr - z;
                        if (kr < 0 || kr >= rows) { ok = 0; why = "column road leaves the avenue's rows"; DBAD(x0c, zz); break; }
                        JADD(x0c, zr, x0c - (x + kr), 1, 255);
                    }
                }
                for (k = 0; k < ncs && ok; k++) {                    /* a column leaves from (x0, zz-1), its d0 cell */
                    int x0c = colS[k][0], zz = colS[k][1], crossed = 0, kr = zz - 1 - z;
                    for (j = 0; j < ncn; j++) if (colN[j][0] == x0c && colN[j][1] == zz - 4) crossed = 1;
                    if (crossed) continue;
                    if (g_dav_no) {                              /* task avdiag: a median opening, far curb N */
                        int t;
                        if (kr - 2 < 1 || kr >= rows) {
                            ok = 0; why = "a column road meets one carriageway near the avenue's end"; DBAD(x0c, zz); break;
                        }
                        if (nop >= DAV_MAX_OPN) { ok = 0; why = "too many median openings"; break; }
                        for (t = 1; t <= 3; t++) JADD(x0c, zz - t, t - 1, 1, t == 3 ? 0 : 255);
                        OADD(x0c, zz - 1, 0); OADD(x0c, zz - 2, 1); OADD(x0c, zz - 3, 2); nop++;
                        continue;
                    }
                    if (kr < 0 || kr >= rows) { ok = 0; why = "column road leaves the avenue's rows"; DBAD(x0c, zz); break; }
                    JADD(x0c, zz - 1, 0, 1, 255);
                }
#undef OADD
#undef JADD
                for (k = 0; k < nj; k++) *dav_markp(&P, P.junc[k].x, P.junc[k].z) |= 16;
                /* the drags' ends beyond the full rows; not past a junction row. A merge when only one staircase's two
                   cells go on for two rows: that staircase's next DAV_MERGE_ROWS rows join the band, the row after is
                   path (in its staircase's mask, not written: the stock tiler joins the single road on) */
                for (step = -1; step <= 1 && ok; step += 2) {
                    int zr = step < 0 ? z : z + rows - 1, ar = step < 0 ? x : x + rows - 1, pat[2] = { 0, 0 }, cont = 0;
                    e = step > 0;
                    if (bend[e] == 4) {                  /* task diagfix DAVBBEND: the set on the end's 3 rows, the */
                        if (nmg < 2) {                   /* boulevard cells beside them are path (BV's, kept) */
                            mg[nmg][0] = e ? 8 : 9; mg[nmg][1] = 1; mg[nmg][2] = zr; mg[nmg][3] = ar; nmg++;
                        }
                        for (k = 0; k < 3; k++)
                            for (j = 1; j <= 2; j++) {
                                int ak = e ? ar - k : ar + k, zk = e ? zr - k : zr + k, a2 = e ? ak + 2 + j : ak - j;
                                if (!RD(a2, zk) || npath >= 16) continue;
                                path[npath][0] = axis ? -a2 : a2; path[npath][1] = zk; npath++;
                                *dav_markp(&P, axis ? -a2 : a2, zk) |= 32;
                            }
                        continue;
                    }
                    if (bend[e]) {                       /* the straight cells: path; two virtual rows of both staircases */
                        int u, v;                        /* past the end hold the masks of a band that goes on */
                        for (v = -1; v <= 2; v++)
                            for (u = v; u <= v + 3; u++) {
                                int d = u - v, bits = 0, real = 0, cx = axis ? -BX(u) : BX(u), cz = BZ(v);
                                if (v >= 1 && d <= 2) bits = d == 0 ? 1 : d == 1 ? 3 : 2;
                                if (bend[e] == 1 && ((v == -1 && (u == 1 || u == 2)) || (v == 0 && (u == 1 || u == 2))))
                                    real = 1, bits = v == -1 ? (u == 1 ? 2 : 0) : (u == 1 ? 3 : 2);
                                if (bend[e] == 2 && v == 1 && (u == 1 || u == 2)) real = 1;
                                if (!e) bits = ((bits & 1) << 1) | ((bits & 2) >> 1);   /* turned: d 0 is B's side */
                                if ((!bits && !real) || npath >= 16) continue;
                                path[npath][0] = cx; path[npath][1] = cz; npath++;
                                *dav_markp(&P, cx, cz) |= (BYTE)((real ? 32 : 0) | bits);
                            }
                        continue;
                    }
                    if ((side[step < 0 ? 0 : rows - 1] & 3) || xend[e]) continue;   /* task diagx: or a crossing */
                    for (k = 1; k <= 2; k++)
                        for (j = 0; j < 3; j++) {
                            int axj = ar + step * k + j, zj = zr + step * k;
                            if (RD(axj, zj) && !(MK(axj, zj) & 8)) pat[k - 1] |= 1 << j;
                        }
                    if (pat[0] == 3 && pat[1] == 3) cont = 1;
                    if (pat[0] == 6 && pat[1] == 6) cont = 2;
                    if (cont && nmg < 2) {
                        mg[nmg][0] = step > 0 ? 0 : 1; mg[nmg][1] = cont; mg[nmg][2] = zr; mg[nmg][3] = ar; nmg++;
                        for (k = 1; k <= DAV_MERGE_ROWS + 1; k++)
                            for (j = cont - 1; j <= cont; j++) {
                                int axj = ar + step * k + j, zj = zr + step * k;
                                if (!RD(axj, zj)) continue;
                                if (k <= DAV_MERGE_ROWS) dav_add(&P, &n, axis, axj, zj, cont, 0);
                                else if (npath < 8) {
                                    path[npath][0] = axis ? -axj : axj; path[npath][1] = zj; npath++;
                                    *dav_markp(&P, axis ? -axj : axj, zj) |= (BYTE)(32 | cont);
                                }
                            }
                        continue;
                    }
                    for (k = 1;; k++) {
                        int got = 0, in3[3];
                        for (j = 0; j < 3; j++) {
                            int axj = ar + step * k + j, zj = zr + step * k;
                            in3[j] = RD(axj, zj) && !(MK(axj, zj) & 8);
                        }
                        if (g_dav_touch) {
                            /* task davtouch: only cells the drags' staircases reach: below (above) a band cell of the
                               row before, or after such a cell in this row along the drag. A road touching the end at
                               a corner is a touch (masked), not a drag end */
                            int c3[3], zj = zr + step * k;
                            for (j = 0; j < 3; j++) c3[j] = in3[j] && (MK(ar + step * k + j, zj - step) & 4);
                            if (step > 0) { for (j = 1; j < 3; j++) if (in3[j] && c3[j - 1]) c3[j] = 1; }
                            else for (j = 1; j >= 0; j--) if (in3[j] && c3[j + 1]) c3[j] = 1;
                            for (j = 0; j < 3; j++) in3[j] = c3[j];
                        }
                        for (j = 0; j < 3; j++) {
                            int axj = ar + step * k + j, zj = zr + step * k;
                            if (in3[j]) {
                                dav_add(&P, &n, axis, axj, zj, j == 0 ? 1 : j == 2 ? 2 : 0, step < 0 ? 1 : 2);
                                got = 1;
                            }
                        }
                        if (!got) break;
                    }
                }
#undef RD
#undef MK
#undef DOUT
#undef DBAD
#undef DCL
#undef BX
#undef BZ
#undef XC
                for (k = 0; k < n && (ok || tch); k++) {          /* task davtouch: tch = collect every touch */
                    int cx = P.cell[k].x, cz = P.cell[k].z;
                    {                                              /* task avdiagbreak: per side, for DAVGROW */
                        int sd = (cx <= x0 && x0 > 0 ? 1 : 0) | (cz <= z0 && z0 > 0 ? 2 : 0) |
                                 (cx >= x1 && x1 < W - 1 ? 4 : 0) | (cz >= z1 && z1 < H - 1 ? 8 : 0);
                        if (sd) { border = 1; bsd |= sd; }
                    }
                    for (j = 0; j < 8 && (ok || tch); j++) {       /* isolated: no other road touches the band */
                        int qx = cx + DAV_DIR[j][0], qz = cz + DAV_DIR[j][1];
                        if (rb_at(&P.b, qx, qz) && !(dav_mark(&P, qx, qz) & 44) && !(dav_xm(&P, qx, qz) & 1) &&
                            !dbv_claimed(qx, qz)) {                  /* task diagx, task diagbv */
                            ok = 0; why = "touches road";
                            if (g_dav_touch) { tch = 1; dav_bad(&P, qx, qz); }     /* task davtouch */
                        }
                    }
                    if (P.cell[k].pref) {
                        if (namb < DAV_MAX_AMB) amb[namb++] = k; else ok = 0;
                    }
                }
                /* the split: each ambiguous end cell is its end's staircase (0), the other one (1) or both (2) */
                for (ncombo = 1, k = 0; k < namb; k++) ncombo *= 3;
                for (combo = 0; ok && combo < ncombo; combo++) {
                    int c = combo, cost = 0;
                    for (k = 0; k < namb; k++, c /= 3) {
                        int ch = c % 3, pref = P.cell[amb[k]].pref;
                        BYTE *m = dav_markp(&P, P.cell[amb[k]].x, P.cell[amb[k]].z);
                        *m = (BYTE)((*m & 0xf8) | 4 | (ch == 2 ? 3 : ch == 0 ? pref : 3 - pref));
                        cost += ch == 2 ? 100 : ch;
                    }
                    if (cost < bestcost && dav_valid(&P, n)) { best = combo; bestcost = cost; }
                }
                if (ok && best < 0) { ok = 0; why = "no split into two lone staircases"; }
                if (ok) {
                    int c = best;
                    for (k = 0; k < namb; k++, c /= 3) {
                        int ch = c % 3, pref = P.cell[amb[k]].pref;
                        BYTE *m = dav_markp(&P, P.cell[amb[k]].x, P.cell[amb[k]].z);
                        *m = (BYTE)((*m & 0xf8) | 4 | (ch == 2 ? 3 : ch == 0 ? pref : 3 - pref));
                    }
                }
                for (k = 0; k < nmg && ok; k++) {                  /* merge cells: (piece, state) from the case table */
                    for (j = 0; j < g_dav_nmrg && ok; j++) {
                        DavMrg *q = &g_dav_mrg[j];
                        int ax = mg[k][3] + q->dx, cz = mg[k][2] + q->dz, cx = axis ? -ax : ax;
                        if (q->axis != axis || q->end != mg[k][0] || q->cont != mg[k][1]) continue;
                        if (!(dav_mark(&P, cx, cz) & 4) || nmc >= 32) { ok = 0; why = "merge cell is not band road"; break; }
                        *dav_markp(&P, cx, cz) |= 64;
                        mcx[nmc] = cx; mcz[nmc] = cz; mcw[nmc] = ((DWORD)q->piece << 8) | q->state; nmc++;
                    }
                }
                for (k = 0; k < n && ok; k++) {                    /* pieces */
                    int cx = P.cell[k].x, cz = P.cell[k].z, m = dav_mark(&P, cx, cz);
                    DWORD va, vb;
                    if (dav_xm(&P, cx, cz) & 2) {                  /* task diagx: the crossing's piece */
                        for (j = 0; j < nxw; j++) if (P.xwx[j] == cx && P.xwz[j] == cz) P.want[k] = P.xww[j];
                        continue;
                    }
                    if (m & 64) {
                        for (j = 0; j < nmc; j++) if (mcx[j] == cx && mcz[j] == cz) P.want[k] = mcw[j];
                        continue;
                    }
                    if (m & 16) {
                        for (j = 0; j < nj; j++)
                            if (P.junc[j].x == cx && P.junc[j].z == cz) {
                                P.want[k] = dav_junc_of(P.junc[j].n, P.junc[j].s1, P.junc[j].s2, P.junc[j].o, P.junc[j].e);
                                break;
                            }
                        if (j == nj || !P.want[k]) {
                            int a2;
                            ok = 0; why = "no junction piece declared";
                            for (a2 = 0; a2 < na && g_dav_touch; a2++)       /* task davtouch: its arms touch */
                                if (P.arm[a2].x - cx <= 1 && cx - P.arm[a2].x <= 1 && P.arm[a2].z - cz <= 1 && cz - P.arm[a2].z <= 1)
                                    dav_bad(&P, P.arm[a2].x, P.arm[a2].z);
                        }
                        continue;
                    }
                    va = (m & 1) ? g_dav_lone[dav_own_mask(&P, cx, cz, 1)] : 0;
                    vb = (m & 2) ? g_dav_lone[dav_own_mask(&P, cx, cz, 2)] : 0;
                    if (va && vb) {
                        WORD mid;
                        va--; vb--;
                        mid = dav_mid_of((WORD)(va >> 8), (WORD)(vb >> 8), (int)((vb - va) & 3));
                        if (!mid) { ok = 0; why = "no middle piece declared"; break; }
                        P.want[k] = ((DWORD)mid << 8) | (va & 0xff);
                    } else if (va || vb) {
                        DWORD v = (va ? va : vb) - 1;
                        int other = va ? 2 : 1, beside = 0, dx;
                        WORD outer = (v >> 8) == 35 ? dav_mid_of(35, 0, 0) : 0;
                        for (dx = -2; dx <= 2 && outer && !beside; dx++)  /* the other road beside it in its row */
                            if (dx) beside = (dav_mark(&P, cx + dx, cz) & other) != 0;
                        P.want[k] = beside ? (((DWORD)outer << 8) | (v & 0xff)) : v;
                    } else { ok = 0; break; }
                }
                /* task avdiag: a straight avenue the band bends into or crosses must convert to one-way halves too
                   (program rule: else the diagonal stays the stock ladder); before writing, AVL's dry-run predicate;
                   in the post-AVL put-back, AVL's band map */
#define BX(u) (e ? x + rows - 1 + (u) : x + 2 - (u))
#define BZ(v) (e ? z + rows - 1 + (v) : z - (v))
#define STRAIGHT_OK(cx_, cz_, away_) (g_dav_post ? (avl_dir((cx_), (cz_)) >= 0 || dav_bv_outer(&P.b, (cx_), (cz_))) /* orthfix DAVBVOUTER */ : (avl_band_ok((cx_), (cz_), (away_)) ||                                       dav_bv_oneway(&P.b, (cx_), (cz_)) || dav_bv_outer(&P.b, (cx_), (cz_))))     /* task diagfix: DAVBVBEND; orthfix DAVBVOUTER */
                for (e = 0; e < 2 && ok && (g_dav_u[0] || g_dav_nn || g_dav_nt); e++) {
                    int bx, bz, away;
                    if (bend[e] == 2) {                               /* along z, columns u 1 / 2 go on */
                        bx = BX(1); bz = BZ(1); away = e ? 2 : 0;
                    } else if (bend[e] == 1) {                        /* along x, rows v -1 / 0 go on past d2 */
                        bx = BX(3); bz = BZ(0); away = (e ? 1 : 3) ^ (axis ? 2 : 0);
                    } else continue;
                    if (STRAIGHT_OK(axis ? -bx : bx, bz, away)) { sok[e] = 1; sox[e] = axis ? -bx : bx; soz[e] = bz; }
                    else {
                        if (!nokeep && !g_dav_post && !g_dav_probe && dav_keep_on()) {   /* task avjunc: DAVKEEP, */
                            if (!pend) { pendx = axis ? -bx : bx; pendz = bz; }     /* decided once the band's */
                            pend |= 1;                                               /* pieces are known (below) */
                            continue;
                        }
                        /* task avrbtchain: DAVTWO, a plain band (no junction, arm, merge, crossing, touch) is written
                           with the two-way twins instead of being left to the ladder */
                        if (!nj && !na && !nmg && !nxm && !nxw && !ntry && !g_dav_probe && dav_two_on()) {
                            if (!two) { two = 1; twx = axis ? -bx : bx; twz = bz; }
                            continue;
                        }
                        ok = 0; why = "the straight avenue it bends into stays two-way";
                        InterlockedIncrement(&g_dav_n_avl);
                        if (!dry && !g_dav_probe)                     /* task avrbtchain: this refusal was silent */
                            logf("dav: %s: band axis %d from (%d,%d), %d row(s), left to the stock tiler (the 43/11203 "
                                 "ladder): the straight avenue it bends into at (%d,%d) stays two-way%s", who, axis,
                                 axis ? -x : x, z, rows, axis ? -bx : bx, bz, g_dav_post ? " (post-AVL)" : "");
                    }
                }
                if (ok && two && g_dav_post && !dry)                 /* task avrbtchain: a one-way straight on a DAVTWO */
                    for (e = 0; e < 2; e++)                          /* band: AVL re-decides it (its end is no avlj join) */
                        if (sok[e]) {
                            if (!g_dav_sask) { g_dav_sbox[0] = g_dav_sbox[2] = sox[e]; g_dav_sbox[1] = g_dav_sbox[3] = soz[e]; }
                            g_dav_sbox[0] = min(g_dav_sbox[0], sox[e]); g_dav_sbox[1] = min(g_dav_sbox[1], soz[e]);
                            g_dav_sbox[2] = max(g_dav_sbox[2], sox[e]); g_dav_sbox[3] = max(g_dav_sbox[3], soz[e]);
                            g_dav_sask = 1;
                        }
                if (ok && two) {                                     /* task avrbtchain: DAVTWO, middle pieces -> twins */
                    for (k = 0; k < n && ok; k++) {
                        WORD p = (WORD)(P.want[k] >> 8), tw;
                        if (!dav_is_mid(p)) continue;               /* lone stock 35 / 18004 / 1999: stock two-way lanes */
                        tw = dav_twin_of(p);
                        if (!tw) { ok = 0; why = "the straight avenue it bends into stays two-way (no two-way twin)"; }
                        else P.want[k] = ((DWORD)tw << 8) | (P.want[k] & 0xff);
                    }
                    if (!ok) InterlockedIncrement(&g_dav_n_avl);
                }
                if (ok && (g_dav_u[0] || g_dav_nn || g_dav_nt) && nxw) {   /* the crossings' straight avenue cells */
                    int sx_ = 0, sz_ = 0, ns = 0;
                    for (j = 0; j < nxw; j++)
                        if ((P.xww[j] >> 8) != 11204) { sx_ += P.xwx[j]; sz_ += P.xwz[j]; ns++; }
                    for (j = 0; j < nxw && ok && ns; j++) {
                        int st = P.xww[j] & 3, away;
                        if ((P.xww[j] >> 8) != 11204) continue;
                        if (st % 2 == 0) away = P.xwx[j] * ns > sx_ ? 1 : 3;          /* band along x: E / W */
                        else away = P.xwz[j] * ns > sz_ ? 2 : 0;                     /* along z: S / N */
                        {   /* task avdiag: beside a skewed crossing the cell's other half is a stock T (no AVL row
                               there); step out along the avenue, away from the crossing, to the first row AVL sees */
                            int q, sok = 0, sx = away == 1 ? 1 : away == 3 ? -1 : 0, sz = away == 2 ? 1 : away == 0 ? -1 : 0;
                            for (q = 0; q <= 3 && !sok; q++)
                                sok = STRAIGHT_OK(P.xwx[j] + sx * q, P.xwz[j] + sz * q, away);
                            if (!sok && !nokeep && !g_dav_post && !g_dav_probe && dav_keep_on()) {   /* avjunc: DAVKEEP */
                                if (!pend) { pendx = P.xwx[j]; pendz = P.xwz[j]; }
                                pend |= 2;
                            } else if (!sok) {
                                ok = 0; why = "the straight avenue it crosses stays two-way";
                                InterlockedIncrement(&g_dav_n_avl);
                            }
                        }
                    }
                }
#undef STRAIGHT_OK
#undef BX
#undef BZ
                /* task avdiag: the one-way roles. A free end (no bend, crossing, junction or merge there): its last middle
                   cell (both carriageways, extreme along the band) holds the U-turn; the band cells past it carry none */
                for (e = 0; e < 2 && ok && !two && g_dav_u[0]; e++) {            /* task avrbtchain: no roles if DAVTWO */
                    int merge_here = 0, best_k = -1, bs = 0, s;
                    if (bend[e] || xend[e] || (side[e ? rows - 1 : 0] & 3)) continue;
                    for (j = 0; j < nmg; j++) if ((mg[j][0] & 1) == (e ? 0 : 1)) merge_here = 1;   /* diagfix: & 1 */
                    if (merge_here) continue;
                    for (k = 0; k < n; k++) {
                        int cx = P.cell[k].x, cz = P.cell[k].z;
                        if ((dav_mark(&P, cx, cz) & 3) != 3) continue;
                        s = (axis ? -cx : cx) + cz;
                        if (best_k < 0 || (e ? s > bs : s < bs)) { best_k = k; bs = s; }
                    }
                    if (best_k < 0) continue;
                    if ((P.want[best_k] >> 8) == dav_mid_of(35, 35, 2))         /* 20500: the U-turn variant */
                        P.want[best_k] = ((DWORD)g_dav_u[(e != 0) ^ (axis != 0)] << 8) | (P.want[best_k] & 0xff);
                    for (k = 0; k < n; k++) {
                        int cx = P.cell[k].x, cz = P.cell[k].z;
                        WORD r;
                        s = (axis ? -cx : cx) + cz;
                        if (k == best_k || !(e ? s > bs : s < bs)) continue;
                        r = dav_role(g_dav_n, g_dav_nn, (WORD)(P.want[k] >> 8));
                        if (r) P.want[k] = ((DWORD)r << 8) | (P.want[k] & 0xff);
                    }
                }
                /* task avsweep: DAVSQEND, an even free end's row drawn square across the band (twins, states kept) */
                for (e = 0; e < 2 && ok && !two && davq_on(); e++) {
                    int merge_here = 0, best_k = -1, bs = 0, s, mx, mz, nrow = 0, beyond = 0, q[2] = { -1, -1 };
                    if (bend[e] || xend[e] || (side[e ? rows - 1 : 0] & 3)) continue;
                    for (j = 0; j < nmg; j++) if ((mg[j][0] & 1) == (e ? 0 : 1)) merge_here = 1;
                    if (merge_here) continue;
                    for (k = 0; k < n; k++) {                      /* the end's last middle cell, as the roles found it */
                        int cx = P.cell[k].x, cz = P.cell[k].z;
                        if ((dav_mark(&P, cx, cz) & 3) != 3) continue;
                        s = (axis ? -cx : cx) + cz;
                        if (best_k < 0 || (e ? s > bs : s < bs)) { best_k = k; bs = s; }
                    }
                    if (best_k < 0 || !g_davq_t[(WORD)(P.want[best_k] >> 8)]) continue;   /* 20501 / 20502 only */
                    mx = P.cell[best_k].x; mz = P.cell[best_k].z;
                    for (k = 0; k < n; k++) {
                        int cx = P.cell[k].x, cz = P.cell[k].z;
                        if (k == best_k) continue;
                        if (cz == mz && (cx == mx - 1 || cx == mx + 1)) { if (nrow < 2) q[nrow] = k; nrow++; continue; }
                        s = (axis ? -cx : cx) + cz;
                        if (e ? s > bs : s < bs) beyond = 1;        /* a cell past the end row: a tail, not an even end */
                    }
                    if (beyond || nrow != 2 || !g_davq_t[(WORD)(P.want[q[0]] >> 8)] ||
                        !g_davq_t[(WORD)(P.want[q[1]] >> 8)]) continue;
                    P.want[best_k] = ((DWORD)g_davq_t[(WORD)(P.want[best_k] >> 8)] << 8) | (P.want[best_k] & 0xff);
                    for (k = 0; k < 2; k++)
                        P.want[q[k]] = ((DWORD)g_davq_t[(WORD)(P.want[q[k]] >> 8)] << 8) | (P.want[q[k]] & 0xff);
                    if (!dry && !g_dav_probe) InterlockedIncrement(&g_dav_n_sq);
                }
                for (k = 0; k < n && ok && g_dav_nt; k++) {        /* a T: the junction's road arrives from one side */
                    int cx = P.cell[k].x, cz = P.cell[k].z, arms = 0, q;
                    WORD r = dav_role(g_dav_t, g_dav_nt, (WORD)(P.want[k] >> 8));
                    if (!r || !(dav_mark(&P, cx, cz) & 16)) continue;
                    for (j = 0; j < nj; j++) if (P.junc[j].x == cx && P.junc[j].z == cz) break;
                    if (j == nj) continue;
                    for (q = -1; q <= 1; q += 2) {
                        int nx = cx + (P.junc[j].o ? 0 : q), nz = cz + (P.junc[j].o ? q : 0), a2;
                        if (dav_mark(&P, nx, nz) & 16) { arms++; continue; }
                        for (a2 = 0; a2 < na; a2++) if (P.arm[a2].x == nx && P.arm[a2].z == nz) { arms++; break; }
                    }
                    if (arms == 1) P.want[k] = ((DWORD)r << 8) | (P.want[k] & 0xff);
                }
                for (j = 0; j < nop && ok; j++) {                  /* task avdiag: a median opening's near / median cell */
                    int c2;
                    for (c2 = 0; c2 < 2; c2++)
                        for (k = 0; k < n; k++) {
                            WORD r;
                            int s, lx = 1, lz = 0, t, fx, fz;
                            if (P.cell[k].x != opn[j][2 * c2] || P.cell[k].z != opn[j][2 * c2 + 1]) continue;
                            r = dav_role(g_dav_o, g_dav_no, (WORD)(P.want[k] >> 8));
                            if (!r) break;
                            s = (int)(P.want[k] & 0xff);
                            if (c2 == 1) {                           /* the far end on local +x (20512) / +z (20513) */
                                if ((P.want[k] >> 8) == 20513) { lx = 0; lz = 1; }   /* of its own frame (art, lanes) */
                                for (t = 0; t < s; t++) { int q = lx; lx = -lz; lz = q; }
                                fx = opn[j][4] - P.cell[k].x; fz = opn[j][5] - P.cell[k].z;
                                if (lx * fx + lz * fz < 0) s = (s + 2) & 3;
                            }
                            P.want[k] = ((DWORD)r << 8) | (DWORD)s;
                            break;
                        }
                }
                if (ok && pend) {                                  /* task avjunc: DAVKEEP, the deferred refusal */
                    int same = 1;
                    for (k = 0; k < n + na + nxw && same; k++) {
                        int cx, cz;
                        DWORD want;
                        if (k < n) { cx = P.cell[k].x; cz = P.cell[k].z; want = P.want[k]; }
                        else if (k < n + na) {
                            cx = P.arm[k - n].x; cz = P.arm[k - n].z;
                            want = ((DWORD)(P.arm[k - n].end == 2 ? P.arm[k - n].piece :
                                            P.arm[k - n].end ? 11225 : 29) << 8) | P.arm[k - n].o;
                        } else {
                            cx = P.xwx[k - n - na]; cz = P.xwz[k - n - na]; want = P.xww[k - n - na];
                            if (dav_mark(&P, cx, cz) & 4) continue;
                        }
                        if (dbv_claimed(cx, cz)) continue;
                        if (!dav_same(rb_at(&P.b, cx, cz), want)) same = 0;
                    }
                    if (same) {
                        if (!dry && !(psides && bsd)) {
                            static volatile LONG nlk;
                            InterlockedIncrement(&g_dav_n_keep);
                            if (InterlockedIncrement(&nlk) <= 200 || strcmp(who, "load"))
                                logf("dav: %s: band axis %d from (%d,%d), %d row(s), unchanged: the straight avenue it %s at "
                                     "(%d,%d) reads two-way before the other blocks wrote - kept, the post-AVL pass "
                                     "decides (DAVKEEP)", who, axis, axis ? -x : x, z, rows,
                                     (pend & 2) ? "crosses" : "bends into", pendx, pendz);
                        }
                    } else if (!strcmp(who, "edit") && dav_defer_on()) {   /* task avjunc: DAVDEFER, a changed band */
                        if (!dry && !(psides && bsd)) {                     /* in an edit is written as it wants; */
                            static volatile LONG nld;                        /* the post-AVL pass decides */
                            InterlockedIncrement(&g_dav_n_defer);
                            if (InterlockedIncrement(&nld) <= 200)
                                logf("dav: %s: band axis %d from (%d,%d), %d row(s): the straight avenue it %s at (%d,%d) "
                                     "reads two-way before the other blocks wrote - written one-way, the post-AVL pass "
                                     "decides (DAVDEFER)", who, axis, axis ? -x : x, z, rows,
                                     (pend & 2) ? "crosses" : "bends into", pendx, pendz);
                        }
                    } else {                                       /* the band changed: judged as before */
                        DAV_SCRATCH_CLEAR();
                        nokeep = 1;
                        goto dav_retry;
                    }
                }
                /* task davtouch: refused for a touching road -> judge the band again with those cells masked */
                if (!ok && g_dav_touch && P.nbad && ntry < DAV_TOUCH_TRIES) {
                    DAV_SCRATCH_CLEAR();
                    if (dav_mask(&P)) { ntry++; goto dav_retry; }
                }
                if (nst[1] < DAV_MAX_ST) {                         /* task diagx: this round's status */
                    P.st[1][nst[1]].axis = (BYTE)axis; P.st[1][nst[1]].x = x; P.st[1][nst[1]].z = z;
                    P.st[1][nst[1]].ok = (BYTE)ok; nst[1]++;
                }
                if (g_dav_probe && !dry)                           /* task avdiag: dav_band_ok's question */
                    for (k = 0; k < n; k++)
                        if (P.cell[k].x == g_dav_pq[0] && P.cell[k].z == g_dav_pq[1]) g_dav_pr = ok;
                if (!dry && psides) allsd |= bsd;                /* task avdiagbreak: DAVGROW */
                if (ok && !dry && !g_dav_probe && !(psides && bsd)) {   /* DAVGROW: a cut band is decided wider */
                    int nxk = 0;                                   /* task diagfix: DAVXNET cells kept */
                    nb++;
                    for (k = 0; k < n + na + nxw; k++) {
                        int cx, cz;
                        DWORD want, cur;
                        int pos[3];
                        if (k < n) { cx = P.cell[k].x; cz = P.cell[k].z; want = P.want[k]; }
                        else if (k < n + na) {
                            cx = P.arm[k - n].x; cz = P.arm[k - n].z;
                            want = ((DWORD)(P.arm[k - n].end == 2 ? P.arm[k - n].piece :          /* diagfix: bend stub */
                                            P.arm[k - n].end ? 11225 : 29) << 8) | P.arm[k - n].o;   /* davtouch: stub */
                        } else {                                   /* the crossings' cells outside the band */
                            cx = P.xwx[k - n - na]; cz = P.xwz[k - n - na]; want = P.xww[k - n - na];
                            if (dav_mark(&P, cx, cz) & 4) continue;
                        }
                        cur = rb_at(&P.b, cx, cz);
                        if (keep && (k < n || k >= n + na || P.arm[k - n].end == 2) && cx >= x0 && cz >= z0 && cx <= x1 &&
                            cz <= z1)                                       /* diagfix: a bend stub is ours, kept */
                            keep[(cz - z0) * P.b.w + (cx - x0)] = 1;
                        if (dbv_claimed(cx, cz)) continue;          /* task diagbv: DBV writes its own cells */
                        if (dav_xnet(cur)) {                        /* task diagfix: a rail / highway crossing stays */
                            nw += davxn_write(mgr, lay, cx, cz, cur, want);   /* task diagxnet: DAVXN, its variant */
                            nxk++;
                            continue;
                        }
                        if ((k >= n + na || (dav_xm(&P, cx, cz) & 2)) && dav_xavl_keep(want, cur)) {   /* DAVXAVL */
                            InterlockedIncrement(&g_dav_n_xavl);
                            continue;
                        }
                        if (cur && bv_is_piece((WORD)(cur & 0xffff)) && dav_bvbend_on()) {   /* task diagfix: DAVBVBEND */
                            InterlockedIncrement(&g_dav_n_bvyield);
                            continue;
                        }
                        cut_wrote(&cg, cx, cz, want);               /* task avdiagbreak */
                        if ((((cur & 0xffff) << 8) | ((cur >> 16) & 3)) == want) continue;
                        if (davrj_keeps(cur, want)) continue;   /* task diagfix 80: a DAVRAMPJ joint is this 20505 */
                        pos[0] = cx << 8; pos[1] = cz << 8; pos[2] = 0;
                        ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, want, -1, 8, 0);
                        nw++;
                        if (k >= n && k < n + na && P.arm[k - n].end == 1) InterlockedIncrement(&g_dav_n_stub);   /* davtouch */
                    }
                    for (j = 0; j < nps; j++) {                    /* task diagfix DAVBENDSTUB: a stub the write made */
                        DWORD sv = rb_read(mgr, lay, psx[j], psz[j], W, H);
                        int pos2[3], j3, lone = 1, held = 0;
                        if (!sv) continue;
                        if (dav_is_mid((WORD)(sv & 0xffff))) {     /* task avsweep: DAVSTUBKEEP, its own piece */
                            if ((WORD)(sv & 0xffff) != psp[j] || !dav_stubkeep_on()) continue;
                            held = 1;
                        }
                        for (j3 = 0; j3 < 8 && lone; j3++) {       /* its neighbours: band cells and the road only */
                            int nx = psx[j] + DAV_DIR[j3][0], nz2 = psz[j] + DAV_DIR[j3][1];
                            DWORD nv = rb_read(mgr, lay, nx, nz2, W, H);
                            if (nv && !(dav_mark(&P, nx, nz2) & 12)) lone = 0;
                        }
                        if (!lone) continue;
                        if (held && (int)((sv >> 16) & 3) == pss[j]) {        /* task avsweep: DAVSTUBKEEP */
                            if (keep && psx[j] >= x0 && psz[j] >= z0 && psx[j] <= x1 && psz[j] <= z1)
                                keep[(psz[j] - z0) * P.b.w + (psx[j] - x0)] = 1;
                            if (!dry && !g_dav_probe) InterlockedIncrement(&g_dav_n_stubkeep);
                            continue;
                        }
                        pos2[0] = psx[j] << 8; pos2[1] = psz[j] << 8; pos2[2] = 0;
                        ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos2, ((DWORD)psp[j] << 8) | pss[j], -1, 8, 0);
                        nw++;
                        if (keep && psx[j] >= x0 && psz[j] >= z0 && psx[j] <= x1 && psz[j] <= z1)
                            keep[(psz[j] - z0) * P.b.w + (psx[j] - x0)] = 1;
                        logf("dav: %s: (%d,%d) one-cell stub in a 135-degree bend -> %u (DAVBENDSTUB)", who, psx[j], psz[j],
                             psp[j]);
                    }
                    if (nxk) {                                     /* task diagfix: DAVXNET */
                        InterlockedExchangeAdd(&g_dav_n_xnet, nxk);
                        if (nw || !strcmp(who, "load"))
                            logf("dav: %s: band axis %d from (%d,%d): %d rail / highway crossing cell(s) kept (DAVXNET)",
                                 who, axis, axis ? -x : x, z, nxk);
                    }
                    if (ntry) {                                    /* task davtouch */
                        InterlockedIncrement(&g_dav_n_touch);
                        if (nw || !strcmp(who, "load"))
                            logf("dav: %s: band axis %d from (%d,%d) kept: %d touching road cell(s) left to the stock tiler "
                                 "(DAVTOUCH, %d tries)", who, axis, axis ? -x : x, z, P.nfor, ntry);
                    }
                    if (nw || !strcmp(who, "load"))
                        logf("dav: %s: band axis %d, %d row(s) from (%d,%d), %d cell(s), %d junction cell(s), %d arm "
                             "cell(s), %d merge(s), bends %d/%d, %d crossing(s), %d written", who, axis, rows,
                             axis ? -x : x, z, n, nj, na, nmg, bend[0], bend[1], nxm, nw);
                    if (two) {                                     /* task avrbtchain: DAVTWO */
                        InterlockedIncrement(&g_dav_n_two);
                        InterlockedExchangeAdd(&g_dav_n_two_cells, nw);
                        if (nw || !strcmp(who, "load"))
                            logf("dav: %s: band axis %d from (%d,%d) written with the two-way look (DAVTWO): the straight "
                                 "avenue it bends into at (%d,%d) stays two-way%s", who, axis, axis ? -x : x, z, twx, twz,
                                 g_dav_post ? " (post-AVL)" : "");
                    }
                    nwall += nw;
                    nxall += nxm;
                } else if (!ok && !dry && !g_dav_probe && (nj || na || nxm || ntry)) {   /* davtouch: ntry */
                    logf("dav: %s: band axis %d from (%d,%d) with %d junction cell(s), %d crossing(s) left to the stock "
                         "tiler: %s", who, axis, axis ? -x : x, z, nj, nxm, why);
                }
                DAV_SCRATCH_CLEAR();
              }
            }
    }
    dav_unmask(&P);                                                    /* task davtouch */
#undef DAV_SCRATCH_CLEAR
    if (done) break;
    /* stable when this round's statuses equal the last round's (same bands in the same order) */
    if (round > 0 && nst[0] == nst[1]) {
        for (k = 0; k < nst[1]; k++)
            if (P.st[0][k].ok != P.st[1][k].ok || P.st[0][k].x != P.st[1][k].x || P.st[0][k].z != P.st[1][k].z ||
                P.st[0][k].axis != P.st[1][k].axis) break;
        if (k == nst[1]) done = 1;
    }
    if (round >= 6) done = 1;
    { DavSt *tmp = P.st[0]; P.st[0] = P.st[1]; P.st[1] = tmp; nst[0] = nst[1]; }
    }
    /* middle and junction pieces in the area (one cell in from the read border) that no band kept: back to stock.
       task avdiagbreak: not when the read window cuts their run, or the whole-map pass comes anyway (cut_hold) */
    if (keep && cut_hold(&cg, &P.b, border, dav_is_mid_or_twin, keep, dbv_claimed, who, "dav")) border = 1;   /* the whole-map pass decides (avrbtchain: twins too) */
    else if (keep)
        for (z = z0 + 1; z < z1; z++)
            for (x = x0 + 1; x < x1; x++) {
                DWORD v = rb_at(&P.b, x, z);
                int rect[6];
                if (davxn_back(mgr, lay, v, x, z, keep[(z - z0) * P.b.w + (x - x0)] || dbv_claimed(x, z), who)) {
                    nrev++;                                      /* task diagxnet: DAVXN piece no band keeps */
                    continue;
                }
                if (!v || !dav_is_mid_or_twin((WORD)(v & 0xffff)) || keep[(z - z0) * P.b.w + (x - x0)] || dbv_claimed(x, z))
                    continue;                                    /* task diagbv: claimed cells are DBV's */
                rect[0] = x << 8; rect[1] = z << 8; rect[2] = 0; rect[3] = x << 8; rect[4] = z << 8; rect[5] = 0;
                ((PFN_Retile)VT(mgr, 0xb0))(mgr, 0, rect, 3);
                nrev++;
                logf("dav: %s: (%d,%d) avenue piece %lu no longer in a band -> stock retile", who, x, z, v & 0xffff);
            }
    if (keep && nrev) cut_reput(&cg, mgr, lay, who, "dav");    /* task avdiagbreak: the run-wide retile's damage */
    if (keep && !g_dav_probe) davrj_post(mgr, lay, x0, z0, x1, z1, W, H, who);   /* task diagfix 80: DAVRAMPJ joints */
    if (psides) *psides = allsd | (keep ? cg.sides : 0);       /* task avdiagbreak: DAVGROW */
    if (keep) cut_end(&cg);
    VirtualFree(mem, 0, MEM_RELEASE);
    InterlockedExchangeAdd(&g_dav_n_bands, nb);
    InterlockedExchangeAdd(&g_dav_n_cells, nwall);
    InterlockedExchangeAdd(&g_dav_n_rev, nrev);
    InterlockedExchangeAdd(&g_dav_n_x, nxall);
    return border;
}

/* cells [x0..x1] x [z0..z1] were edited (the retile pass's work box) or the whole map (load).
   task avdiagbreak (DAVGROW, like avslow's DBVGROW / BVGROW): a window that cuts a band, or a stale run DAVCUT holds,
   used to go straight to a whole-map pass (every edit near a long diagonal avenue on 1024 read the whole map). Now the
   window grows on the cut sides, by 64 cells and then doubling, until nothing is cut (the whole map at worst). Cut bands
   are not written in a cut window. Off: SC3NETMOD_DAVGROW=0 (straight to the whole map, as before). */
/* task diagfix (round 2026-11-14b, xsect case 64 broken by building case 76): DAVDBVWIN. DBV runs first in an edit and
   claims the cells of every diagonal boulevard it accepts in ITS window; DAV skips claimed cells. When DAV's window grows
   (DAVGROW: a cut diagonal avenue) past DBV's, a diagonal boulevard there was never judged in this edit, and DAV read it
   as a diagonal avenue with a touching third staircase (DAVTOUCH masks it) and wrote 28 avenue pieces over case 64's
   boulevard: `dav: edit: band axis 0, 13 row(s) from (63,117) ... 28 written` (the xsect sweep log has it too). Now a
   DAV window outside DBV's runs DBV over it first (DBV's own rules, claims and writes: what a whole-map pass gives).
   g_dbv_win = the last window dbv_run judged (sc3netmod_dbv.c sets it). Off: SC3NETMOD_DAVDBVWIN=0. */
static int g_dbv_win[4] = { 0, 0, -1, -1 };
static int g_dav_dbvwin = -1;
static volatile LONG g_dav_n_dbvwin;

static void dav_dbv_cover(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    if (g_dav_dbvwin < 0) {
        g_dav_dbvwin = !env_off("SC3NETMOD_DAVDBVWIN");
        logf("dav: DAVDBVWIN %s (DBV judges a grown DAV window first, SC3NETMOD_DAVDBVWIN)", g_dav_dbvwin ? "on" : "off");
    }
    if (!g_dav_dbvwin || g_dav_probe || !g_dbv_out) return;
    if (x0 >= g_dbv_win[0] && z0 >= g_dbv_win[1] && x1 <= g_dbv_win[2] && z1 <= g_dbv_win[3]) return;
    InterlockedIncrement(&g_dav_n_dbvwin);
    logf("dav: %s: window (%d,%d)-(%d,%d) is outside DBV's (%d,%d)-(%d,%d) - DBV judges it first (DAVDBVWIN)", who, x0, z0,
         x1, z1, g_dbv_win[0], g_dbv_win[1], g_dbv_win[2], g_dbv_win[3]);
    dbv_run(mgr, x0, z0, x1, z1, who);
}

static void dav_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    int W = (*(int *)(mgr + 0x5c) >> 8) + 1, H = (*(int *)(mgr + 0x60) >> 8) + 1, M = 24, full, sides = 0, step = 64;
    int round;
    BYTE *keep;
    if (!g_dav_on || W < 4 || H < 4 || W > 4096 || H > 4096) return;
    if (g_dav_grow < 0) {
        g_dav_grow = !env_off("SC3NETMOD_DAVGROW");
        logf("dav: DAVGROW %s (SC3NETMOD_DAVGROW)", g_dav_grow ? "on" : "off");
    }
    x0 -= M; z0 -= M; x1 += M; z1 += M;
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (z1 > H - 1) z1 = H - 1;
    for (round = 0; ; round++) {
        full = x0 == 0 && z0 == 0 && x1 == W - 1 && z1 == H - 1;
        if (round > 0) dav_dbv_cover(mgr, x0, z0, x1, z1, who);           /* task diagfix: DAVDBVWIN */
        keep = (BYTE *)VirtualAlloc(NULL, (SIZE_T)(x1 - x0 + 1) * (z1 - z0 + 1), MEM_COMMIT, PAGE_READWRITE);
        if (!keep) return;
        sides = 0;
        if (!dav_pass(mgr, x0, z0, x1, z1, W, H, who, keep, (full || !g_dav_grow) ? NULL : &sides) || full) break;
        VirtualFree(keep, 0, MEM_RELEASE);
        if (!g_dav_grow) {                                                   /* the old way */
            logf("dav: %s: a band reached the read border - whole-map pass", who);
            x0 = 0; z0 = 0; x1 = W - 1; z1 = H - 1;
            continue;
        }
        if (!sides) sides = 15;                                              /* never: a cut names its side */
        if (sides & 1) x0 = max(0, x0 - step);
        if (sides & 2) z0 = max(0, z0 - step);
        if (sides & 4) x1 = min(W - 1, x1 + step);
        if (sides & 8) z1 = min(H - 1, z1 + step);
        step *= 2;
        InterlockedIncrement(&g_dav_n_grow);
        if (x0 == 0 && z0 == 0 && x1 == W - 1 && z1 == H - 1) InterlockedIncrement(&g_dav_n_full);
        if (round < 12)
            logf("dav: %s: the window cuts a diagonal avenue (side%s%s%s%s) - window grown to (%d,%d)-(%d,%d)", who,
                 sides & 1 ? " x-" : "", sides & 2 ? " z-" : "", sides & 4 ? " x+" : "", sides & 8 ? " z+" : "", x0, z0,
                 x1, z1);
    }
    VirtualFree(keep, 0, MEM_RELEASE);
}

/* task avdiag: AVL's post phase (AVL_POST_DAV): after avl_run, a band that bends into or crosses a straight avenue AVL
   left two-way goes back to the stock tiler; then AVL re-decides the box (a straight band ending on it may change) */
static int dav_post(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who, int *rbox) {
    LONG before = g_dav_n_rev, tbefore = g_dav_n_two_cells;
    if (!g_dav_on || (!g_dav_u[0] && !g_dav_nn && !g_dav_nt)) return 0;
    g_dav_post = 1;
    g_dav_sask = 0;
    dav_run(mgr, x0, z0, x1, z1, who);
    g_dav_post = 0;
    if (g_dav_sask && g_dav_n_rev == before) {                        /* task avrbtchain: DAVTWO band beside a one-way */
        rbox[0] = min(x0, g_dav_sbox[0]) - 24; rbox[1] = min(z0, g_dav_sbox[1]) - 24;   /* straight: AVL re-decides */
        rbox[2] = max(x1, g_dav_sbox[2]) + 24; rbox[3] = max(z1, g_dav_sbox[3]) + 24;   /* that straight too */
        if (rbox[0] < 0) rbox[0] = 0;
        if (rbox[1] < 0) rbox[1] = 0;
        logf("dav: %s: a two-way look band (DAVTWO) bends into a one-way straight avenue near (%d,%d) - AVL re-decides",
             who, g_dav_sbox[0], g_dav_sbox[1]);
        return 1;
    }
    if (g_dav_n_two_cells != tbefore && g_dav_n_rev == before) {      /* task avrbtchain: DAVTWO wrote twins over a band */
        rbox[0] = x0 - 24; rbox[1] = z0 - 24; rbox[2] = x1 + 24; rbox[3] = z1 + 24;   /* AVL re-decides: a straight band */
        if (rbox[0] < 0) rbox[0] = 0;                                 /* ending on it no longer has an avlj join */
        if (rbox[1] < 0) rbox[1] = 0;
        logf("dav: %s: %ld band cell(s) given the two-way look (DAVTWO) - AVL re-decides", who,
             (long)(g_dav_n_two_cells - tbefore));
        return 1;
    }
    if (g_dav_n_rev == before) return 0;
    rbox[0] = x0 - 24; rbox[1] = z0 - 24; rbox[2] = x1 + 24; rbox[3] = z1 + 24;
    if (rbox[0] < 0) rbox[0] = 0;
    if (rbox[1] < 0) rbox[1] = 0;
    logf("dav: %s: put back %ld band cell(s) whose straight avenue stayed two-way - AVL re-decides", who,
         (long)(g_dav_n_rev - before));
    return 1;
}

/* task avdiag (for bvlanes / DBV, AVENUE_LANES.md style): would the diagonal avenue band through cell (x, z) convert
   (to DAV's one-way pieces), on the current road grid with the full rule (junctions, crossings, merges, bends and their
   straight avenues via avl_band_ok)? A dry pass over the cell's surroundings: nothing written or reverted, no state
   kept. 0 when DAV is off or (x, z) is not a cell of a diagonal band. A cell DBV claims is not a band cell (the band
   ends there: bend kind 3), so ask with a cell of the avenue part beyond the claim. */
#define DAV_HAS_BAND_OK 1                 /* task avdiag: sc3netmod_dbv.c (bvlanes) calls dav_band_ok when set */
static int dav_band_ok(int x, int z) {
    BYTE *mgr = (BYTE *)g_rb_mgr;
    int W, H, x0, z0, x1, z1, border;
    if (!g_dav_on || !mgr || g_dav_probe) return 0;
    W = (*(int *)(mgr + 0x5c) >> 8) + 1; H = (*(int *)(mgr + 0x60) >> 8) + 1;
    x0 = x - 40 < 0 ? 0 : x - 40; z0 = z - 40 < 0 ? 0 : z - 40;
    x1 = x + 40 > W - 1 ? W - 1 : x + 40; z1 = z + 40 > H - 1 ? H - 1 : z + 40;
    g_dav_probe = 1; g_dav_pq[0] = x; g_dav_pq[1] = z; g_dav_pr = 0;
    border = dav_pass(mgr, x0, z0, x1, z1, W, H, "probe", NULL, NULL);
    if (border && !(x0 == 0 && z0 == 0 && x1 == W - 1 && z1 == H - 1)) {
        g_dav_pr = 0;
        dav_pass(mgr, 0, 0, W - 1, H - 1, W, H, "probe", NULL, NULL);
    }
    g_dav_probe = 0;
    return g_dav_pr;
}

static void dav_stats(void) {
    static LONG last;
    LONG n = g_dav_n_bands + g_dav_n_cells + g_dav_n_rev + g_dav_n_x + g_dav_n_avl + g_dav_n_grow + g_dav_n_touch + g_dav_n_two + g_dav_n_sq + g_dav_n_stubkeep;
    if (!g_dav_on || n == last) return;
    last = n;
    logf("stats: dav bands seen=%ld, cells written=%ld, middle cells reverted=%ld, crossings=%ld, left two-way for a "
         "straight avenue=%ld, windows grown=%ld (to the whole map %ld), kept with touching road=%ld, stub arms=%ld",
         g_dav_n_bands, g_dav_n_cells, g_dav_n_rev, g_dav_n_x, g_dav_n_avl, g_dav_n_grow, g_dav_n_full, g_dav_n_touch,
         g_dav_n_stub);   /* task avdiag, task avdiagbreak, task davtouch */
    if (g_dav_n_xavl)                                                  /* task diagfix: DAVXAVL */
        logf("stats: dav crossing cells left with AVL's one-way piece (DAVXAVL)=%ld", g_dav_n_xavl);
    if (g_dav_n_bvyield)                                               /* task diagfix: DAVBVBEND */
        logf("stats: dav cells left to BV (DAVBVBEND)=%ld", g_dav_n_bvyield);
    if (g_dav_n_shortbox)                                              /* task dbvx49: DAVSHORTBOX */
        logf("stats: dav short arms judged past a diagonal boulevard's box (DAVSHORTBOX)=%ld", g_dav_n_shortbox);
    if (g_dav_n_dbvwin)                                                /* task diagfix: DAVDBVWIN */
        logf("stats: dav windows DBV judged first (DAVDBVWIN)=%ld", g_dav_n_dbvwin);
    if (g_davxn_n_put || g_davxn_n_back)                               /* task diagxnet: DAVXN */
        logf("stats: davxn crossing variants written=%ld, stock crossings put back=%ld", g_davxn_n_put, g_davxn_n_back);
    if (g_dav_n_xnet)                                                  /* task diagfix: DAVXNET */
        logf("stats: dav/dbv rail / highway crossing cells kept=%ld", g_dav_n_xnet);
    if (g_dav_n_two)                                                   /* task avrbtchain: DAVTWO */
        logf("stats: dav two-way look bands=%ld, cells written=%ld", g_dav_n_two, g_dav_n_two_cells);
    if (g_dav_n_sq)                                                    /* task avsweep: DAVSQEND */
        logf("stats: dav square ends written=%ld", g_dav_n_sq);
    if (g_dav_n_stubkeep)                                              /* task avsweep: DAVSTUBKEEP */
        logf("stats: dav bend stubs kept=%ld", g_dav_n_stubkeep);

}

/* ==== DAVRAMP begin (task diagfix 80, round 2026-11-15b; owner: "Full build now") ================================
   An on-ramp beside a diagonal avenue. The stock On-ramp tool needs straight highway in the lane beside each of its 3
   strip cells (hover FUN_10009d20, click FUN_1000abde, lane reads FUN_10009bc7 / FUN_1000aaba). A diagonal crossing
   the highway meets the row beside it one column away from where it crosses the lane, so the only strip whose end is
   the diagonal's cell lies beside a highway-over-road crossing cell (stock 11258 / 15098, or diagxnet's variants of
   them), and the tool never offered it (verify/diagfix/REPORT_80_onramp.md, ramp80_trace.py). DAVRAMP redirects the six
   strip-lane reads of each function (not the end-lane reads, not the corner case) to a wrapper that reads a crossing
   as the straight highway of its axis (11258 -> 73, 15098 -> 15051; variants by their base, g_base). Straight roads
   never put a crossing beside a strip cell (the road's own column is the strip's end), so their ramps are unchanged.
   Off: SC3NETMOD_DAVRAMP=0. */
typedef DWORD (__fastcall *PFN_DavrLane)(void *self, int edx, int x, int z);
static DWORD g_davr_hov, g_davr_clk;                     /* the original lane readers */
static volatile LONG g_davr_n;
static DWORD davr_map(DWORD id) {
    WORD w = (WORD)id, b = g_base[w] ? g_base[w] : w;
    if (b == 11258) { InterlockedIncrement(&g_davr_n); return 73; }
    if (b == 15098) { InterlockedIncrement(&g_davr_n); return 15051; }
    return id;
}
static DWORD __fastcall davr_lane_hov(void *self, int edx, int x, int z) {
    return davr_map(((PFN_DavrLane)g_davr_hov)(self, edx, x, z));
}
static DWORD __fastcall davr_lane_clk(void *self, int edx, int x, int z) {
    return davr_map(((PFN_DavrLane)g_davr_clk)(self, edx, x, z));
}
static void davramp_install(BYTE *m) {
    static const DWORD HOV[6] = { 0xa098, 0xa0a8, 0xa0b7, 0xa1af, 0xa1bf, 0xa1ce };   /* in FUN_10009d20 */
    static const DWORD CLK[6] = { 0xb080, 0xb0a7, 0xb0c5, 0xb382, 0xb3a0, 0xb3ca };   /* in FUN_1000abde */
    /* installed after bridge_patch: when netbridge's INHERIT already holds a site (variant id -> base), DAVRAMP wraps
       INHERIT's thunk, so the lane read sees INHERIT's base id first and then DAVRAMP's crossing mapping */
    DWORD ih = (DWORD)nb_bc7_thunk - (DWORD)m, ic = (DWORD)nb_aaba_thunk - (DWORD)m, t;
    int k, nh = 0, nc = 0, nih = 0;
    if (env_off("SC3NETMOD_DAVRAMP")) { logf("dav: DAVRAMP off (SC3NETMOD_DAVRAMP=0)"); return; }
    for (k = 0; k < 6; k++) {
        if ((t = retarget_call(m, HOV[k], 0x9bc7, (void *)davr_lane_hov)) != 0 ||
            ((t = retarget_call(m, HOV[k], ih, (void *)davr_lane_hov)) != 0 && ++nih)) { g_davr_hov = t; nh++; }
        if ((t = retarget_call(m, CLK[k], 0xaaba, (void *)davr_lane_clk)) != 0 ||
            ((t = retarget_call(m, CLK[k], ic, (void *)davr_lane_clk)) != 0 && ++nih)) { g_davr_clk = t; nc++; }
    }
    logf("dav: DAVRAMP %s (on-ramp beside a diagonal crossing the highway: %d / 6 hover, %d / 6 build lane reads, "
         "%d over INHERIT, SC3NETMOD_DAVRAMP)", nh == 6 && nc == 6 ? "on" : "PARTIAL", nh, nc, nih);
}
/* ==== DAVRAMP end ================================================================================================ */

/* ==== DAVRAMPJ (task diagfix 80, round 2026-11-15b; owner 11-16 "Yes, diamond", B joints) ========================
   An on-ramp's road end against a diagonal avenue's outer cell (the stock On-ramp tool, DAVRAMP above, builds entry
   15139 / 15135 / 15131 and exit 15138 / 15134 / 15130 strips; their road end piece is 15139 / 15138, the road end at
   the side rot(x-, state)). Before: DAV read that end piece as a road arm and built a T / median-opening box, or with
   ramps on both sides a full road crossing (20510 / 20512 / 20510): the avenue stopped being an avenue there.
   Now: (1) DAV reads every ramp road-end piece as no road (dav_pass, after the read), so the band stays the plain
   avenue (one-way halves, median and trees); (2) after the pass, the outer cell (20505) beside each ramp end gets a
   joint piece from the `davxr <outer state> <face> <kind> <piece> <state>` table (face = the outer cell's side the ramp
   is on, 0 x- 1 z- 2 x+ 3 z+; kind 0 entry 15139, 1 exit 15138): the kerb opened over the ramp, its lanes = the outer
   cell's two one-way lanes plus the right-hand lane to (entry) or from (exit) the ramp's lane points. Every ramp end of
   a diamond meets its near carriageway as a right turn (verify/diagfix/ramp80d.py), so the median stays closed.
   A joint whose ramp is gone goes back to 20505. Off: SC3NETMOD_DAVRAMPJ=0. */
#define DAVRJ_MAX 32
typedef struct { BYTE os, face, kind, ps; WORD piece; } DavRj;
static DavRj g_davrj[DAVRJ_MAX];
static int g_davrj_n, g_davrj_on = -1;
static volatile LONG g_davrj_nmask, g_davrj_nput, g_davrj_nback;
static const int DAVRJ_D[4][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 } };     /* side -> neighbour offset */

static void davrj_line(const char *path, const char *line) {      /* davxr <os> <face> <kind> <piece> <state> */
    unsigned long os, face, kind, v, st;
    if (sscanf(line + 6, "%lu %lu %lu %lu %lu", &os, &face, &kind, &v, &st) != 5 || os > 3 || face > 3 || kind > 1 ||
        !v || v > 0xffff || st > 3 || !g_base[v]) {
        logf("### dav: %s: bad davxr line or piece not a variant: '%s'", path, line);
        return;
    }
    if (g_davrj_n >= DAVRJ_MAX) { logf("### dav: %s: too many davxr lines - ignored", path); return; }
    g_davrj[g_davrj_n].os = (BYTE)os; g_davrj[g_davrj_n].face = (BYTE)face; g_davrj[g_davrj_n].kind = (BYTE)kind;
    g_davrj[g_davrj_n].piece = (WORD)v; g_davrj[g_davrj_n].ps = (BYTE)st;
    g_davrj_n++;
}

static int davrj_on(void) {
    if (g_davrj_on < 0) {
        g_davrj_on = g_davrj_n && !env_off("SC3NETMOD_DAVRAMPJ");
        logf("dav: DAVRAMPJ %s (on-ramp ends against a diagonal avenue: the avenue stays an avenue, joint pieces on its "
             "outer cells, %d davxr line(s), SC3NETMOD_DAVRAMPJ)", g_davrj_on ? "on" : "off", g_davrj_n);
    }
    return g_davrj_on;
}

static WORD davrj_base(WORD id) { return g_base[id] ? g_base[id] : id; }
static int davrj_kind(WORD id) {                  /* a ramp's road-end piece: 0 entry, 1 exit, -1 not one */
    WORD b = davrj_base(id);
    return b == 15139 ? 0 : b == 15138 ? 1 : -1;
}
static const DavRj *davrj_joint(WORD id, int st) {          /* a joint piece at this state -> its table line */
    int k;
    for (k = 0; k < g_davrj_n; k++) if (g_davrj[k].piece == id && g_davrj[k].ps == st) return &g_davrj[k];
    return NULL;
}
static const DavRj *davrj_find(int os, int face, int kind) {
    int k;
    for (k = 0; k < g_davrj_n; k++)
        if (g_davrj[k].os == os && g_davrj[k].face == face && g_davrj[k].kind == kind) return &g_davrj[k];
    return NULL;
}

/* the band writer wants 20505.s where a joint of outer state s stands: keep it (davrj_post judges it) */
static int davrj_keeps(DWORD cur, DWORD want) {
    const DavRj *j;
    if (!cur || (want >> 8) != 20505 || !davrj_on()) return 0;
    j = davrj_joint((WORD)(cur & 0xffff), (int)((cur >> 16) & 3));
    return j && j->os == (want & 3);
}

/* (1) in DAV's read buffer, every ramp road-end piece reads as no road */
static void davrj_mask(RbBuf *b) {
    int i, n = b->w * b->h, nm = 0;
    if (!davrj_on()) return;
    for (i = 0; i < n; i++)
        if (b->c[i] && davrj_kind((WORD)(b->c[i] & 0xffff)) >= 0) { b->c[i] = 0; nm++; }
    if (nm) InterlockedExchangeAdd(&g_davrj_nmask, nm);
}

/* (2) after a write pass: joints where a ramp end meets a plain outer cell, back to 20505 where the ramp is gone */
static void davrj_post(BYTE *mgr, void *lay, int x0, int z0, int x1, int z1, int W, int H, const char *who) {
    int x, z;
    if (!davrj_on()) return;
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) {
            DWORD v = rb_read(mgr, lay, x, z, W, H), ov, want;
            WORD id = (WORD)(v & 0xffff), oid;
            int st = (int)((v >> 16) & 3), kind, side, nx, nz, os, ost;
            const DavRj *j;
            int pos[3];
            if (!v) continue;
            kind = davrj_kind(id);
            if (kind >= 0) {                                   /* a ramp end: its road end side and that neighbour */
                side = st & 3;                                 /* rot(x-, st): x- z- x+ z+ */
                nx = x + DAVRJ_D[side][0]; nz = z + DAVRJ_D[side][1];
                ov = rb_read(mgr, lay, nx, nz, W, H);
                if (!ov) continue;
                oid = (WORD)(ov & 0xffff); ost = (int)((ov >> 16) & 3);
                if (oid == 20505) os = ost;
                else if ((j = davrj_joint(oid, ost)) != NULL) os = j->os;
                else continue;
                j = davrj_find(os, (side + 2) & 3, kind);
                if (!j) continue;
                if (oid == j->piece && ost == j->ps) continue;
                want = ((DWORD)j->piece << 8) | j->ps;
                pos[0] = nx << 8; pos[1] = nz << 8; pos[2] = 0;
                ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, want, -1, 8, 0);
                InterlockedIncrement(&g_davrj_nput);
                logf("dav: %s: (%d,%d) outer cell %u.%d beside the %s ramp end at (%d,%d) -> joint %u.%d (DAVRAMPJ)", who,
                     nx, nz, oid, ost, kind ? "exit" : "entry", x, z, j->piece, j->ps);
            } else if ((j = davrj_joint(id, st)) != NULL) {     /* a joint: is its ramp end still there? */
                int f = j->face;
                DWORD rv = rb_read(mgr, lay, x + DAVRJ_D[f][0], z + DAVRJ_D[f][1], W, H);
                if (rv && davrj_kind((WORD)(rv & 0xffff)) == j->kind && ((((rv >> 16) & 3) + 2) & 3) == f) continue;
                pos[0] = x << 8; pos[1] = z << 8; pos[2] = 0;
                ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, ((DWORD)20505 << 8) | j->os, -1, 8, 0);
                InterlockedIncrement(&g_davrj_nback);
                logf("dav: %s: (%d,%d) joint %u.%d has no ramp end beside it any more -> 20505.%d (DAVRAMPJ)", who, x, z,
                     id, st, j->os);
            }
        }
}
/* ==== DAVRAMPJ end =============================================================================================== */
