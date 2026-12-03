/* sc3mp_cmd.c - sc3mp.dll part "cmd" (stream mpturn, 2026-12-03). MP_DESIGN.md: record the local mayor's actions at
 * their commit calls, hold them for the turn, apply everyone's in the host's order.
 *
 * Reference: stream mpcmds (re/analysis/MP_COMMANDS.md, re/tools/mpcmds/mpcmd.js, verify/mpcmds/RESULTS.md). The record
 * is the commit call's arguments, taken at the innermost commit after the tool's own checks (a refused action makes no
 * commit call). Binary layout = MP_COMMANDS.md section 4:
 *     record = u16 cls | u16 len (bytes after this 12-byte header) | u32 seq | i32 day | body
 *
 * HOOKS. Every commit entry mpcmds proved is a virtual slot (checked against the PE files, 2026-12-03), so the hooks are
 * vtable slot patches made on the LIVE objects at the first session START (cmd_install), chained to whatever the slot
 * holds then (sc3undo / sc3resize may have wrapped some first: zone cell +0x3c, building Place +0x38..+0x44). The only
 * non-virtual one is the tax handler (SIMMISC 0x10023f42, one call site at 0x10021b34, patched as a call).
 * Outside a session the hooks pass every call straight through (g_mode 0).
 *
 * GATE (cmd_gate): a call is a player action to record when ALL hold: mode = record, the game thread, top level (no
 * hooked commit is running on this thread: one depth counter, so a demolish made inside a zone placement belongs to the
 * zone placement), not applying (cmd_apply sets g_applying). Then the call is SWALLOWED: the commit does not run, the hook
 * returns the tool's success value (1, cost 0), and the record goes to the turn engine (sc3mp_turn.c), which sends it to
 * the host; it comes back in the host's TURN list and is applied at that boundary on every PC, this one included.
 *
 * Classes (id = MP_COMMANDS section 4): zone 1, demolish 2, net 3, building 4, demolish_t 5, raise 6, lower 7, water 8,
 * level 9, zonecell 10 (only while the city view's tool is the water tool: other top-level zone-cell writers, e.g.
 * netmod's post-load pass, are automatic and run on every PC anyway), trees 11, ordinance 14, funding 15, bond 16, tax 17,
 * petition 18, autobudget 19, disasters_on 20, msg 21 (pause / resume / speed / disasters / dispatch / emergency).
 * Not recorded (pass through): withdraw / deposit at top level (mods only, MP_COMMANDS 3.1). Refused during a session
 * (return 0, nothing happens): 4-piece plops (building layer +0x48 PlaceMulti, MP_COMMANDS 3.3 static only).
 */
#include "sc3mp_int.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>

