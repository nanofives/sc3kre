/* sc3netmod_hwfork.c - the HWFORK block of sc3netmod.dll (task berlint, round 2026-12-09 item 7, owner: "en berlin
 * esta esta interseccion T pequena incompleta"): a highway stem that forks into two diagonal legs landing side by side
 * on a straight highway becomes a complete T. Built on hwcore's HWY base (sc3netmod_hwy.c); #included by sc3netmod.c
 * after the HWSC block; runs as `hwfork_run(hp);` in rb_hwy (sc3netmod_rbt.c), on every highway retile and on the
 * city-load pass.
 *
 * Stock (measured on the shipped saves, verify/berlint/RESULTS.md): the two landing cells are 15149 "Highway
 * Construction" in the city data itself (Berlin 5 junctions, Frankfurt 2, Moscow 3). No HWAY rule draws both legs'
 * inner halves plus the through carriageway in one cell. Router (exemplar prop 310, lanekit): 15149 has no matrix, the
 * legs' full cells on the near row turn x- only into the leg, so through traffic on the near row, stem -> far side and
 * far side -> stem are all missing.
 *
 * Canonical frame (art, lanes and roles from re/tools/netmod/hwfork_build.py): axis a, cross c, cell (a, c). Through
 * highway on rows c 0 (near, drives +a) and 1 (far), stem on columns a 0 / 1 coming from -c, crotch at vertex (1, -1),
 * legs' medians to (-1, 1) and (3, 1). Turned k states about the anchor vertex (X0, Z0) as HWSC: world cell =
 * (X0, Z0) + T^k(a, c), T(a, c) = (-c - 1, a), piece state k; the lit twin goes in at odd k (hwy_put, hwyl lines).
 * Roles (table line `hwfk <role> <piece>`):
 *   0 P0 (0,0)  1 P1 (1,0)     the stock 15149 cells: through + the stem -> W / E -> stem crossing
 *   2 Lm (-1,0) 3 Rm (2,0)     the legs' full cells on the near row (stock 15106.0 / 11224.0 at k 0; families swap
 *                              at odd k): + the through lanes
 *   4 Cl (0,-1) 5 Cr (1,-1)    the legs' full cells at the crotch: + stem -> W and E -> stem
 *   6 F0 (0,1)  7 F1 (1,1)     the far row (stock 15051.0 at k 0, 73.2 / 15051.2 / 73.0 at k 1..3): + the crossings
 *   8 P0b 9 P1b                the 15149 cells without their crossing (through lanes only)
 * Rule (every pass, the load pass included: only cells the stock tiler already made are rewritten, so a shipped
 * city's junction is healed on load). Seeds: a cell holding 15149 or an HWFORK piece, not claimed. For every turn k and
 * footprint cell the seed could be, the anchor must give:
 *   P0, P1     15149 (any state) or an HWFORK P piece at state k;
 *   Lm, Rm, Cl, Cr   the stock diagonal full cell of that role's family for k (state 0 or 2) or the role's piece at k;
 *   halves     (-1,-1) and (2,-1) the stock half cells: 15052.2 / 11223.0 / 15052.0 / 11223.2 and
 *              11223.0 / 15052.0 / 11223.2 / 15052.2 for k 0..3;
 *   highway    on the stem cells (0,-2), (1,-2), the near row (-2,0), (3,0) and the far row a -1..2 (any piece);
 *   flat, unclaimed   every footprint cell (FUN_10016ccd, as HWSC).
 * Always written: Lm, Rm (through lanes). Stem -> W (P0 + Cr + F0) only when F0 holds the stock far straight for k (or
 * an F piece), else P0b; E -> stem (P1 + Cl + F1) only when F1 does, else P1b (an on-ramp joining the far row there
 * has no piece of ours, so no turn can be added to it; Berlin (215,89) and (144,50), Moscow (176,150) and (188,245)). A built junction whose layout no longer holds is not kept, and hwy_end
 * re-tiles its cells in place (stock pieces again). Pieces save as the stock cells (hwys lines: 15149.0, the diagonal
 * full cells, the far straight), so a game without the mod loads the city as shipped; the variant section restores
 * them, and the load pass would rebuild them from the stock layout anyway.
 * Off: SC3NETMOD_HWFORK=0.
 */

#define HWFK_NROLE 10

static WORD g_hwfk_tab[HWFK_NROLE];                         /* role -> piece (0 = none) */
static int g_hwfk_n;
static volatile LONG g_hwfk_n_full, g_hwfk_n_basic, g_hwfk_n_kept, g_hwfk_n_refused;

static const int HWFK_CELL[HWFK_NROLE][2] = { {0, 0}, {1, 0}, {-1, 0}, {2, 0}, {0, -1}, {1, -1}, {0, 1}, {1, 1},
                                              {0, 0}, {1, 0} };

