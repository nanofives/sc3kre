/* sc3netmod_abt.c - the ABT block of sc3netmod.dll (stream bridgelanes, round 2026-12-06 part 5): the avenue /
 * boulevard LOOK on the stock land cells between a converted avenue or boulevard and its parallel bridges.
 * #included by sc3netmod.c after the AVP block; avl_pass calls abt_plan before avp_run and abt_write after it.
 *
 * Owner 2026-12-08: "veo que las lineas blancas que indican 2 carriles en una avenida no se estan pasando al puente, no
 * parece algo continuo, y tampoco con 3 caminos". Measured in game (verify/bridgelanes/RESULTS.md): AVB leaves the plain
 * road slope rows (31 / 32) between the transition row (21743 / 21744) and the ramps stock, so every avenue bridge end
 * shows one plain road cell (yellow centre line, a sidewalk on both sides); BVB leaves every slope column between the
 * transition column (21745 / 21746 / 21747) and the ramps stock (31 / 32 / 11201 / 11202: 3 plain roads with
 * sidewalks between them, 2 or 3 columns at the bridges built in the lab). Both blocks keep those cells two-way on
 * purpose (AVB HOP marks them, BVB's middle bridge is two-way), so ABT changes only their LOOK: a look-only twin, the
 * stock base and its stock two-way lanes (trblkatt copy_base, no lane spec), saved as the base (SAVEBASE). Traffic on
 * those cells is what it was.
 *
 * Which cells: a cell whose read id is a stock road slope (31 / 32 / 11201 / 11202, or a twin of one: AVP_IX reads the
 * base) such that along one axis, past nothing but slopes (at most AVB_MAXSLOPE + 1 cells), there is a road bridge ramp
 * of that axis (avb_ramp), and the other way, past nothing but slopes, the first other cell is an AVB transition piece
 * (avb_is: the band end was accepted) or a BVB transition piece (bvb_is).
 *   avenue (AVB): the twin of the one-way slope half AVL would write there (avl_cross_want for the travel side avl_dir
 *       of the transition cell; AVP's avlp twins of avenue_lanes, 21728..21731 for 31 / 32): the avenue's own slope look.
 *   boulevard (BVB): a twin declared by `avla <twin> <base> <mask>` (package avenue_bridge 0.4.0, ids 33600..33611),
 *       mask 3 on the middle row (transition cell 21747), else the local side facing the middle row open (mask 1 side
 *       A, 2 side B, the SPB convention: road along u in slot 0 -> A = edge v = 0, along v -> A = edge u = 0; the
 *       world side of a local side is (side at state 0 + state) & 3, avl_row's rule). Art: approach_art.py.
 * Revert: AVP's give-back loop (avp_run) returns every twin in its box that no block keeps; ABT marks the cells it
 * wants (abt_keep) before that loop runs, so a twin whose bridge or band end went away gets its base back there.
 * Off: SC3NETMOD_ABT=0 (every ABT twin goes back to its base on the next pass over it, a load pass included).
 */

static WORD g_abt_twin[4][3];                               /* base index (31 32 11201 11202) x mask -> twin */
static BYTE g_abt_keep[1024 * 1024 / 8];
static int g_abt_on = -1, g_abt_n;
static volatile LONG g_abt_n_cells, g_abt_n_av, g_abt_n_bv;
static const WORD k_abt_base[4] = { 31, 32, 11201, 11202 };
static const BYTE k_abt_along_u[4] = { 0, 1, 0, 1 };        /* slot-0 road axis, measured on the stock frames (zoom 4,
                                                               yellow line direction): 31 / 11201 along v, 32 / 11202 along u */
typedef struct { int x, z; DWORD want; } AbtW;
#define ABT_CAP 8192
static AbtW g_abt_w[ABT_CAP];
static int g_abt_nw;

static int abt_bix(WORD b) {
    int k;
    for (k = 0; k < 4; k++) if (k_abt_base[k] == b) return k;
    return -1;
}

static void abt_line(const char *path, const char *line) {   /* avla <twin> <base> <mask> */
    unsigned long v, b, m;
    int bi;
    if (sscanf(line + 5, "%lu %lu %lu", &v, &b, &m) != 3 || !v || v > 0xffff || (bi = abt_bix((WORD)b)) < 0 || m < 1 ||
        m > 3 || g_base[v] != (WORD)b || (!g_avp_ix[v] && g_avp_n >= AVP_MAX)) {
        logf("### abt: %s: bad line (avla <variant of 31 / 32 / 11201 / 11202> <its base> <mask 1..3>): '%s'", path, line);
        return;
    }
    if (!g_avp_ix[v]) { g_avp_n++; g_avp_ix[v] = (BYTE)g_avp_n; g_avp_id[g_avp_n] = (WORD)v; }  /* reads see the base */
    g_abt_twin[bi][m - 1] = (WORD)v;
    g_abt_n++;
}