typedef DWORD (__fastcall *TC0)(void *, void *);
typedef DWORD (__fastcall *TC1)(void *, void *, DWORD);
typedef DWORD (__fastcall *TC2)(void *, void *, DWORD, DWORD);
typedef DWORD (__fastcall *TC3)(void *, void *, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *TC4)(void *, void *, DWORD, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *TC5)(void *, void *, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *TC7)(void *, void *, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *TC8)(void *, void *, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef float (__fastcall *TCF1)(void *, void *, DWORD);
typedef void  (__fastcall *TCVF)(void *, void *, float);

static volatile LONG g_mode;          /* CMD_PASS / CMD_RECORD / CMD_REFUSE */
static DWORD g_game_tid;
static int   g_depth;                 /* game thread: hooked commits running */
static int   g_applying;
static DWORD g_seq;
static int   g_installed;
static DWORD g_recorded, g_refused;

/* ------------------------------------------------------------------ small helpers */
static void *vslot(void *obj, unsigned off) {
    void **vt;
    if (!obj || IsBadReadPtr(obj, 4)) return NULL;
    vt = *(void ***)obj;
    if (!vt || IsBadReadPtr(vt, off + 4)) return NULL;
    return vt[off / 4];
}
static BYTE *cget(BYTE *city, unsigned off) {      /* city getter vt+off () -> object */
    TC0 f = (TC0)vslot(city, off);
    return f ? (BYTE *)f(city, NULL) : NULL;
}
static HMODULE M(const char *n) { return GetModuleHandleA(n); }
static DWORD VA(const char *mod, DWORD va) { HMODULE m = M(mod); return m ? (DWORD)m + (va - 0x10000000) : 0; }
static const char *modname(DWORD a, DWORD *rva) {
    static char buf[64];
    MEMORY_BASIC_INFORMATION mbi;
    char path[MAX_PATH], *s;
    *rva = a;
    if (!VirtualQuery((void *)a, &mbi, sizeof(mbi)) || !mbi.AllocationBase) return "?";
    if (!GetModuleFileNameA((HMODULE)mbi.AllocationBase, path, sizeof(path))) return "?";
    s = strrchr(path, '\\');
    lstrcpynA(buf, s ? s + 1 : path, sizeof(buf));
    *rva = a - (DWORD)mbi.AllocationBase;
    return buf;
}

/* ------------------------------------------------------------------ vtable hooks: one table, looked up by (vtable, slot) */
typedef struct { DWORD *vt; unsigned slot; void *orig; const char *what; } VHook;
static VHook g_vh[64];
static int g_nvh;
static void *orig_of(void *obj, unsigned slot) {
    DWORD *vt = *(DWORD **)obj;
    int i;
    for (i = 0; i < g_nvh; i++) if (g_vh[i].vt == vt && g_vh[i].slot == slot) return g_vh[i].orig;
    return NULL;
}
static int vhook(void *obj, unsigned slot, void *fn, const char *what) {
    DWORD *vt, old, rva;
    const char *mn;
    int i;
    if (!obj || IsBadReadPtr(obj, 4)) { mp_log("CMD> hook %s: no object", what); return 0; }
    vt = *(DWORD **)obj;
    for (i = 0; i < g_nvh; i++) if (g_vh[i].vt == vt && g_vh[i].slot == slot) return 1;   /* already ours */
    if (g_nvh >= 64 || IsBadReadPtr(&vt[slot / 4], 4)) return 0;
    if (vt[slot / 4] == (DWORD)fn) return 1;
    g_vh[g_nvh].vt = vt; g_vh[g_nvh].slot = slot; g_vh[g_nvh].orig = (void *)vt[slot / 4]; g_vh[g_nvh].what = what;
    if (!VirtualProtect(&vt[slot / 4], 4, PAGE_EXECUTE_READWRITE, &old)) { mp_log("CMD> hook %s: VirtualProtect failed", what); return 0; }
    vt[slot / 4] = (DWORD)fn;
    VirtualProtect(&vt[slot / 4], 4, old, &old);
    mn = modname((DWORD)vt, &rva);
    {   DWORD r2; const char *m2 = modname((DWORD)g_vh[g_nvh].orig, &r2);
        char m2c[64]; lstrcpynA(m2c, m2, sizeof(m2c));
        mn = modname((DWORD)vt, &rva);
        mp_log("CMD> hook %-14s vtable %s+0x%lX slot 0x%X (was %s+0x%lX)", what, mn, rva, slot, m2c, r2); }
    g_nvh++;
    return 1;
}
static void *g_tax_orig;
static int patch_call(BYTE *site, void *fn, void **orig, DWORD expect) {
    DWORD old, tgt;
    if (!site || site[0] != 0xE8) return 0;
    tgt = (DWORD)(site + 5) + *(LONG *)(site + 1);
    if (tgt == (DWORD)fn) return 1;
    if (expect && tgt != expect) { mp_log("CMD> call at 0x%08lX goes to 0x%08lX, expected 0x%08lX: not patched", (DWORD)site, tgt, expect); return 0; }
    *orig = (void *)tgt;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(LONG *)(site + 1) = (LONG)((DWORD)fn - (DWORD)(site + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}

/* ------------------------------------------------------------------ record building */
typedef struct { BYTE b[65536]; DWORD n; } RecBuf;
static RecBuf g_rb;
static void rb_begin(int cls) {
    g_rb.n = 12;
    *(WORD *)g_rb.b = (WORD)cls;
    *(DWORD *)(g_rb.b + 4) = g_seq++;
    *(LONG *)(g_rb.b + 8) = turn_day();
}
static void rb_put(const void *p, DWORD n) { if (g_rb.n + n <= sizeof(g_rb.b)) { memcpy(g_rb.b + g_rb.n, p, n); g_rb.n += n; } }
static void rb_u32(DWORD v) { rb_put(&v, 4); }
static void rb_u16(WORD v) { rb_put(&v, 2); }
static void rb_u8(BYTE v) { rb_put(&v, 1); }
static void rb_rect(const LONG *r) { rb_put(r, 24); }
static void rb_end(void) {
    *(WORD *)(g_rb.b + 2) = (WORD)(g_rb.n - 12);
    g_recorded++;
    turn_local_cmd(g_rb.b, g_rb.n);
}

static const char *const k_cls[] = { "?", "zone", "demolish", "net", "building", "demolish_t", "raise", "lower", "water",
    "level", "zonecell", "trees", "withdraw", "deposit", "ordinance", "funding", "bond", "tax", "petition", "autobudget",
    "disasters_on", "msg" };
const char *cmd_class_name(int cls) { return cls > 0 && cls <= 21 ? k_cls[cls] : "?"; }

/* ------------------------------------------------------------------ gate */
#define G_PASS 0
#define G_REC  1
#define G_REF  2
static int cmd_gate(void) {
    LONG m = g_mode;
    if (m == CMD_PASS || g_applying || g_depth > 0 || GetCurrentThreadId() != g_game_tid) return G_PASS;
    return m == CMD_RECORD ? G_REC : G_REF;
}
#define PASS_BEGIN() int _mine = GetCurrentThreadId() == g_game_tid; if (_mine) g_depth++
#define PASS_END()   if (_mine) g_depth--

/* ------------------------------------------------------------------ city objects */
static BYTE *g_city_c;
static BYTE *zone_iface(BYTE *city) {   /* city vt+0x14c: primary (SIMRCI vtable 0x1004d274) or the iface (0x1004d1e0) */
    BYTE *zl = cget(city, 0x14c);
    if (zl && *(DWORD *)zl == VA("SIMRCI.DLL", 0x1004d274)) return zl + 0x10;
    return zl;
}
static BYTE *zone_primary(BYTE *city) {
    BYTE *zl = cget(city, 0x14c);
    if (zl && *(DWORD *)zl == VA("SIMRCI.DLL", 0x1004d1e0)) return zl - 0x10;
    return zl;
}
static BYTE *net_manager(BYTE *city) {
    unsigned offs[2] = { 0x140, 0x144 }, i;
    for (i = 0; i < 2; i++) {
        BYTE *o = cget(city, offs[i]);
        if (o && *(DWORD *)o == VA("SIMNTWRK.DLL", 0x1002c7bc)) return o;
    }
    return NULL;
}
static const DWORD k_depts[6] = { 0x02922a5d, 0x42922a6c, 0xa2963983, 0x62963928, 0x8290f605, 0xc290f609 };
static BYTE *dept_of(BYTE *city, DWORD id) {
    BYTE *bud = cget(city, 0x15c), *out = NULL;
    TC2 f = (TC2)vslot(bud, 0x38);
    if (!f || !(f(bud, NULL, id, (DWORD)&out) & 0xff)) return NULL;
    return out;
}
static DWORD dept_id(BYTE *city, BYTE *d) {
    int i;
    for (i = 0; i < 6; i++) { __try { if (dept_of(city, k_depts[i]) == d) return k_depts[i]; } __except (1) { } }
    return 0xffffffff;
}
static int om_index(BYTE *city, BYTE *om) {
    unsigned offs[3] = { 0x11c, 0x120, 0x124 }, i;
    for (i = 0; i < 3; i++) if (cget(city, offs[i]) == om) return (int)i;
    return -1;
}
/* the city view's current tool (SIMGEOM FUN_1001be16 -> view, SIMSPR vtable +0x67894, tool at +0x228; sc3resize) */
BYTE *cmd_cur_tool(void) {
    HMODULE geom = M("SIMGEOM.DLL"), spr = M("SIMSPR.DLL");
    BYTE *vw;
    if (!geom || !spr) return NULL;
    __try {
        vw = ((BYTE *(__cdecl *)(void))((BYTE *)geom + 0x1be16))();
        if (!vw || IsBadReadPtr(vw, 0x22c) || *(DWORD *)vw != (DWORD)spr + 0x67894) return NULL;
        return *(BYTE **)(vw + 0x228);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
/* drag highlighter (nb_drive.py, mpcmd.js mcHighlighter): g = (SIMNTWRK 0x10021b37())->vt+0x8c; cell (x, z) low nibble
 * at rows[x][z], rows = *(*(*(g+0x6c)+0xc)+0xc); answer code g+0x2c; vt+0x58(rect6) marks a region dirty */
static BYTE *hl_g(BYTE ***rows) {
    HMODULE nt = M("SIMNTWRK.DLL");
    BYTE *g0, *g;
    if (!nt) return NULL;
    g0 = ((BYTE *(__cdecl *)(void))((BYTE *)nt + 0x21b37))();
    g = (BYTE *)((TC0)vslot(g0, 0x8c))(g0, NULL);
    if (rows) *rows = *(BYTE ***)(*(BYTE **)(*(BYTE **)(g + 0x6c) + 0xc) + 0xc);
    return g;
}

/* ------------------------------------------------------------------ hooks */
static DWORD __fastcall h_zone(BYTE *zi, void *e, DWORD zt, LONG *rect, LONG *cost, DWORD flag) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(1); rb_u32(zt); rb_rect(rect); rb_u8((BYTE)flag); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC4)orig_of(zi, 0x88))(zi, e, zt, (DWORD)rect, (DWORD)cost, flag); PASS_END(); }
    return r;
}
static DWORD __fastcall h_demolish(BYTE *dl, void *e, BYTE *om, LONG *rect, DWORD filter, DWORD priv, DWORD fr, LONG *cost, LONG *box) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(2); rb_u32((DWORD)om_index(g_city_c, om)); rb_rect(rect); rb_u32(filter); rb_u8((BYTE)priv); rb_u8((BYTE)fr); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC7)orig_of(dl, 0x58))(dl, e, (DWORD)om, (DWORD)rect, filter, priv, fr, (DWORD)cost, (DWORD)box); PASS_END(); }
    return r;
}
static DWORD __fastcall h_demolish_t(BYTE *dl, void *e, DWORD idx, LONG *rect, DWORD a2, DWORD a3, LONG *cost) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(5); rb_u32(idx); rb_rect(rect); rb_u32(a2); rb_u8((BYTE)a3); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC5)orig_of(dl, 0x5c))(dl, e, idx, (DWORD)rect, a2, a3, (DWORD)cost); PASS_END(); }
    return r;
}
#define NET_MAXN 5000
static DWORD __fastcall h_net(BYTE *mgr, void *e, DWORD layer, DWORD a1, DWORD net, DWORD cost, LONG *box, LONG *cells, DWORD n, DWORD a7) {
    int g = cmd_gate();
    DWORD r, k;
    if (g == G_REC && n <= NET_MAXN) {
        BYTE **rows = NULL, *hg = NULL;
        __try { hg = hl_g(&rows); } __except (EXCEPTION_EXECUTE_HANDLER) { hg = NULL; }
        rb_begin(3); rb_u32(net); rb_u32(cost); rb_u32(a1); rb_u32(a7); rb_u32(hg ? *(DWORD *)(hg + 0x2c) : 35); rb_u16((WORD)n);
        for (k = 0; k < n; k++) {
            LONG x = cells[3 * k] >> 8, z = cells[3 * k + 1] >> 8;
            signed char hl = -1;
            __try { if (rows) hl = (signed char)(rows[x][z] & 0x0f); } __except (EXCEPTION_EXECUTE_HANDLER) { hl = -1; }
            rb_u32((DWORD)x); rb_u32((DWORD)z); rb_u32((DWORD)cells[3 * k + 2]); rb_u8((BYTE)hl);
        }
        rb_u16(0);   /* asks: the swallowed commit never asked (bridge questions are answered at apply, see cmd_apply) */
        rb_end();
        return 1;
    }
    if (g == G_REC || g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC8)orig_of(mgr, 0xf0))(mgr, e, layer, a1, net, cost, (DWORD)box, (DWORD)cells, n, a7); PASS_END(); }
    return r;
}
static DWORD place_common(BYTE *bl, void *e, unsigned slot, int kind, LONG *coord, DWORD *key, LONG *bounds, LONG *cost, DWORD fr) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(4); rb_put(coord, 12); rb_put(key, 12); rb_u8((BYTE)fr); rb_u32((DWORD)kind); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC5)orig_of(bl, slot))(bl, e, (DWORD)coord, (DWORD)key, (DWORD)bounds, (DWORD)cost, fr); PASS_END(); }
    return r;
}
static DWORD __fastcall h_place0(BYTE *bl, void *e, LONG *c, DWORD *k, LONG *b, LONG *cost, DWORD f) { return place_common(bl, e, 0x38, 0, c, k, b, cost, f); }
static DWORD __fastcall h_place1(BYTE *bl, void *e, LONG *c, DWORD *k, LONG *b, LONG *cost, DWORD f) { return place_common(bl, e, 0x3c, 1, c, k, b, cost, f); }
static DWORD __fastcall h_place2(BYTE *bl, void *e, LONG *c, DWORD *k, LONG *b, LONG *cost, DWORD f) { return place_common(bl, e, 0x40, 2, c, k, b, cost, f); }
static DWORD __fastcall h_place3(BYTE *bl, void *e, LONG *c, DWORD *k, LONG *b, LONG *cost, DWORD f) { return place_common(bl, e, 0x44, 3, c, k, b, cost, f); }
static DWORD __fastcall h_placemulti(BYTE *bl, void *e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS) {
        g_refused++;
        mp_notice(SC3KEY("mp.no_multi"), "Los edificios de 4 piezas todav\xed" "a no se pueden construir en multijugador",
                  "4-piece buildings cannot be built in multiplayer yet");
        return 0;
    }
    { PASS_BEGIN(); r = ((TC8)orig_of(bl, 0x48))(bl, e, a0, a1, a2, a3, a4, a5, a6, a7); PASS_END(); }
    return r;
}
static DWORD dirt_common(int cls, unsigned slot, BYTE *db, void *e, LONG *bounds, LONG *out, LONG *cost, DWORD flag) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(cls); rb_rect(bounds); rb_rect(out); rb_u8((BYTE)flag); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC4)orig_of(db, slot))(db, e, (DWORD)bounds, (DWORD)out, (DWORD)cost, flag); PASS_END(); }
    return r;
}
static DWORD __fastcall h_raise(BYTE *db, void *e, LONG *b, LONG *o, LONG *c, DWORD f) { return dirt_common(6, 0x118, db, e, b, o, c, f); }
static DWORD __fastcall h_lower(BYTE *db, void *e, LONG *b, LONG *o, LONG *c, DWORD f) { return dirt_common(7, 0x11c, db, e, b, o, c, f); }
static DWORD __fastcall h_water(BYTE *db, void *e, LONG *b, LONG *o, LONG *c, DWORD f) { return dirt_common(8, 0x130, db, e, b, o, c, f); }
static DWORD __fastcall h_level(BYTE *db, void *e, LONG *bounds, DWORD h, LONG *out, LONG *cost, DWORD flag) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        rb_begin(9); rb_rect(bounds); rb_u8((BYTE)h); rb_rect(out); rb_u8((BYTE)flag); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC5)orig_of(db, 0x120))(db, e, (DWORD)bounds, h, (DWORD)out, (DWORD)cost, flag); PASS_END(); }
    return r;
}
static int water_tool_active(void) {
    BYTE *t = cmd_cur_tool();
    return t && !IsBadReadPtr(t, 4) && *(DWORD *)t == VA("SIMDIRT.DLL", 0x100202dc);
}
static DWORD zonecell_common(BYTE *z, void *e, unsigned slot, LONG x, LONG zz, BYTE *v) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && water_tool_active()) {
        if (g == G_REF) { g_refused++; return 0; }
        rb_begin(10); rb_u32((DWORD)x); rb_u32((DWORD)zz); rb_u8(v ? *v : 0); rb_end();
        return 1;
    }
    { PASS_BEGIN(); r = ((TC3)orig_of(z, slot))(z, e, (DWORD)x, (DWORD)zz, (DWORD)v); PASS_END(); }
    return r;
}
static DWORD __fastcall h_zonecell(BYTE *z, void *e, LONG x, LONG zz, BYTE *v) { return zonecell_common(z, e, 0x3c, x, zz, v); }
static DWORD __fastcall h_trees(BYTE *f, void *e, LONG *coord) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) { rb_begin(11); rb_put(coord, 12); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC1)orig_of(f, 0x58))(f, e, (DWORD)coord); PASS_END(); }
    return r;
}
static DWORD __fastcall h_ordinance(BYTE *o, void *e, DWORD id, DWORD on) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) { rb_begin(14); rb_u32(id); rb_u8((BYTE)on); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC2)orig_of(o, 0x1c))(o, e, id, on); PASS_END(); }
    return r;
}
/* The game itself sets every department's funding (and the City Properties flags) right after a load, on the game
 * thread at top level (run 1: 6 SetFundingPercentage calls 370 ms after START). Those run on every PC anyway, so only
 * calls made by a window (or by this DLL's test driver) are player commands. */
