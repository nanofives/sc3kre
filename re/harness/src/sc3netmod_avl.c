/* sc3netmod_avl.c - the AVL block of sc3netmod.dll (task avcore, 2026-10-19): one-way avenue halves.
 * #included by sc3netmod.c after the other road blocks; runs on RBT's retile-pass and city-load hooks (rb_pass /
 * rb_load_pass call avl_run LAST, after DBV / DAV / AVX / BV / RBT9 / the hwave road pass, so the siblings' pieces are
 * in place when a band end is checked). Contract: re/analysis/AVENUE_LANES.md; plan verify/avlanes/PLAN.md.
 *
 * Owner 2026-10-19: avenues are 2 lanes each way, one direction per half, right-hand traffic; an avenue the mod cannot
 * convert whole stays stock two-way. Stock 11204 state s = the half (its median on world side s, N E S W = 0 1 2 3;
 * 26,752 shipped cells, 100%); a one-way half runs toward side (s + 3) % 4.
 *
 * Table lines (netpack manifest key `avenue_lines`):
 *   avls <piece>                 the one-way straight half (a variant of 11204), written at the cell's 11204 state
 *   avlu <piece>                 the end U-turn quarter (a variant of 11203), written at the cell's 11203 state; also
 *                                the OUTER bend of a corner (the same left turn)
 *   avlk <piece>                 the INNER bend of an avenue corner (a variant of 11203, a right turn), written at the
 *                                cell's 11203 state
 *   avlc <piece> <base> <side>   a one-way variant of a crossing / slope piece; at the base's state 0 its lanes run
 *                                toward world side <side>; at state s toward (side + s) % 4
 *   avlj <piece> <NESW>          a sibling's piece a band may END on: per side at state 0, I = a half's traffic
 *                                enters the piece across it, O = leaves across it, . = none
 * The rule:
 *   band row   along z: (x, z) holds a straight half at state 1 and (x + 1, z) at state 3; along x: (x, z) state 2 and
 *              (x, z + 1) state 0 ("straight" = stock 11204 or our avls piece); or both cells hold the same avlc base
 *              (stock or ours) with its road along the band
 *   band       the maximal run of band rows; it converts only if BOTH ends are acceptable, else it stays stock
 *   end        the row past the run: off the map; or the stock end U pair (11203 or ours: along z to the N x- 11203.3
 *              x+ 11203.0, to the S x- 2 x+ 1; along x to the E z- 0 z+ 1, to the W z- 3 z+ 2, measured on the 15
 *              shipped cities); or two avlj pieces whose letters on the side facing the band say I where the half's
 *              traffic flows into the piece and O where it flows out
 *              ; or a corner block (avl_corner_at): acceptable when the band beyond the corner converts (decided with
 *              it, recursively; a loop of bands closes on itself), so bands joined by corners convert all or nothing
 *   guard      every cell written holds a stock id (< 20000) or one of ours; never a cell dbv_claimed / hwave_claimed
 * Write = the game's piece writer FUN_10008919 per cell (as AVX / DAV). Our pieces in a band that no longer converts,
 * and in no band, get their base back at the same state BEFORE the writes (the stock piece they replaced; a rect
 * retile would keep a Protected base such as rail crossing 69, measured in the lab). Save: every piece
 * saves as its base at its own state (g_base, SAVEBASE), so a game without the mod loads the stock avenue.
 * Routing: LANEDENSITY enforces the variants' one-way matrices (default mode). Off: SC3NETMOD_AVL=0.
 */

#define AVL_MAXC 2048                                       /* stream avunder: + the bridge crossing families (avlx) */
#define AVL_MAXJ 4096                                       /* every package's avlj lines together */
#define AVL_MAXLEN 4096                                     /* longest band walked, rows */

typedef struct { WORD piece, base; BYTE side; WORD fam; BYTE art, ux; } AvlC;   /* ux: stream avunder (avlx) */   /* art: task orthfix AVXART */   /* fam: task avdiamond D4, 0 = the stock base's own */
typedef struct { WORD piece; char e[4]; } AvlJ;
static WORD g_avl_uturn, g_avl_corner;                      /* g_avl_straight, g_avl_on: sc3netmod_rbt.c */
static AvlC g_avl_c[AVL_MAXC];
/* stream avunder (round 2026-12-10 follow-up): about 700 crossing entries now, so the per-id lookups are indexed.
   g_avl_cix[id] = index + 1 of the entry whose piece is id; g_avl_famk[f] = index + 1 of the first entry of family f */
static WORD g_avl_cix[65536], g_avl_famk[65536];
static volatile LONG g_avl_n_avlx, g_avl_n_avlx_off;
static AvlJ g_avl_j[AVL_MAXJ];
static int g_avl_nc, g_avl_nj;
static BYTE *g_avl_map;                                     /* 1 + travel side of a converted band cell, 0xff = U-turn cell */
static int g_avl_mw, g_avl_mh;
static volatile LONG g_avl_n_bands, g_avl_n_refused, g_avl_n_cells, g_avl_n_rev;
static const signed char AVL_D[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };      /* N E S W */

static void avl_t_line(const char *path, const char *line);   /* task avpaint: avlt */
/* task avsweep (owner sweep 2026-12-05, xsect 62 "box + curb bulb"): AVMERGE. An avenue whose one half goes on as a
   road (avends A2, "U-turn with a road") was written as a paved T box (avlt 22400 / 22001) beside the U-turn quarter
   (avlu 21701, the curb bulb). A package declares a MERGE look for such a pair, `avlm <box twin> <avlt piece> <U-turn
   twin>`: same bases, lanes and save as the avlt piece and as the U-turn quarter, art where the ending half's outer
   curb tapers into the road over the pair's cell and the median ends in a nose (re/tools/netmod/avmerge_paint.py).
   The U-turn with a road writer puts the twins instead (states kept); every AVL test reads them as their pieces
   (avl_own). Off: SC3NETMOD_AVMERGE=0 (the box and the bulb, as before). */
typedef struct { WORD twin, ct, utwin; } AvlM;
#define AVL_MAXM 8
static AvlM g_avl_m[AVL_MAXM];
static int g_avl_nm, g_avl_mon = -1;
static volatile LONG g_avl_n_merge;
static void avl_m_line(const char *path, const char *line) {
    unsigned long v, c, u;
    if (sscanf(line + 5, "%lu %lu %lu", &v, &c, &u) != 3 || !v || v > 0xffff || !c || c > 0xffff || !u || u > 0xffff ||
        !g_base[v] || g_base[v] != g_base[c] || g_base[u] != 11203 || g_avl_nm >= AVL_MAXM) {
        logf("### avl: %s: bad merge line (twins not variants of the avlt piece's base / 11203, or too many): '%s'", path, line);
        return;
    }
    g_avl_m[g_avl_nm].twin = (WORD)v; g_avl_m[g_avl_nm].ct = (WORD)c; g_avl_m[g_avl_nm].utwin = (WORD)u;
    g_avl_nm++;
    logf("avl: %s: merge look %lu for avlt piece %lu, U-turn twin %lu", path, v, c, u);
}
static int avl_m_on(void) {
    if (g_avl_mon < 0) {
        g_avl_mon = !env_off("SC3NETMOD_AVMERGE");
        logf("avl: AVMERGE %s (%d merge look(s), SC3NETMOD_AVMERGE)", g_avl_mon ? "on" : "off", g_avl_nm);
    }
    return g_avl_mon && g_avl_nm;
}
static int avl_m_find(WORD ct) {                            /* -> index of the merge look of avlt piece ct, -1 none */
    int k;
    for (k = 0; ct && k < g_avl_nm; k++) if (g_avl_m[k].ct == ct) return k;
    return -1;
}
static int avl_is_m(WORD id) {
    int k;
    for (k = 0; id && k < g_avl_nm; k++) if (g_avl_m[k].twin == id || g_avl_m[k].utwin == id) return 1;
    return 0;
}
static void avp_line(const char *path, const char *line);     /* task avpaint: avlp (AVP block) */
static void abt_line(const char *path, const char *line);     /* stream bridgelanes: avla (ABT block) */
static void abt_plan(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who);
static void abt_write(BYTE *mgr, const char *who);

/* AVB (stream roadmenu round 3, 2026-12-06; orchestrator: "an avenue stays an avenue up to and across parallel bridges").
   A band may END on a row of two road bridge ramps along the band (ROAD_GRND_Bridges.txt records, A / E lists: 16067 /
   18051 / 18052 along x, 16070 / 18050 / 18053 along z, or a variant of one: a netpack bridge style), i.e. two parallel
   one-cell road bridges, stock or forced, hand-drawn or from the road tool's width pick. The bridges stay stock two-way.
   Their lanes (lanekit, both states): along x the -x lane at z 175 and the +x lane at z 80 of the cell, so a one-way
   half meets the bridge lane of its own direction only in its CURB slot (AVENUE_LANES.md 2). The TRANSITION row (the
   first flat straight row in from the ramps, past at most AVB_MAXSLOPE slope rows of the climb to the deck) therefore
   gets, per half, `avlb <merge> <split>` (package avenue_bridge, variants of 11204 at the cell's state):
   merge where the half flows into its bridge (median lane -> curb slot), split where it comes off it (curb slot ->
   both lanes). Each bridge then carries one direction: the cells on both ends let traffic in or out one way only.
   Between it and the ramps, avenue slope rows (11201 / 11202) get the band's one-way slope halves as usual, plain road
   slope rows (31 / 32) stay stock and are marked for AVB HOP (below) with the ramps and decks.
   Load rule: in the city-load pass the end is accepted only when that last row already holds the merge / split pieces
   (restored from the save's variant section), so an old city with parallel bridges does not change on load; the next
   road edit that retiles the band converts it. A band of one row between two bridge ends is refused. Each side of a
   bridge is a band of its own, decided alone. Off: SC3NETMOD_AVBRIDGE=0. */
static WORD g_avl_bmerge, g_avl_bsplit;
/* AVB HOP: the trip router's ring scan steps to ANY road cell beside a road node (LANE_DENSITY.md), so two stock
   one-cell roads side by side are one road to it; LANEDENSITY closes sides only on variant pieces. Measured
   2026-12-06 (avbridge_trips.py, lab town): westbound trips stepped across to the eastbound approach on whatever stock
   pair came first (the 11202 slope pair, then the 32 pair, then the ramp pair once each was dealt with) and crossed
   on the eastbound bridge, the westbound one carried nothing. So AVB marks the cells of an accepted bridge end that
   stay stock (plain road slope rows, both ramps, every deck row up to the far ramps) and LANEDENSITY (ld_eval) obeys
   the stock matrix there when it is a straight two-way one (all road bridge ramps and decks measured: 18051 / 18052 /
   16067 / 87 / 88 along x, 31 along z, 32 along x, no side arm): no sideways step, no U-turn, both directions along
   the road. Off: SC3NETMOD_AVBHOP=0. */
static BYTE g_avb_hon[1024 * 1024 / 8];
static int g_avb_hop = -1;
static volatile LONG g_avb_n_hon;
static void avb_hon(int x, int z, int on) {
    unsigned i;
    if (x < 0 || z < 0 || x >= 1024 || z >= 1024) return;
    i = (unsigned)z * 1024 + (unsigned)x;
    if (on) g_avb_hon[i >> 3] |= (BYTE)(1 << (i & 7)); else g_avb_hon[i >> 3] &= (BYTE)~(1 << (i & 7));
}
static int avb_honoured(DWORD x, DWORD z) {                  /* called by LANEDENSITY on router threads: read only */
    unsigned i;
    if (g_avb_hop <= 0 || x >= 1024 || z >= 1024) return 0;
    i = z * 1024 + x;
    return (g_avb_hon[i >> 3] >> (i & 7)) & 1;
}
static int avb_straight2(DWORD m) {                          /* ld_rows form: bit 4 * entry + exit, sides W N E S */
    int e;
    for (e = 0; e < 4; e++) {
        DWORD r = (m >> (4 * e)) & 0xf;
        if (r && r != (1u << ((e + 2) & 3))) return 0;
    }
    return ((m & 0xf) && ((m >> 8) & 0xf)) || (((m >> 4) & 0xf) && ((m >> 12) & 0xf));
}
static int g_avl_bon = -1, g_avl_inload;
static volatile LONG g_avl_n_bridge;
static int avb_on(void) {
    if (g_avl_bon < 0) {
        g_avl_bon = !env_off("SC3NETMOD_AVBRIDGE");
        g_avb_hop = g_avl_bon && !env_off("SC3NETMOD_AVBHOP");
        logf("avl: AVB (bands ending at parallel road bridges) %s, merge %u split %u", g_avl_bon ? "on" : "off (SC3NETMOD_AVBRIDGE=0)",
             g_avl_bmerge, g_avl_bsplit);
    }
    return g_avl_bon && g_avl_bmerge && g_avl_bsplit;
}
static int avb_is(WORD id) { return id && (id == g_avl_bmerge || id == g_avl_bsplit); }
static int avb_ramp(WORD id, int axis) {                     /* axis as avl_row: 0 = band along z, 1 = along x */
    WORD b = id < 20000 ? id : g_base[id];
    if (axis) return b == 16067 || b == 18051 || b == 18052;
    return b == 16070 || b == 18050 || b == 18053;
}
static int avb_slope(WORD id) {                              /* a stock road slope (or our one-way variant of one) */
    WORD b = id < 20000 ? id : g_base[id];
    return b == 31 || b == 32 || b == 11201 || b == 11202;
}
static int avb_road_slope(WORD id) {                         /* a plain road slope: no side link, no sideways hop */
    WORD b = id < 20000 ? id : g_base[id];
    return b == 31 || b == 32;
}
#ifndef AVB_MAXSLOPE                                        /* also set by sc3netmod_bv.c (BVB), included first */
#define AVB_MAXSLOPE 4
#endif
/* round 4 (orchestrator "AVB HOP for bridges longer than 64 deck rows"): the far ramp row is searched over the whole
   map side (1024 cells, the largest map). The walk stops at the first row that is not two road cells, so a short
   bridge costs what it did. */
#ifndef AVB_MAXSPAN
#define AVB_MAXSPAN 1024
#endif

