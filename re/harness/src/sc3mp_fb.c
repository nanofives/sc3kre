/* sc3mp_fb.c - sc3mp.dll part "feedback" (stream mpfeedback, 2026-12-04; owner order item 3, MP_DESIGN "after mpturn":
 * "smooth tool feedback (placeholder at once, terrain drags against stale ground)").
 *
 * In a session the local mayor's action is swallowed at its commit call (sc3mp_cmd.c) and applied at the turn boundary
 * two turns later on every PC (330-500 ms at speed 4, seconds at speed 1). Until then the city shows nothing. This part
 * shows the action at once, WITHOUT touching sim state (the boundary hash must stay equal):
 *
 *  1. PLACEHOLDER. Every record this PC sends becomes a pending entry with the cells it will change (zone / demolish rect,
 *     network cells, building footprint, terrain stroke cells, trees, mod actions with a cell). The cells are drawn in
 *     the game's own cell highlighter, the grid the tools draw their previews with (re/analysis/PLACEHINTS.md, memory
 *     project-ghosttiles-highlighter-push): cISC3WinCityView::GetCellCursorMap (city view vt+0x8c, SIMSPR 0x1004abc0),
 *     vtable SIMSPR 0x10067a5c, one byte per cell in the grid object +0x6c (vt+0x34 get, vt+0x3c set (x, z, &byte)),
 *     low nibble 1 = the tool colour (+0x2c, 0x23 light blue for every stock tool) [CONFIRMED @ SIMSPR 0x1004adcd]. The
 *     terrain under the cell and a building standing on it take that colour. vt+0x58 (rect6) repaints; the dirty rect
 *     +0x50 is put back after it (GHOSTFIX keep=1, sc3resize_stationwarn.c hl_push), so the tools' clear never wipes
 *     cells it did not draw and the marks never strand the tools' cells.
 *     Rules that keep the highlighter safe for the tools and the sim:
 *       - a cell is marked only where its low nibble is 0 (never over a tool's own preview cell);
 *       - a mark is taken back only where the low nibble is still 1 AND the cell is outside the tools' live rect +0x50
 *         (a road drag in progress over a pending cell keeps the nibble the drag set: the network commit reads the
 *         nibbles of its own path cells, SIMNTWRK 0x10014a23 through the getter vt+0x30, and net_apply sets those from
 *         the record anyway);
 *       - game thread only (the 250 ms session tick and right after a record is made / applied).
 *     The highlighter is view state: it is not saved and no sim code reads it (only tools and their commits do).
 *
 *  2. PENDING MONEY. Each entry keeps the cost the tool showed when the player clicked (the selection handler's cost
 *     +0x34 that CheckBudget compares with the funds [CONFIRMED @ SIMDIRT 0x1001c243], the network drag's cost argument,
 *     the stroke's sum of step costs). While entries are pending, cISC3BudgetLayer::GetTotalFunds (budget vt+0x10)
 *     returns funds minus that sum, but ONLY to two kinds of callers, found by return address:
 *       - the control bar's funds field (SIMUI 0x10026d43..0x10026e40: GetTotalFunds, money formatter, draw field 5,
 *         red when negative), so the HUD shows the money the player will have;
 *       - the four copies of cSLCityViewSelectionHandler::CheckBudget (SIMDIRT 0x1001c243, SIMGEOM 0x100214b8,
 *         SIMNTWRK 0x100259b8, SIMRCI 0x1003f621, 55 bytes each), so a tool refuses ("not enough money", red preview)
 *         what the player cannot pay once the queued actions are paid.
 *     Every other caller (the sim thread, sc3mp's own apply, windows, advisors) gets the real value, so nothing a peer
 *     computes depends on this PC's queue. A change of the pending sum posts the funds message 0x229a8a90 (the one
 *     WithdrawFunds posts, SIMMISC 0x10008946) through the message server; its only listener is the SIMUI control bar
 *     (registered in SIMUI 0x10024a96, handled in DoMessage 0x100249fa), which redraws the field.
 *
 *  An entry leaves when this PC applies the record it came from (FIFO: one player's records come back in the order they
 *  were sent; the host stamps the player id into seq's top byte, sc3mp_turn.c host_take_cmd), when the session ends, or
 *  after 30 s (a record that never came back, e.g. a dropped connection).
 *
 * Switches: SC3MP_FB=0 no placeholder and no pending money; SC3MP_FB_MARK=0 / SC3MP_FB_FUNDS=0 one of the two.
 */