static int caller_is_ui(DWORD ra, const char *what) {
    DWORD rva;
    const char *mn = modname(ra, &rva);
    int ui = !lstrcmpiA(mn, "SIMMISC.DLL") || !lstrcmpiA(mn, "SIMUI.DLL") || !lstrcmpiA(mn, "sc3mp.dll");
    /* the budget layer's SimulationBegin (SIMMISC 0x10007a59..0x10007bb9, cISC3CityLayer slot 0x2c) sets every
     * department's funding when the simulation starts: automatic (run 2: 6 calls from SIMMISC+0x7a7d) */
    if (!lstrcmpiA(mn, "SIMMISC.DLL") && rva >= 0x7a59 && rva < 0x7bb9) ui = 0;
    mp_log("CMD> %s called from %s+0x%lX: %s", what, mn, rva, ui ? "player command" : "automatic, passed through");
    return ui;
}
static DWORD __fastcall h_funding(BYTE *d, void *e, DWORD pct) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && !caller_is_ui((DWORD)_ReturnAddress(), "funding")) g = G_PASS;
    if (g == G_REC) { rb_begin(15); rb_u32(dept_id(g_city_c, d)); rb_u8((BYTE)pct); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC1)orig_of(d, 0x20))(d, e, pct); PASS_END(); }
    return r;
}
static DWORD __fastcall h_bond(BYTE *b, void *e, DWORD amount) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) { rb_begin(16); rb_u32(amount); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC1)orig_of(b, 0x5c))(b, e, amount); PASS_END(); }
    return r;
}
/* budget window handler SIMMISC 0x10023f42 (win, a0, ctrl 0x96..0x98, rate): writes budget+0x8c+k*0x88 and the valve */
static DWORD __fastcall h_tax(BYTE *w, void *e, DWORD a0, DWORD ctrl, DWORD rate) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && ctrl >= 0x96 && ctrl <= 0x98) {
        BYTE *bud = NULL;
        __try { bud = *(BYTE **)(w + 0x14); } __except (1) { bud = NULL; }
        if (bud && bud[0x8c + (ctrl - 0x96) * 0x88] != (BYTE)rate) {
            if (g == G_REF) { g_refused++; return 0; }
            rb_begin(17); rb_u8((BYTE)(ctrl - 0x96)); rb_u8((BYTE)rate); rb_end();
            return 1;
        }
    }
    { PASS_BEGIN(); r = ((TC3)g_tax_orig)(w, e, a0, ctrl, rate); PASS_END(); }
    return r;
}
static DWORD __fastcall h_petition(BYTE *p, void *e, DWORD id, DWORD answer) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) { rb_begin(18); rb_u32(id); rb_u32(answer); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC2)orig_of(p, 0x24))(p, e, id, answer); PASS_END(); }
    return r;
}
static DWORD __fastcall h_autobudget(BYTE *c, void *e, DWORD on) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && !caller_is_ui((DWORD)_ReturnAddress(), "autobudget")) g = G_PASS;
    if (g == G_REC) { rb_begin(19); rb_u8((BYTE)on); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC1)orig_of(c, 0x94))(c, e, on); PASS_END(); }
    return r;
}
static DWORD __fastcall h_disasters(BYTE *c, void *e, DWORD on) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && !caller_is_ui((DWORD)_ReturnAddress(), "disasters_on")) g = G_PASS;
    if (g == G_REC) { rb_begin(20); rb_u8((BYTE)on); rb_end(); return 1; }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC1)orig_of(c, 0x9c))(c, e, on); PASS_END(); }
    return r;
}
/* GZ message server MessagePost vt+0x10 (GZServiceD 0x10003f2a)(msg[4]*, sync): only these ids are player commands */
static int msg_is_cmd(DWORD id) {
    switch (id) {
    case MPM_PAUSE: case MPM_RESUME: case MPM_SPEED:
    case 0x6373D4E2: /* disaster / parade */ case 0x0373d622: /* dispatch police */ case 0x4373d6a0: /* dispatch fire */
    case 0x45356db9: /* dispatch plane */ case 0x8373D754: /* emergency warning */
        return 1;
    }
    return 0;
}
static DWORD __fastcall h_post(BYTE *srv, void *e, DWORD *msg, DWORD sync) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && msg && !IsBadReadPtr(msg, 16) && msg_is_cmd(msg[0])) {
        if (g == G_REF) { g_refused++; return 1; }
        rb_begin(21); rb_put(msg, 16); rb_u8((BYTE)sync); rb_end();
        return 1;
    }
    { PASS_BEGIN(); r = ((TC2)orig_of(srv, 0x10))(srv, e, (DWORD)msg, sync); PASS_END(); }
    return r;
}

