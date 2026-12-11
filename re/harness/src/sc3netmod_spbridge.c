/* sc3netmod_spbridge.c - the SPB block of sc3netmod.dll (stream spbridge, round 2026-12-06 part 3): parallel road
 * bridges drawn as ONE deck. #included by sc3netmod.c after the AVL / AVP blocks; runs on RBT's retile-pass and
 * city-load hooks (rb_pass / rb_load_pass call spb_run after avl_pass). Rule, evidence and the art method:
 * re/analysis/BRIDGE_TYPES.md 5; art tool re/tools/netmod/spbridge_art.py; package
 * re/tools/netmod/examples/bridge_onepiece.
 *
 * Owner 2026-12-07: "special bridges reusing and adapting game art, first one = avenue bridge in one piece". An avenue
 * or boulevard dragged across water (or with Force bridge) builds one stock road bridge per row (FUN_1000122a once per
 * row, the same Bridges record for the same length, so the same piece in every row at every step along the span).
 * Each row keeps railings, tower legs, arch trusses and cables on both sides.
 *
 * Table lines (netpack manifest key `onepiece_lines`): `spb <variant> <base> <mask> <axis>`: a ROAD variant of the road
 * bridge piece <base> whose side A (mask 1), B (2) or both (3) is open; axis x = a deck along x (side A = the edge
 * v = 0 of slot 0, world -z at state 0), z = along z (side A = the edge u = 0, world +x at state 0). State 2 swaps A
 * and B (the piece turned half a circle: frame = zoom * 4 + ((state + view) & 3), NET_ART.md 1).
 *
 * The rule, per road bridge RUN: the maximal line of road bridge pieces along one axis (stock ids of the 8 ROAD
 * Bridges records, or a variant of one through g_base), ending on a ramp at both ends (16067 / 18051 / 18052 along x,
 * 16070 / 18050 / 18053 along z: the records' A / E lists). A run's TWIN on one side is the run in the next row across
 * with the same two ends and, at every step, the same base piece at the same state. Every deck cell of a run then gets
 * the variant open on each side that has a twin (both sides: the middle row of a boulevard), or its base when no side
 * has one (a twin demolished, a row rebuilt shorter). Pieces without a variant (the ramps, the arch approach decks
 * 18069 / 18070: a low curb only) stay as they are.
 * Write = the game's piece writer FUN_10008919 per cell with the cell's own altitude (occupant vt+0xc0; -1 would read
 * the terrain, which under a forced land bridge is 2 units above the deck, sc3netmod_forcebridge.c). Free (nothing is
 * built). Save: every variant saves as its base (g_base, SAVEBASE), so a game without the mod loads the stock bridges.
 * Off: SC3NETMOD_SPB=0 (the passes then put every SPB variant back to its base).
 *
 * LOOKS (stream bridgemat, round 2026-12-06 part 4): a line's <base> field may name a ROAD VARIANT of the stock piece
 * instead of the stock piece itself (a material package's piece, e.g. 31200 = 18051 in another colour), the "look" the
 * cell holds: `spb <variant> <look> <mask> <axis>` with g_base[variant] == the look's stock piece. The table is keyed
 * by look (g_spb_var[look]), every structural test (axis, ramp ends) uses the look's stock piece (spb_root), and twins
 * compare looks, so a grey long suspension bridge pairs only with a grey one and gets the grey one-piece forms. A
 * variant with no line of its own (another package's piece, a material ramp) still counts as its stock piece for the
 * run walk and is never written. Stock lines behave exactly as before.
 *
 * RAIL (stream hwrail1, round 2026-12-06 part 4, re/analysis/BRIDGE_TYPES.md 6): the same rule for rail bridges. A line
 * whose variant is a RAIL variant (package bridge_onepiece_rail) names a rail bridge piece: abutments 59 (x) / 60 (z),
 * decks 16002 / 16003, piers 90 / 91 (RAIL_GRND_Bridges.txt: one record per axis, A 59.2 / B 16002 / C 90 16002 / D
 * 16002 / E 59.0 along x, 60.2 / 16003 / 16003 91 / 16003 / 60.0 along z). The run walk reads the RAIL occupants
 * (manager vt+0x14c with netType 2, as rb_read does with 1), and runs on the rail retile pass (FUN_1001547b with net 2,
 * rb_pass) and once after a load. Rail twins need the same piece and state at every step, as road. Off for rail only:
 * SC3NETMOD_SPB_RAIL=0 (SC3NETMOD_SPB=0 turns off both).
 * Highways get nothing: the stock highway bridge (FUN_10002693) already builds both carriageways as one structure (one
 * deck, the median shared, one pier per pier cell pair), and the stock highway tool refuses a highway directly beside
 * another (measured in game, BRIDGE_TYPES.md 6), so no two highway bridges ever touch.
 */