static void avl_line(const char *path, const char *line) {
    unsigned long v, b, s;
    char e[8];
    if (!strncmp(line, "avlt ", 5)) { avl_t_line(path, line); return; }
    if (!strncmp(line, "avlm ", 5)) { avl_m_line(path, line); return; }   /* task avsweep: AVMERGE */
    if (!strncmp(line, "avlb ", 5)) {                                     /* roadmenu round 3: AVB */
        unsigned long m, sp;
        if (sscanf(line + 5, "%lu %lu", &m, &sp) != 2 || !m || m > 0xffff || !sp || sp > 0xffff || g_base[m] != 11204 ||
            g_base[sp] != 11204) {
            logf("### avl: %s: bad bridge-end line (pieces must be variants of 11204): '%s'", path, line);
            return;
        }
        g_avl_bmerge = (WORD)m; g_avl_bsplit = (WORD)sp;
        logf("avl: %s: bridge end pieces: merge %lu, split %lu", path, m, sp);
        return;
    }
    if (!strncmp(line, "avlp ", 5)) { avp_line(path, line); return; }
    if (!strncmp(line, "avla ", 5)) { abt_line(path, line); return; }   /* stream bridgelanes: ABT */
    if (!strncmp(line, "avls ", 5) || !strncmp(line, "avlu ", 5) || !strncmp(line, "avlk ", 5)) {
        int u = line[3] == 'u', kc = line[3] == 'k';
        if (sscanf(line + 5, "%lu", &v) != 1 || !v || v > 0xffff || g_base[v] != (u || kc ? 11203 : 11204)) {
            logf("### avl: %s: bad line or piece not a variant of %s: '%s'", path, u || kc ? "11203" : "11204", line);
            return;
        }
        if (u) g_avl_uturn = (WORD)v; else if (kc) g_avl_corner = (WORD)v; else g_avl_straight = (WORD)v;
        logf("avl: %s: %s piece %lu", path, u ? "end U-turn" : kc ? "corner inner bend" : "one-way straight half", v);
        return;
    }
    if (!strncmp(line, "avlc ", 5) || !strncmp(line, "avlq ", 5) || !strncmp(line, "avlx ", 5)) {
        unsigned long fam = 0;                     /* task avdiamond D4: avlc <piece> <base> <side> [<family>] */
        int nf = sscanf(line + 5, "%lu %lu %lu %lu", &v, &b, &s, &fam);
        int art = line[3] == 'q';                  /* task orthfix AVXART: avlq = the same twin with its own art */
        int ux = line[3] == 'x';                   /* stream avunder: avlx = an avlc family line of a bridge crossing */
        if (art && nf == 4) nf = 0;
        if (ux && nf != 4) nf = 0;
        if (ux && nf == 4 && !avund_on()) { InterlockedIncrement(&g_avl_n_avlx_off); return; }
        if (nf < 3 || !v || v > 0xffff || !b || b > 0xffff || s > 3 || g_base[v] != (WORD)b || g_avl_nc >= AVL_MAXC ||
            (nf == 4 && (fam > 0xffff || g_base[fam] != (WORD)b))) {
            logf("### avl: %s: bad crossing line (or not a variant of its base, or too many): '%s'", path, line);
            return;
        }
        g_avl_c[g_avl_nc].piece = (WORD)v; g_avl_c[g_avl_nc].base = (WORD)b; g_avl_c[g_avl_nc].side = (BYTE)s;
        g_avl_c[g_avl_nc].fam = nf == 4 ? (WORD)fam : 0;
        g_avl_c[g_avl_nc].art = (BYTE)art;
        g_avl_c[g_avl_nc].ux = (BYTE)ux;
        if (!g_avl_cix[v]) g_avl_cix[v] = (WORD)(g_avl_nc + 1);                    /* stream avunder: indexes */
        if (nf == 4 && !g_avl_famk[fam]) g_avl_famk[fam] = (WORD)(g_avl_nc + 1);
        g_avl_nc++;
        if (ux) { InterlockedIncrement(&g_avl_n_avlx); return; }   /* about 700 lines: counted, logged by avu_stats */
        logf("avl: %s: one-way %lu on base %lu, lanes toward side %lu at state 0%s", path, v, b, s,
             nf == 4 ? " (family of a two-way crossing piece)" : "");
        return;
    }
    if (!strncmp(line, "avlj ", 5)) {
        int k;
        if (sscanf(line + 5, "%lu %4s", &v, e) != 2 || !v || v > 0xffff || strlen(e) != 4 || !g_base[v] ||
            g_avl_nj >= AVL_MAXJ) {
            logf("### avl: %s: bad join line (or piece not a variant, or too many): '%s'", path, line);
            return;
        }
        for (k = 0; k < 4; k++)
            if (e[k] != 'I' && e[k] != 'O' && e[k] != '.') { logf("### avl: %s: letters must be I / O / . : '%s'", path, line); return; }
        g_avl_j[g_avl_nj].piece = (WORD)v;
        memcpy(g_avl_j[g_avl_nj].e, e, 4);
        g_avl_nj++;
        logf("avl: %s: join piece %lu, sides N E S W %.4s at state 0", path, v, e);
    }
}

static int avl_is_t(WORD id);                               /* task avpaint: corner + T pieces */

static int avl_own(WORD id) {
    int k;
    if (!id) return 0;
    if (id == g_avl_straight || id == g_avl_uturn || (g_avl_corner && id == g_avl_corner)) return 1;
    if (avb_is(id)) return 1;                                       /* roadmenu round 3: AVB */
    if (g_avl_cix[id]) return 1;                                    /* stream avunder: indexed (was a loop) */
    (void)k;
    if (avl_is_m(id)) return 1;                                     /* task avsweep: AVMERGE twins */
    return avl_is_t(id);
}

/* AVENUE_LANES.md 5: for siblings */
static int avl_dir(int x, int z) {
    BYTE m;
    if (!g_avl_map || x < 0 || z < 0 || x >= g_avl_mw || z >= g_avl_mh) return -1;
    m = g_avl_map[z * g_avl_mw + x];
    return (m && m != 0xff) ? m - 1 : -1;
}

static int avl_claimed(int x, int z) {
    if (!g_avl_map || x < 0 || z < 0 || x >= g_avl_mw || z >= g_avl_mh) return 0;
    return g_avl_map[z * g_avl_mw + x] != 0;
}

/* ---------------------------------------------------------------- lazy cell reads for one pass */
typedef struct { BYTE *mgr; void *lay; int W, H; DWORD *c; BYTE *rd, *seen; } AvlPass;

static DWORD avl_raw(AvlPass *p, int x, int z) {
    int i;
    if (x < 0 || z < 0 || x >= p->W || z >= p->H) return 0;
    if (!p->rd) return rb_read(p->mgr, p->lay, x, z, p->W, p->H);   /* avl_band_ok: no cache */
    i = z * p->W + x;
    if (!p->rd[i]) { p->c[i] = rb_read(p->mgr, p->lay, x, z, p->W, p->H); p->rd[i] = 1; }
    return p->c[i];
}

static int avd_on(void);                                     /* sc3netmod_avx.c */
static int avd_near_hwy(BYTE *mgr, void *lay, int x, int z, int W, int H);
static int avd_ramp(WORD id);
static int avx_arms(DWORD v);
static int avx_is_corner(WORD id);
/* task avdiamond D3a (owner's Big One (609,132)): an avenue corner whose outer cell is a T with a road out, where the
   stock tiler left a plain road 29 in place of the half beside the inner bend's row. Read as that half (11204 at the
   state whose median faces the inner bend) when: the 29 lies along a band axis, an 11203 bend is beside it across that
   axis, a T 39 / X 43 / AVX corner piece is next to it along the axis, and the cell beside that one on the bend's side
   is a straight half. Same reading in AVX's corner junctions (avx_corners). Off with SC3NETMOD_AVDIAMOND=0. */
static int avl_cross_of(WORD id);                            /* below */
/* stream avunder (AVUNDER, switch SC3NETMOD_AVUNDER): beside a bridge crossing row the stock tiler may join an avenue's two
   halves with a T 39 each (measured: lamp viaduct, deck 88, crossing 30112 at (12,37) / (13,37): (12,36) 39.2 +
   (13,36) 39.0, also after a retile with the crossings in place), so the band stopped there and the crossing row was a
   band of its own, two-way. Read such a T as the straight half (11204 with its median toward the partner) when: its side
   arm points at the partner cell, which is a T whose side arm points back (the mirror pair), and along the band the next
   cell on one side and its partner both hold a bridge crossing family (avlx lines). -> 0 = not such a T */
