/* sc3netmod_forcerows.c - FORCEROWS: every row of a forced multi-row drag planned before row 1 is built (round 3,
 * 2026-12-06, stream forcetunnel). #included by sc3netmod.c AFTER sc3netmod_forcetunnel.c and sc3netmod_forcebridge.c
 * (it calls both blocks' statics). Off: SC3NETMOD_FORCEROWS=0 (the export answers "build as before": round 2, rows
 * planned one by one, a refused later row leaves the earlier rows built).
 *
 * Owner request 2026-12-06: when a later forced Avenue row is refused, the earlier rows stayed built. Now the road tool
 * panel (stream roadmenu, sc3resize.dll, its road build wrapper on manager vt+0x94) calls, before its row loop:
 *
 *   int sc3_force_span_rows(void *mgr, int net, int nrows, const DWORD *pts, const int *rb, const int *re, LONG cell_cost)
 *
 *   mgr = the network manager (vtable 0x1002c7bc), net = 1 road / 2 rail, pts = the path's 12-byte points
 *   {x << 8, z << 8, y}; row k = points rb[k] .. re[k]-1, in build order; cell_cost = the road price per cell
 *   (path +0x94). Called after sc3_force_span_batch(1) / sc3_force_bridge_batch(1), before row 1.
 *   1 = build the rows as before (not a forced mode, a multiplayer session, or every row planned and accepted);
 *   0 = build NOTHING (a row was refused: one reason, posted to the game window and shown after the Apply; or the
 *       player said No). Nothing has been moved or charged.
 *
 * Mode 1 (force tunnel): ftr_plan_rows (sc3netmod_forcetunnel.c) plans each row with the same rule as a single drag,
 *   later rows on the terrain the earlier planned rows leave, at the first row's level; one question with the total of
 *   all rows; each row's vt+0xf0 then builds its stored plan.
 * Mode 2 (force bridge): fbr_check_rows below runs fb_prepare's refusal tests (sc3netmod_forcebridge.c) on every row's
 *   points: straight and >= FB_MINCELLS cells (else that row is a stock road), band cells free (fb_blocked, or kept for
 *   an under-crossing by fbx_keep), and the edge / ridge height test for the first forced row and for any row that will
 *   not reuse its deck (same axis and span, line within 3: fb_prepare's batch reuse). The stock builder's own refusals
 *   (approach builder 0x285) and FB_R_COLUMN / FB_R_UNDER (need the Bridges record) are not predicted: on row 2+ they
 *   still stop the later rows only (logged).
 */

static int g_frows_on = -1;
static volatile LONG g_frows_n_calls, g_frows_n_ok, g_frows_n_refused;