#define SPB_MAXRUN 1100                                     /* longest run walked (a 1024 map side + its ramps) */
#define SPB_NMASK 8                                         /* stream bvdeck: masks 4..8 = the one-way forms (OWB) */

static WORD g_spb_var[65536][SPB_NMASK];                    /* base -> variant per mask 1..8 */
static BYTE g_spb_owm[65536];                               /* stream bvdeck: one-way form -> its mask 4..8, else 0 */
static int g_spb_n_ow;
static BYTE g_spb_axis[65536];                              /* base -> 1 along x, 2 along z (from the lines) */
static WORD g_spb_base[65536];                              /* our variant -> the look it is a form of */
static BYTE g_spb_look[65536];                              /* 1 = this id (stock or variant) has one-piece forms */
static int g_spb_on = -1;                                    /* g_spb_n: declared in sc3netmod_rbt.c */
static int g_spb_rail_on = -1;                               /* stream hwrail1: SC3NETMOD_SPB_RAIL */
static volatile LONG g_spb_n_cells, g_spb_n_rev, g_spb_n_runs, g_spb_n_pairs;
/* stream underbridge2 (round 2026-12-09): a crossing under a deck (bridge_underpass 0.4.0, written by sc3netmod
   FORCEBRIDGE UNDER) counts as the deck look it was drawn from: the run walk, the axis test and the twin test read it as
   that look, its form mask follows the deck state it stands for, and its own one-piece forms (`spb` lines of the
   crossing look) are written like any look's. Filled by fbx_build (sc3netmod_forcebridge.c); empty = as before. */
static WORD g_spb_xdeck[65536];                             /* crossing look -> its deck look */
static BYTE g_spb_xst[65536];                               /* crossing look -> its deck state + 1 (0 = the cell's own) */
static WORD spb_deckof(WORD look) { return g_spb_xdeck[look] ? g_spb_xdeck[look] : look; }

/* the stock piece of a look: a stock id itself, a variant its base (0 = unknown variant) */
static WORD spb_root(WORD id) {
    if (g_base[id]) return g_base[id];
    return id < 20000 ? id : 0;
}

static void spb_line(const char *path, const char *line) {
    unsigned long v, b, m;
    char ax[4];
    if (sscanf(line + 4, "%lu %lu %lu %3s", &v, &b, &m, ax) != 4 || !v || v > 0xffff || !b || b > 0xffff || m < 1 || m > SPB_NMASK ||
        !spb_root((WORD)b) || g_base[v] != spb_root((WORD)b) || (ax[0] != 'x' && ax[0] != 'z')) {
        logf("### spb: %s: bad line (variant of the look's stock piece, mask 1..8, axis x|z): '%s'", path, line);
        return;
    }
    g_spb_var[b][m - 1] = (WORD)v;
    g_spb_axis[b] = ax[0] == 'x' ? 1 : 2;
    g_spb_base[v] = (WORD)b;
    g_spb_look[b] = 1;
    if (m >= 4) { g_spb_owm[v] = (BYTE)m; g_spb_n_ow++; }        /* stream bvdeck: a one-way form */
    g_spb_n++;
}

static int spb_on(void) {
    if (g_spb_on < 0) {
        g_spb_on = !env_off("SC3NETMOD_SPB");
        logf("spb: one-piece parallel road bridges %s, %d variant(s) in the tables", g_spb_on ? "on" : "off (SC3NETMOD_SPB=0)",
             g_spb_n);
    }
    return g_spb_on;
}
static int spb_rail_on(void) {                               /* stream hwrail1 */
    if (g_spb_rail_on < 0) {
        g_spb_rail_on = spb_on() && !env_off("SC3NETMOD_SPB_RAIL");
        logf("spb: one-piece parallel rail bridges %s", g_spb_rail_on ? "on" : "off (SC3NETMOD_SPB=0 or SC3NETMOD_SPB_RAIL=0)");
    }
    return g_spb_rail_on;
}