static DWORD avu_t_half(AvlPass *p, int x, int z, DWORD v) {
    static const signed char D[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    int A, q, pd, e, B;
    DWORD n;
    if (!avund_on() || !g_avl_n_avlx) return 0;
    A = avx_arms(v);
    if (A <= 0) return 0;
    for (q = 0; q < 4; q++) if (A == (0xf & ~(1 << q))) break;      /* a T: three arms, side q missing */
    if (q == 4) return 0;
    pd = (q + 2) & 3;                                               /* the side arm: toward the partner */
    n = avl_raw(p, x + D[pd][0], z + D[pd][1]);
    if ((n & 0xffff) != 39 || (B = avx_arms(n)) != (0xf & ~(1 << pd))) return 0;   /* the mirror T */
    for (e = (pd + 1) & 3; ; e = (pd + 3) & 3) {                     /* along the band, either way */
        DWORD c = avl_raw(p, x + D[e][0], z + D[e][1]),
              c2 = avl_raw(p, x + D[e][0] + D[pd][0], z + D[e][1] + D[pd][1]);
        int ci = c ? avl_cross_of((WORD)(c & 0xffff)) : -1, cj = c2 ? avl_cross_of((WORD)(c2 & 0xffff)) : -1;
        if (ci >= 0 && cj >= 0 && g_avl_c[ci].ux && g_avl_c[cj].ux)
            return (v & ~0x3ffffUL) | 11204UL | ((DWORD)pd << 16);
        if (e == ((pd + 3) & 3)) break;
    }
    return 0;
}

static DWORD avl_at(AvlPass *p, int x, int z) {
    static const signed char D[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    DWORD v = avl_raw(p, x, z);
    int t, s, a;
    if ((v & 0xffff) == 39) {                                       /* stream avunder */
        DWORD h = avu_t_half(p, x, z, v);
        if (h) return h;
    }
    if ((v & 0xffff) == 39 && avd_on()) {
        /* task avdiamond D2b (owner's Big One (604,119)): a T whose third arm points at the side of a ramp end that has
           no arm back (the stock tiler's dangling arm beside an on-ramp) is read without it: a straight half when the
           two arms left are opposite and the cell across is the partner half of a band */
        int A = avx_arms(v), m = A, d;
        if (A <= 0) return v;
        for (d = 0; d < 4; d++) {
            DWORD n;
            int B;
            if (!(A & (1 << d))) continue;
            n = avl_raw(p, x + D[d][0], z + D[d][1]);
            if (!n || !avd_ramp((WORD)(n & 0xffff))) continue;
            B = avx_arms(n);
            if (B > 0 && (B & (1 << ((d + 2) & 3)))) continue;
            m &= ~(1 << d);
        }
        if (m == A || !(m == 0x5 || m == 0xa)) return v;            /* N+S (0x5) or E+W (0xa) */
        for (s = 0; s < 4; s++) {                                    /* the partner half across: median toward it */
            DWORD q;
            if (m & (1 << s)) continue;
            q = avl_raw(p, x + D[s][0], z + D[s][1]);
            if ((q & 0xffff) == 11204 && (int)((q >> 16) & 3) == ((s + 2) & 3))
                return (v & ~0x3ffffUL) | 11204UL | ((DWORD)s << 16);
        }
        return v;
    }
    if ((v & 0xffff) != 29 || !avd_on() || !avd_near_hwy(p->mgr, p->lay, x, z, p->W, p->H)) return v;
    t = (int)((v >> 16) & 1);                                 /* 29: state 0 along x, 1 along z */
    for (s = t ? 1 : 0; s < 4; s += 2) {                      /* across the axis: E / W along z, N / S along x */
        DWORD n = avl_raw(p, x + D[s][0], z + D[s][1]);
        WORD ni = (WORD)(n & 0xffff), nb = ni < 20000 ? ni : g_base[ni];
        if (!n || nb != 11203) continue;
        for (a = t ? 0 : 1; a < 4; a += 2) {                  /* along the axis: the outer cell */
            DWORD o = avl_raw(p, x + D[a][0], z + D[a][1]), m2;
            WORD oi = (WORD)(o & 0xffff), mi;
            if (!o || !(oi == 39 || oi == 43 || avx_is_corner(oi))) continue;
            m2 = avl_raw(p, x + D[a][0] + D[s][0], z + D[a][1] + D[s][1]);
            mi = (WORD)(m2 & 0xffff);
            if (!(mi == 11204 || (g_avl_straight && mi == g_avl_straight))) continue;
            return (v & ~0x3ffffUL) | 11204UL | ((DWORD)s << 16);
        }
    }
    return v;
}

#define AVL_ID(v) ((WORD)((v) & 0xffff))
#define AVL_ST(v) ((int)(((v) >> 16) & 3))

static int avl_is_straight(WORD id) { return id == 11204 || (g_avl_straight && id == g_avl_straight) || avb_is(id); }

/* task avdiamond D4: a crossing FAMILY = another block's two-way crossing piece (hwt's 21227 crossing twin, base 15098)
   with its own one-way variants (avlc ... <family>). A cell holding the family piece is a crossing row like its base;
   AVL writes the family's one-way variants there, and gives the family piece back (not the base) when it reverts.
   -> the family of a cell id (the two-way piece), 0 none */
static WORD avl_fam_of(WORD id) {
    if (!id) return 0;
    if (g_avl_famk[id]) return id;                                  /* stream avunder: indexed (was a loop) */
    if (g_avl_cix[id]) return g_avl_c[g_avl_cix[id] - 1].fam;
    return 0;
}

/* the crossing table entry for a cell id (stock base or one of our variants), -1 none */
static int avl_cross_of(WORD id) {
    int k;
    WORD f = avl_fam_of(id);
    if (f) {                                                        /* stream avunder: indexed */
        if (id != f && g_avl_cix[id] && g_avl_c[g_avl_cix[id] - 1].fam == f) return g_avl_cix[id] - 1;
        return g_avl_famk[f] ? g_avl_famk[f] - 1 : -1;
    }
    for (k = 0; k < g_avl_nc; k++)
        if (g_avl_c[k].fam == f && (g_avl_c[k].piece == id || g_avl_c[k].base == id || (f && f == id))) return k;
    return -1;
}

/* the variant of base `b` (of family `f`, 0 = the stock one) whose lanes run toward world side `dir` at state `st` */
/* task orthfix AVXART (round 2026-11-15b, owner on 66 / 70: "the same" as the boulevard's 67 / 71): crossing twins with
   their own art (bvxing_paint.py: the level crossing in the avenue's 2 + 2 lanes and a painted median, one underpass
   for both halves), lines `avlq <piece> <base> <side>` as avlc. When on they are handed out before the avlc twin of
   the same base and side; off, never (a cell holding one is still a crossing row and gets the avlc twin back).
   Off: SC3NETMOD_AVXART=0. */
static int g_avl_xart = -1;
static int avl_xart_on(void) {
    if (g_avl_xart < 0) {
        g_avl_xart = !env_off("SC3NETMOD_AVXART");
        logf("avl: avenue crossing twins with their own art (orthfix AVXART) %s", g_avl_xart ? "on" : "off (SC3NETMOD_AVXART=0)");
    }
    return g_avl_xart;
}
static WORD avl_cross_want_f(WORD b, int st, int dir, WORD f) {
    int k, pass;
    for (pass = (!f && avl_xart_on()) ? 1 : 0; pass >= 0; pass--)
        for (k = 0; k < g_avl_nc; k++)
            if (g_avl_c[k].art == pass && g_avl_c[k].base == b && g_avl_c[k].fam == f &&
                ((g_avl_c[k].side + st) & 3) == dir) return g_avl_c[k].piece;
    return 0;
}
#define avl_cross_want(b, st, dir) avl_cross_want_f((b), (st), (dir), 0)

static int avl_free(AvlPass *p, int x, int z, DWORD v) {
    WORD id = AVL_ID(v);
    if (!v) return 0;
    if (id >= 20000 && !avl_own(id) && !avl_fam_of(id)) return 0;    /* task avdiamond D4: a family piece is free */
    if (dbv_claimed(x, z) || hwave_claimed(x, z)) return 0;
    (void)p;
    return 1;
}

/* is row k of the band whose first-half cell at row 0 is (ax, az) a band row? axis 0 = along z, 1 = along x */
static int avl_row(AvlPass *p, int axis, int ax, int az, int k) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1;
    int x = ax + dx * k, z = az + dz * k, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
    DWORD a = avl_at(p, x, z), b = avl_at(p, bx, bz);
    int sa = axis ? 2 : 1, sb = axis ? 0 : 3, ca, cb;
    if (!avl_free(p, x, z, a) || !avl_free(p, bx, bz, b)) return 0;
    if (avl_is_straight(AVL_ID(a)) && avl_is_straight(AVL_ID(b))) return AVL_ST(a) == sa && AVL_ST(b) == sb;
    ca = avl_cross_of(AVL_ID(a)); cb = avl_cross_of(AVL_ID(b));
    if (ca < 0 || cb < 0) return 0;
    if (g_avl_c[ca].base != g_avl_c[cb].base && !(g_avl_c[ca].ux && g_avl_c[cb].ux)) return 0;   /* stream avunder: the
        two crossing cells under a bridge whose deck cells are different pieces (stock arch, long suspension) */
    {   /* the base's road must run along the band at both cells: its lanes toward side (side + st) */
        int ra = (g_avl_c[ca].side + AVL_ST(a)) & 1, rb = (g_avl_c[cb].side + AVL_ST(b)) & 1;
        int along = axis ? 1 : 0;                 /* along z: sides N / S (0 / 2, even); along x: E / W (odd) */
        if (ra != along || rb != along) return 0;
    }
    return 1;
}

/* letter of join piece `id` at state `st` on world side `w`; 0 = not a join piece */
static char avl_letter(WORD id, int st, int w) {
    int k;
    for (k = 0; k < g_avl_nj; k++) if (g_avl_j[k].piece == id) return g_avl_j[k].e[(w - st) & 3];
    return 0;
}

/* Corners (task avcore, 2026-10-19): a stock avenue corner is a 2 x 2 block past a band's last row. The end row holds
   the INNER bend (11203) and a half of the other axis (11204); the next row holds that half's partner (11204) and the
   OUTER bend (11203), diagonal to the inner one and at the SAME 11203 state (169 corner ends over the 15 shipped cities,
   8 patterns). Beside the block, on the inner bend's side, the other axis's band begins. One-way: the inner bend becomes
   the corner piece (avlk, a right turn whose median lane takes the wide arc), the outer bend the U-turn quarter (avlu,
   the same left turn), the two halves avls. The two bands join into one: both convert or neither does.
   A T / X on the outer cell (a road leaving the corner; avjunc's box pieces, orchestrator 2026-10-19): the outer cell
   may instead hold a piece declared with avlj whose letters say I on the side the incoming half flows in from and O on
   the side the outgoing half leaves by (the halves' travel decides which is which). That cell is the declaring
   stream's: avcore neither writes nor claims it, and joins the two bands through it as through a bend. */
/* [axis][fwd][inner on B] = 11203 / 11204 states of A, B (end row) and A2, B2 (next row, A2 beside A) */
static const signed char AVL_CST[2][2][2][4] = {
    { { { 0, 3, 2, 0 }, { 1, 3, 3, 2 } }, { { 1, 3, 0, 1 }, { 1, 2, 2, 0 } } },
    { { { 2, 0, 1, 2 }, { 2, 3, 3, 1 } }, { { 1, 0, 3, 1 }, { 2, 0, 0, 3 } } } };

typedef struct { int axis, x, z, n; } AvlSeed;                   /* a band being decided: first-half cell of row k0, rows */
#define AVL_DEPTH 64
typedef struct { AvlSeed s[AVL_DEPTH]; int n; char why[320]; } AvlStack;

/* task avpaint (2026-10-28): why a band stays two-way = the FIRST check that failed in its decision (through a corner
   the band beyond names itself). Logged by avl_band for every refused band, capped like the accepted-band lines. */
static const char AVL_SIDE[4] = { 'N', 'E', 'S', 'W' };
static void avl_why(AvlStack *stk, const char *fmt, ...) {
    va_list ap;
    if (!stk || stk->why[0]) return;
    va_start(ap, fmt);
    _vsnprintf(stk->why, sizeof(stk->why) - 1, fmt, ap);
    stk->why[sizeof(stk->why) - 1] = 0;
    va_end(ap);
}

static int avl_decide_r(AvlPass *p, int axis, int ax, int az, int *pk0, int *pk1, int *pub, int *puf, int assume,
                        AvlStack *stk);

static int avl_is_bend(WORD id, WORD ours) { return id == 11203 || (ours && id == ours); }

/* avl_corner_ok's dry run: the outer cell at (x, z) counts as a fitting avlj piece whatever stands there now */
static int g_avl_oas_x = -1, g_avl_oas_z = -1, g_avl_oas_hit;

/* is the outer cell `o` at (ox2, oz2) a declared avlj piece that fits the turn between its two block neighbours, the
   end-row half (mx, mz) and the next-row half (m2x, m2z)? A neighbour whose travel points into the outer cell flows in
   (letter I on that side), the other flows out (O). */
static int avl_outer_join(AvlPass *p, DWORD o, int ox2, int oz2, int mx, int mz, int m2x, int m2z) {
    int n;
    if (ox2 == g_avl_oas_x && oz2 == g_avl_oas_z) { g_avl_oas_hit = 1; return 1; }
    for (n = 0; n < 2; n++) {
        int nx = n ? m2x : mx, nz = n ? m2z : mz, t, w;
        DWORD v = avl_at(p, nx, nz);
        char l;
        if (!v) return 0;
        t = (AVL_ST(v) + 3) & 3;                                  /* the half's travel side */
        for (w = 0; w < 4; w++) if (ox2 + AVL_D[w][0] == nx && oz2 + AVL_D[w][1] == nz) break;
        if (w == 4) return 0;
        l = avl_letter(AVL_ID(o), AVL_ST(o), w);
        if (!l) return 0;
        if (l != ((nx + AVL_D[t][0] == ox2 && nz + AVL_D[t][1] == oz2) ? 'I' : 'O')) return 0;
    }
    return 1;
}

/* the corner block past the row at offset k: 0 none, 1 inner bend on A, 2 inner bend on B; *ox *oz = the other band's
   first-half cell beside the block, *oaxis its axis, *oass the end of it that faces the corner */
/* task avpaint: *stage (may be NULL) = the furthest check either inner-bend choice passed, AVL_CSTAGE */
static const char *AVL_CSTAGE[8] = { "no 11203 inner bend in the end row", "the cells beside the inner bend are not 11204 halves",
    "the 11203 / 11204 states are not a corner", "the outer cell is neither a bend nor a fitting avlj piece",
    "a block cell is claimed or a foreign variant", "the other band's first row is not a band row",
    "corner + T: the T row beside the block is not a road crossing the other band", "corner + T: no avlt piece fits a cell" };

/* task avpaint, CORNER + T (owner save 2026-10-27, "Big One" (567..569, 31..32)): a plain road meeting the other band's
   first row right beside a corner block. The stock tiler puts a T 39 / X 43 on that row (the "T row") and, when the road
   is on the outer side, links the inner bend and the other band's half beside it through their shared edge (both
   become T 39: inner bend + that edge, half + that edge). The block is then 3 rows deep from the other band's side.
   One-way: the corner cells as usual (the outer bend avlu, the halves avls, an unlinked inner bend avlk), every linked
   cell and both T row cells an `avlt` box-cell piece found by its outline / modes per side (the AVX box-cell letters,
   avjunc_build.py: one 2 x 2 paved box with the inner band's half as an arm, the outer bend as an arm, the other band
   as an arm, the road as a two-way arm). The other band begins one row further out. Bands joined through it convert
   all or nothing, as through a corner. Off: SC3NETMOD_AVLCT=0 (then the block is refused, as before). */
typedef struct { WORD piece; char ol[4], md[4]; } AvlT;
#define AVL_MAXT 16
static AvlT g_avl_t[AVL_MAXT];
static int g_avl_nt, g_avl_ct = -1;
typedef struct { int n, link_in, link_m2, join; int x[4], z[4]; DWORD want[4]; BYTE mapv[4]; } AvlCT;   /* join: D2b */

static int avl_ct_on(void) {
    if (g_avl_ct < 0) {
        g_avl_ct = !env_off("SC3NETMOD_AVLCT");
        logf("avl: corner + T %s (%d avlt piece(s))", g_avl_ct ? "on" : "off (SC3NETMOD_AVLCT=0)", g_avl_nt);
    }
    return g_avl_ct && g_avl_nt;
}

static int avl_is_t(WORD id) {
    int k;
    for (k = 0; id && k < g_avl_nt; k++) if (g_avl_t[k].piece == id) return 1;
    return 0;
}

static void avl_t_line(const char *path, const char *line) {
    unsigned long v;
    char o[8], m[8];
    int k;
    if (sscanf(line + 5, "%lu %4s %4s", &v, o, m) != 3 || !v || v > 0xffff || strlen(o) != 4 || strlen(m) != 4 ||
        !g_base[v] || g_avl_nt >= AVL_MAXT) {
        logf("### avl: %s: bad corner + T line (piece not a variant, or too many): '%s'", path, line);
        return;
    }
    for (k = 0; k < 4; k++)
        if (!strchr("IAC", o[k]) || !strchr("IOTC", m[k])) { logf("### avl: %s: bad letters: '%s'", path, line); return; }
    g_avl_t[g_avl_nt].piece = (WORD)v;
    memcpy(g_avl_t[g_avl_nt].ol, o, 4);
    memcpy(g_avl_t[g_avl_nt].md, m, 4);
    g_avl_nt++;
    logf("avl: %s: corner + T piece %lu on base %u, outline %.4s modes %.4s at state 0", path, v, g_base[v], o, m);
}

static int avl_arms(DWORD v) { return v ? avx_arms(v) : 0; }      /* N E S W bits, -1 unknown (sc3netmod_avx.c) */

/* the avlt piece (id << 8 | state) with outline `ol` and modes `md` (world sides N E S W) on cell value v, 0 none: same
   base as the cell, written at a state with the cell's own connections (the cell's state first) */
static DWORD avl_ct_find(DWORD v, const char *ol, const char *md) {
    WORD base = avx_stock_of(AVL_ID(v));
    int arms = base ? avx_stock_arms(base) : -1, cst = AVL_ST(v), k, i, w;
    if (arms < 0) return 0;
    for (k = 0; k < g_avl_nt; k++) {
        if (g_base[g_avl_t[k].piece] != base) continue;
        for (i = 0; i < 4; i++) {
            int st = (cst + i) & 3;
            if (avx_rotm(arms, st) != avx_rotm(arms, cst)) continue;
            for (w = 0; w < 4; w++)
                if (g_avl_t[k].ol[(w - st) & 3] != ol[w] || g_avl_t[k].md[(w - st) & 3] != md[w]) break;
            if (w == 4) return ((DWORD)g_avl_t[k].piece << 8) | (DWORD)st;
        }
    }
    return 0;
}

static int avl_ct_cell(AvlCT *ct, int x, int z, DWORD v, const char *ol, const char *md, BYTE mapv) {
    DWORD w = avl_ct_find(v, ol, md);
    if (!w) {                                                     /* task avdiamond D2: which piece is missing */
        static volatile LONG nmiss;
        if (InterlockedIncrement(&nmiss) <= 40)
            logf("avl: corner + T: no avlt piece for (%d,%d) %u.%d (base %u) outline %.4s modes %.4s (world N E S W)",
                 x, z, AVL_ID(v), AVL_ST(v), avx_stock_of(AVL_ID(v)), ol, md);
    }
    if (!w || ct->n >= 4) return 0;
    ct->x[ct->n] = x; ct->z[ct->n] = z; ct->want[ct->n] = w; ct->mapv[ct->n] = mapv; ct->n++;
    return 1;
}

static int avd_ct_joinrow(AvlPass *p, int oaxis, int x, int z, int k1);   /* task avdiamond D2 */
/* task avends B2 (2026-11-09, round brief ROUND_2026-11-09_avends.md): a corner + T whose linked half is a plain road
   29 (the stock tiler unlinked it; the inner bend 39 keeps its arm toward it). Off: SC3NETMOD_AVCT29=0 */
static int g_avct29 = -1;
static int avct29_on(void) {
    if (g_avct29 < 0) {
        g_avct29 = !env_off("SC3NETMOD_AVCT29");
        logf("avl: corner + T with a plain-road half (avends B2) %s", g_avct29 ? "on" : "off (SC3NETMOD_AVCT29=0)");
    }
    return g_avct29;
}
static int avl_corner_at(AvlPass *p, int axis, int ax, int az, int k, int end, int *oaxis, int *ox, int *oz, int *oass,
                         int *stage, AvlCT *ct) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, fwd = end > 0, ib;
    int x = ax + dx * k, z = az + dz * k, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
    int x2 = x + dx * end, z2 = z + dz * end, bx2 = bx + dx * end, bz2 = bz + dz * end;
    DWORD a = avl_at(p, x, z), b = avl_at(p, bx, bz), a2 = avl_at(p, x2, z2), b2 = avl_at(p, bx2, bz2);
    int dummy = 0, cton = avl_ct_on();
    int sL = axis ? (fwd ? 1 : 3) : (fwd ? 2 : 0);                 /* from the end row to the next row */
    AvlCT ct0;
    if (!stage) stage = &dummy;
    if (!ct) ct = &ct0;
    *stage = 0;
    ct->n = ct->link_in = ct->link_m2 = ct->join = 0;
    if (!a || !b || !a2 || !b2) return 0;
    for (ib = 0; ib < 2; ib++) {
        const signed char *S = AVL_CST[axis][fwd][ib];
        DWORD in = ib ? b : a, mid = ib ? a : b, mid2 = ib ? b2 : a2, out = ib ? a2 : b2;
        int ox2 = ib ? x2 : bx2, oz2 = ib ? z2 : bz2, mx = ib ? x : bx, mz = ib ? z : bz;
        int m2x = ib ? bx2 : x2, m2z = ib ? bz2 : z2, bend, k2, lin = 0, lm2 = 0;
        int sT = axis ? (ib ? 2 : 0) : (ib ? 1 : 3);               /* from the inner bend toward the other band */
        const int ST[4] = { AVL_ST(a), AVL_ST(b), AVL_ST(a2), AVL_ST(b2) };
        const int iin = ib ? 1 : 0, im2 = ib ? 3 : 2;
        if (!avl_is_bend(AVL_ID(in), g_avl_corner)) {              /* corner + T: a linked inner bend (39 / ours) */
            if (!cton || !(AVL_ID(in) == 39 || avl_is_t(AVL_ID(in))) ||
                avl_arms(in) != (avx_rotm(avx_stock_arms(11203), S[iin]) | (1 << sL))) continue;
            lin = 1;
        }
        if (*stage < 1) *stage = 1;
        if (!avl_is_straight(AVL_ID(mid))) continue;
        if (!avl_is_straight(AVL_ID(mid2))) {                      /* corner + T: a linked half */
            if (cton && lin && avct29_on() && avx_stock_of(AVL_ID(mid2)) == 29 &&
                avl_arms(mid2) == avx_rotm(avx_stock_arms(11204), S[im2])) {
                /* task avends B2 (owner's Big One (568,32), newest save): the stock tiler left a plain road 29 where
                   the linked half stands; the inner bend's link arm (sL) points at it and the 29 has no arm back.
                   Read as the linked half: written as a base-29 avlt piece (20900), so the save keeps the 29 */
                lm2 = 1;
            } else {
                if (!cton || !(AVL_ID(mid2) == 39 || avl_is_t(AVL_ID(mid2))) ||
                    avl_arms(mid2) != (avx_rotm(avx_stock_arms(11204), S[im2]) | (1 << ((sL + 2) & 3)))) continue;
                lm2 = 1;
            }
        }
        if (*stage < 2) *stage = 2;
        bend = avl_is_bend(AVL_ID(out), g_avl_uturn);
        for (k2 = 0; k2 < 4; k2++)                                 /* a declared outer piece: its own state */
            if (ST[k2] != S[k2] && (bend || k2 != (ib ? 2 : 3)) && !(lin && k2 == iin) && !(lm2 && k2 == im2)) break;
        if (k2 < 4) continue;
        if (*stage < 3) *stage = 3;
        if (!bend && !avl_outer_join(p, out, ox2, oz2, mx, mz, m2x, m2z)) continue;
        if (*stage < 4) *stage = 4;
        if (!avl_free(p, x, z, a) || !avl_free(p, bx, bz, b) || !avl_free(p, x2, z2, a2) || !avl_free(p, bx2, bz2, b2)) {
            if (bend || !avl_free(p, ib ? bx : x, ib ? bz : z, in) || !avl_free(p, mx, mz, mid) ||
                !avl_free(p, m2x, m2z, mid2))
                return 0;                                          /* (a declared outer cell is not ours: not checked) */
        }
        *stage = 5;
        *oaxis = 1 - axis;
        if (axis == 0) { *ox = ib ? bx + 1 : x - 1; *oz = min(z, z2); *oass = ib ? -1 : 1; }   /* along x: W / E */
        else { *ox = min(x, x2); *oz = ib ? bz + 1 : z - 1; *oass = ib ? -1 : 1; }            /* along z: N / S */
        if (!lin && !lm2 && avl_row(p, *oaxis, *ox, *oz, 0)) return ib + 1;
        if (!lm2 && avd_on() && avd_ct_joinrow(p, *oaxis, *ox, *oz, ib ? -1 : 1) &&
            avd_near_hwy(p->mgr, p->lay, ib ? bx : x, ib ? bz : z, p->W, p->H)) {   /* (lin: a linked 39, or a bend:
                                                                    our corner piece after a reload, or a stock 11203) */
            /* task avdiamond D2b (owner's Big One (604..605,117..118)): the inner bend is a 39 whose extra arm (toward
               the next row) leads nowhere, and the other side of the block is a junction (AVX's box (603,117/118)), not
               a band: the corner converts with this band alone. The bend is written as avcore's corner piece at the
               11203 state the corner wants (it saves as that 11203: the stub arm goes) and answers avl_dir toward the
               junction, so AVX reads that box arm one-way */
            int sT = axis ? (ib ? 2 : 0) : (ib ? 1 : 3), ix = ib ? bx : x, iz = ib ? bz : z;
            ct->x[0] = ix; ct->z[0] = iz; ct->want[0] = ((DWORD)g_avl_corner << 8) | (DWORD)S[iin];
            ct->mapv[0] = (BYTE)(1 + sT); ct->n = 1;
            ct->link_in = 1; ct->link_m2 = 0; ct->join = 1;
            return ib + 1;
        }
        if (!cton) return 0;
        {   /* corner + T: the T row at (ox, oz), the other band one row further out */
            int ix = ib ? bx : x, iz = ib ? bz : z;                /* the inner bend */
            int tax = ix + AVL_D[sT][0], taz = iz + AVL_D[sT][1], tbx = m2x + AVL_D[sT][0], tbz = m2z + AVL_D[sT][1];
            DWORD ta = avl_at(p, tax, taz), tb = avl_at(p, tbx, tbz);
            int oT = (sT + 2) & 3, oL = (sL + 2) & 3, A, B, ra, rb, fin;
            char ol[4], md[4];
            *stage = 6;
            if (!ta || !tb || !avl_free(p, tax, taz, ta) || !avl_free(p, tbx, tbz, tb)) return 0;
            if (!(AVL_ID(ta) == 39 || AVL_ID(ta) == 43 || avl_is_t(AVL_ID(ta))) ||
                !(AVL_ID(tb) == 39 || AVL_ID(tb) == 43 || avl_is_t(AVL_ID(tb)))) return 0;
            A = avl_arms(ta); B = avl_arms(tb);
            if (A < 0 || B < 0) return 0;
            ra = (A >> oL) & 1; rb = (B >> sL) & 1;                /* a road on the outside of each */
            if ((A & ~(1 << oL)) != ((1 << oT) | (1 << sT) | (1 << sL))) return 0;
            if ((B & ~(1 << sL)) != ((1 << oT) | (1 << sT) | (1 << oL))) return 0;
            if (!ra && !rb) return 0;
            if (ra && !(avl_arms(avl_at(p, tax + AVL_D[oL][0], taz + AVL_D[oL][1])) > 0 &&
                        (avl_arms(avl_at(p, tax + AVL_D[oL][0], taz + AVL_D[oL][1])) & (1 << sL)))) return 0;
            if (rb && !(avl_arms(avl_at(p, tbx + AVL_D[sL][0], tbz + AVL_D[sL][1])) > 0 &&
                        (avl_arms(avl_at(p, tbx + AVL_D[sL][0], tbz + AVL_D[sL][1])) & (1 << oL)))) return 0;
            if (axis == 0) *ox += ib ? 1 : -1; else *oz += ib ? 1 : -1;
            if (!avl_row(p, *oaxis, *ox, *oz, 0)) { *stage = 5; return 0; }
            *stage = 7;
            /* flow: the band's half at the inner bend runs into the block when the other half (mid) runs away from it */
            fin = ((S[ib ? 0 : 1] + 3) & 3) == oL;
            ct->link_in = lin; ct->link_m2 = lm2;
            if (lin) {
                memset(ol, 'C', 4); memset(md, 'C', 4);
                ol[oL] = 'A'; md[oL] = fin ? 'I' : 'O';
                ol[sT] = 'I'; md[sT] = fin ? 'O' : 'I';
                ol[sL] = 'I';
                if (!avl_ct_cell(ct, ix, iz, in, ol, md, 0xff)) return 0;
            }
            if (lm2) {
                memset(ol, 'C', 4); memset(md, 'C', 4);
                ol[sT] = 'I'; md[sT] = fin ? 'I' : 'O';
                ol[oT] = 'A'; md[oT] = fin ? 'O' : 'I';
                ol[oL] = 'I';
                if (!avl_ct_cell(ct, m2x, m2z, mid2, ol, md, (BYTE)(1 + (fin ? oT : sT)))) return 0;
            }
            memset(ol, 'C', 4); memset(md, 'C', 4);                /* T row cell beside the inner bend */
            ol[oT] = lin ? 'I' : 'A'; md[oT] = fin ? 'I' : 'O';
            ol[sT] = 'A'; md[sT] = fin ? 'O' : 'I';
            ol[sL] = 'I'; md[sL] = 'T';
            if (ra) {                                              /* task avdiamond D2: an off-ramp's lanes come in */
                ol[oL] = 'A';
                md[oL] = avd_ramp(AVL_ID(avl_at(p, tax + AVL_D[oL][0], taz + AVL_D[oL][1]))) == 1 ? 'I' : 'T';
            }
            if (!avl_ct_cell(ct, tax, taz, ta, ol, md, 0xff)) return 0;
            memset(ol, 'C', 4); memset(md, 'C', 4);                /* T row cell beside the other half */
            ol[oT] = lm2 ? 'I' : 'A'; md[oT] = fin ? 'O' : 'I';
            ol[sT] = 'A'; md[sT] = fin ? 'I' : 'O';
            ol[oL] = 'I'; md[oL] = 'T';
            if (rb) {
                ol[sL] = 'A';
                md[sL] = avd_ramp(AVL_ID(avl_at(p, tbx + AVL_D[sL][0], tbz + AVL_D[sL][1]))) == 1 ? 'I' : 'T';
            }
            if (!avl_ct_cell(ct, tbx, tbz, tb, ol, md, 0xff)) return 0;
            return ib + 1;
        }
    }
    return 0;
}