#include "sc3mp_int.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* sc3mp_cmd.c */
BYTE *cmd_cur_tool(void);
int   cmd_fb_applying(void);
DWORD cmd_fb_game_tid(void);
int   cmd_fb_session(void);

typedef DWORD (__fastcall *FTC0)(void *, void *);
typedef DWORD (__fastcall *FTC1)(void *, void *, DWORD);
typedef DWORD (__fastcall *FTC3)(void *, void *, DWORD, DWORD, DWORD);

static int g_fb = 1, g_fb_mark = 1, g_fb_funds = 1, g_fb_inited;
static void fb_init(void) {
    char v[16];
    if (g_fb_inited) return;
    g_fb_inited = 1;
    if (GetEnvironmentVariableA("SC3MP_FB", v, sizeof(v))) g_fb = atoi(v);
    if (GetEnvironmentVariableA("SC3MP_FB_MARK", v, sizeof(v))) g_fb_mark = atoi(v);
    if (GetEnvironmentVariableA("SC3MP_FB_FUNDS", v, sizeof(v))) g_fb_funds = atoi(v);
    if (!g_fb) g_fb_mark = g_fb_funds = 0;
    mp_log("FB> feedback: placeholder %s, pending money %s (SC3MP_FB / _MARK / _FUNDS)", g_fb_mark ? "on" : "off", g_fb_funds ? "on" : "off");
}
static void *fslot(void *obj, unsigned off) {
    void **vt;
    if (!obj || IsBadReadPtr(obj, 4)) return NULL;
    vt = *(void ***)obj;
    if (!vt || IsBadReadPtr(vt, off + 4)) return NULL;
    return vt[off / 4];
}

/* ------------------------------------------------------------------ pending entries */
#define FB_MAXE 256
#define FB_MAXR 16384
typedef struct { DWORD t; LONG cost; int r0, nr; WORD cls; } FbEnt;
static FbEnt g_e[FB_MAXE];
static int   g_ne;
static short g_r[FB_MAXR][4];      /* x0, z0, x1, z1 inclusive cells */
static int   g_nr;
static LONG  g_cost_sum, g_cost_shown = -1;
static int   g_dirty;              /* marks to redo */
static int   g_cur_r0;             /* first rect of the entry being built (cells merge only within it) */

static void add_rect(LONG x0, LONG z0, LONG x1, LONG z1) {
    LONG t;
    if (x1 < x0) { t = x0; x0 = x1; x1 = t; }
    if (z1 < z0) { t = z0; z0 = z1; z1 = t; }
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > 4095) x1 = 4095;
    if (z1 > 4095) z1 = 4095;
    if (x1 < x0 || z1 < z0 || g_nr >= FB_MAXR) return;
    /* a cell next to the previous one on the same row / column extends it (network and stroke cells) */
    if (g_nr > g_cur_r0) {
        short *p = g_r[g_nr - 1];
        if (x0 == x1 && z0 == z1 && p[0] == p[2] && p[0] == x0 && (z0 == p[3] + 1 || z0 == p[1] - 1)) {
            if (z0 > p[3]) p[3] = (short)z0; else p[1] = (short)z0;
            return;
        }
        if (x0 == x1 && z0 == z1 && p[1] == p[3] && p[1] == z0 && (x0 == p[2] + 1 || x0 == p[0] - 1)) {
            if (x0 > p[2]) p[2] = (short)x0; else p[0] = (short)x0;
            return;
        }
    }
    g_r[g_nr][0] = (short)x0; g_r[g_nr][1] = (short)z0; g_r[g_nr][2] = (short)x1; g_r[g_nr][3] = (short)z1;
    g_nr++;
}
static LONG rd(const BYTE *p) { LONG v; memcpy(&v, p, 4); return v; }
/* a rect6 of vertices / cells (x0<<8, z0<<8, y, x1<<8, z1<<8, y) */
static void add_rect6(const BYTE *p, int exclusive) {
    LONG x0 = rd(p) >> 8, z0 = rd(p + 4) >> 8, x1 = rd(p + 12) >> 8, z1 = rd(p + 16) >> 8;
    if (rd(p + 12) == 0x7fffffff) { x1 = x0; z1 = z0; }
    else if (exclusive) { if (x1 > x0) x1--; if (z1 > z0) z1--; }
    add_rect(x0, z0, x1, z1);
}

