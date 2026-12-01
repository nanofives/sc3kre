/* ======================================================================================================== LMSEL
 * (child lmselect, round 2026-12-01 landmarks; evidence re/analysis/LANDMARK_SELECTOR.md, verify/lmselect/RESULTS.md).
 * Owner 2026-12-01: "classify landmarks by VISUAL VOLUME, not by lot" in the landmark window. #included by sc3resize.c
 * after sc3resize_civic.c (uses vdtabs' tab strip, civic's cv_path).
 *
 * 1. The volume of a landmark = rise + footprint (owner 2026-12-01, "rise plus footprint"), both in pixels of its zoom-4
 *    sprite, read from the game's own files with the game's own chain, so it exists for any landmark (stock, Maxis
 *    packs converted, bldimport plugins) without the importer:
 *      exemplar {0x207EDC0E, g, i} (Res\Occupant\*.IXF, PlugIn\**\*.dat) prop 0x66 (SizeInCellsX, Y, Z) and prop 0x67
 *      -> frame table {0x6300, g, i} (Res\Sprites\CSATTRIB*.IXF, plugin .dat): 20 entries, 12..15 = zoom 4 rotations
 *      -> pixel record {type 0, g, i} (Res\Sprites\*.DAT, PlugIn\**\*.DAT): format 1, dword1 & 0x80000, QFS stream at
 *         +0x14 (sc3_spr_decode_record SIMSPR 0x1001de49, re/tools/qfs.py) -> span block (sprite_render.parse_span_block)
 *    - rise: opaque pixels (in the row's span, not the colour key) OUTSIDE the lot's ground diamond (the bottom 32*n rows
 *      of the 64*n wide frame, n = the lot side), mean of the 4 rotations: the building above the ground.
 *    - footprint: the building's own share of the lot (lms_footprint: the 4 rotations compared as 4 views of the
 *      lot), times the diamond's pixel area 1024 n^2: the building on the ground, not the lot.
 *    Same rule, same integers as re/tools/lmvolume.py.
 *    A per-landmark override: Apps\PlugIn\bldimport\bldimport_landmarks.ini, section [0xGROUP,0xINST] (lmlock's
 *    layout, 8-digit hex), key volume=<integer, same unit> or volume=class:<1..5>. With no sprite (an unconverted 1999
 *    pack record, or art missing) the class comes from the prop 0x66 middle value (lms_fallback), logged.
 * 2. Classes 1..5 by volume: < 4500, < 9000, < 16000, < 32000, the rest (the 103 stock landmarks + 5 pack ones:
 *    5 / 17 / 34 / 32 / 20). lms_class() is the API lmlock uses for "lock by class".
 * 3. The window. The catalog dialog's control handler (window-proc object at catalog object + 0x1c, vtable 0x100ab4e4,
 *    slot +0xc = 0x1006751b, dword 0x100ab4f0) [CONFIRMED @ SIMUI 0x1006751b, `ret 0x14`, the vtable read from the PE]:
 *    - message 0xA2BF8ACE (create): sc3_ui_build_catalog_picker_window 0x10067620 builds the controls, asks the advisors
 *      for the items (obj vt+0x28 = 0x1006950a, city message {0x2dc6d7f, mode}, at 0x100682e0: the vector obj+8..+0xc is
 *      EMPTY before it, measured: 0 items at the create message, 111 after) and then calls the list builder
 *      sc3_ui_catalog_build_picker 0x10068603 (its only call, 0x100682e5) [CONFIRMED @ SIMUI 0x100682d4..0x100682e5].
 *      So the call 0x100682e5 is LMSEL's (rel32 -> lms_build): it reorders that vector in place (class, then volume,
 *      stable) and for a class filter sets the end obj+0xc to begin + k for the stock builder and puts the full end
 *      back right after. lmlock's SIMADV wrapper (0x1000b0c9, inside the advisor answer) has already marked the locked
 *      items. Nothing is added, removed or released: rows 0..k-1 are items 0..k-1, the hidden ones follow in the same
 *      vector and the stock destructor releases them. After the create, the tab strip (vdtabs' tb_make) hangs under
 *      the list and picture.
 *    - message 3, p3 1, id = one of our tabs: the filter changes: obj+0xc trimmed, the stock builder re-run (it begins
 *      with RemoveAllStrings, listbox vt+0x18), row 0 selected (listbox vt+0x28, then 0x10069029 if no notification
 *      came), obj+0xc back. Every other message goes to the stock handler untouched.
 *    Only mode 0x22e92581 (landmarks); the other catalog lists (rewards, power, CIVDLG's looks) pass straight through.
 * Switch: SC3RESIZE_LMSEL=0 / sc3resize.ini [buildings] lmsel=0 -> the slot is never patched: the stock list byte for
 * byte. lms_volume / lms_class still answer (lmlock may lock by class with LMSEL off). */

#define LMS_MODE      0x22e92581
#define LMS_CREATE    0xA2BF8ACE
#define LMS_ID0       0x4C4D5300   /* our control ids: +1..+6 tabs, +0x10.. shapes (TB layout) */
#define LMS_NCLS      5
#define LMS_MAXLM     768
#define LMS_BLD       0x207EDC0E
#define LMS_CS        0x6300
static const int k_lms_edge[LMS_NCLS - 1] = { 4500, 9000, 16000, 32000 };   /* = lmvolume.EDGES */