static int avl_on_stack(AvlStack *stk, int axis, int x, int z) {
    int i;
    for (i = 0; i < stk->n; i++) {
        AvlSeed *s = &stk->s[i];
        if (s->axis != axis) continue;
        if (axis == 0 ? (x == s->x && z >= s->z && z < s->z + s->n) : (z == s->z && x >= s->x && x < s->x + s->n)) return 1;
    }
    return 0;
}

/* task avdiamond D2 (owner's Big One (598..600,116..118)): the corner band's side of a corner + T may be a junction
   instead of a band: the row beside the block holds two avlj pieces (AVX's link noses after the ramp box (598,115)) whose
   letters on the side facing the block carry the corner band's directions. The block is then decided with the band
   beyond the T row alone, and that band writes it. Off with SC3NETMOD_AVDIAMOND=0 (avd_on, sc3netmod_avx.c). */
static int avd_ct_joinrow(AvlPass *p, int oaxis, int x, int z, int k1) {
    int bx = x + (oaxis ? 0 : 1), bz = z + (oaxis ? 1 : 0);
    int face = oaxis ? (k1 > 0 ? 1 : 3) : (k1 > 0 ? 2 : 0);          /* the join row's side facing the block */
    int ta = oaxis ? 1 : 0, tb = oaxis ? 3 : 2;                       /* along z: A runs N, B S; along x: A E, B W */
    DWORD a = avl_at(p, x, z), b = avl_at(p, bx, bz);
    char la, lb;
    if (!a || !b || !avd_on()) return 0;
    la = avl_letter(AVL_ID(a), AVL_ST(a), face);
    lb = avl_letter(AVL_ID(b), AVL_ST(b), face);
    /* a half running away from the block (toward (face + 2)) enters the join across `face`: I; the other leaves: O */
    return la && lb && la == (ta == ((face + 2) & 3) ? 'I' : 'O') && lb == (tb == ((face + 2) & 3) ? 'I' : 'O');
}

/* task avpaint: is the row at offset k (past the run, toward `end`) the T row of a corner + T whose corner band is the
   other axis? -> 1 with that band's first-half cell (*sx, *sz) and its end facing the corner (*se); *join = 1 when that
   side is a junction row (avd_ct_joinrow), not a band */
static int avl_ct_side(AvlPass *p, int axis, int ax, int az, int k, int end, int *sx, int *sz, int *se, int *join) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, c;
    if (join) *join = 0;
    if (!avl_ct_on()) return 0;
    for (c = 0; c < 2; c++) {
        int ax1, az1, k1 = c ? -1 : 1, e1 = c ? -1 : 1, oa, ox, oz, os, jn = 0;
        AvlCT ct;
        if (axis == 1) { ax1 = min(ax + dx * (k + end), ax + dx * (k + 2 * end)); az1 = c ? az + 2 : az - 1; }
        else { az1 = min(az + dz * (k + end), az + dz * (k + 2 * end)); ax1 = c ? ax + 2 : ax - 1; }
        if (!avl_row(p, 1 - axis, ax1, az1, 0)) {
            if (!avd_ct_joinrow(p, 1 - axis, ax1, az1, k1)) continue;
            jn = 1;
        }
        if (!avl_corner_at(p, 1 - axis, ax1, az1, k1, e1, &oa, &ox, &oz, &os, NULL, &ct) || !ct.n) continue;
        if (oa != axis || ox != ax + dx * (k - end) || oz != az + dz * (k - end)) continue;
        *sx = ax1; *sz = az1; *se = e1;
        if (join) *join = jn;
        return 1;
    }
    return 0;
}

/* task avdiamond D3 (owner's Big One (604..605,131..132)): a TIGHT corner. Two bands meet at a shared X 43: the end
   row of this band holds its U-turn bend P (the 11203 of the end pattern) and the X Q; the cell Q' past Q (in this
   band's direction) is the other band's U-turn bend, and the other band begins beside Q / Q'. One-way: P and Q' are U-turn
   quarters (avlu), Q an avlt piece (outline AAAA) carrying this band's half in Q's column (it runs into the corner)
   to the other band's half beside Q, and the other band's half from Q' to the bend P (seen from either band). The
   mirrored corner needs another piece and is refused. The two bands convert together, as through a corner. */
typedef struct { int px, pz, qx, qz, q2x, q2z; DWORD want; } AvlTQ;
static const int AVL_USTATE[2][2][2] = { { { 3, 0 }, { 2, 1 } }, { { 3, 2 }, { 0, 1 } } };   /* [axis][fwd][A/B] */
static int avl_tight_at(AvlPass *p, int axis, int ax, int az, int k, int end, int *oaxis, int *ox, int *oz, int *oass,
                        AvlTQ *tq) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, fwd = end > 0, pk;
    int x = ax + dx * k, z = az + dz * k, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
    int dEnd = axis ? (fwd ? 1 : 3) : (fwd ? 2 : 0);
    if (!avd_on() || !g_avl_uturn) return 0;
    for (pk = 0; pk < 2; pk++) {                               /* P on A (pk 0) or on B */
        int px = pk ? bx : x, pz = pk ? bz : z, qx = pk ? x : bx, qz = pk ? z : bz, dPQ, q2x, q2z, oa, s, slot, fw2, hx, hz;
        DWORD P = avl_at(p, px, pz), Q = avl_at(p, qx, qz), Q2, H, w;
        WORD qb;
        char ol[5] = "AAAA", md[4];
        if (!P || !Q || !avl_is_bend(AVL_ID(P), g_avl_uturn) || AVL_ST(P) != AVL_USTATE[axis][fwd][pk]) continue;
        if (!avd_near_hwy(p->mgr, p->lay, qx, qz, p->W, p->H)) continue;         /* group D: beside a highway only */
        qb = AVL_ID(Q) < 20000 ? AVL_ID(Q) : g_base[AVL_ID(Q)];
        if (qb != 43 || (AVL_ID(Q) != 43 && !avl_is_t(AVL_ID(Q)))) continue;
        for (dPQ = 0; dPQ < 4 && !(px + AVL_D[dPQ][0] == qx && pz + AVL_D[dPQ][1] == qz); dPQ++) ;
        if (dPQ == 4) continue;
        q2x = qx + AVL_D[dEnd][0]; q2z = qz + AVL_D[dEnd][1];
        Q2 = avl_at(p, q2x, q2z);
        if (!Q2 || !avl_is_bend(AVL_ID(Q2), g_avl_uturn)) continue;
        hx = qx - AVL_D[dEnd][0]; hz = qz - AVL_D[dEnd][1];        /* this band's half in Q's column */
        H = avl_at(p, hx, hz);
        if (!H) continue;
        {   int t = (AVL_ST(H) + 3) & 3;                            /* into the corner, or away from it (the other view) */
            if (t != dEnd && t != ((dEnd + 2) & 3)) continue;
            hz = t == dEnd;                                         /* reused below as the flag */
        }
        oa = 1 - axis;
        {   /* the other band: first row beside Q / Q' (toward dPQ), its end toward the corner */
            int c1x = qx + AVL_D[dPQ][0], c1z = qz + AVL_D[dPQ][1], c2x = q2x + AVL_D[dPQ][0], c2z = q2z + AVL_D[dPQ][1];
            int first = oa ? (c1z < c2z) : (c1x < c2x);             /* along x: A = smaller z; along z: smaller x */
            *ox = first ? c1x : c2x; *oz = first ? c1z : c2z;
            slot = first ? 1 : 0;                                   /* Q' is the A cell when c2 is first */
            s = (dPQ == 1 || dPQ == 2) ? -1 : 1;                     /* the corner lies on its back (-1) or forward end */
        }
        fw2 = s > 0;
        if (AVL_ST(Q2) != AVL_USTATE[oa][fw2][slot]) continue;
        if (!avl_row(p, oa, *ox, *oz, 0)) continue;
        if (!avl_free(p, px, pz, P) || !avl_free(p, qx, qz, Q) || !avl_free(p, q2x, q2z, Q2)) continue;
        if (hz) { md[(dEnd + 2) & 3] = 'I'; md[dPQ] = 'O'; md[dEnd] = 'I'; md[(dPQ + 2) & 3] = 'O'; }
        else    { md[dPQ] = 'I'; md[(dEnd + 2) & 3] = 'O'; md[(dPQ + 2) & 3] = 'I'; md[dEnd] = 'O'; }
        /* (the mirrored corner gives letters no declared piece has: refused below) */
        w = avl_ct_find(Q, ol, md);
        if (!w) {
            static volatile LONG nmiss;
            if (InterlockedIncrement(&nmiss) <= 20)
                logf("avl: tight corner: no avlt piece for (%d,%d) outline AAAA modes %.4s (world N E S W)", qx, qz, md);
            continue;
        }
        *oaxis = oa; *oass = s;
        if (tq) { tq->px = px; tq->pz = pz; tq->qx = qx; tq->qz = qz; tq->q2x = q2x; tq->q2z = q2z; tq->want = w; }
        return 1;
    }
    return 0;
}

