/* sc3bigcity.c - "Enorme" city size mod for SimCity 3000 Unlimited.
 *
 * Adds a fifth size option to the New City dialog, plus a slider that picks the map side
 * from 512 to 1024 tiles in steps of 128. The map stays square. Shipped sizes 64/128/192/256
 * are untouched.
 *
 * Everything is applied in memory. No game file is modified. Delivery is the same as the
 * other mods: bigcity_launch.exe starts SC3U.exe suspended and injects this DLL.
 *
 * WHAT IT CHANGES (all evidence in re/analysis/formats/BIGGER_CITIES.md):
 *
 *  1. SIMDIRT terrain vertex buffer (the crash at N > 256). The singleton's +0x2c buffer is a
 *     ushort per vertex, sized and strided for N=256 at 12 immediates. We size it ONCE for the
 *     maximum (1024): size 2*1025*1025, stride 1025, corner disp 2*(1025+1). Every access to the
 *     buffer goes through one of those 12 sites (all 13 DAT_10025bac+0x2c references checked), so
 *     a fixed max layout is correct for every map size, shipped ones included, and removes the
 *     row aliasing that a size-only patch leaves at N > 256.
 *
 *  2. SIMINIT FUN_1000c09c writes N into all three city-descriptor extents, one of which (+0x40)
 *     is the VERTICAL extent. Occupant Z is packed into 8 bits with no mask (SIMGEOM 0x1001d1bf),
 *     so a vertical extent above 256 can spill into the orientation bits. We clamp +0x40 to 256,
 *     which is exactly what every shipped 256 city already gets. N <= 256 is unchanged.
 *
 *  3. SIMUI FUN_1005eb40, the New City OK path. The "else" arm at 0x1005ecf8
 *     (mov [esi+0x174], 0x100) is replaced by a jump to size_hook: if the selected radio is ours,
 *     +0x174 = the slider's size, otherwise 256 as shipped. The saved radio id ([edi+8]) is put
 *     back to the shipped 256 id so the game's own settings never hold an id it does not know.
 *
 *  4. UI: when the size option group (0x2552484e) appears, add our radio to it, and a slider +
 *     size label to the dialog. Polled from the GZGraphicD heartbeat (game thread), like
 *     sc3slider.c. The dialog object is reused across openings; we detect our own radio by id.
 *
 * Helpers (logging, GZ tree walk, widget recipes, detour installer) are copied from
 * sc3slider.c, which copied them from sc3probe.c. See re/analysis/PREFS_UI.md for the widget API.
 *
 * Build: re/harness/build_bigcity.ps1 (32-bit, must match SC3U.exe).
 */

#include <windows.h>
#include "sc3mods_guard.h"
#include "sc3lang.h"   /* modlang: SC3TR, mod text from the per-language tables */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================ logging */

static CRITICAL_SECTION g_lock;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static LARGE_INTEGER g_freq, g_t0;
static HMODULE g_self;

static void logf(const char *fmt, ...) {
    char buf[2048];
    char line[2176];
    va_list ap;
    LARGE_INTEGER now;
    double ms;
    DWORD wrote;
    int n;

    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    buf[sizeof(buf) - 1] = 0;
    va_end(ap);

    QueryPerformanceCounter(&now);
    ms = (double)(now.QuadPart - g_t0.QuadPart) * 1000.0 / (double)g_freq.QuadPart;

    n = _snprintf(line, sizeof(line) - 1, "[%9.3f ms][tid %04lx] %s\r\n",
                  ms, GetCurrentThreadId(), buf);
    if (n < 0) return;
    line[sizeof(line) - 1] = 0;

    EnterCriticalSection(&g_lock);
    if (g_log != INVALID_HANDLE_VALUE)
        WriteFile(g_log, line, (DWORD)n, &wrote, NULL);
    LeaveCriticalSection(&g_lock);
    OutputDebugStringA(line);
}

/* sibling file of this DLL */
static void self_path(char *out, int cap, const char *leaf) {
    char *slash;
    if (!GetModuleFileNameA(g_self, out, cap)) { out[0] = 0; return; }
    slash = strrchr(out, '\\');
    if (slash) slash[1] = 0; else out[0] = 0;
    lstrcatA(out, leaf);
}

