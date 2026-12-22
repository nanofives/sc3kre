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
 * Not recorded (pass through): withdraw / deposit at top level (mods only, MP_COMMANDS 3.1).
 * Stream mpactions (2026-12-05): 4-piece plops (building layer +0x48 PlaceMulti) = class multi 30, stock on-ramps (network
 * manager +0xac, straight strips only) = class ramp 31, City Properties = scheme 28 / cityname 29, level and water drags =
 * strokes 27. A petition answer applies only while that petition is still open. Cheat codes are refused in a session
 * (cGZCheatCodeManager::SendCheatNotifications, SC3U vtable 0x004d7900 slot 0x28, with a chat line).
 *
 * OUR MODS (stream mpmodcmd, MP_COMMANDS.md section 5, sc3mp_mod.h): the zone / net / building records carry a tail with
 * what sc3resize's tool context decided (ZONEDEMO, ROADOVER, PLOPOVER, ROTPLACE rotation, the Mover's building), handed
 * back to sc3resize around the apply (sc3resize_mp_begin / _end). The mods' own actions call sc3mp_mod_cmd (export) at
 * their commit point and become classes landfill 22, restore 23 (restore one / all, rebuild), salt 24, tmpl 25. Bridge /
 * tunnel questions at apply are answered yes (owner decision).
 *
 * UNDO (stream mpundo, MP_DESIGN "Undo in sessions": own actions only). sc3undo journals at THIS file's apply: cmd_apply
 * calls sc3undo_mp_begin(player, class, press, paused) before each record and sc3undo_mp_end after it, so every PC holds
 * the same journal, each entry tagged with the mayor whose record it was (the host stamps the player id into the high byte
 * of the record's seq, sc3mp_turn.c host_take_cmd). Ctrl+Z / Ctrl+Y record class 26 (sc3mp_mod_cmd), sent only while the
 * session is paused; at its boundary every PC calls sc3undo_mp_undo(player, redo), which undoes that mayor's latest entry
 * or refuses (another mayor's later entry touched the same cells, nothing to undo, not paused); the refusal is shown on
 * that mayor's screen only. Terrain-tool records carry the press id (u32 tail) so one press is one entry.
 *
 * FEEDBACK + TERRAIN STROKES (stream mpfeedback, 2026-12-04, owner order item 3). Every record this PC sends is handed to
 * sc3mp_fb.c (fb_push) with the cost the tool showed, which draws its cells in the cell highlighter and shows the funds
 * minus the pending costs until the record comes back and is applied here (fb_applied). See sc3mp_fb.c.
 * Raise / lower terrain: a stock drag makes one commit per mouse move while the button is held (cSLCityViewPoint-
 * SelectionHandler::CVOnMouseMove SIMDIRT 0x1001c514 -> tool vt+0x4c, and vt+0x48 on release from CVOnMouseUpL
 * 0x1001c40e). Each step is CanRaise/CanLower (DirtBag vt+0xf4 / +0xf8) on the 1-cell bounds under the cursor -> the
 * region it moves ("out"), the demolition check vt+0x4c(idx, out), CheckBudget, then demolish_t vt+0x5c(idx, out) and
 * Raise/Lower vt+0x118 / +0x11c(bounds, out) [CONFIRMED @ SIMDIRT 0x10001cec, 0x10001a5d, 0x1000248f, 0x10002200]. In a
 * session the ground does not change until the boundary, so every step's checks and its "out" region were computed
 * against the ground BEFORE the drag (stale): Raise re-reads the ground and raises from the live altitudes (SIMDIRT
 * 0x1000bc90 reads every vertex through vt+0x4c), but the demolition before it covered the stale region, and the slope /
 * height check and the funds check of every later step were never made against the ground the earlier steps left.
 * STROKE (class 27, SC3MP_STROKE=0 = the per-commit records of before): the raise / lower tool's steps of one press are
 * recorded as ONE command, the list of step cells (u8 tool class 6/7, u32 idx = tool+0x124, u32 press, u16 n,
 * n x {i16 x, i16 z}); at the boundary every PC runs the tool's own step on the live ground for each cell in order
 * (stroke_apply: Can*, demolition check, funds, demolish_t, Raise / Lower), exactly as the stock tool does while the
 * ground changes under the cursor. A long press is cut into several stroke commands every SC3MP_STROKE_MS (250) so the
 * ground follows the drag about two turns behind; 0 = one command at the release. The press id keeps them one undo entry.
 */
#include "sc3mp_int.h"
#include "sc3mp_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>

int turn_paused(void);   /* sc3mp_turn.c: 1 while the session is paused (the pause command applied, same on every PC) */
int mp_my_id(void);      /* sc3mp_session.c: this PC's player id (host 0), -1 outside a session */
/* sc3mp_fb.c (mpfeedback) */
void fb_push(const BYTE *rec, DWORD len, LONG cost);
void fb_applied(int player, int mine, int cls);
LONG fb_pending_cost(void);
void fb_clear(void);
void fb_update(int post);
void fb_report(void);
int  fb_pick(LONG x, LONG y, LONG *cx, LONG *cz);
BYTE *fb_view_c(void);
#define SC3MP_C_STROKE 27   /* mpfeedback: u8 cls (6 raise / 7 lower), u32 idx, u32 press, u16 n, n x {i16 x, i16 z} */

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
static VHook g_vh[96];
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
    if (g_nvh >= 96 || IsBadReadPtr(&vt[slot / 4], 4)) return 0;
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
/* mpfeedback: the cost the tool showed for this action (-1 = read it from the current tool in rb_end) */
static LONG g_rb_cost = -1;
static LONG tool_cost(void) {   /* a selection handler's cost +0x34, the value its CheckBudget compares (SIMDIRT 0x1001c243) */
    static const char *const mods[4] = { "SIMRCI.DLL", "SIMGEOM.DLL", "SIMDIRT.DLL", "SIMNTWRK.DLL" };
    BYTE *t = cmd_cur_tool();
    DWORD vt;
    int i;
    if (!t || IsBadReadPtr(t, 0x38)) return 0;
    vt = *(DWORD *)t;
    for (i = 0; i < 4; i++) {
        HMODULE m = M(mods[i]);
        IMAGE_NT_HEADERS *nt;
        if (!m) continue;
        nt = (IMAGE_NT_HEADERS *)((BYTE *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
        if (vt >= (DWORD)m && vt < (DWORD)m + nt->OptionalHeader.SizeOfImage) {
            LONG c = *(LONG *)(t + 0x34);
            return c > 0 && c < 100000000 ? c : 0;
        }
    }
    return 0;
}
static void rb_end(void) {
    int cls = *(WORD *)g_rb.b;
    /* the tool's cost only for the stock tool classes (1..11): budget / message / mod records are made from windows and
       dialogs while some tool may still be the city view's current one, with a cost that is not this action's */
    LONG cost = g_rb_cost >= 0 ? g_rb_cost : (cls >= 1 && cls <= 11 ? tool_cost() : 0);
    g_rb_cost = -1;
    *(WORD *)(g_rb.b + 2) = (WORD)(g_rb.n - 12);
    g_recorded++;
    fb_push(g_rb.b, g_rb.n, cost);   /* mpfeedback: the placeholder and the pending money, at once (before it can come back) */
    turn_local_cmd(g_rb.b, g_rb.n);
    fb_update(1);
}

static const char *const k_cls[] = { "?", "zone", "demolish", "net", "building", "demolish_t", "raise", "lower", "water",
    "level", "zonecell", "trees", "withdraw", "deposit", "ordinance", "funding", "bond", "tax", "petition", "autobudget",
    "disasters_on", "msg", "landfill", "restore", "salt", "tmpl", "undo", "stroke", "scheme", "cityname", "multi", "ramp",
    "netrows" };
const char *cmd_class_name(int cls) { return cls > 0 && cls <= 32 ? k_cls[cls] : "?"; }
/* mpactions (2026-12-05) */
#define SC3MP_C_SCHEME   28   /* u32 landscape, u32 flora, u32 building set, u8 progress, i8 STYLEPICK mix (-1 none) */
#define SC3MP_C_CITYNAME 29   /* u8 field (0 city name vt+0x7c, 1 description vt+0x84, 2 mayor vt+0x8c), u16 n, n chars */
#define SC3MP_C_MULTI    30   /* 4-piece plop: see h_placemulti */
#define SC3MP_C_RAMP     31   /* stock on-ramp: see h_ramp */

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

/* ------------------------------------------------------------------ mods (stream mpmodcmd, sc3mp_mod.h)
 * Record tails. sc3resize's RELOCATE / PLOPOVER / ROTPLACE, ZONEDEMO and ROADOVER act only on calls the game's own tool
 * makes (or follow the live "Construir sobre zonas" switch). A recorded commit is applied from here, not from the tool,
 * so the record carries what that context decided, appended after the stock body (MP_COMMANDS.md section 5):
 *   zone     + u8 xf   0x80 | 1 call came from the zone tool's Apply (SIMRCI 0x1000b7d0..0x1000b9d2) | 2 plopover
 *   net      + u8 xf   0x80 | 2 plopover                                   (after the asks)
 *   building + u8 xf   0x80 | 1 building-tool context | 2 plopover | 4 move, u8 rot,
 *              and for a move: i32 cell[4], u32 type, u32 key[3], i32 price_pct, u8 clearcost
 * Without sc3resize.dll no tail is written and the apply is the stock call, as before. */
static FARPROC modfn(const char *dll, const char *name) { HMODULE m = M(dll); return m ? GetProcAddress(m, name) : NULL; }
typedef int  (__cdecl *PFN_bctx)(DWORD keyp, SC3MP_CTX *out);
typedef int  (__cdecl *PFN_mpflags)(void);
typedef int  (__cdecl *PFN_mpbegin)(const SC3MP_CTX *c);
typedef void (__cdecl *PFN_mpend)(int placed);
static int resize_flags(void) {   /* -1 = sc3resize.dll not loaded; bit 0 = plopover */
    PFN_mpflags f = (PFN_mpflags)modfn("sc3resize.dll", "sc3resize_mp_flags");
    return f ? f() : -1;
}
static int ctx_begin(const SC3MP_CTX *c) {
    PFN_mpbegin f = (PFN_mpbegin)modfn("sc3resize.dll", "sc3resize_mp_begin");
    return f ? f(c) : 0;
}
static void ctx_end(int placed) {
    PFN_mpend f = (PFN_mpend)modfn("sc3resize.dll", "sc3resize_mp_end");
    if (f) f(placed);
}
static void ctx_init(SC3MP_CTX *c, int kind, int plopover) {
    memset(c, 0, sizeof(*c));
    c->size = sizeof(*c); c->kind = kind; c->plopover = plopover;
}
/* MPUNDO: terrain-tool records (classes 5..11) end with u32 press: sc3undo's id of the mouse press under way on the
   recording PC (0 none), so the records of one press become one undo entry on every PC */
typedef DWORD (__cdecl *PFN_upress)(void);
static void rb_press(void) {
    PFN_upress f = (PFN_upress)modfn("sc3undo.dll", "sc3undo_mp_press");
    if (f) rb_u32(f());
}
static DWORD rec_press(int cls, const BYTE *b, DWORD blen) {
    static const DWORD base[12] = { 0, 0, 0, 0, 0, 33, 49, 49, 49, 50, 9, 12 };   /* body bytes before the tail */
    if (cls == SC3MP_C_STROKE) return blen >= 9 ? *(const DWORD *)(b + 5) : 0;   /* mpfeedback: the stroke's press */
    return cls >= 5 && cls <= 11 && blen >= base[cls] + 4 ? *(const DWORD *)(b + base[cls]) : 0;
}

/* ------------------------------------------------------------------ mpfeedback: terrain strokes (see the top of the file)
 * The raise (SIMDIRT vtable 0x100200e4) and lower (0x1002018c) tools: slots +0x4c (step while pressed), +0x48 (step at
 * the release, also Apply), +0x20 CVOnMouseDownL, +0x28 CVOnMouseUpL. Static .rdata vtables, patched once, chained to what
 * the slot held (sc3undo wraps +0x48 / +0x20 / +0x28 at city load).
 * MPACTIONS (2026-12-05): the water tool (vtable 0x100202dc, +0x48 = +0x4c = the step SIMDIRT 0x10003220, point handler
 * press / release like raise) and the level tool (vtable 0x10020234, a rect handler: one commit in Apply +0x48 =
 * 0x10002a17 at the release, +0x4c 0x10002c7d only checks) are strokes too. Step data per tool class:
 *   6 raise / 7 lower  {i16 x, i16 z}                                    the cell under the cursor
 *   8 water            {rect6 bounds, rect6 margin, i32 om}              Can/PlaceWater bounds, the 3x3 clearing rect
 *   9 level            {i16 px, i16 pz, rect6 bounds}                    the press vertex (its height is the level height)
 * Water step [CONFIRMED @ SIMDIRT 0x10003220]: water state vt+0x58(x0, z0) == 4 refuses; every occupant in the margin must
 * pass GeomFlag 0x400 (vt+0x3c) and vt+0x74; CanPlaceWater DirtBag vt+0x110(bounds, out, &c); demolition check vt+0x48(om,
 * margin, 0, 1, &c, box, &list); CheckBudget; Demolish vt+0x58(om, margin, 0, 1, 0, &c, box); zone cells of the margin set
 * to 0 (zone layer vt+0x3c); PlaceWater vt+0x130(bounds, out, &c, 0).
 * Level Apply [CONFIRMED @ SIMDIRT 0x10002a17]: h = GetVertexAltitude (DirtBag vt+0x4c) at the PRESS vertex (the Apply
 * argument is the press coord3 then the release coord3, tool +0x40..+0x54, set by CVOnMouseUpL 0x1001c752); CanLevel
 * vt+0xfc(bounds, h, out, &c); demolition check vt+0x4c(idx = tool+0x13c, out, 1, &c); CheckBudget; demolish_t
 * vt+0x5c(idx, out, 1, 0, &c); LevelTerrain vt+0x120(bounds, h, out, &c, 0). In a session the press height was read
 * against the ground before the turn applied (stale when this mayor's own raise there is still pending); the stroke reads
 * it again at the boundary on the live ground. */
typedef struct { DWORD vt_va; int cls; DWORD *vt; void *o48, *o4c, *o20, *o28; } TerrVt;
static TerrVt g_tvt[4] = { { 0x100200e4, 6 }, { 0x1002018c, 7 }, { 0x100202dc, 8 }, { 0x10020234, 9 } };
static int g_stroke = -1, g_stroke_ms = 250;
static int g_in_step;          /* game thread: inside a tool step whose commits this stroke takes */
static int g_step_commit;      /* the step reached Raise / Lower / PlaceWater / Level (the tool's own checks passed) */
static LONG g_cap_b[6], g_cap_m[6], g_cap_om;   /* water / level: the rects the step's commits were called with */
#define STK_BYTES 60000
static int stk_step_size(int cls) { return cls == 6 || cls == 7 ? 4 : cls == 8 ? 52 : cls == 9 ? 28 : 0; }
static struct { int on, cls, n, dl; DWORD idx, press, t0; BYTE *tool; LONG cost; BYTE d[STK_BYTES]; } g_stk;
static DWORD g_strokes, g_steps;
static const char *stk_name(int cls) { return cls == 6 ? "raise" : cls == 7 ? "lower" : cls == 8 ? "water" : cls == 9 ? "level" : "?"; }
static TerrVt *tvt_of(BYTE *t) {
    int i;
    if (!t || IsBadReadPtr(t, 4)) return NULL;
    for (i = 0; i < 4; i++) if (g_tvt[i].vt && *(DWORD **)t == g_tvt[i].vt) return &g_tvt[i];
    return NULL;
}
static void stk_cell(int k, LONG *x, LONG *z) {   /* a step's cell, for the log */
    const BYTE *s = g_stk.d + k * stk_step_size(g_stk.cls);
    if (g_stk.cls == 8) { *x = *(const LONG *)s >> 8; *z = *(const LONG *)(s + 4) >> 8; }
    else { *x = *(const short *)s; *z = *(const short *)(s + 2); }
}
static void stk_flush(const char *why) {
    if (!g_stk.on) return;
    if (g_stk.n) {
        LONG x0, z0, x1, z1;
        rb_begin(SC3MP_C_STROKE);
        rb_u8((BYTE)g_stk.cls); rb_u32(g_stk.idx); rb_u32(g_stk.press); rb_u16((WORD)g_stk.n);
        rb_put(g_stk.d, (DWORD)g_stk.dl);
        g_rb_cost = g_stk.cost;
        rb_end();
        g_strokes++;
        stk_cell(0, &x0, &z0); stk_cell(g_stk.n - 1, &x1, &z1);
        mp_log("CMD> stroke %s: %d step(s) from (%ld,%ld) to (%ld,%ld), press %lu, $%ld shown (%s)", stk_name(g_stk.cls),
               g_stk.n, x0, z0, x1, z1, g_stk.press, g_stk.cost, why);
    }
    g_stk.n = 0; g_stk.dl = 0; g_stk.cost = 0; g_stk.t0 = GetTickCount();
    if (!strcmp(why, "release") || !strcmp(why, "press") || !strcmp(why, "tool changed") || !strcmp(why, "session ended")) g_stk.on = 0;
}
static DWORD tstep(BYTE *t, void *e, LONG *coord, int slot) {
    TerrVt *tv = tvt_of(t);
    void *orig = tv ? (slot == 0x48 ? tv->o48 : tv->o4c) : NULL;
    DWORD r;
    int sz;
    if (!orig) return 0;
    if (!g_stroke || cmd_gate() != G_REC || !coord || IsBadReadPtr(coord, tv->cls == 9 ? 24 : 8))
        return ((TC1)orig)(t, e, (DWORD)coord);
    if (g_stk.on && (g_stk.tool != t || g_stk.cls != tv->cls)) stk_flush("tool changed");
    if (!g_stk.on) {
        memset(&g_stk, 0, sizeof(g_stk) - sizeof(g_stk.d));
        g_stk.on = 1; g_stk.cls = tv->cls; g_stk.tool = t; g_stk.t0 = GetTickCount();
        __try { g_stk.idx = tv->cls == 9 ? *(DWORD *)(t + 0x13c) : tv->cls == 8 ? 0 : *(DWORD *)(t + 0x124); } __except (1) { g_stk.idx = 0; }
        {   PFN_upress f = (PFN_upress)modfn("sc3undo.dll", "sc3undo_mp_press"); g_stk.press = f ? f() : 0; }
    }
    g_in_step = 1; g_step_commit = 0; g_cap_om = -1;
    memset(g_cap_b, 0, sizeof(g_cap_b)); memset(g_cap_m, 0, sizeof(g_cap_m));
    __try { r = ((TC1)orig)(t, e, (DWORD)coord); }
    __finally { g_in_step = 0; }
    sz = stk_step_size(tv->cls);
    if (g_step_commit && g_stk.dl + sz <= STK_BYTES) {   /* the tool's own checks passed on this PC: the step is part of the drag */
        BYTE *s = g_stk.d + g_stk.dl;
        if (tv->cls == 8) { memcpy(s, g_cap_b, 24); memcpy(s + 24, g_cap_m, 24); memcpy(s + 48, &g_cap_om, 4); }
        else if (tv->cls == 9) { *(short *)s = (short)(coord[0] >> 8); *(short *)(s + 2) = (short)(coord[1] >> 8); memcpy(s + 4, g_cap_b, 24); }
        else { *(short *)s = (short)(coord[0] >> 8); *(short *)(s + 2) = (short)(coord[1] >> 8); }
        g_stk.dl += sz; g_stk.n++; g_steps++;
        { LONG c = *(LONG *)(t + 0x34); if (c > 0 && c < 100000000) g_stk.cost += c; }
        if (g_stk.dl + sz > STK_BYTES) stk_flush("full");
    }
    if (tv->cls == 9) stk_flush("release");               /* level: one commit per Apply (the release) */
    else if (slot == 0x48 && !t[0x3c]) stk_flush("release");   /* the step CVOnMouseUpL makes (the press flag is already 0) */
    return r;
}
static DWORD __fastcall h_tstep4c(BYTE *t, void *e, LONG *coord) { return tstep(t, e, coord, 0x4c); }
static DWORD __fastcall h_tstep48(BYTE *t, void *e, LONG *coord) { return tstep(t, e, coord, 0x48); }
static DWORD __fastcall h_tdown(BYTE *t, void *e, DWORD x, DWORD y, DWORD fl) {
    TerrVt *tv = tvt_of(t);
    if (!tv || !tv->o20) return 0;
    if (g_stk.on && GetCurrentThreadId() == g_game_tid) stk_flush("press");
    return ((TC3)tv->o20)(t, e, x, y, fl);
}
static DWORD __fastcall h_tup(BYTE *t, void *e, DWORD x, DWORD y, DWORD fl) {
    TerrVt *tv = tvt_of(t);
    DWORD r;
    if (!tv || !tv->o28) return 0;
    r = ((TC3)tv->o28)(t, e, x, y, fl);
    if (g_stk.on && GetCurrentThreadId() == g_game_tid) stk_flush("release");   /* also a Shift release: no last step */
    return r;
}
static int vt_patch(DWORD *vt, unsigned slot, void *fn, void **orig, const char *what) {
    DWORD old;
    if (vt[slot / 4] == (DWORD)fn) return 1;
    *orig = (void *)vt[slot / 4];
    if (!VirtualProtect(&vt[slot / 4], 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    vt[slot / 4] = (DWORD)fn;
    VirtualProtect(&vt[slot / 4], 4, old, &old);
    {   DWORD rva; const char *mn = modname((DWORD)*orig, &rva);
        mp_log("CMD> hook %-14s SIMDIRT vtable 0x%08lX slot 0x%X (was %s+0x%lX)", what, (DWORD)vt, slot, mn, rva); }
    return 1;
}
static int stroke_install(void) {
    HMODULE dirt = M("SIMDIRT.DLL");
    int i, ok = 1;
    if (g_stroke < 0) {
        char v[16];
        g_stroke = GetEnvironmentVariableA("SC3MP_STROKE", v, sizeof(v)) ? atoi(v) : 1;
        if (GetEnvironmentVariableA("SC3MP_STROKE_MS", v, sizeof(v))) g_stroke_ms = atoi(v);
        mp_log("CMD> terrain strokes %s (SC3MP_STROKE), partial command every %d ms while pressed (SC3MP_STROKE_MS, 0 = at the release)",
               g_stroke ? "on (raise, lower, water, level)" : "off: one record per commit", g_stroke_ms);
    }
    if (!g_stroke) return 1;
    if (!dirt) return 0;
    for (i = 0; i < 4; i++) {
        TerrVt *tv = &g_tvt[i];
        const char *nm = stk_name(tv->cls);
        char w[32];
        tv->vt = (DWORD *)((BYTE *)dirt + (tv->vt_va - 0x10000000));
        _snprintf(w, sizeof(w), "%s release", nm);  ok &= vt_patch(tv->vt, 0x48, (void *)h_tstep48, &tv->o48, w);
        if (tv->cls == 9) continue;   /* level: +0x4c only checks, the rect handler's press / release need no flush */
        _snprintf(w, sizeof(w), "%s step", nm);     ok &= vt_patch(tv->vt, 0x4c, (void *)h_tstep4c, &tv->o4c, w);
        _snprintf(w, sizeof(w), "%s down", nm);     ok &= vt_patch(tv->vt, 0x20, (void *)h_tdown, &tv->o20, w);
        _snprintf(w, sizeof(w), "%s up", nm);       ok &= vt_patch(tv->vt, 0x28, (void *)h_tup, &tv->o28, w);
    }
    return ok;
}
/* the session tick: cut a long press into partial strokes; a press whose tool went away is flushed */
static void stroke_tick(void) {
    if (!g_stk.on) return;
    if (cmd_cur_tool() != g_stk.tool) { stk_flush("tool changed"); return; }
    if (g_stroke_ms > 0 && g_stk.n && GetTickCount() - g_stk.t0 >= (DWORD)g_stroke_ms) stk_flush("partial");
}
/* at the boundary, on every PC: the tool's own step for each cell, on the live ground. 1 done, 0 refused, -1 no funds */
typedef __int64 (__fastcall *TF64)(void *, void *);
static int stk_funds_ok(BYTE *bud, LONG cost) {   /* CheckBudget (SIMDIRT 0x1001c243) */
    __int64 funds = ((TF64)vslot(bud, 0x10))(bud, NULL);
    return !(cost != 0 && (__int64)cost > funds);
}
static int step_raise(BYTE *db, BYTE *dl, BYTE *bud, int tcls, DWORD idx, const BYTE *s, LONG *spent) {   /* SIMDIRT 0x10001cec */
    LONG x = *(const short *)s, z = *(const short *)(s + 2), bounds[6], o[6], c = 0, c2 = 0;
    unsigned can = tcls == 6 ? 0xf4 : 0xf8, act = tcls == 6 ? 0x118 : 0x11c;
    int i;
    bounds[0] = x << 8; bounds[1] = z << 8; bounds[2] = 0; bounds[3] = (x + 1) << 8; bounds[4] = (z + 1) << 8; bounds[5] = 0;
    for (i = 0; i < 6; i++) o[i] = 0x7fffffff;
    if (!(((TC3)vslot(db, can))(db, NULL, (DWORD)bounds, (DWORD)o, (DWORD)&c) & 0xff) ||
        !(((TC4)vslot(dl, 0x4c))(dl, NULL, idx, (DWORD)o, 1, (DWORD)&c2) & 0xff)) return 0;
    if (!stk_funds_ok(bud, c + c2)) return -1;
    c2 = 0; c = 0;
    ((TC5)vslot(dl, 0x5c))(dl, NULL, idx, (DWORD)o, 1, 0, (DWORD)&c2);
    ((TC4)vslot(db, act))(db, NULL, (DWORD)bounds, (DWORD)o, (DWORD)&c, 0);
    *spent += c + c2;
    return 1;
}
static int step_water(BYTE *city, BYTE *db, BYTE *dl, BYTE *bud, const BYTE *s, LONG *spent) {   /* SIMDIRT 0x10003220 */
    static const unsigned offs[3] = { 0x11c, 0x120, 0x124 };
    LONG bo[6], mg[6], o[6], box[6], c1 = 0, c2 = 0, om_i, x, z;
    BYTE *om, *zp = zone_primary(city);
    void *lst = NULL;
    int i, ok;
    memcpy(bo, s, 24); memcpy(mg, s + 24, 24); memcpy(&om_i, s + 48, 4);
    if (om_i < 0 || om_i > 2 || !zp) return 0;
    om = cget(city, offs[om_i]);
    if ((((TC2)vslot(db, 0x58))(db, NULL, (DWORD)(bo[0] >> 8), (DWORD)(bo[1] >> 8))) == 4) return 0;
    for (x = mg[0] >> 8; x <= mg[3] >> 8; x++) for (z = mg[1] >> 8; z <= mg[4] >> 8; z++) {
        void *oc = NULL;
        if (((TC3)vslot(om, 0x7c))(om, NULL, (DWORD)x, (DWORD)z, (DWORD)&oc) & 0xff) {
            ok = oc && (((TC1)vslot(oc, 0x3c))(oc, NULL, 0x400) & 0xff) && (((TC0)vslot(oc, 0x74))(oc, NULL) & 0xff);
            if (oc) ((TC0)vslot(oc, 0x08))(oc, NULL);
            if (!ok) return 0;
        }
    }
    for (i = 0; i < 6; i++) { o[i] = 0x7fffffff; box[i] = 0x7fffffff; }
    if (!(((TC3)vslot(db, 0x110))(db, NULL, (DWORD)bo, (DWORD)o, (DWORD)&c1) & 0xff)) return 0;
    ok = ((TC7)vslot(dl, 0x48))(dl, NULL, (DWORD)om, (DWORD)mg, 0, 1, (DWORD)&c2, (DWORD)box, (DWORD)&lst) & 0xff;
    if (lst) ((TC0)vslot(lst, 0x08))(lst, NULL);
    if (!ok) return 0;
    if (!stk_funds_ok(bud, c1 + c2)) return -1;
    ((TC7)vslot(dl, 0x58))(dl, NULL, (DWORD)om, (DWORD)mg, 0, 1, 0, (DWORD)&c2, (DWORD)box);
    for (x = mg[0] >> 8; x <= mg[3] >> 8; x++) for (z = mg[1] >> 8; z <= mg[4] >> 8; z++) {
        BYTE v = 0;
        ((TC3)vslot(zp, 0x3c))(zp, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
    }
    ((TC4)vslot(db, 0x130))(db, NULL, (DWORD)bo, (DWORD)o, (DWORD)&c1, 0);
    *spent += c1 + c2;
    return 1;
}
static int step_level(BYTE *db, BYTE *dl, BYTE *bud, DWORD idx, const BYTE *s, LONG *spent, DWORD *hout) {   /* SIMDIRT 0x10002a17 */
    LONG px = *(const short *)s, pz = *(const short *)(s + 2), bo[6], o[6], c1 = 0, c2 = 0;
    DWORD h = 0;
    int i;
    memcpy(bo, s + 4, 24);
    ((TC3)vslot(db, 0x4c))(db, NULL, (DWORD)px, (DWORD)pz, (DWORD)&h);   /* the press vertex, live */
    h &= 0xff;
    *hout = h;
    for (i = 0; i < 6; i++) o[i] = 0x7fffffff;
    if (!(((TC4)vslot(db, 0xfc))(db, NULL, (DWORD)bo, h, (DWORD)o, (DWORD)&c1) & 0xff) ||
        !(((TC4)vslot(dl, 0x4c))(dl, NULL, idx, (DWORD)o, 1, (DWORD)&c2) & 0xff)) return 0;
    if (!stk_funds_ok(bud, c1 + c2)) return -1;
    ((TC5)vslot(dl, 0x5c))(dl, NULL, idx, (DWORD)o, 1, 0, (DWORD)&c2);
    ((TC5)vslot(db, 0x120))(db, NULL, (DWORD)bo, h, (DWORD)o, (DWORD)&c1, 0);
    *spent += c1 + c2;
    return 1;
}
static DWORD stroke_apply(BYTE *city, const BYTE *b, DWORD blen, char *out, int cap) {
    BYTE *db = cget(city, 0x13c), *dl = cget(city, 0x194), *bud = cget(city, 0x15c);
    int tcls = blen >= 11 ? b[0] : 0, k, done = 0, refused = 0, nofunds = 0, sz = stk_step_size(tcls);
    DWORD idx = blen >= 11 ? *(const DWORD *)(b + 1) : 0, h = 0;
    WORD n = blen >= 11 ? *(const WORD *)(b + 9) : 0;
    LONG spent = 0;
    char extra[48];
    if (!sz || 11 + (DWORD)n * sz > blen || !db || !dl || !bud) { _snprintf(out, cap, "stroke: bad record"); return 0; }
    for (k = 0; k < n; k++) {
        const BYTE *s = b + 11 + k * sz;
        int r = tcls == 8 ? step_water(city, db, dl, bud, s, &spent) : tcls == 9 ? step_level(db, dl, bud, idx, s, &spent, &h)
                                                                             : step_raise(db, dl, bud, tcls, idx, s, &spent);
        if (r > 0) done++; else if (r < 0) nofunds++; else refused++;
    }
    extra[0] = 0;
    if (tcls == 9 && n) _snprintf(extra, sizeof(extra), ", height %lu read at (%d,%d)", h, *(const short *)(b + 11), *(const short *)(b + 13));
    {   LONG x = 0, z = 0;
        if (n) { if (tcls == 8) { x = *(const LONG *)(b + 11) >> 8; z = *(const LONG *)(b + 15) >> 8; } else { x = *(const short *)(b + 11); z = *(const short *)(b + 13); } }
        _snprintf(out, cap, "stroke %s %u step(s) from (%ld,%ld): %d done, %d refused by the ground, %d no funds, cost %ld%s",
                  stk_name(tcls), n, x, z, done, refused, nofunds, spent, extra); }
    return done > 0;
}

/* ------------------------------------------------------------------ hooks */
static DWORD __fastcall h_zone(BYTE *zi, void *e, DWORD zt, LONG *rect, LONG *cost, DWORD flag) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        int rf = resize_flags();
        rb_begin(1); rb_u32(zt); rb_rect(rect); rb_u8((BYTE)flag);
        if (rf >= 0) {
            DWORD ra = (DWORD)_ReturnAddress(), rci = (DWORD)M("SIMRCI.DLL");
            int tool = rci && ra - rci >= 0xb7d0 && ra - rci < 0xb9d2;
            rb_u8((BYTE)(0x80 | (tool ? 1 : 0) | ((rf & 1) ? 2 : 0)));
        }
        rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC4)orig_of(zi, 0x88))(zi, e, zt, (DWORD)rect, (DWORD)cost, flag); PASS_END(); }
    return r;
}
/* mprejoin (mpdet open item): while a host-only disaster runs, the host's tornado / UFO demolish from SIMDSTR.DLL code on
 * the game thread (sc3_dstr_track_destroy_tile 0x1001dfed -> vt+0x58, sc3_dstr_ufo_execute_attack 0x1001ab55 -> vt+0x5c).
 * That is the disaster, not a mayor: it runs at once as in stock and the host-only resync carries the result.
 * mpdis2: the same for every disaster, host-only or not. A lockstep disaster that demolishes from SIMDSTR on the game
 * thread (locusts run 1: 230 "local demolish" records on the host, 160 on the guest, none executed where they happened)
 * was swallowed and relayed to every peer as that PC's mayor command. No mayor action reaches vt+0x58 / +0x5c from
 * SIMDSTR.DLL code, so a SIMDSTR caller always passes through. */
static int from_disaster(DWORD ra, const char *what) {
    static int logged;
    DWORD rva;
    const char *mn = modname(ra, &rva);
    int dis = !lstrcmpiA(mn, "SIMDSTR.DLL");
    if (dis && logged++ < 8) mp_log("CMD> %s called from %s+0x%lX during %s disaster: the disaster's, passed through", what, mn, rva,
                                    turn_hostonly() ? "a host-only" : "a");
    return dis;
}
static DWORD __fastcall h_demolish(BYTE *dl, void *e, BYTE *om, LONG *rect, DWORD filter, DWORD priv, DWORD fr, LONG *cost, LONG *box) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC && from_disaster((DWORD)_ReturnAddress(), "demolish")) g = G_PASS;
    if (g == G_REC && g_in_step && g_stk.cls == 8) {   /* mpactions: a water stroke step's clearing (re-run at apply) */
        if (rect) memcpy(g_cap_m, rect, 24);
        g_cap_om = om_index(g_city_c, om);
        if (cost) *cost = 0;
        return 1;
    }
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
    if (g == G_REC && from_disaster((DWORD)_ReturnAddress(), "demolish_t")) g = G_PASS;
    if (g == G_REC && g_in_step) { if (cost) *cost = 0; return 1; }   /* mpfeedback: a stroke step's clearing (re-run at apply) */
    if (g == G_REC) {
        rb_begin(5); rb_u32(idx); rb_rect(rect); rb_u32(a2); rb_u8((BYTE)a3); rb_press(); rb_end();
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC5)orig_of(dl, 0x5c))(dl, e, idx, (DWORD)rect, a2, a3, (DWORD)cost); PASS_END(); }
    return r;
}
#define NET_MAXN 5000
/* ------------------------------------------------------------------ MPFORCE (stream mpforce, round 2026-12-09 part 2)
 * 1. Force tunnel / Force bridge in a session. sc3netmod's forced blocks plan from the drag's cells and the terrain
 *    (sc3netmod_forcespan.c "MPFORCE"), which a session keeps identical, so a `net` record carries the recording PC's mode
 *    and its bridge type pick, as a tail after the build-over byte (protocol v2, sc3mp_int.h):
 *        u8 0x46 'F', u8 mode (0 none, 1 tunnel, 2 bridge), u32 bridge look key (0 = the game's own pick), u16 price
 *        factor in hundredths (BRIDGEPRICE, the recording PC's bridgeprice.ini)
 *    net_apply calls sc3_force_span_mp_begin(mode, mine, key, f100) / _end around the vt+0xf0 call on every PC. The
 *    bridge type window (bridgepick) opens on the recording PC before the record is sent (sc3_bridgepick_mp_ask), never
 *    at apply. Questions at apply are answered yes (owner decision), refusals are shown on the recording PC only.
 * 2. One drag = one record. The road panel's Avenue / Boulevard rows (sc3resize roadmenu rdm_build94) are one vt+0xf0
 *    call per row; in a session each was its own `net` record, so session undo (one journal entry per record) undid one
 *    row. roadmenu now brackets its row loop with sc3mp_net_group(nrows, cell_cost) / sc3mp_net_group(0, 0): the rows'
 *    bodies are kept and sent as ONE record, class netrows 32:
 *        u8 nrows, u32 cell cost (the path's +0x94, what sc3_force_span_rows takes), nrows x {u16 len, `net` body}
 *    applied like rdm_build94 builds them: sc3_force_span_batch(1) + sc3_force_bridge_batch(1), the forced rows planned
 *    before row 1 (sc3_force_span_rows: 0 = build nothing), each row through net_apply, then the batches closed. One
 *    record = one sc3undo journal entry on every PC (sc3undo_mp_begin / _end around cmd_apply), so Ctrl+Z undoes the
 *    whole drag under the existing session-undo rules. A group of one row is sent as a plain `net` record.
 * Off: SC3MP_NETGROUP=0 (one record per row, as before); SC3NETMOD_MPFORCE=0 in sc3netmod (forced modes stock). */