static int g_lmsel = 1, g_lms_log = 0;
static int g_lms_filter = 0;           /* 0 = all, 1..5 a class; kept between openings in one session */
static DWORD g_lms_orig_proc;          /* SIMUI+0x6751b */
static int   g_lms_rows = -1;           /* rows the last lms_build left visible */
static BYTE *g_lms_ui;
static TB    g_lms_tb;
static void *g_lms_win;
static BYTE *g_lms_obj;
static int   g_lms_tab_cls[LMS_NCLS + 1];   /* tab i -> class (0 = all) */

/* ------------------------------------------------------------------------------------------ the file index */
typedef struct { DWORD t, g, i, off, size; WORD cont; WORD seq_hi; DWORD seq; } LMS_REC;
static LMS_REC *g_lms_rec;
static int g_lms_nrec, g_lms_caprec;
static char (*g_lms_cont)[MAX_PATH];
static int g_lms_ncont;
static int g_lms_indexed;

typedef struct { DWORD g, i; int vol, cls, src, rise, fp; } LMS_VOL;   /* src: 0 sprite, 1 ini volume, 2 ini class, 3 fallback */
static LMS_VOL g_lms_vol[LMS_MAXLM];
static LONGLONG g_lms_t_all, g_lms_t_fp, g_lms_t_dec;   /* QPC ticks: every measurement, its footprint part, its read + decode part */
static LONGLONG lms_qpc(void) { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }
static int lms_ms(LONGLONG t) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (int)(t * 1000 / (f.QuadPart ? f.QuadPart : 1)); }
static int g_lms_nvol;
static CRITICAL_SECTION g_lms_cs;
static LONG g_lms_cs_init;

static void lms_lock(void) {
    if (InterlockedCompareExchange(&g_lms_cs_init, 1, 0) == 0) { InitializeCriticalSection(&g_lms_cs); InterlockedExchange(&g_lms_cs_init, 2); }
    while (g_lms_cs_init != 2) Sleep(0);
    EnterCriticalSection(&g_lms_cs);
}
static void lms_unlock(void) { LeaveCriticalSection(&g_lms_cs); }

static void lms_add_container(const char *path) {
    HANDLE f;
    BYTE *b = NULL;
    DWORD got = 0, want = 0x10000, have = 0, magic;
    int n = 0, done = 0, c;
    if (g_lms_ncont >= 4000) return;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    c = g_lms_ncont;
    while (!done) {   /* the index sits at the start: read until its all-zero terminator */
        BYTE *nb = (BYTE *)realloc(b, want);
        if (!nb) break;
        b = nb;
        if (!ReadFile(f, b + have, want - have, &got, NULL)) break;
        have += got;
        if (have < 4) break;
        magic = *(DWORD *)b;
        if (magic != 0x80C381D7) break;
        while (4 + (n + 1) * 20 <= (int)have) {
            DWORD *s = (DWORD *)(b + 4 + n * 20);
            n++;
            if (!s[0] && !s[1] && !s[2]) { done = 1; break; }
            if (s[3] == 0xFFFFFFFF || s[4] == 0xFFFFFFFF || s[2] == 0xFFFFFFFF) continue;
            if (s[2] != LMS_BLD && s[2] != LMS_CS && s[2] != 0) continue;
            if (g_lms_nrec >= g_lms_caprec) {
                int cap = g_lms_caprec ? g_lms_caprec * 2 : 65536;
                LMS_REC *r = (LMS_REC *)realloc(g_lms_rec, cap * sizeof(LMS_REC));
                if (!r) { done = 1; break; }
                g_lms_rec = r; g_lms_caprec = cap;
            }
            g_lms_rec[g_lms_nrec].t = s[2]; g_lms_rec[g_lms_nrec].g = s[0]; g_lms_rec[g_lms_nrec].i = s[1];
            g_lms_rec[g_lms_nrec].off = s[3]; g_lms_rec[g_lms_nrec].size = s[4];
            g_lms_rec[g_lms_nrec].cont = (WORD)c; g_lms_rec[g_lms_nrec].seq = (DWORD)g_lms_nrec;
            g_lms_nrec++;
        }
        if (got == 0) break;
        if (!done) want *= 2;
        if (want > 0x4000000) break;
    }
    free(b);
    CloseHandle(f);
    lstrcpynA(g_lms_cont[c], path, MAX_PATH);
    g_lms_ncont++;
}

static int lms_ext(const char *n, const char *e) { int l = lstrlenA(n), k = lstrlenA(e); return l > k && !lstrcmpiA(n + l - k, e); }

