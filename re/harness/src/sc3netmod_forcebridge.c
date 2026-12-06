/* sc3netmod_forcebridge.c - FORCEBRIDGE block of sc3netmod.dll (task forcebridge, round 2026-12-06).
 * Owner request 2026-12-06: "a button to force bridge, be able to build bridges on land".
 * #included by sc3netmod.c after sc3netmod_stylepick.c; watcher() calls forcebridge_install(m) once SIMNTWRK maps.
 * Off: SC3NETMOD_FORCEBRIDGE=0. Mode: sc3_force_span_get() == 2 (sc3netmod_forcespan.c, owned by stream forcetunnel;
 * env SC3NETMOD_FORCESPAN=2, F10 toggles 0 <-> 2, the road tool button of stream roadmenu calls sc3_force_span_set).
 *
 * The stock rule (SIMNTWRK, image base 0x10000000, re/analysis/FORCE_BRIDGE.md):
 *   drag commit FUN_10014a23 (manager vt+0xf0) -> for netType 1..3, when that network's Bridges vector is not empty
 *   and the path holds more than 3 cells, manager vt+0x144 = FUN_1000122a(p1, path, netType, bridges, out, out) ret
 *   0x18. FUN_1000122a walks the path: the span is the first run of cells where terrain (manager +0x30) vt+0x54
 *   IsWater(x, z) holds (call 0x100012eb -> FUN_10016d69), the run must be followed by a dry cell, no run cell may
 *   hold a surface occupant (manager +0x3c vt+0x78 at 0x10001304), and the deck base is the lowest vertex altitude
 *   of the run (FUN_1001a5b5 at 0x10001368 / 0x100013b9 = terrain vt+0x48, the water surface on water). Then the
 *   record choice, the cost question 0x28b, the approach terraform, the span lowering and the pieces.
 *   It returns 0 when there was no span (FUN_10014a23 then builds the plain road) and 1 when it handled the drag.
 *
 * FORCEBRIDGE, mode 2, road (1) and rail (2) only:
 *   1. slot +0x144 is wrapped. A straight drag of at least FB_MINCELLS cells is a forced bridge: the span ("band") is
 *      the drag minus FB_APPROACH cells at each end, so the stock ramps and approaches land inside the drag. Every band
 *      cell must be free of a surface occupant other than major type 5 (trees: the stock road test FUN_10009c65 lets
 *      a network replace those). Heights: ends = the lowest vertex of each end's 4 approach cells, the deck surface =
 *      the lower end + SC3NETMOD_FBRAISE (default -2: a stock shore stands 2 above its water, and the stock approach
 *      geometry, +1..+5 over the surface, only passes the approach builder vt+0x150 = FUN_100077e7 with that step;
 *      measured: surface = ground fails there, refusal 0x285 after a half-built near side). Span ground higher than
 *      both ends (a ridge) is refused. Every refusal comes BEFORE the stock builder runs (no terraform, no charge):
 *      the stock bridge refusal dialog vt+0x140(0x285, 0), the reason in sc3netmod.log. Not straight or shorter than 9
 *      cells: the stock path (a plain road).
 *   2. the water test call 0x100012eb answers "water" for band cells and "dry" for the rest of the drag; the occupant
 *      check 0x10001302 (`mov eax,[ecx]; call [eax+0x78]`, 5 bytes -> call) does not count trees on band cells.
 *   3. the altitude calls 0x10001368 / 0x100013b9 (walk) and 0x10001dbb / 0x10001df4 (the span-lowering loop) read
 *      the deck surface on the span, so the deck pieces stand at it and the ground under them keeps its shape.
 *   The stock builder then does everything else unchanged (record, cost, question, terraform, pieces, refusals).
 */
#include "sc3netmod_forcespan.c"
#include "sc3lang.h"
#include "sc3mp_mod.h"   /* sc3mp_running(): a multiplayer session */