/* the stock road bridge pieces (ROAD_GRND_Bridges.txt, the 8 records, netcat tables): 1 along x, 2 along z, 0 none */
static int spb_stock_axis(WORD b) {
    switch (b) {
    case 16067: case 18051: case 18052: case 88: case 87: case 11268: case 11269: case 83: case 82: case 81:
    case 18069: case 18067: case 18065: case 18063: case 18061: case 18059: case 18057:
    case 11266: case 11300: case 11301: case 11302: case 11303: case 11304:
        return 1;
    case 16070: case 18050: case 18053: case 11271: case 11265: case 11270: case 11272: case 11275: case 11274: case 11273:
    case 18070: case 18058: case 18060: case 18062: case 18064: case 18066: case 18068:
    case 16048: case 16049: case 16050: case 16051: case 16052: case 16053:
        return 2;
    }
    return 0;
}
/* stream hwrail1: the stock rail bridge pieces (RAIL_GRND_Bridges.txt, netcat tables): 1 along x, 2 along z, 0 none */
static int spb_rail_axis(WORD b) {
    switch (b) {
    case 59: case 16002: case 90: return 1;
    case 60: case 16003: case 91: return 2;
    }
    return 0;
}
static int spb_axis_n(int net, WORD b) { return net == 2 ? spb_rail_axis(b) : spb_stock_axis(b); }
static WORD spb_base_of(WORD id) {                          /* -> the look: our form -> its look; a look -> itself; */
    if (g_spb_base[id]) return g_spb_base[id];              /* another package's variant -> its stock piece */
    if (g_spb_look[id]) return id;
    return spb_root(id);
}
static int spb_ramp(WORD b, int axis) {
    return axis == 1 ? (b == 16067 || b == 18051 || b == 18052) : (b == 16070 || b == 18050 || b == 18053);
}
static int spb_ramp_n(int net, WORD b, int axis) {          /* stream hwrail1: the rail abutments 59 / 60 */
    if (net == 2) return axis == 1 ? b == 59 : b == 60;
    return spb_ramp(b, axis);
}

typedef struct { BYTE *mgr; void *lay; int W, H, net; } SpbPass;

static DWORD spb_read(SpbPass *p, int x, int z) {           /* 0x80000000 | state << 16 | id, 0 = no road there */
    void *occ = NULL;
    DWORD r = 0, vt;
    if (p->net == 1) return rb_read(p->mgr, p->lay, x, z, p->W, p->H);
    /* stream hwrail1: the surface occupant the manager's network test vt+0x14c accepts for this netType (rb_read's
       test with net 2 instead of 1; sc3netmod_davxn.c reads rail and highway cells the same way) */
    if (x < 0 || z < 0 || x >= p->W || z >= p->H) return 0;
    if (!((PFN_At)VT(p->lay, 0x7c))(p->lay, 0, x, z, &occ) || !occ) return 0;
    vt = *(DWORD *)occ;
    /* only a rail bridge piece (stock or a variant of one) matters: the id test first, the network test after it */
    if (vt >= (DWORD)g_rb_m && vt < (DWORD)g_rb_m + g_rb_msize &&
        spb_rail_axis(spb_root(spb_deckof(spb_base_of((WORD)(*(DWORD *)((BYTE *)occ + 0x14) & 0xffff))))) &&
        ((PFN_Pred)VT(p->mgr, 0x14c))(p->mgr, 0, (DWORD)p->net, occ))
        r = 0x80000000UL | ((*(DWORD *)((BYTE *)occ + 0x10) >> 30) << 16) | (*(DWORD *)((BYTE *)occ + 0x14) & 0xffff);
    ((PFN_B0)VT(occ, 8))(occ);
    return r;
}
/* the cell's base bridge piece of this axis, or 0 */
static WORD spb_cell(SpbPass *p, int axis, int along, int cross, int *st) {
    DWORD v = axis == 1 ? spb_read(p, along, cross) : spb_read(p, cross, along);
    WORD b;
    if (!v) return 0;
    b = spb_base_of((WORD)(v & 0xffff));
    if (spb_axis_n(p->net, spb_root(spb_deckof(b))) != axis) return 0;
    if (st) *st = g_spb_xst[b] ? g_spb_xst[b] - 1 : (int)((v >> 16) & 3);
    return b;
}
/* the run through (along, cross): -> 1 and its ends when both ends are ramps */
static int spb_run_of(SpbPass *p, int axis, int along, int cross, int *k0, int *k1) {
    int a = along, b = along, n = 0;
    if (!spb_cell(p, axis, along, cross, NULL)) return 0;
    while (n++ < SPB_MAXRUN && spb_cell(p, axis, a - 1, cross, NULL)) a--;
    n = 0;
    while (n++ < SPB_MAXRUN && spb_cell(p, axis, b + 1, cross, NULL)) b++;
    *k0 = a; *k1 = b;
    return b - a >= 2 && spb_ramp_n(p->net, spb_root(spb_cell(p, axis, a, cross, NULL)), axis) &&
           spb_ramp_n(p->net, spb_root(spb_cell(p, axis, b, cross, NULL)), axis);
}
typedef char (__fastcall *PFN_SpbAt)(void *lay, void *edx, int x, int z, void **out);
typedef DWORD (__fastcall *PFN_SpbV)(void *obj, void *edx);
typedef void (__fastcall *PFN_SpbRel)(void *obj, void *edx);

/* stream hwrail1: the cell occupant's altitude (vt+0xc0 low byte, as spb_put), -1 = none */
static int spb_alt(SpbPass *p, int x, int z) {
    void *occ = NULL;
    int alt;
    if (!((PFN_SpbAt)VT(p->lay, 0x7c))(p->lay, 0, x, z, &occ) || !occ) return -1;
    alt = (int)(((PFN_SpbV)VT(occ, 0xc0))(occ, 0) & 0xff);
    ((PFN_SpbRel)VT(occ, 8))(occ, 0);
    return alt;
}