/* every file of `dir` ending in one of the extensions, sorted case-insensitively (the Python tool's order); recurse */
static int lms_cmp_name(const void *a, const void *b) { return lstrcmpiA((const char *)a, (const char *)b); }
static void lms_scan(const char *dir, const char *e1, const char *e2, int recurse) {
    char pat[MAX_PATH], (*names)[MAX_PATH] = NULL, (*dirs)[MAX_PATH] = NULL;
    int nn = 0, nd = 0, k;
    WIN32_FIND_DATAA fd;
    HANDLE h;
    wsprintfA(pat, "%.250s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    names = (char (*)[MAX_PATH])malloc(MAX_PATH * 2048);
    dirs = (char (*)[MAX_PATH])malloc(MAX_PATH * 256);
    if (!names || !dirs) { free(names); free(dirs); FindClose(h); return; }
    do {
        if (fd.cFileName[0] == '.') continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (recurse && nd < 256) lstrcpynA(dirs[nd++], fd.cFileName, MAX_PATH); }
        else if (nn < 2048 && (lms_ext(fd.cFileName, e1) || (e2 && lms_ext(fd.cFileName, e2)))) lstrcpynA(names[nn++], fd.cFileName, MAX_PATH);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(names, nn, MAX_PATH, lms_cmp_name);
    qsort(dirs, nd, MAX_PATH, lms_cmp_name);
    for (k = 0; k < nn; k++) { char p[MAX_PATH]; wsprintfA(p, "%.200s\\%.55s", dir, names[k]); lms_add_container(p); }
    for (k = 0; k < nd; k++) { char p[MAX_PATH]; wsprintfA(p, "%.200s\\%.55s", dir, dirs[k]); lms_scan(p, e1, e2, 1); }
    free(names); free(dirs);
}

static int lms_cmp_rec(const void *a, const void *b) {
    const LMS_REC *x = (const LMS_REC *)a, *y = (const LMS_REC *)b;
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    if (x->g != y->g) return x->g < y->g ? -1 : 1;
    if (x->i != y->i) return x->i < y->i ? -1 : 1;
    return x->seq < y->seq ? -1 : x->seq > y->seq;
}

static void lms_index(void) {
    char exe[MAX_PATH], d[MAX_PATH], plug[MAX_PATH], *s;
    DWORD t0 = GetTickCount();
    if (g_lms_indexed) return;
    g_lms_indexed = 1;
    g_lms_cont = (char (*)[MAX_PATH])malloc(MAX_PATH * 4000);
    if (!g_lms_cont) return;
    GetModuleFileNameA(NULL, exe, sizeof(exe));
    if ((s = strrchr(exe, '\\'))) *s = 0;
    wsprintfA(d, "%.200s\\Res\\Occupant", exe);  lms_scan(d, ".ixf", NULL, 0);
    wsprintfA(d, "%.200s\\Res\\Sprites", exe);   lms_scan(d, ".ixf", ".dat", 0);
    cv_path(plug, sizeof(plug), "");
    if ((s = strrchr(plug, '\\'))) *s = 0;
    lms_scan(plug, ".dat", NULL, 1);
    if (g_lms_rec) qsort(g_lms_rec, g_lms_nrec, sizeof(LMS_REC), lms_cmp_rec);
    logf("LMSEL> file index: %d records in %d containers (%s), %lu ms", g_lms_nrec, g_lms_ncont, plug, GetTickCount() - t0);
}

static const LMS_REC *lms_find(DWORD t, DWORD g, DWORD i) {
    int lo = 0, hi = g_lms_nrec - 1, at = -1;
    while (lo <= hi) {                                   /* the first (lowest seq) of equal keys: the first file wins */
        int m = (lo + hi) / 2;
        const LMS_REC *r = &g_lms_rec[m];
        int c = r->t != t ? (r->t < t ? -1 : 1) : r->g != g ? (r->g < g ? -1 : 1) : r->i != i ? (r->i < i ? -1 : 1) : 0;
        if (c < 0) lo = m + 1;
        else { if (!c) at = m; hi = m - 1; }
    }
    return at >= 0 ? &g_lms_rec[at] : NULL;
}

static BYTE *lms_read(const LMS_REC *r) {
    HANDLE f;
    BYTE *b;
    DWORD got = 0;
    if (!r || r->size > 0x2000000) return NULL;
    f = CreateFileA(g_lms_cont[r->cont], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    b = (BYTE *)malloc(r->size + 4);
    if (b && (SetFilePointer(f, (LONG)r->off, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
              !ReadFile(f, b, r->size, &got, NULL) || got != r->size)) { free(b); b = NULL; }
    CloseHandle(f);
    return b;
}

/* TKB1 property -> pointer to its data and count (type 3: n dwords, type 8: n keys) */
static const BYTE *lms_tkb1(const BYTE *p, DWORD len, DWORD prop, int *n) {
    DWORD o = 4;
    if (len < 4 || memcmp(p, "TKB1", 4)) return NULL;
    while (o + 8 <= len) {
        DWORD pr = *(const DWORD *)(p + o), ln;
        WORD t = *(const WORD *)(p + o + 4), c = *(const WORD *)(p + o + 6);
        o += 8;
        if (t == 7) { if (o + 4 > len) return NULL; ln = *(const DWORD *)(p + o) + 4; }
        else if (t == 3) ln = 4u * c;
        else if (t == 8) ln = 12u * c;
        else if (t == 1) ln = c;
        else return NULL;
        if (o + ln > len) return NULL;
        if (pr == prop) { if (n) *n = c; return p + o; }
        o += ln;
    }
    return NULL;
}

/* opaque pixels above the ground diamond in one span block (lmvolume.measure_block), -1 = malformed */
static LONG lms_rise(const BYTE *blk, DWORD len, int side) {
    WORD w, h, key;
    DWORD ds, y;
    LONG rise = 0;
    int dh = 32 * side, top;
    if (len < 0x10) return -1;
    w = *(const WORD *)(blk + 4); h = *(const WORD *)(blk + 6); key = *(const WORD *)(blk + 0xc);
    ds = 0x10 + (DWORD)h * 8;
    if (ds > len) return -1;
    top = (int)h - dh;
    for (y = 0; y < h; y++) {
        DWORD off = *(const DWORD *)(blk + 0x10 + y * 8), k;
        int x0 = *(const WORD *)(blk + 0x10 + y * 8 + 4), cnt = *(const WORD *)(blk + 0x10 + y * 8 + 6) & 0x7FFF, h2;
        const WORD *px = (const WORD *)(blk + ds + off * 2);
        if (ds + (off + cnt) * 2 > len) return -1;
        if ((int)y < top) h2 = -1;
        else { int y2 = 2 * ((int)y - top) + 1; h2 = y2 <= dh ? y2 : 2 * dh - y2; }
        for (k = 0; k < (DWORD)cnt; k++) {
            int d;
            if (px[k] == key) continue;
            d = 2 * (x0 + (int)k) + 1 - (int)w;
            if (d < 0) d = -d;
            if (h2 < 0 || d > 2 * h2) rise++;
        }
    }
    return rise;
}

/* the decoded span block of one pixel record (malloc'd), NULL if it is not a QFS record (1999 LZO) or malformed */
static BYTE *lms_frame_block(DWORD g, DWORD i, DWORD *len) {
    const LMS_REC *r = lms_find(0, g, i);
    BYTE *p = lms_read(r), *out;
    DWORD d0, d1, sz, hp;
    LONG dec;
    if (!p) return NULL;
    if (r->size < 0x1a) { free(p); return NULL; }
    d0 = *(DWORD *)p; d1 = *(DWORD *)(p + 4);
    if (((d0 >> 8) & 0xff) != 1 || (d1 & 0x8000) || !(d1 & 0x80000)) { free(p); return NULL; }   /* not QFS (1999 LZO) */
    hp = (p[0x14] & 1) ? 5 : 2;
    if (0x14 + hp + 3 > r->size) { free(p); return NULL; }
    sz = ((DWORD)p[0x14 + hp] << 16) | ((DWORD)p[0x14 + hp + 1] << 8) | p[0x14 + hp + 2];
    out = sz >= 0x10 && sz < 0x1000000 ? (BYTE *)malloc(sz) : NULL;
    dec = out ? rz_qfs_decode(p + 0x14, r->size - 0x14, out, sz) : -1;
    free(p);
    if (dec != (LONG)sz) { free(out); return NULL; }
    *len = sz;
    return out;
}

/* ---- the building's footprint (owner 2026-12-01 "rise plus footprint"; lmvolume.footprint, same integers).
   The 4 rotations are 4 views of one lot under world-fixed light: a point of bare ground shows the same colour in
   every view, a point under a building shows a different wall or roof part in each. Each frame is box-blurred
   (radius 2 over its opaque pixels, integer division) to calm grass and paving texture; the lot is sampled 8 times
   per cell side; point (a, b) (1/16 cell units) in rotation k is turned k times by (a, b) -> (b, 16n - a) and read at
   u = 2 (a - b) + 32 n, v = h - 32 n + a + b. Ground = some pair of views opaque there and within 12 on every channel.
   Known misses (verify/lmselect/owner_shots/fp_masks.png): a uniform roof agrees across views (counted as ground),
   trees differ between views (counted as building). */
#define LMS_FP_BLUR 2
#define LMS_FP_TOL  12
#define LMS_FP_STEP 8
typedef struct { const BYTE *blk; DWORD len, ds; int w, h; WORD key; } LMS_IMG;   /* one zoom-4 frame, read in place */

static int lms_img(const BYTE *blk, DWORD len, LMS_IMG *im) {
    DWORD y;
    memset(im, 0, sizeof(*im));
    if (len < 0x10) return 0;
    im->w = *(const WORD *)(blk + 4); im->h = *(const WORD *)(blk + 6); im->key = *(const WORD *)(blk + 0xc);
    im->ds = 0x10 + (DWORD)im->h * 8;
    if (!im->w || !im->h || im->ds > len) return 0;
    for (y = 0; y < (DWORD)im->h; y++) {                                     /* every span inside the block and the frame */
        DWORD off = *(const DWORD *)(blk + 0x10 + y * 8);
        int x0 = *(const WORD *)(blk + 0x10 + y * 8 + 4), cnt = *(const WORD *)(blk + 0x10 + y * 8 + 6) & 0x7FFF;
        if (im->ds + (off + cnt) * 2 > len || x0 + cnt > im->w) return 0;
    }
    im->blk = blk; im->len = len;
    return 1;
}

static BYTE g_lms_x5[32], g_lms_x6[64];   /* v * 255 / 31, v * 255 / 63 (sprite_render.rgb565 / rgb555) */

/* the pixel (x, y): 1 + rgb when opaque (in its row's span, not the colour key; sprite_render.span_to_image) */
static int lms_px(const LMS_IMG *im, int x, int y, int *rgb) {
    const BYTE *row = im->blk + 0x10 + y * 8;
    int x0 = *(const WORD *)(row + 4), cnt = *(const WORD *)(row + 6) & 0x7FFF;
    WORD v;
    if (x < x0 || x >= x0 + cnt) return 0;
    v = ((const WORD *)(im->blk + im->ds + *(const DWORD *)row * 2))[x - x0];
    if (v == im->key) return 0;
    if (im->key == 0x7C1F) { rgb[0] = g_lms_x5[(v >> 10) & 0x1F]; rgb[1] = g_lms_x5[(v >> 5) & 0x1F]; }
    else { rgb[0] = g_lms_x5[(v >> 11) & 0x1F]; rgb[1] = g_lms_x6[(v >> 5) & 0x3F]; }
    rgb[2] = g_lms_x5[v & 0x1F];
    return 1;
}

/* the frame at (u, v) after the box blur: 0 if (u, v) itself is not opaque; else the mean of the opaque pixels of the
   (2r+1)^2 window clipped to the frame, integer division (= lmvolume.blur, sampled only where it is read) */
static int lms_blur_at(const LMS_IMG *im, int u, int v, int *out) {
    int x, y, c, n = 0, s[3] = { 0, 0, 0 }, p[3], r = LMS_FP_BLUR;
    if (!lms_px(im, u, v, p)) return 0;
    for (y = v - r; y <= v + r; y++) {
        if (y < 0 || y >= im->h) continue;
        for (x = u - r; x <= u + r; x++) {
            if (x < 0 || x >= im->w || !lms_px(im, x, y, p)) continue;
            for (c = 0; c < 3; c++) s[c] += p[c];
            n++;
        }
    }
    for (c = 0; c < 3; c++) out[c] = s[c] / n;
    return 1;
}

/* footprint pixels = (points that are not ground) * 1024 n^2 / points. The views are read one by one and the point is
   ground as soon as two agree, so a ground point costs 2 blurs instead of 4 (same answer: "some pair agrees"). */
static LONG lms_footprint(LMS_IMG *im, int n) {
    int N = n * LMS_FP_STEP, n16 = 16 * n, i, j, k, a, b, t, ng = 0;
    if (!g_lms_x6[63]) { for (k = 0; k < 32; k++) g_lms_x5[k] = (BYTE)(k * 255 / 31); for (k = 0; k < 64; k++) g_lms_x6[k] = (BYTE)(k * 255 / 63); }
    for (i = 0; i < N; i++) for (j = 0; j < N; j++) {
        int col[4][3], op[4], gnd = 0, q;
        for (k = 0; k < 4 && !gnd; k++) {
            int top = im[k].h - 32 * n, u, v;
            a = 2 * i + 1; b = 2 * j + 1;
            for (t = 0; t < k; t++) { int na = b, nb = n16 - a; a = na; b = nb; }
            u = 2 * (a - b) + 32 * n; v = top + a + b;
            if (u < 0) u = 0;
            if (u > im[k].w - 1) u = im[k].w - 1;
            if (v < 0) v = 0;
            if (v > im[k].h - 1) v = im[k].h - 1;
            op[k] = lms_blur_at(&im[k], u, v, col[k]);
            if (!op[k]) continue;
            for (q = 0; q < k && !gnd; q++) {
                int c, m = 0;
                if (!op[q]) continue;
                for (c = 0; c < 3; c++) { int d = col[k][c] - col[q][c]; if (d < 0) d = -d; if (d > m) m = d; }
                gnd = m <= LMS_FP_TOL;
            }
        }
        if (!gnd) ng++;
    }
    return N ? (LONG)(((__int64)ng * 1024 * n * n) / ((__int64)N * N)) : -1;
}

static int lms_class_of(int vol) {
    int k;
    for (k = 0; k < LMS_NCLS - 1; k++) if (vol < k_lms_edge[k]) return k + 1;
    return LMS_NCLS;
}

/* no sprite: by the prop 0x66 middle value (SizeInCellsY), the nearest stock rule: 2 -> 1, 3 -> 2, 4..5 -> 3, 6..9 -> 4, 10+ -> 5 */
static int lms_fallback(DWORD hy) { return hy <= 2 ? 1 : hy == 3 ? 2 : hy <= 5 ? 3 : hy <= 9 ? 4 : 5; }

static void lms_ini_override(const DWORD key[3], LMS_VOL *v) {
    char p[MAX_PATH], k[48], val[32];
    cv_path(p, sizeof(p), "bldimport\\bldimport_landmarks.ini");
    wsprintfA(k, "0x%08lX,0x%08lX", key[1], key[2]);          /* lmlock's layout: one section per landmark */
    if (!GetPrivateProfileStringA(k, "volume", "", val, sizeof(val), p)) return;
    if (!_strnicmp(val, "class:", 6)) {
        int c = atoi(val + 6);
        if (c >= 1 && c <= LMS_NCLS) { v->cls = c; v->src = 2; }
    } else if (val[0] >= '0' && val[0] <= '9') { v->vol = atoi(val); v->cls = lms_class_of(v->vol); v->src = 1; }
}

static LMS_VOL *lms_get(const DWORD key[3]) {
    LMS_VOL *v = NULL;
    const LMS_REC *r;
    BYTE *ex;
    int i, n = 0, got = 0, nim = 0;
    LONG sum = 0, fpx = -1;
    LMS_IMG im[4];
    BYTE *kept[4] = { NULL, NULL, NULL, NULL };
    LONGLONG t0 = 0;
    if (!key || key[0] != LMS_BLD) return NULL;
    memset(im, 0, sizeof(im));
    lms_lock();
    __try {
        for (i = 0; i < g_lms_nvol; i++) if (g_lms_vol[i].g == key[1] && g_lms_vol[i].i == key[2]) { v = &g_lms_vol[i]; __leave; }
        if (g_lms_nvol >= LMS_MAXLM) __leave;
        lms_index();
        t0 = lms_qpc();
        v = &g_lms_vol[g_lms_nvol++];
        v->g = key[1]; v->i = key[2]; v->vol = -1; v->cls = 0; v->src = 3;
        r = lms_find(LMS_BLD, key[1], key[2]);
        if ((ex = lms_read(r)) != NULL) {
            const DWORD *fp = (const DWORD *)lms_tkb1(ex, r->size, 0x66, &n), *cs;
            int side = fp && n >= 3 ? (int)(fp[0] > fp[2] ? fp[0] : fp[2]) : 1, nk = 0, nb = 0;
            const DWORD *big = (const DWORD *)lms_tkb1(ex, r->size, 0x5A3C0066, &nb);   /* lmbig: true lot above 5x5 */
            DWORD hy = fp && n >= 3 ? fp[1] : 0;
            if (big && nb == 2 && big[0] >= 1 && big[1] >= 1 && big[0] <= 16 && big[1] <= 16)
                side = (int)(big[0] > big[1] ? big[0] : big[1]);   /* sc3perf LOTBIG draws the true lot (LOT_SHAPES 13) */
            cs = (const DWORD *)lms_tkb1(ex, r->size, 0x67, &nk);
            if (cs && nk >= 1) {
                const LMS_REC *t = lms_find(LMS_CS, cs[1], cs[2]);
                BYTE *tb = lms_read(t);
                if (tb && t->size >= 0x18) {
                    int nf = *(WORD *)(tb + 0x16), f;
                    for (f = 12; f <= 15 && f < nf && 0x18 + (f + 1) * 15 <= (int)t->size; f++) {
                        const BYTE *e = tb + 0x18 + f * 15;
                        DWORD bl = 0;
                        LONGLONG td = lms_qpc();
                        BYTE *blk = lms_frame_block(*(const DWORD *)(e + 2), *(const DWORD *)(e + 6), &bl);
                        g_lms_t_dec += lms_qpc() - td;
                        LONG rr = blk ? lms_rise(blk, bl, side) : -1;
                        if (rr >= 0) { sum += rr; got++; if (nim < 4 && lms_img(blk, bl, &im[nim])) { kept[nim++] = blk; blk = NULL; } }
                        free(blk);
                    }
                }
                free(tb);
            }
            if (nim == 4) { LONGLONG tf = lms_qpc(); fpx = lms_footprint(im, side); g_lms_t_fp += lms_qpc() - tf; }
            for (i = 0; i < nim; i++) free(kept[i]);
            if (got) {
                v->rise = (int)(sum / got); v->fp = (int)fpx;
                v->vol = v->rise + (fpx > 0 ? (int)fpx : 0); v->cls = lms_class_of(v->vol); v->src = 0;
                if (g_lms_log) logf("LMSEL> 0x%08lX:0x%08lX: rise %d footprint %ld -> volume %d, class %d", key[1], key[2], v->rise, fpx, v->vol, v->cls);
            }
            else { v->cls = lms_fallback(hy); logf("LMSEL> 0x%08lX:0x%08lX: no QFS zoom-4 sprite, class %d from the 0x66 middle value %lu", key[1], key[2], v->cls, hy); }
            free(ex);
        } else logf("LMSEL> 0x%08lX:0x%08lX: exemplar not found in the game files", key[1], key[2]);
        lms_ini_override(key, v);
        g_lms_t_all += lms_qpc() - t0;
    } __finally { lms_unlock(); }
    return v;
}

/* ---- API for lmlock (and anyone): works with LMSEL off */
int lms_volume(const DWORD key[3]) { LMS_VOL *v = lms_get(key); return v ? v->vol : -1; }
int lms_class(const DWORD key[3]) { LMS_VOL *v = lms_get(key); return v ? v->cls : 0; }
const char *lms_class_name(int cls) {
    int es = ho_spanish();
    switch (cls) {
    case 1: return SC3TR(es, "resize.lms_c1", "Peque\xf1os", "Small");
    case 2: return SC3TR(es, "resize.lms_c2", "Medianos", "Medium");
    case 3: return SC3TR(es, "resize.lms_c3", "Grandes", "Large");
    case 4: return SC3TR(es, "resize.lms_c4", "Enormes", "Huge");
    case 5: return SC3TR(es, "resize.lms_c5", "Gigantes", "Giant");
    }
    return SC3TR(es, "resize.lms_all", "Todos", "All");
}

/* ------------------------------------------------------------------------------------------ the window */
typedef struct { void *item; int cls, vol, pos; } LMS_ROW;
static int lms_cmp_row(const void *a, const void *b) {
    const LMS_ROW *x = (const LMS_ROW *)a, *y = (const LMS_ROW *)b;
    if (x->cls != y->cls) return x->cls - y->cls;
    if (x->vol != y->vol) return x->vol < y->vol ? -1 : 1;
    return x->pos - y->pos;
}

static int g_lms_count[LMS_NCLS + 1];   /* items per class in the open window, [0] = all */

/* reorder the vector in place; returns the number of items of class `cls` (0 = all), which now come first */
static int lms_order(BYTE *obj, int cls) {
    void **b = *(void ***)(obj + 8), **e = *(void ***)(obj + 0xc);
    int n = (int)(e - b), i, k = 0;
    LMS_ROW *r;
    if (n <= 0 || n > 4096) return n < 0 ? 0 : n;
    r = (LMS_ROW *)malloc(n * sizeof(LMS_ROW));
    if (!r) return n;
    memset(g_lms_count, 0, sizeof(g_lms_count));
    for (i = 0; i < n; i++) {
        DWORD key[3];
        LMS_VOL *v;
        key[0] = ho_v(b[i], 0x30, 1, 0xba64f91e, 0, 0, 0, 0);
        key[1] = ho_v(b[i], 0x30, 1, 0xfa64f93a, 0, 0, 0, 0);
        key[2] = ho_v(b[i], 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
        v = lms_get(key);
        r[i].item = b[i]; r[i].pos = i;
        r[i].cls = v && v->cls ? v->cls : LMS_NCLS + 1;      /* unknown last */
        r[i].vol = v ? v->vol : 0x7fffffff;
        if (r[i].cls <= LMS_NCLS) g_lms_count[r[i].cls]++;
        g_lms_count[0]++;
    }
    qsort(r, n, sizeof(LMS_ROW), lms_cmp_row);
    if (cls) {   /* the class first (in volume order), the rest after it in the same order */
        int m;
        for (i = 0; i < n; i++) if (r[i].cls == cls) b[k++] = r[i].item;
        for (m = k, i = 0; i < n; i++) if (r[i].cls != cls) b[m++] = r[i].item;
    } else {
        for (i = 0; i < n; i++) b[i] = r[i].item;
        k = n;
    }
    if (g_lms_log) {
        for (i = 0; i < n; i++) {
            DWORD g = ho_v(r[i].item, 0x30, 1, 0xfa64f93a, 0, 0, 0, 0), in = ho_v(r[i].item, 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
            logf("LMSEL> row %3d: 0x%08lX:0x%08lX class %d volume %d", i, g, in, r[i].cls, r[i].vol);
        }
    }
    free(r);
    return k;
}

typedef DWORD (__fastcall *LMS_PROC)(BYTE *self, void *edx, DWORD win, DWORD msg, DWORD p3, DWORD id, DWORD p5);
typedef DWORD (__fastcall *LMS_BUILD)(BYTE *obj);

/* SIMUI 0x100682e5: call sc3_ui_catalog_build_picker(obj) (fastcall, ecx = obj), inside the create message */
static DWORD __fastcall lms_build(BYTE *obj) {
    void **end = NULL;
    DWORD r;
    int k = -1;
    if (*(DWORD *)(obj + 0x24) == LMS_MODE) {
        __try {
            k = lms_order(obj, 0);
            if (g_lms_filter && !g_lms_count[g_lms_filter]) g_lms_filter = 0;
            if (g_lms_filter) k = lms_order(obj, g_lms_filter);
            end = *(void ***)(obj + 0xc);
            *(void ***)(obj + 0xc) = *(void ***)(obj + 8) + k;
        } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMSEL> ordering threw 0x%08lX: stock order", GetExceptionCode()); end = NULL; k = -1; }
    }
    __try { r = ((LMS_BUILD)(g_lms_ui + 0x68603))(obj); }
    __finally { if (end) *(void ***)(obj + 0xc) = end; }
    g_lms_rows = k;
    return r;
}

/* lmlock (combined check 2026-12-01): a locked row leaves obj+0x29 = 0 (stock, 0x10069029), so the direct call below
   runs for it too and writes the stock "Ya existente" over lmlock's condition text. lmlock sets this pointer
   (lml_install) to redo its label after that direct call; NULL without lmlock or with LMLOCK off. */
static void (*g_lms_after_select)(BYTE *obj);
static void lms_select_first(BYTE *obj) {
    void *lb = *(void **)(obj + 0x3c);
    DWORD a[1];
    if (!lb) return;
    obj[0x29] = 0;
    ho_v(lb, 0x28, 2, 0, 1, 0, 0, 0);                                      /* SetSelection(0, notify) */
    if (!obj[0x29] && ho_v(lb, 0x68, 0, 0, 0, 0, 0, 0) > 0) {
        a[0] = 0; rz_thiscall_ret(obj, g_lms_ui + 0x69029, a, 1);
        if (g_lms_after_select) g_lms_after_select(obj);
    }
}

static void lms_tabs(BYTE *obj, void *win) {
    void *fac = ((void *(__cdecl *)(void))(g_lms_ui + 0x85065))();
    const char *tx[LMS_NCLS + 1];
    int n = 0, c, sel = 0, save = g_vt_cur;
    for (c = 0; c <= LMS_NCLS; c++) {
        if (c && !g_lms_count[c]) continue;                                  /* no empty class tab: the builder would write its "no items" text */
        if (c == g_lms_filter) sel = n;
        g_lms_tab_cls[n] = c;
        tx[n++] = lms_class_name(c);
    }
    g_vt_cur = g_vt_small_id;                                                /* the Cuadros tabs' small font: 6 captions in 336 px */
    tb_make(fac, win, &g_lms_tb, LMS_ID0, tx, n, sel, 26, 362, 222, 18);
    g_vt_cur = save;
    (void)obj;
}

static void lms_refilter(BYTE *obj, int tab) {
    void **end;
    int k;
    if (tab < 0 || tab >= g_lms_tb.n) return;
    g_lms_filter = g_lms_tab_cls[tab];
    k = lms_order(obj, g_lms_filter);
    end = *(void ***)(obj + 0xc);
    *(void ***)(obj + 0xc) = *(void ***)(obj + 8) + k;
    __try { ((LMS_BUILD)(g_lms_ui + 0x68603))(obj); lms_select_first(obj); }   /* selection inside the visible rows */
    __finally { *(void ***)(obj + 0xc) = end; }
    g_lms_tb.sel = tab;
    tb_draw(&g_lms_tb);
    logf("LMSEL> filter %s: %d of %d landmarks", lms_class_name(g_lms_filter), k, (int)(end - *(void ***)(obj + 8)));
}

static DWORD __fastcall lms_proc(BYTE *self, void *edx, DWORD win, DWORD msg, DWORD p3, DWORD id, DWORD p5) {
    BYTE *obj = self - 0x1c;
    DWORD r;
    int t;
    if (*(DWORD *)(obj + 0x24) != LMS_MODE) return ((LMS_PROC)g_lms_orig_proc)(self, edx, win, msg, p3, id, p5);
    if (msg == 3 && p3 == 1 && obj == g_lms_obj && (t = tb_hit(&g_lms_tb, (void *)win, id)) >= 0) {
        __try { lms_refilter(obj, t); } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMSEL> filter click threw 0x%08lX", GetExceptionCode()); }
        return 1;
    }
    if (msg == LMS_CREATE) {
        g_lms_rows = -1;
        r = ((LMS_PROC)g_lms_orig_proc)(self, edx, win, msg, p3, id, p5);   /* builds the list through lms_build */
        if ((r & 0xff) && g_lms_rows >= 0) {
            __try {
                g_lms_obj = obj; g_lms_win = (void *)win;
                lms_tabs(obj, (void *)win);
                logf("LMSEL> landmark window: %d landmarks (%d/%d/%d/%d/%d by class), filter %s, %d rows; measuring so far %d ms (read + decode %d, footprint %d)",
                     g_lms_count[0], g_lms_count[1], g_lms_count[2], g_lms_count[3], g_lms_count[4], g_lms_count[5],
                     lms_class_name(g_lms_filter), g_lms_rows, lms_ms(g_lms_t_all), lms_ms(g_lms_t_dec), lms_ms(g_lms_t_fp));
            } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMSEL> tabs threw 0x%08lX", GetExceptionCode()); }
        }
        return r;
    }
    if (msg == 0xA2BF8ACF && obj == g_lms_obj) { g_lms_obj = NULL; g_lms_win = NULL; memset(&g_lms_tb, 0, sizeof(g_lms_tb)); }   /* destroy */
    return ((LMS_PROC)g_lms_orig_proc)(self, edx, win, msg, p3, id, p5);
}

static void lms_install(BYTE *S) {
    DWORD *slot, old;
    if (!g_lmsel) { logf("LMSEL> off (sc3resize.ini [buildings] lmsel=0 or SC3RESIZE_LMSEL=0): stock landmark list"); return; }
    if (!S) { logf("LMSEL> SIMUI.DLL not loaded: off"); g_lmsel = 0; return; }
    slot = (DWORD *)(S + 0xab4f0);
    if (*slot != (DWORD)S + 0x6751b || *(DWORD *)(S + 0xab504) != (DWORD)S + 0x6749d ||
        memcmp(S + 0x682e5, "\xe8\x19\x03\x00\x00", 5) || memcmp(S + 0x6761d, "\xc2\x14\x00", 3)) {
        logf("LMSEL> SIMUI catalog handler / builder call differ from shipped: off"); g_lmsel = 0; return; }
    g_lms_ui = S;
    g_lms_orig_proc = (DWORD)S + 0x6751b;
    if (!VirtualProtect(S + 0x682e5, 5, PAGE_EXECUTE_READWRITE, &old)) { logf("LMSEL> SIMUI+0x682e5 not writable: off"); g_lmsel = 0; return; }
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) { logf("LMSEL> SIMUI+0xab4f0 not writable: off"); g_lmsel = 0; return; }
    InterlockedExchange((LONG volatile *)(S + 0x682e6), (LONG)((DWORD)lms_build - (DWORD)(S + 0x682ea)));   /* no restore */
    FlushInstructionCache(GetCurrentProcess(), S + 0x682e5, 5);
    InterlockedExchange((LONG volatile *)slot, (LONG)(DWORD)lms_proc);   /* no restore (task onramp) */
    logf("LMSEL> on: landmark list by visual volume, class tabs (SIMUI builder call +0x682e5, catalog handler +0xab4f0; classes < %d < %d < %d < %d)",
         k_lms_edge[0], k_lms_edge[1], k_lms_edge[2], k_lms_edge[3]);
}