/* the row past the run at offset k (end = -1 the back end, +1 the forward end): acceptable? *u = 1 U-turn, 2 / 3 a
   corner (inner bend on A / B). assume == end: the caller's end, accepted whatever stands on it (avl_band_ok, and the
   band beyond a corner, which is being decided by the caller) */
/* task avends A2 (2026-11-09, round brief ROUND_2026-11-09_avends.md, owner's Big One (485,18..19)): a U-turn pair
   whose one cell is a T 39 = the U-turn bend plus one road arm (the stock tiler's T where a road leaves the end; there
   a diagonal road 35). One-way: the 11203 -> avcore's U-turn quarter, the 39 -> an `avlt` box-cell piece found by its
   letters (the side toward the other U-turn cell 'I', the band side 'A', the road 'A' / two-way 'T'). -> 1 with the
   39 cell (*cx, *cz) and its piece (id << 8 | state), the 11203 cell (*ux, *uz). Off with SC3NETMOD_AVUEND=0. */
static int avu_road_uturn(AvlPass *p, int axis, int fwd, int x, int z, int bx, int bz, int *cx, int *cz, DWORD *want,
                          int *ux, int *uz) {
    static const int USTATE[2][2][2] = { { { 3, 0 }, { 2, 1 } }, { { 3, 2 }, { 0, 1 } } };   /* as avl_end */
    int face = axis ? (fwd ? 3 : 1) : (fwd ? 0 : 2), toward = axis ? (fwd ? 1 : 3) : (fwd ? 2 : 0), c;
    if (!avund_on() || !g_avl_uturn || !avl_ct_on()) return 0;
    for (c = 0; c < 2; c++) {                                  /* c = the cell holding the T (0: A, 1: B) */
        int tx = c ? bx : x, tz = c ? bz : z, ox = c ? x : bx, oz = c ? z : bz, r, extra, tr, oside, w;
        DWORD t = avl_at(p, tx, tz), o = avl_at(p, ox, oz), rd;
        char ol[4], md[4];
        if (!t || !o || avx_stock_of(AVL_ID(o)) != 11203 || AVL_ST(o) != USTATE[axis][fwd][c ^ 1]) continue;
        if (avx_stock_of(AVL_ID(t)) != 39 || !avl_free(p, tx, tz, t) || !avl_free(p, ox, oz, o)) continue;
        extra = avl_arms(t) & ~avx_rotm(avx_stock_arms(11203), USTATE[axis][fwd][c]);
        if (extra <= 0 || (extra & (extra - 1)) ||
            (avl_arms(t) & avx_rotm(avx_stock_arms(11203), USTATE[axis][fwd][c])) !=
                avx_rotm(avx_stock_arms(11203), USTATE[axis][fwd][c])) continue;
        for (r = 0; r < 4; r++) if (extra == 1 << r) break;
        if (r == face) continue;
        rd = avl_at(p, tx + AVL_D[r][0], tz + AVL_D[r][1]);
        if (!rd) continue;                                     /* the road beyond (a diagonal 35: arms not known) */
        if (avl_arms(rd) > 0 && !(avl_arms(rd) & (1 << ((r + 2) & 3)))) continue;
        for (oside = 0; oside < 4; oside++) if (tx + AVL_D[oside][0] == ox && tz + AVL_D[oside][1] == oz) break;
        tr = c ? (axis ? 3 : 2) : (axis ? 1 : 0);              /* the T cell's half travel (A: N / E, B: S / W) */
        for (w = 0; w < 4; w++) { ol[w] = 'C'; md[w] = 'C'; }
        ol[oside] = 'I'; ol[face] = 'A'; ol[r] = 'A'; md[r] = 'T';
        if (tr == toward) { md[face] = 'I'; md[oside] = 'O'; }  /* the half runs into the end: band -> other cell */
        else { md[oside] = 'I'; md[face] = 'O'; }               /* it leaves the end: other cell -> band */
        *want = avl_ct_find(t, ol, md);
        if (!*want) {
            static volatile LONG nmiss;
            if (InterlockedIncrement(&nmiss) <= 20)
                logf("avl: U-turn with a road: no avlt piece for (%d,%d) %u.%d outline %.4s modes %.4s (world N E S W)",
                     tx, tz, AVL_ID(t), AVL_ST(t), ol, md);
            continue;
        }
        *cx = tx; *cz = tz; *ux = ox; *uz = oz;
        return 1;
    }
    return 0;
}

/* task avends A1: past the join row (x, z)/(bx, bz) at this end, over every further row of join pieces (AVX's noses and
   box rows, at most 6), is the next row the stock U-turn pair of this end (11203 / avcore's U-turn at the end
   pattern's states, both free)? -> 1 with its cells */
static int avu_uturn_past(AvlPass *p, int axis, int fwd, int x, int z, int bx, int bz, int *x2, int *z2, int *bx2,
                          int *bz2) {
    static const int USTATE[2][2][2] = { { { 3, 0 }, { 2, 1 } }, { { 3, 2 }, { 0, 1 } } };   /* as avl_end */
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, end = fwd ? 1 : -1, face = axis ? (fwd ? 3 : 1) : (fwd ? 0 : 2), n;
    if (!avund_on() || !g_avl_uturn) return 0;
    for (n = 1; n <= 7; n++) {
        int cx = x + dx * end * n, cz = z + dz * end * n, ex = bx + dx * end * n, ez = bz + dz * end * n;
        DWORD a = avl_at(p, cx, cz), b = avl_at(p, ex, ez);
        if (!a || !b) return 0;
        if (avx_stock_of(AVL_ID(a)) == 11203 && avx_stock_of(AVL_ID(b)) == 11203) {
            if (AVL_ST(a) != USTATE[axis][fwd][0] || AVL_ST(b) != USTATE[axis][fwd][1] ||
                !avl_free(p, cx, cz, a) || !avl_free(p, ex, ez, b)) return 0;
            *x2 = cx; *z2 = cz; *bx2 = ex; *bz2 = ez;
            return 1;
        }
        if (!avl_letter(AVL_ID(a), AVL_ST(a), face) || !avl_letter(AVL_ID(b), AVL_ST(b), face)) return 0;
    }
    return 0;
}

/* AVBSHORT (stream bridgeends2, round 2026-12-10, owner item 5 "entrance of 2 road bridge is not following avenue
   style", owner_05): an avenue dragged onto a bridge from open ground (Force bridge on land, or a short drag over
   water) has no flat straight row between its dead end and the bridge: the stock tiler lays the end U-turn pair, then
   the climb (11201 / 11202 and 31 / 32 slope rows, FORCEBRIDGE's 4 approach cells), then the ramps. AVB wants its
   merge / split pair on the first straight row in from the ramps and found the U-turn row there ("the row 3 in (11203 /
   11203) is not a straight half", measured in game 2026-12-10), so the band stayed stock two-way and the land showed
   two plain roads with yellow lines and U-turn caps. Rule: when the slope rows of a bridge end reach back to the
   band's other end and that end is the stock U-turn pair (at its end states, both cells free), the bridge end is
   accepted without a transition row: the U-turn pair converts (avlu), avenue slope rows get their one-way halves and
   plain road slope rows stay stock and are marked for AVB HOP, as on any AVB end (avb_trans_k then returns the U-turn
   row, so every band row counts as "past the transition"). Each bridge row is then reached from one one-way half only,
   so it carries one direction. No merge / split: a car on the median lane of a slope half meets the ramp's
   other-direction slot, the same as on an AVB end whose transition row sits further in. Load rule as AVB: accepted at
   load only when the U-turn pair already holds AVL's U-turn piece. Off: SC3NETMOD_AVBSHORT=0. */
static int g_avbs_on = -1;
static volatile LONG g_avbs_n;
static int avbs_uturn(AvlPass *p, int axis, int fwd, int x, int z, int bx, int bz, DWORD a, DWORD b) {
    static const int USTATE[2][2][2] = { { { 3, 0 }, { 2, 1 } }, { { 3, 2 }, { 0, 1 } } };   /* as avl_end */
    if (g_avbs_on < 0) {
        g_avbs_on = !env_off("SC3NETMOD_AVBSHORT");
        logf("avl: AVBSHORT (a bridge end whose slope rows reach the band's U-turn end) %s",
             g_avbs_on ? "on" : "off (SC3NETMOD_AVBSHORT=0)");
    }
    if (!g_avbs_on || !g_avl_uturn || !a || !b) return 0;
    return (AVL_ID(a) == 11203 || AVL_ID(a) == g_avl_uturn) && (AVL_ID(b) == 11203 || AVL_ID(b) == g_avl_uturn) &&
           AVL_ST(a) == USTATE[axis][fwd][0] && AVL_ST(b) == USTATE[axis][fwd][1] && avl_free(p, x, z, a) &&
           avl_free(p, bx, bz, b);
}

/* stream bvdeck (round 2026-12-11): OWB one-way decks (sc3netmod_spbridge.c, block comment there). An accepted AVB end
   goes ONE-WAY (end kind 12 instead of 11) when the two bridges can carry the one-way forms (owb_capable: two twin runs,
   every cell with its form) and the band past the far ramps converts too (avl_band_ok, the bridge end taken as a join);
   at a city load only when both ramps already hold one-way forms (a city saved in one-way mode). Kind 12 writes no
   merge / split and converts the plain slope rows like any band row; the ramps are marked for SPB (owb_set). */
static int owb_on(void);
static int owb_capable(BYTE *mgr, int x, int z, int axis, int nrows);
static int owb_ramp_holds(BYTE *mgr, int x, int z);
static void owb_set(int x, int z, int on);
static int g_owb_depth;
static int avl_band_ok(int x, int z, int away);
static volatile LONG g_avb_n_ow;
/* stream owload (round 2026-12-11, owner call "convert at load"; off: SC3NETMOD_OWLOAD=0). conv = 1: the end was accepted
   by the load rule in MERGE mode (a city saved before one-way decks, or saved before an edit reached the bridge); the
   load pass then asks the edit rule below (owb_capable + the far band converts too), so a qualifying bridge switches at
   load instead of at the next nearby edit. Only ends the load rule already accepts: a band refused at load stays refused */
static int owload_on(void);
static void owload_note(const char *what, int x, int z);
static int avb_ow(AvlPass *p, int axis, int end, int x, int z, int bx, int bz, int conv) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, n, ok;
    if (!owb_on() || g_owb_depth) return 0;
    if (g_avl_inload) {
        if (owb_ramp_holds(p->mgr, x, z) && owb_ramp_holds(p->mgr, bx, bz)) return 1;
        if (!conv || !owload_on()) return 0;                       /* stream owload: else the edit rule */
    }
    if (!owb_capable(p->mgr, x, z, axis ? 1 : 2, 2)) return 0;
    for (n = 1; n <= AVB_MAXSPAN; n++) {                          /* the far ramp row */
        DWORD a = avl_at(p, x + dx * end * n, z + dz * end * n), b = avl_at(p, bx + dx * end * n, bz + dz * end * n);
        if (!a || !b) return 0;
        if (avb_ramp(AVL_ID(a), axis) && avb_ramp(AVL_ID(b), axis)) break;
    }
    if (n > AVB_MAXSPAN) return 0;
    g_owb_depth++;
    ok = avl_band_ok(x + dx * end * (n + 1), z + dz * end * (n + 1), axis ? (end > 0 ? 1 : 3) : (end > 0 ? 2 : 0));
    g_owb_depth--;
    if (ok && g_avl_inload) owload_note("avenue", x, z);          /* stream owload */
    return ok;
}