#define FB_APPROACH 4          /* cells the stock builder needs before / after the span: -4..-1, +1..+4 */
#define FB_MINCELLS (2 * FB_APPROACH + 1)
#define FB_RAISE (-2)         /* deck surface = highest band vertex - 2: a stock shore sits 2 above its water */

typedef char (__fastcall *PFN_FbAlt)(void *mgr, void *edx, int x, int z, BYTE *out);     /* FUN_1001a5b5 ret 0xc */
typedef char (__fastcall *PFN_FbGet)(void *layer, void *edx, int *cell, void **obj);     /* layer vt+0x78 ret 8 */
typedef char (__fastcall *PFN_FbAsk)(void *mgr, void *edx, DWORD msg, int cost);        /* vt+0x140 ret 8 */
typedef void (__fastcall *PFN_FbRel)(void *obj, void *edx);                              /* obj vt+8 */

static DWORD g_fb_orig144, g_fb_water, g_fb_alt;
static volatile LONG g_fb_on;          /* set by fb_prepare for the FUN_1000122a call it precedes */
static int g_fb_axis, g_fb_fixed, g_fb_lo, g_fb_hi;   /* axis 0: x varies in [lo,hi], z == fixed; axis 1 swapped */
static BYTE g_fb_surf;
static int g_fb_raise = FB_RAISE;
static HWND g_fb_hwnd;
static int g_fb_armed;
static WNDPROC g_fb_oldproc;
static volatile LONG g_fb_n_forced, g_fb_n_refused, g_fb_n_stock, g_fb_n_water, g_fb_n_alt, g_fb_n_keep;

typedef char (__fastcall *PFN_FbMajor)(void *obj, void *edx);                           /* occupant vt+0x54 */

/* layer +0x3c vt+0x78 at a cell, filtered as the stock road test FUN_10009c65 does: an occupant of major type 5
   (vt+0x54) does not count (the network replaces it). Returns 1 = a blocking occupant. */
static int fb_blocked(void *layer, int *cell) {
    void *obj = NULL;
    char hit, major = 0;
    __try {
        hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, &obj);
        if (!hit || !obj) return 0;
        major = ((PFN_FbMajor)VT(obj, 0x54))(obj, 0);
        ((PFN_FbRel)VT(obj, 8))(obj, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 1; }
    return major != 5;
}

static int fb_in_band(int x, int z) {
    if (g_fb_axis == 0) return z == g_fb_fixed && x >= g_fb_lo && x <= g_fb_hi;
    return x == g_fb_fixed && z >= g_fb_lo && z <= g_fb_hi;
}