static int abt_on(void) {
    if (g_abt_on < 0) {
        g_abt_on = !env_off("SC3NETMOD_ABT");
        logf("abt: avenue / boulevard look on the slope cells at parallel bridges %s, %d boulevard twin(s)",
             g_abt_on ? "on" : "off (SC3NETMOD_ABT=0)", g_abt_n);
    }
    return g_abt_on;
}

static int abt_keep(int x, int z) {
    unsigned i;
    if (x < 0 || z < 0 || x >= 1024 || z >= 1024) return 0;
    i = (unsigned)z * 1024 + (unsigned)x;
    return (g_abt_keep[i >> 3] >> (i & 7)) & 1;
}
static void abt_set(int x, int z, int on) {
    unsigned i;
    if (x < 0 || z < 0 || x >= 1024 || z >= 1024) return;
    i = (unsigned)z * 1024 + (unsigned)x;
    if (on) g_abt_keep[i >> 3] |= (BYTE)(1 << (i & 7)); else g_abt_keep[i >> 3] &= (BYTE)~(1 << (i & 7));
}

/* stream bridgeends2 (round 2026-12-10, owner items 5 / 7): AVL's AVBSHORT and BV's BVBSHORT accept a bridge end whose
   slope cells reach the dead end with no transition row: the first other cell past the slopes is then AVL's U-turn
   (an avenue) or one of BV's cap pieces (a boulevard). Those count as the transition piece here, and the avenue's
   travel side comes from the U-turn pair's geometry (AVL maps a U-turn cell as 0xff, no side): along x the cell whose
   partner is at z + 1 runs E (+x), the other W; along z the cell whose partner is at x + 1 runs N, the other S (avl_band's
   dir rule, c = 0 / 1). Off: SC3NETMOD_ABTSHORT=0 (then only accepted AVB / BVB ends, as before). */
static int g_abt_son = -1;
static int abt_short_on(void) {
    if (g_abt_son < 0) {
        g_abt_son = !env_off("SC3NETMOD_ABTSHORT");
        logf("abt: short bridge ends (slopes straight to the U-turn / cap, AVBSHORT / BVBSHORT) %s",
             g_abt_son ? "on" : "off (SC3NETMOD_ABTSHORT=0)");
    }
    return g_abt_son;
}
static int abt_short_end(WORD id) {
    if (!id || !abt_short_on()) return 0;
    return (g_avl_uturn && id == g_avl_uturn) || id == g_bv_cap[0] || id == g_bv_cap[1] || id == g_bv_cap[2];
}
static int abt_udir(BYTE *mgr, void *lay, int W, int H, int tx, int tz, int axis) {
    if (axis) {
        if (AVL_ID(rb_read(mgr, lay, tx, tz + 1, W, H)) == g_avl_uturn) return 1;
        if (AVL_ID(rb_read(mgr, lay, tx, tz - 1, W, H)) == g_avl_uturn) return 3;
    } else {
        if (AVL_ID(rb_read(mgr, lay, tx + 1, tz, W, H)) == g_avl_uturn) return 0;
        if (AVL_ID(rb_read(mgr, lay, tx - 1, tz, W, H)) == g_avl_uturn) return 2;
    }
    return -1;
}

/* the transition cell of the bridge end through slope cell (x, z) along axis (1 = along x), or 0; *tx, *tz its cell */
static DWORD abt_trans(BYTE *mgr, void *lay, int W, int H, int x, int z, int axis, int *tx, int *tz) {
    int dx = axis ? 1 : 0, dz = axis ? 0 : 1, d, n;
    for (d = -1; d <= 1; d += 2) {
        int ramp = 0;
        for (n = 1; n <= AVB_MAXSLOPE + 1; n++) {           /* toward the ramp: slopes only */
            DWORD v = rb_read(mgr, lay, x + dx * d * n, z + dz * d * n, W, H);
            WORD id = AVL_ID(v);
            if (!v) break;
            if (avb_ramp(id, axis)) { ramp = 1; break; }
            if (!avb_slope(id)) break;
        }
        if (!ramp) continue;
        for (n = 1; n <= AVB_MAXSLOPE + 1; n++) {           /* away from it: slopes, then the transition piece */
            int cx = x - dx * d * n, cz = z - dz * d * n;
            DWORD v = rb_read(mgr, lay, cx, cz, W, H);
            WORD id = AVL_ID(v);
            if (!v) break;
            if (avb_is(id) || bvb_is(id) || abt_short_end(id)) { *tx = cx; *tz = cz; return v; }
            if (!avb_slope(id)) break;
        }
    }
    return 0;
}