static int avl_end(AvlPass *p, int axis, int ax, int az, int k, int end, int *u, int assume, AvlStack *stk) {
    static const int USTATE[2][2][2] = { { { 3, 0 }, { 2, 1 } }, { { 3, 2 }, { 0, 1 } } };   /* [axis][fwd][A/B] */
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1;
    int x = ax + dx * k, z = az + dz * k, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
    int fwd = end > 0, da = axis ? 1 : 0, db = axis ? 3 : 2;     /* travel: along z A runs N, B runs S; along x A E, B W */
    int face = axis ? (fwd ? 3 : 1) : (fwd ? 0 : 2);             /* the end piece's side facing the band */
    int toward = axis ? (fwd ? 1 : 3) : (fwd ? 2 : 0);           /* travel side that points into this end */
    int c, oaxis, ox, oz, oass, hw, cst = 0, cjn = 0;
    AvlCT ct;
    DWORD a, b;
    char la, lb;
    const char *en = fwd ? "forward" : "back";
    *u = 0;
    if (x < 0 || z < 0 || bx < 0 || bz < 0 || x >= p->W || z >= p->H || bx >= p->W || bz >= p->H) return 1;   /* map edge */
    a = avl_at(p, x, z); b = avl_at(p, bx, bz);
    if (!a && !b) {
        avl_why(stk, "band along %s at (%d,%d): %s end (%d,%d)/(%d,%d) has no road (a dead end, not a U-turn pair)",
                axis ? "x" : "z", ax, az, en, x, z, bx, bz);
        return 0;
    }
    if (assume && assume == end) return 1;
    if ((AVL_ID(a) == 11203 || (g_avl_uturn && AVL_ID(a) == g_avl_uturn)) &&
        (AVL_ID(b) == 11203 || (g_avl_uturn && AVL_ID(b) == g_avl_uturn)) &&
        AVL_ST(a) == USTATE[axis][fwd][0] && AVL_ST(b) == USTATE[axis][fwd][1] &&
        avl_free(p, x, z, a) && avl_free(p, bx, bz, b)) {
        *u = g_avl_uturn != 0;
        if (!g_avl_uturn) avl_why(stk, "band along %s at (%d,%d): %s end is a U-turn pair but no avlu piece is loaded",
                                  axis ? "x" : "z", ax, az, en);
        return g_avl_uturn != 0;
    }
    {   /* task avends A2: a U-turn pair whose one cell carries a road arm */
        int tx, tz, ux, uz;
        DWORD tw;
        if (avu_road_uturn(p, axis, fwd, x, z, bx, bz, &tx, &tz, &tw, &ux, &uz)) { *u = 10; return 1; }
    }
    if (g_avl_corner && g_avl_uturn && (c = avl_corner_at(p, axis, ax, az, k, end, &oaxis, &ox, &oz, &oass, &cst, &ct))) {
        int k0, k1, ub, uf;
        *u = ct.n ? 4 + c : 1 + c;                               /* 2 / 3 corner, 5 / 6 corner + T */
        if (ct.join) return 1;                                   /* task avdiamond D2b: the other side is a junction */
        if (avl_on_stack(stk, oaxis, ox, oz)) return 1;          /* a loop of bands: that band is being decided above */
        if (stk->n >= AVL_DEPTH) {
            avl_why(stk, "band along %s at (%d,%d): %s end corner chain deeper than %d bands", axis ? "x" : "z", ax, az,
                    en, AVL_DEPTH);
            return 0;
        }
        return avl_decide_r(p, oaxis, ox, oz, &k0, &k1, &ub, &uf, oass, stk);   /* (its own reason if refused) */
    }
    if (g_avl_corner && g_avl_uturn && avl_ct_side(p, axis, ax, az, k, end, &ox, &oz, &oass, &cjn)) {
        int k0, k1, ub, uf;                                       /* task avpaint: the T row of a corner + T */
        *u = 7;
        if (cjn) return 1;                                        /* task avdiamond D2: a junction on the corner side */
        if (avl_on_stack(stk, 1 - axis, ox, oz)) return 1;
        if (stk->n >= AVL_DEPTH) {
            avl_why(stk, "band along %s at (%d,%d): %s end corner chain deeper than %d bands", axis ? "x" : "z", ax, az,
                    en, AVL_DEPTH);
            return 0;
        }
        return avl_decide_r(p, 1 - axis, ox, oz, &k0, &k1, &ub, &uf, oass, stk);
    }
    if (avl_tight_at(p, axis, ax, az, k, end, &oaxis, &ox, &oz, &oass, NULL)) {   /* task avdiamond D3 */
        int k0, k1, ub, uf;
        *u = 8;
        if (avl_on_stack(stk, oaxis, ox, oz)) return 1;
        if (stk->n >= AVL_DEPTH) {
            avl_why(stk, "band along %s at (%d,%d): %s end corner chain deeper than %d bands", axis ? "x" : "z", ax, az,
                    en, AVL_DEPTH);
            return 0;
        }
        return avl_decide_r(p, oaxis, ox, oz, &k0, &k1, &ub, &uf, oass, stk);
    }
    /* task avx32 (owner img10): a highway transition's ground row (hwave: the one-way hwavs pair, or the two-way T2
       pair it holds while the avenue stays two-way) is read as the one-way pair (T2 exit -> hwavs exit, T2 entry ->
       hwavs entry, same state) and is the band's to choose (*u = 4): avl_band writes the hwavs pair when the band
       converts and the T2 pair when it does not, as hwave_build would. Else the box at an avenue's far end and the
       ground row each wait on the other (both ask avl_band_ok) and neither converts once one went back to two-way,
       and a band decided outside hwave's pass box keeps a ground row of the other kind */
    /* orchestrator 2026-10-21: only a transition hwave_check accepts (hwave_row_ok, the same conditions), so a
       transition hwave refuses leaves the band, and the box that asks about it, stock */
    if (a && b && avb_on() && avb_ramp(AVL_ID(a), axis) && avb_ramp(AVL_ID(b), axis)) {   /* roadmenu round 3: AVB */
        /* the transition row: the first straight row in from the ramps, past at most AVB_MAXSLOPE slope rows (a forced
           bridge's approach climbs to the deck on stock slopes 31 / 32 / 11201 / 11202; those rows stay stock two-way,
           their lanes sit in the ramp's slots, so the merged curb lane runs straight through them) */
        int ns = 0, lx, lz, lbx, lbz;
        DWORD l1, l2;
        for (;;) {
            lx = x - dx * end * (ns + 1); lz = z - dz * end * (ns + 1);
            lbx = bx - dx * end * (ns + 1); lbz = bz - dz * end * (ns + 1);
            l1 = avl_at(p, lx, lz); l2 = avl_at(p, lbx, lbz);
            if (ns < AVB_MAXSLOPE && l1 && l2 && avb_slope(AVL_ID(l1)) && avb_slope(AVL_ID(l2))) { ns++; continue; }
            break;
        }
        if (dbv_claimed(x, z) || hwave_claimed(x, z) || dbv_claimed(bx, bz) || hwave_claimed(bx, bz)) {
            avl_why(stk, "band along %s at (%d,%d): %s end bridge ramps (%d,%d)/(%d,%d) claimed by another block",
                    axis ? "x" : "z", ax, az, en, x, z, bx, bz);
            return 0;
        }
        if ((!avl_is_straight(AVL_ID(l1)) || !avl_is_straight(AVL_ID(l2))) && ns >= 1 &&
            avbs_uturn(p, axis, !fwd, lx, lz, lbx, lbz, l1, l2)) {                 /* stream bridgeends2: AVBSHORT */
            if (g_avl_inload && (AVL_ID(l1) != g_avl_uturn || AVL_ID(l2) != g_avl_uturn)) {
                avl_why(stk, "band along %s at (%d,%d): %s end bridge ramps (%d,%d)/(%d,%d), slopes only up to the U-turn: "
                        "not converted before this save (AVB load rule: a road edit there converts it)", axis ? "x" : "z",
                        ax, az, en, x, z, bx, bz);
                return 0;
            }
            InterlockedIncrement(&g_avbs_n);
            *u = avb_ow(p, axis, end, x, z, bx, bz, 1) ? 12 : 11;           /* stream bvdeck: OWB (owload: conv) */
            if (*u == 12) InterlockedIncrement(&g_avb_n_ow);
            return 1;
        }
        if (!avl_is_straight(AVL_ID(l1)) || !avl_is_straight(AVL_ID(l2))) {
            avl_why(stk, "band along %s at (%d,%d): %s end bridge ramps (%d,%d) %u / (%d,%d) %u: the row %d in (%u / %u) is "
                    "not a straight half", axis ? "x" : "z", ax, az, en, x, z, AVL_ID(a), bx, bz, AVL_ID(b), ns + 1,
                    AVL_ID(l1), AVL_ID(l2));
            return 0;
        }
        {   /* stream bvdeck: a city saved in one-way mode holds straight halves on the transition row and one-way forms
               on the ramps; the load rule accepts that too */
            int owl = g_avl_inload && !avb_is(AVL_ID(l1)) && !avb_is(AVL_ID(l2)) && avb_ow(p, axis, end, x, z, bx, bz, 0);
            if (g_avl_inload && !owl && (!avb_is(AVL_ID(l1)) || !avb_is(AVL_ID(l2)))) {
                avl_why(stk, "band along %s at (%d,%d): %s end bridge ramps (%d,%d)/(%d,%d): not converted before this save "
                        "(AVB load rule: a road edit there converts it)", axis ? "x" : "z", ax, az, en, x, z, bx, bz);
                return 0;
            }
            *u = (owl || (!g_avl_inload && avb_ow(p, axis, end, x, z, bx, bz, 0))) ? 12 : 11;
            if (*u == 11 && g_avl_inload && avb_ow(p, axis, end, x, z, bx, bz, 1)) *u = 12;   /* stream owload */
            if (*u == 12) InterlockedIncrement(&g_avb_n_ow);
        }
        return 1;
    }
    hw = g_hwave_s[0] && g_hwave_p[2] && hwave_row_ok(p->mgr, x, z, a) && hwave_row_ok(p->mgr, bx, bz, b);
    if (hw) {
        if (AVL_ID(a) == g_hwave_p[2] || AVL_ID(a) == g_hwave_p[3])
            a = (a & ~0xffffUL) | g_hwave_s[AVL_ID(a) == g_hwave_p[2] ? 0 : 1];
        if (AVL_ID(b) == g_hwave_p[2] || AVL_ID(b) == g_hwave_p[3])
            b = (b & ~0xffffUL) | g_hwave_s[AVL_ID(b) == g_hwave_p[2] ? 0 : 1];
    }
    la = avl_letter(AVL_ID(a), AVL_ST(a), face);
    lb = avl_letter(AVL_ID(b), AVL_ST(b), face);
    if (!la || !lb) {
        avl_why(stk, "band along %s at (%d,%d): %s end (%d,%d) %u.%d%s + (%d,%d) %u.%d%s is not a U-turn pair, corner or "
                "avlj join (%s; corner check: %s)", axis ? "x" : "z", ax, az, en, x, z, AVL_ID(a), AVL_ST(a),
                avl_free(p, x, z, a) ? "" : " [claimed]", bx, bz, AVL_ID(b), AVL_ST(b), avl_free(p, bx, bz, b) ? "" : " [claimed]",
                !la && !lb ? "neither cell an avlj piece" : !la ? "first cell not an avlj piece" : "second cell not an avlj piece",
                AVL_CSTAGE[cst]);
        return 0;
    }
    if (la != (da == toward ? 'I' : 'O') || lb != (db == toward ? 'I' : 'O')) {
        avl_why(stk, "band along %s at (%d,%d): %s end join (%d,%d) %u.%d / (%d,%d) %u.%d letters %c%c on side %c, want %c%c",
                axis ? "x" : "z", ax, az, en, x, z, AVL_ID(a), AVL_ST(a), bx, bz, AVL_ID(b), AVL_ST(b), la, lb,
                AVL_SIDE[face], da == toward ? 'I' : 'O', db == toward ? 'I' : 'O');
        return 0;
    }
    if (hw) *u = 4;
    else {                                /* task avends A1: join rows (AVX's noses / box) with the stock U-turn past them */
        int x2, z2, bx2, bz2;
        if (avu_uturn_past(p, axis, fwd, x, z, bx, bz, &x2, &z2, &bx2, &bz2)) *u = 9;
    }
    return 1;
}

typedef struct { int x, z; DWORD want; } AvlW;

/* AVB: offset (row k along the band from (ax, az)) of the transition row of the bridge end past row kend (end -1 / +1):
   the first row in from the end whose cells are not both slopes, at most AVB_MAXSLOPE rows in */
static int avb_trans_k(AvlPass *p, int axis, int ax, int az, int kend, int end) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, n;
    for (n = 1; n <= AVB_MAXSLOPE; n++) {
        int k = kend - end * n, x = ax + dx * k, z = az + dz * k, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
        DWORD a = avl_at(p, x, z), b = avl_at(p, bx, bz);
        if (!(a && b && avb_slope(AVL_ID(a)) && avb_slope(AVL_ID(b)))) return k;
    }
    return kend - end * (AVB_MAXSLOPE + 1);
}

/* AVB HOP: mark (on) or clear the cells of a bridge end past the transition row ktr: its slope rows, the ramp row kend
   and the deck rows on to the far ramp row; the far side's slope rows belong to the band there. The span is cleared
   only when the far side is not converted either (its transition row holds no merge / split pair). */
static void avb_mark(AvlPass *p, int axis, int ax, int az, int ktr, int kend, int end, int on) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, k, n, kf = 0, fconv = 0;
#define AVB_ROW(K, A, B) { int x_ = ax + dx * (K), z_ = az + dz * (K); A = avl_at(p, x_, z_);         B = avl_at(p, x_ + (axis ? 0 : 1), z_ + (axis ? 1 : 0)); }
#define AVB_SET(K, ON) { int x_ = ax + dx * (K), z_ = az + dz * (K); avb_hon(x_, z_, ON);         avb_hon(x_ + (axis ? 0 : 1), z_ + (axis ? 1 : 0), ON); }
    if (g_avb_hop <= 0) return;
    for (k = ktr + end; k != kend; k += end) AVB_SET(k, on)       /* slope rows */
    for (n = 1; n <= AVB_MAXSPAN; n++) {                          /* the far ramp row (round 4: was 64 rows) */
        DWORD a, b;
        AVB_ROW(kend + end * n, a, b)
        if (!a || !b) break;
        if (avb_ramp(AVL_ID(a), axis) && avb_ramp(AVL_ID(b), axis)) { kf = kend + end * n; break; }
    }
    if (!kf) return;                                              /* not a span of two bridges: leave it alone */
    if (!on) {                                                    /* is the far side converted? */
        for (n = 1; n <= AVB_MAXSLOPE + 1; n++) {
            DWORD a, b;
            AVB_ROW(kf + end * n, a, b)
            if (!a || !b) break;
            if (avb_is(AVL_ID(a)) && avb_is(AVL_ID(b))) { fconv = 1; break; }
            if (n > 1 && g_avl_uturn && AVL_ID(a) == g_avl_uturn && AVL_ID(b) == g_avl_uturn) { fconv = 1; break; }   /* AVBSHORT */
            if (!avb_slope(AVL_ID(a)) || !avb_slope(AVL_ID(b))) break;
        }
        if (fconv) return;
    }
    for (k = kend; k != kf + end; k += end) AVB_SET(k, on)
    if (on) InterlockedIncrement(&g_avb_n_hon);
#undef AVB_ROW
#undef AVB_SET
}

/* the decision for the band through first-half cell (ax, az): rows k0..k1, end kinds ub / uf (avl_end's *u); nothing
   written. Through a corner the band beyond is decided too (recursively, its corner end assumed): all or nothing. */
static int avl_decide_r(AvlPass *p, int axis, int ax, int az, int *pk0, int *pk1, int *pub, int *puf, int assume,
                        AvlStack *stk) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, k0 = 0, k1 = 0, k, ok;
    while (k0 > -AVL_MAXLEN && avl_row(p, axis, ax, az, k0 - 1)) k0--;
    while (k1 < AVL_MAXLEN && avl_row(p, axis, ax, az, k1 + 1)) k1++;
    stk->s[stk->n].axis = axis; stk->s[stk->n].x = ax + dx * k0; stk->s[stk->n].z = az + dz * k0;
    stk->s[stk->n].n = k1 - k0 + 1;
    stk->n++;
    {   /* both ends always: a refused band must also give back its U-turn / corner cells */
        int okb = avl_end(p, axis, ax, az, k0 - 1, -1, pub, assume, stk);
        int okf = avl_end(p, axis, ax, az, k1 + 1, 1, puf, assume, stk);
        ok = okb && okf;
        if (ok && *pub == 11 && *puf == 11 &&
            avb_trans_k(p, axis, ax, az, k0 - 1, -1) >= avb_trans_k(p, axis, ax, az, k1 + 1, 1)) {   /* AVB: no room */
            ok = 0;
            avl_why(stk, "band along %s at (%d,%d): one row between two bridge ends (no room for merge and split)",
                    axis ? "x" : "z", ax, az);
        }
    }
    for (k = k0; ok && k <= k1; k++) {                             /* every crossing row needs a variant per direction */
        int c;
        for (c = 0; c < 2 && ok; c++) {
            int cx = ax + dx * k + (c && !axis ? 1 : 0), cz = az + dz * k + (c && axis ? 1 : 0);
            DWORD v = avl_at(p, cx, cz);
            int ci = avl_cross_of(AVL_ID(v)), dir = axis ? (c ? 3 : 1) : (c ? 2 : 0);
            if (!avl_is_straight(AVL_ID(v)) &&
                (ci < 0 || !avl_cross_want_f(g_avl_c[ci].base, AVL_ST(v), dir, avl_fam_of(AVL_ID(v))))) {
                ok = 0;
                avl_why(stk, "band along %s at (%d,%d): row %d (%d,%d) holds %u.%d, no one-way variant toward %c",
                        axis ? "x" : "z", ax, az, k, cx, cz, AVL_ID(v), AVL_ST(v), AVL_SIDE[dir]);
            }
        }
    }
    stk->n--;
    *pk0 = k0; *pk1 = k1;
    return ok;
}

/* why (may be NULL, 320 bytes): the refusal reason (task avpaint) */
static int avl_decide(AvlPass *p, int axis, int ax, int az, int *pk0, int *pk1, int *pub, int *puf, int assume,
                      char *why) {
    AvlStack *stk = (AvlStack *)HeapAlloc(GetProcessHeap(), 0, sizeof(AvlStack));
    int ok;
    if (why) why[0] = 0;
    if (!stk) return 0;
    stk->n = 0; stk->why[0] = 0;
    ok = avl_decide_r(p, axis, ax, az, pk0, pk1, pub, puf, assume, stk);
    if (why && !ok) {
        memcpy(why, stk->why[0] ? stk->why : "(no reason recorded)", sizeof(stk->why));
        why[sizeof(stk->why) - 1] = 0;
    }
    HeapFree(GetProcessHeap(), 0, stk);
    return ok;
}