#define SC3MP_C_NETROWS 32
#define NETROWS_MAX 8
typedef int  (__cdecl *PFN_fsget)(void);
typedef const char *(__cdecl *PFN_fsblk)(int);
typedef int  (__cdecl *PFN_bpask)(void *, int, const LONG *, const signed char *, int, int, DWORD *, int *);
static int force_mode_now(DWORD net) {   /* the mode this PC's own drag would be built with, 0 when its block would refuse */
    PFN_fsget g = (PFN_fsget)modfn("sc3netmod.dll", "sc3_force_span_get");
    PFN_fsblk b;
    int m;
    if (!g || (net != 1 && net != 2) || !modfn("sc3netmod.dll", "sc3_force_span_mp_begin")) return 0;
    m = g();
    if (m != 1 && m != 2) return 0;
    b = (PFN_fsblk)modfn("sc3netmod.dll", m == 1 ? "sc3_force_tunnel_blocked" : "sc3_force_bridge_blocked");
    if (b && b((int)net)) return 0;
    return m;
}
static struct {
    int on, rows, asked, declined, mode;
    LONG cost, cell_cost;
    DWORD key; int f100;
    DWORD len;
    BYTE b[65000];
} g_grp;
static int g_grp_enabled = -1;
static int g_in_ask;       /* the bridge type window is open from h_net: the turn engine waits (turn_pump) */
int cmd_busy(void) { return g_in_ask; }