/* lowest / highest vertex altitude over the cells [a, b] of the drag line, both vertices across the road; -1 = off map */
static int fb_vext(BYTE *mgr, int a, int b, int want_max) {
    int i, k, best = want_max ? -1 : 256;
    for (i = a; i <= b; i++) for (k = 0; k < 2; k++) {
        int x = g_fb_axis ? g_fb_fixed + k : i, z = g_fb_axis ? i : g_fb_fixed + k;
        BYTE v = 0;
        if (!((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &v)) return -1;
        if (want_max ? v > best : v < best) best = v;
    }
    return best;
}
static int fb_vmin(BYTE *mgr, int a, int b) { return fb_vext(mgr, a, b, 0); }
static int fb_vmax(BYTE *mgr, int a, int b) { return fb_vext(mgr, a, b, 1); }

/* refuse the whole drag before anything is built or terraformed: the stock bridge refusal dialog, nothing charged */
static int fb_refuse(BYTE *mgr, const char *why, int a, int b) {
    char msg[256];
    _snprintf(msg, sizeof(msg), why, a, b);
    msg[sizeof(msg) - 1] = 0;
    InterlockedIncrement(&g_fb_n_refused);
    logf("forcebridge: REFUSED, %s", msg);
    __try { ((PFN_FbAsk)VT(mgr, 0x140))(mgr, 0, 0x285, 0); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 1;
}

/* 0 = stock, 1 = refused (return 1 to FUN_10014a23: nothing built), 2 = forced (run the stock builder) */
static int __stdcall fb_prepare(BYTE *mgr, int **path, int net) {
    int *head, *n, cnt = 0, x0 = 0, z0 = 0, xmin = 1 << 30, xmax = -(1 << 30), zmin = 1 << 30, zmax = -(1 << 30);
    int sx = 1, sz = 1, i, lo, hi;
    InterlockedExchange(&g_fb_on, 0);
    if (sc3_force_span_get() != 2 || (net != 1 && net != 2) || !path) return 0;
    if (sc3mp_running()) {
        /* a session replays the drag (manager vt+0xf0) from its Apply arguments on every PC, each with its own local
           mode: forcing here would make the PCs differ, so a session always builds stock (as forcetunnel does) */
        static int said;
        if (!said) { logf("forcebridge: multiplayer session: forced mode ignored, drags build stock"); said = 1; }
        return 0;
    }
    __try {
        head = *path;
        for (n = (int *)*head; n != head && cnt < 4096; n = (int *)*n, cnt++) {
            int x = n[2] >> 8, z = n[3] >> 8;
            if (!cnt) { x0 = x; z0 = z; }
            if (x != x0) sx = 0;
            if (z != z0) sz = 0;
            if (x < xmin) xmin = x; if (x > xmax) xmax = x;
            if (z < zmin) zmin = z; if (z > zmax) zmax = z;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### forcebridge: path walk faulted"); return 0; }
    if (!(sx ^ sz) || cnt < FB_MINCELLS) {
        InterlockedIncrement(&g_fb_n_stock);
        logf("forcebridge: drag of %d cell(s) is %s: stock path", cnt,
             !(sx ^ sz) ? "not one straight row" : "shorter than 9 cells");
        return 0;
    }
    if (sz) { g_fb_axis = 0; g_fb_fixed = z0; lo = xmin; hi = xmax; }
    else    { g_fb_axis = 1; g_fb_fixed = x0; lo = zmin; hi = zmax; }
    if (hi - lo + 1 != cnt) {
        InterlockedIncrement(&g_fb_n_stock);
        logf("forcebridge: drag of %d cell(s) spans %d: not contiguous, stock path", cnt, hi - lo + 1);
        return 0;
    }
    g_fb_lo = lo + FB_APPROACH;
    g_fb_hi = hi - FB_APPROACH;
    /* refusal: a surface occupant on a band cell (the stock walk would fall back to a plain road over it) */
    for (i = g_fb_lo; i <= g_fb_hi; i++) {
        int cell[3], x = g_fb_axis ? g_fb_fixed : i, z = g_fb_axis ? i : g_fb_fixed;
        cell[0] = x << 8; cell[1] = z << 8; cell[2] = 0;
        if (fb_blocked(*(void **)(mgr + 0x3c), cell)) return fb_refuse(mgr, "cell (%d,%d) under the span holds a "
                                                                      "surface occupant (not major type 5)", x, z);
    }
    /* heights: the two vertices across the road at every cell, ends = the four approach cells inside the drag */
    {
        int ea = fb_vmin(mgr, lo, lo + FB_APPROACH - 1), eb = fb_vmin(mgr, hi - FB_APPROACH + 1, hi);
        int bmax = fb_vmax(mgr, g_fb_lo, g_fb_hi + 1), lowend = ea < eb ? ea : eb, hiend = ea > eb ? ea : eb, s;
        if (ea < 0 || eb < 0 || bmax < 0) return fb_refuse(mgr, "a cell of the drag is outside the map", 0, 0);
        if (bmax > hiend)
            return fb_refuse(mgr, "the ground under the span (%d) is higher than both ends (%d): a ridge, not a "
                                  "valley (Force tunnel)", bmax, hiend);
        s = lowend + g_fb_raise;
        g_fb_surf = (BYTE)(s < 0 ? 0 : s > 250 ? 250 : s);
        logf("forcebridge: ends %d / %d, span ground max %d -> deck surface %d (lower end %+d)", ea, eb, bmax,
             g_fb_surf, g_fb_raise);
    }
    InterlockedIncrement(&g_fb_n_forced);
    logf("forcebridge: net %d drag (%d..%d) %s %d, span %d..%d (%d cells), deck surface %d: stock builder runs",
         net, lo, hi, g_fb_axis ? "x =" : "z =", g_fb_fixed, g_fb_lo, g_fb_hi, g_fb_hi - g_fb_lo + 1, g_fb_surf);
    InterlockedExchange(&g_fb_on, 1);
    return 2;
}

static __declspec(naked) void fb_build_wrap(void) {
    __asm {
        push ecx                        ; [esp+0xc] = path, [esp+0x10] = netType
        push dword ptr [esp + 0x10]
        push dword ptr [esp + 0x10]
        push ecx
        call fb_prepare
        pop ecx
        cmp eax, 1
        je refused
        jmp dword ptr [g_fb_orig144]
    refused:
        mov eax, 1
        ret 0x18
    }
}

static int __stdcall fb_water(int *cell) {
    InterlockedIncrement(&g_fb_n_water);
    return fb_in_band(cell[0] >> 8, cell[1] >> 8);
}

/* call 0x100012eb: FUN_10016d69 __thiscall(mgr, cell*) ret 4, al = water */
static __declspec(naked) void fb_water_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 4]
        call fb_water
        ret 4
    stock:
        jmp dword ptr [g_fb_water]
    }
}

static int __stdcall fb_alt_c(BYTE *mgr, int x, int z, BYTE *out) {
    if (fb_in_band(x, z)) { InterlockedIncrement(&g_fb_n_alt); *out = g_fb_surf; return 1; }
    return (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, out);
}

/* calls 0x10001368 / 0x100013b9: FUN_1001a5b5 __thiscall(mgr, x, z, BYTE *out) ret 0xc, al = in bounds */
static __declspec(naked) void fb_alt_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push ecx
        call fb_alt_c
        ret 0xc
    stock:
        jmp dword ptr [g_fb_alt]
    }
}