static void avl_band(AvlPass *p, int axis, int ax, int az, AvlW *w, int *nw, int cap, int *rv, int *nrv, int rcap,
                     const char *who);

/* one cell of an accepted band's write list, or (refused) of the revert list */
static void avl_cellw(AvlPass *p, int ok, int cx, int cz, DWORD want, int mapv, AvlW *w, int *nw, int cap, int *rv,
                      int *nrv, int rcap) {                      /* want = id << 8 | state; 0 = piece at the cell's state */
    DWORD v = avl_at(p, cx, cz);
    if (!v) return;
    if (ok) {
        if (*nw < cap) { w[*nw].x = cx; w[*nw].z = cz; w[*nw].want = want; (*nw)++; }
        if (g_avl_map && cx < g_avl_mw && cz < g_avl_mh) g_avl_map[cz * g_avl_mw + cx] = (BYTE)mapv;
    } else {
        if (avl_own(AVL_ID(v)) && *nrv < rcap) { rv[2 * *nrv] = cx; rv[2 * *nrv + 1] = cz; (*nrv)++; }
        if (g_avl_map && cx < g_avl_mw && cz < g_avl_mh) g_avl_map[cz * g_avl_mw + cx] = 0;
    }
}

static void avl_cell(AvlPass *p, int ok, int cx, int cz, WORD piece, int mapv, AvlW *w, int *nw, int cap, int *rv,
                     int *nrv, int rcap) {
    avl_cellw(p, ok, cx, cz, ((DWORD)piece << 8) | AVL_ST(avl_at(p, cx, cz)), mapv, w, nw, cap, rv, nrv, rcap);
}

/* the cells of a corner block (kind 2 / 3 corner, 5 / 6 corner + T) past the row at offset kk of the band through
   (ax, az): written (ok) or given back; the band beyond the corner is queued in next[] (task avdiamond D2: also called
   for a corner + T whose corner side is a junction, from the band beyond the T row) */
static void avl_corner_block(AvlPass *p, int ok, int axis, int ax, int az, int kk, int end, int kind, AvlW *w, int *nw,
                             int cap, int *rv, int *nrv, int rcap, int next[2][3], int *pnnext, int join) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, nnext = *pnnext;
    int x = ax + dx * kk, z = az + dz * kk, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
    int ib = kind == 3 || kind == 6, x2 = x + dx * end, z2 = z + dz * end, bx2 = bx + dx * end, bz2 = bz + dz * end;
    int oaxis, ox, oz, oass, i, cok;
    AvlCT ct;
    /* inner bend, its partner half, the other half, the outer bend */
    int ix = ib ? bx : x, iz = ib ? bz : z, mx = ib ? x : bx, mz = ib ? z : bz;
    int m2x = ib ? bx2 : x2, m2z = ib ? bz2 : z2, ox2 = ib ? x2 : bx2, oz2 = ib ? z2 : bz2;
    cok = avl_corner_at(p, axis, ax, az, kk, end, &oaxis, &ox, &oz, &oass, NULL, &ct);
    if (!cok) ct.n = ct.link_in = ct.link_m2 = 0;
    if (!ct.link_in) avl_cell(p, ok, ix, iz, g_avl_corner, 0xff, w, nw, cap, rv, nrv, rcap);
    avl_cell(p, ok, mx, mz, g_avl_straight, 1 + ((AVL_ST(avl_at(p, mx, mz)) + 3) & 3), w, nw, cap, rv, nrv, rcap);
    if (!ct.link_m2)
        avl_cell(p, ok, m2x, m2z, g_avl_straight, 1 + ((AVL_ST(avl_at(p, m2x, m2z)) + 3) & 3), w, nw, cap, rv, nrv, rcap);
    if (avl_is_bend(AVL_ID(avl_at(p, ox2, oz2)), g_avl_uturn))  /* a declared avlj outer cell is not ours */
        avl_cell(p, ok, ox2, oz2, g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
    for (i = 0; i < ct.n; i++)                             /* task avpaint: corner + T cells */
        avl_cellw(p, ok, ct.x[i], ct.z[i], ct.want[i], ct.mapv[i], w, nw, cap, rv, nrv, rcap);
    if (join && ok && ct.link_in && g_avl_map && ix < g_avl_mw && iz < g_avl_mh) {
        /* task avdiamond D2: the linked inner bend next to the junction row answers avl_dir with the join cell's
           travel, so AVX's arm toward it (over its noses) reads one-way, as its letters are */
        DWORD jv = avl_at(p, ix - dx * end, iz - dz * end);
        if (jv) g_avl_map[iz * g_avl_mw + ix] = (BYTE)(1 + ((AVL_ST(jv) + 3) & 3));
    }
    if (cok && !ct.join && !p->seen[oz * p->W + ox] && nnext < 2) {   /* (a junction on the other side: no band) */
        next[nnext][0] = oaxis; next[nnext][1] = ox; next[nnext][2] = oz; nnext++;
    }
    *pnnext = nnext;
}

/* one band from the seed (ax, az): walk, decide, collect writes (accepted) or reverts (refused); through a corner the
   band beyond is processed in the same run (it may lie outside the pass box) */
