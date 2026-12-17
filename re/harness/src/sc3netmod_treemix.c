/* sc3netmod_treemix.c - TREEMIX (task treemix 2026-12-17, Simtropolis NicoMT 12-12: "the ability to mix tree styles, much
 * like you can already do with building styles"). Included by sc3netmod_stylepick.c (needs STYLEPICK's scheme hook and
 * its load / save timing). SC3NETMOD_TREEMIX=0 = stock trees (one tree style per city, City Properties re-skins them).
 *
 * Stock (re/sessions/STATUS_treemix.md, verify/treemix/RESULTS.md):
 *   - The city scheme is (landscape, flora set, building set). The flora set is the tree style: 0 = the base trees
 *     (00000009_Landscape.DAT), or a folder Res\Sprites\FloraSets\<id> (39edf62b North West, 79ef435a Jungle, c55a6d62
 *     Desert, c55a6d84 Black Forest). New City / City Properties show one icon per set (the "Trees" row, children
 *     E558C356 + i = GetFloraSetIds()[i], SIMUI 0x1005da98 / 0x1005dfe5).
 *   - A tree is a flora occupant {0xFFD30C03, 0x80F48961, id}, 29 stock ids. A set re-points 27 of them at its own art
 *     and SetCityScheme (SIMINIT 0x10006589 -> 0x100068a7) registers it FRONT, so every tree of a city has one look and
 *     a changed set re-skins all of them (re-Init, 0x10006f69).
 *   - SIMGEOM cSC3FloraLayer (vtable 0x10029abc): CreateOccupant(type, density) vt+0x48 (0x1000c882) takes the id from
 *     the ushort table 0x100303c8 [type 0..4][density 0..9][RandomUint32Uniform(2)] and creates it through
 *     CreateOccupant(key) vt+0x50 (0x1000c767). SetFloraDensity(coord, density) vt+0x6c (0x1000c250) removes the old
 *     tree of the cell and creates the new one (tree tool: PlaceFlora vt+0x58 -> IncreaseFlora vt+0x60 -> here).
 *   - cSC3Flora::Init(key) (0x1000c93e; occupant-interface thunk 0x1000ccfe at vtable 0x10029bcc + 0x18) reads type and
 *     density back FROM THE ID (first match in the same table, packed at +0x10 bits 16..23).
 *   - Save vt+0x28 (0x1000beec) writes one byte per cell (type << 4 | density); load vt+0x1c (0x1000bc49) re-creates every
 *     tree through CreateOccupant(type, density), x outer, z inner. No tree id is saved.
 *
 * With TREEMIX on (and the tree_mix netpack package installed: every style's 29 trees at id + 100000 x (style + 1),
 * re/tools/netmod/netpack_florasets.py):
 *   - The SKIN (the flora set loaded, what the 29 stock ids draw as) changes only on a city load or a New City, as
 *     STYLEPICK does for buildings. City Properties never re-skins trees: standing trees keep their look.
 *   - The city's TREE STYLES (the boxes under the Trees icons, sc3resize TREEBOX) decide what NEW trees are: a new tree
 *     takes one ticked style, picked by a hash of its cell (no draw from the game's RNG, so every PC of a multiplayer
 *     session picks the same); the skin's style plants the stock id, another style its copy id. None ticked = the picked
 *     icon's style (the stock behaviour when that icon is the skin).
 *   - A re-created tree (tree tool on a planted cell, density changes) keeps the style it had.
 *   - Save: record {0x0525A6B9, 0x4525A6E2, 0x54524545} = magic, version, picked icon, ticked styles (keys = flora set
 *     ids), then each tree's style in the loader's order (4 bits per tree). Load hands those styles to the loader's
 *     CreateOccupant calls. A city without the record (every save so far) loads its trees as stock and ticks only its own
 *     style: unchanged. The stock game never asks for this key.
 *   - cSC3Flora::Init reads a copy id as its base id (type, density). */

#define TX_NSETS   5
#define TX_SPAN    100000u
#define TX_INST    0x54524545u          /* "EERT" */
#define TX_MAGIC   0x314D5254u          /* "TRM1" */
#define TX_VER     1u
#define TX_FTYPE   0xFFD30C03u
#define TX_FGROUP  0x80F48961u
/* style s = TX_SETS[s]; its copies are id + (s + 1) * TX_SPAN. Keep equal to re/tools/netmod/treemix_build.py SETS. */
static const DWORD TX_SETS[TX_NSETS] = { 0x00000000u, 0x39EDF62Bu, 0x79EF435Au, 0xC55A6D62u, 0xC55A6D84u };