/* 0x10001302 `mov eax,[ecx]; call [eax+0x78]` (5 bytes) -> `call fb_occ_thunk`: the walk's occupant check on a span
   cell. Stack at entry as the original call had it: [ret][cell*][obj**], ecx = layer, ret 8, al = occupant found.
   On a band cell an occupant of major type 5 (trees) reads as none, as the stock road test FUN_10009c65 treats it. */
static char __stdcall fb_occ_c(void *layer, int *cell, void **out) {
    char hit = ((PFN_FbGet)VT(layer, 0x78))(layer, 0, cell, out);
    if (hit && *out && g_fb_on && fb_in_band(cell[0] >> 8, cell[1] >> 8)
        && ((PFN_FbMajor)VT(*out, 0x54))(*out, 0) == 5) {
        ((PFN_FbRel)VT(*out, 8))(*out, 0);
        *out = NULL;
        return 0;
    }
    return hit;
}

static __declspec(naked) void fb_occ_thunk(void) {
    __asm {
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        push ecx
        call fb_occ_c
        ret 8
    }
}

/* calls 0x10001dbb / 0x10001df4: the span-lowering loop reads both vertices across the road, (x, z) and the one +1 on
   the other axis, and lowers each one above the deck surface down to it. On a forced bridge every vertex of a band
   cell reads as the deck surface, so the ground under the deck keeps its shape. */
static int fb_in_vband(int x, int z) {
    if (g_fb_axis == 0) return (z == g_fb_fixed || z == g_fb_fixed + 1) && x >= g_fb_lo && x <= g_fb_hi + 1;
    return (x == g_fb_fixed || x == g_fb_fixed + 1) && z >= g_fb_lo && z <= g_fb_hi + 1;
}