static void hwfork_line(const char *path, const char *line) {
    long r, p;
    if (sscanf(line + 5, "%ld %ld", &r, &p) != 2 || r < 0 || r >= HWFK_NROLE || p <= 0 || p > 0xffff) {
        logf("### hwfork: %s: bad line '%s'", path, line);
        return;
    }
    if (!g_hwfk_tab[r]) g_hwfk_n++;
    g_hwfk_tab[r] = (WORD)p;
}

/* role of an HWFORK piece, -1 = not one */
static int hwfork_role(WORD id) {
    int r;
    for (r = 0; r < HWFK_NROLE; r++)
        if (g_hwfk_tab[r] && g_hwfk_tab[r] == id) return r;
    return -1;
}

static void hwfork_at(int X0, int Z0, int k, int a, int c, int *x, int *z) {
    int i, t;
    for (i = 0; i < k; i++) { t = a; a = -c - 1; c = t; }
    *x = X0 + a; *z = Z0 + c;
}

static DWORD hwfork_rd(HwyPass *hp, int X0, int Z0, int k, int a, int c) {
    int x, z;
    hwfork_at(X0, Z0, k, a, c, &x, &z);
    return hwy_rd(hp, x, z);
}

/* the stock diagonal full cell of family A (Lm, Cl: 15106 at even k) or B (Rm, Cr: 11224 at even k), state 0 or 2 */
static int hwfork_diag_full(DWORD v, int famB, int k) {
    WORD want = ((k & 1) ^ famB) ? 11224 : 15106;
    return v && hwy_id(v) == want && (hwy_st(v) & 1) == 0;
}

/* cell of role r holds its stock piece (or 15149), or one of this block's pieces for that cell at state k */
static int hwfork_ok(DWORD v, int r, int k) {
    int pr;
    if (!v) return 0;
    pr = hwfork_role(hwy_id(v));
    if (pr >= 0)
        return HWFK_CELL[pr][0] == HWFK_CELL[r][0] && HWFK_CELL[pr][1] == HWFK_CELL[r][1] && hwy_st(v) == k;
    switch (r) {
    case 0: case 1: return hwy_id(v) == 15149;
    case 2: case 4: return hwfork_diag_full(v, 0, k);
    case 3: case 5: return hwfork_diag_full(v, 1, k);
    case 6: case 7: {
        static const WORD fid[4] = { 15051, 73, 15051, 73 };
        static const BYTE fst[4] = { 0, 2, 2, 0 };
        return hwy_id(v) == fid[k] && hwy_st(v) == fst[k];
    }
    }
    return 0;
}

/* -> 0 no fork-T here, else 4 | 1 (stem -> W built) | 2 (E -> stem built); *why = what refused a shape that holds
   (NULL: the shape does not hold) */
static int hwfork_match(HwyPass *hp, int X0, int Z0, int k, const char **why) {
    static const WORD hl_id[4] = { 15052, 11223, 15052, 11223 }, hr_id[4] = { 11223, 15052, 11223, 15052 };
    static const BYTE hl_st[4] = { 2, 0, 0, 2 }, hr_st[4] = { 0, 0, 2, 2 };
    static const int any[8][2] = { {0, -2}, {1, -2}, {-2, 0}, {3, 0}, {-1, 1}, {0, 1}, {1, 1}, {2, 1} };
    int r, j, nw, en;
    DWORD v;
    *why = NULL;
    for (r = 0; r < 6; r++)
        if (!hwfork_ok(hwfork_rd(hp, X0, Z0, k, HWFK_CELL[r][0], HWFK_CELL[r][1]), r, k)) return 0;
    v = hwfork_rd(hp, X0, Z0, k, -1, -1);
    if (!v || hwy_id(v) != hl_id[k] || hwy_st(v) != hl_st[k]) return 0;
    v = hwfork_rd(hp, X0, Z0, k, 2, -1);
    if (!v || hwy_id(v) != hr_id[k] || hwy_st(v) != hr_st[k]) return 0;
    for (j = 0; j < 8; j++)
        if (!hwfork_rd(hp, X0, Z0, k, any[j][0], any[j][1])) return 0;
    /* stem -> W needs F0 (P0 -> F0 -> the far row), E -> stem needs F1; each is built only where its far cell is the
       plain straight (an on-ramp joining the far row there has no piece of ours) */
    nw = hwfork_ok(hwfork_rd(hp, X0, Z0, k, 0, 1), 6, k) && g_hwfk_tab[0] && g_hwfk_tab[5] && g_hwfk_tab[6];
    en = hwfork_ok(hwfork_rd(hp, X0, Z0, k, 1, 1), 7, k) && g_hwfk_tab[1] && g_hwfk_tab[4] && g_hwfk_tab[7];
    if (!g_hwfk_tab[2] || !g_hwfk_tab[3] || (!nw && !g_hwfk_tab[8]) || (!en && !g_hwfk_tab[9])) return 0;
    for (r = 0; r < 8; r++) {
        int x, z, pos[3];
        if ((r == 5 || r == 6) && !nw) continue;
        if ((r == 4 || r == 7) && !en) continue;
        hwfork_at(X0, Z0, k, HWFK_CELL[r][0], HWFK_CELL[r][1], &x, &z);
        if (hwy_claimed(x, z)) { *why = "a cell is another block's"; return 0; }
        pos[0] = x << 8; pos[1] = z << 8; pos[2] = 0;
        if (!((PFN_HwyPos)(g_rb_m + 0x16ccd))(hp->mgr, 0, pos)) { *why = "sloped ground"; return 0; }
    }
    return 4 | (nw ? 1 : 0) | (en ? 2 : 0);
}