static int   g_tx_on = 0;
static BYTE *g_tx_geom;
static DWORD g_tx_o_load, g_tx_o_save, g_tx_o_cr, g_tx_o_crkey, g_tx_o_dens, g_tx_o_init, g_tx_o_init2, g_tx_o_flcur;
static volatile LONG g_tx_mask = 0;     /* ticked styles, bit s = TX_SETS[s]; 0 = only the picked icon's style */
static volatile LONG g_tx_pick = -1;    /* the picked icon (flora set id), -1 = none (the skin) */
static volatile LONG g_tx_pend_on = 0, g_tx_pend_mask = 0;   /* the dialog's boxes on OK (sc3resize), or sc3mp's apply */
static volatile LONG g_tx_copies = -1;  /* the tree_mix copies resolve: -1 unknown, 0 no, 1 yes */
static volatile LONG g_tx_nnew[TX_NSETS + 1], g_tx_nkeep, g_tx_nswap, g_tx_nfail;
/* per-thread context of one SetFloraDensity / load (the sim thread and the UI thread both plant trees) */
static DWORD g_tx_ctx_tid;  static int g_tx_ctx_style;       /* -1 = stock id */
static DWORD g_tx_want_tid; static int g_tx_want_style;
static DWORD g_tx_load_tid; static BYTE *g_tx_list; static DWORD g_tx_list_n, g_tx_list_pos, g_tx_list_bad;

static int tx_index(DWORD set) { int i; for (i = 0; i < TX_NSETS; i++) if (TX_SETS[i] == set) return i; return -1; }
static int tx_copy_style(DWORD inst, DWORD *base) {           /* copy id -> style, -1 = a stock id */
    DWORD s = inst / TX_SPAN;
    if (s < 1 || s > TX_NSETS) { if (base) *base = inst; return -1; }
    if (base) *base = inst % TX_SPAN;
    return (int)s - 1;
}
static BYTE *tx_scheme(void) { return sp_scheme(); }
static DWORD tx_skin(void) {           /* scheme +0x34 flora loaded, +0x2c the set (GetCurrentFloraSet 0x100054c0) */
    BYTE *s = tx_scheme();
    return (s && s[0x34]) ? *(DWORD *)(s + 0x2c) : 0;
}
static DWORD tx_effective(int *skin_style) {   /* the styles new trees use */
    int si = tx_index(tx_skin());
    DWORD m = (DWORD)g_tx_mask;
    if (skin_style) *skin_style = si;
    if (!m) {
        int pi = g_tx_pick >= 0 ? tx_index((DWORD)g_tx_pick) : si;
        if (pi < 0) pi = si;
        m = pi >= 0 ? 1u << pi : 0;
    }
    return m & ((1u << TX_NSETS) - 1);
}
static DWORD tx_hash(DWORD x, DWORD z) {       /* murmur3 fmix32 of the cell: the same style on every PC */
    DWORD h = (x * 0x9E3779B1u) ^ (z * 0x85EBCA77u) ^ 0x7EE5u;
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return h;
}
static int tx_choose(DWORD x, DWORD z) {       /* a new tree's style, -1 = the stock id */
    int si, n = 0, s, pick;
    DWORD m = tx_effective(&si);
    int list[TX_NSETS];
    if (!g_tx_on || g_tx_copies == 0 || !m) return -1;
    if (si >= 0 && m == (1u << si)) return -1;                 /* only the skin's style: stock */
    for (s = 0; s < TX_NSETS; s++) if (m & (1u << s)) list[n++] = s;
    pick = list[tx_hash(x, z) % (DWORD)n];
    return pick == si ? -1 : pick;
}

/* ---- the attrib of a copy id resolves? (UI thread; the occupant attrib cache SIMGEOM 0x1001bec0 vt+0x18, as
   FUN_1001cb34 does before Init) ---- */