/* is the run in row `cross2` the same bridge as the one in `cross` over k0..k1 */
static int spb_twin(SpbPass *p, int axis, int cross, int cross2, int k0, int k1) {
    int j0, j1, k;
    if (cross2 < 0 || cross2 >= (axis == 1 ? p->H : p->W)) return 0;
    if (!spb_run_of(p, axis, k0, cross2, &j0, &j1) || j0 != k0 || j1 != k1) return 0;
    for (k = k0; k <= k1; k++) {
        int s1 = -1, s2 = -2;
        WORD a = spb_cell(p, axis, k, cross, &s1), b = spb_cell(p, axis, k, cross2, &s2);
        if (!a || spb_deckof(a) != spb_deckof(b) || s1 != s2) return 0;
    }
    if (p->net == 2) {                  /* stream hwrail1: rail twins also share the deck altitude (separate drags, a
                                           forced bridge's deck follows its approaches: FORCE_BRIDGE.md 2) */
        int m = (k0 + k1) / 2;
        int a1 = axis == 1 ? spb_alt(p, m, cross) : spb_alt(p, cross, m);
        int a2 = axis == 1 ? spb_alt(p, m, cross2) : spb_alt(p, cross2, m);
        if (a1 < 0 || a1 != a2) return 0;
    }
    return 1;
}
/* world sides with a twin (bit 0 = the -cross row, bit 1 = the +cross row) -> the piece's local mask at state st */
static int spb_local(int axis, int st, int world) {
    int lo = world & 1, hi = (world >> 1) & 1;                 /* lo: -z (x deck) / -x (z deck); hi: +z / +x */
    if (st == 0) return axis == 1 ? (lo ? 1 : 0) | (hi ? 2 : 0) : (hi ? 1 : 0) | (lo ? 2 : 0);
    if (st == 2) return axis == 1 ? (hi ? 1 : 0) | (lo ? 2 : 0) : (lo ? 1 : 0) | (hi ? 2 : 0);
    return 0;                                                  /* states 1 / 3: not a stock bridge layout */
}

/* ---------------------------------------------------------------------------------------------------------------------
 * OWB (stream bvdeck, round 2026-12-11; owner items 3 / 4 and the known issue "On a one-piece avenue bridge cars use one
 * of the two painted lanes of their direction"). The one-piece forms of masks 1..3 copy their stock base's lanes, one
 * lane each way per row, and AVB / BVB squeeze the land's lanes into those slots before the ramps (merge 21743 /
 * 21745..21747). The one-way forms (lines `spb <id> <look> <4..8> <axis>`: 4 / 5 avenue row with side A / B open, 6 / 7
 * boulevard outer row A / B, 8 boulevard middle; package bridge_onepiece 0.5.0 and its derived packages, lanes
 * re/tools/netmod/owlanes.py) carry 2 lanes one way on avenue and outer rows (the 21700 / 20700 slots, median side =
 * the open side) and the boulevard middle's third lanes at z 14 / 241 (20701's).
 * Who decides: AVB (sc3netmod_avl.c) and BVB (sc3netmod_bv.c) accept a bridge end as before; in ONE-WAY MODE (an edit:
 * owb_capable says the group can take the forms and the far side converts too; a city load: the ramps already hold
 * one-way forms) they write no merge / split: the band / run goes on through the slope rows to the ramps as on any
 * slope, and the ramp cells are marked (owb_set). SPB writes the one-way forms on a group when every row is marked at
 * both ramps and the land cell past each ramp holds a one-way piece (owb_land: not stock, not a merge / split / BVB
 * piece; a band refused later reverts to stock, so a stale mark is never enough). Anything else gets the forms of
 * masks 1..3 exactly as before (refused bands, two-way parallel bridges, decks with a crossing under them: crossing
 * looks have no one-way forms, so owb_capable says no). A group with some ends marked and not all (an edit changed
 * one side only) re-decides its marked ends (owb_heal: BV and AVL over those boxes, then SPB again, once).
 * Off: SC3NETMOD_OWDECK=0 (one-way mode never chosen; at load a band saved in one-way mode is refused, as AVB's off
 * switch does).
 */