static DWORD __fastcall h_net(BYTE *mgr, void *e, DWORD layer, DWORD a1, DWORD net, DWORD cost, LONG *box, LONG *cells, DWORD n, DWORD a7) {
    int g = cmd_gate();
    DWORD r, k;
    if (g == G_REC && n <= NET_MAXN) {
        BYTE **rows = NULL, *hg = NULL;
        static LONG xz[2 * NET_MAXN];
        static signed char hls[NET_MAXN];
        int mode = force_mode_now(net), f100 = 100;
        DWORD key = 0;
        if (g_grp.on && g_grp.declined) return 0;   /* the player said No to this drag's bridge window */
        __try { hg = hl_g(&rows); } __except (EXCEPTION_EXECUTE_HANDLER) { hg = NULL; }
        for (k = 0; k < n; k++) {
            LONG x = cells[3 * k] >> 8, z = cells[3 * k + 1] >> 8;
            signed char hl = -1;
            __try { if (rows) hl = (signed char)(rows[x][z] & 0x0f); } __except (EXCEPTION_EXECUTE_HANDLER) { hl = -1; }
            xz[2 * k] = x; xz[2 * k + 1] = z; hls[k] = hl;
        }
        if (g_grp.on && g_grp.asked) { key = g_grp.key; f100 = g_grp.f100; }
        else {   /* the bridge type window, before anything is sent (bridgepick; no window opens at apply) */
            PFN_bpask ask = (PFN_bpask)modfn("sc3netmod.dll", "sc3_bridgepick_mp_ask");
            int ok = 1;
            if (ask && (net == 1 || net == 2)) {
                g_in_ask = 1;
                __try { ok = ask(mgr, (int)net, xz, hls, (int)n, mode, &key, &f100); } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 1; key = 0; f100 = 100; }
                g_in_ask = 0;
            }
            if (!ok) {
                if (g_grp.on) g_grp.declined = 1;
                mp_log("CMD> net %lu (%lu cells): bridge window answered No, nothing sent", net, n);
                return 0;
            }
            if (g_grp.on && key) { g_grp.asked = 1; g_grp.key = key; g_grp.f100 = f100; }
        }
        rb_begin(3); rb_u32(net); rb_u32(cost); rb_u32(a1); rb_u32(a7); rb_u32(hg ? *(DWORD *)(hg + 0x2c) : 35); rb_u16((WORD)n);
        for (k = 0; k < n; k++) { rb_u32((DWORD)xz[2 * k]); rb_u32((DWORD)xz[2 * k + 1]); rb_u32((DWORD)cells[3 * k + 2]); rb_u8((BYTE)hls[k]); }
        rb_u16(0);   /* asks: the swallowed commit never asked (bridge questions are answered at apply, see cmd_apply) */
        {   int rf = resize_flags(); rb_u8((BYTE)(0x80 | (rf >= 0 && (rf & 1) ? 2 : 0))); }   /* v2: always written */
        rb_u8(0x46); rb_u8((BYTE)mode); rb_u32(key); rb_u16((WORD)f100);   /* MPFORCE tail */
        if (g_grp.on) {   /* a row of an Avenue / Boulevard drag: kept, sent with the others as one netrows record */
            DWORD bl = g_rb.n - 12;
            if (g_grp.rows < NETROWS_MAX && g_grp.len + 2 + bl <= sizeof(g_grp.b) - 64) {
                *(WORD *)(g_grp.b + g_grp.len) = (WORD)bl;
                memcpy(g_grp.b + g_grp.len + 2, g_rb.b + 12, bl);
                g_grp.len += 2 + bl; g_grp.rows++; g_grp.cost += (LONG)cost;
                if (mode) g_grp.mode = mode;
                return 1;
            }
            mp_log("CMD> net group full (%d rows, %lu bytes): row sent on its own", g_grp.rows, g_grp.len);
        }
        if (mode || key) mp_log("CMD> net %lu (%lu cells) recorded with force mode %d, bridge type 0x%lX, factor %d", net, n, mode, key, f100);
        g_rb_cost = (LONG)cost;   /* mpfeedback: the drag's own cost argument */
        rb_end();
        return 1;
    }
    if (g == G_REC || g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC8)orig_of(mgr, 0xf0))(mgr, e, layer, a1, net, cost, (DWORD)box, (DWORD)cells, n, a7); PASS_END(); }
    return r;
}
/* roadmenu's row loop (sc3resize_roadmenu.c rdm_build94): nrows >= 2 opens a group, 0 closes it and sends it.
   Returns 1 when the group is open (a session recording on the game thread), else 0 (nothing to do). */
__declspec(dllexport) int __cdecl sc3mp_net_group(int nrows, LONG cell_cost) {
    if (g_grp_enabled < 0) { char v[8]; g_grp_enabled = !(GetEnvironmentVariableA("SC3MP_NETGROUP", v, sizeof(v)) && v[0] == '0'); }
    if (nrows >= 2) {
        if (!g_grp_enabled || cmd_gate() != G_REC) { g_grp.on = 0; return 0; }
        g_grp.on = 1; g_grp.rows = 0; g_grp.asked = 0; g_grp.declined = 0; g_grp.mode = 0; g_grp.len = 0;
        g_grp.cost = 0; g_grp.cell_cost = cell_cost; g_grp.key = 0; g_grp.f100 = 100;
        return 1;
    }
    if (!g_grp.on) return 0;
    g_grp.on = 0;
    if (g_grp.declined || !g_grp.rows) return 1;
    if (g_grp.rows == 1) {   /* one row reached the commit: a plain net record */
        rb_begin(3); rb_put(g_grp.b + 2, *(WORD *)g_grp.b);
    } else {
        rb_begin(SC3MP_C_NETROWS); rb_u8((BYTE)g_grp.rows); rb_u32((DWORD)g_grp.cell_cost); rb_put(g_grp.b, g_grp.len);
    }
    mp_log("CMD> %s recorded: %d row(s), force mode %d, bridge type 0x%lX, %lu bytes", g_grp.rows == 1 ? "net" : "netrows",
           g_grp.rows, g_grp.mode, g_grp.key, g_rb.n);
    g_rb_cost = g_grp.cost;
    rb_end();
    return 1;
}
static DWORD place_common(BYTE *bl, void *e, unsigned slot, int kind, LONG *coord, DWORD *key, LONG *bounds, LONG *cost, DWORD fr) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        PFN_bctx bf = (PFN_bctx)modfn("sc3resize.dll", "sc3resize_mp_bctx");
        SC3MP_CTX c;
        rb_begin(4); rb_put(coord, 12); rb_put(key, 12); rb_u8((BYTE)fr); rb_u32((DWORD)kind);
        ctx_init(&c, 1, 0);
        if (bf && bf((DWORD)key, &c)) {
            rb_u8((BYTE)(0x81 | (c.plopover ? 2 : 0) | (c.move ? 4 : 0))); rb_u8((BYTE)(c.rot & 3));
            if (c.move) { rb_put(c.cell, 16); rb_u32(c.type); rb_put(c.key, 12); rb_u32((DWORD)c.price_pct); rb_u8((BYTE)c.clearcost); }
            mp_log("CMD> building tool context: rotation %d, build over zones %d%s", c.rot, c.plopover,
                   c.move ? " (Mover)" : "");
        } else if (bf) rb_u8(0x80);   /* sc3resize loaded, not a building tool's call (script, mod): stock apply */
        rb_end();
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
/* building layer vt+0x48 PlaceMulti (SIMGEOM 0x10006b7e, ret 0x20)(coord3*, key0*, key1*, key2*, key3*, bounds6* out,
 * &cost out, BYTE free): the 4-piece tool's commit (SIMGEOM 0x1000a62a: the check vt+0x34 with the same arguments, the
 * budget check, then this call). It places without checking again. The tool picks the piece order when it is created
 * (cRZRandom, SIMGEOM 0x1000a896), so the record carries the four keys as the tool passed them: class multi 30 =
 * coord(12) key0..key3 (4 x 12) free(1). */