/* building tool footprint: width-1 / depth-1 at tool +0x116 / +0x117 (SIMGEOM 0x1000968b) */
static int bld_tool_size(BYTE *t, int *w, int *d) {
    static const DWORD bvt[4] = { 0x29504, 0x295e4, 0x2968c, 0x29734 };
    HMODULE geom = GetModuleHandleA("SIMGEOM.DLL");
    int i;
    if (!t || !geom || IsBadReadPtr(t, 0x118)) return 0;
    for (i = 0; i < 4; i++) if (*(DWORD *)t == (DWORD)geom + bvt[i]) { *w = t[0x116]; *d = t[0x117]; return 1; }
    return 0;
}

static void pop_first(void);
/* sc3mp_cmd.c: this PC sent a record (rec = the 12-byte header + body); cost = what the tool showed */
void fb_push(const BYTE *rec, DWORD len, LONG cost) {
    int cls = *(const WORD *)rec;
    const BYTE *b = rec + 12;
    DWORD blen = len - 12;
    FbEnt *e;
    fb_init();
    if (!g_fb) return;
    if (g_ne >= FB_MAXE) pop_first();   /* full: drop the oldest */
    e = &g_e[g_ne];
    memset(e, 0, sizeof(*e));
    e->t = GetTickCount(); e->cls = (WORD)cls; e->cost = cost > 0 ? cost : 0; e->r0 = g_nr;
    g_cur_r0 = g_nr;
    g_ne++;
    switch (cls) {
    case 1: if (blen >= 28) add_rect6(b + 4, 0); break;                     /* zone: inclusive corners */
    case 2: if (blen >= 28) add_rect6(b + 4, 0); break;                     /* demolish */
    case 3: if (blen >= 22) {                                               /* net: the cells */
        WORD n = *(const WORD *)(b + 20), k;
        for (k = 0; k < n && 22 + (DWORD)(k + 1) * 13 <= blen; k++) { LONG x = rd(b + 22 + 13 * k), z = rd(b + 26 + 13 * k); add_rect(x, z, x, z); }
        break; }
    case 32: if (blen >= 5) {                                               /* mpforce netrows: every row's cells */
        DWORD at = 5;
        int r, nr = b[0];
        for (r = 0; r < nr && at + 2 <= blen; r++) {
            WORD l = *(const WORD *)(b + at), n, k;
            const BYTE *rb = b + at + 2;
            at += 2 + l;
            if (at > blen || l < 22) break;
            n = *(const WORD *)(rb + 20);
            for (k = 0; k < n && 22 + (DWORD)(k + 1) * 13 <= l; k++) { LONG x = rd(rb + 22 + 13 * k), z = rd(rb + 26 + 13 * k); add_rect(x, z, x, z); }
        }
        break; }
    case 4: if (blen >= 12) {                                               /* building: coord + the tool's footprint */
        LONG x = rd(b) >> 8, z = rd(b + 4) >> 8;
        int w = 0, d = 0;
        bld_tool_size(cmd_cur_tool(), &w, &d);
        add_rect(x, z, x + w, z + d);
        break; }
    case 5: if (blen >= 28) add_rect6(b + 4, 1); break;                     /* terrain clear */
    case 6: case 7: case 8: case 9: if (blen >= 24) add_rect6(b, 1); break; /* raise / lower / water / level bounds */
    case 10: if (blen >= 8) add_rect(rd(b), rd(b + 4), rd(b), rd(b + 4)); break;
    case 11: if (blen >= 8) add_rect(rd(b) >> 8, rd(b + 4) >> 8, rd(b) >> 8, rd(b + 4) >> 8); break;
    case 22: if (blen >= 8) add_rect(rd(b), rd(b + 4), rd(b), rd(b + 4)); break;           /* landfill */
    case 25: if (blen >= 11) add_rect(rd(b + 3), rd(b + 7), rd(b + 3) + 1, rd(b + 7) + 1); break;   /* template anchor */
    case 27: if (blen >= 11) {                                              /* stroke: u8 cls, u32 idx, u32 press, u16 n, n x step */
        WORD n = *(const WORD *)(b + 9), k;
        if (b[0] == 8) {   /* mpactions water: {rect6 bounds, rect6 margin, i32 om} */
            for (k = 0; k < n && 11 + (DWORD)(k + 1) * 52 <= blen; k++) add_rect6(b + 11 + 52 * k, 1);
        } else if (b[0] == 9) {   /* mpactions level: {i16 px, i16 pz, rect6 bounds} */
            for (k = 0; k < n && 11 + (DWORD)(k + 1) * 28 <= blen; k++) add_rect6(b + 15 + 28 * k, 1);
        } else for (k = 0; k < n && 11 + (DWORD)(k + 1) * 4 <= blen; k++) {   /* raise / lower: {i16 x, i16 z} */
            short x = *(const short *)(b + 11 + 4 * k), z = *(const short *)(b + 13 + 4 * k);
            add_rect(x, z, x, z);
        }
        break; }
    }
    e->nr = g_nr - e->r0;
    g_cost_sum += e->cost;
    g_dirty = 1;
}
static void pop_first(void) {
    int nr;
    if (!g_ne) return;
    nr = g_e[0].nr;
    g_cost_sum -= g_e[0].cost;
    if (nr) {
        int i;
        memmove(&g_r[0], &g_r[nr], (g_nr - nr) * sizeof(g_r[0]));
        g_nr -= nr;
        for (i = 1; i < g_ne; i++) g_e[i].r0 -= nr;
    }
    memmove(&g_e[0], &g_e[1], (g_ne - 1) * sizeof(FbEnt));
    g_ne--;
    g_dirty = 1;
}
/* sc3mp_cmd.c cmd_apply: a record of player `player` was applied; this PC's own leave the queue in order */
void fb_applied(int player, int mine, int cls) {
    if (!g_fb || player != mine || mine < 0 || !g_ne) return;
    if (g_e[0].cls != cls) {
        static int nlog;
        if (nlog++ < 8) mp_log("FB> applied %s, the oldest pending entry is %s: order differs, dropped anyway",
                               cmd_class_name(cls), cmd_class_name(g_e[0].cls));
    }
    pop_first();
}
LONG fb_pending_cost(void) { return g_fb_funds ? g_cost_sum : 0; }
int  fb_pending_count(void) { return g_ne; }
void fb_clear(void) {
    if (g_ne) mp_log("FB> %d pending entr%s cleared", g_ne, g_ne == 1 ? "y" : "ies");
    g_ne = 0; g_nr = 0; g_cost_sum = 0;
    g_dirty = 1;
}