static void log_open(void) {
    char path[MAX_PATH];
    /* The game's cwd is Apps\, so a relative default would land there. Default beside the DLL. */
    if (!GetEnvironmentVariableA("SC3BIGCITY_LOG", path, sizeof(path)))
        self_path(path, sizeof(path), "sc3bigcity.log");
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

/* ============================================================ config (bigcity.ini) */

#define BIG_MIN   512
#define BIG_MAX   1024
#define BIG_STEP  128

static volatile LONG g_big_n = BIG_MIN;      /* current slider size */
static int  g_last_big;                     /* the last New City used our option */
static char g_caption[64];                  /* bigcity.ini [city] caption=; empty = "Enorme" from the language tables (modlang) */
static int  g_fix_vertical = 1;
static int  g_windowed = 1;

/* the size option's caption: the ini's own text, else the table text (asked late: the language is known at UI time) */
static const char *big_cap(void) { return g_caption[0] ? g_caption : SC3TR(1, "bigcity.huge", "Enorme", "Huge"); }

static int snap_size(int v) {
    int n = BIG_MIN + ((v - BIG_MIN + BIG_STEP / 2) / BIG_STEP) * BIG_STEP;
    if (n < BIG_MIN) n = BIG_MIN;
    if (n > BIG_MAX) n = BIG_MAX;
    return n;
}

static void ini_read(void) {
    char path[MAX_PATH];
    self_path(path, sizeof(path), "bigcity.ini");
    if (!path[0]) return;
    g_big_n = snap_size(GetPrivateProfileIntA("city", "size", BIG_MIN, path));
    g_last_big = GetPrivateProfileIntA("city", "selected", 0, path) ? 1 : 0;
    GetPrivateProfileStringA("city", "caption", "", g_caption, sizeof(g_caption), path);
    g_fix_vertical = GetPrivateProfileIntA("fixes", "clamp_vertical", 1, path) ? 1 : 0;
    g_windowed = GetPrivateProfileIntA("display", "windowed", 1, path) ? 1 : 0;
}

static void ini_write(int n, int selected) {
    char path[MAX_PATH], buf[16];
    self_path(path, sizeof(path), "bigcity.ini");
    if (!path[0]) return;
    _snprintf(buf, sizeof(buf) - 1, "%d", n); buf[sizeof(buf) - 1] = 0;
    WritePrivateProfileStringA("city", "size", buf, path);
    WritePrivateProfileStringA("city", "selected", selected ? "1" : "0", path);
}

/* ============================================================ in-memory code patching */

static int write_code(BYTE *p, const void *src, int n) {
    DWORD old;
    if (!VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(p, src, n);
    (void)0; /* VirtualProtect(p, n, old, &old); left RWX, see the note below */
    FlushInstructionCache(GetCurrentProcess(), p, n);
    return 1;
}

static int write_jmp(BYTE *at, void *to, int len) {
    BYTE b[16];
    int i;
    if (len < 5 || len > 16) return 0;
    b[0] = 0xE9;
    *(DWORD *)(b + 1) = (DWORD)to - (DWORD)(at + 5);
    for (i = 5; i < len; i++) b[i] = 0x90;
    return write_code(at, b, len);
}

/* ---- 1. SIMDIRT terrain buffer, fixed max layout */

#define DIRT_STRIDE   (BIG_MAX + 1)                          /* 1025 */
#define DIRT_SIZE     (2 * DIRT_STRIDE * DIRT_STRIDE)        /* 0x201002 */
#define DIRT_CORNER   (2 * (DIRT_STRIDE + 1))                /* 0x804 */

typedef struct { DWORD rva; BYTE prefix[4]; int plen; DWORD shipped; DWORD value; } SITE;

static const SITE g_dirt_sites[] = {
    /* SIZE: push imm32 */
    { 0x166E0, {0x68}, 1, 0x20402, DIRT_SIZE },
    { 0x132C3, {0x68}, 1, 0x20402, DIRT_SIZE },
    { 0x14159, {0x68}, 1, 0x20402, DIRT_SIZE },
    { 0x1469F, {0x68}, 1, 0x20402, DIRT_SIZE },
    /* STRIDE: imul r, r, imm32 */
    { 0x12D0F, {0x69, 0xc9}, 2, 0x101, DIRT_STRIDE },
    { 0x12D2D, {0x69, 0xc9}, 2, 0x101, DIRT_STRIDE },
    { 0x12D4E, {0x69, 0xc9}, 2, 0x101, DIRT_STRIDE },
    { 0x12D6C, {0x69, 0xc9}, 2, 0x101, DIRT_STRIDE },
    { 0x130B0, {0x69, 0xd2}, 2, 0x101, DIRT_STRIDE },
    { 0x13FC0, {0x69, 0xc9}, 2, 0x101, DIRT_STRIDE },
    { 0x14512, {0x69, 0xd2}, 2, 0x101, DIRT_STRIDE },
    /* CORNER: mov word [edx+ecx*2+disp32], ax */
    { 0x12D3E, {0x66, 0x89, 0x84, 0x4a}, 4, 0x204, DIRT_CORNER },
};

/* Terrain generator subdivision depth. FUN_10017c2d calls the midpoint subdivision
 * FUN_100177b7(this,0,0,W-1,H-1,min(W-1,H-1),8) at 0x10017f3b; the `push 8` is at 0x10017f2f.
 * Depth 8 = 9 rounds = every vertex only while N <= 512. Above that, 3/4 of the vertices are
 * never written and stay at height 0: a pit on every tile (the "spikes", owner 2026-10-06).
 * The 10 bytes 0x10017f2f..0x10017f38 (push 8; push [eax]; push ecx; push edx; push 0; push 0)
 * are replaced by a jump to depth_hook, which pushes 9 when N > 512 and the stock 8 otherwise,
 * so every shipped size (and the dialog's regenerate buttons) generate exactly as before. */
static DWORD g_depth_ret;            /* SIMDIRT+0x17f39 (mov ecx, esi; call) */

/* River density. FUN_100187da carves the river at a fixed 1024 Bezier samples
 * (alloc push 0x2000 @0x10018831, count push 0x400 @0x10018a51, loop cmp 0x400 @0x10018b37,
 * height ramp shr 10 @0x10018aab). Each sample carves a short cross, so on a 1024 map the
 * samples land more than a tile apart and the river breaks into dashes (owner screenshot
 * 2026-10-06). The sampler divides by its count (FUN_10018c30: fdivr by the count arg), so a
 * larger count is safe. 4096 samples when N > 512, stock 1024 otherwise. Rivers are carved after
 * the subdivision, inside the same generator call, so depth_hook sets it for the current map. */
typedef struct { DWORD rva; int off; DWORD stock; DWORD big; int width; } RIVERSITE;
static const RIVERSITE g_river[] = {
    { 0x18831, 1, 0x2000, 0x8000, 4 },   /* push imm32: buffer bytes (8 per sample) */
    { 0x18a51, 1, 0x400,  0x1000, 4 },   /* push imm32: sample count */
    { 0x18b37, 3, 0x400,  0x1000, 4 },   /* cmp [ebp+8], imm32: loop bound */
    { 0x18aab, 2, 10,     12,     1 },   /* shr ebx, imm8: ramp over the samples */
};
static BYTE *g_dirt_base;
static int   g_river_big = -1;

static void __stdcall set_river(DWORD n) {
    int big = n > 0x200, i;
    if (!g_dirt_base || big == g_river_big) return;
    for (i = 0; i < 4; i++) {
        BYTE *p = g_dirt_base + g_river[i].rva + g_river[i].off;
        DWORD v = big ? g_river[i].big : g_river[i].stock;
        write_code(p, &v, g_river[i].width);
    }
    g_river_big = big;
    logf("### DIRT: N=%lu -> depth %d, river samples %d", n, big ? 9 : 8, big ? 4096 : 1024);
}

static int check_river(BYTE *b) {
    static const BYTE pre[4][3] = { {0x68}, {0x68}, {0x81, 0x7d, 0x08}, {0xc1, 0xeb} };
    static const int plen[4] = { 1, 1, 3, 2 };
    int i;
    for (i = 0; i < 4; i++) {
        BYTE *p = b + g_river[i].rva;
        DWORD v = 0;
        memcpy(&v, p + g_river[i].off, g_river[i].width);
        if (memcmp(p, pre[i], plen[i]) != 0 || v != g_river[i].stock) {
            logf("### DIRT: river site +0x%05lX unexpected - river density not changed", g_river[i].rva);
            return 0;
        }
    }
    g_dirt_base = b;
    return 1;
}

__declspec(naked) static void depth_hook(void) {
    __asm {
        pushad
        push dword ptr [eax]
        call set_river
        popad
        cmp dword ptr [eax], 0x200
        ja deep
        push 8
        jmp args
    deep:
        push 9
    args:
        push dword ptr [eax]
        push ecx
        push edx
        push 0
        push 0
        jmp dword ptr [g_depth_ret]
    }
}

static int patch_depth(BYTE *b) {
    static const BYTE expect[] = { 0x6a, 0x08, 0xff, 0x30, 0x51, 0x52, 0x6a, 0x00, 0x6a, 0x00 };
    BYTE *p = b + 0x17f2f;
    if (memcmp(p, expect, sizeof(expect)) != 0) { logf("### DIRT: depth site unexpected"); return 0; }
    check_river(b);
    g_depth_ret = (DWORD)b + 0x17f39;
    if (!write_jmp(p, (void *)depth_hook, 10)) return 0;
    logf("### DIRT: terrain subdivision depth 8 -> 9 when N > 512 (SIMDIRT+0x17f2f)");
    return 1;
}

static int patch_simdirt(HMODULE m) {
    int i, n = sizeof(g_dirt_sites) / sizeof(g_dirt_sites[0]);
    BYTE *b = (BYTE *)m;
    /* verify all first: never half-patch */
    for (i = 0; i < n; i++) {
        const SITE *s = &g_dirt_sites[i];
        DWORD cur = *(DWORD *)(b + s->rva + s->plen);
        if (memcmp(b + s->rva, s->prefix, s->plen) != 0 || (cur != s->shipped && cur != s->value)) {
            logf("### DIRT: site +0x%05lX unexpected (val 0x%lX) - NOT patching SIMDIRT", s->rva, cur);
            return 0;
        }
    }
    for (i = 0; i < n; i++) {
        const SITE *s = &g_dirt_sites[i];
        DWORD v = s->value;
        if (!write_code(b + s->rva + s->plen, &v, 4)) { logf("### DIRT: write failed"); return 0; }
    }
    if (!patch_depth(b)) return 0;
    logf("### DIRT: 12 sites -> size 0x%X stride %d corner 0x%X (max map %d)",
         DIRT_SIZE, DIRT_STRIDE, DIRT_CORNER, BIG_MAX);
    return 1;
}

/* ---- 2. SIMINIT vertical extent clamp */

__declspec(naked) static void dims_hook(void) {
    __asm {
        mov eax, [esp + 4]
        mov [ecx + 0x3c], eax
        mov [ecx + 0x44], eax
        cmp eax, 0x100
        jbe keep
        mov eax, 0x100
    keep:
        mov [ecx + 0x40], eax
        ret 4
    }
}

static int patch_siminit(HMODULE m) {
    static const BYTE expect[] = { 0x8b, 0x44, 0x24, 0x04, 0x89, 0x41, 0x3c, 0x89, 0x41, 0x40,
                                   0x89, 0x41, 0x44, 0xc2, 0x04, 0x00 };
    BYTE *p = (BYTE *)m + 0xc09c;
    if (memcmp(p, expect, sizeof(expect)) != 0) {
        logf("### DIMS: SIMINIT+0xc09c unexpected bytes - vertical clamp not installed");
        return 0;
    }
    if (!write_jmp(p, (void *)dims_hook, 5)) return 0;
    logf("### DIMS: SIMINIT+0xc09c -> vertical extent clamped to 256");
    return 1;
}

/* ---- 3. SIMUI New City size arm */

#define RADIO_256_ID   0x25524852
#define SIZE_GROUP_ID  0x2552484e
#define BIG_RADIO_ID   0x2552485b
#define BIG_SLIDER_ID  0x2552485c
#define IID_OPTGROUP   0xa1336cc0
#define IID_SLIDER     0x21325207

static DWORD g_simui_ret;            /* SIMUI+0x5ed26, where every size arm rejoins */
static volatile LONG g_last_created; /* size handed to the generator by the last OK */

typedef int (__fastcall *PFN_GetChildAs)(void *, void *, DWORD, DWORD, void **);
typedef int (__fastcall *PFN_GetVal)(void *, void *);
typedef int (__fastcall *PFN_Rel)(void *, void *);

static void *gz_vslot(void *obj, unsigned off);

/* Called from size_hook on the game thread with the dialog object. Reads the slider directly so
   a drag immediately before OK is never lost to the 10 Hz poll. */
static int __stdcall big_resolve(void *dlg) {
    PFN_GetChildAs get = (PFN_GetChildAs)gz_vslot(dlg, 0x80);
    void *s = NULL;
    int n = g_big_n;
    if (get && get(dlg, NULL, BIG_SLIDER_ID, IID_SLIDER, &s) && s && !IsBadReadPtr(s, 4)) {
        PFN_GetVal gv = (PFN_GetVal)gz_vslot(s, 0x10);
        PFN_Rel   rl = (PFN_Rel)gz_vslot(s, 0x08);
        if (gv) n = snap_size(gv(s, NULL));
        if (rl) rl(s, NULL);
    }
    g_big_n = n;
    g_last_created = n;
    ini_write(n, 1);
    logf("### SIZE: New City OK with \"%s\" -> %d x %d", big_cap(), n, n);
    return n;
}

static void __stdcall big_not_ours(void) {
    g_last_created = 256;
    if (g_last_big) { g_last_big = 0; ini_write(g_big_n, 0); }
}

/* At entry: eax = selected radio id - 0x25524852, esi = dialog, edi = settings struct. */
__declspec(naked) static void size_hook(void) {
    __asm {
        cmp eax, (BIG_RADIO_ID - RADIO_256_ID)
        jne shipped
        pushad
        push esi
        call big_resolve
        mov [esp + 28], eax                  /* into the saved EAX slot */
        popad
        mov dword ptr [esi + 0x174], eax
        mov dword ptr [edi + 8], RADIO_256_ID
        jmp dword ptr [g_simui_ret]
    shipped:
        pushad
        call big_not_ours
        popad
        mov dword ptr [esi + 0x174], 0x100
        jmp dword ptr [g_simui_ret]
    }
}

static int patch_simui(HMODULE m) {
    static const BYTE expect[] = { 0xc7, 0x86, 0x74, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00 };
    BYTE *p = (BYTE *)m + 0x5ecf8;
    if (memcmp(p, expect, sizeof(expect)) != 0) {
        logf("### SIZE: SIMUI+0x5ecf8 unexpected bytes (patched on disk?) - option disabled");
        return 0;
    }
    g_simui_ret = (DWORD)m + 0x5ed26;
    if (!write_jmp(p, (void *)size_hook, 10)) return 0;
    logf("### SIZE: SIMUI+0x5ecf8 hooked (radio 0x%08X -> slider size)", BIG_RADIO_ID);
    return 1;
}

/* ---- 5. SIMSPR 16-bit cell anchors (camera refusing every step, zoom 3/4 blank at N > 256).
 * Every 0x14-byte cell record keeps its anchor as BYTES (+8 X, +9 Y); record bytes +0x12/+0x13
 * are unused and now hold the high bytes. 8 writes + 48 reads, all in SIMSPR, are detoured.
 * The table and the reasoning are generated by re/tools/gen_anchor16.py. All-or-nothing: if any
 * site differs from the shipped bytes (another mod, a patched DLL), nothing is installed. */
#include "anchor16_sites.h"

static int patch_anchor16(HMODULE m) {
    BYTE *b = (BYTE *)m, *pool, *c;
    int i, n = sizeof(g_anchor_sites) / sizeof(g_anchor_sites[0]), total = 0;
    for (i = 0; i < n; i++) {
        const ANCHORSITE *s = &g_anchor_sites[i];
        if (memcmp(b + s->rva, s->orig, s->origlen) != 0) {
            logf("### ANCHOR: SIMSPR+0x%05lX differs from shipped - 16-bit anchors NOT installed", s->rva);
            return 0;
        }
        total += s->cavelen + 5 + 15;
    }
    pool = (BYTE *)VirtualAlloc(NULL, total, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!pool) { logf("### ANCHOR: VirtualAlloc failed"); return 0; }
    c = pool;
    for (i = 0; i < n; i++) {
        const ANCHORSITE *s = &g_anchor_sites[i];
        int k;
        memcpy(c, s->cave, s->cavelen);
        for (k = 0; k < s->nrel; k++) {
            BYTE *at = c + s->relofs[k];
            *(DWORD *)at = (DWORD)(b + s->reltgt[k]) - (DWORD)(at + 4);
        }
        c[s->cavelen] = 0xE9;
        *(DWORD *)(c + s->cavelen + 1) = (DWORD)(b + s->rva + s->len) - (DWORD)(c + s->cavelen + 5);
        if (!write_jmp(b + s->rva, c, s->len)) { logf("### ANCHOR: write failed at +0x%05lX", s->rva); return 0; }
        c += (s->cavelen + 5 + 15) & ~15;
    }
    FlushInstructionCache(GetCurrentProcess(), pool, total);
    logf("### ANCHOR: %d SIMSPR sites detoured - cell anchors are 16-bit (+0x12/+0x13 high bytes)", n);
    return 1;
}

/* ============================================ GZ window-tree helpers (from sc3slider.c) */

typedef void * (__cdecl    *PFN_GetWinMgr)(void);
typedef void * (__fastcall *PFN_WM_Get)(void *);

static void *g_gz_found;
static int   g_sizeopt = 1;   /* SIZEOPT block below; SC3BIGCITY_SIZEOPT=0 = shipped behaviour */

static void *gz_winmgr(void) {
    static void *cached;
    PFN_GetWinMgr get;
    if (cached) return cached;
    get = (PFN_GetWinMgr)((BYTE *)GetModuleHandleA(NULL) + 0x703A7);
    if (IsBadCodePtr((FARPROC)get)) return NULL;
    cached = get();
    if (cached && IsBadReadPtr(cached, 4)) cached = NULL;
    return cached;
}

static void *gz_vslot(void *obj, unsigned off) {
    void **vt;
    if (!obj || IsBadReadPtr(obj, 4)) return NULL;
    vt = *(void ***)obj;
    if (!vt || IsBadReadPtr(vt, off + 4)) return NULL;
    return vt[off / 4];
}

static int gz_find_by_id_quiet(void *win, DWORD id, int depth) {
    DWORD *w = (DWORD *)win;
    DWORD sentinel, node;
    int guard = 0;
    if (!win || depth > 12) return 0;
    /* SIZEOPT: read only +0x10 (id) and +0x34 (child list); the shipped guard asked for 0xd8 bytes */
    if (g_sizeopt ? IsBadReadPtr((BYTE *)win + 0x10, 4) || IsBadReadPtr((BYTE *)win + 0x34, 4) : IsBadReadPtr(win, 0xd8)) return 0;
    if (w[0x10 / 4] == id) { g_gz_found = win; return 1; }
    sentinel = w[0x34 / 4];
    if (!sentinel || IsBadReadPtr((void *)sentinel, g_sizeopt ? 4 : 0xc)) return 0;
    for (node = *(DWORD *)sentinel;
         node && node != sentinel && guard < 400;
         node = *(DWORD *)node, guard++) {
        if (IsBadReadPtr((void *)node, 0xc)) break;
        if (gz_find_by_id_quiet(*(void **)(node + 8), id, depth + 1)) return 1;
    }
    return 0;
}

static void *gz_root(void) {
    void *wm = gz_winmgr();
    PFN_WM_Get getroot = wm ? (PFN_WM_Get)gz_vslot(wm, 0x0c) : NULL;
    return getroot ? getroot(wm) : NULL;
}

static void *find_id(void *from, DWORD id) {
    g_gz_found = NULL;
    if (!from || !gz_find_by_id_quiet(from, id, 0)) return NULL;
    return g_gz_found;
}

static int win_visible(void *w) {
    return w && !IsBadReadPtr(w, 0xa4) && (*(DWORD *)((BYTE *)w + 0xa0) & 1);
}

static void log_rect(const char *tag, void *w) {
    int *l;
    if (!w || IsBadReadPtr(w, 0x90)) return;
    l = (int *)((BYTE *)w + 0x80);
    logf("### UI: %-8s id 0x%08lX local %d,%d,%d,%d  abs %d,%d,%d,%d", tag,
         *(DWORD *)((BYTE *)w + 0x10), l[0], l[1], l[2], l[3],
         ((int *)((BYTE *)w + 0x14))[0], ((int *)((BYTE *)w + 0x14))[1],
         ((int *)((BYTE *)w + 0x14))[2], ((int *)((BYTE *)w + 0x14))[3]);
}

static void log_children(const char *tag, void *win) {
    DWORD sentinel, node;
    int guard = 0;
    if (!win || IsBadReadPtr(win, 0xd8)) return;
    log_rect(tag, win);
    sentinel = *(DWORD *)((BYTE *)win + 0x34);
    if (!sentinel || IsBadReadPtr((void *)sentinel, 0xc)) return;
    for (node = *(DWORD *)sentinel; node && node != sentinel && guard < 100;
         node = *(DWORD *)node, guard++) {
        if (IsBadReadPtr((void *)node, 0xc)) break;
        log_rect("  child", *(void **)(node + 8));
    }
}

/* ============================================ widgets (recipes from PREFS_UI.md) */

#define SIMUI_WIDGET_FACTORY_RVA 0x85065
#define SIMUI_STR_CTOR_RVA       0x5eb6
#define SIMUI_STR_DTOR_RVA       0x6057
#define SIMUI_COLOUR_SVC_RVA     0x85039

typedef void *(__cdecl    *PFN_Factory)(void);
typedef void *(__fastcall *PFN_CreateSlider)(void *, void *, DWORD, int, int, int, int);
typedef void *(__fastcall *PFN_GetWin)(void *, void *);
typedef int   (__fastcall *PFN_SetInt)(void *, void *, int);
typedef int   (__fastcall *PFN_SetXY)(void *, void *, int, int);
typedef int   (__fastcall *PFN_AddChild)(void *, void *, void *);
typedef void *(__fastcall *PFN_StrCtor)(void *);
typedef void  (__fastcall *PFN_StrDtor)(void *);
typedef void  (__fastcall *PFN_StrSetChar)(void *, void *, const char *);
typedef void *(__fastcall *PFN_CreateLabel)(void *, void *, DWORD, void *);
typedef void *(__fastcall *PFN_GetFont)(void *, void *, int);
typedef WORD  (__fastcall *PFN_MakeColour)(void *, void *, int, int, int);
typedef void  (__fastcall *PFN_SetPtr)(void *, void *, void *);
typedef void  (__fastcall *PFN_SetWord)(void *, void *, WORD);
typedef int   (__fastcall *PFN_QI)(void *, void *, DWORD, void **);
typedef int   (__fastcall *PFN_AddOption)(void *, void *, DWORD, void *, int, int, int);
typedef int   (__fastcall *PFN_Select)(void *, void *, DWORD);
typedef int   (__fastcall *PFN_Void)(void *, void *);

/* A GZ string object (SIMUI PTR_FUN_100a2410 class, 5 dwords). */
typedef struct { BYTE b[0x20]; } GZSTR;

static int gzstr_init(GZSTR *s, const char *text) {
    HMODULE simui = GetModuleHandleA("SIMUI.DLL");
    PFN_StrCtor ctor;
    PFN_StrSetChar set;
    if (!simui) return 0;
    ctor = (PFN_StrCtor)((BYTE *)simui + SIMUI_STR_CTOR_RVA);
    memset(s, 0, sizeof(*s));
    ctor(s);
    set = (PFN_StrSetChar)gz_vslot(s, 0x10);
    if (!set) return 0;
    set(s, NULL, text);
    return 1;
}

static void gzstr_free(GZSTR *s) {
    HMODULE simui = GetModuleHandleA("SIMUI.DLL");
    if (simui) ((PFN_StrDtor)((BYTE *)simui + SIMUI_STR_DTOR_RVA))(s);
}

static void *factory(void) {
    HMODULE simui = GetModuleHandleA("SIMUI.DLL");
    return simui ? ((PFN_Factory)((BYTE *)simui + SIMUI_WIDGET_FACTORY_RVA))() : NULL;
}

/* place a created widget (factory interface) into parent at (x,y) with width w; releases it */
static int place_widget(void *parent, void *widget, int x, int y, int w) {
    PFN_GetWin getwin = (PFN_GetWin)gz_vslot(widget, 0x0c);
    void *win;
    int ok = 0;
    if (getwin) {
        PFN_SetInt setw;
        PFN_SetXY setxy;
        PFN_AddChild add;
        win = getwin(widget, NULL);
        setw = win ? (PFN_SetInt)gz_vslot(win, 0xb8) : NULL;
        if (setw && w > 0) setw(win, NULL, w);
        setxy = win ? (PFN_SetXY)gz_vslot(win, 0xcc) : NULL;
        if (setxy) setxy(win, NULL, x, y);
        add = (PFN_AddChild)gz_vslot(parent, 0x34);
        if (add && win) ok = add(parent, NULL, win);
        if (!ok && win) {
            PFN_Rel destroy = (PFN_Rel)gz_vslot(win, 0x28);
            if (destroy) destroy(win, NULL);
        }
    }
    { PFN_Rel rel = (PFN_Rel)gz_vslot(widget, 0x08); if (rel) rel(widget, NULL); }
    return ok;
}

static int add_slider(void *parent, int x, int y, int w) {
    void *fac = factory(), *sl;
    PFN_CreateSlider create = fac ? (PFN_CreateSlider)gz_vslot(fac, 0x50) : NULL;
    if (!create) return 0;
    sl = create(fac, NULL, BIG_SLIDER_ID, 1, BIG_MIN, BIG_MAX, g_big_n);
    if (!sl || IsBadReadPtr(sl, 4)) return 0;
    return place_widget(parent, sl, x, y, w);
}

static void label_text(void *labelwin, const char *text) {
    GZSTR s;
    PFN_SetPtr setcap = (PFN_SetPtr)gz_vslot(labelwin, 0x10c);
    if (!setcap || !gzstr_init(&s, text)) return;
    setcap(labelwin, NULL, &s);
    gzstr_free(&s);
}

/* ============================================ the dialog augmentation */

static int   g_ui_on;
static DWORD g_next_poll;
/* Test only (sizeopt 2026-12-06): SC3BIGCITY_TEST_TICKADD=0x80000000 adds that to every tick the New City UI code
   reads, which is what a PC up 24.9 to 49.7 days returns from GetTickCount. Default 0. */
static DWORD g_tick_add;
static int   g_test_noaug;   /* test only: SC3BIGCITY_TEST_NOAUG=1 never adds the radio (proves the 2 s line) */
static DWORD ui_ticks(void) { return GetTickCount() + g_tick_add; }
static int   g_shown_n = -1;
static int   g_aug_fail;

static void *group_iface(void *gwin) {
    PFN_QI qi = (PFN_QI)gz_vslot(gwin, 0x00);
    void *g = NULL;
    if (!qi || !qi(gwin, NULL, IID_OPTGROUP, &g) || !g || IsBadReadPtr(g, 4)) return NULL;
    return g;
}

static int group_selected(void *gwin) {
    void *g = group_iface(gwin);
    int id = 0;
    if (!g) return 0;
    { PFN_GetVal gv = (PFN_GetVal)gz_vslot(g, 0x30); if (gv) id = gv(g, NULL); }
    { PFN_Rel rl = (PFN_Rel)gz_vslot(g, 0x08); if (rl) rl(g, NULL); }
    return id;
}

static void group_select(void *gwin, DWORD id) {
    void *g = group_iface(gwin);
    if (!g) return;
    { PFN_Select sel = (PFN_Select)gz_vslot(g, 0x34); if (sel) sel(g, NULL, id); }
    { PFN_Rel rl = (PFN_Rel)gz_vslot(g, 0x08); if (rl) rl(g, NULL); }
}

/* Layout, from the measured New City dialog (639x365, run 1 log, verify/bigcity_option):
 *   size group 0x2552484E local 100,186,177,276; radios at x 8, rows 18 px from y 18
 *   checkboxes 0x25524854 (17,294) 0x25524855 (17,311); bottom bar 0x2552483C (4,330,635,364),
 *   OK 0x2552483D (589,331); column dividers 0x2552483A/B (y 39..326); right column x >= 232.
 * The left column has no free row, so the dialog grows by GROW px: the slider takes a new row
 * under the size group, and the two checkboxes + bottom bar + OK move down by GROW. */
#define DLG_W        639
#define DLG_H        365
#define GROW         24
#define RADIO_X      8
#define RADIO_Y      90          /* under "Grande" (0x25524852 at 72) */
#define RADIO_W      100
#define GROUP_W      112         /* 100 + 112 = 212 < the divider at 218 */
#define GROUP_H      108         /* 90 + 18 */
#define SLIDER_X     108
#define SLIDER_Y     298
#define SLIDER_W     100
#define SLIDER_H     20
#define PANEL_PAD    4

typedef int (__fastcall *PFN_SetWH)(void *, void *, int, int);

static int *lrect(void *w) { return (int *)((BYTE *)w + 0x80); }

static void win_move(void *w, int x, int y) {
    PFN_SetXY f = (PFN_SetXY)gz_vslot(w, 0xcc);
    if (f) f(w, NULL, x, y);
}

static void win_size(void *w, int cx, int cy) {
    PFN_SetWH f = (PFN_SetWH)gz_vslot(w, 0xc0);
    if (f) f(w, NULL, cx, cy);
}

/* move a dialog child to an absolute local y (idempotent: the dialog is reused across openings) */
static void child_to_y(void *dlg, DWORD id, int y) {
    void *w = find_id(dlg, id);
    if (w) win_move(w, lrect(w)[0], y);
}

static void child_height(void *dlg, DWORD id, int h) {
    void *w = find_id(dlg, id);
    if (w) win_size(w, lrect(w)[2] - lrect(w)[0], h);
}

static void radio_caption(void *gwin, int n) {
    void *r = find_id(gwin, BIG_RADIO_ID);
    char txt[48];
    if (!r) return;
    _snprintf(txt, sizeof(txt) - 1, "%s %d", big_cap(), n); txt[sizeof(txt) - 1] = 0;
    label_text(r, txt);
}

static void relayout(void *dlg, void *gwin) {
    int *d = lrect(dlg);
    void *r = find_id(gwin, BIG_RADIO_ID);
    if (r) { win_move(r, RADIO_X, RADIO_Y); win_size(r, RADIO_W, 18); }
    win_size(gwin, GROUP_W, GROUP_H);
    child_to_y(dlg, 0x25524854, 294 + GROW);
    child_to_y(dlg, 0x25524855, 311 + GROW);
    child_to_y(dlg, 0x2552483C, 330 + GROW);
    child_to_y(dlg, 0x2552483D, 331 + GROW);
    child_height(dlg, 0x2552483A, 326 - 39 + GROW);
    child_height(dlg, 0x2552483B, 326 - 39 + GROW);
    if (d[3] - d[1] < DLG_H + GROW) {          /* grow once, keep it centred */
        win_size(dlg, DLG_W, DLG_H + GROW);
        win_move(dlg, d[0], d[1] - GROW / 2);
    }
    logf("### UI: dialog surface +0x58 = 0x%08lX", *(DWORD *)((BYTE *)dlg + 0x58));
}

/* An inset frame behind the slider. The New City dialog builds its own frames (the column
 * dividers 0x2552483A/B, the bottom bar 0x2552483C) through its +0xa4 subobject's vt+0x54 =
 * SIMUI FUN_1002d3c4(id, mode, sides, rect*): GZCOM frame window (CLSID 0xc2afa76e), the inset
 * box image 0x62e56a2c (the same one the Preferences audio sliders sit in), SetRect, AddChild.
 * We call that method on the live dialog, with the dividers' own (0, 0xf).
 * (A first attempt mirrored the Preferences recipe FUN_10058c80; in this context its GZCOM
 * create handed back a different object and the first call faulted - caught, see run7/run8.) */
#define BIG_PANEL_ID      0x2552485d
#define NEWCITY_DLG_VT    0xaa8e8          /* SIMUI primary vtable of the New City dialog */
typedef int (__fastcall *PFN_AddFrame)(void *, void *, DWORD, int, int, int *);

static int add_panel_raw(void *dlg, int x, int y, int w, int h) {
    HMODULE simui = GetModuleHandleA("SIMUI.DLL");
    BYTE *sub;
    PFN_AddFrame addframe;
    int r[4], ok;
    DWORD vt = *(DWORD *)dlg - (DWORD)simui;
    if (vt != NEWCITY_DLG_VT) { logf("### PANEL: dialog vtable SIMUI+0x%lX, expected 0x%X - no frame", vt, NEWCITY_DLG_VT); return 0; }
    sub = (BYTE *)dlg + 0xa4;
    addframe = (PFN_AddFrame)gz_vslot(sub, 0x54);
    if ((DWORD)addframe != (DWORD)simui + 0x2d3c4) { logf("### PANEL: +0xa4 vt+0x54 is not FUN_1002d3c4 - no frame"); return 0; }
    r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
    ok = addframe(sub, NULL, BIG_PANEL_ID, 0, 0xf, r);
    logf("### PANEL: frame %d,%d,%d,%d -> %d", r[0], r[1], r[2], r[3], ok);
    return ok;
}

static int add_panel(void *parent, int x, int y, int w, int h) {
    __try {
        return add_panel_raw(parent, x, y, w, h);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        logf("### PANEL: FAULT 0x%08lX while building the frame - skipped", GetExceptionCode());
        return 0;
    }
}

static int augment(void *gwin) {
    void *dlg = *(void **)((BYTE *)gwin + 0x3c);
    void *g = group_iface(gwin);
    GZSTR cap;
    int ok = 0;

    if (!g || !dlg || IsBadReadPtr(dlg, 0xd8)) { logf("### UI: no option group interface"); return 0; }
    log_children("dialog", dlg);
    log_children("group", gwin);

    if (gzstr_init(&cap, big_cap())) {
        PFN_AddOption addopt = (PFN_AddOption)gz_vslot(g, 0x38);
        if (addopt) ok = addopt(g, NULL, BIG_RADIO_ID, &cap, 0, 0, 0);
        gzstr_free(&cap);
    }
    { PFN_Rel rl = (PFN_Rel)gz_vslot(g, 0x08); if (rl) rl(g, NULL); }
    logf("### UI: add radio 0x%08X \"%s\" -> %s", BIG_RADIO_ID, big_cap(), ok ? "OK" : "FAILED");
    if (!ok) return 0;

    if (!find_id(dlg, BIG_SLIDER_ID)) {
        int p1 = find_id(dlg, BIG_PANEL_ID) ? 1 :      /* frame first: children paint in order */
                 add_panel(dlg, SLIDER_X - PANEL_PAD, SLIDER_Y - PANEL_PAD,
                           SLIDER_W + 2 * PANEL_PAD, SLIDER_H + 2 * PANEL_PAD);
        int s1 = add_slider(dlg, SLIDER_X, SLIDER_Y, SLIDER_W);
        logf("### UI: slider frame -> %s", p1 ? "OK" : "FAILED");
        logf("### UI: slider at (%d,%d) w %d -> %s", SLIDER_X, SLIDER_Y, SLIDER_W, s1 ? "OK" : "FAILED");
    }
    relayout(dlg, gwin);
    radio_caption(gwin, g_big_n);
    log_children("dialog+", dlg);
    log_children("group+", gwin);
    if (g_last_big) group_select(gwin, BIG_RADIO_ID);
    g_shown_n = g_big_n;
    return 1;
}

static int read_slider(void *dlg, int *out) {
    PFN_GetChildAs get = (PFN_GetChildAs)gz_vslot(dlg, 0x80);
    void *s = NULL;
    if (!get || !get(dlg, NULL, BIG_SLIDER_ID, IID_SLIDER, &s) || !s || IsBadReadPtr(s, 4)) return 0;
    { PFN_GetVal gv = (PFN_GetVal)gz_vslot(s, 0x10); if (gv) *out = gv(s, NULL); }
    { PFN_Rel rl = (PFN_Rel)gz_vslot(s, 0x08); if (rl) rl(s, NULL); }
    return 1;
}

/* GZWIND window vt+0xf4 = SetFlags(flag, on) (GZWIND FUN_1001dfa7); flag 1 = visible.
   Called only on a change, so the window is not re-flagged 10 times a second. */
typedef int (__fastcall *PFN_SetFlag)(void *, void *, DWORD, int);

static void show_child(void *dlg, DWORD id, int show) {
    void *w = find_id(dlg, id);
    PFN_SetFlag f;
    if (!w || win_visible(w) == (show != 0)) return;
    f = (PFN_SetFlag)gz_vslot(w, 0xf4);
    if (f) f(w, NULL, 1, show ? 1 : 0);
    {   /* hiding does not repaint by itself (measured: the slider stayed drawn until the mouse
           moved), so invalidate the dialog, vt+0x154, as the resize mod does after a move */
        PFN_Void inval = (PFN_Void)gz_vslot(dlg, 0x154);
        if (inval) inval(dlg, NULL);
    }
}

/* The per-tick work once the size group and its dialog are known. Returns 1 when our radio is in the
   group after the call (added now or already there). Shared by the heartbeat root walk and, with
   SIZEOPT, the dialog's own message hook. */
static int ui_work(void *gwin, void *dlg) {
    int v = 0, n;
    {
        void *r = find_id(gwin, BIG_RADIO_ID);
        if (!r) {                       /* first opening, or the game rebuilt the dialog */
            if (g_test_noaug) return 0;
            if (g_aug_fail < 3 && !augment(gwin)) g_aug_fail++;
            return find_id(gwin, BIG_RADIO_ID) != NULL;
        }
        if (lrect(r)[1] != RADIO_Y) {   /* the game re-laid the dialog out on reopening */
            logf("### UI: layout reset by the game (radio y %d), re-applying", lrect(r)[1]);
            relayout(dlg, gwin);
        }
    }
    {   /* the slider and its frame only show while "Enorme" is the chosen size (owner) */
        int show = group_selected(gwin) == BIG_RADIO_ID;
        show_child(dlg, BIG_PANEL_ID, show);
        show_child(dlg, BIG_SLIDER_ID, show);
    }
    if (!read_slider(dlg, &v)) return 1;
    n = snap_size(v);
    if (n != g_shown_n) {
        char txt[32];
        int first = (g_shown_n < 0);
        g_shown_n = n;
        g_big_n = n;
        _snprintf(txt, sizeof(txt) - 1, "%d x %d", n, n); txt[sizeof(txt) - 1] = 0;
        radio_caption(gwin, n);
        if (!first && group_selected(gwin) != BIG_RADIO_ID) group_select(gwin, BIG_RADIO_ID);
        logf("### UI: slider %d -> %s", v, txt);
    }
    return 1;
}

/* The shipped poll (SC3BIGCITY_SIZEOPT=0): root walk, silent on every early return. */
static void ui_tick(void) {
    void *root, *gwin, *dlg;
    DWORD now = ui_ticks();
    if ((int)(now - g_next_poll) < 0) return;
    g_next_poll = now + 100;

    root = gz_root();
    gwin = find_id(root, SIZE_GROUP_ID);
    if (!gwin || !win_visible(gwin)) return;
    dlg = *(void **)((BYTE *)gwin + 0x3c);
    if (!dlg || IsBadReadPtr(dlg, 0xd8)) return;
    ui_work(gwin, dlg);
}

/* ============================================================ SIZEOPT (2026-12-06)
 * Player report (Simtropolis, Steam, English, sc3mods-2026-12-06): "the new city sizes still do not appear".
 * His sc3bigcity.log had `UI: first heartbeat tick` and nothing after it, so the shipped poll above returned
 * early on every tick without a word: root NULL, the group not found by the root walk, found but not
 * visible, a bad dialog pointer, or the heartbeat (GZGraphicD+0x18c58, which sc3resize detours too, from
 * another thread) no longer reaching us.
 *
 * 0. UPTIME, the cause that fits the log: the shipped poll's `(int)(now - g_next_poll) < 0` with g_next_poll = 0
 *    at start returns on EVERY call once GetTickCount() >= 2^31 (PC up 24.9 to 49.7 days), before it ever sets
 *    g_next_poll. First tick logged, then nothing, on that PC only. Same bug as sc3simrun LGTICK (mpmods
 *    2026-12-03). Fixed here by sz_due(); SC3BIGCITY_TEST_TICKADD=0x80000000 reproduces it on any PC.
 * 1. Dialog hook. The New City / City Properties dialog's message handler cIGZWinProc::DoWinMsg is SIMUI
 *    0x1005bb2e, slot 0xc of the proc vtable 0x100aa878 [CONFIRMED @ SIMUI .rdata 0x100aa884 = 0x1005bb2e].
 *    We swap that vtable slot (one aligned DWORD). sc3resize's stylepick detours the same function's
 *    prologue, so the slot chains in front of it without touching its bytes, whatever the install order.
 *    Message 0xa2bf8ace builds the controls (FUN_1005e570 -> sc3_ui_populate_newgame_window 0x1005bbd5,
 *    which creates the size group 0x2552484e through the resource provider vt+0x48 only when dialog+0xf2
 *    != 0 and dialog+0xf3 == 0) [CONFIRMED @ SIMUI 0x1005bbd5]. The OK path finds that group with the
 *    dialog's own vt+0x78(id) [CONFIRMED @ SIMUI 0x1005eb40]; we do the same, a walk of the dialog as
 *    fallback. Paint (0xa2bf8acf) and child notifications (msg 3, handled BEFORE the game's handler so the
 *    dialog is alive) run the same work as the poll, at most every 100 ms. So the option no longer needs
 *    the root walk nor the heartbeat.
 * 2. The root walk stays as a second source. It now prefers a VISIBLE match (the shipped walk stops at the
 *    first match, visible or not), reads only the fields it uses (+0x10 id, +0x34 child list, +0xa0 flags)
 *    instead of IsBadReadPtr(win, 0xd8), and says once per reason why it gave up while the dialog is open.
 * 3. A heartbeat count 10 s after the first tick, and on every dialog build: the count, the age of the last
 *    tick and whether GZGraphicD+0x18c58 still leads to our stub. One line when the dialog was opened but the
 *    option was not added within 2 s.
 * SC3BIGCITY_SIZEOPT=0: none of this, the shipped poll above. */

static DWORD g_sz_orig;                 /* SIMUI+0x5bb2e, the slot's original value */
static BYTE *g_hb_site, *g_hb_stub;     /* install_heartbeat: GZGraphicD+0x18c58 and our stub */
static volatile LONG g_hb_count;
static volatile DWORD g_hb_first, g_hb_last;
static DWORD g_sz_next;                 /* hook-path rate limit */
static DWORD g_sz_hook_ok;              /* last tick the hook path found the group */
static int   g_sz_in;                   /* re-entrancy: work runs on the game thread, from two sources */
static unsigned g_sz_said;              /* reasons already logged (bit per reason) */
static void *volatile g_sz_open_dlg;    /* the last New City dialog the hook saw built */
static volatile DWORD g_sz_open_t;      /* its build time, 0 = none */
static volatile int g_sz_open_added, g_sz_open_warned;
static char  g_sz_last[200];            /* the last reason the root walk gave up, for the 2 s line */

#define SZ_MSG_BUILD 0xa2bf8ace
#define SZ_MSG_PAINT 0xa2bf8acf
#define SZ_OK_ID     0x2552483d
#define SZ_PROC_SLOT 0xaa884            /* proc vtable 0x100aa878 + 0xc */
#define SZ_DOWINMSG  0x5bb2e

enum { SZR_ROOT = 1, SZR_NOTFOUND = 2, SZR_HIDDEN = 4, SZR_DLGBAD = 8, SZR_MULTI = 16, SZR_FAULT = 32,
       SZR_VT = 64, SZR_WIN = 128, SZR_NOGROUP = 256, SZR_HOOKHIDDEN = 512, SZR_WALKFIX = 1024, SZR_VIA = 2048 };

typedef DWORD (__fastcall *PFN_DoWinMsg)(void *, void *, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef void *(__fastcall *PFN_ChildById)(void *, void *, DWORD);

/* UPTIME: "is a 100 ms poll due". The shipped test `(int)(now - next) < 0` with next = 0 at start is true for
   every now >= 2^31, i.e. on any PC that has been up 24.9 to 49.7 days (GetTickCount counts from boot, and Fast
   Startup shutdowns do not reset it): the first poll returned before setting next, and so did every later one.
   Here a zero deadline always counts as due, and a deadline is never stored as 0. */
static int sz_due(DWORD *next, DWORD now, DWORD period) {
    if (*next && (int)(now - *next) < 0) return 0;
    *next = (now + period) | 1;
    return 1;
}

static int sz_rd(const void *p, unsigned off, unsigned n) {
    return p && !IsBadReadPtr((const BYTE *)p + off, n);
}
static int sz_visible(void *w) {
    return sz_rd(w, 0xa0, 4) && (*(DWORD *)((BYTE *)w + 0xa0) & 1);
}
static int sz_dlg_open(void) {
    void *d = g_sz_open_dlg;
    return g_sz_open_t && d && sz_visible(d);
}

static void sz_say(unsigned bit, const char *fmt, ...) {
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    buf[sizeof(buf) - 1] = 0;
    va_end(ap);
    lstrcpynA(g_sz_last, buf, sizeof(g_sz_last));
    if (g_sz_said & bit) return;
    g_sz_said |= bit;
    logf("### UI: %s", buf);
}

/* Where GZGraphicD+0x18c58 leads: our stub, through any number of jumps and fnlog-style stubs
   (60 9C 8B C4 50 68 <idx> E8 <rel> 9D 61 E9 <rel>, the layout sc3resize uses too). */
static const char *sz_chain(char *out, int n) {
    BYTE *p = g_hb_site;
    int hops;
    for (hops = 0; hops < 8 && p && sz_rd(p, 0, 22); hops++) {
        if (p == g_hb_stub) { _snprintf(out, n - 1, "reaches our stub after %d jump(s)", hops); out[n - 1] = 0; return out; }
        if (p[0] == 0xE9) { p = p + 5 + *(LONG *)(p + 1); continue; }
        if (p[0] == 0x60 && p[1] == 0x9C && p[15] == 0x9D && p[16] == 0x61 && p[17] == 0xE9) {
            p = p + 22 + *(LONG *)(p + 18);
            continue;
        }
        break;
    }
    if (p && sz_rd(p, 0, 5))
        _snprintf(out, n - 1, "LOST: stops at 0x%08lX (%02X %02X %02X %02X %02X) after %d jump(s)",
                  (DWORD)p, p[0], p[1], p[2], p[3], p[4], hops);
    else
        _snprintf(out, n - 1, "LOST: unreadable at 0x%08lX after %d jump(s)", (DWORD)p, hops);
    out[n - 1] = 0;
    return out;
}

static void sz_hb_count(void) {
    DWORD now = ui_ticks();
    if (!g_hb_first) g_hb_first = now ? now : 1;
    g_hb_last = now;
    InterlockedIncrement(&g_hb_count);
}

/* the root walk, with what it saw */
typedef struct { int walked, deepest, depthcut, childcut, badwin, badlist, matches, visible; void *first, *firstvis; } SZWALK;

static void sz_walk(void *win, DWORD id, int depth, SZWALK *st) {
    DWORD sentinel, node;
    int guard = 0;
    if (!win) return;
    if (depth > 12) { st->depthcut++; return; }
    if (!sz_rd(win, 0x10, 4) || !sz_rd(win, 0x34, 4)) { st->badwin++; return; }
    st->walked++;
    if (depth > st->deepest) st->deepest = depth;
    if (*(DWORD *)((BYTE *)win + 0x10) == id) {
        st->matches++;
        if (!st->first) st->first = win;
        if (sz_visible(win)) { st->visible++; if (!st->firstvis) st->firstvis = win; }
        return;                         /* as the shipped walk: no descent into a match */
    }
    sentinel = *(DWORD *)((BYTE *)win + 0x34);
    if (!sentinel) return;
    if (!sz_rd((void *)sentinel, 0, 4)) { st->badlist++; return; }
    for (node = *(DWORD *)sentinel; node && node != sentinel; node = *(DWORD *)node) {
        if (++guard > 400) { st->childcut++; break; }
        if (!sz_rd((void *)node, 0, 0xc)) { st->badlist++; break; }
        sz_walk(*(void **)(node + 8), id, depth + 1, st);
        if (st->firstvis) return;
    }
}

/* the group as the game finds it: the dialog's vt+0x78(id), else a walk of the dialog */
static void *sz_group_of(void *dlg) {
    PFN_ChildById f = (PFN_ChildById)gz_vslot(dlg, 0x78);
    void *g = NULL, *v78 = NULL;
    SZWALK st;
    if (f) {
        __try { v78 = f(dlg, NULL, SIZE_GROUP_ID); } __except (EXCEPTION_EXECUTE_HANDLER) { v78 = NULL; }
        if (v78 && sz_rd(v78, 0x10, 4) && *(DWORD *)((BYTE *)v78 + 0x10) == SIZE_GROUP_ID) return v78;
    }
    memset(&st, 0, sizeof(st));
    sz_walk(dlg, SIZE_GROUP_ID, 0, &st);
    g = st.firstvis ? st.firstvis : st.first;
    if (g) sz_say(SZR_VIA, "size group found by walking the dialog (vt+0x78 gave 0x%08lX)", (DWORD)v78);
    return g;
}

static void sz_check_late(DWORD now) {
    char ch[120];
    if (!g_sz_open_t || g_sz_open_added || g_sz_open_warned || now - g_sz_open_t < 2000 || !sz_dlg_open()) return;
    g_sz_open_warned = 1;
    logf("### UI: New City dialog open %lu ms (dialog hook) and the option is NOT added. Last UI note: %s. "
         "Heartbeats %ld, last %lu ms ago, chain %s", now - g_sz_open_t, g_sz_last[0] ? g_sz_last : "(none logged)",
         g_hb_count, g_hb_last ? now - g_hb_last : 0, sz_chain(ch, sizeof(ch)));
}

static void sz_work(void *gwin, void *dlg, const char *src) {
    static const char *said_src;
    int ok;
    if (find_id(gwin, BIG_RADIO_ID) == NULL && said_src != src) {
        said_src = src;
        logf("### UI: size group 0x%08lX found through the %s (dialog 0x%08lX)", (DWORD)SIZE_GROUP_ID, src, (DWORD)dlg);
    }
    ok = ui_work(gwin, dlg);
    if (ok && g_sz_open_t && !g_sz_open_added) {
        g_sz_open_added = 1;
        logf("### UI: option shown %lu ms after the dialog was built (%s)", ui_ticks() - g_sz_open_t, src);
    }
}

/* heartbeat path (game thread) */
static void sz_tick_root(void) {
    void *root, *gwin, *dlg;
    DWORD now = ui_ticks();
    int open, hook_live;
    static int fails;
    SZWALK st;
    sz_check_late(now);
    if (!sz_due(&g_next_poll, now, 100)) return;
    open = sz_dlg_open();
    hook_live = g_sz_hook_ok && now - g_sz_hook_ok < 300;
    if (hook_live && (g_sz_said & SZR_WALKFIX)) return;   /* the hook drives it, the walk already diagnosed */

    root = gz_root();
    if (!root) {
        sz_say(SZR_ROOT, "root walk: root window NULL (window manager 0x%08lX)", (DWORD)gz_winmgr());
        return;
    }
    memset(&st, 0, sizeof(st));
    sz_walk(root, SIZE_GROUP_ID, 0, &st);
    gwin = st.firstvis;
    if (!gwin) {
        /* not finding it is the normal state with no New City dialog up, and for a moment after Escape (the closed
           dialog keeps its visible bit). So a reason is logged only after 5 failed walks in a row (500 ms) while the
           hook keeps seeing the dialog, or while the option is still missing from an open dialog. */
        if (!(hook_live || (open && !g_sz_open_added))) { fails = 0; return; }
        if (++fails < 5) return;
        if (st.matches)
            sz_say(SZR_HIDDEN, "root walk: size group found %d time(s), none visible (first 0x%08lX, flags +0xa0 = 0x%08lX)",
                   st.matches, (DWORD)st.first, sz_rd(st.first, 0xa0, 4) ? *(DWORD *)((BYTE *)st.first + 0xa0) : 0xFFFFFFFF);
        else
            sz_say(SZR_NOTFOUND, "root walk: size group not in the tree (%d windows walked, deepest %d, %d past depth 12, "
                   "%d past 400 children, %d unreadable windows, %d unreadable lists; root 0x%08lX)",
                   st.walked, st.deepest, st.depthcut, st.childcut, st.badwin, st.badlist, (DWORD)root);
        return;
    }
    fails = 0;
    if (st.matches > 1)
        sz_say(SZR_MULTI, "root walk: %d windows with id 0x%08lX, %d visible: the shipped walk took the first (0x%08lX, %s)",
               st.matches, (DWORD)SIZE_GROUP_ID, st.visible, (DWORD)st.first, st.first == gwin ? "visible" : "HIDDEN");
    dlg = *(void **)((BYTE *)gwin + 0x3c);
    if (!sz_rd(dlg, 0, 0x90)) {
        sz_say(SZR_DLGBAD, "root walk: size group 0x%08lX has a bad parent pointer +0x3c = 0x%08lX", (DWORD)gwin, (DWORD)dlg);
        return;
    }
    if (hook_live) {                    /* diagnosis only: say once that the walk agrees */
        sz_say(SZR_WALKFIX, "root walk also finds the size group (%d windows walked, deepest %d), parent 0x%08lX%s",
               st.walked, st.deepest, (DWORD)dlg, dlg == g_sz_open_dlg ? " = the hook's dialog" : " - NOT the hook's dialog");
        return;
    }
    if (g_sz_in) return;
    g_sz_in = 1;
    sz_work(gwin, dlg, "root walk");
    g_sz_in = 0;
}

/* dialog hook path (game thread). self = dialog + 0xe4 (the proc sub-object). */
static void sz_on_msg(void *self, void *win, DWORD msg, int before) {
    HMODULE simui = GetModuleHandleA("SIMUI.DLL");
    BYTE *dlg = (BYTE *)self - 0xe4;
    DWORD now = ui_ticks(), vt;
    void *gwin;
    if (!simui || !sz_rd(dlg, 0, 0xf4)) return;
    vt = *(DWORD *)dlg - (DWORD)simui;
    if (vt != NEWCITY_DLG_VT) {
        sz_say(SZR_VT, "dialog hook: proc 0x%08lX belongs to vtable SIMUI+0x%lX, not the New City dialog 0x%X - skipped",
               (DWORD)self, vt, NEWCITY_DLG_VT);
        return;
    }
    if (win && (BYTE *)win != dlg)
        sz_say(SZR_WIN, "dialog hook: message window 0x%08lX is not the dialog 0x%08lX (proc - 0xe4); using the window",
               (DWORD)win, (DWORD)dlg);
    if (!win) win = dlg;
    if (msg == SZ_MSG_BUILD && !before) {
        char ch[120];
        void *g = sz_group_of(win);
        int newcity = g != NULL;        /* the group is what matters (+0xf2/+0xf3 are both 1 at New City) */
        logf("### UI: dialog built (hook): 0x%08lX (+0xf2 %u +0xf3 %u), %s; heartbeats %ld, last %lu ms ago, chain %s",
             (DWORD)win, dlg[0xf2], dlg[0xf3], newcity ? "size group present = New City" : "no size group (City Properties)",
             g_hb_count, g_hb_last ? now - g_hb_last : 0, sz_chain(ch, sizeof(ch)));
        if (newcity) {
            g_sz_open_dlg = win;
            g_sz_open_added = 0;
            g_sz_open_warned = 0;
            g_sz_last[0] = 0;
            g_sz_open_t = now ? now : 1;
        }
        g_sz_next = 0;                  /* work at the first paint */
        return;
    }
    sz_check_late(now);
    if (!sz_due(&g_sz_next, now, 100)) return;
    if (!sz_visible(win)) return;       /* closed or not shown yet */
    gwin = sz_group_of(win);
    if (!gwin) {
        if (g_sz_open_t && g_sz_open_dlg == win)
            sz_say(SZR_NOGROUP, "dialog hook: New City dialog 0x%08lX has no size group 0x%08lX (vt+0x78 and walk)",
                   (DWORD)win, (DWORD)SIZE_GROUP_ID);
        return;
    }
    if (!sz_visible(gwin)) {
        sz_say(SZR_HOOKHIDDEN, "dialog hook: size group 0x%08lX not visible (flags +0xa0 = 0x%08lX)", (DWORD)gwin,
               sz_rd(gwin, 0xa0, 4) ? *(DWORD *)((BYTE *)gwin + 0xa0) : 0xFFFFFFFF);
        return;
    }
    g_sz_hook_ok = now ? now : 1;
    sz_work(gwin, win, "dialog hook");
}

static DWORD __fastcall sz_msg(void *self, void *edx, DWORD win, DWORD msg, DWORD p3, DWORD p4, DWORD p5) {
    DWORD r;
    /* child notifications (radio, slider): before the game's handler, while the dialog is certainly alive;
       not the OK command (the OK path reads the slider itself, big_resolve) */
    int pre = (msg == 3 && p4 != SZ_OK_ID), post = (msg == SZ_MSG_BUILD || msg == SZ_MSG_PAINT);
    if (pre && g_ui_on && !g_sz_in) {
        g_sz_in = 1;
        __try { sz_on_msg(self, (void *)win, msg, 1); }
        __except (EXCEPTION_EXECUTE_HANDLER) { sz_say(SZR_FAULT, "dialog hook: fault 0x%08lX in our part, skipped", GetExceptionCode()); }
        g_sz_in = 0;
    }
    r = ((PFN_DoWinMsg)g_sz_orig)(self, edx, win, msg, p3, p4, p5);
    if (post && g_ui_on && !g_sz_in) {
        g_sz_in = 1;
        __try { sz_on_msg(self, (void *)win, msg, 0); }
        __except (EXCEPTION_EXECUTE_HANDLER) { sz_say(SZR_FAULT, "dialog hook: fault 0x%08lX in our part, skipped", GetExceptionCode()); }
        g_sz_in = 0;
    }
    return r;
}

static void sz_install(HMODULE simui) {
    DWORD *slot = (DWORD *)((BYTE *)simui + SZ_PROC_SLOT), want = (DWORD)simui + SZ_DOWINMSG, old;
    int i;
    for (i = 0; i < 500 && *slot != want; i++) Sleep(10);      /* relocations not applied yet */
    if (*slot != want) {
        logf("### UI: dialog hook NOT installed: SIMUI+0x%X = 0x%08lX, expected 0x%08lX - root walk only",
             SZ_PROC_SLOT, *slot, want);
        return;
    }
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) {
        logf("### UI: dialog hook NOT installed: VirtualProtect %lu - root walk only", GetLastError());
        return;
    }
    g_sz_orig = want;
    InterlockedExchange((LONG *)slot, (LONG)(DWORD)sz_msg);
    /* protection left writable on purpose, as the other patches here (mods patch shared pages from their threads) */
    logf("### UI: dialog hook on: SIMUI proc vtable slot +0x%X -> the New City option is added from the dialog itself "
         "(SC3BIGCITY_SIZEOPT=0 = root walk only, silent)", SZ_PROC_SLOT);
}

/* the watcher thread stays as a monitor: heartbeat count, the 2 s line when no message or heartbeat comes */
static void sz_monitor(DWORD ready) {
    int counted = 0, none = 0;
    for (;;) {
        DWORD now, first;
        char ch[120];
        Sleep(250);
        now = ui_ticks();
        first = g_hb_first;
        if (!counted && first && now - first >= 10000) {
            DWORD last = g_hb_last;
            counted = 1;
            logf("### UI: %ld heartbeats in the first 10 s after the first tick, last %ld ms ago, chain %s",
                 g_hb_count, (long)(now - last), sz_chain(ch, sizeof(ch)));
        }
        if (!none && !first && now - ready >= 30000) {
            none = 1;
            logf("### UI: no heartbeat in 30 s after READY, chain %s", sz_chain(ch, sizeof(ch)));
        }
        sz_check_late(now);
    }
}

/* ============================== detour installer (from sc3slider.c, heartbeat only) */

static int modrm_len(const BYTE *p) {
    BYTE m = p[0];
    int mod = m >> 6, rm = m & 7, n = 1;
    if (mod == 3) return n;
    if (rm == 4) {
        BYTE sib = p[1];
        n++;
        if (mod == 0 && (sib & 7) == 5) n += 4;
    } else if (mod == 0 && rm == 5) {
        n += 4;
    }
    if (mod == 1) n += 1;
    else if (mod == 2) n += 4;
    return n;
}

static int insn_len(const BYTE *p, int *is_rel32) {
    BYTE op = p[0];
    *is_rel32 = 0;
    if (op == 0x66 || op == 0xF2 || op == 0xF3) {
        int r, l = insn_len(p + 1, &r);
        *is_rel32 = 0;
        return l ? l + 1 : 0;
    }
    if (op >= 0x50 && op <= 0x5F) return 1;
    if (op == 0x90 || op == 0xC3 || op == 0xC9) return 1;
    if (op == 0x6A) return 2;
    if (op == 0x68) return 5;
    if (op >= 0xB8 && op <= 0xBF) return 5;
    if (op >= 0xA0 && op <= 0xA3) return 5;
    if (op == 0xE8 || op == 0xE9) { *is_rel32 = 1; return 5; }
    if (op == 0xEB) return 2;
    if (op == 0xC2) return 3;
    if (op == 0x83 || op == 0x80) return 1 + modrm_len(p + 1) + 1;
    if (op == 0x81) return 1 + modrm_len(p + 1) + 4;
    if (op == 0xC6) return 1 + modrm_len(p + 1) + 1;
    if (op == 0xC7) return 1 + modrm_len(p + 1) + 4;
    switch (op) {
    case 0x00: case 0x01: case 0x02: case 0x03:
    case 0x08: case 0x09: case 0x0A: case 0x0B:
    case 0x20: case 0x21: case 0x22: case 0x23:
    case 0x28: case 0x29: case 0x2A: case 0x2B:
    case 0x30: case 0x31: case 0x32: case 0x33:
    case 0x38: case 0x39: case 0x3A: case 0x3B:
    case 0x84: case 0x85: case 0x88: case 0x89:
    case 0x8A: case 0x8B: case 0x8D: case 0x8F:
    case 0xFF:
        return 1 + modrm_len(p + 1);
    }
    return 0;
}

#define MAX_REL 4
static int steal_len(const BYTE *p, int *relofs, int *nrel) {
    int total = 0;
    *nrel = 0;
    while (total < 5) {
        int r, l = insn_len(p + total, &r);
        if (!l || total + l > 24) return 0;
        if (r && *nrel < MAX_REL) relofs[(*nrel)++] = total;
        total += l;
    }
    return total;
}

static BYTE *g_codepool;
static DWORD g_codeused;

static BYTE *pool_alloc(DWORD n) {
    BYTE *p;
    if (!g_codepool) {
        g_codepool = (BYTE *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE,
                                          PAGE_EXECUTE_READWRITE);
        g_codeused = 0;
        if (!g_codepool) return NULL;
    }
    if (g_codeused + n > 4096) return NULL;
    p = g_codepool + g_codeused;
    g_codeused += (n + 15) & ~15u;
    return p;
}

static void __stdcall heartbeat(int idx, DWORD *f) {
    static int first = 1;
    (void)idx; (void)f;
    if (first) { first = 0; logf("### UI: first heartbeat tick (New City option polled from here)"); }   /* steamfix 2026-12-02 */
    if (g_sizeopt) { sz_hb_count(); if (g_ui_on) sz_tick_root(); return; }   /* SIZEOPT */
    if (g_ui_on) ui_tick();
}

static int install_heartbeat(BYTE *t) {
    int relofs[MAX_REL], nrel = 0, k;
    int len = steal_len(t, relofs, &nrel);
    BYTE *tr, *stub;
    if (!len) return 0;
    tr   = pool_alloc(len + 5);
    stub = pool_alloc(24);
    if (!tr || !stub) return 0;
    memcpy(tr, t, len);
    for (k = 0; k < nrel; k++) {
        int o = relofs[k];
        DWORD abs_target = (DWORD)(t + o + 5) + *(DWORD *)(t + o + 1);
        *(DWORD *)(tr + o + 1) = abs_target - (DWORD)(tr + o + 5);
    }
    tr[len] = 0xE9;
    *(DWORD *)(tr + len + 1) = (DWORD)(t + len) - (DWORD)(tr + len + 5);

    stub[0] = 0x60; stub[1] = 0x9C; stub[2] = 0x8B; stub[3] = 0xC4; stub[4] = 0x50;
    stub[5] = 0x68; *(DWORD *)(stub + 6) = 0;
    stub[10] = 0xE8; *(DWORD *)(stub + 11) = (DWORD)heartbeat - (DWORD)(stub + 15);
    stub[15] = 0x9D; stub[16] = 0x61;
    stub[17] = 0xE9; *(DWORD *)(stub + 18) = (DWORD)tr - (DWORD)(stub + 22);

    g_hb_site = t; g_hb_stub = stub;    /* SIZEOPT chain check */
    return write_jmp(t, stub, len);
}

/* ---- 0. windowed mode (owner rule: tests and play are windowed). Carved VERBATIM from
 * sc3resize.c (which carved them from sc3probe.c): the windowed flag + the fullscreen re-force
 * nop, and the 16bpp surface-format branch the windowed path needs. If sc3resize.dll is injected
 * too, the second application finds the patterns already changed and logs a mismatch, harmless. */
static void patch_windowed(HMODULE gz) {
    BYTE *p = (BYTE *)gz + 0x6cdac;         /* the windowed flag Init reads */
    BYTE *q = (BYTE *)gz + 0x117d6;         /* the fullscreen re-force store */
    DWORD old;
    if (VirtualProtect(p, 1, PAGE_READWRITE, &old)) {
        BYTE before = *p; *p = 1; (void)0; /* protection left RWX on purpose: several mods patch the same pages from their own threads at module load, and a restore landing mid-write in another mod faulted the game (sc3bigcity+0x5B89 memcpy, 2026-10-09) */ /* VirtualProtect(p, 1, old, &old); */
        logf("--- WINDOWED: GZGraphicD+0x6cdac = %u -> 1", before);
    } else logf("--- WINDOWED: VirtualProtect failed at +0x6cdac (%lu)", GetLastError());
    if (q[0] == 0xC6 && q[1] == 0x43 && q[2] == 0x48 && q[3] == 0x01) {
        DWORD o2;
        if (VirtualProtect(q, 4, PAGE_EXECUTE_READWRITE, &o2)) {
            q[0] = q[1] = q[2] = q[3] = 0x90; (void)0; /* VirtualProtect(q, 4, o2, &o2); */
            FlushInstructionCache(GetCurrentProcess(), q, 4);
            logf("--- WINDOWED: GZGraphicD+0x117D6 'mov [ebx+0x48],1' -> nop x4");
        }
    } else if (q[0] == 0x90 && q[1] == 0x90 && q[2] == 0x90 && q[3] == 0x90) {
        /* blitzfix 2026-12-05: sc3resize (loaded first) already wrote these nops from its EARLY loader notification.
           Finding them is not a mismatch. */
        logf("--- WINDOWED: GZGraphicD+0x117D6 already nop x4 (sc3resize or an earlier pass) - OK");
    } else {
        logf("--- WINDOWED: 0x117D6 pattern mismatch (%02X %02X %02X %02X)", q[0], q[1], q[2], q[3]);
    }
}

static void patch_surfacefmt(HMODULE gz) {
    BYTE *site = (BYTE *)gz + 0x19349;
    static const BYTE orig[10] = { 0xF6,0xDB, 0x1B,0xDB, 0x81,0xE3,0xC0,0x0F,0x00,0x00 };
    BYTE *cave;
    DWORD old;
    int n = 0, jne_fixup, block_start;
    if (memcmp(site, orig, sizeof(orig)) != 0) {
        /* blitzfix 2026-12-05: sc3resize (loaded first) already wrote this from its EARLY loader notification:
           E9 rel32 + 5 nops into a cave that starts with push eax / cmp [esi+0x10],7 (same cave code). Not a mismatch. */
        BYTE *tgt = site + 5 + *(LONG *)(site + 1);
        if (site[0] == 0xE9 && site[5] == 0x90 && site[6] == 0x90 && site[7] == 0x90 && site[8] == 0x90 &&
            site[9] == 0x90 && !IsBadReadPtr(tgt, 8) && tgt[0] == 0x50 && tgt[1] == 0x83 && tgt[2] == 0xBE &&
            *(DWORD *)(tgt + 3) == 0x10) {
            logf("--- FIX16: 0x19349 already jumps to the 16bpp cave 0x%08lX (sc3resize or an earlier pass) - OK", (DWORD)tgt);
            return;
        }
        logf("--- FIX16: 0x19349 pattern mismatch (%02X %02X %02X %02X), NOT patched",
             site[0], site[1], site[2], site[3]);
        return;
    }
    cave = (BYTE *)VirtualAlloc(NULL, 256, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!cave) { logf("--- FIX16: VirtualAlloc failed (%lu)", GetLastError()); return; }
    cave[n++] = 0x50;
    cave[n++]=0x83;cave[n++]=0xBE;cave[n++]=0x10;cave[n++]=0;cave[n++]=0;cave[n++]=0;cave[n++]=0x07;
    cave[n++] = 0x75; jne_fixup = n; cave[n++] = 0x00;
    block_start = n;
    #define MOV_D(off,imm) do{ cave[n++]=0xC7;cave[n++]=0x86; \
        cave[n++]=(BYTE)(off);cave[n++]=(BYTE)((off)>>8);cave[n++]=0;cave[n++]=0; \
        cave[n++]=(BYTE)(imm);cave[n++]=(BYTE)((imm)>>8);cave[n++]=(BYTE)((imm)>>16);cave[n++]=(BYTE)((imm)>>24);}while(0)
    MOV_D(0x10, 0x1007);
    MOV_D(0x54, 0x20);
    cave[n++]=0x83;cave[n++]=0x8E;cave[n++]=0x58;cave[n++]=0;cave[n++]=0;cave[n++]=0;cave[n++]=0x40;
    MOV_D(0x60, 0x10);
    MOV_D(0x64, 0xF800);
    MOV_D(0x68, 0x07E0);
    MOV_D(0x6C, 0x001F);
    #undef MOV_D
    cave[jne_fixup] = (BYTE)(n - block_start);
    cave[n++] = 0x58;
    memcpy(cave + n, orig, sizeof(orig)); n += sizeof(orig);
    cave[n++] = 0xE9;
    { DWORD tgt = (DWORD)((BYTE *)gz + 0x19353);
      DWORD rel = tgt - (DWORD)(cave + n + 4); memcpy(cave + n, &rel, 4); n += 4; }
    FlushInstructionCache(GetCurrentProcess(), cave, n);
    if (!VirtualProtect(site, 10, PAGE_EXECUTE_READWRITE, &old)) {
        logf("--- FIX16: VirtualProtect failed (%lu)", GetLastError()); return;
    }
    site[0] = 0xE9;
    { DWORD rel = (DWORD)cave - (DWORD)(site + 5); memcpy(site + 1, &rel, 4); }
    site[5]=site[6]=site[7]=site[8]=site[9]=0x90;
    (void)0; /* VirtualProtect(site, 10, old, &old); */
    FlushInstructionCache(GetCurrentProcess(), site, 10);
    logf("--- FIX16: 16bpp branch injected at 0x19349 -> cave 0x%08lX (5-6-5)", (DWORD)cave);
}

/* ================================================================ QFS24: save files above 16 MB
 *
 * A QFS stream stores its uncompressed size in 3 bytes. A 1024 city's main record is 24,134,028 bytes, so
 * the stream says 7,356,812 (= that mod 2^24); the record header keeps the full size (verify/perf1024,
 * 2026-10-08). GZResourceD's compressor object decompresses the whole stream (the loop stops at the
 * terminator) but REPORTS the 24-bit size: FUN_10015cb1 returns its local_c = the declared size, and
 * GetDecompressedSize (FUN_10015bcf -> FUN_10015c5f) returns it too. Measured: the game loads its own
 * 1024 save as blank water with $0 funds, i.e. everything past the first 7.3 MB is lost.
 *
 * Fix: redirect the only call of each (0x10015b80 -> FUN_10015cb1, 0x10015beb -> FUN_10015c5f) to wrappers
 * that compute the TRUE size by walking the stream's control bytes (lengths only, no copy). Both originals are
 * STDCALL (ret 0xc / ret 4, read from the bytes; Ghidra shows them as cdecl): a cdecl hook unbalanced the stack
 * and returned into the output buffer (cdb, 2026-10-08). The true size is
 * used only when it agrees with the 24-bit field mod 2^24, so streams under 16 MB are untouched.
 * SC3BIGCITY_QFS24=0 disables it. */
typedef unsigned int (__stdcall *QFS_DEC)(BYTE *src, int *consumed, BYTE *dst);   /* ret 0xc */
typedef unsigned int (__stdcall *QFS_SIZE)(BYTE *src);                         /* ret 4 */
static QFS_DEC  g_qfs_dec;
static QFS_SIZE g_qfs_size;
static int      g_qfs24 = 1;
static volatile LONG g_qfs24_logged;

static unsigned int qfs_true_size(BYTE *s, unsigned int declared) {
    unsigned int total = 0;
    BYTE *p;
    __try {
        p = s + ((s[0] & 1) ? 5 : 2) + 3;
        for (;;) {
            BYTE b0 = p[0];
            unsigned int lit, cp;
            if (!(b0 & 0x80))      { lit = b0 & 3;       cp = ((b0 >> 2) & 7) + 3;                  p += 2 + lit; }
            else if (!(b0 & 0x40)) { lit = p[1] >> 6;    cp = (b0 & 0x3f) + 4;                      p += 3 + lit; }
            else if (!(b0 & 0x20)) { lit = b0 & 3;       cp = ((unsigned)(b0 & 0x0c) << 6) + p[3] + 5; p += 4 + lit; }
            else {
                unsigned int n = (b0 & 0x1f) * 4 + 4;
                if (n <= 0x70) { total += n; p += 1 + n; continue; }
                total += b0 & 3;   /* terminator: trailing literals */
                break;
            }
            total += lit + cp;
            if (total > 0x10000000) return declared;   /* 256 MB: not a city record, give up */
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return declared;
    }
    return (total & 0xFFFFFF) == (declared & 0xFFFFFF) ? total : declared;
}
static unsigned int __stdcall qfs_dec_hook(BYTE *src, int *consumed, BYTE *dst) {
    unsigned int d = g_qfs_dec(src, consumed, dst), t;
    if (d == 0 || !src) return d;
    t = qfs_true_size(src, d);
    if (t != d && !InterlockedExchange(&g_qfs24_logged, 1))
        logf("--- QFS24: stream declares %u bytes, true size %u (above 16 MB) - reporting the true size", d, t);
    return t;
}
static unsigned int __stdcall qfs_size_hook(BYTE *src) {
    unsigned int d = g_qfs_size(src);
    return src ? qfs_true_size(src, d) : d;
}
static int redirect_call(BYTE *site, void *target_expected, void *hook, void **orig) {
    DWORD old;
    if (site[0] != 0xE8 || (DWORD)(site + 5) + *(LONG *)(site + 1) != (DWORD)target_expected) return 0;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *orig = target_expected;
    *(LONG *)(site + 1) = (LONG)((DWORD)hook - (DWORD)(site + 5));
    (void)0; /* VirtualProtect(site, 5, old, &old); */
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}
static void patch_qfs24(HMODULE rz) {
    BYTE *b = (BYTE *)rz;
    int a, c;
    if (!g_qfs24) { logf("--- QFS24: disabled (SC3BIGCITY_QFS24=0)"); return; }
    a = redirect_call(b + 0x15b80, b + 0x15cb1, (void *)qfs_dec_hook, (void **)&g_qfs_dec);
    c = redirect_call(b + 0x15beb, b + 0x15c5f, (void *)qfs_size_hook, (void **)&g_qfs_size);
    logf("--- QFS24: decompress call %s, size call %s (GZResourceD at 0x%08lX)",
         a ? "redirected" : "NOT as shipped - left alone", c ? "redirected" : "NOT as shipped - left alone", (DWORD)rz);
}

/* ================================================================ TRAVERSE: zone development above 256
 *
 * The zone developers visit tiles from a traversal object T (zone layer + 0x280). FUN_100318e8 fills a vector of
 * u16 entries packed as (x & 0xff) << 8 | (y & 0xff), and FUN_10031a78 (thiscall, ret 8) returns the next (x, y)
 * by unpacking it [CONFIRMED @ 0x100318e8, 0x10031a78]. Both coordinates wrap at 256, so on a 1024 map only the
 * 256x256 corner at the origin is ever offered to the per-tile developer check (SIMRCI FUN_10028f12, measured
 * 0 calls in 30 s for zones elsewhere vs ~48,000 in Moscow; a game-written 1024 save holds 1,048,576 entries with
 * 65,536 distinct values). Nothing outside that corner can ever develop.
 *
 * Fix: replace FUN_10031a78. Map <= 65,536 tiles, or T's stride mode: the original logic, line for line. Above:
 * the cursor T+0x2c becomes a step count over all N = A*B tiles, v = (c*stride + offset) mod N with stride coprime
 * to N, x = v % A + Amin, y = v / A + Bmin, and the same "pass finished" state (T+0 = 2) so the game's own rebuild
 * and cursor reset (FUN_1003372a -> FUN_100318e8, which zeroes T+0x2c) keep working. The u16 vector is still
 * filled and saved as before, so the save format is unchanged. SC3BIGCITY_TRAVERSE=0 disables. */
static int g_traverse = 1;
static unsigned g_trav_offset;
/* LOCKSTEP (mpmods 2026-12-03): SC3MODS_LOCKSTEP=1 (multiplayer lockstep) takes the wall clock out of the two sim-thread
   orders this mod picks on maps over 256: TRAVERSE's pass start (pass counter instead of GetTickCount) and ECOCURSOR's
   shuffle (the xorshift state alone, no GetTickCount mixed in). Same coverage, same per-pass spread; the order then
   depends only on the sim. SC3BIGCITY_LOCKSTEP=0 keeps the clock even with SC3MODS_LOCKSTEP=1. */
static int g_lockstep = 0;
static unsigned g_trav_pass;
static volatile LONG g_trav_logged;
/* LIVELOCK (mpdet 2026-12-03): a multiplayer session starts in a running game, after the start-time read below.
   sc3mp.dll calls sc3bigcity_lockstep_set(1) before the session load and again after it (so both peers count from the
   load), and sc3bigcity_lockstep_set(<what it returned>) when the session ends. On = LOCKSTEP with the pass counter and
   the ECOCURSOR state back to their process-start values. Returns the start-time setting. Nothing changes unless called. */
static int g_lockstep_conf = -1;
static DWORD g_eco_rng;
__declspec(dllexport) int sc3bigcity_lockstep_set(int on) {
    if (g_lockstep_conf < 0) g_lockstep_conf = g_lockstep;
    if (on) { g_trav_pass = 0; g_eco_rng = 0x9e3779b9u; }
    g_lockstep = on ? 1 : 0;
    logf("--- LIVELOCK: lockstep %s%s", on ? "on" : "off", on ? " (TRAVERSE pass counter and ECOCURSOR state reset)" : "");
    return g_lockstep_conf;
}

static unsigned gcd_u(unsigned a, unsigned b) { while (b) { unsigned t = a % b; a = b; b = t; } return a; }

static int __fastcall trav_next(BYTE *T, void *edx_unused, unsigned *px, unsigned *py) {
    int amin = *(int *)(T + 0x0c), amax = *(int *)(T + 0x14);
    int bmin = *(int *)(T + 0x10), bmax = *(int *)(T + 0x18);
    unsigned A = (unsigned)(amax - amin + 1), B = (unsigned)(bmax - bmin + 1), N = A * B, c;
    (void)edx_unused;
    if (T[0] == 2) return 0;
    if (*(int *)(T + 4) != 0) {                      /* stride mode: original */
        int cur = ++*(int *)(T + 0x2c), v;
        if (*(int *)(T + 0x1c) < cur) { T[0] = 2; return 0; }
        v = (*(int *)(T + 0x34) + *(int *)(T + 0x30)) % *(int *)(T + 0x1c);
        *(int *)(T + 0x30) = v;
        *px = (unsigned)(v % (amax - amin + 1) + amin);
        *py = (unsigned)(*(int *)(T + 0x30) / (amax - amin + 1) + bmin);
        if ((unsigned)cur == *(unsigned *)(T + 0x1c)) T[0] = 2;
        return 1;
    }
    if (!g_traverse || N <= 65536) {                  /* array mode at stock sizes: original */
        int cnt = (*(int *)(T + 0x24) - *(int *)(T + 0x20)) >> 1, cur = *(int *)(T + 0x2c);
        WORD v;
        if (cnt <= cur) { T[0] = 2; return 0; }
        *(int *)(T + 0x2c) = cur + 1;
        v = *(WORD *)(*(BYTE **)(T + 0x20) + cur * 2);
        *px = (BYTE)(v >> 8);
        *py = v & 0xff;
        if (cur + 1 == cnt) T[0] = 2;
        return 1;
    }
    c = *(unsigned *)(T + 0x2c);
    if (c >= N) { T[0] = 2; return 0; }
    if (c == 0) g_trav_offset = ((g_lockstep ? ++g_trav_pass : GetTickCount()) * 2654435761u) % N;   /* new pass: new starting point */
    {
        static unsigned stride, strideN;
        unsigned v;
        if (strideN != N) {                          /* odd step near N*0.618, coprime to N: visits every tile */
            stride = ((unsigned)((double)N * 0.6180339887) | 1u);
            while (gcd_u(stride, N) != 1) stride += 2;
            strideN = N;
        }
        v = (unsigned)(((unsigned __int64)c * stride + g_trav_offset) % N);
        *(unsigned *)(T + 0x2c) = c + 1;
        *px = v % A + (unsigned)amin;
        *py = v / A + (unsigned)bmin;
        if (!InterlockedExchange(&g_trav_logged, 1))
            logf("--- TRAVERSE: %ux%u map (%u tiles) - zone developers now visit every tile (stride %u)", A, B, N, stride);
    }
    if (c + 1 == N) T[0] = 2;
    return 1;
}

static void patch_traverse(HMODULE rci) {
    BYTE *p = (BYTE *)rci + 0x31a78;
    static const BYTE expect[] = { 0x80, 0x39, 0x02, 0x56, 0x0f, 0x84 };
    DWORD old;
    if (!g_traverse) { logf("--- TRAVERSE: disabled (SC3BIGCITY_TRAVERSE=0)"); return; }
    if (memcmp(p, expect, sizeof(expect))) { logf("--- TRAVERSE: SIMRCI+0x31a78 differs from shipped - not patched"); return; }
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return;
    p[0] = 0xE9; *(LONG *)(p + 1) = (LONG)((DWORD)trav_next - (DWORD)(p + 5));
    (void)0; /* VirtualProtect(p, 5, old, &old); */
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    logf("--- TRAVERSE: FUN_10031a78 replaced (SIMRCI at 0x%08lX)", (DWORD)rci);
}

/* ================================================================ DSTR256: disaster open-rectangle scan
 *
 * SIMDSTR FUN_1001e2ab (sc3_dstr_find_open_rectangles) scans the map into a 65,536-byte STACK bitmap indexed
 * row*0x100 + col, but takes its loop bounds from the map's real width/height (param_1 vt+0xa8 / vt+0xac)
 * [CONFIRMED @ 0x1001e2ab]. On a 1024 map it writes far past the array: the 1024 stress city crashed with
 * SIMDSTR+0x1E572 on the sim thread (2026-10-08). Fix: the two size calls (0x1001e2e5, 0x1001e2f4, 6 bytes each)
 * call stubs that make the same virtual call and clamp the result to 256, so the scan stays inside its buffer.
 * Disasters that look for open ground then only search the first 256x256; a full port with a map-sized buffer
 * is the proper fix. SC3BIGCITY_DSTR256=0 disables. */
static int g_dstr256 = 1;
__declspec(naked) static void dstr_width_256(void) {
    __asm {
        mov eax, [ecx]
        call dword ptr [eax + 0xa8]
        cmp eax, 256
        jbe w_ok
        mov eax, 256
    w_ok:
        ret
    }
}
__declspec(naked) static void dstr_height_256(void) {
    __asm {
        mov eax, [ecx]
        call dword ptr [eax + 0xac]
        cmp eax, 256
        jbe h_ok
        mov eax, 256
    h_ok:
        ret
    }
}
static void patch_dstr256(HMODULE dstr) {
    static const BYTE cw[] = { 0xff, 0x90, 0xa8, 0x00, 0x00, 0x00 }, ch[] = { 0xff, 0x90, 0xac, 0x00, 0x00, 0x00 };
    BYTE *a = (BYTE *)dstr + 0x1e2e5, *b = (BYTE *)dstr + 0x1e2f4;
    DWORD old;
    if (!g_dstr256) { logf("--- DSTR256: disabled (SC3BIGCITY_DSTR256=0)"); return; }
    if (memcmp(a, cw, 6) || memcmp(b, ch, 6)) { logf("--- DSTR256: SIMDSTR+0x1e2e5/0x1e2f4 differ from shipped - not patched"); return; }
    if (!VirtualProtect(a, 0x20, PAGE_EXECUTE_READWRITE, &old)) return;
    a[0] = 0xE8; *(LONG *)(a + 1) = (LONG)((DWORD)dstr_width_256 - (DWORD)(a + 5)); a[5] = 0x90;
    b[0] = 0xE8; *(LONG *)(b + 1) = (LONG)((DWORD)dstr_height_256 - (DWORD)(b + 5)); b[5] = 0x90;
    (void)0; /* VirtualProtect(a, 0x20, old, &old); */
    FlushInstructionCache(GetCurrentProcess(), a, 0x20);
    logf("--- DSTR256: open-rectangle scan clamped to 256x256 (SIMDSTR at 0x%08lX)", (DWORD)dstr);
}

/* ================================================================ SPRJOURNAL
 * SIMSPR's sprite loader thread (FUN_10008a81) realizes/releases building sprites and journals each change
 * into the vector at iso+0x448 as a 4-byte record {op, x, y, zoom} with x and y as BYTES (writers at
 * 0x10008b94 release / 0x10008c46 realize). The game thread applies the journal in FUN_10008dd4: it sets or
 * clears the cell's per-zoom "realized" bit (or calls iso vt+0x78 for the live zoom). On a map wider than
 * 256 the bit lands on cell (x & 0xff, y & 0xff): the sprite is loaded but its own cell is never marked, so
 * the building keeps drawing as the light-blue placeholder box until a zoom change takes the other path
 * (owner 2026-10-09 on the Europolis 1024 test city: "scrolling, buildings don't load; zooming loads them").
 * Measured before the fix: zoom 1 marked complete, 2,649 of 4,329 cells in view realized.
 * Fix: both writers call spr_build_rec, which packs op (2 bits), zoom (3), x (11) and y (11) into the same
 * 4 bytes, and FUN_10008dd4 is replaced by spr_apply_journal, which decodes that and does what the original
 * does. Expect-or-refuse on all three sites. SC3BIGCITY_SPRJOURNAL=0 disables. */
static int g_sprjournal = 1;
static DWORD g_spr_mask;            /* SIMSPR 0x100624f0: per-zoom realized bit, dword per zoom */

static void __cdecl spr_build_rec(DWORD op, BYTE *iso, DWORD *out) {
    DWORD x = *(DWORD *)(iso + 0x3d8), y = *(DWORD *)(iso + 0x3dc);
    DWORD z = (DWORD)(*(signed char *)(iso + 0x428)) & 7;
    *out = (op & 3) | (z << 2) | ((x & 0x7ff) << 5) | ((y & 0x7ff) << 16);
}
static __declspec(naked) void spr_rec_release(void) {
    __asm { pushad
            lea eax, [ebp - 4]
            push eax
            push esi
            push 0
            call spr_build_rec
            add esp, 12
            popad
            ret }
}
static __declspec(naked) void spr_rec_realize(void) {
    __asm { pushad
            lea eax, [ebp - 4]
            push eax
            push esi
            push 2
            call spr_build_rec
            add esp, 12
            popad
            ret }
}

typedef void (__fastcall *SPR_THIS0)(void *self, void *edx);
typedef void (__fastcall *SPR_VT78)(void *self, void *edx, DWORD x, DWORD y, DWORD a, DWORD b, DWORD c);

/* Replaces FUN_10008dd4 (fastcall, iso in ecx, no stack args), reached by a JMP at its first byte. */
static void __fastcall spr_apply_journal(BYTE *iso, void *edx) {
    BYTE *lk = iso + 0x46c;
    DWORD *lvt = *(DWORD **)lk, **vec = (DWORD **)(iso + 0x448), *rp;
    DWORD w = *(DWORD *)(iso + 0x14), h = *(DWORD *)(iso + 0x18);
    (void)edx;
    ((SPR_THIS0)lvt[1])(lk, NULL);
    for (rp = vec[0]; rp && rp < vec[1]; rp++) {
        DWORD r = *rp, op = r & 3, z = (r >> 2) & 7, x = (r >> 5) & 0x7ff, y = (r >> 16) & 0x7ff;
        if ((op != 0 && op != 2) || z > 4 || x >= w || y >= h) continue;
        if ((int)z == *(int *)(iso + 0x28)) {
            ((SPR_VT78)(*(DWORD **)iso)[0x78 / 4])(iso, NULL, x, y, 1, op == 2 ? 8 : 0x10, 0);
        } else {
            WORD *fl = (WORD *)((*(BYTE ***)(iso + 0x24))[x] + y * 0x14 + 0x10);
            WORD m = (WORD)((DWORD *)g_spr_mask)[z];
            if (op == 2) *fl |= m; else *fl &= (WORD)~m;
        }
    }
    vec[1] = vec[0];                                         /* the original erase(begin, end) of a POD vector */
    ((SPR_THIS0)lvt[2])(lk, NULL);
}

static void patch_sprjournal(HMODULE spr) {
    static const BYTE rel[] = { 0x8a,0x86,0xd8,0x03,0x00,0x00, 0x80,0x65,0xfc,0x00, 0x88,0x45,0xfd, 0x8a,0x86,0xdc,0x03,0x00,0x00,
                                0x88,0x45,0xfe, 0x8a,0x86,0x28,0x04,0x00,0x00, 0x88,0x45,0xff };                       /* 31 */
    static const BYTE rea[] = { 0x8a,0x86,0xd8,0x03,0x00,0x00, 0x8d,0x8e,0x48,0x04,0x00,0x00, 0x88,0x45,0xfd,
                                0x8a,0x86,0xdc,0x03,0x00,0x00, 0x88,0x45,0xfe, 0x8a,0x86,0x28,0x04,0x00,0x00, 0x88,0x45,0xff,
                                0x8d,0x45,0xfc, 0x50, 0xc6,0x45,0xfc,0x02 };                                         /* 41 */
    static const BYTE app[] = { 0xb8,0x14,0xd7,0x05,0x10 };
    BYTE *a = (BYTE *)spr + 0x8b94, *b = (BYTE *)spr + 0x8c46, *c = (BYTE *)spr + 0x8dd4;
    DWORD old;
    if (!g_sprjournal) { logf("--- SPRJOURNAL: disabled (SC3BIGCITY_SPRJOURNAL=0)"); return; }
    /* app[] holds an absolute address (mov eax, 0x1005d714) that is relocated with the module */
    if (memcmp(a, rel, sizeof(rel)) || memcmp(b, rea, sizeof(rea)) || c[0] != 0xb8 ||
        *(DWORD *)(c + 1) != (DWORD)spr + 0x5d714) {
        logf("--- SPRJOURNAL: SIMSPR+0x8b94/0x8c46/0x8dd4 differ from shipped - not patched");
        return;
    }
    (void)app;
    g_spr_mask = (DWORD)spr + 0x624f0;
    if (!VirtualProtect(a, 0x250, PAGE_EXECUTE_READWRITE, &old)) return;
    memset(a, 0x90, sizeof(rel));
    a[0] = 0xE8; *(LONG *)(a + 1) = (LONG)((DWORD)spr_rec_release - (DWORD)(a + 5));
    memset(b, 0x90, sizeof(rea));
    b[0] = 0xE8; *(LONG *)(b + 1) = (LONG)((DWORD)spr_rec_realize - (DWORD)(b + 5));
    b[5] = 0x8d; b[6] = 0x8e; b[7] = 0x48; b[8] = 0x04; b[9] = 0x00; b[10] = 0x00;    /* lea ecx, [esi+0x448] */
    b[11] = 0x8d; b[12] = 0x45; b[13] = 0xfc;                                             /* lea eax, [ebp-4] */
    b[14] = 0x50;                                                                         /* push eax */
    c[0] = 0xE9; *(LONG *)(c + 1) = (LONG)((DWORD)spr_apply_journal - (DWORD)(c + 5));
    (void)0; /* VirtualProtect(a, 0x250, old, &old); */
    FlushInstructionCache(GetCurrentProcess(), a, 0x250);
    logf("--- SPRJOURNAL: sprite journal records widened to 11-bit x/y (SIMSPR at 0x%08lX)", (DWORD)spr);
}

/* ================================================================ ECOCURSOR
 * Owner 2026-10-09: on the Europolis 1024 city pollution shows only on the top-left quarter. Measured: the
 * pollution grid is the right size (SIMECO cISC3PollutionLayer, 512x512 cells of 2x2 tiles), but air is
 * non-zero only in cells x 0..255, z 0..255 - and there in EVERY cell, all 16 copies folded onto them.
 * The per-tick pass FUN_10008249 walks the grid with a cursor (layer +0x498) that init FUN_10005844 forces
 * into LIST mode. FUN_1000a3eb builds the list as one ushort per cell, (z & 0xff) | (x & 0xff) << 8, then
 * shuffles it (FUN_1000af46); FUN_1000a5a7 unpacks the two bytes. On a 512-cell grid every coordinate wraps
 * mod 256: the pass visits only the first quarter, four times each. Air, water and garbage share the cursor.
 * [CONFIRMED @ SIMECO 0x1000a3eb, 0x1000a5a7; callers only FUN_10005844 and FUN_10008249]
 * Fix: FUN_1000a3eb runs as shipped, then, for a list-mode cursor wider than 256 in either axis, builds a
 * parallel list of full coordinates (x << 16 | z, same raster order, shuffled when the game shuffles).
 * FUN_1000a5a7 is replaced by a C copy of both modes that reads that list when the cursor has one.
 * The shipped ushort list is still built and sized, so the game's own count checks stay consistent.
 * SC3BIGCITY_ECOCURSOR=0 disables. */
static int g_ecocursor = 1;
static BYTE *g_eco_tramp;
typedef struct { void *cur; DWORD n, cap; DWORD *xz; } ECOLIST;
static ECOLIST g_eco[4];
static DWORD g_eco_rng = 0x9e3779b9u;   /* declared earlier for LIVELOCK */

static DWORD eco_rand(void) { g_eco_rng ^= g_eco_rng << 13; g_eco_rng ^= g_eco_rng >> 17; g_eco_rng ^= g_eco_rng << 5; return g_eco_rng; }

static ECOLIST *eco_find(void *cur, int make) {
    int i;
    for (i = 0; i < 4; i++) if (g_eco[i].cur == cur) return &g_eco[i];
    if (!make) return NULL;
    for (i = 0; i < 4; i++) if (!g_eco[i].cur) { g_eco[i].cur = cur; return &g_eco[i]; }
    return NULL;
}

typedef DWORD (__fastcall *ECO_REBUILD)(void *self, void *edx, DWORD shuffle);
static DWORD __fastcall eco_rebuild(BYTE *c, void *edx, DWORD shuffle) {
    DWORD r = ((ECO_REBUILD)(void *)g_eco_tramp)(c, NULL, shuffle);
    LONG x0 = *(LONG *)(c + 0xc), z0 = *(LONG *)(c + 0x10), x1 = *(LONG *)(c + 0x14), z1 = *(LONG *)(c + 0x18);
    ECOLIST *L;
    (void)edx;
    if (*(DWORD *)(c + 4) != 0 || (x1 < 256 && z1 < 256) || x1 < x0 || z1 < z0) {
        if ((L = eco_find(c, 0)) != NULL) L->n = 0;          /* a size the original handles */
        return r;
    }
    if ((L = eco_find(c, 1)) == NULL) return r;
    {   DWORD n = (DWORD)(x1 - x0 + 1) * (DWORD)(z1 - z0 + 1), k = 0, i;
        LONG x, z;
        if (n > L->cap) {
            DWORD *nx = (DWORD *)HeapAlloc(GetProcessHeap(), 0, n * 4);
            if (!nx) { L->n = 0; return r; }
            if (L->xz) HeapFree(GetProcessHeap(), 0, L->xz);
            L->xz = nx; L->cap = n;
            logf("--- ECOCURSOR: pollution cursor 0x%08lX list widened to %lu cells (%ld..%ld x %ld..%ld)",
                 (DWORD)c, n, x0, x1, z0, z1);
        }
        for (x = x0; x <= x1; x++) for (z = z0; z <= z1; z++) L->xz[k++] = ((DWORD)x << 16) | (DWORD)(z & 0xffff);
        if (shuffle & 0xff) {
            if (!g_lockstep) g_eco_rng ^= GetTickCount();
            for (i = n - 1; i > 0; i--) { DWORD j = eco_rand() % (i + 1), t = L->xz[i]; L->xz[i] = L->xz[j]; L->xz[j] = t; }
        }
        L->n = n;
    }
    return r;
}

/* C copy of FUN_1000a5a7 (thiscall, ret 8): returns 1 and the next cell, or 0 when the sweep is over. */
static DWORD __fastcall eco_next(BYTE *c, void *edx, DWORD *px, DWORD *pz) {
    ECOLIST *L;
    (void)edx;
    if (c[0] == 2) return 0;
    if (*(DWORD *)(c + 4) == 0) {
        LONG idx = *(LONG *)(c + 0x2c), n;
        L = eco_find(c, 0);
        if (L && L->n) {
            n = (LONG)L->n;
            if (idx >= n) { c[0] = 2; return 0; }
            *(LONG *)(c + 0x2c) = idx + 1;
            *px = L->xz[idx] >> 16; *pz = L->xz[idx] & 0xffff;
        } else {
            WORD e;
            n = (*(LONG *)(c + 0x24) - *(LONG *)(c + 0x20)) >> 1;
            if (idx >= n) { c[0] = 2; return 0; }
            *(LONG *)(c + 0x2c) = idx + 1;
            e = ((WORD *)*(DWORD *)(c + 0x20))[idx];
            *px = e >> 8; *pz = e & 0xff;
        }
        if (*(LONG *)(c + 0x2c) == n) c[0] = 2;
    } else {
        LONG w = *(LONG *)(c + 0x14) - *(LONG *)(c + 0xc) + 1, cnt = *(LONG *)(c + 0x1c), pos;
        *(LONG *)(c + 0x2c) += 1;
        if (cnt < *(LONG *)(c + 0x2c)) { c[0] = 2; return 0; }
        pos = (*(LONG *)(c + 0x34) + *(LONG *)(c + 0x30)) % cnt;
        *(LONG *)(c + 0x30) = pos;
        *px = (DWORD)(pos % w + *(LONG *)(c + 0xc));
        *pz = (DWORD)(pos / w + *(LONG *)(c + 0x10));
        if (*(LONG *)(c + 0x2c) == cnt) c[0] = 2;
    }
    return 1;
}

static void patch_ecocursor(HMODULE eco) {
    static const BYTE pro[] = { 0x55, 0x8b, 0xec, 0x83, 0xec, 0x14 };
    static const BYTE nxt[] = { 0x80, 0x39, 0x02, 0x56, 0x0f, 0x84 };
    BYTE *a = (BYTE *)eco + 0xa3eb, *b = (BYTE *)eco + 0xa5a7;
    DWORD old;
    if (!g_ecocursor) { logf("--- ECOCURSOR: disabled (SC3BIGCITY_ECOCURSOR=0)"); return; }
    if (memcmp(a, pro, sizeof(pro)) || memcmp(b, nxt, sizeof(nxt))) {
        logf("--- ECOCURSOR: SIMECO+0xa3eb/0xa5a7 differ from shipped - not patched");
        return;
    }
    g_eco_tramp = (BYTE *)VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!g_eco_tramp) return;
    memcpy(g_eco_tramp, a, 6);
    g_eco_tramp[6] = 0xE9; *(LONG *)(g_eco_tramp + 7) = (LONG)((DWORD)(a + 6) - (DWORD)(g_eco_tramp + 11));
    if (!VirtualProtect(a, 0x200, PAGE_EXECUTE_READWRITE, &old)) return;
    a[0] = 0xE9; *(LONG *)(a + 1) = (LONG)((DWORD)eco_rebuild - (DWORD)(a + 5)); a[5] = 0x90;
    b[0] = 0xE9; *(LONG *)(b + 1) = (LONG)((DWORD)eco_next - (DWORD)(b + 5));
    FlushInstructionCache(GetCurrentProcess(), a, 0x200);
    logf("--- ECOCURSOR: pollution cursor carries full coordinates on grids wider than 256 (SIMECO at 0x%08lX)", (DWORD)eco);
}

/* ================================================================ GRIDCAP: power and water reach on big maps
 * Player report 2026-11-23 (round pw1024): on a 1024 map a power line and a pipe from the edge stop carrying power /
 * water about mid map, and a second plant past that point powers its own patch but never joins the first.
 * Both coverage layers grow a 1-bit region from each source with SIMUTIL sc3_bitraster_grow_capped 0x1000bbfc
 * (region, mask, width, cap, &row_lo, &row_hi). One iteration is a horizontal pass (0x1000bce2: 1 cell left/right)
 * then a vertical pass (0x1000be48: 1 row up/down), so after k iterations the region reaches at most k cells from
 * the source along x and along y. The loop stops when nothing grows or after `cap` iterations:
 *   power  sc3_power_distribute_region 0x10004e57: push 0x258 (600) at 0x10004e85, call at 0x10004e99
 *   water  FUN_1000e8c4 (water layer tick):         push 0x1f4 (500) at 0x1000eab9, call at 0x1000eac9
 * [CONFIRMED @ SIMUTIL 0x10004e85, 0x1000eab9; these are the only two callers of 0x1000bbfc]
 * A straight line from a plant therefore ends 600 cells away and a pipe 500 cells from its pump: past the middle
 * of a 1024 map, unreachable on the shipped sizes (<= 256). Fix: both calls go through grow_scaled(), which passes
 * the shipped cap times width/128 when the map is wider than 256 (512: 2400/2000, 1024: 4800/4000), and the shipped
 * cap otherwise, so stock sizes run exactly as before. width/256 alone keeps the stock margin and was not enough:
 * Europolis 1024 (a 4x4 clone of Europolis) needs 1930 water iterations. The loop still ends as soon as nothing
 * grows, so the extra iterations are only spent where the network really continues (Europolis 1024: about 0.1 ms
 * per iteration, 90-150 ms per fill, verify/pw1024/RESULTS.md).
 * SC3BIGCITY_GRIDCAP=0 leaves the code alone, =2 installs the wrapper with the shipped caps (logging only). */
static int g_gridcap = 1;
typedef int (__cdecl *GROW_CAPPED)(DWORD region, DWORD mask, int width, int cap, int *lo, int *hi);
static GROW_CAPPED g_grow_orig;
static volatile LONG g_gc_calls[2], g_gc_hits[2], g_gc_over[2];
static double g_gc_ms[2];

/* bounding box and bit count of the grown region, rows lo..hi-1 (for the log only) */
static void gc_extent(const DWORD *r, int w, int lo, int hi, int *x0, int *x1, long *bits) {
    int y, d, words = w >> 5;
    *x0 = w; *x1 = -1; *bits = 0;
    if (lo < 0) lo = 0;
    if (hi > w) hi = w;
    for (y = lo; y < hi; y++) for (d = 0; d < words; d++) {
        DWORD v = r[y * words + d];
        int b;
        if (!v) continue;
        for (b = 0; b < 32; b++) if (v & (1u << b)) {
            int x = d * 32 + b;
            if (x < *x0) *x0 = x;
            if (x > *x1) *x1 = x;
            (*bits)++;
        }
    }
}

static int grow_scaled(int site, DWORD region, DWORD mask, int width, int cap, int *lo, int *hi) {
    static const char *nm[2] = { "power", "water" };
    int use = cap, n, s_lo = *lo, x0, x1;
    long bits, calls, k;
    LARGE_INTEGER t0, t1;
    double ms;
    if (g_gridcap == 1 && width > 256) use = (int)((__int64)cap * width / 128);
    QueryPerformanceCounter(&t0);
    n = g_grow_orig(region, mask, width, use, lo, hi);
    QueryPerformanceCounter(&t1);
    ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)g_freq.QuadPart;
    g_gc_ms[site] += ms;
    calls = InterlockedIncrement(&g_gc_calls[site]);
    if (n >= use) {
        k = InterlockedIncrement(&g_gc_hits[site]);
        if (k <= 8 || (k & 511) == 0) {
            gc_extent((const DWORD *)region, width, 0, width, &x0, &x1, &bits);
            logf("GRIDCAP %s: cap reached (%d iterations, width %d, seed row %d), %.2f ms: region x %d..%d rows %d..%d, "
                 "%ld cells [hit %ld of %ld calls]", nm[site], n, width, s_lo, ms, x0, x1, *lo, *hi - 1, bits, k, calls);
        }
    } else if (n > cap) {
        k = InterlockedIncrement(&g_gc_over[site]);
        if (k <= 8 || (k & 511) == 0) {
            gc_extent((const DWORD *)region, width, 0, width, &x0, &x1, &bits);
            logf("GRIDCAP %s: %d iterations (shipped cap %d, now %d), %.2f ms: region x %d..%d rows %d..%d, %ld cells "
                 "[past the shipped cap %ld of %ld calls]", nm[site], n, cap, use, ms, x0, x1, *lo, *hi - 1, bits, k, calls);
        }
    }
    if ((calls & 63) == 0)
        logf("GRIDCAP %s: %ld calls, %.1f ms in the fill, %ld at the cap, %ld past the shipped cap",
             nm[site], calls, g_gc_ms[site], g_gc_hits[site], g_gc_over[site]);
    return n;
}
static int __cdecl grow_power(DWORD r, DWORD m, int w, int cap, int *lo, int *hi) { return grow_scaled(0, r, m, w, cap, lo, hi); }
static int __cdecl grow_water(DWORD r, DWORD m, int w, int cap, int *lo, int *hi) { return grow_scaled(1, r, m, w, cap, lo, hi); }