static int hwfork_put(HwyPass *hp, int X0, int Z0, int k, int m, int *written) {
    int roles[8], nr = 0, i, n = 0, x, z, res;
    roles[nr++] = 2; roles[nr++] = 3;                      /* Lm, Rm: the through lanes */
    if (m & 1) { roles[nr++] = 0; roles[nr++] = 5; roles[nr++] = 6; } else roles[nr++] = 8;   /* P0 + Cr + F0 | P0b */
    if (m & 2) { roles[nr++] = 1; roles[nr++] = 4; roles[nr++] = 7; } else roles[nr++] = 9;   /* P1 + Cl + F1 | P1b */
    *written = 0;
    for (i = 0; i < nr; i++) {
        int r = roles[i];
        hwfork_at(X0, Z0, k, HWFK_CELL[r][0], HWFK_CELL[r][1], &x, &z);
        res = hwy_put(hp, x, z, g_hwfk_tab[r], k);
        if (res >= 0) n++;
        if (res > 0) (*written)++;
    }
    return n;
}

static void hwfork_run(HwyPass *hp) {
    static int done[64][3];                        /* anchors handled in this pass: X0, Z0, k */
    int ndone = 0, x, z, k, r, j;
    if (!g_hwfk_n || env_off("SC3NETMOD_HWFORK")) return;
    for (z = hp->z0 + 1; z < hp->z1; z++)
        for (x = hp->x0 + 1; x < hp->x1; x++) {
            DWORD v = hwy_at(hp, x, z);
            WORD id;
            if (!v || hwy_claimed(x, z)) continue;
            id = hwy_id(v);
            if (id != 15149 && hwfork_role(id) < 0) continue;
            for (k = 0; k < 4; k++)
                for (r = 0; r < 8; r++) {                  /* the seed as each footprint cell (P roles 8 / 9 = 0 / 1) */
                    int tx, tz, X0, Z0, n, w, m;
                    const char *why;
                    if (id == 15149 && r > 1) break;
                    hwfork_at(0, 0, k, HWFK_CELL[r][0], HWFK_CELL[r][1], &tx, &tz);
                    X0 = x - tx; Z0 = z - tz;
                    for (j = 0; j < ndone; j++)
                        if (done[j][0] == X0 && done[j][1] == Z0 && done[j][2] == k) break;
                    if (j < ndone) continue;
                    m = hwfork_match(hp, X0, Z0, k, &why);
                    if (!m) {
                        if (why) {
                            InterlockedIncrement(&g_hwfk_n_refused);
                            logf("hwfork: %s: fork T at (%d,%d) turn %d refused: %s", hp->who, X0, Z0, k, why);
                            if (ndone < 64) { done[ndone][0] = X0; done[ndone][1] = Z0; done[ndone][2] = k; ndone++; }
                        }
                        continue;
                    }
                    if (ndone < 64) { done[ndone][0] = X0; done[ndone][1] = Z0; done[ndone][2] = k; ndone++; }
                    n = hwfork_put(hp, X0, Z0, k, m, &w);
                    if (w) {
                        InterlockedIncrement((m & 3) == 3 ? &g_hwfk_n_full : &g_hwfk_n_basic);
                        logf("hwfork: %s: fork T at (%d,%d) turn %d (stem->W %s, E->stem %s): %d cells written, %d kept",
                             hp->who, X0, Z0, k, (m & 1) ? "yes" : "no", (m & 2) ? "yes" : "no", w, n - w);
                    } else InterlockedIncrement(&g_hwfk_n_kept);
                }
        }
}

static void hwfork_stats(void) {
    static LONG last;
    LONG n = g_hwfk_n_full + g_hwfk_n_basic + g_hwfk_n_kept + g_hwfk_n_refused;
    if (!g_hwfk_n || n == last) return;
    last = n;
    logf("stats: hwfork fork T built full=%ld, basic=%ld, kept=%ld, refused=%ld", g_hwfk_n_full, g_hwfk_n_basic,
         g_hwfk_n_kept, g_hwfk_n_refused);
}