static void abt_plan(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    void *lay;
    int W, H, x, z;
    g_abt_nw = 0;
    if (!g_rb_m) return;
    lay = *(void **)(mgr + 0x3c);
    W = (*(int *)(mgr + 0x5c) >> 8) + 1; H = (*(int *)(mgr + 0x60) >> 8) + 1;
    if (W < 4 || H < 4 || W > 1024 || H > 1024) return;
    x0 -= AVB_MAXSLOPE + 3; z0 -= AVB_MAXSLOPE + 3; x1 += AVB_MAXSLOPE + 3; z1 += AVB_MAXSLOPE + 3;
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (z1 > H - 1) z1 = H - 1;
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) abt_set(x, z, 0);
    if (!abt_on() || !avb_on()) return;
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) {
            DWORD v = rb_read(mgr, lay, x, z, W, H), t;
            WORD id = AVL_ID(v), tw = 0, tid;
            int st = AVL_ST(v), bi, axis, tx = 0, tz = 0;
            if (!v || id >= 20000 || (bi = abt_bix(id)) < 0) continue;     /* a stock slope (a twin reads as one) */
            for (axis = 0; axis < 2; axis++)
                if ((t = abt_trans(mgr, lay, W, H, x, z, axis, &tx, &tz)) != 0) break;
            if (axis == 2) continue;
            tid = AVL_ID(t);
            if (avb_is(tid) || (g_avl_uturn && tid == g_avl_uturn)) {      /* avenue: the band's one-way slope look */
                int dir = avb_is(tid) ? avl_dir(tx, tz) : abt_udir(mgr, lay, W, H, tx, tz, axis), ci = avl_cross_of(id);
                WORD piece = (dir >= 0 && ci >= 0) ? avl_cross_want(g_avl_c[ci].base, st, dir) : 0;
                tw = piece ? g_avp_tw[piece] : 0;
                if (tw) InterlockedIncrement(&g_abt_n_av);
            } else if (bvb_on()) {                                         /* boulevard */
                int mask;
                WORD mid = bvb_is(tid) ? g_bvb[2] : g_bv_cap[1];          /* stream bridgeends2: or the cap's middle */
                if (tid == mid) mask = 3;
                else {
                    int px = axis ? 0 : 1, pz = axis ? 1 : 0, side, wside, a0, ab;
                    if (AVL_ID(rb_read(mgr, lay, tx + px, tz + pz, W, H)) == mid) wside = axis ? 2 : 1;   /* +z S, +x E */
                    else if (AVL_ID(rb_read(mgr, lay, tx - px, tz - pz, W, H)) == mid) wside = axis ? 0 : 3;
                    else continue;
                    /* local side A / B at state 0: road along u -> A = v = 0 (N, 0), B = v = 1 (S, 2);
                       along v -> A = u = 0 (E, 1), B = u = 1 (W, 3) */
                    a0 = k_abt_along_u[bi] ? 0 : 1;
                    ab = (a0 + 2) & 3;
                    if (((a0 + st) & 3) == wside) side = 1;
                    else if (((ab + st) & 3) == wside) side = 2;
                    else continue;                                         /* the road does not run along the axis */
                    mask = side;
                }
                tw = g_abt_twin[bi][mask - 1];
                if (tw) InterlockedIncrement(&g_abt_n_bv);
            }
            if (!tw || g_abt_nw >= ABT_CAP) continue;
            abt_set(x, z, 1);
            g_abt_w[g_abt_nw].x = x; g_abt_w[g_abt_nw].z = z; g_abt_w[g_abt_nw].want = ((DWORD)tw << 8) | (DWORD)st;
            g_abt_nw++;
        }
    (void)who;
}

static void abt_write(BYTE *mgr, const char *who) {
    void *lay;
    int W, H, k, n = 0;
    if (!g_abt_nw || !g_rb_m) return;
    lay = *(void **)(mgr + 0x3c);
    W = (*(int *)(mgr + 0x5c) >> 8) + 1; H = (*(int *)(mgr + 0x60) >> 8) + 1;
    for (k = 0; k < g_abt_nw; k++) {
        DWORD cur = rb_read(mgr, lay, g_abt_w[k].x, g_abt_w[k].z, W, H);
        int pos[3], ix = (int)((cur & AVP_IX) >> 20);
        if (!cur) continue;
        if (ix && (((DWORD)g_avp_id[ix] << 8) | (DWORD)AVL_ST(cur)) == g_abt_w[k].want) continue;
        if (((DWORD)AVL_ID(cur) << 8 | (DWORD)AVL_ST(cur)) != ((DWORD)g_base[g_abt_w[k].want >> 8] << 8 | (g_abt_w[k].want & 3)))
            continue;                                              /* the cell changed since the plan: leave it */
        pos[0] = g_abt_w[k].x << 8; pos[1] = g_abt_w[k].z << 8; pos[2] = 0;
        ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, g_abt_w[k].want, -1, 8, 0);
        n++;
    }
    if (n || !strcmp(who, "load"))
        logf("abt: %s pass: %d approach cell(s) wanted, %d written", who, g_abt_nw, n);
    InterlockedExchangeAdd(&g_abt_n_cells, n);
    g_abt_nw = 0;
}