/* ------------------------------------------------------------------ install (game thread, a city loaded) */
void cmd_set_game_tid(DWORD tid) { g_game_tid = tid; }
void cmd_set_mode(int mode) {
    if (g_mode != mode) mp_log("CMD> mode %s -> %s", g_mode == CMD_PASS ? "pass" : g_mode == CMD_RECORD ? "record" : "refuse",
                               mode == CMD_PASS ? "pass" : mode == CMD_RECORD ? "record" : "refuse");
    InterlockedExchange(&g_mode, mode);
}
int cmd_install(BYTE *city, BYTE *msgsrv) {
    int ok = 1, i, n0 = g_nvh;
    BYTE *o;
    g_city_c = city;
    if (!city) return 0;
    __try {
        ok &= vhook(zone_iface(city), 0x88, (void *)h_zone, "zone");
        ok &= vhook(zone_primary(city), 0x3c, (void *)h_zonecell, "zonecell");
        o = cget(city, 0x194);
        ok &= vhook(o, 0x58, (void *)h_demolish, "demolish");
        ok &= vhook(o, 0x5c, (void *)h_demolish_t, "demolish_t");
        ok &= vhook(net_manager(city), 0xf0, (void *)h_net, "net");
        o = cget(city, 0x138);
        if (o && *(DWORD *)o != VA("SIMGEOM.DLL", 0x100292c0)) mp_log("CMD> building layer vtable 0x%08lX, not SIMGEOM 0x100292c0", *(DWORD *)o);
        ok &= vhook(o, 0x38, (void *)h_place0, "place k0");
        ok &= vhook(o, 0x3c, (void *)h_place1, "place k1");
        ok &= vhook(o, 0x40, (void *)h_place2, "place k2");
        ok &= vhook(o, 0x44, (void *)h_place3, "place k3");
        ok &= vhook(o, 0x48, (void *)h_placemulti, "place multi");
        o = cget(city, 0x13c);
        ok &= vhook(o, 0x118, (void *)h_raise, "raise");
        ok &= vhook(o, 0x11c, (void *)h_lower, "lower");
        ok &= vhook(o, 0x120, (void *)h_level, "level");
        ok &= vhook(o, 0x130, (void *)h_water, "water");
        ok &= vhook(cget(city, 0x148), 0x58, (void *)h_trees, "trees");
        ok &= vhook(cget(city, 0x158), 0x1c, (void *)h_ordinance, "ordinance");
        o = cget(city, 0x15c);
        ok &= vhook(o, 0x5c, (void *)h_bond, "bond");
        for (i = 0; i < 6; i++) { BYTE *d = dept_of(city, k_depts[i]); if (d) vhook(d, 0x20, (void *)h_funding, "funding"); }
        ok &= vhook(cget(city, 0x1b4), 0x24, (void *)h_petition, "petition");
        ok &= vhook(city, 0x94, (void *)h_autobudget, "autobudget");
        ok &= vhook(city, 0x9c, (void *)h_disasters, "disasters_on");
        if (msgsrv) ok &= vhook(msgsrv, 0x10, (void *)h_post, "msg post");
        if (M("SIMMISC.DLL") && !g_tax_orig)
            ok &= patch_call((BYTE *)VA("SIMMISC.DLL", 0x10021b34), (void *)h_tax, &g_tax_orig, VA("SIMMISC.DLL", 0x10023f42));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        mp_log("CMD> install threw 0x%08lX", GetExceptionCode());
        ok = 0;
    }
    if (!g_installed || g_nvh != n0) mp_log("CMD> install: %d hooks (%d new), %s", g_nvh, g_nvh - n0, ok ? "all found" : "SOME MISSING");
    g_installed = 1;
    return ok;
}