/* mode 2: 1 = every row passes the forced-bridge tests (or is not a forced bridge), 0 = refused (fb_refuse called) */
static int fbr_check_rows(BYTE *mgr, int net, int nrows, const DWORD *pts, const int *rb, const int *re) {
    int k, first = 0, f_axis = 0, f_fixed = 0, f_lo = 0, f_hi = 0, res = 1;
    int nfr = 0, same = 1, l0 = 1 << 30, l1 = -(1 << 30), d_lo = 0, d_hi = 0;   /* stream lowbank: rows for fb_level_batch */
    BYTE surf = 0, f_surf = 0;                    /* deck surfaces: this row, the first row (FBPIPES, forcebridge r3) */
    int s_axis = g_fb_axis, s_fixed = g_fb_fixed, s_lo = g_fb_lo, s_hi = g_fb_hi, s_nunder = g_fb_nunder;
    if (!g_fb_armed || (net != 1 && net != 2) || force_span_mp_off()) return 1;
    for (k = 0; k < nrows && res; k++) {
        const DWORD *p = pts + 3 * rb[k];
        int cnt = re[k] - rb[k], i, sx = 1, sz = 1, x0, z0, lo = 1 << 30, hi = -(1 << 30), reuse;
        if (cnt <= 0) continue;
        x0 = (int)p[0] >> 8; z0 = (int)p[1] >> 8;
        for (i = 0; i < cnt; i++) {
            int x = (int)p[3 * i] >> 8, z = (int)p[3 * i + 1] >> 8;
            if (x != x0) sx = 0;
            if (z != z0) sz = 0;
        }
        if (!(sx ^ sz) || cnt < FB_MINCELLS) { logf("forcerows: bridge row %d of %d: %d cell(s), not forced (stock road)", k + 1, nrows, cnt); continue; }
        g_fb_axis = sz ? 0 : 1; g_fb_fixed = sz ? z0 : x0;
        for (i = 0; i < cnt; i++) {
            int v = g_fb_axis ? (int)p[3 * i + 1] >> 8 : (int)p[3 * i] >> 8;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        if (hi - lo + 1 != cnt) { logf("forcerows: bridge row %d of %d: not contiguous, not forced", k + 1, nrows); continue; }
        g_fb_lo = lo + FB_APPROACH; g_fb_hi = hi - FB_APPROACH;
        g_fb_nunder = 0;
        for (i = g_fb_lo; i <= g_fb_hi; i++) {
            int cell[3], x = g_fb_axis ? g_fb_fixed : i, z = g_fb_axis ? i : g_fb_fixed;
            cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
            if (fb_blocked(*(void **)(mgr + 0x3c), cell) && !fbx_keep(mgr, x, z, net)) {
                logf("forcerows: bridge row %d of %d refused before row 1: nothing built", k + 1, nrows);
                fb_refuse(mgr, FB_R_OCCUPIED, "cell (%d,%d) under the span holds a surface occupant (not major type 5)", x, z);
                res = 0;
                break;
            }
        }
        if (!res) break;
        reuse = first && f_axis == g_fb_axis && f_lo == g_fb_lo && f_hi == g_fb_hi && g_fb_fixed >= f_fixed - 3 && g_fb_fixed <= f_fixed + 3;
        if (!reuse) {
            int ea = fb_vmin(mgr, lo, lo + FB_APPROACH - 1), eb = fb_vmin(mgr, hi - FB_APPROACH + 1, hi);
            int bmax = fb_vmax(mgr, g_fb_lo, g_fb_hi + 1), hiend, sv;
            if (ea < 0 || eb < 0 || bmax < 0) {
                logf("forcerows: bridge row %d of %d refused before row 1: nothing built", k + 1, nrows);
                fb_refuse(mgr, FB_R_EDGE, "a cell of the drag is outside the map", 0, 0);
                res = 0;
                break;
            }
            sv = fb_deck_rule(mgr, ea, eb, &hiend);   /* stream lowbank FBWATER: the same deck / ridge rule as fb_prepare */
            if (bmax > hiend) {
                logf("forcerows: bridge row %d of %d refused before row 1: nothing built", k + 1, nrows);
                fb_refuse(mgr, FB_R_RIDGE, "the ground under the span (%d) is higher than both ends (%d): a ridge, not a "
                          "valley (Force tunnel)", bmax, hiend);
                res = 0;
                break;
            }
            surf = (BYTE)sv;
        }
        if (!first) f_surf = surf;
        /* stream forcebridge round 3, FBPIPES: the stock builder's approach earthworks on this row (pipes, subway or
           an occupant beside an approach), with this row's deck surface (the first row's when it reuses that deck) */
        if (fb_pipes_row(mgr, (DWORD)net, lo, hi, reuse ? f_surf : surf, k + 1, nrows)) { res = 0; break; }
        if (!first) { first = 1; f_axis = g_fb_axis; f_fixed = g_fb_fixed; f_lo = g_fb_lo; f_hi = g_fb_hi; d_lo = lo; d_hi = hi; }
        else if (!reuse || lo != d_lo || hi != d_hi) same = 0;
        nfr++;
        if (g_fb_fixed < l0) l0 = g_fb_fixed;
        if (g_fb_fixed + 1 > l1) l1 = g_fb_fixed + 1;
        logf("forcerows: bridge row %d of %d passes (%s %d, span %d..%d%s)", k + 1, nrows, g_fb_axis ? "x =" : "z =", g_fb_fixed,
             g_fb_lo, g_fb_hi, reuse ? ", reuses the first row's deck" : "");
    }
    if (res && nfr >= 2 && same && fb_level_batch(mgr, (DWORD)net, f_axis, d_lo, d_hi, l0, l1)) res = 0;   /* FBWATER c */
    if (!res && g_fb_batch) {   /* what fb_refuse_row records: if the rows are built anyway (an older caller), they are skipped */
        g_fb_plan.on = 1; g_fb_plan.refused = 1; g_fb_plan.axis = g_fb_axis; g_fb_plan.fixed = g_fb_fixed;
        g_fb_plan.lo = g_fb_lo; g_fb_plan.hi = g_fb_hi;
    }
    g_fb_axis = s_axis; g_fb_fixed = s_fixed; g_fb_lo = s_lo; g_fb_hi = s_hi; g_fb_nunder = s_nunder;
    return res;
}

/* AVUNDER (stream avunder, round 2026-12-10 follow-up; switch SC3NETMOD_AVUNDER, sc3netmod_bv.c). Mode 0 (a plain
   Avenue / Boulevard drag from the Road panel): the rows are built one by one through slot +0xf0, so a row that met a
   bridge column was refused (r_pier) while the other rows were built (underbridge2 RESULTS 7), and a row's crossing could
   be refused for its look or height after the first row stood. Now every row's UNDER checks (fbx_check: columns, look,
   one deck height, a drop within UBADJ) run dry before row 1, later rows on the ground the earlier rows' cut / fill
   leave; one refusal = nothing built, the reason shown (fb_refuse). The panel's row count also picks the crossing drop
   (avu_rows_want). */
static int avu_plan_rows(BYTE *mgr, int net, int nrows, const DWORD *pts, const int *rb, const int *re) {
    FbxD deck[FB_UNDERMAX];
    FbxM moved[4 * FB_UNDERMAX + 8];
    int k, ok = 1, nd = 0, nm = 0, any = 0;
    /* MPUNDER: in a session the recording PC plans dry too (a refusal shows there and nothing is sent); sc3mp's apply
       plans again on every PC, on the city of that boundary */
    if (!g_fbx_on || (net != 1 && net != 2) || !avu_mp_ok() || !avund_on()) return 1;
    fbx_build();
    g_fbx_dry = 1; g_fbx_nvo = 0;
    __try {
        for (k = 0; k < nrows && ok; k++) {
            if (re[k] <= rb[k]) continue;
            ok = fbx_check(mgr, (DWORD)net, (DWORD *)pts + 3 * rb[k], (DWORD)(re[k] - rb[k]), deck, &nd, moved, &nm,
                           (int)(sizeof(moved) / sizeof(moved[0])));
            if (nd) any = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("### avunder: fault 0x%08lX planning %d rows: built as before", GetExceptionCode(), nrows);
        ok = 1;
    }
    g_fbx_dry = 0; g_fbx_nvo = 0;
    if (any || !ok) {
        InterlockedIncrement(ok ? &g_avu_n_plan : &g_avu_n_plan_ref);
        logf("avunder: %d rows across a bridge: %s", nrows, ok ? "every row passes, build the rows" :
             "a row is refused before row 1, NOTHING built");
    }
    return ok;
}

__declspec(dllexport) int __cdecl sc3_force_span_rows(void *mgr, int net, int nrows, const DWORD *pts, const int *rb,
                                                      const int *re, LONG cell_cost) {
    int mode, r = 1, k, total = 0;
    if (!mgr || !pts || !rb || !re || nrows < 2) return 1;
    InterlockedExchange(&g_avu_rows, avund_on() ? nrows : 0);              /* AVUNDER: cleared by sc3_force_bridge_batch(0) */
    if (sc3_force_span_get() == 0) return avu_plan_rows((BYTE *)mgr, net, nrows, pts, rb, re);   /* AVUNDER */
    if (g_frows_on < 0) g_frows_on = !env_off("SC3NETMOD_FORCEROWS");
    if (!g_frows_on) return 1;
    mode = sc3_force_span_get();
    if (mode != 1 && mode != 2) return 1;
    InterlockedIncrement(&g_frows_n_calls);
    for (k = 0; k < nrows; k++) if (re[k] > rb[k]) total += re[k] - rb[k];
    __try {
        if (mode == 1) r = ftr_plan_rows(mgr, net, nrows, pts, rb, re, cell_cost) != 0;
        else r = fbr_check_rows((BYTE *)mgr, net, nrows, pts, rb, re);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("### forcerows: fault 0x%08lX planning %d rows: built as before", GetExceptionCode(), nrows);
        g_ftr_planning = 0;
        r = 1;
    }
    InterlockedIncrement(r ? &g_frows_n_ok : &g_frows_n_refused);
    logf("forcerows: mode %d, net %d, %d rows, %d points: %s", mode, net, nrows, total, r ? "build the rows" : "BUILD NOTHING");
    return r;
}