static BYTE g_owb_mark[1024 * 1024 / 8];
static int g_owb_on = -1, g_owb_depth, g_owb_healing;   /* depth: a predicate is running; healing: in owb heal */
static volatile LONG g_owb_n_groups, g_owb_n_heal;
static int owb_on(void) {
    if (g_owb_on < 0) {
        g_owb_on = g_spb_n_ow > 0 && !env_off("SC3NETMOD_OWDECK");
        logf("spb: OWB one-way decks (2 lanes each way on avenue bridges, 3 on boulevard bridges) %s, %d one-way form(s)",
             g_owb_on ? "on" : g_spb_n_ow ? "off (SC3NETMOD_OWDECK=0)" : "off (no one-way forms in the tables)", g_spb_n_ow);
    }
    return g_owb_on;
}
/* stream owload (round 2026-12-11): convert at load. AVB / BVB ask the edit rule for a bridge end the load rule accepted
   in merge mode (sc3netmod_avl.c avb_ow, sc3netmod_bv.c bvb_ow), so a qualifying bridge of an existing city switches to
   the one-way forms when the city loads. The mark bitmap starts empty at each city load (owload_begin: a mark left by the
   previous city in the session is not read; the load pass marks every bridge end it accepts). Needs OWB on. Off:
   SC3NETMOD_OWLOAD=0 (the bvdeck rule: a bridge saved in merge mode converts on the next road edit near either end) */
static int g_owl_on = -1;
static volatile LONG g_owl_n;
static int owload_on(void) {
    if (g_owl_on < 0) {
        g_owl_on = owb_on() && !env_off("SC3NETMOD_OWLOAD");
        logf("spb: OWLOAD (bridges saved in merge mode switch to one-way decks at city load) %s",
             g_owl_on ? "on" : owb_on() ? "off (SC3NETMOD_OWLOAD=0)" : "off (OWB off)");
    }
    return g_owl_on;
}
static void owload_note(const char *what, int x, int z) {
    if (InterlockedIncrement(&g_owl_n) <= 200)
        logf("spb: OWLOAD: %s bridge end at ramp (%d,%d) accepted in merge mode at load: one-way (edit rule)", what, x, z);
}
static int owb_marked(int x, int z) {
    unsigned i;
    if (x < 0 || z < 0 || x >= 1024 || z >= 1024) return 0;
    i = (unsigned)z * 1024 + (unsigned)x;
    return (g_owb_mark[i >> 3] >> (i & 7)) & 1;
}
/* the ramp cells whose mark changed since SPB last ran: SPB widens its pass box to them (an AVL / BV re-run box can
   reach a bridge end whose deck lies outside the edit box: measured, an edit beside the lab's arch boulevard turned the
   east ends of two avenue bridges one-way and SPB, over the edit box only, never saw those bridges) */
static int g_owb_tbox[4] = { 0x7fffffff, 0x7fffffff, -1, -1 };
static void owb_set(int x, int z, int on) {
    unsigned i;
    int was;
    if (x < 0 || z < 0 || x >= 1024 || z >= 1024) return;
    i = (unsigned)z * 1024 + (unsigned)x;
    was = (g_owb_mark[i >> 3] >> (i & 7)) & 1;
    if (on) g_owb_mark[i >> 3] |= (BYTE)(1 << (i & 7)); else g_owb_mark[i >> 3] &= (BYTE)~(1 << (i & 7));
    if (was != (on != 0)) {
        if (x < g_owb_tbox[0]) g_owb_tbox[0] = x;
        if (z < g_owb_tbox[1]) g_owb_tbox[1] = z;
        if (x > g_owb_tbox[2]) g_owb_tbox[2] = x;
        if (z > g_owb_tbox[3]) g_owb_tbox[3] = z;
    }
}
static int owb_is_form(WORD id) { return g_spb_owm[id] != 0; }
static void owload_begin(void) {
    if (!owload_on()) return;
    ZeroMemory(g_owb_mark, sizeof(g_owb_mark));
    g_owb_tbox[0] = g_owb_tbox[1] = 0x7fffffff; g_owb_tbox[2] = g_owb_tbox[3] = -1;
    InterlockedExchange(&g_owl_n, 0);
}