/* ------------------------------------------------------------------ apply (game thread, clock held, sim drained) */
static LONG *rect_of(const BYTE *p, LONG *buf) { memcpy(buf, p, 24); return buf; }
static int g_asks;
static DWORD __fastcall ask_answer(void *mgr, void *e, DWORD msg, LONG cost) {
    (void)mgr; (void)e;
    g_asks++;
    mp_log("CMD> network question 0x%lX (cost %ld) answered 0 (no) at apply", msg, cost);
    return 0;
}
static DWORD net_apply(BYTE *city, const BYTE *b, DWORD len, char *out, int cap) {
    BYTE *mgr = net_manager(city), *hg, **rows = NULL;
    DWORD net = *(DWORD *)b, cost = *(DWORD *)(b + 4), a1 = *(DWORD *)(b + 8), a7 = *(DWORD *)(b + 12), hcode = *(DWORD *)(b + 16);
    WORD n = *(WORD *)(b + 20), k;
    const BYTE *c = b + 22;
    LONG *cells, box[6];
    BYTE *saved;
    DWORD code, r = 0, *slot, old, orig;
    LONG hb[6] = { 0x7fffffff, 0x7fffffff, 0x7fffffff, (LONG)0x80000000, (LONG)0x80000000, 0x7fffffff };
    if (!mgr) { _snprintf(out, cap, "no network manager"); return 0; }
    if (22 + (DWORD)n * 13 + 2 > len) { _snprintf(out, cap, "short record"); return 0; }
    cells = (LONG *)malloc(12 * (n ? n : 1));
    saved = (BYTE *)malloc(n ? n : 1);
    hg = hl_g(&rows);
    code = *(DWORD *)(hg + 0x2c);
    *(DWORD *)(hg + 0x2c) = hcode;
    for (k = 0; k < n; k++) {
        LONG x = *(LONG *)(c + 13 * k), z = *(LONG *)(c + 13 * k + 4), y = *(LONG *)(c + 13 * k + 8);
        signed char hl = (signed char)c[13 * k + 12];
        cells[3 * k] = x << 8; cells[3 * k + 1] = z << 8; cells[3 * k + 2] = y;
        saved[k] = rows[x][z];
        if (hl >= 0) rows[x][z] = (BYTE)((rows[x][z] & 0xf0) | hl);
        if ((x << 8) < hb[0]) hb[0] = x << 8;
        if ((z << 8) < hb[1]) hb[1] = z << 8;
        if ((x << 8) > hb[3]) hb[3] = x << 8;
        if ((z << 8) > hb[4]) hb[4] = z << 8;
    }
    for (k = 0; k < 6; k++) box[k] = 0x7fffffff;
    slot = (DWORD *)(*(DWORD **)mgr) + 0x140 / 4;   /* bridge / tunnel questions: answered here, no modal dialog */
    orig = *slot;
    VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old);
    *slot = (DWORD)ask_answer;
    g_asks = 0;
    __try {
        r = ((TC8)VA("SIMNTWRK.DLL", 0x10014a23))(mgr, NULL, *(DWORD *)(mgr + 0x3c), a1, net, cost, (DWORD)box, (DWORD)cells, n, a7) & 0xff;
    } __finally {
        *slot = orig;
        VirtualProtect(slot, 4, old, &old);
        for (k = n; k-- > 0;) {
            LONG x = cells[3 * k] >> 8, z = cells[3 * k + 1] >> 8;
            rows[x][z] = (BYTE)((saved[k] & 0x0f) | 0x10);
        }
        *(DWORD *)(hg + 0x2c) = code;
        if (n) ((TC1)vslot(hg, 0x58))(hg, NULL, (DWORD)hb);
        free(cells); free(saved);
    }
    _snprintf(out, cap, "net %lu, %u cells, ret %lu, %d question(s)", net, n, r, g_asks);
    return r;
}