static void avl_band(AvlPass *p, int axis, int ax, int az, AvlW *w, int *nw, int cap, int *rv, int *nrv, int rcap,
                     const char *who) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, k0, k1, k, ub = 0, uf = 0, ok, e, kbt, kft;
    int next[2][3], nnext = 0;
    char why[320];
    ok = avl_decide(p, axis, ax, az, &k0, &k1, &ub, &uf, 0, why);
    for (k = k0; k <= k1; k++) {                                  /* mark both cells of every row: one walk per band */
        int x = ax + dx * k, z = az + dz * k;
        p->seen[z * p->W + x] = 1;
        p->seen[(z + (axis ? 1 : 0)) * p->W + x + (axis ? 0 : 1)] = 1;
    }
    {   /* AVB: the transition rows of bridge ends (slope rows past them stay stock two-way) */
        kbt = ub == 11 ? avb_trans_k(p, axis, ax, az, k0 - 1, -1) : k0 - 1;
        kft = uf == 11 ? avb_trans_k(p, axis, ax, az, k1 + 1, 1) : k1 + 1;
    }
    for (k = k0; k <= k1; k++) {                                  /* the rows */
        int x = ax + dx * k, z = az + dz * k, c;
        for (c = 0; c < 2; c++) {
            int cx = x + (c && !axis ? 1 : 0), cz = z + (c && axis ? 1 : 0), dir = axis ? (c ? 3 : 1) : (c ? 2 : 0);
            DWORD v = avl_at(p, cx, cz);
            WORD id = AVL_ID(v), piece;
            if (!v) continue;
            piece = avl_is_straight(id) ? g_avl_straight :
                    ok ? avl_cross_want_f(g_avl_c[avl_cross_of(id)].base, AVL_ST(v), dir, avl_fam_of(id)) : 0;
            if (((uf == 11 && k > kft) || (ub == 11 && k < kbt)) && avb_road_slope(id)) {
                /* AVB: a plain road slope row of a bridge approach (31 / 32) stays (or goes back to) stock two-way,
                   AVB HOP marks it (below). An AVENUE slope row there (11201 / 11202) is converted like any band
                   row: kept stock, its pair was where westbound trips stepped across (16 of 109 bridge trips). */
                avl_cell(p, 0, cx, cz, 0, 0, w, nw, cap, rv, nrv, rcap);
                continue;
            }
            if (avl_is_straight(id) && ((k == kft && uf == 11) || (k == kbt && ub == 11))) {   /* roadmenu round 3: AVB */
                int toward = (k == kft && uf == 11) ? (axis ? 1 : 2) : (axis ? 3 : 0);       /* travel into that end */
                piece = dir == toward ? g_avl_bmerge : g_avl_bsplit;
                if (ok) InterlockedIncrement(&g_avl_n_bridge);
            }
            avl_cell(p, ok, cx, cz, piece, 1 + dir, w, nw, cap, rv, nrv, rcap);
        }
    }
    for (e = 0; e < 2; e++) {                                     /* the ends that are ours: U-turn pair, corner block */
        int end = e ? 1 : -1, kind = e ? uf : ub, kk = e ? k1 + 1 : k0 - 1;
        int x = ax + dx * kk, z = az + dz * kk, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
        if (kind == 1) {
            avl_cell(p, ok, x, z, g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
            avl_cell(p, ok, bx, bz, g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
        } else if (kind == 11) {                                   /* roadmenu round 3: AVB HOP marks */
            avb_mark(p, axis, ax, az, e ? kft : kbt, kk, end, ok);
        } else if (kind == 12) {                                   /* stream bvdeck: OWB, no slope rows of its own */
            avb_mark(p, axis, ax, az, kk - end, kk, end, ok);
        } else if (kind == 2 || kind == 3 || kind == 5 || kind == 6) {
            avl_corner_block(p, ok, axis, ax, az, kk, end, kind, w, nw, cap, rv, nrv, rcap, next, &nnext, 0);
        } else if (kind == 7) {                                    /* task avpaint: a corner + T's T row: the corner band */
            int sx, sz, se, jn;                                    /* writes the block, in this run */
            if (avl_ct_side(p, axis, ax, az, kk, end, &sx, &sz, &se, &jn)) {
                if (jn) {                                          /* task avdiamond D2: this band writes the block */
                    int oa, ox, oz, os, cb = avl_corner_at(p, 1 - axis, sx, sz, se, se, &oa, &ox, &oz, &os, NULL, NULL);
                    if (cb) avl_corner_block(p, ok, 1 - axis, sx, sz, se, se, 4 + cb, w, nw, cap, rv, nrv, rcap, next, &nnext, 1);
                } else if (!p->seen[sz * p->W + sx] && nnext < 2) {
                    next[nnext][0] = 1 - axis; next[nnext][1] = sx; next[nnext][2] = sz; nnext++;
                }
            }
        } else if (kind == 8) {                                    /* task avdiamond D3: a tight corner */
            int oa, ox, oz, os;
            AvlTQ tq;
            if (avl_tight_at(p, axis, ax, az, kk, end, &oa, &ox, &oz, &os, &tq)) {
                avl_cell(p, ok, tq.px, tq.pz, g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
                avl_cell(p, ok, tq.q2x, tq.q2z, g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
                avl_cellw(p, ok, tq.qx, tq.qz, tq.want, 0xff, w, nw, cap, rv, nrv, rcap);
                if (!p->seen[oz * p->W + ox] && nnext < 2) { next[nnext][0] = oa; next[nnext][1] = ox; next[nnext][2] = oz; nnext++; }
            }
        } else if (kind == 9) {                                    /* task avends A1: the U-turn past the join rows; its */
            int x2, z2, bx2, bz2;                                  /* cells answer avl_dir with their halves' travel */
            if (avu_uturn_past(p, axis, end > 0, x, z, bx, bz, &x2, &z2, &bx2, &bz2)) {   /* (AVX's arm toward them) */
                avl_cell(p, ok, x2, z2, g_avl_uturn, 1 + (axis ? 1 : 0), w, nw, cap, rv, nrv, rcap);
                avl_cell(p, ok, bx2, bz2, g_avl_uturn, 1 + (axis ? 3 : 2), w, nw, cap, rv, nrv, rcap);
            }
        } else if (kind == 10) {                                   /* task avends A2: a U-turn pair with a road arm */
            int tx, tz, ux, uz;
            DWORD tw;
            if (avu_road_uturn(p, axis, end > 0, x, z, bx, bz, &tx, &tz, &tw, &ux, &uz)) {
                int mi = avl_m_on() ? avl_m_find((WORD)(tw >> 8)) : -1;          /* task avsweep: AVMERGE */
                avl_cell(p, ok, ux, uz, mi >= 0 ? g_avl_m[mi].utwin : g_avl_uturn, 0xff, w, nw, cap, rv, nrv, rcap);
                avl_cellw(p, ok, tx, tz, mi >= 0 ? ((DWORD)g_avl_m[mi].twin << 8) | (tw & 0xff) : tw, 0xff, w, nw, cap,
                          rv, nrv, rcap);
                if (mi >= 0 && ok) InterlockedIncrement(&g_avl_n_merge);
            }
        } else if (kind == 4) {                                    /* task avx32: the ground row of a highway transition */
            int c;
            for (c = 0; c < 2; c++) {
                int cx = c ? bx : x, cz = c ? bz : z;
                DWORD v = avl_at(p, cx, cz);
                WORD id = AVL_ID(v), ex = id == g_hwave_s[0] || id == g_hwave_p[2];
                WORD want = ok ? g_hwave_s[ex ? 0 : 1] : g_hwave_p[ex ? 2 : 3];
                if (v && *nw < cap) { w[*nw].x = cx; w[*nw].z = cz; w[*nw].want = ((DWORD)want << 8) | AVL_ST(v); (*nw)++; }
            }
        }
    }
    for (e = 0; e < 2; e++) {                                     /* stream bvdeck: OWB marks on the ramp pairs */
        int end = e ? 1 : -1, kind = e ? uf : ub, kk = e ? k1 + 1 : k0 - 1;
        int x = ax + dx * kk, z = az + dz * kk, bx = x + (axis ? 0 : 1), bz = z + (axis ? 1 : 0);
        DWORD a = avl_at(p, x, z), b = avl_at(p, bx, bz);
        (void)end;
        if (a && b && avb_ramp(AVL_ID(a), axis) && avb_ramp(AVL_ID(b), axis)) {
            owb_set(x, z, ok && kind == 12);
            owb_set(bx, bz, ok && kind == 12);
        }
    }
    if (ok) InterlockedIncrement(&g_avl_n_bands); else InterlockedIncrement(&g_avl_n_refused);
    if (ok && k1 - k0 + 1 >= 1) {
        static volatile LONG nlog;
        static const char *KIND[13] = { "join or edge", "U-turn", "corner", "corner", "highway ground row", "corner + T",
                                       "corner + T", "T row of a corner + T", "tight corner", "join + U-turn",
                                       "U-turn with a road", "bridge", "bridge, one-way deck" };
        if (InterlockedIncrement(&nlog) <= 200 || strcmp(who, "load"))
            logf("avl: %s: band along %s from (%d,%d) rows %d..%d -> one-way (ends: %s / %s)", who, axis ? "x" : "z",
                 ax, az, k0, k1, KIND[ub > 12 ? 0 : ub], KIND[uf > 12 ? 0 : uf]);
    }
    if (!ok) {                                                    /* task avpaint: the refusal reason */
        static volatile LONG nlogr;
        if (InterlockedIncrement(&nlogr) <= 200 || strcmp(who, "load"))
            logf("avl: %s: band along %s from (%d,%d) rows %d..%d stays two-way: %s", who, axis ? "x" : "z", ax, az, k0,
                 k1, why);
    }
    for (e = 0; e < nnext; e++)                                   /* the band beyond each corner, same run */
        if (!p->seen[next[e][2] * p->W + next[e][1]])
            avl_band(p, next[e][0], next[e][1], next[e][2], w, nw, cap, rv, nrv, rcap, who);
}

/* AVENUE_LANES.md 5: would the avenue band through (x, z) (any cell of it, either half, stock or ours), running away from
   the caller toward world side `away` (0 N 1 E 2 S 3 W), convert if the end on the caller's side counted as a declared
   join? Evaluated on the current road grid with the pass rules; nothing written, no cache. 0 when AVL is off, when
   (x, z) is not a band cell, or when `away` does not run along the band. The same answer whatever stands at the
   caller's end. */
static int avl_band_ok(int x, int z, int away) {
    AvlPass P;
    BYTE *mgr = (BYTE *)g_rb_mgr;
    int k0, k1, ub = 0, uf = 0, ok = 0, t;
    static const int TRY[4][3] = { { 0, 0, 0 }, { 0, -1, 0 }, { 1, 0, 0 }, { 1, 0, -1 } };   /* axis, dx, dz */
    if (!g_avl_on || !mgr || away < 0 || away > 3) return 0;
    P.mgr = mgr; P.lay = *(void **)(mgr + 0x3c);
    P.W = (*(int *)(mgr + 0x5c) >> 8) + 1; P.H = (*(int *)(mgr + 0x60) >> 8) + 1;
    P.c = NULL; P.rd = NULL; P.seen = NULL;
    if (!avl_at(&P, x, z)) return 0;
    for (t = 0; t < 4; t++) {                                      /* the cell as either half of either axis */
        int axis = TRY[t][0], ax = x + TRY[t][1], az = z + TRY[t][2];
        if (!avl_row(&P, axis, ax, az, 0)) continue;
        /* along z the forward step is S (2), along x it is E (1); away from the caller = toward that end */
        if (axis == 0 && away != 0 && away != 2) return 0;
        if (axis == 1 && away != 1 && away != 3) return 0;
        ok = avl_decide(&P, axis, ax, az, &k0, &k1, &ub, &uf, (away == (axis ? 1 : 2)) ? -1 : 1, NULL);
        break;
    }
    return ok;
}

/* AVENUE_LANES.md 5, for the stream that declares corner outer pieces (avjunc): would the corner group through the
   OUTER cell (x, z) of a stock corner block convert if that cell held a fitting avlj piece? Evaluated on the current
   grid with the pass rules, whatever stands on (x, z) now (stock T 39 / X 43, or the declared piece); nothing written,
   no cache. 0 when AVL is off or (x, z) is not the outer cell of a corner block next to a band. */
static int avl_corner_ok(int x, int z) {
    AvlPass P;
    BYTE *mgr = (BYTE *)g_rb_mgr;
    int dx, dz, axis, ok = 0;
    if (!g_avl_on || !g_avl_corner || !mgr) return 0;
    P.mgr = mgr; P.lay = *(void **)(mgr + 0x3c);
    P.W = (*(int *)(mgr + 0x5c) >> 8) + 1; P.H = (*(int *)(mgr + 0x60) >> 8) + 1;
    P.c = NULL; P.rd = NULL; P.seen = NULL;
    g_avl_oas_x = x; g_avl_oas_z = z;
    for (axis = 0; axis < 2 && !ok; axis++)                        /* a band row 2 or 3 cells away along its axis */
        for (dz = -3; dz <= 3 && !ok; dz++)
            for (dx = -3; dx <= 3 && !ok; dx++) {
                int k0, k1, ub = 0, uf = 0, r;
                if (!avl_row(&P, axis, x + dx, z + dz, 0)) continue;
                g_avl_oas_hit = 0;
                r = avl_decide(&P, axis, x + dx, z + dz, &k0, &k1, &ub, &uf, 0, NULL);
                if (g_avl_oas_hit) ok = r;
            }
    g_avl_oas_x = g_avl_oas_z = -1;
    return ok;
}

/* post-AVL phase (AVENUE_LANES.md 5), fixed slots:
     AVL_POST_DAV  avdiag's diagonal put-back: runs after every avl_run of the pass; may ask for a re-run
     AVL_POST_BV   bvlanes (if it needs one): same
     AVL_POST_AVX  avjunc's avx_post: runs ONCE, after the last avl_run, on avl's final band map; returns 0
   A hook asking for a re-run returns 1 with rbox = x0 z0 x1 z1: avl_run then re-decides the union of the asked boxes
   and the re-run hooks run again, at most AVL_ROUNDS times per pass (program rule: all-or-nothing per connected group).
   A sibling sets its slot once with avl_post_set(slot, fn), e.g. from its table-line handler. */
typedef int (*AvlPostFn)(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who, int *rbox);
enum { AVL_POST_DAV, AVL_POST_BV, AVL_POST_AVX, AVL_NPOST };
#define AVL_ROUNDS 4
static AvlPostFn g_avl_post[AVL_NPOST];

static int avl_post_set(int slot, AvlPostFn f) {
    if (slot < 0 || slot >= AVL_NPOST) return 0;
    g_avl_post[slot] = f;
    return 1;
}

static void avl_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who);
static void avp_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who);   /* task avpaint (sc3netmod_avp.c) */
static void avp_stats(void);

/* what rb_pass / rb_load_pass call: avl_run, then the post hooks, re-runs as they ask */
static void avl_pass(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    int round, k, want, rb[4], u[4] = { 0, 0, 0, 0 };
    int ab[4];                                                     /* stream bridgeends2: ABT's box, + every re-run box */
    ab[0] = x0; ab[1] = z0; ab[2] = x1; ab[3] = z1;
    PT_DO(PT_AVL_RUN, avl_run(mgr, x0, z0, x1, z1, who));                 /* task avslow: PT_DO timings */
    for (round = 0; round <= AVL_ROUNDS; round++) {
        want = 0;
        for (k = 0; k < AVL_POST_AVX; k++) {                       /* the re-run hooks */
            if (!g_avl_post[k]) continue;
            rb[0] = rb[1] = 0x7fffffff; rb[2] = rb[3] = -1;
            int got;
            PT_DO(k == AVL_POST_DAV ? PT_AVL_PDAV : PT_AVL_PBV, got = g_avl_post[k](mgr, x0, z0, x1, z1, who, rb));
            if (got && rb[2] >= rb[0] && rb[3] >= rb[1]) {
                if (!want) { u[0] = rb[0]; u[1] = rb[1]; u[2] = rb[2]; u[3] = rb[3]; }
                else { u[0] = min(u[0], rb[0]); u[1] = min(u[1], rb[1]); u[2] = max(u[2], rb[2]); u[3] = max(u[3], rb[3]); }
                want = 1;
            }
        }
        if (!want) break;
        if (round == AVL_ROUNDS) { logf("### avl: %s: post hooks still asking after %d re-runs - stopped", who, AVL_ROUNDS); break; }
        g_pt_reruns++;
        if (g_pt_on && g_pt_reruns <= 8) logf("ptime: avl re-run %d over (%d,%d)-(%d,%d)", g_pt_reruns, u[0], u[1], u[2], u[3]);
        PT_DO(PT_AVL_RERUN, avl_run(mgr, u[0], u[1], u[2], u[3], who));
        ab[0] = min(ab[0], u[0]); ab[1] = min(ab[1], u[1]); ab[2] = max(ab[2], u[2]); ab[3] = max(ab[3], u[3]);
    }
    if (g_avl_post[AVL_POST_AVX]) {                                /* last, on the final band map */
        rb[0] = rb[1] = 0x7fffffff; rb[2] = rb[3] = -1;
        PT_DO(PT_AVL_PAVX, g_avl_post[AVL_POST_AVX](mgr, x0, z0, x1, z1, who, rb));
    }
    /* stream bridgeends2: ABT plans over the re-run boxes too. A BV run its window growth converted outside the edit box
       (bv_post_avl asks AVL to re-decide there) left its slope cells stock until the next load: measured 2026-12-10,
       lab boulevard row 65, slope column 72 stayed 32 after an edit 30 rows away converted its ends */
    abt_plan(mgr, ab[0], ab[1], ab[2], ab[3], who);                /* stream bridgelanes: ABT keeps its cells from AVP's give-back */
    PT_DO(PT_AVP, avp_run(mgr, x0, z0, x1, z1, who));                            /* task avpaint: last, on AVL's final band map */
    abt_write(mgr, who);                                           /* stream bridgelanes: ABT twins on the bridge approaches */
}

static void avl_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    AvlPass P;
    AvlW *w;
    int *rv, nw = 0, nrv = 0, cap, rcap, x, z, k, n = 0, load = !strcmp(who, "load");
    if (!g_avl_on) return;
    g_avl_inload = load;                                           /* roadmenu round 3: AVB load rule */
    P.mgr = mgr; P.lay = *(void **)(mgr + 0x3c);
    P.W = (*(int *)(mgr + 0x5c) >> 8) + 1; P.H = (*(int *)(mgr + 0x60) >> 8) + 1;
    if (P.W < 4 || P.H < 4 || P.W > 4096 || P.H > 4096) return;
    if (!g_avl_map || g_avl_mw != P.W || g_avl_mh != P.H) {
        if (g_avl_map) VirtualFree(g_avl_map, 0, MEM_RELEASE);
        g_avl_map = (BYTE *)VirtualAlloc(NULL, (SIZE_T)P.W * P.H, MEM_COMMIT, PAGE_READWRITE);
        g_avl_mw = P.W; g_avl_mh = P.H;
    }
    /* task avends F (2026-11-09): only the load pass over the whole map starts from an empty band map. A post-hook
       re-run over a small box (avl_pass: BV / DAV asked for one) used to clear it too, so AVX's post pass then read
       every band outside that box as two-way and demoted its boxes (owner's Big One, first load with the knot's BV
       cells written: 39 boxes with a two-way arm, 3 after a reload). The re-run re-walks every band through its box
       and writes / clears those bands' cells itself. Off: SC3NETMOD_AVLKEEPMAP=0 (clear on every load run, as before) */
    if (load && g_avl_map) {
        static int keep = -1;
        if (keep < 0) {
            keep = !env_off("SC3NETMOD_AVLKEEPMAP");
            logf("avl: band map kept across load re-runs (avends F) %s", keep ? "on" : "off (SC3NETMOD_AVLKEEPMAP=0)");
        }
        if (!keep || (x0 <= 0 && z0 <= 0 && x1 >= P.W - 1 && z1 >= P.H - 1)) ZeroMemory(g_avl_map, (SIZE_T)P.W * P.H);
    }
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > P.W - 1) x1 = P.W - 1;
    if (z1 > P.H - 1) z1 = P.H - 1;
    x0 -= 2; z0 -= 2; x1 += 2; z1 += 2;                            /* a pair's other half and the end rows */
    cap = load ? 1 << 20 : 1 << 16; rcap = load ? 1 << 18 : 1 << 14;
    P.c = (DWORD *)VirtualAlloc(NULL, (SIZE_T)P.W * P.H * 6 + (SIZE_T)cap * sizeof(AvlW) + (SIZE_T)rcap * 8,
                                MEM_COMMIT, PAGE_READWRITE);
    if (!P.c) return;
    P.rd = (BYTE *)(P.c + P.W * P.H);
    P.seen = P.rd + P.W * P.H;
    w = (AvlW *)(P.seen + P.W * P.H);
    rv = (int *)(w + cap);
    for (z = z0 < 0 ? 0 : z0; z <= z1 && z < P.H; z++)
        for (x = x0 < 0 ? 0 : x0; x <= x1 && x < P.W; x++) {
            DWORD v = avl_at(&P, x, z);
            WORD id = AVL_ID(v);
            int st = AVL_ST(v), ci;
            if (!v || P.seen[z * P.W + x]) continue;
            if (avl_is_straight(id)) {                            /* seed on the first half (state 1 along z, 2 along x) */
                if (st == 1 && avl_row(&P, 0, x, z, 0)) avl_band(&P, 0, x, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (st == 2 && avl_row(&P, 1, x, z, 0)) avl_band(&P, 1, x, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (st == 3 && avl_row(&P, 0, x - 1, z, 0) && !P.seen[z * P.W + x - 1])
                    avl_band(&P, 0, x - 1, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (st == 0 && avl_row(&P, 1, x, z - 1, 0) && !P.seen[(z - 1) * P.W + x])
                    avl_band(&P, 1, x, z - 1, w, &nw, cap, rv, &nrv, rcap, who);
            } else if ((ci = avl_cross_of(id)) >= 0) {             /* a crossing row: try it as either half of either axis */
                if (avl_row(&P, 0, x, z, 0)) avl_band(&P, 0, x, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (avl_row(&P, 0, x - 1, z, 0)) avl_band(&P, 0, x - 1, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (avl_row(&P, 1, x, z, 0)) avl_band(&P, 1, x, z, w, &nw, cap, rv, &nrv, rcap, who);
                else if (avl_row(&P, 1, x, z - 1, 0)) avl_band(&P, 1, x, z - 1, w, &nw, cap, rv, &nrv, rcap, who);
            }
        }
    /* our pieces in the box that no accepted band claims: back to stock */
    for (z = z0 < 0 ? 0 : z0; z <= z1 && z < P.H; z++)
        for (x = x0 < 0 ? 0 : x0; x <= x1 && x < P.W; x++) {
            DWORD v = avl_at(&P, x, z);
            if (v && avl_own(AVL_ID(v)) && !avl_claimed(x, z) && nrv < rcap) { rv[2 * nrv] = x; rv[2 * nrv + 1] = z; nrv++; }
        }
    for (k = 0; k < nrv; k++) {                                   /* back to the base at the same state: what stock had */
        DWORD v = avl_at(&P, rv[2 * k], rv[2 * k + 1]);           /* (a rect retile keeps a Protected base, e.g. 69) */
        int pos[3];
        if (!v || !avl_own(AVL_ID(v))) continue;
        pos[0] = rv[2 * k] << 8; pos[1] = rv[2 * k + 1] << 8; pos[2] = 0;
        {   /* task avdiamond D4: a family variant goes back to the family piece (hwt's twin), not to the base */
            WORD f = avl_fam_of(AVL_ID(v)), back = f && f != AVL_ID(v) ? f : g_base[AVL_ID(v)];
            ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, P.lay, pos, ((DWORD)back << 8) | AVL_ST(v), -1, 8, 0);
        }
    }
    if (nrv) ZeroMemory(P.rd, (SIZE_T)P.W * P.H);                 /* a retile may have changed neighbours: read again */
    for (k = 0; k < nw; k++) {
        DWORD cur = avl_at(&P, w[k].x, w[k].z);
        int pos[3];
        if (((DWORD)AVL_ID(cur) << 8 | AVL_ST(cur)) == w[k].want && !(cur & HWLT_LIT)) continue;
        pos[0] = w[k].x << 8; pos[1] = w[k].z << 8; pos[2] = 0;
        ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, P.lay, pos, hwlt_want(w[k].want), -1, 8, 0);   /* task hwlight */
        n++;
    }
    if (n || nrv || load)
        logf("avl: %s pass over (%d,%d)-(%d,%d): %d cell(s) written, %d reverted%s", who, x0, z0, x1, z1, n, nrv,
             nw >= cap ? " (WRITE LIST FULL)" : "");
    VirtualFree(P.c, 0, MEM_RELEASE);
    InterlockedExchangeAdd(&g_avl_n_cells, n);
    InterlockedExchangeAdd(&g_avl_n_rev, nrv);
}

static void avl_stats(void) {
    static LONG last;
    avp_stats();                                                   /* task avpaint */
    LONG n = g_avl_n_bands + g_avl_n_refused + g_avl_n_cells + g_avl_n_rev;
    if (!g_avl_on || n == last) return;
    last = n;
    logf("stats: avl bands converted=%ld, refused=%ld, cells written=%ld, reverted=%ld", g_avl_n_bands, g_avl_n_refused,
         g_avl_n_cells, g_avl_n_rev);
    if (g_avl_n_merge)                                             /* task avsweep: AVMERGE */
        logf("stats: avl merge looks written=%ld", g_avl_n_merge);
    if (g_avl_n_bridge)                                            /* roadmenu round 3: AVB */
        logf("stats: avl bridge-end cells written=%ld (merge / split), bridge spans marked for HOP=%ld (%s)",
             g_avl_n_bridge, g_avb_n_hon, g_avb_hop > 0 ? "on" : "off");
    if (g_avbs_n)                                                  /* stream bridgeends2: AVBSHORT */
        logf("stats: avl short bridge ends accepted (slopes up to the U-turn, no transition row)=%ld", g_avbs_n);
}