static void patch_gridcap(HMODULE util) {
    static const struct { DWORD push, call; BYTE imm[5]; BYTE rel[5]; void *to; } s[2] = {
        { 0x4e85, 0x4e99, {0x68, 0x58, 0x02, 0x00, 0x00}, {0xe8, 0x5e, 0x6d, 0x00, 0x00}, (void *)grow_power },
        { 0xeab9, 0xeac9, {0x68, 0xf4, 0x01, 0x00, 0x00}, {0xe8, 0x2e, 0xd1, 0xff, 0xff}, (void *)grow_water },
    };
    BYTE *b = (BYTE *)util, c[5];
    int i;
    if (!g_gridcap) { logf("--- GRIDCAP: disabled (SC3BIGCITY_GRIDCAP=0)"); return; }
    for (i = 0; i < 2; i++)
        if (memcmp(b + s[i].push, s[i].imm, 5) || memcmp(b + s[i].call, s[i].rel, 5)) {
            logf("--- GRIDCAP: SIMUTIL+0x%lX/+0x%lX differ from shipped - not patched", s[i].push, s[i].call);
            return;
        }
    g_grow_orig = (GROW_CAPPED)(void *)(b + 0xbbfc);
    for (i = 0; i < 2; i++) {
        c[0] = 0xE8;
        *(LONG *)(c + 1) = (LONG)((DWORD)s[i].to - (DWORD)(b + s[i].call + 5));
        if (!write_code(b + s[i].call, c, 5)) { logf("--- GRIDCAP: write failed at +0x%lX", s[i].call); return; }
    }
    logf("--- GRIDCAP: power/water fill caps (600/500) scale with width/128 above 256 cells%s (SIMUTIL at 0x%08lX)",
         g_gridcap == 2 ? " - LOG ONLY, shipped caps kept (SC3BIGCITY_GRIDCAP=2)" : "", (DWORD)util);
}