static int __stdcall fb_alt2_c(BYTE *mgr, int x, int z, BYTE *out) {
    if (fb_in_vband(x, z)) {
        BYTE a = 0;
        int r = (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, &a);
        if (r && a > g_fb_surf) InterlockedIncrement(&g_fb_n_keep);
        *out = g_fb_surf;
        return r;
    }
    return (BYTE)((PFN_FbAlt)g_fb_alt)(mgr, 0, x, z, out);
}

static __declspec(naked) void fb_alt2_thunk(void) {
    __asm {
        cmp dword ptr [g_fb_on], 0
        je stock
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push dword ptr [esp + 0xc]
        push ecx
        call fb_alt2_c
        ret 0xc
    stock:
        jmp dword ptr [g_fb_alt]
    }
}

/* ---------------------------------------------------------------- F10 key: toggle mode 2 (temporary, until roadmenu) */
static LRESULT CALLBACK fb_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if ((m == WM_SYSKEYDOWN || m == WM_SYSKEYUP || m == WM_KEYDOWN || m == WM_KEYUP) && wp == VK_F10) {
        if ((m == WM_SYSKEYDOWN || m == WM_KEYDOWN) && !(lp & 0x40000000)) {
            sc3_force_span_set(sc3_force_span_get() == 2 ? 0 : 2);
            logf("forcebridge: key F10 -> force span mode %d", sc3_force_span_get());
        }
        return 0;
    }
    return CallWindowProcA(g_fb_oldproc, h, m, wp, lp);
}

static BOOL CALLBACK fb_enum(HWND h, LPARAM p) {
    DWORD pid = 0;
    char cls[64];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || !GetClassNameA(h, cls, sizeof(cls))) return TRUE;
    if (GetWindow(h, GW_OWNER)) return TRUE;
    *(HWND *)p = h;
    return FALSE;
}

static DWORD WINAPI fb_key_thread(LPVOID p) {
    HWND h = NULL;
    int k;
    (void)p;
    for (k = 0; k < 1200 && !h; k++) { Sleep(500); EnumWindows(fb_enum, (LPARAM)&h); }
    if (!h) { logf("### forcebridge: no game window, F10 key not hooked"); return 0; }
    g_fb_hwnd = h;
    g_fb_oldproc = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)fb_wndproc);
    logf("forcebridge: window 0x%08lX subclassed for F10", (DWORD)h);
    return 0;
}

/* ---------------------------------------------------------------- the road tool panel (stream roadmenu) */
static int fb_es(void) {
    const char *c = sc3lang_code(0);
    return c && c[0] == 'e' && c[1] == 's';
}

/* NULL = the "Force bridge" button is usable on this tool (net 1 road, 2 rail), else the reason, in the game's text
   language. Read by the road tool panel through GetProcAddress, as sc3_force_tunnel_blocked. */
__declspec(dllexport) const char *__cdecl sc3_force_bridge_blocked(int net) {
    if (!g_fb_armed)
        return SC3TR(fb_es(), "forcebridge.off", "Puente forzado no disponible: los archivos del juego no son los esperados",
                     "Force bridge is not available: the game files differ from the expected version");
    if (net != 1 && net != 2)
        return SC3TR(fb_es(), "forcebridge.net", "Puente forzado: solo carreteras y v\xed" "as de tren",
                     "Force bridge: roads and rail only");
    if (sc3mp_running())
        return SC3TR(fb_es(), "forcebridge.mp", "El puente forzado no est\xe1 disponible en una partida multijugador",
                     "Force bridge is not available in a multiplayer session");
    return NULL;
}

/* ---------------------------------------------------------------- install */
static int fb_is_call(BYTE *m, DWORD rva, DWORD want) {
    BYTE *p = m + rva;
    return !IsBadReadPtr(p, 5) && p[0] == 0xE8 && (DWORD)(p + 5) + *(DWORD *)(p + 1) == (DWORD)m + want;
}