static DWORD __fastcall h_placemulti(BYTE *bl, void *e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) {
        const LONG *co = (const LONG *)a0;
        rb_begin(SC3MP_C_MULTI);
        rb_put((const void *)a0, 12); rb_put((const void *)a1, 12); rb_put((const void *)a2, 12); rb_put((const void *)a3, 12);
        rb_put((const void *)a4, 12); rb_u8((BYTE)a7);
        rb_end();
        mp_log("CMD> 4-piece plop recorded at (%ld,%ld): pieces %lX %lX %lX %lX", co[0] >> 8, co[1] >> 8, ((const DWORD *)a1)[2],
               ((const DWORD *)a2)[2], ((const DWORD *)a3)[2], ((const DWORD *)a4)[2]);
        if (a6 && !IsBadWritePtr((void *)a6, 4)) *(LONG *)a6 = 0;
        return 1;
    }
    if (g == G_REF) { g_refused++; return 0; }
    { PASS_BEGIN(); r = ((TC8)orig_of(bl, 0x48))(bl, e, a0, a1, a2, a3, a4, a5, a6, a7); PASS_END(); }
    return r;
}
static DWORD dirt_common(int cls, unsigned slot, BYTE *db, void *e, LONG *bounds, LONG *out, LONG *cost, DWORD flag) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC && g_in_step && (cls == 6 || cls == 7 || (cls == 8 && g_stk.cls == 8))) {   /* mpfeedback: a stroke step, taken by the stroke command */
        if (cls == 8 && bounds) memcpy(g_cap_b, bounds, 24);   /* mpactions: water */
        g_step_commit = 1;
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REC) {
        rb_begin(cls); rb_rect(bounds); rb_rect(out); rb_u8((BYTE)flag); rb_press(); rb_end();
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
    if (g == G_REC && g_in_step && g_stk.cls == 9) {   /* mpactions: the level tool's Apply, taken by the stroke command */
        if (bounds) memcpy(g_cap_b, bounds, 24);
        g_step_commit = 1;
        if (cost) *cost = 0;
        return 1;
    }
    if (g == G_REC) {
        rb_begin(9); rb_rect(bounds); rb_u8((BYTE)h); rb_rect(out); rb_u8((BYTE)flag); rb_press(); rb_end();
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
    if (g == G_REC && g_in_step && g_stk.cls == 8) return 1;   /* mpactions: a water stroke step's margin cells (re-run at apply) */
    if (g != G_PASS && water_tool_active()) {
        if (g == G_REF) { g_refused++; return 0; }
        rb_begin(10); rb_u32((DWORD)x); rb_u32((DWORD)zz); rb_u8(v ? *v : 0); rb_press(); rb_end();
        return 1;
    }
    { PASS_BEGIN(); r = ((TC3)orig_of(z, slot))(z, e, (DWORD)x, (DWORD)zz, (DWORD)v); PASS_END(); }
    return r;
}
static DWORD __fastcall h_zonecell(BYTE *z, void *e, LONG x, LONG zz, BYTE *v) { return zonecell_common(z, e, 0x3c, x, zz, v); }
static DWORD __fastcall h_trees(BYTE *f, void *e, LONG *coord) {
    int g = cmd_gate();
    DWORD r;
    if (g == G_REC) { rb_begin(11); rb_put(coord, 12); rb_press(); rb_end(); return 1; }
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
/* petitioner manager (city +0x1b4, SIMADV vtable 0x10031504). ButtonPressed (vt+0x24, SIMADV 0x1002096a) does not check
 * that the id is an open petition: a stale id re-applies its effect (215 deposits 100,000 every time). In a session two
 * mayors can answer the same petition in one turn, so the apply checks it is still open first, by reading the queue the
 * way SIMADV FUN_100230b0 / FUN_1001e401 walk it: queue = mgr+0x28, sentinel node = **(queue+4), node {next, prev,
 * record*}, record +0 id, +0x13 closed. (vt+0x1c GetPetitionerStructureFromId is NOT a lookup to call with a DWORD: it fills
 * a structure of 0x44+ bytes at its out pointer, FUN_10023539; a 4-byte out smashed the stack in run 2.) 1 open, 0 closed or
 * not queued, -1 unreadable. */
static int pet_open(BYTE *p, DWORD id) {
    __try {
        BYTE *q = *(BYTE **)(p + 0x28), *s, *nd;
        int k = 0;
        if (!q) return 0;
        s = **(BYTE ***)(q + 4);
        for (nd = *(BYTE **)s; nd != s && k < 4096; nd = *(BYTE **)nd, k++) {
            BYTE *rec = *(BYTE **)(nd + 8);
            if (rec && *(DWORD *)rec == id) return rec[0x13] == 0;
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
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
/* mpactions: City Properties (SIMUI cIGZGameCommand::Execute 0x10011bc5, command 0x855a2dc4 mode 0). On OK it calls the
 * scheme's SetCityScheme (vt+0x18 (landscape, flora, building set, progress = mode == 0)) and, in a running city, the
 * city's SetCityName / SetMayorName / SetCityDescription (vt+0x7c / +0x8c / +0x84, cIGZString const &: cRZString reads
 * vt+0x1c length and vt+0x18 data [CONFIRMED @ SIMCITY 0x10005116]) before autobudget / disasters (classes 19 / 20).
 * The scheme is the SIMUI service DAT_100bfc8c (FUN_1008e77f) vt+0x80. Only calls from SIMUI (the dialog) or this DLL's
 * test driver are player commands; a load and New City (progress 0) set them on every PC anyway. STYLEPICK (sc3netmod)
 * wraps the same slot and tells City Properties from other callers by the return address: the record carries the
 * dialog's Mix value it took (sc3netmod_stylepick_take_pending) and the apply marks its call as the dialog's
 * (sc3netmod_stylepick_mp_apply), so STYLEPICK picks the style without a re-skin on every PC.
 * STYLESETS (2026-12-06): the record also carries the dialog's style boxes as keys (sc3netmod_styles_take_pending_keys:
 * u8 count, 0xFF = none, then count u32 keys; the three stock styles have fixed keys), mapped back to boxes on every PC
 * (sc3netmod_styles_keys_mask). The session refuses a join when the added styles differ (sc3mp_session.c "style"
 * manifest lines), so a key a PC lacks only shows up in the log. */
static BYTE *scheme_obj(void) {
    DWORD f = VA("SIMUI.DLL", 0x1008e77f);
    BYTE *svc;
    if (!f) return NULL;
    svc = ((BYTE *(__cdecl *)(void))f)();
    return svc ? cget(svc, 0x80) : NULL;
}
static int from_props_ui(DWORD ra) {
    DWORD rva;
    const char *mn = modname(ra, &rva);
    return !lstrcmpiA(mn, "SIMUI.DLL") || !lstrcmpiA(mn, "sc3mp.dll");
}
static DWORD __fastcall h_scheme(BYTE *sc, void *e, DWORD land, DWORD flora, DWORD set, DWORD prog) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS && (prog & 0xff) && from_props_ui((DWORD)_ReturnAddress())) {
        typedef int (__cdecl *FT)(void);
        typedef int (__cdecl *FK)(DWORD *, int);
        FT take = (FT)modfn("sc3netmod.dll", "sc3netmod_stylepick_take_pending");
        FK takek = (FK)modfn("sc3netmod.dll", "sc3netmod_styles_take_pending_keys");   /* STYLESETS */
        FK taket = (FK)modfn("sc3netmod.dll", "sc3netmod_trees_take_pending_keys");    /* TREEMIX */
        int mix = take ? take() : -1, nk = -1, nt = -1, i;
        DWORD keys[32], tkeys[8];
        if (takek) nk = takek(keys, 32);
        if (taket) nt = taket(tkeys, 8);
        if (g == G_REF) { g_refused++; return 0; }
        rb_begin(SC3MP_C_SCHEME); rb_u32(land); rb_u32(flora); rb_u32(set); rb_u8((BYTE)prog); rb_u8((BYTE)(signed char)mix);
        rb_u8((BYTE)(nk < 0 ? 0xFF : nk)); for (i = 0; i < nk; i++) rb_u32(keys[i]);
        rb_u8(0x54); rb_u8((BYTE)(nt < 0 ? 0xFF : nt)); for (i = 0; i < nt && i < 8; i++) rb_u32(tkeys[i]);   /* TREEMIX: 'T', tree boxes */
        rb_end();
        mp_log("CMD> City Properties style recorded: landscape %08lX flora %08lX set %08lX, mix %d, %d style box key(s), %d tree box key(s)", land, flora, set, mix, nk, nt);
        return 1;
    }
    { PASS_BEGIN(); r = ((TC4)orig_of(sc, 0x18))(sc, e, land, flora, set, prog); PASS_END(); }
    return r;
}
static DWORD name_common(BYTE *c, void *e, unsigned slot, int field, void **str, DWORD ra) {
    int g = cmd_gate();
    DWORD r = 0;
    if (g != G_PASS && from_props_ui(ra) && str) {
        const char *t = NULL;
        DWORD n = 0;
        if (g == G_REF) { g_refused++; return 0; }
        __try { n = ((TC0)vslot(str, 0x1c))(str, NULL); t = (const char *)((TC0)vslot(str, 0x18))(str, NULL); }
        __except (EXCEPTION_EXECUTE_HANDLER) { t = NULL; }
        if (!t || n > 1000) n = 0;
        rb_begin(SC3MP_C_CITYNAME); rb_u8((BYTE)field); rb_u16((WORD)n); if (n) rb_put(t, n); rb_end();
        mp_log("CMD> City Properties %s recorded (%lu chars)", field == 0 ? "city name" : field == 1 ? "description" : "mayor", n);
        return 1;
    }
    { PASS_BEGIN(); r = ((TC1)orig_of(c, slot))(c, e, (DWORD)str); PASS_END(); }
    return r;
}
static DWORD __fastcall h_cityname(BYTE *c, void *e, void **s) { return name_common(c, e, 0x7c, 0, s, (DWORD)_ReturnAddress()); }
static DWORD __fastcall h_citydesc(BYTE *c, void *e, void **s) { return name_common(c, e, 0x84, 1, s, (DWORD)_ReturnAddress()); }
static DWORD __fastcall h_mayor(BYTE *c, void *e, void **s) { return name_common(c, e, 0x8c, 2, s, (DWORD)_ReturnAddress()); }
/* a two-slot cIGZString for the apply (cRZString(cIGZString const &) reads only vt+0x1c and vt+0x18) */
typedef struct { void **vt; const char *p; DWORD n; } MP_STR;
static const char *__fastcall mps_data(MP_STR *s) { return s->p; }
static DWORD __fastcall mps_len(MP_STR *s) { return s->n; }
static void *g_mps_vt[8];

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

/* mpfeedback: cISC3BudgetLayer::GetTotalFunds (budget vt+0x10, returns __int64). While this PC has actions pending, the
 * control bar's funds field (SIMUI 0x10026d43, 0xfd bytes) and the tools' CheckBudget copies (55 bytes each) get the funds
 * minus the pending costs; every other caller (sim thread, apply, windows) gets the real value. See sc3mp_fb.c. */
static DWORD g_ui_lo[5], g_ui_hi[5];
static int   g_nui;
static __int64 __fastcall h_funds(BYTE *b, void *e) {
    __int64 f = ((TF64)orig_of(b, 0x10))(b, e);
    DWORD ra = (DWORD)_ReturnAddress();
    LONG p;
    int i;
    if (g_mode == CMD_PASS || g_applying || GetCurrentThreadId() != g_game_tid || (p = fb_pending_cost()) <= 0) return f;
    for (i = 0; i < g_nui; i++) if (ra >= g_ui_lo[i] && ra < g_ui_hi[i]) {
        static int nlog;
        if (nlog++ < 12) mp_log("FB> funds shown to %s: %I64d - %ld pending = %I64d", i ? "a tool's CheckBudget" : "the control bar", f, p, f - p);
        return f - p;
    }
    return f;
}
static void funds_ranges(void) {
    static const struct { const char *m; DWORD va, n; } r[5] = {
        { "SIMUI.DLL", 0x10026d43, 0xfd },        /* control bar funds field */
        { "SIMDIRT.DLL", 0x1001c243, 0x37 },      /* cSLCityViewSelectionHandler::CheckBudget copies */
        { "SIMGEOM.DLL", 0x100214b8, 0x37 },
        { "SIMNTWRK.DLL", 0x100259b8, 0x37 },
        { "SIMRCI.DLL", 0x1003f621, 0x37 } };
    int i;
    g_nui = 0;
    for (i = 0; i < 5; i++) {
        DWORD a = VA(r[i].m, r[i].va);
        if (!a) continue;
        g_ui_lo[g_nui] = a; g_ui_hi[g_nui] = a + r[i].n; g_nui++;
    }
}
/* for sc3mp_fb.c */
int   cmd_fb_applying(void) { return g_applying; }
DWORD cmd_fb_game_tid(void) { return g_game_tid; }
int   cmd_fb_session(void) { return g_mode != CMD_PASS; }

/* network manager vt+0xac (SIMNTWRK FUN_1000abde, the On-ramp build; sc3netmod TMPL wraps it for templates)(sel, DWORD
 * *cost, a3, a4). It compares *cost with the funds, reads up to 5 points through sel vt+0x14 (reset) / vt+0xc (next: 12-byte
 * points {x<<8, z<<8, y}), needs exactly 3. sel is a point list, vtable SIMNTWRK 0x1002c184: +4 begin, +8 end, +0x10 read
 * index (FUN_10020ed0 / FUN_10020f2f). Class ramp 31 = u32 cost, u8 n, n points. A straight strip (the three points share
 * x or z, the test at 0x1000abde after the read) is placed from the points and the ground alone; the corner case reads more
 * (L-shaped selections at interchanges, NET_RAMPS.md: decoded, never built) and stays refused in a session.
 * A netmod template goes through: tm_build records it itself (sc3mp_gate, class tmpl). */
#pragma pack(push, 1)
typedef struct { DWORD vt, begin, end, cap, idx; } RampSel;
#pragma pack(pop)
static DWORD __fastcall h_ramp(BYTE *mgr, void *e, DWORD sel, DWORD cost, DWORD a3, DWORD a4) {
    int g = cmd_gate();
    DWORD r;
    if (g != G_PASS) {
        typedef int (__cdecl *PFN_ta)(void);
        PFN_ta ta = (PFN_ta)modfn("sc3netmod.dll", "sc3netmod_tmpl_active");
        const RampSel *s = (const RampSel *)sel;
        DWORD n = 0;
        int straight = 0;
        if (ta && ta()) return ((TC4)orig_of(mgr, 0xac))(mgr, e, sel, cost, a3, a4);   /* no depth: tm_build records */
        __try {
            if (s->vt == VA("SIMNTWRK.DLL", 0x1002c184) && s->end >= s->begin) n = (s->end - s->begin) / 12;
            if (n == 3) {
                const LONG *p = (const LONG *)s->begin;
                straight = ((p[0] >> 8) == (p[3] >> 8) && (p[0] >> 8) == (p[6] >> 8)) ||
                           ((p[1] >> 8) == (p[4] >> 8) && (p[1] >> 8) == (p[7] >> 8));
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { n = 0; }
        if (g == G_REC && n == 3 && straight) {
            const LONG *p = (const LONG *)s->begin;
            rb_begin(SC3MP_C_RAMP);
            rb_u32(cost && !IsBadReadPtr((void *)cost, 4) ? *(DWORD *)cost : 0);
            rb_u8((BYTE)n);
            rb_put(p, 12 * n);
            rb_end();
            mp_log("CMD> on-ramp recorded: (%ld,%ld) (%ld,%ld) (%ld,%ld)", p[0] >> 8, p[1] >> 8, p[3] >> 8, p[4] >> 8, p[6] >> 8, p[7] >> 8);
            return 1;
        }
        g_refused++;
        if (g == G_REC && n)
            mp_notice(SC3KEY("mp.ramp_corner"), "En multijugador las rampas de acceso solo se construyen en tramos rectos",
                      "In multiplayer, on-ramps can only be built on straight stretches");
        if (cost && !IsBadWritePtr((void *)cost, 4)) *(DWORD *)cost = 0;
        mp_log("CMD> on-ramp refused: %lu point(s)%s", n, n == 3 ? ", not in one line" : "");
        return 0;
    }
    { PASS_BEGIN(); r = ((TC4)orig_of(mgr, 0xac))(mgr, e, sel, cost, a3, a4); PASS_END(); }
    return r;
}

/* cGZCheatCodeManager::SendCheatNotifications (SC3U 0x0046ac27, vtable 0x004d7900 slot 0x28)(cIGZString const &, id):
 * the one point every cheat code goes through before any handler runs (DoDefaultCheatCodeProcessing vt+0x30 at
 * 0x0046af3d, and the cheat dialog's Enter, cSC3CheatCodeEntryDialog::GZOnCommand 0x00428576 -> vt+0x30). The handlers
 * change the city on one PC only (money, terrain, disasters, the date, rewards), so in a session every code is refused
 * with a chat line. The exe is not relocated, so the vtable is a fixed address. */
#define EXE_CHEATMGR_VT 0x004d7900UL   /* .rdata: slot 0x28 = 0x0046ac27, 0x2c = 0x0046ac89, 0x30 = 0x0046adbe (PE scan) */
static DWORD g_cheat_vt_obj = EXE_CHEATMGR_VT;   /* a fake object: its first dword is the vtable, for vhook / orig_of */
static DWORD __fastcall h_cheat(BYTE *cm, void *e, DWORD str, DWORD id) {
    typedef DWORD (__fastcall *F)(void *, void *, DWORD, DWORD);
    F f = (F)orig_of(&g_cheat_vt_obj, 0x28);
    if (g_mode != CMD_PASS) {
        g_refused++;
        mp_log("CMD> cheat code 0x%08lX refused: a multiplayer session is running", id);
        if (GetCurrentThreadId() == g_game_tid)
            mp_notice(SC3KEY("mp.no_cheat"), "Los trucos est\xe1n desactivados en multijugador", "Cheat codes are off in multiplayer");
        return 0;
    }
    return f ? f(cm, e, str, id) : 0;
}

/* mods: one of our mods' actions at its commit point (sc3mp_mod.h). Same gate as the stock hooks: game thread, top level,
 * not applying, session recording. SC3MP_RUN = do it now, SC3MP_RECORDED = sent for the turn, SC3MP_REFUSED = not now. */
__declspec(dllexport) int __cdecl sc3mp_mod_cmd(int cls, const void *body, int len) {
    int g;
    if (cls == SC3MP_C_UNDO) {
        /* MPUNDO: undo / redo of the mayor's own actions, a session command sent only while the session is paused (the
           journal lives only then, sc3undo.c "multiplayer session"). Never run locally while a session runs. */
        BYTE redo = (BYTE)(len > 0 && body && *(const BYTE *)body);
        if (g_mode == CMD_PASS) return SC3MP_RUN;
        g = cmd_gate();
        if (g != G_REC || !turn_paused()) {
            g_refused++;
            if (GetCurrentThreadId() == g_game_tid) {
                if (g == G_REC) mp_notice(SC3KEY("mp.undo_pause"), "Pausa la partida para deshacer o rehacer", "Pause the game to undo or redo");
                else mp_notice(SC3KEY("mp.not_now"), "Ahora no (entre turnos)", "Not now (between turns)");
            }
            mp_log("CMD> %s refused: %s", redo ? "redo" : "undo", g == G_REC ? "the session is not paused" : "between turns");
            return SC3MP_REFUSED;
        }
        rb_begin(cls); rb_u8(redo); rb_end();
        mp_log("CMD> %s recorded (own actions, applied at the next sub-turn on every PC)", redo ? "redo" : "undo");
        return SC3MP_RECORDED;
    }
    g = cmd_gate();
    if (g == G_PASS) return SC3MP_RUN;
    if (g == G_REF || len < 0 || len > 4096 || (len && !body)) { g_refused++; return SC3MP_REFUSED; }
    rb_begin(cls); rb_put(body, (DWORD)len); rb_end();
    mp_log("CMD> mod action %s recorded (%d bytes)", cmd_class_name(cls), len);
    return SC3MP_RECORDED;
}
/* 1 while a session's turns run (commands are recorded or refused), 0 otherwise */
__declspec(dllexport) int __cdecl sc3mp_session_running(void) { return g_mode != CMD_PASS; }
/* MPUNDO (sc3undo's buttons): this PC's player id (-1 none) and whether the session is paused */
__declspec(dllexport) int __cdecl sc3mp_my_id(void) { return g_mode != CMD_PASS ? mp_my_id() : -1; }
__declspec(dllexport) int __cdecl sc3mp_session_paused(void) { return g_mode != CMD_PASS && turn_paused(); }
/* MPFORCE (sc3resize roadmenu's untick): 0 = not inside sc3mp's apply, 1 = applying another mayor's record, 2 = this PC's */
static int g_apply_player = -1;
__declspec(dllexport) int __cdecl sc3mp_applying(void) { return !g_applying ? 0 : g_apply_player == mp_my_id() ? 2 : 1; }

/* ------------------------------------------------------------------ install (game thread, a city loaded) */
void cmd_set_game_tid(DWORD tid) { g_game_tid = tid; }
void cmd_set_mode(int mode) {
    if (g_mode != mode) mp_log("CMD> mode %s -> %s", g_mode == CMD_PASS ? "pass" : g_mode == CMD_RECORD ? "record" : "refuse",
                               mode == CMD_PASS ? "pass" : mode == CMD_RECORD ? "record" : "refuse");
    if (mode == CMD_PASS && g_mode != CMD_PASS) {   /* mpfeedback: the session ended: nothing will come back */
        if (g_stk.on && g_stk.n) mp_log("CMD> stroke of %d step(s) dropped: the session ended", g_stk.n);
        g_stk.on = 0; g_stk.n = 0; g_stk.dl = 0;
        fb_clear();
    }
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
        ok &= vhook(net_manager(city), 0xac, (void *)h_ramp, "on-ramp");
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
        ok &= vhook(city, 0x7c, (void *)h_cityname, "city name");          /* mpactions */
        ok &= vhook(city, 0x84, (void *)h_citydesc, "city description");
        ok &= vhook(city, 0x8c, (void *)h_mayor, "mayor name");
        ok &= vhook(scheme_obj(), 0x18, (void *)h_scheme, "city scheme");
        if (msgsrv) ok &= vhook(msgsrv, 0x10, (void *)h_post, "msg post");
        ok &= vhook(&g_cheat_vt_obj, 0x28, (void *)h_cheat, "cheat codes");   /* mpactions; chained to whatever wraps it */
        ok &= stroke_install();                                   /* mpfeedback */
        if (!g_nui) funds_ranges();
        ok &= vhook(cget(city, 0x15c), 0x10, (void *)h_funds, "funds (shown)");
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
/* owner decision 2026-12-03 (MP_DESIGN "after mpturn"): in a session the bridge and tunnel questions are answered "yes" on
   every peer, no prompt. The same slot carries sc3netmod HWASK's questions (interchange / crossing), answered the same. */
static DWORD __fastcall ask_answer(void *mgr, void *e, DWORD msg, LONG cost) {
    (void)mgr; (void)e;
    g_asks++;
    mp_log("CMD> network question 0x%lX (cost %ld) answered 1 (yes) at apply", msg, cost);
    return 1;
}
/* MPFORCE: sc3netmod's apply context (sc3netmod_forcespan.c) around a record's vt+0xf0 call(s) */
typedef int  (__cdecl *PFN_fsbeg)(int, int, DWORD, int);
typedef void (__cdecl *PFN_fsend)(void);
static int fs_begin(int mode, DWORD key, int f100) {
    PFN_fsbeg f = (PFN_fsbeg)modfn("sc3netmod.dll", "sc3_force_span_mp_begin");
    return f ? f(mode, g_apply_player == mp_my_id(), key, f100) : 0;
}
static void fs_end(void) { PFN_fsend f = (PFN_fsend)modfn("sc3netmod.dll", "sc3_force_span_mp_end"); if (f) f(); }
/* the force tail of a net body (after the asks and the build-over byte): 1 = found */
static int net_tail(const BYTE *b, DWORD len, int *mode, DWORD *key, int *f100) {
    DWORD at, n, nask;
    *mode = 0; *key = 0; *f100 = 100;
    if (len < 22) return 0;
    n = *(const WORD *)(b + 20);
    at = 22 + n * 13;
    if (at + 2 > len) return 0;
    nask = *(const WORD *)(b + at);
    at += 2 + nask * 9;
    if (at < len && (b[at] & 0x80)) at++;
    if (at + 8 > len || b[at] != 0x46) return 0;
    *mode = b[at + 1]; *key = *(const DWORD *)(b + at + 2); *f100 = *(const WORD *)(b + at + 6);
    return 1;
}
/* the question slot vt+0x140 answered by ask_answer, nestable (a netrows record swaps it around its planner and rows) */
static int g_ask_depth;
static DWORD g_ask_orig, g_ask_old;
static void ask_swap(BYTE *mgr, int on) {
    DWORD *slot = (DWORD *)(*(DWORD **)mgr) + 0x140 / 4;
    if (on) {
        if (g_ask_depth++) return;
        g_ask_orig = *slot;
        VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &g_ask_old);
        *slot = (DWORD)ask_answer;
    } else {
        if (g_ask_depth <= 0 || --g_ask_depth) return;
        *slot = g_ask_orig;
        VirtualProtect(slot, 4, g_ask_old, &g_ask_old);
    }
}
static DWORD net_apply_row(BYTE *city, const BYTE *b, DWORD len, char *out, int cap, int ingroup);
static DWORD net_apply(BYTE *city, const BYTE *b, DWORD len, char *out, int cap) { return net_apply_row(city, b, len, out, cap, 0); }
static DWORD net_apply_row(BYTE *city, const BYTE *b, DWORD len, char *out, int cap, int ingroup) {
    BYTE *mgr = net_manager(city), *hg, **rows = NULL;
    DWORD net = *(DWORD *)b, cost = *(DWORD *)(b + 4), a1 = *(DWORD *)(b + 8), a7 = *(DWORD *)(b + 12), hcode = *(DWORD *)(b + 16);
    WORD n = *(WORD *)(b + 20), k;
    const BYTE *c = b + 22;
    LONG *cells, box[6];
    BYTE *saved;
    DWORD code, r = 0;
    SC3MP_CTX nc;
    int hasctx = 0, fmode = 0, ff100 = 100, fs = 0, ftail;
    DWORD fkey = 0;
    LONG hb[6] = { 0x7fffffff, 0x7fffffff, 0x7fffffff, (LONG)0x80000000, (LONG)0x80000000, 0x7fffffff };
    if (!mgr) { _snprintf(out, cap, "no network manager"); return 0; }
    if (22 + (DWORD)n * 13 + 2 > len) { _snprintf(out, cap, "short record"); return 0; }
    {   DWORD at = 22 + (DWORD)n * 13, nask = *(WORD *)(b + at);
        at += 2 + nask * 9;
        if (at < len && (b[at] & 0x80)) { ctx_init(&nc, 3, (b[at] & 2) != 0); hasctx = -1; } }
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
    ask_swap(mgr, 1);   /* bridge / tunnel questions: answered here, no modal dialog */
    if (!ingroup) g_asks = 0;
    if (hasctx) hasctx = ctx_begin(&nc);   /* ROADOVER: the recording PC's build-over switch */
    ftail = net_tail(b, len, &fmode, &fkey, &ff100);
    if (ftail && !ingroup) fs = fs_begin(fmode, fkey, ff100);   /* MPFORCE: the recording PC's mode and bridge type */
    __try {
        /* through the slot (sc3mp passes through while applying): ROADOVER and sc3netmod's wrappers run as for the tool */
        r = ((TC8)vslot(mgr, 0xf0))(mgr, NULL, *(DWORD *)(mgr + 0x3c), a1, net, cost, (DWORD)box, (DWORD)cells, n, a7) & 0xff;
    } __finally {
        if (fs) fs_end();
        if (hasctx) ctx_end((int)r);
        ask_swap(mgr, 0);
        for (k = n; k-- > 0;) {
            LONG x = cells[3 * k] >> 8, z = cells[3 * k + 1] >> 8;
            rows[x][z] = (BYTE)((saved[k] & 0x0f) | 0x10);
        }
        *(DWORD *)(hg + 0x2c) = code;
        if (n) ((TC1)vslot(hg, 0x58))(hg, NULL, (DWORD)hb);
        free(cells); free(saved);
    }
    {   char fx[64] = "";
        if (fmode || fkey) _snprintf(fx, sizeof(fx), ", force %s%s", fmode == 1 ? "tunnel" : fmode == 2 ? "bridge" : "none",
                                     fkey ? ", bridge type recorded" : "");
        fx[sizeof(fx) - 1] = 0;
        _snprintf(out, cap, "net %lu, %u cells, ret %lu, %d question(s)%s%s", net, n, r, g_asks,
                  hasctx ? (nc.plopover ? ", build over zones" : ", ctx") : "", fx); }
    return r;
}

/* MPFORCE: one Avenue / Boulevard drag (class netrows 32), applied as roadmenu's rdm_build94 builds its rows */
typedef void (__cdecl *PFN_batch)(int);
typedef int  (__cdecl *PFN_rows)(void *, int, int, const DWORD *, const int *, const int *, LONG);
static DWORD netrows_apply(BYTE *city, const BYTE *b, DWORD blen, char *out, int cap) {
    BYTE *mgr = net_manager(city);
    int nrows = blen >= 5 ? b[0] : 0, k, built = 0, mode = 0, f100 = 100, fs = 0, plan = 1, any = 0, o = 0;
    LONG cell_cost = blen >= 5 ? *(const LONG *)(b + 1) : 0;
    const BYTE *rb_[NETROWS_MAX];
    DWORD rl[NETROWS_MAX], at = 5, key = 0, net = 0, npts = 0;
    int rbeg[NETROWS_MAX], rend[NETROWS_MAX];
    DWORD *pts;
    PFN_batch bf = (PFN_batch)modfn("sc3netmod.dll", "sc3_force_span_batch");
    PFN_batch bb = (PFN_batch)modfn("sc3netmod.dll", "sc3_force_bridge_batch");
    PFN_rows rf = (PFN_rows)modfn("sc3netmod.dll", "sc3_force_span_rows");
    if (!mgr) { _snprintf(out, cap, "no network manager"); return 0; }
    if (nrows < 1 || nrows > NETROWS_MAX) { _snprintf(out, cap, "netrows: bad row count %d", nrows); return 0; }
    for (k = 0; k < nrows; k++) {
        int m; DWORD kk; int ff;
        if (at + 2 > blen) { _snprintf(out, cap, "netrows: short record"); return 0; }
        rl[k] = *(const WORD *)(b + at); rb_[k] = b + at + 2; at += 2 + rl[k];
        if (at > blen || rl[k] < 22) { _snprintf(out, cap, "netrows: short row %d", k + 1); return 0; }
        if (net_tail(rb_[k], rl[k], &m, &kk, &ff) && !any) { mode = m; key = kk; f100 = ff; any = 1; }
        if (!net) net = *(const DWORD *)rb_[k];
        npts += *(const WORD *)(rb_[k] + 20);
    }
    pts = (DWORD *)malloc(12 * (npts ? npts : 1));
    if (!pts) { _snprintf(out, cap, "netrows: out of memory"); return 0; }
    npts = 0;
    for (k = 0; k < nrows; k++) {   /* the rows' points in build order, as rdm_build94 hands them to sc3_force_span_rows */
        WORD n = *(const WORD *)(rb_[k] + 20), i;
        rbeg[k] = (int)npts;
        for (i = 0; i < n; i++) {
            const BYTE *c = rb_[k] + 22 + 13 * i;
            pts[3 * npts] = (DWORD)(*(const LONG *)c << 8); pts[3 * npts + 1] = (DWORD)(*(const LONG *)(c + 4) << 8);
            pts[3 * npts + 2] = *(const DWORD *)(c + 8); npts++;
        }
        rend[k] = (int)npts;
    }
    ask_swap(mgr, 1);
    g_asks = 0;
    if (any) fs = fs_begin(mode, key, f100);
    __try {
        if (bf) bf(1);
        if (bb) bb(1);
        if (rf && nrows >= 2) plan = rf(mgr, (int)net, nrows, pts, rbeg, rend, cell_cost);
        if (plan) {
            for (k = 0; k < nrows; k++) {
                char d[200];
                if (net_apply_row(city, rb_[k], rl[k], d, sizeof(d), 1) & 0xff) built++;
                if (o < cap - 40) o += _snprintf(out + o, cap - o, "%s[row %d: %s]", k ? " " : "", k + 1, d);
            }
        }
    } __finally {
        if (bb) bb(0);
        if (bf) bf(0);
        if (fs) fs_end();
        ask_swap(mgr, 0);
        free(pts);
    }
    if (!plan) _snprintf(out, cap, "netrows %d rows, net %lu, force %d: the forced rows were refused before row 1, nothing built", nrows, net, mode);
    else if (o < cap - 80) _snprintf(out + o, cap - o, " netrows: %d of %d rows built, force %d%s", built, nrows, mode, key ? ", bridge type recorded" : "");
    out[cap - 1] = 0;
    return built ? 1 : 0;
}

/* MPUNDO: sc3undo's session journal around each applied record, and the undo record itself */
typedef int  (__cdecl *PFN_ubegin)(int player, int cls, DWORD press, int paused);
typedef void (__cdecl *PFN_uend)(void);
typedef int  (__cdecl *PFN_uundo)(int player, int redo, int paused, int *other, char *msg, int cap);
static int journal_cls(int cls) { return (cls >= 1 && cls <= 11) || cls == SC3MP_C_TMPL || cls == SC3MP_C_STROKE || cls == SC3MP_C_NETROWS; }   /* city edits sc3undo can replay */
static const char *player_name(int id, char *buf, int cap) {
    mp_player_t pl[MP_MAX_PLAYERS];
    int n = mp_players(pl, MP_MAX_PLAYERS), i;
    for (i = 0; i < n; i++) if (pl[i].id == id && pl[i].name[0]) { lstrcpynA(buf, pl[i].name, cap); return buf; }
    _snprintf(buf, cap, "%d", id); buf[cap - 1] = 0;
    return buf;
}
static DWORD undo_apply(int player, const BYTE *b, DWORD blen, char *out, int cap) {
    PFN_uundo f = (PFN_uundo)modfn("sc3undo.dll", "sc3undo_mp_undo");
    int redo = blen >= 1 && b[0], other = -1, res;
    char m[400], nm[MP_NAME_MAX + 8];
    m[0] = 0;
    if (!f) { _snprintf(out, cap, "%s by player %d: sc3undo.dll has no sc3undo_mp_undo", redo ? "redo" : "undo", player); return 0; }
    res = f(player, redo, turn_paused(), &other, m, sizeof(m));
    _snprintf(out, cap, "%s by player %d: %s", redo ? "redo" : "undo", player, m);
    if (res != 1 && player == mp_my_id()) {   /* the refusal on that mayor's screen only (the city is unchanged everywhere) */
        if (res == -1 && !redo)
            mp_notice(SC3KEY("mp.undo_conflict"), "No se puede deshacer: %s construy\xf3 encima",
                      "Cannot undo: %s has built over it", player_name(other, nm, sizeof(nm)));
        else if (res == -1)
            mp_notice(SC3KEY("mp.redo_conflict"), "No se puede rehacer: %s cambi\xf3 las mismas celdas",
                      "Cannot redo: %s has changed the same cells", player_name(other, nm, sizeof(nm)));
        else if (res == -2) mp_notice(SC3KEY("mp.undo_pause"), "Pausa la partida para deshacer o rehacer", "Pause the game to undo or redo");
        else if (res == -3) mp_notice(SC3KEY("mp.redo_funds"), "No hay fondos para rehacer", "Not enough funds to redo");
        else if (redo) mp_notice(SC3KEY("mp.redo_none"), "No hay nada tuyo para rehacer", "Nothing of yours to redo");
        else mp_notice(SC3KEY("mp.undo_none"), "No hay nada tuyo para deshacer", "Nothing of yours to undo");
    }
    return res == 1;
}

/* apply one record; out gets a one-line description. Returns the commit's low byte (or 1). */
DWORD cmd_apply(BYTE *city, const BYTE *rec, DWORD len, char *out, int cap) {
    int cls = *(const WORD *)rec;
    const BYTE *b = rec + 12;
    DWORD blen = len - 12, r = 0;
    LONG rb[6], rb2[6], cost = 0;
    int player = (int)(*(const DWORD *)(rec + 4) >> 24);   /* stamped by the host (sc3mp_turn.c host_take_cmd) */
    PFN_ubegin ub = (PFN_ubegin)modfn("sc3undo.dll", "sc3undo_mp_begin");
    PFN_uend ue = (PFN_uend)modfn("sc3undo.dll", "sc3undo_mp_end");
    out[0] = 0;
    /* mpfeedback: this PC's own record: its placeholder goes BEFORE the commit runs (net_apply saves and restores the path
       cells' highlighter nibbles, so a mark still there would be put back over the new road) */
    fb_applied(player, mp_my_id(), cls);
    fb_update(0);
    g_applying = 1;
    g_apply_player = player;   /* mpforce: sc3mp_applying(), fs_begin's "mine" */
    /* every record goes through begin (it also closes the previous entry and clears the journal while the session runs);
       only city edits open a journal scope */
    if (ub && ue && cls != SC3MP_C_UNDO) ub(player, journal_cls(cls) ? cls : 0, rec_press(cls, b, blen), turn_paused());
    __try {
        switch (cls) {
        case 1: {   /* zone: city vt+0x21c, iface vt+0x88(zt, rect6, &cost, flag), city vt+0x220 */
            BYTE *zi = zone_iface(city);
            int xf = blen > 29 ? b[29] : 0, zc = 0;
            SC3MP_CTX c;
            if ((xf & 0x81) == 0x81) { ctx_init(&c, 2, (xf & 2) != 0); zc = ctx_begin(&c); }   /* ZONEDEMO acts on tool calls */
            ((TC0)vslot(city, 0x21c))(city, NULL);
            __try { r = ((TC4)vslot(zi, 0x88))(zi, NULL, *(DWORD *)b, (DWORD)rect_of(b + 4, rb), (DWORD)&cost, b[28]) & 0xff; }
            __finally { ((TC0)vslot(city, 0x220))(city, NULL); if (zc) ctx_end((int)r); }
            _snprintf(out, cap, "zone %lu [%ld,%ld..%ld,%ld] ret %lu cost %ld%s", *(DWORD *)b, rb[0] >> 8, rb[1] >> 8, rb[3] >> 8, rb[4] >> 8, r, cost,
                      zc ? (c.plopover ? " (tool, build over zones)" : " (tool)") : "");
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
        case SC3MP_C_NETROWS: r = netrows_apply(city, b, blen, out, cap); break;   /* mpforce: one Avenue / Boulevard drag */
        case 4: {   /* building: SIMGEOM 0x10006ba6(this = building layer, coord, key, bounds, &cost, free, kind, 1) */
            BYTE *bl = cget(city, 0x138);
            LONG co[3], bo[6];
            DWORD key[3];
            int i;
            DWORD kind = *(DWORD *)(b + 25);
            int xf = blen > 29 ? b[29] : 0;
            SC3MP_CTX c;
            memcpy(co, b, 12); memcpy(key, b + 12, 12);
            for (i = 0; i < 6; i++) bo[i] = 0x7fffffff;
            if ((xf & 0x81) == 0x81 && kind <= 3 && blen >= 31) {
                /* a building tool's placement: through the layer slot, with the tool context sc3resize decided on the
                   recording PC (rotation, build over zones, Mover), so RELOCATE / PLOPOVER / ROTPLACE act the same here */
                ctx_init(&c, 1, (xf & 2) != 0);
                c.rot = b[30] & 3; c.move = (xf & 4) != 0;
                if (c.move && blen >= 68) {
                    memcpy(c.cell, b + 31, 16); c.type = *(DWORD *)(b + 47); memcpy(c.key, b + 51, 12);
                    c.price_pct = *(LONG *)(b + 63); c.clearcost = b[67];
                }
                if (!ctx_begin(&c)) {
                    _snprintf(out, cap, "building %08lX:%08lX:%08lX at %ld,%ld: %s", key[0], key[1], key[2], co[0] >> 8, co[1] >> 8,
                              c.move ? "the building to move is not there any more: refused" : "no sc3resize context: refused");
                    r = 0;
                } else {
                    __try { r = ((TC5)vslot(bl, 0x38 + 4 * kind))(bl, NULL, (DWORD)co, (DWORD)key, (DWORD)bo, (DWORD)&cost, b[24]) & 0xff; }
                    __finally { ctx_end((int)r); }
                    _snprintf(out, cap, "building %08lX:%08lX:%08lX at %ld,%ld kind %lu ret %lu cost %ld (tool: rotation %d%s%s)", key[0], key[1],
                              key[2], co[0] >> 8, co[1] >> 8, kind, r, cost, c.rot, c.plopover ? ", build over zones" : "",
                              c.move ? ", Mover" : "");
                }
            } else {
                r = ((TC7)VA("SIMGEOM.DLL", 0x10006ba6))(bl, NULL, (DWORD)co, (DWORD)key, (DWORD)bo, (DWORD)&cost, b[24], kind, 1) & 0xff;
                _snprintf(out, cap, "building %08lX:%08lX:%08lX at %ld,%ld kind %lu ret %lu cost %ld", key[0], key[1], key[2], co[0] >> 8, co[1] >> 8, kind, r, cost);
            }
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
        case 18: {   /* mpactions: only while the petition is still open (another mayor may have answered it this turn) */
            BYTE *p = cget(city, 0x1b4);
            int op = pet_open(p, *(DWORD *)b);
            if (op == 0) { _snprintf(out, cap, "petition %lu answer %lu: not open any more (answered or expired): refused", *(DWORD *)b, *(DWORD *)(b + 4)); break; }
            r = ((TC2)vslot(p, 0x24))(p, NULL, *(DWORD *)b, *(DWORD *)(b + 4)) & 0xff;
            _snprintf(out, cap, "petition %lu answer %lu ret %lu%s", *(DWORD *)b, *(DWORD *)(b + 4), r, op < 0 ? " (open check threw)" : "");
            break; }
        case SC3MP_C_MULTI: {      /* mpactions: building layer vt+0x48 PlaceMulti with the recorded pieces */
            BYTE *bl = cget(city, 0x138);
            LONG co[3], bo[6];
            DWORD k[4][3];
            int i;
            if (blen < 61) { _snprintf(out, cap, "multi: short record"); break; }
            memcpy(co, b, 12); memcpy(k, b + 12, 48);
            for (i = 0; i < 6; i++) bo[i] = 0x7fffffff;
            r = ((TC8)vslot(bl, 0x48))(bl, NULL, (DWORD)co, (DWORD)k[0], (DWORD)k[1], (DWORD)k[2], (DWORD)k[3], (DWORD)bo, (DWORD)&cost, b[60]) & 0xff;
            _snprintf(out, cap, "4-piece plop %08lX:%08lX at %ld,%ld pieces %lX %lX %lX %lX free %u ret %lu cost %ld", k[0][0], k[0][1],
                      co[0] >> 8, co[1] >> 8, k[0][2], k[1][2], k[2][2], k[3][2], b[60], r, cost);
            break; }
        case SC3MP_C_RAMP: {       /* mpactions: manager vt+0xac with a point list holding the recorded points */
            BYTE *mgr = net_manager(city);
            LONG pts[3 * 8];
            RampSel s;
            DWORD c = blen >= 5 ? *(const DWORD *)b : 0, n = blen >= 5 ? b[4] : 0;
            if (!mgr || n == 0 || n > 8 || blen < 5 + 12 * n) { _snprintf(out, cap, "ramp: %s", mgr ? "bad record" : "no network manager"); break; }
            memcpy(pts, b + 5, 12 * n);
            s.vt = VA("SIMNTWRK.DLL", 0x1002c184); s.begin = (DWORD)pts; s.end = s.cap = (DWORD)(pts + 3 * n); s.idx = 0;
            r = ((TC4)vslot(mgr, 0xac))(mgr, NULL, (DWORD)&s, (DWORD)&c, 0, 0) & 0xff;
            _snprintf(out, cap, "on-ramp (%ld,%ld) (%ld,%ld) (%ld,%ld) cost in %lu out %lu ret %lu", pts[0] >> 8, pts[1] >> 8, pts[3] >> 8,
                      pts[4] >> 8, pts[6] >> 8, pts[7] >> 8, *(const DWORD *)b, c, r);   /* in: the tool's 0 (SIMNTWRK 0x1000f9b7),
                      compared with the funds at entry; out: the strip's cost added by FUN_1000abde */
            break; }
        case 19: ((TC1)vslot(city, 0x94))(city, NULL, b[0]); r = 1; _snprintf(out, cap, "autobudget %u", b[0]); break;
        case 20: ((TC1)vslot(city, 0x9c))(city, NULL, b[0]); r = 1; _snprintf(out, cap, "disasters %u", b[0]); break;
        case SC3MP_C_SCHEME: {     /* mpactions: City Properties SetCityScheme (scheme vt+0x18) */
            typedef void (__cdecl *FP)(int);
            typedef void (__cdecl *FA)(int);
            FP pend = (FP)modfn("sc3netmod.dll", "sc3netmod_stylepick_pending_mix");
            FA mpa = (FA)modfn("sc3netmod.dll", "sc3netmod_stylepick_mp_apply");
            BYTE *sc = scheme_obj();
            signed char mix = blen >= 14 ? (signed char)b[13] : -1;
            if (blen < 14 || !sc) { _snprintf(out, cap, "scheme: %s", sc ? "short record" : "no scheme object"); break; }
            if (pend && mix >= 0) pend(mix);
            if (blen >= 15 && b[14] != 0xFF && blen >= 15u + 4u * b[14]) {   /* STYLESETS: the boxes as keys */
                typedef DWORD (__cdecl *FKM)(const DWORD *, int, int *);
                typedef void (__cdecl *FPM)(DWORD);
                FKM km = (FKM)modfn("sc3netmod.dll", "sc3netmod_styles_keys_mask");
                FPM pm = (FPM)modfn("sc3netmod.dll", "sc3netmod_styles_pending_mask");
                int miss = 0;
                if (km && pm) {
                    DWORD m = km((const DWORD *)(b + 15), b[14], &miss);
                    pm(m);
                    mp_log("CMD> City Properties style boxes: %u key(s) -> mask %08lX%s", b[14], m, miss ? " ### some styles are not installed here" : "");
                }
            }
            {   /* TREEMIX (task treemix 2026-12-17): 'T', u8 count (0xFF none), the ticked tree styles' flora set ids */
                DWORD off = 15u + ((blen >= 15 && b[14] != 0xFF) ? 4u * b[14] : 0u);
                if (blen >= off + 2 && b[off] == 0x54 && b[off + 1] != 0xFF && blen >= off + 2 + 4u * b[off + 1]) {
                    typedef void (__cdecl *FTP)(const DWORD *, int);
                    FTP tp = (FTP)modfn("sc3netmod.dll", "sc3netmod_trees_pending");
                    if (tp) tp((const DWORD *)(b + off + 2), b[off + 1]);
                    mp_log("CMD> City Properties tree boxes: %u key(s)%s", b[off + 1], tp ? "" : " ### sc3netmod has no TREEMIX");
                }
            }
            if (mpa) mpa(1);
            __try { r = ((TC4)vslot(sc, 0x18))(sc, NULL, *(DWORD *)b, *(DWORD *)(b + 4), *(DWORD *)(b + 8), b[12]) & 0xff; }
            __finally { if (mpa) mpa(0); }
            _snprintf(out, cap, "scheme landscape %08lX flora %08lX set %08lX progress %u mix %d ret %lu%s", *(DWORD *)b, *(DWORD *)(b + 4),
                      *(DWORD *)(b + 8), b[12], mix, r, mpa ? " (STYLEPICK: as the dialog)" : "");
            break; }
        case SC3MP_C_CITYNAME: {   /* mpactions: SetCityName / SetCityDescription / SetMayorName */
            static const unsigned slots[3] = { 0x7c, 0x84, 0x8c };
            static const char *const nm[3] = { "city name", "description", "mayor" };
            MP_STR st;
            char txt[64];
            WORD n = blen >= 3 ? *(const WORD *)(b + 1) : 0;
            if (blen < 3 || b[0] > 2 || 3 + (DWORD)n > blen) { _snprintf(out, cap, "cityname: bad record"); break; }
            g_mps_vt[6] = (void *)mps_data; g_mps_vt[7] = (void *)mps_len;
            st.vt = g_mps_vt; st.p = (const char *)b + 3; st.n = n;
            ((TC1)vslot(city, slots[b[0]]))(city, NULL, (DWORD)&st);
            r = 1;
            lstrcpynA(txt, (const char *)b + 3, n + 1 < (WORD)sizeof(txt) ? n + 1 : (int)sizeof(txt));
            _snprintf(out, cap, "%s = \"%s\" (%u chars)", nm[b[0]], txt, n);
            break; }
        case 21: r = turn_apply_msg((const DWORD *)b, out, cap); break;   /* a resume: sc3undo clears at the next record */
        case SC3MP_C_LANDFILL: {   /* sc3landfill "Vaciar": the empty itself, now (clock held, sim drained = the paused path) */
            typedef int (__cdecl *F)(int, int, int, char *, int);
            F f = (F)modfn("sc3landfill.dll", "sc3landfill_empty_now");
            char m[200];
            m[0] = 0;
            if (blen < 8 || !f) { _snprintf(out, cap, "landfill: %s", f ? "short record" : "sc3landfill.dll has no sc3landfill_empty_now"); break; }
            r = (DWORD)f(*(LONG *)b, *(LONG *)(b + 4), 0, m, sizeof(m));
            _snprintf(out, cap, "landfill empty at (%ld,%ld): %lu \"%s\"", *(LONG *)b, *(LONG *)(b + 4), r, m);
            break; }
        case SC3MP_C_RESTORE: {    /* sc3restore one / all, sc3resize REBUILD */
            const SC3MP_B_RESTORE *q = (const SC3MP_B_RESTORE *)b;
            char m[200];
            m[0] = 0;
            if (blen < sizeof(SC3MP_B_RESTORE)) { _snprintf(out, cap, "restore: short record"); break; }
            if (q->op == 1 || q->op == 2) {
                typedef int (__cdecl *FA)(LONG, LONG, DWORD, LONG, int, char *, int);
                typedef int (__cdecl *FL)(LONG, int, char *, int);
                FA fa = (FA)modfn("sc3restore.dll", "sc3restore_apply_at");
                FL fl = (FL)modfn("sc3restore.dll", "sc3restore_apply_all");
                if (q->op == 1 && fa) r = (DWORD)fa(q->x0, q->z0, q->type, q->max_cost, 0, m, sizeof(m));
                else if (q->op == 2 && fl) r = (DWORD)fl(q->max_cost, 0, m, sizeof(m));
                else lstrcpynA(m, "sc3restore.dll export missing", sizeof(m));
            } else if (q->op == 3) {
                typedef int (__cdecl *FR)(LONG, LONG, DWORD, char *, int);
                FR fr = (FR)modfn("sc3resize.dll", "sc3resize_mp_rebuild");
                if (fr) r = (DWORD)fr(q->x0, q->z0, q->type, m, sizeof(m)); else lstrcpynA(m, "sc3resize_mp_rebuild missing", sizeof(m));
            }
            _snprintf(out, cap, "restore op %u at (%ld,%ld) type %lu max %ld: %ld \"%s\"", q->op, q->x0, q->z0, q->type, q->max_cost, (LONG)r, m);
            break; }
        case SC3MP_C_SALT: {       /* SALTFIX "Recalcular agua salada" */
            typedef int (__cdecl *F)(void);
            F f = (F)modfn("sc3resize.dll", "sc3resize_mp_salt");
            LONG n = f ? f() : -2;
            r = n >= 0;
            _snprintf(out, cap, "salt water recomputed: %ld salt cells", n);
            break; }
        case SC3MP_C_UNDO: r = undo_apply(player, b, blen, out, cap); break;
        case SC3MP_C_STROKE: r = stroke_apply(city, b, blen, out, cap); break;   /* mpfeedback */
        case SC3MP_C_TMPL: {       /* sc3netmod TMPL template placement */
            typedef int (__cdecl *F)(void *, int, int, int, int, DWORD, char *, int);
            F f = (F)modfn("sc3netmod.dll", "sc3netmod_tmpl_apply");
            const SC3MP_B_TMPL *q = (const SC3MP_B_TMPL *)b;
            char m[200];
            m[0] = 0;
            if (blen < sizeof(SC3MP_B_TMPL) || !f) { _snprintf(out, cap, "tmpl: %s", f ? "short record" : "sc3netmod_tmpl_apply missing"); break; }
            r = (DWORD)f(net_manager(city), q->index, q->rot, q->x, q->z, q->name_hash, m, sizeof(m));
            _snprintf(out, cap, "template %u rot %u at (%ld,%ld): %lu \"%s\"", q->index, q->rot, q->x, q->z, r, m);
            break; }
        default: _snprintf(out, cap, "unknown class %d", cls); break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        _snprintf(out, cap, "%s threw 0x%08lX", cmd_class_name(cls), GetExceptionCode());
        r = 0;
    }
    if (ub && ue && cls != SC3MP_C_UNDO) ue();
    out[cap - 1] = 0;
    g_applying = 0;
    g_apply_player = -1;
    return r;
}

/* ------------------------------------------------------------------ test driver (SC3MP_TEST=1, sc3mp_ctl lines)
 * The game's own tools, as a player's click reaches them: post the menu command that installs the tool (message
 * 0x025F0A91), wait until the city view's current tool is the one whose Apply (vt+0x48) is the given address, clear the
 * press flags +0x38..+0x3a as the mouse-up does and call Apply(rect6) (mpcmd.js mcUiTool). Roads: the commit call the
 * road tool's drag makes (network manager vt+0xf0, through its vtable, with the cells marked in the drag highlighter as
 * the drag leaves them, nb_drive.py). Budget: the department slot the funding slider calls. */
typedef struct { int on; char mod[32]; DWORD apply, cmd; LONG r[4]; int coord; DWORD t0; int tabs, tabbed; } UiTool;
static UiTool g_uiq[8];   /* FIFO: the head is installed and applied, the rest wait */
static int g_uin;
int cmd_test_tool(const char *mod, DWORD apply_rva, DWORD cmdid, LONG x0, LONG z0, LONG x1, LONG z1, int coord) {
    UiTool *u;
    if (g_uin >= 8) { mp_log("TEST> tool queue full: %s+0x%lX dropped", mod, apply_rva); return 0; }
    u = &g_uiq[g_uin++];
    memset(u, 0, sizeof(*u));
    lstrcpynA(u->mod, mod, sizeof(u->mod));
    u->apply = apply_rva; u->cmd = cmdid; u->r[0] = x0; u->r[1] = z0; u->r[2] = x1; u->r[3] = z1; u->coord = coord;
    if (g_uin == 1) { u->t0 = GetTickCount(); if (cmdid) mp_city_post(0x025F0A91, cmdid); u->on = 1; }
    return 1;
}
static void uiq_pop(void) {
    memmove(&g_uiq[0], &g_uiq[1], (g_uin - 1) * sizeof(UiTool));
    g_uin--;
    if (g_uin) { g_uiq[0].t0 = GetTickCount(); if (g_uiq[0].cmd) mp_city_post(0x025F0A91, g_uiq[0].cmd); g_uiq[0].on = 1; }
}
/* the slot as the DLL FILE holds it (a VA at the file's ImageBase). With all mods on, sc3undo replaces the Apply slot of
   every tool vtable in memory (tool_apply), so the live slot is never the stock Apply: the reason the posted menu command
   "did not install the tool" with all mods (mpturn known limit 1; the tool WAS installed, the check failed). */
static DWORD pe_file_dword(HMODULE m, DWORD rva) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((BYTE *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    char path[MAX_PATH];
    HANDLE f;
    DWORD v = 0, rd = 0;
    int i;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sh++)
        if (rva >= sh->VirtualAddress && rva + 4 <= sh->VirtualAddress + sh->SizeOfRawData) break;
    if (i == nt->FileHeader.NumberOfSections || !GetModuleFileNameA(m, path, sizeof(path))) return 0;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (SetFilePointer(f, sh->PointerToRawData + (rva - sh->VirtualAddress), NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
        !ReadFile(f, &v, 4, &rd, NULL) || rd != 4) v = 0;
    CloseHandle(f);
    return v;
}
/* is t the tool whose stock Apply (vt+0x48) is m+apply? apply 0 = any SIMGEOM building tool (the Mover's tool) */
static int tool_is(BYTE *t, HMODULE m, DWORD apply) {
    static DWORD c_vt, c_apply, c_res;
    IMAGE_NT_HEADERS *nt;
    DWORD vt;
    if (!t || !m || IsBadReadPtr(t, 0x40)) return 0;
    vt = *(DWORD *)t;
    if (!apply) {
        static const DWORD bvt[4] = { 0x29504, 0x295e4, 0x2968c, 0x29734 };
        int i;
        for (i = 0; i < 4; i++) if (vt == (DWORD)m + bvt[i]) return !IsBadReadPtr(t, 0x118) && t[0x114];   /* free = the Mover's */
        return 0;
    }
    if (vslot(t, 0x48) == (void *)((BYTE *)m + apply)) return 1;
    nt = (IMAGE_NT_HEADERS *)((BYTE *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    if (vt < (DWORD)m || vt >= (DWORD)m + nt->OptionalHeader.SizeOfImage) return 0;
    if (vt != c_vt || apply != c_apply) {
        c_vt = vt; c_apply = apply;
        c_res = pe_file_dword(m, vt - (DWORD)m + 0x48) == nt->OptionalHeader.ImageBase + apply;
        if (c_res) mp_log("TEST> tool vtable 0x%08lX: live Apply slot is 0x%08lX (wrapped), the file's is the stock Apply +0x%lX",
                          vt, (DWORD)vslot(t, 0x48), apply);
    }
    return (int)c_res;
}
/* mpfeedback test: a real drag of the raise / lower tool as posted mouse messages to the game window (the path a player's
 * mouse takes through the game's input, never the real cursor): "tdrag raise|lower|water|level moves [dx dy [offx offy [per]]]".
 * Menu command 0x10002004 (raise) / 0x10002003 (lower) installs the tool (mpcmds p2), then: hover at the client centre +
 * (offx, offy), button down, `moves` moves with the button held, each (dx, dy) px from the last (`per` per 250 ms tick),
 * button up at the last point. Works outside a session too (the stock control). */
static struct { int on, phase, cls, moves, i, per; LONG x, y, dx, dy, ox, oy; DWORD t0, steps0, strokes0; } g_td;
static int terr_cls(BYTE *t) {
    HMODULE d = M("SIMDIRT.DLL");
    if (!t || !d || IsBadReadPtr(t, 4)) return 0;
    if (*(DWORD *)t == (DWORD)d + 0x200e4) return 6;
    if (*(DWORD *)t == (DWORD)d + 0x2018c) return 7;
    if (*(DWORD *)t == (DWORD)d + 0x202dc) return 8;   /* mpactions: water */
    if (*(DWORD *)t == (DWORD)d + 0x20234) return 9;   /* mpactions: level */
    return 0;
}
static void td_post(UINT msg, WPARAM wp, LONG x, LONG y) { PostMessageA(g_mp_hwnd, msg, wp, MAKELPARAM(x, y)); }
static void td_tick(void) {
    BYTE *t;
    int k;
    if (!g_td.on) return;
    t = cmd_cur_tool();
    if (g_td.phase == 0) {
        if (terr_cls(t) == g_td.cls) {
            RECT rc;
            LONG cx = -1, cz = -1, ex = -1, ez = -1;
            GetClientRect(g_mp_hwnd, &rc);
            g_td.x = (rc.right - rc.left) / 2 + g_td.ox; g_td.y = (rc.bottom - rc.top) / 2 + g_td.oy;
            fb_pick(g_td.x, g_td.y, &cx, &cz);
            fb_pick(g_td.x + g_td.dx * g_td.moves, g_td.y + g_td.dy * g_td.moves, &ex, &ez);
            mp_log("TEST> tdrag %s: tool 0x%08lX, client %ldx%ld, press at (%ld,%ld) = cell (%ld,%ld), release at (%ld,%ld) = cell (%ld,%ld), "
                   "%d move(s)", stk_name(g_td.cls), (DWORD)t, rc.right, rc.bottom, g_td.x, g_td.y, cx, cz,
                   g_td.x + g_td.dx * g_td.moves, g_td.y + g_td.dy * g_td.moves, ex, ez, g_td.moves);
            g_td.steps0 = g_steps; g_td.strokes0 = g_strokes;
            td_post(WM_MOUSEMOVE, 0, g_td.x, g_td.y);
            g_td.phase = 1;
        } else if (GetTickCount() - g_td.t0 > 10000) {
            mp_log("TEST> tdrag: the %s tool never became the current tool", stk_name(g_td.cls));
            g_td.on = 0;
        }
        return;
    }
    if (t && !IsBadReadPtr(t, 0x130)) {
        char cls[64];
        cls[0] = 0;
        GetClassNameA(g_mp_hwnd, cls, sizeof(cls));
        mp_log("TEST> tdrag phase %d: tool 0x%08lX pressed %u in-view %u hover %u refused %u nofunds %u cost %ld idx %lu (window %08lX \"%s\")",
               g_td.phase, (DWORD)t, t[0x3c], t[0x31], t[0x32], t[0x38], t[0x39], *(LONG *)(t + 0x34), *(DWORD *)(t + 0x124), (DWORD)g_mp_hwnd, cls);
    }
    if (g_td.phase == 1) { td_post(WM_LBUTTONDOWN, MK_LBUTTON, g_td.x, g_td.y); g_td.phase = 2; g_td.i = 0; return; }
    if (g_td.phase == 2) {
        for (k = 0; k < g_td.per && g_td.i < g_td.moves; k++) { g_td.i++; td_post(WM_MOUSEMOVE, MK_LBUTTON, g_td.x + g_td.dx * g_td.i, g_td.y + g_td.dy * g_td.i); }
        if (g_td.i >= g_td.moves) g_td.phase = 3;
        return;
    }
    if (g_td.phase == 3) { td_post(WM_LBUTTONUP, 0, g_td.x + g_td.dx * g_td.moves, g_td.y + g_td.dy * g_td.moves); g_td.phase = 4; return; }
    mp_log("TEST> tdrag done: %lu step(s) taken by strokes, %lu stroke command(s), recorded %lu (tool now 0x%08lX)",
           g_steps - g_td.steps0, g_strokes - g_td.strokes0, g_recorded, (DWORD)t);
    g_td.on = 0;
}
/* "alt x0 z0 x1 z1": the vertex altitudes (DirtBag vt+0x48 GetVertexAltitude) of a rect, rows + one FNV-1a */
static void test_alt(BYTE *city, LONG x0, LONG z0, LONG x1, LONG z1) {
    BYTE *db = cget(city, 0x13c);
    DWORD h = 2166136261u;
    LONG x, z;
    char line[512];
    if (!db) return;
    if (x1 - x0 > 40) x1 = x0 + 40;
    if (z1 - z0 > 40) z1 = z0 + 40;
    for (x = x0; x <= x1; x++) {
        int n = _snprintf(line, sizeof(line), "TEST> alt x=%ld:", x);
        for (z = z0; z <= z1; z++) {
            BYTE v = 0;
            __try { ((TC3)vslot(db, 0x48))(db, NULL, (DWORD)x, (DWORD)z, (DWORD)&v); } __except (1) { v = 0xff; }
            h = (h ^ v) * 16777619u;
            if (n > 0 && n < (int)sizeof(line) - 8) n += _snprintf(line + n, sizeof(line) - n, " %u", v);
        }
        mp_log("%s", line);
    }
    {   __int64 f = ((TF64)vslot(cget(city, 0x15c), 0x10))(cget(city, 0x15c), NULL);
        mp_log("TEST> alt [%ld %ld %ld %ld] fnv %08lX, funds %I64d", x0, z0, x1, z1, h, f); }
}
void cmd_test_tick(void) {
    HMODULE m;
    BYTE *t;
    LONG rr[6];
    DWORD r;
    UiTool *u = &g_uiq[0];
    fb_update(1);        /* mpfeedback: placeholder marks, pending money (250 ms session tick) */
    stroke_tick();
    td_tick();
    if (!g_uin || !u->on) return;
    m = M(u->mod);
    t = cmd_cur_tool();
    if (!m || !t || !tool_is(t, m, u->apply)) {
        if (GetTickCount() - u->t0 > 10000) {
            mp_log("TEST> tool %s+0x%lX never installed (current tool %08lX vtable %08lX)", u->mod, u->apply, (DWORD)t,
                   t && !IsBadReadPtr(t, 4) ? *(DWORD *)t : 0);
            uiq_pop();
        }
        return;
    }
    if (u->tabs > 0 && !u->tabbed) {   /* ROTPLACE: TAB presses to the game window, as the keyboard sends them */
        int i;
        for (i = 0; i < u->tabs; i++) {
            PostMessageA(g_mp_hwnd, WM_KEYDOWN, VK_TAB, 0x000F0001);
            PostMessageA(g_mp_hwnd, WM_KEYUP, VK_TAB, 0xC00F0001);
        }
        u->tabbed = 1;
        mp_log("TEST> %d TAB key(s) posted to the game window for tool 0x%08lX", u->tabs, (DWORD)t);
        return;   /* Apply on the next tick, after the keys ran */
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

/* ------------------------------------------------------------------ test driver, mod actions (stream mpmodcmd)
 * Each line reaches the mod through the same function its UI calls (the button's handler), so the session gate inside
 * the mod decides as for a player's click:
 *   rottool MOD apply cmd x z tabs   a building tool (menu command), `tabs` TAB keys posted, then Apply at (x, z)
 *   move x z dx dz                   sc3resize_test_move = the "Mover" button on the building at (x, z), then the Mover's
 *                                    tool (the game's own building tool) Apply at (dx, dz)
 *   landfill x z                     sc3landfill_empty, the query dialog's "Vaciar" (x < 0: the first zone-17 cell)
 *   restore x z                      sc3restore_apply on the building at (x, z), the query dialog's "Restaurar"
 *                                    (x < 0: sc3restore_test_pick, the oldest building with a lifespan)
 *   rebuild x z                      sc3resize_test_rebuild, the "Reconstruir" of the rubble at (x, z)
 *   salt                             sc3resize_test_salt, the mods page's "Recalcular agua salada" on OK
 *   tmpl index rot x z               sc3netmod_test_tmpl, a template click (T / R keys' state, then the On-ramp build)
 *   undo | redo                      sc3undo's own WM_UNDO_CMD (what Ctrl+Z / Ctrl+Y and its buttons post)
 *   findzoned x0 z0 x1 z1            log the zoned buildings (GeomFlag 0x100, zone 1..11) in the rect
 *   occ x z                          log the occupant at a cell (type, cell rect, rotation)
 */
static void *occ_at(BYTE *city, LONG x, LONG z) {   /* AddRef'd */
    BYTE *om = cget(city, 0x11c);
    void *o = NULL;
    TC3 f = (TC3)vslot(om, 0x7c);
    if (!f || !(f(om, NULL, (DWORD)x, (DWORD)z, (DWORD)&o) & 0xff)) return NULL;
    return o;
}
static void occ_rel(void *o) { if (o) ((TC0)vslot(o, 0x08))(o, NULL); }
static int zone_at(BYTE *city, LONG x, LONG z) {
    BYTE *zl = cget(city, 0x14c), v = 0xff;
    TC3 f = (TC3)vslot(zl, 0x34);
    if (!f) return -1;
    f(zl, NULL, (DWORD)x, (DWORD)z, (DWORD)&v);
    return v;
}
static void occ_log(BYTE *city, LONG x, LONG z, const char *what) {
    void *o = occ_at(city, x, z);
    LONG r[4] = { 0, 0, 0, 0 };
    DWORD rot = 0xff, type = 0;
    if (!o) { mp_log("TEST> %s (%ld,%ld): no occupant, zone %d", what, x, z, zone_at(city, x, z)); return; }
    __try {
        type = ((TC0)vslot(o, 0x88))(o, NULL);
        ((TC1)vslot(o, 0xd0))(o, NULL, (DWORD)r);
        ((TC1)vslot(o, 0xb4))(o, NULL, (DWORD)&rot);
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    mp_log("TEST> %s (%ld,%ld): occupant type %lu cells [%ld %ld %ld %ld] rotation %lu, zone %d", what, x, z, type, r[0], r[1],
           r[2], r[3], rot & 3, zone_at(city, x, z));
    occ_rel(o);
}
static const char *g_test_line = "";   /* the whole test line (for text arguments with spaces) */
void cmd_test_line(const char *line) { g_test_line = line ? line : ""; }
int cmd_test_ctl(BYTE *city, int n, char a[][64]) {
    char msg[256];
    msg[0] = 0;
    if (!_stricmp(a[0], "rottool") && n >= 7) {
        if (!cmd_test_tool(a[1], strtoul(a[2], NULL, 16), strtoul(a[3], NULL, 16), atol(a[4]), atol(a[5]), 0, 0, 1)) return 1;
        g_uiq[g_uin - 1].tabs = atoi(a[6]);
        return 1;
    }
    if (!_stricmp(a[0], "move") && n >= 5) {
        typedef int (__cdecl *F)(LONG, LONG);
        F f = (F)modfn("sc3resize.dll", "sc3resize_test_move");
        int r = f ? f(atol(a[1]), atol(a[2])) : -1;
        mp_log("TEST> Mover on (%s,%s): %d", a[1], a[2], r);
        if (r > 0) cmd_test_tool("SIMGEOM.DLL", 0, 0, atol(a[3]), atol(a[4]), 0, 0, 1);
        return 1;
    }
    if (!_stricmp(a[0], "landfill") && n >= 3) {
        typedef int (__cdecl *F)(int, int, int, char *, int);
        F f = (F)modfn("sc3landfill.dll", "sc3landfill_empty");
        LONG x = atol(a[1]), z = atol(a[2]), nx, nz;
        int r;
        {   typedef int (__cdecl *FF)(int *, int *, DWORD *);
            FF ff = (FF)modfn("sc3landfill.dll", "sc3landfill_test_full");
            int fx, fz;
            DWORD fill = 0;
            if (x < 0 && ff && ff(&fx, &fz, &fill)) { x = fx; z = fz; mp_log("TEST> landfill: fullest cell (%d,%d) fill %lu", fx, fz, fill); }
        }
        if (x < 0) {   /* the first landfill cell (zone 17) */
            BYTE *om = cget(city, 0x11c);
            nx = (LONG)((TC0)vslot(om, 0x14))(om, NULL); nz = (LONG)((TC0)vslot(om, 0x18))(om, NULL);
            for (x = 0; x < nx; x++) { for (z = 0; z < nz; z++) if (zone_at(city, x, z) == 17) break; if (z < nz) break; }
            if (x >= nx) { mp_log("TEST> landfill: no zone-17 cell in the city"); return 1; }
        }
        r = f ? f((int)x, (int)z, 0, msg, sizeof(msg)) : -1;
        mp_log("TEST> landfill Vaciar on (%ld,%ld): %d \"%s\", recorded %lu", x, z, r, msg, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "restore") && n >= 3) {
        typedef int (__cdecl *FA)(void *, int, char *, int);
        typedef int (__cdecl *FP)(LONG *, LONG *, DWORD *, LONG *);
        FA fa = (FA)modfn("sc3restore.dll", "sc3restore_apply");
        FP fp = (FP)modfn("sc3restore.dll", "sc3restore_test_pick");
        LONG x = atol(a[1]), z = atol(a[2]), cost = 0;
        DWORD type = 0;
        void *o;
        int r;
        if (x < 0 && (!fp || !fp(&x, &z, &type, &cost))) { mp_log("TEST> restore: no building with a lifespan to restore"); return 1; }
        o = occ_at(city, x, z);
        r = fa && o ? fa(o, 0, msg, sizeof(msg)) : -1;
        occ_rel(o);
        mp_log("TEST> restore Restaurar on (%ld,%ld) type %lu (cost %ld): %d \"%s\", recorded %lu", x, z, type, cost, r, msg, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "rebuild") && n >= 3) {
        typedef int (__cdecl *F)(LONG, LONG, char *, int);
        F f = (F)modfn("sc3resize.dll", "sc3resize_test_rebuild");
        int r = f ? f(atol(a[1]), atol(a[2]), msg, sizeof(msg)) : -1;
        mp_log("TEST> Reconstruir on (%s,%s): %d \"%s\", recorded %lu", a[1], a[2], r, msg, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "salt")) {
        typedef int (__cdecl *F)(void);
        F f = (F)modfn("sc3resize.dll", "sc3resize_test_salt");
        mp_log("TEST> Recalcular agua salada: %d, recorded %lu", f ? f() : -9, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "tmpl") && n >= 5) {
        typedef int (__cdecl *F)(void *, int, int, int, int);
        F f = (F)modfn("sc3netmod.dll", "sc3netmod_test_tmpl");
        int r = f ? f(net_manager(city), atoi(a[1]), atoi(a[2]), atoi(a[3]), atoi(a[4])) : -9;
        mp_log("TEST> template %s rot %s at (%s,%s): %d, recorded %lu", a[1], a[2], a[3], a[4], r, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "undo") || !_stricmp(a[0], "redo")) {
        BOOL ok = PostMessageA(g_mp_hwnd, WM_APP + 0x5d0, !_stricmp(a[0], "redo") ? 2 : 1, 0);   /* sc3undo WM_UNDO_CMD */
        mp_log("TEST> %s posted to sc3undo: %d", a[0], ok);
        return 1;
    }
    if (!_stricmp(a[0], "findzoned") && n >= 5) {
        LONG x, z, x0 = atol(a[1]), z0 = atol(a[2]), x1 = atol(a[3]), z1 = atol(a[4]);
        int found = 0;
        for (x = x0; x <= x1 && found < 12; x++) for (z = z0; z <= z1 && found < 12; z++) {
            void *o = occ_at(city, x, z);
            LONG r[4] = { 0, 0, 0, 0 };
            int zv;
            if (!o) continue;
            __try {
                if ((((TC1)vslot(o, 0x3c))(o, NULL, 0x100) & 0xff)) {
                    ((TC1)vslot(o, 0xd0))(o, NULL, (DWORD)r);
                    zv = zone_at(city, r[0], r[1]);
                    if (r[0] == x && r[1] == z && zv >= 1 && zv <= 11) {
                        mp_log("TEST> zoned building type %lu cells [%ld %ld %ld %ld] zone %d", ((TC0)vslot(o, 0x88))(o, NULL),
                               r[0], r[1], r[2], r[3], zv);
                        found++;
                    }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) { }
            occ_rel(o);
        }
        mp_log("TEST> findzoned [%ld %ld %ld %ld]: %d", x0, z0, x1, z1, found);
        return 1;
    }
    if (!_stricmp(a[0], "occ") && n >= 3) { occ_log(city, atol(a[1]), atol(a[2]), "cell"); return 1; }
    /* mpfeedback test lines: tdrag (above), alt x0 z0 x1 z1, pend (the pending queue), center [offx offy] (the cell there) */
    if (!_stricmp(a[0], "tdrag") && n >= 3) {
        memset(&g_td, 0, sizeof(g_td));
        g_td.cls = !_stricmp(a[1], "lower") ? 7 : !_stricmp(a[1], "water") ? 8 : !_stricmp(a[1], "level") ? 9 : 6;
        g_td.moves = atoi(a[2]);
        g_td.dx = n >= 4 ? atol(a[3]) : 0; g_td.dy = n >= 5 ? atol(a[4]) : 0;
        g_td.ox = n >= 6 ? atol(a[5]) : 0; g_td.oy = n >= 7 ? atol(a[6]) : 0;
        g_td.per = n >= 8 ? atoi(a[7]) : 1;
        if (g_td.per < 1) g_td.per = 1;
        g_td.t0 = GetTickCount(); g_td.on = 1;
        {   static const DWORD k_tcmd[4] = { 0x10002004, 0x10002003, 0x10002002, 0x10002005 };   /* raise, lower, water, level (mpcmds p2) */
            mp_log("TEST> tdrag %s: menu command posted: %d", a[1], mp_city_post(0x025F0A91, k_tcmd[g_td.cls - 6])); }
        return 1;
    }
    if (!_stricmp(a[0], "alt") && n >= 5) { test_alt(city, atol(a[1]), atol(a[2]), atol(a[3]), atol(a[4])); return 1; }
    if (!_stricmp(a[0], "canraise") && n >= 5) {   /* the raise tool's two checks per cell: 1 = CanRaise and the clearing check pass */
        BYTE *db = cget(city, 0x13c), *dl = cget(city, 0x194);
        LONG x, z, x0 = atol(a[1]), z0 = atol(a[2]), x1 = atol(a[3]), z1 = atol(a[4]);
        char line[256];
        if (x1 - x0 > 40) x1 = x0 + 40;
        if (z1 - z0 > 60) z1 = z0 + 60;
        for (x = x0; x <= x1; x++) {
            int k = _snprintf(line, sizeof(line), "TEST> canraise x=%ld: ", x);
            for (z = z0; z <= z1 && k < (int)sizeof(line) - 2; z++) {
                LONG bo[6], o[6], c = 0, c2 = 0;
                int i, ok;
                bo[0] = x << 8; bo[1] = z << 8; bo[2] = 0; bo[3] = (x + 1) << 8; bo[4] = (z + 1) << 8; bo[5] = 0;
                for (i = 0; i < 6; i++) o[i] = 0x7fffffff;
                ok = (((TC3)vslot(db, 0xf4))(db, NULL, (DWORD)bo, (DWORD)o, (DWORD)&c) & 0xff) &&
                     (((TC4)vslot(dl, 0x4c))(dl, NULL, 1, (DWORD)o, 1, (DWORD)&c2) & 0xff);
                line[k++] = ok ? '1' : '.';
            }
            line[k] = 0;
            mp_log("%s", line);
        }
        return 1;
    }
    if (!_stricmp(a[0], "pend")) { fb_report(); return 1; }
    /* mpactions test lines. City Properties: the calls its OK makes (SIMUI 0x10011bc5), from this DLL (a player command
       like the dialog's): "cityname 0|1|2 text..." (name / description / mayor), "scheme cur|<set hex> [mix]" (the Mix box
       value goes through sc3netmod_stylepick_pending_mix first, as sc3resize's dialog row does on OK), "props" logs them.
       "menucmd <id hex>": a game command posted to the city window (message 0x025F0A91, the menu's path), e.g. the
       disaster menu's cSC3Cmd*Disaster ids (SC3U cSC3CmdFactory::CreateCommand 0x00411523). */
    if (!_stricmp(a[0], "cityname") && n >= 3) {
        static const unsigned slots[3] = { 0x7c, 0x84, 0x8c };
        int f = atoi(a[1]);
        const char *t = strstr(g_test_line, a[2]);
        MP_STR st;
        if (f < 0 || f > 2 || !t) return 1;
        g_mps_vt[6] = (void *)mps_data; g_mps_vt[7] = (void *)mps_len;
        st.vt = g_mps_vt; st.p = t; st.n = (DWORD)lstrlenA(t);
        ((TC1)vslot(city, slots[f]))(city, NULL, (DWORD)&st);
        mp_log("TEST> City Properties field %d set to \"%s\" (recorded %lu)", f, t, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "scheme") && n >= 2) {
        BYTE *sc = scheme_obj();
        DWORD land = 0, flora = 0, set = 0, r;
        typedef void (__cdecl *FP)(int);
        FP pend = (FP)modfn("sc3netmod.dll", "sc3netmod_stylepick_pending_mix");
        typedef void (__cdecl *FPM)(DWORD);
        FPM pm = (FPM)modfn("sc3netmod.dll", "sc3netmod_styles_pending_mask");
        if (!sc) { mp_log("TEST> scheme: no scheme object"); return 1; }
        ((TC1)vslot(sc, 0x20))(sc, NULL, (DWORD)&land);
        ((TC1)vslot(sc, 0x48))(sc, NULL, (DWORD)&flora);
        if (!_stricmp(a[1], "cur")) ((TC1)vslot(sc, 0x64))(sc, NULL, (DWORD)&set); else set = strtoul(a[1], NULL, 16);
        if (n >= 4 && pm && !_stricmp(a[2], "boxes")) pm(strtoul(a[3], NULL, 16));   /* STYLESETS: "scheme cur boxes <hex mask>" */
        else if (n >= 3 && pend) pend(atoi(a[2]));
        r = ((TC4)vslot(sc, 0x18))(sc, NULL, land, flora, set, 1) & 0xff;
        mp_log("TEST> City Properties OK: SetCityScheme(%08lX, %08lX, %08lX, 1) %lu, recorded %lu", land, flora, set, r, g_recorded);
        return 1;
    }
    /* TREEMIX test lines (task treemix 2026-12-17): "trees <flora set hex> ..." = City Properties OK with those tree boxes
       ticked ("trees none" = none), the calls the dialog makes (sc3netmod_trees_pending, then SetCityScheme as the dialog,
       sc3netmod_stylepick_mp_apply); "plant x0 z0 x1 z1" = the tree tool on every cell of the rect (flora layer city
       vt+0x148, PlaceFlora vt+0x58); "treecount x0 z0 x1 z1" logs the trees of the rect per tree style. */
    if (!_stricmp(a[0], "trees") && n >= 2) {
        BYTE *sc = scheme_obj();
        DWORD land = 0, flora = 0, set = 0, ids[8], r;
        int k = 0, i;
        typedef void (__cdecl *FTP)(const DWORD *, int);
        typedef void (__cdecl *FA)(int);
        FTP tp = (FTP)modfn("sc3netmod.dll", "sc3netmod_trees_pending");
        FA mpa = (FA)modfn("sc3netmod.dll", "sc3netmod_stylepick_mp_apply");
        if (!sc || !tp) { mp_log("TEST> trees: %s", sc ? "sc3netmod has no TREEMIX" : "no scheme object"); return 1; }
        for (i = 1; i < n && k < 8; i++) if (_stricmp(a[i], "none")) ids[k++] = strtoul(a[i], NULL, 16);
        ((TC1)vslot(sc, 0x20))(sc, NULL, (DWORD)&land);
        ((TC1)vslot(sc, 0x48))(sc, NULL, (DWORD)&flora);
        ((TC1)vslot(sc, 0x64))(sc, NULL, (DWORD)&set);
        tp(ids, k);
        if (mpa) mpa(1);
        r = ((TC4)vslot(sc, 0x18))(sc, NULL, land, flora, set, 1) & 0xff;
        if (mpa) mpa(0);
        mp_log("TEST> trees: City Properties OK with %d tree box(es): SetCityScheme(%08lX, %08lX, %08lX, 1) %lu", k, land, flora, set, r);
        return 1;
    }
    if (!_stricmp(a[0], "savecity") && n >= 2) {   /* treemix: sc3autosave SAVEPATH (the game's Save, game thread) */
        typedef int (__cdecl *FS)(const char *);
        FS sp = (FS)modfn("sc3autosave.dll", "sc3autosave_save_path");
        const char *t = strstr(g_test_line, a[1]);
        mp_log("TEST> savecity \"%s\": %d", t ? t : a[1], sp ? sp(t ? t : a[1]) : -1);
        return 1;
    }
    if ((!_stricmp(a[0], "plant") || !_stricmp(a[0], "treecount")) && n >= 5) {
        BYTE *fl = (BYTE *)((TC0)vslot(city, 0x148))(city, NULL);
        LONG x, z, x0 = atol(a[1]), z0 = atol(a[2]), x1 = atol(a[3]), z1 = atol(a[4]);
        int plant = !_stricmp(a[0], "plant"), cells = 0, done = 0;
        long cnt[7] = { 0, 0, 0, 0, 0, 0, 0 };   /* 0 stock id, 1..5 tree_mix style 0..4, 6 other ids */
        if (!fl) { mp_log("TEST> %s: no flora layer", a[0]); return 1; }
        for (x = x0; x <= x1; x++) for (z = z0; z <= z1; z++) {
            LONG c[3];
            c[0] = (x << 8) | 0x80; c[1] = (z << 8) | 0x80; c[2] = 0;
            cells++;
            if (plant) { __try { done += ((TC1)vslot(fl, 0x58))(fl, NULL, (DWORD)c) & 0xff; } __except (1) { } continue; }
            __try {
                BYTE *mgr = *(BYTE **)(fl + 0x20);          /* the flora layer's occupant manager (SIMGEOM 0x1000c250) */
                void **occ = NULL;
                if (mgr && (((DWORD (__fastcall *)(void *, void *, LONG *, void ***))vslot(mgr, 0x78))(mgr, NULL, c, &occ) & 0xff) && occ) {
                    if ((((TC0)vslot(occ, 0x54))(occ, NULL) & 0xff) == 5) {
                        void **att = (void **)((TC0)vslot(occ, 0x80))(occ, NULL);
                        DWORD *key = att ? (DWORD *)((TC0)vslot(att, 0x14))(att, NULL) : NULL;
                        DWORD id = key ? key[2] : 0, st = id / 100000;
                        cnt[st == 0 ? 0 : st <= 5 ? st : 6]++;
                    }
                    ((TC0)vslot(occ, 0x08))(occ, NULL);
                }
            } __except (1) { }
        }
        if (plant) mp_log("TEST> plant: tree tool on %d cell(s) of [%ld,%ld]-[%ld,%ld]: %d planted", cells, x0, z0, x1, z1, done);
        else mp_log("TEST> treecount [%ld,%ld]-[%ld,%ld] %d cell(s): stock ids %ld, base %ld, NW %ld, jungle %ld, desert %ld, black forest %ld, other %ld",
                    x0, z0, x1, z1, cells, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6]);
        return 1;
    }
    /* MPTREES test line (stream mptrees 2026-12-21): "treedump x0 z0 x1 z1 <file>" writes one line per tree of the rect,
       "x z id" (id = the occupant's instance: id / 100000 = 0 stock id, 1..5 tree_mix style 0..4), read as treecount
       reads it. Test only (SC3MP_TEST test lines), no game state touched. */
    if (!_stricmp(a[0], "treedump") && n >= 6) {
        BYTE *fl = (BYTE *)((TC0)vslot(city, 0x148))(city, NULL);
        LONG x, z, x0 = atol(a[1]), z0 = atol(a[2]), x1 = atol(a[3]), z1 = atol(a[4]);
        const char *path = strstr(g_test_line, a[5]);
        long trees = 0;
        FILE *f;
        if (!fl) { mp_log("TEST> treedump: no flora layer"); return 1; }
        f = fopen(path ? path : a[5], "w");
        if (!f) { mp_log("TEST> treedump: cannot write %s", path ? path : a[5]); return 1; }
        for (x = x0; x <= x1; x++) for (z = z0; z <= z1; z++) {
            LONG c[3];
            c[0] = (x << 8) | 0x80; c[1] = (z << 8) | 0x80; c[2] = 0;
            __try {
                BYTE *mgr = *(BYTE **)(fl + 0x20);
                void **occ = NULL;
                if (mgr && (((DWORD (__fastcall *)(void *, void *, LONG *, void ***))vslot(mgr, 0x78))(mgr, NULL, c, &occ) & 0xff) && occ) {
                    if ((((TC0)vslot(occ, 0x54))(occ, NULL) & 0xff) == 5) {
                        void **att = (void **)((TC0)vslot(occ, 0x80))(occ, NULL);
                        DWORD *key = att ? (DWORD *)((TC0)vslot(att, 0x14))(att, NULL) : NULL;
                        fprintf(f, "%ld %ld %lu\n", x, z, key ? key[2] : 0);
                        trees++;
                    }
                    ((TC0)vslot(occ, 0x08))(occ, NULL);
                }
            } __except (1) { }
        }
        fclose(f);
        mp_log("TEST> treedump [%ld,%ld]-[%ld,%ld]: %ld tree(s) written", x0, z0, x1, z1, trees);
        return 1;
    }
    if (!_stricmp(a[0], "props")) {
        BYTE *sc = scheme_obj();
        DWORD land = 0, flora = 0, set = 0, pset = 0;
        int mix = -1, on = 0, i;
        typedef int (__cdecl *FS)(DWORD *, int *);
        FS st = (FS)modfn("sc3netmod.dll", "sc3netmod_stylepick_state");
        char nm[3][64];
        static const unsigned gets[3] = { 0x78, 0x80, 0x88 };
        for (i = 0; i < 3; i++) {
            void **s = (void **)((TC0)vslot(city, gets[i]))(city, NULL);
            const char *t = NULL; DWORD l = 0;
            __try { l = ((TC0)vslot(s, 0x1c))(s, NULL); t = (const char *)((TC0)vslot(s, 0x18))(s, NULL); } __except (1) { t = NULL; }
            if (!t) l = 0;
            if (l > 63) l = 63;
            memcpy(nm[i], t ? t : "", l); nm[i][l] = 0;
        }
        if (sc) { ((TC1)vslot(sc, 0x20))(sc, NULL, (DWORD)&land); ((TC1)vslot(sc, 0x48))(sc, NULL, (DWORD)&flora); ((TC1)vslot(sc, 0x64))(sc, NULL, (DWORD)&set); }
        if (st) on = st(&pset, &mix);
        {   typedef DWORD (__cdecl *FMK)(void);
            FMK mk = (FMK)modfn("sc3netmod.dll", "sc3netmod_styles_mask");   /* STYLESETS */
            mp_log("TEST> props: name \"%s\" description \"%s\" mayor \"%s\"; scheme landscape %08lX flora %08lX skin %08lX; stylepick %d style %08lX mix %d boxes %08lX",
                   nm[0], nm[1], nm[2], land, flora, set, on, pset, mix, mk ? mk() : 0);
        }
        return 1;
    }
    if (!_stricmp(a[0], "landuse") && n >= 5) {   /* a map of a rect: zone letter, 'o' occupant on zone 0, '~' water (DirtBag vt+0x58 != 0) */
        BYTE *db = cget(city, 0x13c);
        LONG x, z, x0 = atol(a[1]), z0 = atol(a[2]), x1 = atol(a[3]), z1 = atol(a[4]);
        static const char zc[] = ".rrr?ccc?iii??ASxL????#?????????";
        DWORD h = 2166136261u;
        if (x1 - x0 > 255) x1 = x0 + 255;
        if (z1 - z0 > 255) z1 = z0 + 255;
        for (x = x0; x <= x1; x++) {
            char line[300];
            int k = 0;
            for (z = z0; z <= z1 && k < 290; z++) {
                int zv = zone_at(city, x, z);
                void *o = occ_at(city, x, z);
                DWORD w = 0;
                char c;
                __try { w = ((TC2)vslot(db, 0x58))(db, NULL, (DWORD)x, (DWORD)z); } __except (1) { w = 0; }
                c = zv >= 0 && zv < 32 ? zc[zv] : '?';
                if (zv == 0 && o) c = 'o';
                if (zv == 0 && !o && w) c = '~';
                if (o) { DWORD ty = 0; __try { ty = ((TC0)vslot(o, 0x88))(o, NULL); } __except (1) { } h = (h ^ ty) * 16777619u; occ_rel(o); }
                h = (h ^ (BYTE)zv) * 16777619u; h = (h ^ (BYTE)w) * 16777619u;
                line[k++] = c;
            }
            line[k] = 0;
            mp_log("TEST> landuse x=%ld: %s", x, line);
        }
        mp_log("TEST> landuse [%ld %ld %ld %ld] fnv %08lX", x0, z0, x1, z1, h);
        return 1;
    }
    if (!_stricmp(a[0], "execmd") && n >= 2) {   /* run one of the exe's cSC3Cmd*::Execute bodies, as the menu does after
                                                   cSC3CmdFactory::CreateCommand (SC3U 0x00411523). Only the disaster / dispatch
                                                   commands, whose Execute ignores `this` and posts one message (e.g. fire
                                                   0x00411ed8: {0x6373D4E2, 0x621CDA33, 0, 0} through MessagePost) */
        static const DWORD ok_va[] = { 0x00411ed8, 0x00411f89, 0x0041203a };   /* fire, tornado, earthquake */
        DWORD va = strtoul(a[1], NULL, 16), r = 0, dummy[64];
        int i, known = 0;
        for (i = 0; i < (int)(sizeof(ok_va) / sizeof(ok_va[0])); i++) if (ok_va[i] == va) known = 1;
        if (!known) { mp_log("TEST> execmd 0x%08lX: not a known Execute", va); return 1; }
        memset(dummy, 0, sizeof(dummy));
        __try { r = ((TC0)va)((void *)dummy, NULL) & 0xff; } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0xdead; }
        mp_log("TEST> execmd 0x%08lX: Execute returned %lu, recorded %lu", va, r, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "menucmd") && n >= 2) {
        DWORD id = strtoul(a[1], NULL, 16);
        mp_log("TEST> menu command 0x%08lX posted: %d", id, mp_city_post(0x025F0A91, id));
        return 1;
    }
    if (!_stricmp(a[0], "hover") && n >= 3) { td_post(WM_MOUSEMOVE, 0, atol(a[1]), atol(a[2])); return 1; }   /* posted, the cursor is not moved */
    /* mpactions test lines:
     *   camto x z            the camera onto cell (x, z): current view (city view vt+0x94) vt+0x54 CenterOnTile (nb_drive.py)
     *   click [offx offy]    a posted left click (down + up) at the window centre + offset, then the cell picked there
     *   petq                 the petitions in the queue (manager +0x28 -> queue, **(queue+4) = sentinel node {next, prev,
     *                        record*}, SIMADV FUN_100230b0; record +0 id,
     *                        +0x11 lifetime, +0x13 closed, +0x14 persistent, +0x15 timed) and the funds
     *   (no petraise: SIMADV 0x100208ac(mgr, 215, 0, 1, 0, 6) raised a petition that crashed both games when answered)
     *   petans id answer     the petition window's button: manager vt+0x24 ButtonPressed(id, 1 yes / 2 no)
     *   cheat idhex          the cheat manager's notification slot (vt+0x28), what every typed code reaches */
    if (!_stricmp(a[0], "camto") && n >= 3) {
        BYTE *vw = fb_view_c(), *cv = NULL;
        DWORD ok = 0;
        __try {
            if (vw) cv = (BYTE *)((TC0)vslot(vw, 0x94))(vw, NULL);
            if (cv && *(DWORD *)cv == VA("SIMSPR.DLL", 0x10063390)) { ((TC3)vslot(cv, 0x54))(cv, NULL, atol(a[1]), atol(a[2]), 0); ok = 1; }
        } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 2; }
        mp_log("TEST> camto (%s,%s): %lu (view 0x%08lX)", a[1], a[2], ok, (DWORD)cv);
        return 1;
    }
    if (!_stricmp(a[0], "multi") && n >= 3) {   /* the 4-piece tool's commit (SIMGEOM 0x1000a62a) with the Theme Park keys;
                                                   "multi x z [x z ...]" checks each site in turn and commits at the first that passes */
        BYTE *bl = cget(city, 0x138);
        LONG co[3], bo[6], cost = 0;
        DWORD k[4][3], r1 = 0, r2 = 0;
        int i, s;
        for (i = 0; i < 4; i++) { k[i][0] = 0x207edc0e; k[i][1] = 0x57e; k[i][2] = 0x1f5d + i; }   /* SIMGEOM 0x1000a896, pick 0 */
        for (s = 1; s + 1 < n; s += 2) {
            co[0] = atol(a[s]) << 8; co[1] = atol(a[s + 1]) << 8; co[2] = 0x7fffffff;
            for (i = 0; i < 6; i++) bo[i] = 0x7fffffff;
            cost = 0; r2 = 0;
            r1 = ((TC7)vslot(bl, 0x34))(bl, NULL, (DWORD)co, (DWORD)k[0], (DWORD)k[1], (DWORD)k[2], (DWORD)k[3], (DWORD)bo, (DWORD)&cost) & 0xff;
            mp_log("TEST> multi Theme Park check at (%s,%s): %lu, cost %ld, bounds %ld,%ld..%ld,%ld", a[s], a[s + 1], r1, cost,
                   bo[0] >> 8, bo[1] >> 8, bo[3] >> 8, bo[4] >> 8);
            if (!r1) continue;
            for (i = 0; i < 6; i++) bo[i] = 0x7fffffff;
            r2 = ((TC8)vslot(bl, 0x48))(bl, NULL, (DWORD)co, (DWORD)k[0], (DWORD)k[1], (DWORD)k[2], (DWORD)k[3], (DWORD)bo, (DWORD)&cost, 0) & 0xff;
            mp_log("TEST> multi Theme Park at (%s,%s): check %lu, place %lu, cost %ld, recorded %lu", a[s], a[s + 1], r1, r2, cost, g_recorded);
            return 1;
        }
        mp_log("TEST> multi Theme Park: no site passed the check, recorded %lu", g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "clickcell") && n >= 3) {   /* find the window point whose pick is cell (x, z), then hover there and click */
        RECT rc;
        LONG tx = atol(a[1]), tz = atol(a[2]), x, y, cx, cz, fx = -1, fy = -1;
        GetClientRect(g_mp_hwnd, &rc);
        for (y = 8; y < rc.bottom - 8 && fx < 0; y += 4)
            for (x = 8; x < rc.right - 8; x += 4)
                if (fb_pick(x, y, &cx, &cz) && cx == tx && cz == tz) { fx = x; fy = y; break; }
        if (fx < 0) { mp_log("TEST> clickcell (%ld,%ld): not on screen", tx, tz); return 1; }
        td_post(WM_MOUSEMOVE, 0, fx - 2, fy);
        td_post(WM_MOUSEMOVE, 0, fx, fy);
        td_post(WM_MOUSEMOVE, 0, fx, fy);
        if (n < 4 || atoi(a[3])) { td_post(WM_LBUTTONDOWN, MK_LBUTTON, fx, fy); td_post(WM_LBUTTONUP, 0, fx, fy); }
        mp_log("TEST> clickcell (%ld,%ld): window point (%ld,%ld), moves%s posted", tx, tz, fx, fy, n < 4 || atoi(a[3]) ? " + click" : "");
        return 1;
    }
    if (!_stricmp(a[0], "click")) {
        RECT rc;
        LONG x, y, cx = -1, cz = -1;
        GetClientRect(g_mp_hwnd, &rc);
        x = rc.right / 2 + (n >= 3 ? atol(a[1]) : 0); y = rc.bottom / 2 + (n >= 3 ? atol(a[2]) : 0);
        fb_pick(x, y, &cx, &cz);
        td_post(WM_MOUSEMOVE, 0, x, y);
        td_post(WM_LBUTTONDOWN, MK_LBUTTON, x, y);
        td_post(WM_LBUTTONUP, 0, x, y);
        mp_log("TEST> click posted at (%ld,%ld): cell (%ld,%ld)", x, y, cx, cz);
        return 1;
    }
    if (!_stricmp(a[0], "petq")) {
        BYTE *p = cget(city, 0x1b4), *q, *head, *nd, *rec;
        int k = 0;
        LONG fl = 0;
        __try {
            BYTE *bud = cget(city, 0x15c);
            typedef __int64 (__fastcall *TI64)(void *, void *);
            fl = (LONG)((TI64)vslot(bud, 0x10))(bud, NULL);
            q = *(BYTE **)(p + 0x28); head = **(BYTE ***)(q + 4);   /* the sentinel node (SIMADV FUN_100230b0) */
            for (nd = *(BYTE **)head; nd != head && k < 64; nd = *(BYTE **)nd, k++) {
                rec = *(BYTE **)(nd + 8);
                mp_log("TEST> petition %lu closed %u lifetime %u persistent %u timed %u open-check %d", *(DWORD *)rec, rec[0x13],
                       rec[0x11], rec[0x14], rec[0x15], pet_open(p, *(DWORD *)rec));
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("TEST> petq threw 0x%08lX", GetExceptionCode()); }
        mp_log("TEST> petq: %d record(s), funds %ld", k, fl);
        return 1;
    }
    if (!_stricmp(a[0], "petans") && n >= 3) {
        BYTE *p = cget(city, 0x1b4);
        DWORD r = ((TC2)vslot(p, 0x24))(p, NULL, strtoul(a[1], NULL, 10), strtoul(a[2], NULL, 10)) & 0xff;
        mp_log("TEST> petition %s answer %s: %lu, recorded %lu", a[1], a[2], r, g_recorded);
        return 1;
    }
    if (!_stricmp(a[0], "cheat") && n >= 2) {
        /* the game's cheat manager, found as the cheat dialog finds it (cSC3CheatCodeEntryDialog::GZOnCommand 0x00428576:
           FrameWork vt+0x7c -> slot 0 (0xfa2) -> app vt+0x2c), then its vtable slot 0x28: the call DoDefaultCheatCodeProcessing
           0x0046adbe makes once the typed text matched (line 38 of the export) */
        typedef DWORD (__fastcall *F)(void *, void *, DWORD, DWORD);
        typedef BYTE *(__cdecl *FW)(void);
        MP_STR st;
        BYTE *fw, *dir, *app = NULL, *cm = NULL;
        DWORD r = 0xdead;
        g_mps_vt[6] = (void *)mps_data; g_mps_vt[7] = (void *)mps_len;
        st.vt = g_mps_vt; st.p = a[1]; st.n = (DWORD)lstrlenA(a[1]);
        __try {
            fw = ((FW)0x0045d5aeUL)();
            dir = (BYTE *)((TC0)vslot(fw, 0x7c))(fw, NULL);
            if (dir && (((TC2)vslot(dir, 0x00))(dir, NULL, 0xfa2, (DWORD)&app) & 0xff) && app) {
                ((TC0)vslot(app, 0x08))(app, NULL);
                cm = (BYTE *)((TC0)vslot(app, 0x2c))(app, NULL);
            }
            if (cm) r = ((F)vslot(cm, 0x28))(cm, NULL, (DWORD)&st, strtoul(a[1], NULL, 16)) & 0xff;
        } __except (EXCEPTION_EXECUTE_HANDLER) { r = 0xdead; }
        mp_log("TEST> cheat 0x%s through the game's cheat manager %p (vtable 0x%08lX) slot 0x28: %lu, refused so far %lu", a[1], cm,
               cm ? *(DWORD *)cm : 0, r, g_refused);
        return 1;
    }
    if (!_stricmp(a[0], "center")) {
        RECT rc;
        LONG x, y, cx = -1, cz = -1;
        GetClientRect(g_mp_hwnd, &rc);
        x = rc.right / 2 + (n >= 3 ? atol(a[1]) : 0); y = rc.bottom / 2 + (n >= 3 ? atol(a[2]) : 0);
        {   int ok = fb_pick(x, y, &cx, &cz);
            mp_log("TEST> center (%ld,%ld) of %ldx%ld: pick %d cell (%ld,%ld)", x, y, rc.right, rc.bottom, ok, cx, cz); }
        return 1;
    }
    if (!_stricmp(a[0], "lfpoke") && n >= 4) {   /* test setup, both games while paused: landfill fill */
        typedef int (__cdecl *F)(int, int, DWORD);
        F f = (F)modfn("sc3landfill.dll", "sc3landfill_test_fill");
        mp_log("TEST> landfill fill poke (%s,%s) = %s: %d (this game only: do it in every game while paused)", a[1], a[2], a[3],
               f ? f(atoi(a[1]), atoi(a[2]), strtoul(a[3], NULL, 10)) : -9);
        return 1;
    }
    if (!_stricmp(a[0], "lifeleft") && n >= 4) {   /* test setup, both games while paused: months of life left */
        typedef int (__cdecl *F)(LONG, LONG, LONG);
        F f = (F)modfn("sc3restore.dll", "sc3restore_test_left");
        mp_log("TEST> life left (%s,%s) = %s months: %d (this game only: do it in every game while paused)", a[1], a[2], a[3],
               f ? f(atol(a[1]), atol(a[2]), atol(a[3])) : -9);
        return 1;
    }
    return 0;
}