/* ================================================================ boot */

static DWORD WINAPI watcher(LPVOID param) {
    HMODULE gz = NULL, dirtm = NULL, initm = NULL, uim = NULL, sprm = NULL, rzm = NULL, rcim = NULL, dstrm = NULL, ecom = NULL, utilm = NULL;
    int dirt = 0, dims = 0, ui = 0, anchors = 0, ms = 0;
    (void)param;
    {   char v[16];
        if (GetEnvironmentVariableA("SC3BIGCITY_QFS24", v, sizeof(v))) g_qfs24 = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_TRAVERSE", v, sizeof(v))) g_traverse = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_DSTR256", v, sizeof(v))) g_dstr256 = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_SPRJOURNAL", v, sizeof(v))) g_sprjournal = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_ECOCURSOR", v, sizeof(v))) g_ecocursor = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_GRIDCAP", v, sizeof(v))) g_gridcap = atoi(v);
        if (GetEnvironmentVariableA("SC3BIGCITY_SIZEOPT", v, sizeof(v))) g_sizeopt = atoi(v);   /* SIZEOPT */
        if (GetEnvironmentVariableA("SC3BIGCITY_TEST_TICKADD", v, sizeof(v))) g_tick_add = strtoul(v, NULL, 0);
        if (GetEnvironmentVariableA("SC3BIGCITY_TEST_NOAUG", v, sizeof(v))) g_test_noaug = atoi(v);
        if (g_test_noaug) logf("--- TEST: the New City radio is never added (SC3BIGCITY_TEST_NOAUG)");
        if (g_tick_add) logf("--- TEST: New City UI ticks offset by 0x%08lX (SC3BIGCITY_TEST_TICKADD), GetTickCount now 0x%08lX -> 0x%08lX",
                             g_tick_add, GetTickCount(), ui_ticks());
        if (GetEnvironmentVariableA("SC3MODS_LOCKSTEP", v, sizeof(v))) g_lockstep = v[0] == '1';
        if (GetEnvironmentVariableA("SC3BIGCITY_LOCKSTEP", v, sizeof(v))) g_lockstep = atoi(v);
        if (g_lockstep) logf("--- LOCKSTEP: TRAVERSE pass start and ECOCURSOR shuffle without the wall clock");
        if (g_lockstep_conf < 0) g_lockstep_conf = g_lockstep; }

    /* Patch each module the moment it maps. Windowed mode must land before GZGraphicD's Init
       (~250 ms); SIMDIRT's buffer singleton is created lazily at first terrain use, much later. */
    while (ms < 300000 && !(gz && dirtm && uim && sprm && utilm && (initm || !g_fix_vertical))) {
        if (!utilm && (utilm = GetModuleHandleA("SIMUTIL.DLL")) != NULL) patch_gridcap(utilm);
        if (!rzm && (rzm = GetModuleHandleA("GZResourceD.dll")) != NULL) patch_qfs24(rzm);
        if (!rcim && (rcim = GetModuleHandleA("SIMRCI.DLL")) != NULL) patch_traverse(rcim);
        if (!dstrm && (dstrm = GetModuleHandleA("SIMDSTR.DLL")) != NULL) patch_dstr256(dstrm);
        if (!ecom && (ecom = GetModuleHandleA("SIMECO.DLL")) != NULL) patch_ecocursor(ecom);
        if (!sprm && (sprm = GetModuleHandleA("SIMSPR.DLL")) != NULL) { anchors = patch_anchor16(sprm); patch_sprjournal(sprm); }
        if (!gz && (gz = GetModuleHandleA("GZGraphicD.dll")) != NULL && g_windowed) {
            patch_windowed(gz);
            patch_surfacefmt(gz);
        }
        if (!dirtm && (dirtm = GetModuleHandleA("SIMDIRT.DLL")) != NULL) dirt = patch_simdirt(dirtm);
        if (!initm && g_fix_vertical && (initm = GetModuleHandleA("SIMINIT.DLL")) != NULL)
            dims = patch_siminit(initm);
        if (!uim && (uim = GetModuleHandleA("SIMUI.DLL")) != NULL) ui = patch_simui(uim);
        Sleep(1);
        ms++;
    }

    if (gz && ui && dirt && anchors && install_heartbeat((BYTE *)gz + 0x18c58)) {
        g_ui_on = 1;
        logf("### UI: heartbeat installed, New City option armed");
    } else {
        logf("### UI: NOT armed (simdirt %d simui %d simspr %d) - the option will not appear", dirt, ui, anchors);
    }
    logf("### READY: windowed=%d simdirt=%d siminit=%d simui=%d simspr=%d ui=%d size=%d selected=%d",
         g_windowed, dirt, dims, ui, anchors, g_ui_on, g_big_n, g_last_big);
    if (!g_sizeopt) { logf("### UI: SIZEOPT off (SC3BIGCITY_SIZEOPT=0): root walk only, silent"); return 0; }
    {   DWORD t = ui_ticks();
        logf("### UI: GetTickCount 0x%08lX = PC up %lu.%lu days%s", t, t / 86400000UL, (t % 86400000UL) / 8640000UL,
             (int)t < 0 ? " (past 2^31 ms: the pre-2026-12-06 New City poll never ran on this PC until a restart)" : ""); }
    if (g_ui_on) sz_install(uim);
    sz_monitor(ui_ticks());         /* never returns: heartbeat count + the 2 s line */
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        if (!sc3mods_guard(inst, "sc3bigcity")) return TRUE;   /* not our loader: stay inert (sc3mods_guard.h) */
        g_self = (HMODULE)inst;
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_lock);
        QueryPerformanceFrequency(&g_freq);
        QueryPerformanceCounter(&g_t0);
        ini_read();
        log_open();
        logf("### sc3bigcity loaded - size %d, caption \"%s\", vertical clamp %d",
             g_big_n, g_caption[0] ? g_caption : "(language table)", g_fix_vertical);
        CreateThread(NULL, 0, watcher, NULL, 0, NULL);
    }
    return TRUE;
}