/* ------------------------------------------------------------------ highlighter marks (game thread) */
static BYTE *g_hl;                 /* the highlighter the marks were made in */
static int   g_mx, g_mz;           /* map size in cells */
static BYTE *g_pm;                 /* painted by us: 1 */
static DWORD *g_wm, g_gen;         /* wanted at generation g_gen */
static int  *g_pl, g_npl, g_cpl;   /* painted cells, x * g_mz + z */

static BYTE *fb_view(void) {   /* SIMGEOM FUN_1001be16 -> city view, cISC3WinCityView vtable SIMSPR +0x67894 (sc3resize) */
    HMODULE geom = GetModuleHandleA("SIMGEOM.DLL"), spr = GetModuleHandleA("SIMSPR.DLL");
    BYTE *vw;
    if (!geom || !spr) return NULL;
    __try {
        vw = ((BYTE *(__cdecl *)(void))((BYTE *)geom + 0x1be16))();
        if (!vw || IsBadReadPtr(vw, 0x22c) || *(DWORD *)vw != (DWORD)spr + 0x67894) return NULL;
        return vw;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
BYTE *fb_view_c(void) { return fb_view(); }   /* mpactions test lines (camto) */
BYTE *fb_highlighter(void) {
    HMODULE spr = GetModuleHandleA("SIMSPR.DLL");
    BYTE *vw = fb_view(), *h;
    FTC0 f;
    if (!vw || !spr) return NULL;
    f = (FTC0)fslot(vw, 0x8c);   /* GetCellCursorMap */
    h = f ? (BYTE *)f(vw, NULL) : NULL;
    if (!h || IsBadReadPtr(h, 0x70) || *(DWORD *)h != (DWORD)spr + 0x67a5c) return NULL;
    return h;
}
/* cISC3CityView (vt+0x94 GetCurrentView) PerformPick vt+0x8c(x, y, coord&, 0): the cell under window point (x, y) */
int fb_pick(LONG x, LONG y, LONG *cx, LONG *cz) {
    BYTE *vw = fb_view(), *cv;
    FTC0 g;
    LONG c[3] = { 0x7fffffff, 0x7fffffff, 0x7fffffff };
    typedef DWORD (__fastcall *PK)(void *, void *, LONG, LONG, LONG *, DWORD);
    PK pk;
    if (!vw || !(g = (FTC0)fslot(vw, 0x94))) return 0;
    __try {
        DWORD r;
        cv = (BYTE *)g(vw, NULL);
        if (!cv || !(pk = (PK)fslot(cv, 0x8c))) return 0;
        r = pk(cv, NULL, x, y, c, 0) & 0xff;
        {   static int nlog;
            HMODULE spr = GetModuleHandleA("SIMSPR.DLL");
            if (nlog++ < 3) mp_log("FB> pick (%ld,%ld): view 0x%08lX vtable SIMSPR+0x%lX slot 0x8c SIMSPR+0x%lX -> %lu [%ld %ld %ld]", x, y,
                                   (DWORD)cv, *(DWORD *)cv - (DWORD)spr, (DWORD)pk - (DWORD)spr, r, c[0], c[1], c[2]); }
        if (!r) return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    *cx = c[0] >> 8; *cz = c[1] >> 8;
    return 1;
}
static void map_reset(void) {
    if (g_pm) { VirtualFree(g_pm, 0, MEM_RELEASE); g_pm = NULL; }
    if (g_wm) { VirtualFree(g_wm, 0, MEM_RELEASE); g_wm = NULL; }
    free(g_pl); g_pl = NULL; g_npl = g_cpl = 0;
    g_mx = g_mz = 0;
}
static int map_ready(BYTE *city) {
    BYTE *om;
    FTC0 fx, fz;
    int nx, nz;
    if (g_pm) return 1;
    om = city ? (BYTE *)((FTC0)fslot(city, 0x11c))(city, NULL) : NULL;
    if (!om || !(fx = (FTC0)fslot(om, 0x14)) || !(fz = (FTC0)fslot(om, 0x18))) return 0;
    nx = (int)fx(om, NULL); nz = (int)fz(om, NULL);
    if (nx <= 0 || nz <= 0 || nx > 4096 || nz > 4096) return 0;
    g_pm = (BYTE *)VirtualAlloc(NULL, (SIZE_T)nx * nz, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    g_wm = (DWORD *)VirtualAlloc(NULL, (SIZE_T)nx * nz * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_pm || !g_wm) { map_reset(); return 0; }
    g_mx = nx; g_mz = nz; g_gen = 0;
    return 1;
}
static void pl_add(int c) {
    if (g_npl >= g_cpl) {
        int nc = g_cpl ? g_cpl * 2 : 1024;
        int *p = (int *)realloc(g_pl, nc * sizeof(int));
        if (!p) return;
        g_pl = p; g_cpl = nc;
    }
    g_pl[g_npl++] = c;
}
/* repaint (GHOSTFIX keep = 1): push the rect, then put the tools' dirty rect +0x50 back */
static void hl_repaint(BYTE *hl, LONG x0, LONG z0, LONG x1, LONG z1) {
    LONG r[6], save[6];
    FTC1 push = (FTC1)fslot(hl, 0x58);
    if (!push || IsBadReadPtr(hl + 0x50, 0x18)) return;
    r[0] = x0 << 8; r[1] = z0 << 8; r[2] = 0; r[3] = x1 << 8; r[4] = z1 << 8; r[5] = 0;
    memcpy(save, hl + 0x50, sizeof(save));
    push(hl, NULL, (DWORD)r);
    memcpy(hl + 0x50, save, sizeof(save));
}
static void fb_marks(BYTE *city) {
    BYTE *hl, *g;
    FTC3 get, set;
    LONG bx0 = 0x7fffffff, bz0 = 0x7fffffff, bx1 = -1, bz1 = -1;
    LONG lx0, lz0, lx1, lz1;
    int i, live, ch = 0, painted = 0, freed = 0;
    if (!g_fb_mark) return;
    hl = fb_highlighter();
    if (hl != g_hl) {   /* a new view (load, resync): its grid starts empty */
        if (g_hl) mp_log("FB> highlighter 0x%08lX -> 0x%08lX: marks reset", (DWORD)g_hl, (DWORD)hl);
        map_reset();
        g_hl = hl;
    }
    if (!hl || !map_ready(city)) return;
    g = *(BYTE **)(hl + 0x6c);
    get = (FTC3)fslot(g, 0x34); set = (FTC3)fslot(g, 0x3c);
    if (!get || !set) return;
    live = !hl[0x25];   /* +0x50 holds live tool cells (0x1004b534 clears +0x25 on every set) */
    lx0 = *(LONG *)(hl + 0x50) >> 8; lz0 = *(LONG *)(hl + 0x54) >> 8; lx1 = *(LONG *)(hl + 0x5c) >> 8; lz1 = *(LONG *)(hl + 0x60) >> 8;
    g_gen++;
    if (!g_gen) { memset(g_wm, 0, (SIZE_T)g_mx * g_mz * 4); g_gen = 1; }
    __try {
        for (i = 0; i < g_nr; i++) {
            int x, z;
            for (x = g_r[i][0]; x <= g_r[i][2] && x < g_mx; x++) for (z = g_r[i][1]; z <= g_r[i][3] && z < g_mz; z++) {
                int c = x * g_mz + z;
                BYTE v = 0;
                g_wm[c] = g_gen;
                get(g, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
                if (v & 0x0f) continue;            /* ours already, or a tool's cell: leave it */
                /* 0: never drawn, or wiped since (a tool's clear over its rect, a tool change resets the grid) */
                v = (BYTE)((v & 0xf0) | 1);
                set(g, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
                if (!g_pm[c]) { g_pm[c] = 1; pl_add(c); }
                ch = 1; painted++;
                if (x < bx0) bx0 = x; if (z < bz0) bz0 = z; if (x > bx1) bx1 = x; if (z > bz1) bz1 = z;
            }
        }
        for (i = 0; i < g_npl;) {
            int c = g_pl[i], x = c / g_mz, z = c % g_mz;
            BYTE v = 0;
            if (g_wm[c] == g_gen) { i++; continue; }
            get(g, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
            if ((v & 0x0f) == 1) {
                if (live && x >= lx0 && x <= lx1 && z >= lz0 && z <= lz1) { i++; continue; }   /* the tool's rect: its clear takes it */
                v = (BYTE)(v & 0xf0);
                set(g, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
                ch = 1;
                if (x < bx0) bx0 = x; if (z < bz0) bz0 = z; if (x > bx1) bx1 = x; if (z > bz1) bz1 = z;
            }
            g_pm[c] = 0;
            g_pl[i] = g_pl[--g_npl];
            freed++;
        }
        if (ch) hl_repaint(hl, bx0, bz0, bx1, bz1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static int nf;
        if (nf++ < 3) mp_log("FB> marks threw 0x%08lX", GetExceptionCode());
    }
    if (painted || freed) {
        static int nlog;
        if (nlog++ < 60) mp_log("FB> marks: %d cell(s) drawn, %d taken back, %d pending entr%s, $%ld pending", painted, freed, g_ne,
                                g_ne == 1 ? "y" : "ies", g_cost_sum);
    }
}
/* the control bar's funds field: post the funds message it listens to (SIMUI 0x100249fa) */
static void fb_funds_refresh(void) {
    DWORD m[4];
    if (!g_fb_funds || g_cost_sum == g_cost_shown) return;
    g_cost_shown = g_cost_sum;
    m[0] = 0x229a8a90; m[1] = m[2] = m[3] = 0;
    mp_city_post4(m);
}
/* game thread: the 250 ms session tick, and right after a record is made or applied */
void fb_update(int post) {
    BYTE *city;
    fb_init();
    if (!g_fb) return;
    if (GetCurrentThreadId() != cmd_fb_game_tid() || cmd_fb_applying()) return;
    if (!cmd_fb_session() && g_ne) fb_clear();
    while (g_ne && GetTickCount() - g_e[0].t > 30000) {
        mp_log("FB> pending %s older than 30 s: dropped", cmd_class_name(g_e[0].cls));
        pop_first();
    }
    city = mp_city();
    if (!city) { if (g_pm) map_reset(); g_hl = NULL; return; }
    if (g_dirty || g_npl || g_nr) { fb_marks(city); g_dirty = 0; }
    if (post) fb_funds_refresh();
}

/* test line "pend": the queue and what the highlighter shows */
void fb_report(void) {
    int i, n = 0;
    BYTE *hl = fb_highlighter();
    for (i = 0; i < g_ne; i++) {
        char cells[160];
        int k, m = 0, on = 0, tot = 0;
        cells[0] = 0;
        for (k = 0; k < g_e[i].nr; k++) {   /* how many of its cells hold a mark in the highlighter now */
            short *r = g_r[g_e[i].r0 + k];
            int x, z;
            if (m < (int)sizeof(cells) - 24) m += _snprintf(cells + m, sizeof(cells) - m, " [%d,%d..%d,%d]", r[0], r[1], r[2], r[3]);
            for (x = r[0]; x <= r[2]; x++) for (z = r[1]; z <= r[3]; z++) {
                BYTE v = 0, *g = hl ? *(BYTE **)(hl + 0x6c) : NULL;
                FTC3 get = g ? (FTC3)fslot(g, 0x34) : NULL;
                tot++;
                if (get) { __try { get(g, NULL, (DWORD)x, (DWORD)z, (DWORD)&v); } __except (1) { v = 0; } }
                if (v & 0x0f) on++;
            }
        }
        if (n++ < 12) mp_log("FB> pending %d: %s, cost $%ld, cells%s: %d of %d marked now", i, cmd_class_name(g_e[i].cls),
                             g_e[i].cost, g_e[i].nr ? cells : " none", on, tot);
    }
    mp_log("FB> %d pending, $%ld pending, %d cell(s) drawn, highlighter 0x%08lX", g_ne, g_cost_sum, g_npl, (DWORD)hl);
}