static int tx_copies_check(void) {
    DWORD key[3] = { TX_FTYPE, TX_FGROUP, 6 + 2 * TX_SPAN };
    void *svc, *att = NULL;
    int ok = 0;
    if (g_tx_copies >= 0) return g_tx_copies;
    if (!g_tx_geom) return 0;
    __try {
        svc = ((void *(__cdecl *)(void))(g_tx_geom + 0x1bec0))();
        if (svc && ((char (__fastcall *)(void *, void *, DWORD *, void **))(*(DWORD **)svc)[0x18 / 4])(svc, NULL, key, &att) && att) {
            ok = 1;
            ((void (__fastcall *)(void *, void *))(*(DWORD **)att)[2])(att, NULL);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
    g_tx_copies = ok;
    logf("treemix: tree_mix copies %s (tree 6 + 200000 %s)", ok ? "installed" : "### NOT installed: new trees stay stock, no boxes",
         ok ? "resolves" : "does not resolve");
    return ok;
}

/* ---- cSC3Flora::Init(key): a copy id decodes as its base id ---- */
static void tx_decode(BYTE *obj, DWORD *key) {
    DWORD base, u, n;
    const WORD *t = (const WORD *)(g_tx_geom + 0x303c8);
    if (!key || IsBadReadPtr(key, 12) || key[0] != TX_FTYPE || key[1] != TX_FGROUP || tx_copy_style(key[2], &base) < 0) return;
    n = *(DWORD *)(g_tx_geom + 0x303c4) & 0xff;                /* 100 */
    for (u = 0; u < n; u++)
        if (t[u] == base) {                                    /* as 0x1000c93e: the first match */
            *(DWORD *)(obj + 0x10) = ((u % 20 >> 1) | ((DWORD)(BYTE)((u / 20) << 4))) << 16 | (*(DWORD *)(obj + 0x10) & 0xff00ffffu);
            return;
        }
}
static char __fastcall tx_init_occ(BYTE *occ, void *edx, DWORD *key) {     /* occupant interface (obj + 4), vt+0x18 */
    char r = ((char (__fastcall *)(void *, void *, DWORD *))g_tx_o_init)(occ, edx, key);
    if (r) tx_decode(occ - 4, key);
    return r;
}
static char __fastcall tx_init_fl(BYTE *obj, void *edx, DWORD *key) {      /* cISC3Flora interface (obj), vt+0xc */
    char r = ((char (__fastcall *)(void *, void *, DWORD *))g_tx_o_init2)(obj, edx, key);
    if (r) tx_decode(obj, key);
    return r;
}

/* ---- CreateOccupant(key) vt+0x50: the wanted style's copy id ---- */
static char __fastcall tx_crkey(BYTE *L, void *edx, DWORD *key, DWORD iid, void **out) {
    typedef char (__fastcall *F)(void *, void *, DWORD *, DWORD, void **);
    if (g_tx_want_tid == GetCurrentThreadId() && g_tx_want_style >= 0 && key && !IsBadReadPtr(key, 12) &&
        key[0] == TX_FTYPE && key[1] == TX_FGROUP && key[2] < TX_SPAN) {
        DWORD k2[3];
        char r;
        k2[0] = key[0]; k2[1] = key[1]; k2[2] = key[2] + (DWORD)(g_tx_want_style + 1) * TX_SPAN;
        r = ((F)g_tx_o_crkey)(L, edx, k2, iid, out);
        if (r) { InterlockedIncrement(&g_tx_nswap); return r; }
        if (InterlockedIncrement(&g_tx_nfail) <= 3)
            logf("### treemix: tree %lu (style %d) did not create, planted the stock id", k2[2], g_tx_want_style);
        if (g_tx_copies < 0) g_tx_copies = 0;                  /* the package is not installed: stop trying */
    }
    return ((F)g_tx_o_crkey)(L, edx, key, iid, out);
}

/* ---- CreateOccupant(type, density) vt+0x48: the style of this tree ---- */
static char __fastcall tx_create(BYTE *L, void *edx, int type, int dens, DWORD iid, void **out) {
    typedef char (__fastcall *F)(void *, void *, int, int, DWORD, void **);
    DWORD tid = GetCurrentThreadId(), ow = g_tx_want_tid;
    int st = -1, have = 0, os = g_tx_want_style;
    char r;
    if (g_tx_load_tid == tid && g_tx_list) {                  /* a load: the saved style of the next tree */
        if (g_tx_list_pos < g_tx_list_n) {
            BYTE b = g_tx_list[g_tx_list_pos >> 1];
            int nib = (g_tx_list_pos & 1) ? (b >> 4) : (b & 15);
            st = nib ? nib - 1 : -1;
            if (st >= TX_NSETS) st = -1;
        } else g_tx_list_bad++;
        g_tx_list_pos++;
        have = 1;
    } else if (g_tx_ctx_tid == tid) { st = g_tx_ctx_style; have = 1; }
    if (!have || st < 0 || g_tx_copies == 0) return ((F)g_tx_o_cr)(L, edx, type, dens, iid, out);
    g_tx_want_tid = tid; g_tx_want_style = st;
    r = ((F)g_tx_o_cr)(L, edx, type, dens, iid, out);
    g_tx_want_tid = ow; g_tx_want_style = os;
    return r;
}

/* ---- SetFloraDensity(coord, density) vt+0x6c: the cell, and the style of the tree it replaces ---- */
static int tx_occ_style(void *occ, int *flora) {   /* -> style of a flora occupant, -1 stock id; *flora = it is a tree */
    void *att;
    DWORD *k;
    *flora = 0;
    if (!occ) return -1;
    if (((BYTE (__fastcall *)(void *, void *))(*(DWORD **)occ)[0x54 / 4])(occ, NULL) != 5) return -1;   /* MajorType */
    *flora = 1;
    att = ((void *(__fastcall *)(void *, void *))(*(DWORD **)occ)[0x80 / 4])(occ, NULL);              /* GetAttribData */
    if (!att || IsBadReadPtr(att, 4)) return -1;
    k = ((DWORD *(__fastcall *)(void *, void *))(*(DWORD **)att)[0x14 / 4])(att, NULL);               /* Key */
    if (!k || IsBadReadPtr(k, 12) || k[0] != TX_FTYPE || k[1] != TX_FGROUP) return -1;
    return tx_copy_style(k[2], NULL);
}
static char __fastcall tx_dens(BYTE *L, void *edx, int *coord, DWORD dens) {
    typedef char (__fastcall *F)(void *, void *, int *, DWORD);
    DWORD tid = GetCurrentThreadId(), otid = g_tx_ctx_tid;
    int ost = g_tx_ctx_style, st = -1, flora = 0;
    char r;
    if (!g_tx_on || g_tx_copies == 0 || !coord || IsBadReadPtr(coord, 12)) return ((F)g_tx_o_dens)(L, edx, coord, dens);
    __try {
        BYTE *mgr = *(BYTE **)(L + 0x20);
        void *occ = NULL;
        if (mgr && ((char (__fastcall *)(void *, void *, int *, void **))(*(DWORD **)mgr)[0x78 / 4])(mgr, NULL, coord, &occ) && occ) {
            st = tx_occ_style(occ, &flora);                     /* GetOccupant: the tree it replaces keeps its style */
            ((void (__fastcall *)(void *, void *))(*(DWORD **)occ)[2])(occ, NULL);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { flora = 0; st = -1; }
    if (flora) InterlockedIncrement(&g_tx_nkeep);
    else { st = tx_choose((DWORD)coord[0] >> 8, (DWORD)coord[1] >> 8); InterlockedIncrement(&g_tx_nnew[st + 1]); }
    g_tx_ctx_tid = tid; g_tx_ctx_style = st;
    r = ((F)g_tx_o_dens)(L, edx, coord, dens);
    g_tx_ctx_tid = otid; g_tx_ctx_style = ost;
    return r;
}

/* ---- the save record ---- */
typedef struct { void *vt; LONG ref; } TX_TEST;   /* the stock cSC3OccTestFlora (vtable 0x10029a94: Test = MajorType 5) */
static char tx_put(void *st, DWORD v) { return ((char (__fastcall *)(void *, void *, DWORD))(*(DWORD **)st)[0x88 / 4])(st, NULL, v); }
static char tx_get(void *st, DWORD *v) { return ((char (__fastcall *)(void *, void *, DWORD *))(*(DWORD **)st)[0x38 / 4])(st, NULL, v); }
/* every tree's style in the loader's order: cells x outer, z inner, the cells whose saved byte (SubTypeInfo) is not 0;
   the last tree the iterator reports for a cell wins, as in the stock save (0x1000beec). Returns the tree count. */
static DWORD tx_collect(BYTE *L, void *city, BYTE **outlist, DWORD *nstyled) {
    DWORD w, h, x, z, n = 0, i;
    BYTE *sub, *nib, *list;
    BYTE *mgr = *(BYTE **)(L + 0x20);
    void *it = NULL, *o;
    TX_TEST test;
    *outlist = NULL; *nstyled = 0;
    w = ((DWORD (__fastcall *)(void *, void *))(*(DWORD **)city)[0xcc / 4])(city, NULL);
    h = ((DWORD (__fastcall *)(void *, void *))(*(DWORD **)city)[0xd0 / 4])(city, NULL);
    if (!w || !h || w > 4096 || h > 4096 || !mgr) return 0;
    sub = (BYTE *)calloc((size_t)w * h, 2);
    if (!sub) return 0;
    nib = sub + (size_t)w * h;
    test.vt = g_tx_geom + 0x29a94; test.ref = 0x40000000;
    if (((char (__fastcall *)(void *, void *, void **, void *, void *))(*(DWORD **)mgr)[0x74 / 4])(mgr, NULL, &it, NULL, &test) && it) {
        for (o = ((void *(__fastcall *)(void *, void *))(*(DWORD **)it)[0x14 / 4])(it, NULL); o;
             o = ((void *(__fastcall *)(void *, void *))(*(DWORD **)it)[0x1c / 4])(it, NULL)) {
            DWORD cx = 0, cz = 0;
            int fl, s;
            ((void (__fastcall *)(void *, void *, DWORD *, DWORD *))(*(DWORD **)o)[0xbc / 4])(o, NULL, &cx, &cz);
            if (cx >= w || cz >= h) continue;
            sub[cx * h + cz] = ((BYTE (__fastcall *)(void *, void *))(*(DWORD **)o)[0x58 / 4])(o, NULL);
            s = tx_occ_style(o, &fl);
            nib[cx * h + cz] = (BYTE)(s >= 0 ? s + 1 : 0);
        }
        ((void (__fastcall *)(void *, void *))(*(DWORD **)it)[0x10 / 4])(it, NULL);
        ((void (__fastcall *)(void *, void *))(*(DWORD **)it)[2])(it, NULL);
    }
    for (i = 0; i < w * h; i++) n += sub[i] != 0;
    list = (BYTE *)calloc(n / 2 + 1, 1);
    if (list) {
        DWORD k = 0;
        for (x = 0; x < w; x++) for (z = 0; z < h; z++) {
            DWORD c = x * h + z;
            if (!sub[c]) continue;
            if (nib[c]) { list[k >> 1] |= (BYTE)(nib[c] << ((k & 1) * 4)); (*nstyled)++; }
            k++;
        }
    }
    free(sub);
    *outlist = list;
    return list ? n : 0;
}
static int tx_rec_write(void *seg, BYTE *list, DWORD n) {
    DWORD key[3] = { 0x0525A6B9, 0x4525A6E2, TX_INST }, m = (DWORD)g_tx_mask, i, nk = 0;
    void *rec = NULL, *st = NULL;
    int ok = 0;
    if (!seg || IsBadReadPtr(seg, 4)) return 0;
    if (!((SP_V2)(*(DWORD **)seg)[0x30 / 4])(seg, NULL, key, &rec) || !rec) return 0;
    if (((SP_V2)(*(DWORD **)rec)[0])(rec, NULL, (void *)0x199627, &st) && st) {
        for (i = 0; i < TX_NSETS; i++) nk += (m >> i) & 1;
        ok = tx_put(st, TX_MAGIC) && tx_put(st, TX_VER) && tx_put(st, g_tx_pick >= 0 ? 1 : 0) &&
             tx_put(st, g_tx_pick >= 0 ? (DWORD)g_tx_pick : 0) && tx_put(st, nk);
        for (i = 0; ok && i < TX_NSETS; i++) if ((m >> i) & 1) ok = tx_put(st, TX_SETS[i]);
        if (ok) ok = tx_put(st, n);
        for (i = 0; ok && i < (n + 7) / 8; i++) {               /* 8 trees per value, 4 bits each, first tree lowest */
            DWORD v = 0, j;
            for (j = 0; j < 4; j++) { DWORD b = i * 4 + j; if (b < (n + 1) / 2) v |= (DWORD)list[b] << (8 * j); }
            ok = tx_put(st, v);
        }
        ((void (__fastcall *)(void *, void *))(*(DWORD **)st)[2])(st, NULL);
    }
    ((SP_V1)(*(DWORD **)seg)[0x24 / 4])(seg, NULL, &rec);
    return ok;
}
/* -> 1 when the record was read; mask / pick / list (malloc'd) / n */
static int tx_rec_read(void *seg, DWORD *mask, LONG *pick, BYTE **list, DWORD *n, int *unknown) {
    DWORD key[3] = { 0x0525A6B9, 0x4525A6E2, TX_INST }, v[5], i, nk, k, cnt = 0;
    void *rec = NULL, *st = NULL;
    int ok = 0;
    *mask = 0; *pick = -1; *list = NULL; *n = 0; *unknown = 0;
    if (!seg || IsBadReadPtr(seg, 4)) return 0;
    if (!((SP_V2)(*(DWORD **)seg)[0x20 / 4])(seg, NULL, key, &rec) || !rec) return 0;
    if (((SP_V2)(*(DWORD **)rec)[0])(rec, NULL, (void *)0x199627, &st) && st) {
        for (ok = 1, i = 0; i < 5 && ok; i++) ok = tx_get(st, &v[i]) != 0;
        ok = ok && v[0] == TX_MAGIC && v[1] >= 1 && v[4] <= 64;
        if (ok) { *pick = v[2] ? (LONG)v[3] : -1; nk = v[4]; }
        for (i = 0; ok && i < nk; i++) {
            int x;
            ok = tx_get(st, &k) != 0;
            if (ok) { x = tx_index(k); if (x >= 0) *mask |= 1u << x; else (*unknown)++; }
        }
        if (ok && tx_get(st, &cnt) && cnt && cnt <= 64u * 1024 * 1024) {
            BYTE *l = (BYTE *)calloc(cnt / 2 + 4, 1);
            if (l) {
                for (i = 0; i < (cnt + 7) / 8; i++) {
                    DWORD val, j;
                    if (!tx_get(st, &val)) { free(l); l = NULL; cnt = 0; break; }
                    for (j = 0; j < 4; j++) l[i * 4 + j] = (BYTE)(val >> (8 * j));
                }
                *list = l; *n = l ? cnt : 0;
            }
        }
        ((void (__fastcall *)(void *, void *))(*(DWORD **)st)[2])(st, NULL);
    }
    ((SP_V1)(*(DWORD **)seg)[0x24 / 4])(seg, NULL, &rec);
    return ok;
}
static char __fastcall tx_save(BYTE *L, void *edx, void *city, void *seg) {     /* layer vt+0x28 Save(city, segment) */
    char r = ((char (__fastcall *)(void *, void *, void *, void *))g_tx_o_save)(L, edx, city, seg);
    if (r && g_tx_on) {
        BYTE *list = NULL;
        DWORD n = 0, ns = 0;
        int ok;
        __try { n = tx_collect(L, city, &list, &ns); } __except (EXCEPTION_EXECUTE_HANDLER) { n = 0; list = NULL; }
        ok = tx_rec_write(seg, list, list ? n : 0);
        logf("treemix: save: styles %02lX (picked icon %08lX%s, skin %08lX), %lu tree(s), %lu of them in a mixed style: %s",
             (DWORD)g_tx_mask, (DWORD)g_tx_pick, g_tx_pick >= 0 ? "" : " none", tx_skin(), n, ns, ok ? "written" : "### NOT written");
        free(list);
    }
    return r;
}
static char __fastcall tx_load(BYTE *L, void *edx, void *city, void *seg) {     /* layer vt+0x1c Init(city, segment) */
    typedef char (__fastcall *F)(void *, void *, void *, void *);
    DWORD m = 0, n = 0;
    LONG pick = -1;
    BYTE *list = NULL;
    int unk = 0, have;
    char r;
    if (!g_tx_on) return ((F)g_tx_o_load)(L, edx, city, seg);
    have = tx_rec_read(seg, &m, &pick, &list, &n, &unk);
    g_tx_mask = (LONG)m; g_tx_pick = pick;
    g_tx_list = list; g_tx_list_n = n; g_tx_list_pos = 0; g_tx_list_bad = 0;
    g_tx_load_tid = GetCurrentThreadId();
    r = ((F)g_tx_o_load)(L, edx, city, seg);
    g_tx_load_tid = 0;
    logf("treemix: load: %s, styles %02lX, picked icon %08lX%s%s; %lu tree(s) planted from the loader, %lu saved style(s)%s",
         have ? "the city has tree styles" : "no tree styles (stock trees, the city's own style)", m, (DWORD)pick,
         pick >= 0 ? "" : " (none)", unk ? " ### some saved styles are not installed here" : "", g_tx_list_pos, n,
         (have && list && g_tx_list_pos != n) ? " ### COUNT MISMATCH: trees past it got the stock look" : "");
    g_tx_list = NULL; g_tx_list_n = 0;
    free(list);
    return r;
}

/* ---- the scheme (called from STYLEPICK's SetCityScheme hook): City Properties keeps the tree skin ----
   kind: 0 load / other, 1 City Properties (dialog or sc3mp apply), 2 New City (dialog). Returns the flora to pass. */
static DWORD tx_scheme_call(BYTE *self, DWORD flora, int kind) {
    DWORD skin = self[0x34] ? *(DWORD *)(self + 0x2c) : 0, pass = flora;
    LONG pm;
    if (!g_tx_on || kind == 0) return flora;
    tx_copies_check();
    pm = InterlockedExchange(&g_tx_pend_on, 0);
    g_tx_pick = (LONG)flora;
    g_tx_mask = pm ? g_tx_pend_mask & ((1 << TX_NSETS) - 1) : 0;
    if (kind == 1) pass = skin;                                   /* no re-skin: standing trees keep their look */
    logf("treemix: SetCityScheme from %s: picked icon %08lX, skin %08lX -> %08lX, styles %02lX%s", kind == 1 ? "City Properties" : "New City",
         flora, skin, pass, (DWORD)g_tx_mask, g_tx_mask ? "" : " (none ticked: the picked icon's style)");
    return pass;
}
static void tx_city_reset(void) { g_tx_mask = 0; g_tx_pick = -1; }   /* a city load starts stock (STYLEPICK sp_load) */
/* GetCurrentFloraSet scheme vt+0x48: the dialog (SIMUI ctor 0x1005b6f4, mode 0) shows the picked icon */
static char __fastcall tx_flcur(BYTE *self, void *edx, DWORD *out) {
    DWORD ra = (DWORD)_ReturnAddress();
    char r = ((char (__fastcall *)(void *, void *, DWORD *))g_tx_o_flcur)(self, edx, out);
    if (g_tx_on && g_tx_pick >= 0 && g_sp_ui && ra >= (DWORD)g_sp_ui + 0x5b6f4 && ra < (DWORD)g_sp_ui + 0x5b96d && out) {
        *out = (DWORD)g_tx_pick;
        r = 1;
    }
    return r;
}

/* ---- exports: sc3resize TREEBOX (the boxes under the Trees icons) and sc3mp (City Properties record) ---- */
/* the dialog's icons, in its order (scheme vt+0x54 GetFloraSetIds), and which are ticked. Returns the icon count, 0 = no
   boxes (TREEMIX off or the tree_mix package missing). newcity: the defaults (none ticked). */
__declspec(dllexport) int __cdecl sc3netmod_trees_dialog(int newcity, DWORD *ids, int cap, DWORD *ticked) {
    BYTE *s = tx_scheme();
    DWORD n = 0, m, i;
    if (ticked) *ticked = 0;
    if (!g_tx_on || !s || !tx_copies_check() || !ids || cap <= 0) return 0;
    __try { ((void (__fastcall *)(void *, void *, DWORD *, DWORD, DWORD *))(*(DWORD **)s)[0x54 / 4])(s, NULL, ids, (DWORD)cap, &n); }
    __except (EXCEPTION_EXECUTE_HANDLER) { n = 0; }
    m = newcity ? 0 : (DWORD)g_tx_mask;
    for (i = 0; i < n; i++) { int x = tx_index(ids[i]); if (x >= 0 && ((m >> x) & 1) && ticked) *ticked |= 1u << i; }
    return (int)n;
}
/* OK: the ticked icons' flora set ids (n = 0: none ticked). Applied by the SetCityScheme that follows. */
__declspec(dllexport) void __cdecl sc3netmod_trees_pending(const DWORD *ids, int n) {
    DWORD m = 0;
    int i;
    for (i = 0; ids && i < n; i++) { int x = tx_index(ids[i]); if (x >= 0) m |= 1u << x; }
    g_tx_pend_mask = (LONG)m;
    InterlockedExchange(&g_tx_pend_on, 1);
}
/* the first Trees icon's window id: E558C351 + GetNumLandScapes (scheme vt+0x28), as SIMUI 0x1005da98 numbers them */
__declspec(dllexport) DWORD __cdecl sc3netmod_trees_icon_base(void) {
    BYTE *s = tx_scheme();
    DWORD n = 5;
    if (s) __try { n = ((DWORD (__fastcall *)(void *, void *))(*(DWORD **)s)[0x28 / 4])(s, NULL); } __except (EXCEPTION_EXECUTE_HANDLER) { n = 5; }
    return 0xE558C351u + n;
}
/* sc3mp join manifest: 1 = this PC plants the tree_mix copies (TREEMIX on and the package installed) */
__declspec(dllexport) int __cdecl sc3netmod_trees_active(void) { return g_tx_on && tx_copies_check(); }
/* sc3mp: take the dialog's boxes for the record (-1 = none pending, else the count of keys) */
__declspec(dllexport) int __cdecl sc3netmod_trees_take_pending_keys(DWORD *keys, int cap) {
    DWORD m;
    int i, n = 0;
    if (!InterlockedExchange(&g_tx_pend_on, 0)) return -1;
    m = (DWORD)g_tx_pend_mask;
    for (i = 0; i < TX_NSETS; i++) if ((m >> i) & 1) { if (keys && n < cap) keys[n] = TX_SETS[i]; n++; }
    return n;
}
/* other mods / tests: the city's tree styles. *ticked = flora set ids, returns the count (-1 = TREEMIX off) */
__declspec(dllexport) int __cdecl sc3_trees_get(DWORD *ticked, int cap, DWORD *picked) {
    DWORD m = (DWORD)g_tx_mask;
    int i, n = 0;
    if (!g_tx_on) return -1;
    if (picked) *picked = g_tx_pick >= 0 ? (DWORD)g_tx_pick : tx_skin();
    for (i = 0; i < TX_NSETS; i++) if ((m >> i) & 1) { if (ticked && n < cap) ticked[n] = TX_SETS[i]; n++; }
    return n;
}

/* ---- arming (from stylepick_thread, after STYLEPICK is in) ---- */
static int tx_arm(BYTE *geom) {
    BYTE *L = geom + 0x29abc, *O = geom + 0x29bcc, *FL = geom + 0x29ba4;
    int a, b, c, d, e, f, g, h;
    g_tx_geom = geom;
    if (env_off("SC3NETMOD_TREEMIX")) { logf("treemix: OFF (SC3NETMOD_TREEMIX=0): stock trees"); return 0; }
    if (*(DWORD *)(geom + 0x303c4) != 100) { logf("### treemix: SIMGEOM tree table count differs - OFF"); return 0; }
    g_tx_o_cr = (DWORD)geom + 0xc882; g_tx_o_crkey = (DWORD)geom + 0xc767; g_tx_o_dens = (DWORD)geom + 0xc250;
    g_tx_o_load = (DWORD)geom + 0xbc49; g_tx_o_save = (DWORD)geom + 0xbeec;
    g_tx_o_init = (DWORD)geom + 0xccfe; g_tx_o_init2 = (DWORD)geom + 0xc93e;
    a = sp_vt_swap((DWORD *)(L + 0x50), (void *)tx_crkey, (DWORD)geom + 0xc767, &g_tx_o_crkey);
    b = sp_vt_swap((DWORD *)(O + 0x18), (void *)tx_init_occ, (DWORD)geom + 0xccfe, &g_tx_o_init);
    c = sp_vt_swap((DWORD *)(FL + 0xc), (void *)tx_init_fl, (DWORD)geom + 0xc93e, &g_tx_o_init2);
    d = sp_vt_swap((DWORD *)(L + 0x48), (void *)tx_create, (DWORD)geom + 0xc882, &g_tx_o_cr);
    e = sp_vt_swap((DWORD *)(L + 0x6c), (void *)tx_dens, (DWORD)geom + 0xc250, &g_tx_o_dens);
    f = sp_vt_swap((DWORD *)(L + 0x1c), (void *)tx_load, (DWORD)geom + 0xbc49, &g_tx_o_load);
    g = sp_vt_swap((DWORD *)(L + 0x28), (void *)tx_save, (DWORD)geom + 0xbeec, &g_tx_o_save);
    h = sp_vt_swap((DWORD *)(g_sp_init + 0x2f528 + 0x48), (void *)tx_flcur, (DWORD)g_sp_init + 0x54c0, &g_tx_o_flcur);
    if (!(a && b && c && d && e && f && g && h)) {
        if (h) InterlockedExchange((volatile LONG *)(g_sp_init + 0x2f528 + 0x48), (LONG)g_tx_o_flcur);
        if (g) InterlockedExchange((volatile LONG *)(L + 0x28), (LONG)g_tx_o_save);
        if (f) InterlockedExchange((volatile LONG *)(L + 0x1c), (LONG)g_tx_o_load);
        if (e) InterlockedExchange((volatile LONG *)(L + 0x6c), (LONG)g_tx_o_dens);
        if (d) InterlockedExchange((volatile LONG *)(L + 0x48), (LONG)g_tx_o_cr);
        if (c) InterlockedExchange((volatile LONG *)(FL + 0xc), (LONG)g_tx_o_init2);
        if (b) InterlockedExchange((volatile LONG *)(O + 0x18), (LONG)g_tx_o_init);
        if (a) InterlockedExchange((volatile LONG *)(L + 0x50), (LONG)g_tx_o_crkey);
        logf("### treemix: vtable slots do not match the shipped bytes (%d%d%d%d%d%d%d%d): TREEMIX OFF, stock trees", a, b, c, d, e, f, g, h);
        return 0;
    }
    g_tx_on = 1;
    logf("treemix: ON (tree styles mix: the boxes under the Trees icons pick what new trees are, City Properties does not "
         "re-skin trees; SC3NETMOD_TREEMIX=0 = stock). Hooks: SIMGEOM flora layer vt+0x1c/0x28/0x48/0x50/0x6c, flora Init, "
         "scheme vt+0x48");
    return 1;
}
static void tx_stats(void) {
    static LONG last;
    LONG t = g_tx_nnew[0] + g_tx_nnew[1] + g_tx_nnew[2] + g_tx_nnew[3] + g_tx_nnew[4] + g_tx_nnew[5] + g_tx_nkeep;
    if (!g_tx_on || t == last) return;
    last = t;
    logf("treemix: stats: new trees stock %ld, base %ld, NW %ld, jungle %ld, desert %ld, black forest %ld; re-created kept %ld; "
         "copy ids planted %ld, failed %ld; styles %02lX, skin %08lX",
         g_tx_nnew[0], g_tx_nnew[1], g_tx_nnew[2], g_tx_nnew[3], g_tx_nnew[4], g_tx_nnew[5], g_tx_nkeep, g_tx_nswap, g_tx_nfail,
         (DWORD)g_tx_mask, tx_skin());
}