/* the rows of the bridge group through the run in row `cross` (k0..k1): lo..hi; -> the number of rows (cap 5) */
static int spb_group(SpbPass *p, int axis, int cross, int k0, int k1, int *lo, int *hi) {
    int a = cross, b = cross, n = 0;
    while (n++ < 4 && spb_twin(p, axis, a, a - 1, k0, k1)) a--;
    n = 0;
    while (n++ < 4 && spb_twin(p, axis, b, b + 1, k0, k1)) b++;
    *lo = a; *hi = b;
    return b - a + 1;
}
/* the one-way mask of row `cross` of a group lo..hi for the cell's local mask m (1..3), 0 none */
static int owb_mask(int nrows, int cross, int lo, int m) {
    if (nrows == 2) return (m == 1 || m == 2) ? m + 3 : 0;
    if (nrows == 3) return cross == lo + 1 ? (m == 3 ? 8 : 0) : (m == 1 || m == 2) ? m + 5 : 0;
    return 0;
}
/* every cell of every row of the group has its one-way form */
static int owb_group_forms(SpbPass *p, int axis, int lo, int hi, int k0, int k1) {
    int c, k, nr = hi - lo + 1;
    if (nr != 2 && nr != 3) return 0;
    for (c = lo; c <= hi; c++) {
        int world = (c > lo ? 1 : 0) | (c < hi ? 2 : 0);
        for (k = k0; k <= k1; k++) {
            int st = 0, m, om;
            WORD b = spb_cell(p, axis, k, c, &st);
            if (!b || g_spb_xst[b]) return 0;                    /* a crossing under the deck: no one-way forms */
            m = spb_local(axis, st, world);
            om = owb_mask(nr, c, lo, m);
            if (!om || !g_spb_var[b][om - 1]) return 0;
        }
    }
    return 1;
}
static void spb_pass_init(SpbPass *P, BYTE *mgr, int net) {
    P->net = net; P->mgr = mgr; P->lay = *(void **)(mgr + 0x3c);
    P->W = (*(int *)(mgr + 0x5c) >> 8) + 1; P->H = (*(int *)(mgr + 0x60) >> 8) + 1;
}
/* AVB / BVB ask, before writing (pure, current grid): may the bridge group whose ramp cell (x, z) starts one of its
   runs (axis 1 along x, 2 along z) carry the one-way forms: exactly nrows parallel twin runs (2 avenue, 3 boulevard),
   every cell with its form (no crossing under the deck). */
static int owb_capable(BYTE *mgr, int x, int z, int axis, int nrows) {
    SpbPass P;
    int k0, k1, lo, hi;
    if (!owb_on() || !mgr || !g_rb_m) return 0;
    spb_pass_init(&P, mgr, 1);
    if (P.W < 4 || P.H < 4 || P.W > 4096 || P.H > 4096) return 0;
    if (!spb_run_of(&P, axis, axis == 1 ? x : z, axis == 1 ? z : x, &k0, &k1)) return 0;
    if (spb_group(&P, axis, axis == 1 ? z : x, k0, k1, &lo, &hi) != nrows) return 0;
    return owb_group_forms(&P, axis, lo, hi, k0, k1);
}
/* the ramp cells of a group (rows lo..hi, ends k0 / k1) hold one-way forms (the city-load rule of AVB / BVB) */
static int owb_ramp_holds(BYTE *mgr, int x, int z) {
    DWORD v;
    if (!owb_on() || !mgr || !g_rb_m) return 0;
    v = rb_read(mgr, *(void **)(mgr + 0x3c), x, z, (*(int *)(mgr + 0x5c) >> 8) + 1, (*(int *)(mgr + 0x60) >> 8) + 1);
    return v && owb_is_form((WORD)(v & 0xffff));
}
static int avb_is(WORD id);                                  /* sc3netmod_avl.c */
static int bvb_is(WORD id);                                  /* sc3netmod_bv.c */
/* the land cell past a ramp holds a one-way piece: a variant (not a look-only twin, which rb_read returns as its stock
   base), not AVB's merge / split nor a BVB transition piece */
static int owb_land(SpbPass *p, int x, int z) {
    DWORD v = spb_read(p, x, z);
    WORD id = (WORD)(v & 0xffff);
    return v && id >= 20000 && !avb_is(id) && !bvb_is(id) && !g_spb_look[id] && !g_spb_base[id];
}
/* the group lo..hi (ends k0 / k1) is in one-way mode: every row marked at both ramps, one-way land past each ramp.
   *any = some ramp of it is marked */
static int owb_group_on(SpbPass *p, int axis, int lo, int hi, int k0, int k1, int *any) {
    int c, all = 1;
    *any = 0;
    for (c = lo; c <= hi; c++) {
        int x0 = axis == 1 ? k0 : c, z0 = axis == 1 ? c : k0, x1 = axis == 1 ? k1 : c, z1 = axis == 1 ? c : k1;
        int m0 = owb_marked(x0, z0), m1 = owb_marked(x1, z1);
        if (m0 || m1) *any = 1;
        if (!m0 || !m1) { all = 0; continue; }
        if (!owb_land(p, axis == 1 ? k0 - 1 : c, axis == 1 ? c : k0 - 1) ||
            !owb_land(p, axis == 1 ? k1 + 1 : c, axis == 1 ? c : k1 + 1)) all = 0;
    }
    return all;
}

static int spb_put(SpbPass *p, int x, int z, WORD id, int st) {
    void *occ = NULL;
    int pos[3], alt;
    if (!((PFN_SpbAt)VT(p->lay, 0x7c))(p->lay, 0, x, z, &occ) || !occ) return 0;
    alt = (int)(((PFN_SpbV)VT(occ, 0xc0))(occ, 0) & 0xff);     /* the deck's own altitude (forcebridge fbx_make) */
    ((PFN_SpbRel)VT(occ, 8))(occ, 0);
    pos[0] = x << 8; pos[1] = z << 8; pos[2] = 0;
    ((PFN_Put)(g_rb_m + 0x8919))(p->mgr, 0, p->lay, pos, ((DWORD)id << 8) | (DWORD)st, alt, 8, 0);
    return 1;
}