static void forcebridge_install(BYTE *m) {
    DWORD *slot = (DWORD *)(m + 0x2c7bc + 0x144), nv = (DWORD)fb_build_wrap, w, a1, a2;
    char v[16];
    if (env_off("SC3NETMOD_FORCEBRIDGE")) { logf("forcebridge: off (SC3NETMOD_FORCEBRIDGE=0)"); return; }
    if (GetEnvironmentVariableA("SC3NETMOD_FBRAISE", v, sizeof(v))) g_fb_raise = atoi(v);
    if (IsBadReadPtr(slot, 4) || *slot != (DWORD)m + 0x122a) {
        logf("### forcebridge: manager vtable +0x144 != FUN_1000122a - FORCEBRIDGE OFF");
        return;
    }
    g_fb_alt = (DWORD)m + 0x1a5b5;
    g_fb_water = (DWORD)m + 0x16d69;
    if (!fb_is_call(m, 0x12eb, 0x16d69) || !fb_is_call(m, 0x1368, 0x1a5b5) || !fb_is_call(m, 0x13b9, 0x1a5b5)
        || !fb_is_call(m, 0x1dbb, 0x1a5b5) || !fb_is_call(m, 0x1df4, 0x1a5b5)) {
        logf("### forcebridge: FUN_1000122a walk calls differ - FORCEBRIDGE OFF");   /* all or nothing */
        return;
    }
    {
        static const BYTE occ[] = {0x8b, 0x01, 0xff, 0x50, 0x78, 0x84, 0xc0};   /* mov eax,[ecx]; call [eax+0x78]; test al,al */
        if (!bytes_are(m + 0x1302, occ, sizeof(occ))) {
            logf("### forcebridge: occupant check bytes at 0x10001302 differ - FORCEBRIDGE OFF");
            return;
        }
    }
    if (!write_rel(m + 0x1302, 0xE8, (void *)fb_occ_thunk, 5)) {
        logf("### forcebridge: occupant check patch failed - FORCEBRIDGE OFF");
        return;
    }
    w = retarget_call(m, 0x12eb, 0x16d69, (void *)fb_water_thunk);
    a1 = retarget_call(m, 0x1368, 0x1a5b5, (void *)fb_alt_thunk);
    a2 = retarget_call(m, 0x13b9, 0x1a5b5, (void *)fb_alt_thunk)
       && retarget_call(m, 0x1dbb, 0x1a5b5, (void *)fb_alt2_thunk) && retarget_call(m, 0x1df4, 0x1a5b5, (void *)fb_alt2_thunk);
    g_fb_orig144 = *slot;
    if (!w || !a1 || !a2 || !write_code((BYTE *)slot, &nv, 4)) {
        logf("### forcebridge: patch failed (water %s, alt %s/%s) - FORCEBRIDGE partly armed, mode 2 does nothing",
             w ? "ok" : "NO", a1 ? "ok" : "NO", a2 ? "ok" : "NO");
        return;
    }
    g_fb_armed = 1;
    logf("forcebridge: armed (slot +0x144 wrapped, walk calls 0x100012eb/0x10001302/0x10001368/0x100013b9, lowering loop 0x10001dbb/0x10001df4), deck = lower end %+d, mode %d",
         g_fb_raise, sc3_force_span_get());
    if (!env_off("SC3NETMOD_FORCEBRIDGE_KEYS")) CreateThread(NULL, 0, fb_key_thread, NULL, 0, NULL);
}

static void forcebridge_stats(void) {
    if (g_fb_n_forced || g_fb_n_refused || g_fb_n_stock)
        logf("stats(forcebridge): forced=%ld refused=%ld stock=%ld water-answers=%ld alt-answers=%ld ground-kept=%ld",
             g_fb_n_forced, g_fb_n_refused, g_fb_n_stock, g_fb_n_water, g_fb_n_alt, g_fb_n_keep);
}