/* apply one record; out gets a one-line description. Returns the commit's low byte (or 1). */
DWORD cmd_apply(BYTE *city, const BYTE *rec, DWORD len, char *out, int cap) {
    int cls = *(const WORD *)rec;
    const BYTE *b = rec + 12;
    DWORD blen = len - 12, r = 0;
    LONG rb[6], rb2[6], cost = 0;
    out[0] = 0;
    g_applying = 1;
    __try {
        switch (cls) {
        case 1: {   /* zone: city vt+0x21c, iface vt+0x88(zt, rect6, &cost, flag), city vt+0x220 */
            BYTE *zi = zone_iface(city);
            ((TC0)vslot(city, 0x21c))(city, NULL);
            __try { r = ((TC4)vslot(zi, 0x88))(zi, NULL, *(DWORD *)b, (DWORD)rect_of(b + 4, rb), (DWORD)&cost, b[28]) & 0xff; }
            __finally { ((TC0)vslot(city, 0x220))(city, NULL); }
            _snprintf(out, cap, "zone %lu [%ld,%ld..%ld,%ld] ret %lu cost %ld", *(DWORD *)b, rb[0] >> 8, rb[1] >> 8, rb[3] >> 8, rb[4] >> 8, r, cost);
            break; }
        case 2: {   /* demolish: demolition layer vt+0x58(om, rect6, filter, priv, free, &cost, box) */
            BYTE *dl = cget(city, 0x194), *om;
            unsigned offs[3] = { 0x11c, 0x120, 0x124 };
            LONG om_i = *(LONG *)b;
            if (om_i < 0 || om_i > 2) { _snprintf(out, cap, "demolish: bad om %ld", om_i); break; }
            om = cget(city, offs[om_i]);
            r = ((TC7)vslot(dl, 0x58))(dl, NULL, (DWORD)om, (DWORD)rect_of(b + 4, rb), *(DWORD *)(b + 28), b[32], b[33], (DWORD)&cost, (DWORD)rb2) & 0xff;
            _snprintf(out, cap, "demolish om %ld [%ld,%ld..%ld,%ld] ret %lu cost %ld", om_i, rb[0] >> 8, rb[1] >> 8, rb[3] >> 8, rb[4] >> 8, r, cost);
            break; }
        case 3: r = net_apply(city, b, blen, out, cap); break;
        case 4: {   /* building: SIMGEOM 0x10006ba6(this = building layer, coord, key, bounds, &cost, free, kind, 1) */
            BYTE *bl = cget(city, 0x138);
            LONG co[3], bo[6];
            DWORD key[3];
            int i;
            memcpy(co, b, 12); memcpy(key, b + 12, 12);
            for (i = 0; i < 6; i++) bo[i] = 0x7fffffff;
            r = ((TC7)VA("SIMGEOM.DLL", 0x10006ba6))(bl, NULL, (DWORD)co, (DWORD)key, (DWORD)bo, (DWORD)&cost, b[24], *(DWORD *)(b + 25), 1) & 0xff;
            _snprintf(out, cap, "building %08lX:%08lX:%08lX at %ld,%ld kind %lu ret %lu cost %ld", key[0], key[1], key[2], co[0] >> 8, co[1] >> 8, *(DWORD *)(b + 25), r, cost);
            break; }
        case 5: {
            BYTE *dl = cget(city, 0x194);
            r = ((TC5)vslot(dl, 0x5c))(dl, NULL, *(DWORD *)b, (DWORD)rect_of(b + 4, rb), *(DWORD *)(b + 28), b[32], (DWORD)&cost) & 0xff;
            _snprintf(out, cap, "demolish_t idx %lu ret %lu cost %ld", *(DWORD *)b, r, cost);
            break; }
        case 6: case 7: case 8: {
            BYTE *db = cget(city, 0x13c);
            unsigned slot = cls == 6 ? 0x118 : cls == 7 ? 0x11c : 0x130;
            r = ((TC4)vslot(db, slot))(db, NULL, (DWORD)rect_of(b, rb), (DWORD)rect_of(b + 24, rb2), (DWORD)&cost, b[48]) & 0xff;
            _snprintf(out, cap, "%s [%ld,%ld] ret %lu cost %ld", k_cls[cls], rb[0] >> 8, rb[1] >> 8, r, cost);
            break; }
        case 9: {
            BYTE *db = cget(city, 0x13c);
            r = ((TC5)vslot(db, 0x120))(db, NULL, (DWORD)rect_of(b, rb), b[24], (DWORD)rect_of(b + 25, rb2), (DWORD)&cost, b[49]) & 0xff;
            _snprintf(out, cap, "level h %u ret %lu cost %ld", b[24], r, cost);
            break; }
        case 10: {  /* zonecell: zone primary 0x10032a96(x, z, BYTE*) */
            BYTE v = b[8];
            ((TC3)VA("SIMRCI.DLL", 0x10032a96))(zone_primary(city), NULL, *(DWORD *)b, *(DWORD *)(b + 4), (DWORD)&v);
            r = 1;
            _snprintf(out, cap, "zonecell %ld,%ld = %u", *(LONG *)b, *(LONG *)(b + 4), v);
            break; }
        case 11: {
            BYTE *f = cget(city, 0x148);
            LONG co[3];
            memcpy(co, b, 12);
            r = ((TC1)vslot(f, 0x58))(f, NULL, (DWORD)co) & 0xff;
            _snprintf(out, cap, "tree %ld,%ld ret %lu", co[0] >> 8, co[1] >> 8, r);
            break; }
        case 14: {
            BYTE *o = cget(city, 0x158);
            r = ((TC2)vslot(o, 0x1c))(o, NULL, *(DWORD *)b, b[4]) & 0xff;
            _snprintf(out, cap, "ordinance 0x%08lX %s ret %lu", *(DWORD *)b, b[4] ? "on" : "off", r);
            break; }
        case 15: {
            BYTE *d = dept_of(city, *(DWORD *)b);
            if (!d) { _snprintf(out, cap, "funding: no department 0x%08lX", *(DWORD *)b); break; }
            r = ((TC1)vslot(d, 0x20))(d, NULL, b[4]) & 0xff;
            _snprintf(out, cap, "funding 0x%08lX = %u%% ret %lu", *(DWORD *)b, b[4], r);
            break; }
        case 16: {
            BYTE *bud = cget(city, 0x15c);
            r = ((TC1)vslot(bud, 0x5c))(bud, NULL, *(DWORD *)b) & 0xff;
            _snprintf(out, cap, "bond %lu ret %lu", *(DWORD *)b, r);
            break; }
        case 17: {  /* tax: the handler's two sim writes (mpcmd.js mcTaxApply) */
            BYTE *bud = cget(city, 0x15c), *valve;
            int k = b[0];
            float mod;
            if (k > 2) break;
            bud[0x8c + k * 0x88] = b[1];
            mod = ((TCF1)vslot(bud, 0x50))(bud, NULL, b[1]);
            valve = *(BYTE **)(bud + 0x88 + k * 0x88);
            ((TCVF)vslot(valve, 0x6c))(valve, NULL, mod);
            r = 1;
            _snprintf(out, cap, "tax %d = %u", k, b[1]);
            break; }
        case 18: {
            BYTE *p = cget(city, 0x1b4);
            r = ((TC2)vslot(p, 0x24))(p, NULL, *(DWORD *)b, *(DWORD *)(b + 4)) & 0xff;
            _snprintf(out, cap, "petition %lu answer %lu ret %lu", *(DWORD *)b, *(DWORD *)(b + 4), r);
            break; }
        case 19: ((TC1)vslot(city, 0x94))(city, NULL, b[0]); r = 1; _snprintf(out, cap, "autobudget %u", b[0]); break;
        case 20: ((TC1)vslot(city, 0x9c))(city, NULL, b[0]); r = 1; _snprintf(out, cap, "disasters %u", b[0]); break;
        case 21: r = turn_apply_msg((const DWORD *)b, out, cap); break;
        default: _snprintf(out, cap, "unknown class %d", cls); break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        _snprintf(out, cap, "%s threw 0x%08lX", cmd_class_name(cls), GetExceptionCode());
        r = 0;
    }
    out[cap - 1] = 0;
    g_applying = 0;
    return r;
}

/* ------------------------------------------------------------------ test driver (SC3MP_TEST=1, sc3mp_ctl lines)
 * The game's own tools, as a player's click reaches them: post the menu command that installs the tool (message
 * 0x025F0A91), wait until the city view's current tool is the one whose Apply (vt+0x48) is the given address, clear the
 * press flags +0x38..+0x3a as the mouse-up does and call Apply(rect6) (mpcmd.js mcUiTool). Roads: the commit call the
 * road tool's drag makes (network manager vt+0xf0, through its vtable, with the cells marked in the drag highlighter as
 * the drag leaves them, nb_drive.py). Budget: the department slot the funding slider calls. */
typedef struct { int on; char mod[32]; DWORD apply, cmd; LONG r[4]; int coord; DWORD t0; } UiTool;
static UiTool g_uiq[8];   /* FIFO: the head is installed and applied, the rest wait */
static int g_uin;
int cmd_test_tool(const char *mod, DWORD apply_rva, DWORD cmdid, LONG x0, LONG z0, LONG x1, LONG z1, int coord) {
    UiTool *u;
    if (g_uin >= 8) { mp_log("TEST> tool queue full: %s+0x%lX dropped", mod, apply_rva); return 0; }
    u = &g_uiq[g_uin++];
    memset(u, 0, sizeof(*u));
    lstrcpynA(u->mod, mod, sizeof(u->mod));
    u->apply = apply_rva; u->cmd = cmdid; u->r[0] = x0; u->r[1] = z0; u->r[2] = x1; u->r[3] = z1; u->coord = coord;
    if (g_uin == 1) { u->t0 = GetTickCount(); mp_city_post(0x025F0A91, cmdid); u->on = 1; }
    return 1;
}
static void uiq_pop(void) {
    memmove(&g_uiq[0], &g_uiq[1], (g_uin - 1) * sizeof(UiTool));
    g_uin--;
    if (g_uin) { g_uiq[0].t0 = GetTickCount(); mp_city_post(0x025F0A91, g_uiq[0].cmd); g_uiq[0].on = 1; }
}
void cmd_test_tick(void) {
    HMODULE m;
    BYTE *t;
    LONG rr[6];
    DWORD r;
    UiTool *u = &g_uiq[0];
    if (!g_uin || !u->on) return;
    m = M(u->mod);
    t = cmd_cur_tool();
    if (!m || !t || IsBadReadPtr(t, 0x40) || vslot(t, 0x48) != (void *)((BYTE *)m + u->apply)) {
        if (GetTickCount() - u->t0 > 10000) {
            mp_log("TEST> tool %s+0x%lX never installed (current tool %08lX vtable %08lX)", u->mod, u->apply, (DWORD)t,
                   t && !IsBadReadPtr(t, 4) ? *(DWORD *)t : 0);
            uiq_pop();
        }
        return;
    }
    t[0x38] = t[0x39] = t[0x3a] = 0;
    if (u->coord) { rr[0] = u->r[0] << 8; rr[1] = u->r[1] << 8; rr[2] = 0x7fffffff; rr[3] = rr[4] = rr[5] = 0; }
    else { rr[0] = u->r[0] << 8; rr[1] = u->r[1] << 8; rr[2] = 0x7fffffff; rr[3] = u->r[2] << 8; rr[4] = u->r[3] << 8; rr[5] = 0x7fffffff; }
    __try { r = ((TC1)vslot(t, 0x48))(t, NULL, (DWORD)rr) & 0xff; }
    __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TEST> tool Apply threw 0x%08lX", GetExceptionCode()); uiq_pop(); return; }
    mp_log("TEST> tool %s+0x%lX cmd 0x%08lX at %ld,%ld..%ld,%ld: Apply %lu, tool cost %ld, refused %u, nofunds %u, recorded %lu",
           u->mod, u->apply, u->cmd, u->r[0], u->r[1], u->r[2], u->r[3], r, *(LONG *)(t + 0x34), t[0x38], t[0x39], g_recorded);
    uiq_pop();
}
int cmd_test_road(BYTE *city, DWORD net, LONG x0, LONG z0, LONG x1, LONG z1) {
    BYTE *mgr = net_manager(city), *hg, **rows;
    LONG cells[3 * 256], box[6];
    BYTE saved[256];
    DWORD n = 0, k, code, r = 0;
    LONG x = x0, z = z0;
    if (!mgr) return -1;
    for (;;) {
        if (n >= 256) break;
        cells[3 * n] = x << 8; cells[3 * n + 1] = z << 8; cells[3 * n + 2] = 0; n++;
        if (x == x1 && z == z1) break;
        if (x != x1) x += x1 > x ? 1 : -1; else z += z1 > z ? 1 : -1;
    }
    for (k = 0; k < 6; k++) box[k] = 0x7fffffff;
    __try {
        hg = hl_g(&rows);
        code = *(DWORD *)(hg + 0x2c);
        *(DWORD *)(hg + 0x2c) = 35;
        for (k = 0; k < n; k++) { BYTE *c = &rows[cells[3 * k] >> 8][cells[3 * k + 1] >> 8]; saved[k] = *c; *c = (BYTE)((*c & 0xf0) | 1); }
        r = ((TC8)vslot(mgr, 0xf0))(mgr, NULL, *(DWORD *)(mgr + 0x3c), 0, net, 10 * n, (DWORD)box, (DWORD)cells, n, 0) & 0xff;
        for (k = n; k-- > 0;) rows[cells[3 * k] >> 8][cells[3 * k + 1] >> 8] = saved[k];
        *(DWORD *)(hg + 0x2c) = code;
    } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TEST> road threw 0x%08lX", GetExceptionCode()); return -2; }
    mp_log("TEST> road net %lu %ld,%ld..%ld,%ld (%lu cells): commit call %lu, recorded %lu", net, x0, z0, x1, z1, n, r, g_recorded);
    return (int)r;
}
int cmd_test_funding(BYTE *city, DWORD dept, DWORD pct) {
    BYTE *d = dept_of(city, dept);
    DWORD r;
    if (!d) return -1;
    r = ((TC1)vslot(d, 0x20))(d, NULL, pct) & 0xff;
    mp_log("TEST> funding 0x%08lX = %lu: %lu, recorded %lu", dept, pct, r, g_recorded);
    return (int)r;
}
int cmd_test_ordinance(BYTE *city, DWORD id, DWORD on) {
    BYTE *o = cget(city, 0x158);
    DWORD r = ((TC2)vslot(o, 0x1c))(o, NULL, id, on) & 0xff;
    mp_log("TEST> ordinance 0x%08lX %lu: %lu, recorded %lu", id, on, r, g_recorded);
    return (int)r;
}
void cmd_stats(DWORD *rec, DWORD *ref) { *rec = g_recorded; *ref = g_refused; }