/* stream matunder (round 2026-12-11, SPBXB; off: SC3NETMOD_SPBXB=0). g_spb_xdeck / g_spb_xst (a crossing counts as its
   deck look and deck state) are filled by sc3netmod_forcebridge.c fbx_build, which ran at the first drag of a session
   only. The city-load pass (rb_load_pass) and any edit pass before that drag walked the runs without them: a RAIL-under
   crossing (a variant of 69) then read as no bridge piece (spb_axis_n(1, 69) = 0), the run ended at it with no ramp, and
   the whole one-piece bridge was put back to its plain pieces. Measured on reload (dev\matunder, stock long one-piece
   avenue bridge with rail under it at x 111 / 113): "spb: load pass ... 36 put back", forms 31087.. -> 11304..; road-
   under crossings have the deck as base and passed, so it showed only with rail under. Every pass builds the table
   first (once, tables only, no game call). */
static void fbx_build(void);
static int g_spbxb = -1;
static void spb_xb(void) {
    if (g_spbxb < 0) {
        g_spbxb = !env_off("SC3NETMOD_SPBXB");
        logf("spb: crossing table before every pass (SPBXB) %s", g_spbxb ? "on" : "off (SC3NETMOD_SPBXB=0)");
    }
    if (g_spbxb) fbx_build();
}
static void spb_run_net(BYTE *mgr, int net, int x0, int z0, int x1, int z1, const char *who) {
    SpbPass P;
    BYTE *seen;
    int x, z, n = 0, nrev = 0, nruns = 0, npairs = 0, on, ow, glo, nheal = 0, heal[4][4];
    LARGE_INTEGER t0, t1;
    spb_xb();                                                  /* stream matunder: SPBXB */
    if (!g_spb_n) return;
    QueryPerformanceCounter(&t0);
    on = net == 2 ? spb_rail_on() : spb_on();
    P.net = net;
    P.mgr = mgr; P.lay = *(void **)(mgr + 0x3c);
    P.W = (*(int *)(mgr + 0x5c) >> 8) + 1; P.H = (*(int *)(mgr + 0x60) >> 8) + 1;
    if (P.W < 4 || P.H < 4 || P.W > 4096 || P.H > 4096) return;
    x0 -= 2; z0 -= 2; x1 += 2; z1 += 2;                        /* the rows beside the edit (a twin just removed) */
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > P.W - 1) x1 = P.W - 1;
    if (z1 > P.H - 1) z1 = P.H - 1;
    seen = (BYTE *)VirtualAlloc(NULL, (SIZE_T)P.W * P.H, MEM_COMMIT, PAGE_READWRITE);
    if (!seen) return;
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) {
            DWORD v;
            WORD b;
            int axis, along, cross, k0, k1, k, world, ok;
            if (seen[z * P.W + x]) continue;
            v = spb_read(&P, x, z);
            if (!v) continue;
            b = spb_base_of((WORD)(v & 0xffff));
            axis = spb_axis_n(net, spb_root(spb_deckof(b)));
            if (!axis) continue;
            along = axis == 1 ? x : z; cross = axis == 1 ? z : x;
            ok = spb_run_of(&P, axis, along, cross, &k0, &k1);
            if (!ok) {                                         /* a broken run: mark the cells walked, put ours back */
                int a = along;
                while (a > 0 && spb_cell(&P, axis, a - 1, cross, NULL)) a--;
                k0 = a; k1 = a;
                while (spb_cell(&P, axis, k1 + 1, cross, NULL) && k1 - k0 < SPB_MAXRUN) k1++;
            }
            world = 0;
            if (ok && on) {
                if (spb_twin(&P, axis, cross, cross - 1, k0, k1)) world |= 1;
                if (spb_twin(&P, axis, cross, cross + 1, k0, k1)) world |= 2;
            }
            ow = 0; glo = cross;                               /* stream bvdeck: OWB one-way mode for this group */
            if (net == 1 && world && owb_on()) {
                int ghi, any, nr = spb_group(&P, axis, cross, k0, k1, &glo, &ghi);
                if (owb_group_on(&P, axis, glo, ghi, k0, k1, &any) && owb_group_forms(&P, axis, glo, ghi, k0, k1)) ow = nr;
                else if (any && nheal < 4) {                   /* some ends one-way, not all: re-decide the marked ends */
                    int e0 = k0 - AVB_MAXSLOPE - 3, e1 = k1 + AVB_MAXSLOPE + 3, hb[4], h, dup = 0;
                    hb[0] = axis == 1 ? e0 : glo - 1; hb[1] = axis == 1 ? glo - 1 : e0;
                    hb[2] = axis == 1 ? e1 : ghi + 1; hb[3] = axis == 1 ? ghi + 1 : e1;
                    for (h = 0; h < nheal; h++)                /* the group's other rows give the same box */
                        if (!memcmp(heal[h], hb, sizeof(hb))) dup = 1;
                    if (!dup) { memcpy(heal[nheal], hb, sizeof(hb)); nheal++; }
                }
            }
            nruns++;
            if (world) npairs++;
            for (k = k0; k <= k1; k++) {
                int cx = axis == 1 ? k : cross, cz = axis == 1 ? cross : k, st = 0, m;
                DWORD cv;
                WORD cur, want;
                if (cx < 0 || cz < 0 || cx >= P.W || cz >= P.H) continue;
                seen[cz * P.W + cx] = 1;
                cv = spb_read(&P, cx, cz);
                if (!cv) continue;
                cur = (WORD)(cv & 0xffff); st = (int)((cv >> 16) & 3);
                b = spb_base_of(cur);
                if (spb_axis_n(net, spb_root(spb_deckof(b))) != axis) continue;
                if (cur != b && !g_spb_base[cur]) continue;        /* another package's variant: never touched */
                m = spb_local(axis, g_spb_xst[b] ? g_spb_xst[b] - 1 : st, world);   /* underbridge2: a crossing's deck state */
                if (ow) m = owb_mask(ow, cross, glo, m);       /* stream bvdeck: the one-way form */
                want = m ? g_spb_var[b][m - 1] : 0;
                if (!want) want = b;
                if (want == cur) continue;
                if (spb_put(&P, cx, cz, want, st)) {
                    if (want == b) nrev++; else n++;
                }
            }
        }
    VirtualFree(seen, 0, MEM_RELEASE);
    QueryPerformanceCounter(&t1);
    if (nheal && !g_owb_healing) {                             /* stream bvdeck: OWB heal, once per pass */
        int h;
        g_owb_healing++;
        for (h = 0; h < nheal; h++) {
            logf("spb: OWB %s: bridge group with one-way ends on one side only: re-deciding (%d,%d)-(%d,%d)", who,
                 heal[h][0], heal[h][1], heal[h][2], heal[h][3]);
            InterlockedIncrement(&g_owb_n_heal);
            if (g_bv_p[0]) bv_run(mgr, heal[h][0], heal[h][1], heal[h][2], heal[h][3], who);
            if (g_avl_on) avl_pass(mgr, heal[h][0], heal[h][1], heal[h][2], heal[h][3], who);
            spb_run_net(mgr, 1, heal[h][0], heal[h][1], heal[h][2], heal[h][3], who);
        }
        g_owb_healing--;
    }
    if (n || nrev || !strcmp(who, "load")) {
        if (net == 2)                                          /* stream hwrail1: + the pass time */
            logf("spb: rail %s pass over (%d,%d)-(%d,%d): %d bridge run(s), %d with a twin, %d cell(s) written, %d put "
                 "back%s, %.1f ms", who, x0, z0, x1, z1, nruns, npairs, n, nrev,
                 on ? "" : " (SPB off: variants back to stock)",
                 (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)g_freq.QuadPart);
        else
            logf("spb: %s pass over (%d,%d)-(%d,%d): %d bridge run(s), %d with a twin, %d cell(s) written, %d put back%s",
                 who, x0, z0, x1, z1, nruns, npairs, n, nrev, on ? "" : " (SPB off: variants back to stock)");
    }
    InterlockedExchangeAdd(&g_spb_n_cells, n);
    InterlockedExchangeAdd(&g_spb_n_rev, nrev);
    InterlockedExchangeAdd(&g_spb_n_runs, nruns);
    InterlockedExchangeAdd(&g_spb_n_pairs, npairs);
}

static void spb_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    if (g_owb_tbox[2] >= 0) {                                  /* stream bvdeck: OWB, ramps whose mark changed */
        if (g_owb_tbox[0] < x0) x0 = g_owb_tbox[0];
        if (g_owb_tbox[1] < z0) z0 = g_owb_tbox[1];
        if (g_owb_tbox[2] > x1) x1 = g_owb_tbox[2];
        if (g_owb_tbox[3] > z1) z1 = g_owb_tbox[3];
        g_owb_tbox[0] = g_owb_tbox[1] = 0x7fffffff; g_owb_tbox[2] = g_owb_tbox[3] = -1;
    }
    spb_run_net(mgr, 1, x0, z0, x1, z1, who);
}

static void spb_stats(void) {
    static LONG last;
    LONG n = g_spb_n_cells + g_spb_n_rev;
    if (!g_spb_n || n == last) return;
    last = n;
    logf("stats: spb cells written=%ld, put back=%ld (runs seen %ld, with a twin %ld)", g_spb_n_cells, g_spb_n_rev,
         g_spb_n_runs, g_spb_n_pairs);
}
