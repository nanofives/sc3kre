/* sc3netmod_bridgepick.c - BRIDGEPICK block of sc3netmod.dll (stream bridgepick, round 2026-12-09, owner item 6:
 * "si al construir un puente la longitud permite varios tipos que al elegir si o no el panel muestre que tipo de
 * puentes hay disponibles"). #included by sc3netmod.c after sc3netmod_forcerows.c; watcher() calls bridgepick_install(m)
 * after forcebridge_install(m). Evidence: verify/bridgepick/RESULTS.md, re/analysis/BRIDGE_TYPES.md 2 and 7.
 *
 * The stock pick and question, SIMNTWRK FUN_1000122a (manager vt+0x144) [CONFIRMED @ disassembly 0x100013f9..0x10001640]:
 *   after the span walk, [ebp-0x24] = L = the span's water cell count (local_28), byte [ebp+0xf] = its axis (0 x, 1 z),
 *   [ebp+0x10] = netType. The loop 0x10001468..0x100014b6 walks the Bridges vector (records {count, axis, minLen, nA, A..,
 *   nB, B.., nC, C.., nD, D.., nE, E..}, values id << 8 | state) and stops at the FIRST record whose axis matches and whose
 *   minLen <= L: ESI = that record + 3 dwords, byte [ebp-0xe] = 1 (found). Then the price budget vt+0x54(0x3e82) x L
 *   (0x100014b8..0x100014d0, the same for every record), the funds test, and the question
 *   0x100014fc `call dword ptr [eax+0x140]` (manager vt+0x140, thiscall (msg 0x28b, or 0x2d2 for power, price) ret 8).
 *   After a Yes, 0x1000153c.. copies the record's five lists from ESI into locals (A [ebp-0xfc], B [ebp-0xd4], C
 *   [ebp-0x160], D [ebp-0x10c], E [ebp-0xe4]) and lays the span from those copies only (k, ac at 0x10001621..). So the
 *   record that reaches the builder is the one ESI points at when the question returns.
 *
 * BRIDGEPICK: the 6-byte call at 0x100014fc becomes `call bp_q_thunk; nop`. For msg 0x28b, road (1) or rail (2), outside a
 * multiplayer session, when no forced bridge over another network is pending (forcebridge UNDER planned its crossing for
 * the stock pick): the candidates are every record of the game's own Bridges vector (DAT_100323b0 road, DAT_100323b8 rail:
 * the installed looks) and every stock record (the shipped ROAD / RAIL_GRND_Bridges.txt, kept below), with the span's axis
 * and minLen <= L (the game's own rule), the same content listed once. With 2 or more, sc3resize's chooser window
 * (sc3resize_bridgepick.c, export sc3resize_bridgepick_ask) replaces the stock question: names, pictures, price, the stock
 * pick first selected; Yes -> ESI = the picked record + 3 and answer 1, No -> 0 (as the stock No: nothing built). With one
 * candidate, or without the window: the stock question through the vtable (roadmenu's ONEASK and sc3mp's apply answers as
 * before).
 * Multi-row drags (roadmenu, sc3_force_bridge_batch(1) .. (0), forcebridge.c calls bp_batch): one window for the drag; later
 * rows take the same look (the same family or package, on their own axis record) if it fits their span, else their stock
 * pick, and the same Yes / No. When the first row's question went through the vtable, every row does.
 * Multiplayer (stream mpforce 2026-12-09, was "never shown in a session"): sc3mp swallows the drag at the Apply and
 * applies it at a boundary on every PC, where no window may open. So the recording PC asks BEFORE the drag is sent:
 * sc3mp_cmd.c h_net calls sc3_bridgepick_mp_ask (below) with the drag's cells; it predicts the span the builder will
 * find (forced: the drag minus 4 cells each end; stock: the first run of water cells followed by a dry one), lists the
 * same candidates as bp_question, opens the window when 2+ fit, and returns the look key + this PC's price factor, which
 * the record carries. At apply bp_question lays that look on every PC when it is among the span's candidates, else the
 * game's own pick at the stock price (a wrong prediction costs the pick, never the lockstep). No = nothing recorded.
 * Saves: the pieces are the game's own or a package's variants, saved as their base as before. A picked stock family whose
 * record a package deleted builds stock pieces, which every game loads.
 * Off: SC3NETMOD_BRIDGEPICK=0 (sc3mods.ini [env], the "Activar mods" row): no window, the stock pick (the call stays
 * patched while BRIDGEPRICE is on, for the price only; both off: not patched).
 * BRIDGEPRICE (stream bridgeprice 12-09, sc3netmod_bridgeprice.c): each candidate's own price, the laid record's price into
 * [ebp-0x94] (the amount the caller FUN_10014a23 withdraws at 0x100151bc) and into the question.
 * Tests: SC3NETMOD_BRIDGEPICK_AUTO=<n>: no window, Yes with candidate n (1 = the first row of the list); _AUTO=-1: No.
 *        SC3NETMOD_BRIDGEPICK_ALL=1: also list records whose minLen is above L (to measure what the builder lays). */

#define BP_SITE     0x14fc
#define BP_MAXC     24
#define BP_VEC_ROAD 0x323b0
#define BP_VEC_RAIL 0x323b8

/* the shipped Bridges records (Apps\Res\TilingRules\ROAD_GRND_Bridges.txt / RAIL_GRND_Bridges.txt of the GOG 2.0.949
   install, SHA-256 d0886ecb.. / 4580ec9a..; generated from the files, not typed). Order: long suspension x / z (minLen 18),
   suspension (10), arch (6), plain girder (1). */
static const DWORD k_bp_road[140] = {
    21, 0, 18, 1, 4113154, 1, 2884096, 9, 2893826, 2893570, 2893314, 2893058, 2892802, 2893056, 2893312, 2893568, 2893824, 1, 2884096, 1, 4113152,
    21, 1, 18, 1, 4113922, 1, 4108288, 9, 4109568, 4109312, 4109056, 4108800, 4108544, 4108802, 4109058, 4109314, 4109570, 1, 4108290, 1, 4113920,
    17, 0, 10, 1, 4621058, 1, 22528, 5, 2884608, 2884864, 21248, 20992, 20736, 1, 22528, 1, 4621056,
    17, 1, 10, 1, 4620802, 1, 2885376, 5, 2885120, 2885632, 2886400, 2886144, 2885888, 1, 2885376, 1, 4620800,
    18, 0, 6, 1, 4621314, 1, 4625664, 6, 4625152, 4624640, 4624128, 4623616, 4623104, 4622592, 1, 4625664, 1, 4621312,
    18, 1, 6, 1, 4621570, 1, 4625920, 6, 4622848, 4623360, 4623872, 4624384, 4624896, 4625408, 1, 4625920, 1, 4621568,
    14, 0, 1, 1, 4621058, 1, 22528, 2, 22272, 22528, 1, 22528, 1, 4621056,
    14, 1, 1, 1, 4620802, 1, 2885376, 2, 2885376, 2883840, 1, 2885376, 1, 4620800,
};
static const DWORD k_bp_rail[28] = {
    14, 0, 1, 1, 15106, 1, 4096512, 2, 23040, 4096512, 1, 4096512, 1, 15104,
    14, 1, 1, 1, 15362, 1, 4096768, 2, 4096768, 23296, 1, 4096768, 1, 15360,
};

/* what the chooser window gets (sc3resize_bridgepick.c keeps the same layout) */
typedef struct { const char *name; const char *thumb; LONG price; int minlen; int dflt; } SC3BP_ITEM;
typedef int (__cdecl *SC3BP_ASK)(int net, int cells, const SC3BP_ITEM *items, int n, int *pick);

typedef struct {
    const DWORD *rec;
    DWORD key;               /* look identity across the two axes: 0x100 + stock family, 0x200 + package, 0x400 + index */
    int minlen, dflt;
    LONG price;              /* BRIDGEPRICE: this type's price (the stock price x its factor) */
    char name[80];
    char look[64];           /* the picture / price name: stock_long .. stock_rail or the netpack name ("" unknown) */
    char thumb[MAX_PATH];
} BP_CAND;

static DWORD g_bp_site_ret;
static BYTE *g_bp_m;
static int g_bp_on, g_bp_all, g_bp_auto;
static volatile LONG g_bp_n_asked, g_bp_n_stock, g_bp_n_picked, g_bp_n_other, g_bp_n_no, g_bp_n_batch;
static volatile LONG g_bp_n_mp, g_bp_n_mpask;   /* MPFORCE: session applies with a recorded type, record-time windows */
static int g_bp_bstate;      /* batch: 0 nothing asked yet, 1 the stock question was asked, 2 our window answered */
static int g_bp_bans;
static DWORD g_bp_bkey;

static void bpt_drag_end(void);   /* BPTOTAL, below */
static void bp_batch(int begin) { if (!begin) bpt_drag_end(); g_bp_bstate = 0; g_bp_bans = 0; g_bp_bkey = 0; }

/* packages that hold the Bridges looks shipped by the mods, by netpack name (mods\netmod\tables\<name>.txt) */
static const struct { const char *pkg; SC3TXT t; } k_bp_pkgs[] = {
    { "bridge_deco_lamps",        { SC3KEY("bridgepick.pkg_deco_lamps"),    "Viaducto con farolas", "Lamp-lined viaduct" } },
    { "bridge_deco_towers",       { SC3KEY("bridgepick.pkg_deco_towers"),   "Puente de piedra con torres", "Stone bridge with gate towers" } },
    { "bridge_deco_statues",      { SC3KEY("bridgepick.pkg_deco_statues"),  "Puente monumental con estatuas", "Memorial bridge with statues" } },
    { "bridge_deco_obelisks",     { SC3KEY("bridgepick.pkg_deco_obelisks"), "Puente de piedra con obeliscos", "Stone bridge with obelisks" } },
    { "bridge_mat_long_grey",     { SC3KEY("bridgepick.pkg_long_grey"),     "Colgante largo de acero gris", "Long suspension, grey steel" } },
    { "bridge_mat_long_green",    { SC3KEY("bridgepick.pkg_long_green"),    "Colgante largo de acero verde", "Long suspension, green steel" } },
    { "bridge_mat_susp_concrete", { SC3KEY("bridgepick.pkg_susp_concrete"), "Colgante con torres de hormig\xf3n", "Suspension, concrete towers" } },
    { "bridge_mat_susp_redbrick", { SC3KEY("bridgepick.pkg_susp_redbrick"), "Colgante con torres de ladrillo rojo", "Suspension, red brick towers" } },
    { "bridge_mat_arch_steel",    { SC3KEY("bridgepick.pkg_arch_steel"),    "Arco de acero gris", "Arch, grey painted steel" } },
    { "bridge_mat_arch_green",    { SC3KEY("bridgepick.pkg_arch_green"),    "Arco de hierro verde", "Arch, green painted iron" } },
    { "bridge_viaduct",           { SC3KEY("bridgepick.pkg_viaduct"),       "Viaducto bajo", "Low viaduct" } },
};
#define BP_NPKG ((int)(sizeof(k_bp_pkgs) / sizeof(k_bp_pkgs[0])))
static const SC3TXT k_bp_stock[5] = {
    { SC3KEY("bridgepick.stock_long"),  "Colgante largo (original)", "Long suspension (original)" },
    { SC3KEY("bridgepick.stock_susp"),  "Colgante (original)",       "Suspension (original)" },
    { SC3KEY("bridgepick.stock_arch"),  "Arco (original)",           "Arch (original)" },
    { SC3KEY("bridgepick.stock_plain"), "Vigas (original)",          "Girder (original)" },
    { SC3KEY("bridgepick.stock_rail"),  "Puente ferroviario (original)", "Rail bridge (original)" },
};
static const char *const k_bp_stock_thumb[5] = { "stock_long", "stock_susp", "stock_arch", "stock_plain", "stock_rail" };

/* the netpack table that declares variant id `id` ("<id> <base>" line): its file name without .txt, cached per id */
#define BP_IDCACHE 64
static struct { DWORD id; char pkg[64]; } g_bp_idc[BP_IDCACHE];
static int g_bp_nidc;
static int bp_file_has(const char *path, DWORD id) {
    FILE *f = fopen(path, "r");
    char line[128];
    int hit = 0;
    if (!f) return 0;
    while (!hit && fgets(line, sizeof(line), f)) {
        char *e;
        unsigned long v = strtoul(line, &e, 10);
        if (e != line && v == id && (*e == ' ' || *e == '\t')) hit = 1;
    }
    fclose(f);
    return hit;
}
static const char *bp_pkg_of(DWORD id) {
    char pat[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int i, pass;
    for (i = 0; i < g_bp_nidc; i++) if (g_bp_idc[i].id == id) return g_bp_idc[i].pkg[0] ? g_bp_idc[i].pkg : NULL;
    if (g_bp_nidc >= BP_IDCACHE) return NULL;
    g_bp_idc[g_bp_nidc].id = id; g_bp_idc[g_bp_nidc].pkg[0] = 0;
    for (pass = 0; pass < 2 && !g_bp_idc[g_bp_nidc].pkg[0]; pass++) {   /* bridge_*.txt first, then the rest */
        _snprintf(pat, sizeof(pat), "%smods\\netmod\\tables\\%s", g_root, pass ? "*.txt" : "bridge_*.txt");
        pat[sizeof(pat) - 1] = 0;
        h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            int n = lstrlenA(fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (pass && !_strnicmp(fd.cFileName, "bridge_", 7)) continue;
            _snprintf(path, sizeof(path), "%smods\\netmod\\tables\\%s", g_root, fd.cFileName);
            path[sizeof(path) - 1] = 0;
            if (bp_file_has(path, id)) {
                if (n > 4 && n - 4 < (int)sizeof(g_bp_idc[0].pkg)) { memcpy(g_bp_idc[g_bp_nidc].pkg, fd.cFileName, n - 4); g_bp_idc[g_bp_nidc].pkg[n - 4] = 0; }
                break;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return g_bp_idc[g_bp_nidc++].pkg[0] ? g_bp_idc[g_bp_nidc - 1].pkg : NULL;
}

/* the record's first variant piece (g_base != 0), 0 = only stock pieces */
static DWORD bp_first_variant(const DWORD *r) {
    DWORD i, n = r[0];
    const DWORD *q = r + 3, *end = r + n;
    for (i = 0; i < 5 && q < end; i++) {
        DWORD k, c = *q++;
        for (k = 0; k < c && q < end; k++, q++) { DWORD id = *q >> 8; if (id < 65536 && g_base[id]) return id; }
    }
    return 0;
}

static void bp_thumb(char *out, int cap, const char *leaf) {
    _snprintf(out, cap, "%smods\\netmod\\bridgepick\\%s.bmp", g_root, leaf);
    out[cap - 1] = 0;
    if (GetFileAttributesA(out) == INVALID_FILE_ATTRIBUTES) out[0] = 0;
}

/* name, picture and look key of record r (net 1 road, 2 rail) */
static void bp_describe(BP_CAND *c, int net, int es, int unknown_n) {
    const DWORD *st = net == 2 ? k_bp_rail : k_bp_road;
    int nst = net == 2 ? 2 : 8, i, off = 0;
    DWORD v;
    const char *pkg;
    for (i = 0; i < nst; i++) {
        if (c->rec[0] == st[off] && !memcmp(c->rec, st + off, st[off] * 4)) {
            int fam = net == 2 ? 4 : i / 2;
            c->key = 0x100 + fam;
            lstrcpynA(c->name, sc3lang_txt(es, &k_bp_stock[fam]), sizeof(c->name));
            lstrcpynA(c->look, k_bp_stock_thumb[fam], sizeof(c->look));
            bp_thumb(c->thumb, sizeof(c->thumb), k_bp_stock_thumb[fam]);
            return;
        }
        off += st[off];
    }
    v = bp_first_variant(c->rec);
    pkg = v ? bp_pkg_of(v) : NULL;
    if (pkg) {
        for (i = 0; i < BP_NPKG; i++) if (!lstrcmpiA(pkg, k_bp_pkgs[i].pkg)) break;
        c->key = 0x200 + (i < BP_NPKG ? i : 0x80 + (int)(v & 0x7f));
        if (i < BP_NPKG) lstrcpynA(c->name, sc3lang_txt(es, &k_bp_pkgs[i].t), sizeof(c->name));
        else lstrcpynA(c->name, pkg, sizeof(c->name));
        lstrcpynA(c->look, pkg, sizeof(c->look));
        bp_thumb(c->thumb, sizeof(c->thumb), pkg);
        return;
    }
    c->key = 0x400 + unknown_n;
    _snprintf(c->name, sizeof(c->name), SC3TR(es, "bridgepick.other", "Puente (tipo %d)", "Bridge (type %d)"), unknown_n + 1);
    c->name[sizeof(c->name) - 1] = 0;
    c->thumb[0] = 0;
}

/* the candidates for a span of L water cells on axis ax: the game's vector first (file order), then the stock records not
   already listed, then stable by minLen descending. *def = index of the record the game picked (ESI - 3). */
static int bp_candidates(const DWORD *vb, const DWORD *ve, const DWORD *picked, int net, int ax, int L, BP_CAND *c, int *def) {
    const DWORD *p;
    const DWORD *st = net == 2 ? k_bp_rail : k_bp_road, *ste = st + (net == 2 ? 28 : 140);
    int n = 0, i, j, es = fb_es(), unk = 0, pass;
    *def = -1;
    for (pass = 0; pass < 2; pass++) {
        const DWORD *b = pass ? st : vb, *e = pass ? ste : ve;
        for (p = b; p + 3 <= e && p[0] >= 3 && p + p[0] <= e && n < BP_MAXC; p += p[0]) {
            int dup = 0;
            if ((int)p[1] != ax || (!g_bp_all && (int)p[2] > L)) continue;
            for (j = 0; j < n && !dup; j++) dup = c[j].rec[0] == p[0] && !memcmp(c[j].rec, p, p[0] * 4);
            if (dup) continue;
            memset(&c[n], 0, sizeof(c[n]));
            c[n].rec = p; c[n].minlen = (int)p[2];
            c[n].dflt = !pass && p == picked;
            bp_describe(&c[n], net, es, unk);
            if (c[n].key >= 0x400) unk++;
            n++;
        }
    }
    for (i = 1; i < n; i++)                          /* insertion sort, stable: longest band first */
        for (j = i; j > 0 && c[j - 1].minlen < c[j].minlen; j--) { BP_CAND t = c[j]; c[j] = c[j - 1]; c[j - 1] = t; }
    for (i = 0; i < n; i++) if (c[i].dflt) *def = i;
    return n;
}

/* ========================================================================================================= BPTOTAL
 * (stream bptotal, round 2026-12-09 part 3; pendtests finding 6: the Puente window showed $11,220 and the boulevard took
 * $11,970). What a road / rail drag over water pays, from the game's own numbers [CONFIRMED @ disassembly + Frida,
 * verify/bptotal/RESULTS.md]:
 *   manager vt+0xec FUN_10014807 first calls the network's cost function (road vt+0x78 = FUN_10013e24: the drag's points
 *   with no road occupant x GetCost(0x3e80); rail vt+0x80; one per net, 0x10014820..0x100148b1) into *cost, the same
 *   function the drag tool's cost label uses (tool vt+0x4c 0x1000e6f9 -> tool+0x34), then passes that cost by value to
 *   the commit vt+0xf0 FUN_10014a23 (0x10014910). FUN_10014a23 keeps it at [ebp+0x14], asks the bridge price from vt+0x144
 *   FUN_1000122a into [ebp+0x20] (0x10014d78), adds the two (0x10014dce..0x10014dda) and withdraws the sum once
 *   (0x100151bc budget vt+0x14). So the cost label holds no bridge price (U-090: no double count), and the money taken is
 *   bridge price + drag cost. Measured: label $180, window $1,300, one WithdrawFunds of $1,480.
 *   FUN_1000122a is called with FUN_10014a23's &[ebp+0x20] as its 6th argument ([ebp+0x1c] there; forcebridge's
 *   fb_build_wrap / fb_forced pass the six arguments on unchanged), and FUN_10014a23 keeps its `this` at [ebp-0x2c]
 *   (0x10014a35). bpt_frame_cost reads the drag cost from that frame and checks the manager.
 * Multi-row drags (roadmenu Avenue / Boulevard): each row is its own commit with its own cost. roadmenu computes every
 * row's cost before row 1 with the same manager vt+0x78 on the row's points (read only) and hands the rows over
 * (sc3_bptotal_rows); a later row's bridge price is predicted with the game's walk rule (FUN_1000122a 0x100012eb: the
 * first run of water cells among the lit points, closed by a dry one; a forced row: fb_prepare's band) and the same
 * candidates / factors as the batch path below uses for it. Every later row logs predicted against real, and the end of
 * the drag logs shown against charged.
 * Shown: sc3resize's window gets the whole drag's bridge price per type and the drag cost (sc3resize_bridgepick_total);
 * the stock question (one type, the chooser off, rail) gets our text with the parts and the total as its money.
 * Multiplayer: nothing changes in a session (the stock question and numbers). Off: SC3NETMOD_BPTOTAL=0. */
#define BPT_MAXR 4
#define BPT_MAXP 2048
typedef LONG (__fastcall *PFN_BptCost)(void *bud, void *edx, DWORD what);
typedef char (__fastcall *PFN_BptW)(void *t, void *edx, int x, int z);
typedef void (__cdecl *PFN_BptTot)(const LONG *bridge, int n, LONG drag, int net, int rows);
typedef void (__cdecl *PFN_BptWhole)(int on);
static int g_bpt_on = -1;
static int g_bpt_nrows, g_bpt_cur = -1, g_bpt_rb[BPT_MAXR], g_bpt_re[BPT_MAXR];
static LONG g_bpt_cost[BPT_MAXR];
static DWORD g_bpt_pts[3 * BPT_MAXP];
static BYTE g_bpt_lit[BPT_MAXP];
static LONG g_bpt_pred[BPT_MAXR];        /* predicted bridge price per row for the type answered (-1 none) */
static BYTE g_bpt_seen[BPT_MAXR];        /* rows whose commit reached the bridge question */
static LONG g_bpt_shown = -1, g_bpt_paid; /* the total shown for the drag; bridge + drag cost the rows' commits took */
static volatile LONG g_bpt_n_shown, g_bpt_n_frame_bad, g_bpt_n_mismatch;

static int bpt_enabled(void) {
    if (g_bpt_on < 0) {
        g_bpt_on = !env_off("SC3NETMOD_BPTOTAL");
        logf("bptotal: %s", g_bpt_on ? "on (window and question show bridge + drag cost = what is withdrawn)" : "off (SC3NETMOD_BPTOTAL=0)");
    }
    return g_bpt_on;
}

/* the drag cost FUN_10014a23 holds for this commit (its [ebp+0x14]), from FUN_1000122a's frame; -1 = not found */
static LONG bpt_frame_cost(BYTE *ebp, BYTE *mgr) {
    __try {
        BYTE *pout = *(BYTE **)(ebp + 0x1c), *fr;
        if (!pout || IsBadReadPtr(pout - 0x4c, 0x70)) return -1;
        fr = pout - 0x20;
        if (*(BYTE **)(fr - 0x2c) != mgr) return -1;
        return *(LONG *)(fr + 0x14);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

/* roadmenu, before its row loop (nrows 0 = the drag is over): the rows' points {x << 8, z << 8, y}, row k = rb[k] ..
   re[k]-1, lit[i] = 1 when point i holds the tool's valid code 0x23 (what FUN_10014a23 builds), cost[k] = manager
   vt+0x78 on row k (what +0xec will hand that row's commit). Returns 1 when taken. */
__declspec(dllexport) int __cdecl sc3_bptotal_rows(int nrows, const DWORD *pts, const int *rb, const int *re,
                                                   const BYTE *lit, const LONG *cost) {
    int k, n = 0;
    g_bpt_nrows = 0; g_bpt_cur = -1;
    if (nrows <= 0 || !bpt_enabled() || sc3mp_running() || nrows > BPT_MAXR || !pts || !rb || !re || !lit || !cost) return 0;
    for (k = 0; k < nrows; k++) {
        int c = re[k] - rb[k];
        if (c < 0 || n + c > BPT_MAXP) return 0;
        memcpy(g_bpt_pts + 3 * n, pts + 3 * rb[k], 12 * c);
        memcpy(g_bpt_lit + n, lit + rb[k], c);
        g_bpt_rb[k] = n; n += c; g_bpt_re[k] = n;
        g_bpt_cost[k] = cost[k];
        g_bpt_pred[k] = -1; g_bpt_seen[k] = 0;
    }
    g_bpt_nrows = nrows;
    g_bpt_shown = -1; g_bpt_paid = 0;
    return 1;
}
/* roadmenu: row k is about to be committed */
__declspec(dllexport) void __cdecl sc3_bptotal_row(int k) { g_bpt_cur = k; }

/* the water cells the bridge walk will find on row k (0 = no bridge): forced, fb_prepare's band; else FUN_1000122a's
   walk over the lit points in order (first run of water cells, closed by a dry cell, no occupant on the water) */
static int bpt_row_span(BYTE *mgr, int k, int forced, int *ax) {
    int i, b = g_bpt_rb[k], e = g_bpt_re[k], first = -1, L = 0, sx = 1, sz = 1, m = 0;
    BYTE *terr = *(BYTE **)(mgr + 0x30);
    for (i = b; i < e; i++) if (g_bpt_lit[i]) {
        if ((int)g_bpt_pts[3 * i] != (int)g_bpt_pts[3 * b]) sx = 0;
        if ((int)g_bpt_pts[3 * i + 1] != (int)g_bpt_pts[3 * b + 1]) sz = 0;
        m++;
    }
    *ax = sz ? 0 : 1;
    if (forced) return (sx ^ sz) && m >= FB_MINCELLS ? m - 2 * FB_APPROACH : 0;
    if (!terr) return 0;
    for (i = b; i < e; i++) {
        int x, z, w;
        if (!g_bpt_lit[i]) continue;
        x = (int)g_bpt_pts[3 * i] >> 8; z = (int)g_bpt_pts[3 * i + 1] >> 8;
        w = ((PFN_BptW)VT(terr, 0xd0))(terr, 0, x, z) && ((PFN_BptW)VT(terr, 0x54))(terr, 0, x, z);
        if (w && first < 0) first = i;
        if (w && first >= 0) L++;
        if (!w && first >= 0) return L;
    }
    return 0;                                           /* no water, or the run reaches the drag's end: no bridge */
}

/* the bridge price row k will be charged when the drag's answer is look `key` (0 = each row's own stock pick), as the
   batch path of bp_question prices it: the same look if it fits the row's span, else the row's stock pick */
static LONG bpt_row_price(BYTE *mgr, int net, int k, int forced, DWORD key, LONG unit) {
    static BP_CAND c[BP_MAXC];
    const DWORD *vec, *p, *picked = NULL;
    int ax, L = bpt_row_span(mgr, k, forced, &ax), n, def, i;
    if (L <= 0) return 0;
    vec = *(const DWORD **)(g_bp_m + (net == 2 ? BP_VEC_RAIL : BP_VEC_ROAD));
    if (!vec || IsBadReadPtr(vec, 8) || !vec[0] || vec[1] <= vec[0]) return -1;
    for (p = (const DWORD *)vec[0]; p + 3 <= (const DWORD *)vec[1] && p[0] >= 3; p += p[0])
        if ((int)p[1] == ax && (int)p[2] <= L) { picked = p; break; }
    if (!picked) return 0;                              /* no record fits: the stock walk builds no bridge */
    n = bp_candidates((const DWORD *)vec[0], (const DWORD *)vec[1], picked, net, ax, L, c, &def);
    for (i = 0; i < n; i++) if (key && c[i].key == key) return bpr_price(unit * L, bpr_f100(c[i].look, c[i].minlen, net));
    if (def >= 0) return bpr_price(unit * L, bpr_f100(c[def].look, c[def].minlen, net));
    return bpr_price(unit * L, 100);
}

/* money with thousands commas, as the game's dialogs show it */
static void bpt_money(char *o, int cap, LONG v) {
    char t[24];
    int n, i, j = 0, neg = v < 0;
    _snprintf(t, sizeof(t), "%lu", (unsigned long)(neg ? -v : v));
    t[sizeof(t) - 1] = 0;
    n = lstrlenA(t);
    if (neg && j < cap - 1) o[j++] = '-';
    for (i = 0; i < n && j < cap - 2; i++) {
        o[j++] = t[i];
        if ((n - i - 1) % 3 == 0 && i < n - 1) o[j++] = ',';
    }
    o[j] = 0;
}

static const char *bpt_part(int net, int rows, int es) {
    if (net == 2) return SC3TR(es, "bptotal.part_rail", "v\xed" "a", "track");
    if (rows >= 3) return SC3TR(es, "bptotal.part_blvd", "bulevar", "boulevard");
    if (rows == 2) return SC3TR(es, "bptotal.part_avenue", "avenida", "avenue");
    return SC3TR(es, "bptotal.part_road", "calle", "road");
}

/* the drag's totals at the first question: tot[i] = candidate i's bridge price over every row still to build (this row:
   its real price), tot[BP_MAXC] = the same for the stock question (each later row its own stock pick, as the batch's
   priced path charges it), *drag = every row's drag cost (this row: the frame's). 0 = not available */
static int bpt_totals(BYTE *mgr, BYTE *ebp, int net, LONG price, int L, const BP_CAND *c, int n, LONG ask,
                      LONG *tot, LONG *drag, int *rows) {
    LONG d0 = bpt_frame_cost(ebp, mgr), unit = L > 0 ? price / L : 0, rp;
    int i, k, forced = g_fb_on != 0, batch = g_fb_batch != 0 && g_bpt_nrows >= 2 && g_bpt_cur >= 0;
    if (!bpt_enabled() || sc3mp_running()) return 0;
    if (d0 < 0) { InterlockedIncrement(&g_bpt_n_frame_bad); logf("### bptotal: drag cost not found in the commit's frame: old text"); return 0; }
    if (g_fb_batch != 0 && !batch) {                    /* rows without roadmenu's numbers (an older sc3resize): old text */
        logf("bptotal: a multi-row drag without its rows (sc3_bptotal_rows not called): old text");
        return 0;
    }
    for (i = 0; i < n; i++) tot[i] = c[i].price;
    tot[BP_MAXC] = ask;
    *drag = d0; *rows = 1;
    if (!batch) return 1;
    *rows = 0;
    for (k = 0; k < g_bpt_nrows; k++) {
        if (g_bpt_re[k] <= g_bpt_rb[k]) continue;
        (*rows)++;
        if (k == g_bpt_cur) continue;
        *drag += g_bpt_cost[k];                         /* earlier rows paid theirs already: the drag as a whole */
        if (k < g_bpt_cur) continue;
        for (i = 0; i < n; i++) if ((rp = bpt_row_price(mgr, net, k, forced, c[i].key, unit)) > 0) tot[i] += rp;
        if ((rp = bpt_row_price(mgr, net, k, forced, 0, unit)) > 0) tot[BP_MAXC] += rp;
    }
    return 1;
}

/* the answer is known: remember what the rows were predicted to cost, to check them as they build */
static void bpt_answered(BYTE *mgr, int net, DWORD key, LONG price, int L, LONG shown) {
    int k, forced = g_fb_on != 0;
    LONG unit = L > 0 ? price / L : 0;
    g_bpt_shown = shown;
    g_bpt_paid = 0;
    for (k = 0; k < g_bpt_nrows; k++) g_bpt_pred[k] = k > g_bpt_cur ? bpt_row_price(mgr, net, k, forced, key, unit) : -1;
}

/* a commit's real numbers (this row's bridge price as laid, its drag cost): add, and compare with the prediction */
static void bpt_row_real(BYTE *mgr, BYTE *ebp, LONG rp) {
    LONG d = bpt_frame_cost(ebp, mgr);
    if (g_bpt_shown < 0) return;
    g_bpt_paid += rp + (d > 0 ? d : 0);
    if (g_bpt_cur >= 0 && g_bpt_cur < BPT_MAXR) g_bpt_seen[g_bpt_cur] = 1;
    if (g_bpt_cur >= 0 && g_bpt_cur < g_bpt_nrows && g_bpt_pred[g_bpt_cur] >= 0) {
        int ok = g_bpt_pred[g_bpt_cur] == rp && (d < 0 || d == g_bpt_cost[g_bpt_cur]);
        if (!ok) InterlockedIncrement(&g_bpt_n_mismatch);
        logf("bptotal: row %d: bridge $%ld (predicted $%ld), drag $%ld (computed before row 1 $%ld)%s", g_bpt_cur + 1, rp,
             g_bpt_pred[g_bpt_cur], d, g_bpt_cost[g_bpt_cur], ok ? "" : " ### differs: the total shown was off");
    }
}

/* the stock question (no chooser) with the parts: "Bridge $A + road $B. Build it for <money>?" */
static DWORD bpt_stock_question(BYTE *mgr, DWORD msg, LONG bridge, LONG drag, int net, int rows) {
    char a[24], b[24], t[400], f[400];
    int es = ft_es();
    HMODULE rz = GetModuleHandleA("sc3resize.dll");
    PFN_BptWhole whole = rz ? (PFN_BptWhole)GetProcAddress(rz, "sc3resize_rdm_ask_whole") : NULL;
    LONG total = bridge + drag;
    DWORD r;
    bpt_money(a, sizeof(a), bridge); bpt_money(b, sizeof(b), drag);
    if (rows > 1) _snprintf(t, sizeof(t), SC3TR(es, "bptotal.ask_rows", "Puente $%s (%d filas) + %s $%s. \xbf" "Construir por %%s?",
                            "Bridge $%s (%d rows) + %s $%s. Build it for %%s?"), a, rows, bpt_part(net, rows, es), b);
    else _snprintf(t, sizeof(t), SC3TR(es, "bptotal.ask", "Puente $%s + %s $%s. \xbf" "Construir por %%s?",
                   "Bridge $%s + %s $%s. Build it for %%s?"), a, bpt_part(net, rows, es), b);
    t[sizeof(t) - 1] = 0;
    ft_fmt_money(f, sizeof(f), t, 1);
    if (rows > 1 && whole) whole(1);                    /* roadmenu: this is the whole drag's price already */
    else if (rows > 1) logf("### bptotal: sc3resize has no sc3resize_rdm_ask_whole: the question may multiply the total");
    InterlockedIncrement(&g_bpt_n_shown);
    logf("bptotal: stock question: bridge $%ld + %s $%ld = $%ld%s", bridge, bpt_part(net, rows, 0), drag, total,
         rows > 1 ? " (every row)" : "");
    r = (DWORD)(BYTE)force_span_dialog(mgr, f, total, msg);
    if (whole) whole(0);
    return r;
}

static void bpt_drag_end(void) {
    int k;
    for (k = 0; g_bpt_shown >= 0 && k < g_bpt_nrows; k++)   /* rows with no bridge: their commit took the drag cost only */
        if (!g_bpt_seen[k] && g_bpt_re[k] > g_bpt_rb[k]) g_bpt_paid += g_bpt_cost[k];
    if (g_bpt_shown >= 0)
        logf("bptotal: drag over: shown $%ld, the commits took bridge + drag $%ld%s", g_bpt_shown, g_bpt_paid,
             g_bpt_shown == g_bpt_paid ? "" : " ### differs");
    g_bpt_shown = -1;
}

typedef char (__fastcall *PFN_BpAsk)(void *mgr, void *edx, DWORD msg, LONG price);

/* the question call 0x100014fc. ebp = FUN_1000122a's frame, *esi_io = its record cursor (record + 3). al = the answer.
   BRIDGEPRICE (sc3netmod_bridgeprice.c): every candidate gets its own price (the stock price x its factor); the price of
   the record that is laid goes into [ebp-0x94] (local_98, what the caller charges) and into the question, with the
   stock funds test again for that price (no funds: the stock message 0x2e0, nothing built). */
static DWORD __stdcall bp_question(BYTE *mgr, DWORD msg, LONG price, BYTE *ebp, DWORD *esi_io) {
    static BP_CAND c[BP_MAXC];
    SC3BP_ITEM it[BP_MAXC];
    const DWORD *vec, *picked;
    int L, ax, net, n, def, i, pick = -1, r, in_batch = 0, mp, chooser;
    LONG ask = price;                                                    /* the price the stock question shows */
    LONG bt_tot[BP_MAXC + 1], bt_drag = 0;                               /* BPTOTAL: the drag's totals */
    int bt_have = 0, bt_rows = 1, bt_first = !(g_fb_batch && g_bp_bstate != 0);   /* first question of the drag */
    HMODULE rz;
    SC3BP_ASK ask_fn;
    __try {
        if (msg != 0x28b || (!g_bp_on && !g_bpr_on)) goto stock;
        net = *(int *)(ebp + 0x10);
        if ((net != 1 && net != 2) || !*(BYTE *)(ebp - 0xe)) goto stock;
        L = *(int *)(ebp - 0x24);
        ax = *(BYTE *)(ebp + 0xf);
        vec = *(const DWORD **)(g_bp_m + (net == 2 ? BP_VEC_RAIL : BP_VEC_ROAD));
        picked = (const DWORD *)*esi_io - 3;
        if (!vec || IsBadReadPtr(vec, 8) || !vec[0] || vec[1] <= vec[0] || (DWORD)picked < vec[0] || (DWORD)picked >= vec[1]) {
            logf("### bridgepick: the record cursor 0x%08lX is not inside the Bridges vector: stock question", *esi_io);
            goto stock;
        }
        mp = sc3mp_running();
        n = bp_candidates((const DWORD *)vec[0], (const DWORD *)vec[1], picked, net, ax, L, c, &def);
        for (i = 0; i < n; i++) c[i].price = bpr_price(price, bpr_f100(c[i].look, c[i].minlen, net));
        if (def >= 0) ask = c[def].price;
        else {   /* the game's pick is not among the candidates (minLen test off): price it on its own */
            BP_CAND one;
            memset(&one, 0, sizeof(one));
            one.rec = picked; one.minlen = (int)picked[2];
            bp_describe(&one, net, fb_es(), 0);
            ask = bpr_price(price, bpr_f100(one.look, one.minlen, net));
        }
        if (mp && g_fs_mp_on) {
            /* MPFORCE (stream mpforce 2026-12-09): sc3mp's apply of a recorded drag. The recording PC asked the player
               (sc3_bridgepick_mp_ask, before the drag was sent) and the record carries the look key and its price factor:
               every PC lays that look when it is among this span's candidates (the same list on every PC: same packages,
               same ground), else the game's own pick at the stock price. No window here; the question is answered yes
               through the vtable (sc3mp_cmd.c ask_answer), as every session question. */
            int j = -1;
            LONG rp;
            if (g_fs_mp_key && !(g_fb_on && g_fb_nunder > 0))
                for (i = 0; i < n; i++) if (c[i].key == g_fs_mp_key) { j = i; break; }
            if (j < 0) {
                logf("bridgepick: session apply, %d water cells, axis %d: %s: the game's pick at the stock price", L, ax,
                     !g_fs_mp_key ? "no type recorded" : (g_fb_on && g_fb_nunder > 0) ? "forced bridge over another network"
                     : "the recorded type does not fit this span");
                goto stock;
            }
            rp = bpr_price(price, g_fs_mp_f100);
            if (!bpr_can_pay(mgr, rp)) {
                InterlockedIncrement(&g_bpr_n_short);
                logf("bridgepick: session apply: %s costs $%ld, not enough funds: nothing built", c[j].name, rp);
                ((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, 0x2e0, 0);
                return 0;
            }
            *esi_io = (DWORD)(c[j].rec + 3);
            *(LONG *)(ebp - 0x94) = rp;
            InterlockedIncrement(&g_bp_n_mp);
            logf("bridgepick: session apply, %d water cells, axis %d: %s (key 0x%lX), $%ld (stock $%ld x %d.%02d)", L, ax,
                 c[j].name, g_fs_mp_key, rp, price, g_fs_mp_f100 / 100, g_fs_mp_f100 % 100);
            return (DWORD)(BYTE)((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, msg, rp);
        }
        if (g_bpr_on && !mp) InterlockedIncrement(&g_bpr_n_priced);
        chooser = g_bp_on;
        if (chooser && mp) {
            static int said;
            if (!said) { logf("bridgepick: multiplayer session: no bridge type window, the stock pick and the stock price"); said = 1; }
            chooser = 0;
        }
        if (chooser && g_fb_on && g_fb_nunder > 0) {
            logf("bridgepick: forced bridge over %d network cell(s): its crossing was planned for the stock pick, no window", g_fb_nunder);
            chooser = 0;
        }
        if (!chooser) goto priced;
        in_batch = g_fb_batch != 0;
        if (in_batch && g_bp_bstate == 1) goto priced;                       /* the first row asked the stock question */
        if (in_batch && g_bp_bstate == 2) {                                  /* a later row of a drag we answered */
            LONG rp;
            InterlockedIncrement(&g_bp_n_batch);
            if (!g_bp_bans) { logf("bridgepick: later row (%d cells): No, as the first row", L); return 0; }
            for (i = 0; i < n; i++) if (c[i].key == g_bp_bkey) break;
            if (i < n) *esi_io = (DWORD)(c[i].rec + 3);
            rp = i < n ? c[i].price : ask;
            if (!bpr_can_pay(mgr, rp)) {
                InterlockedIncrement(&g_bpr_n_short);
                logf("bridgepick: later row (%d cells): $%ld, not enough funds: nothing built on this row", L, rp);
                ((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, 0x2e0, 0);
                return 0;
            }
            *(LONG *)(ebp - 0x94) = rp;
            logf("bridgepick: later row (%d cells, axis %d): %s, $%ld", L, ax, i < n ? c[i].name : "the picked look does not fit: stock pick", rp);
            bpt_row_real(mgr, ebp, rp);                                     /* BPTOTAL: against the prediction */
            return 1;
        }
        if (n < 2 || def < 0) {
            if (n >= 2) logf("### bridgepick: the game's pick is not among the %d candidates: stock question", n);
            InterlockedIncrement(&g_bp_n_stock);
            if (in_batch) g_bp_bstate = 1;
            goto priced;
        }
        InterlockedIncrement(&g_bp_n_asked);
        {   char line[700]; int k = 0;
            for (i = 0; i < n && k < (int)sizeof(line) - 100; i++)
                k += _snprintf(line + k, sizeof(line) - k, "%s%s [%d $%ld%s]", i ? ", " : "", c[i].name, c[i].minlen, c[i].price, c[i].dflt ? " stock pick" : "");
            line[sizeof(line) - 1] = 0;
            logf("bridgepick: net %d, %d water cells, axis %d, stock price %ld: %d types fit: %s", net, L, ax, price, n, line); }
        bt_have = bpt_totals(mgr, ebp, net, price, L, c, n, ask, bt_tot, &bt_drag, &bt_rows);   /* BPTOTAL */
        if (bt_have) {
            char line[400]; int k = 0;
            for (i = 0; i < n && k < (int)sizeof(line) - 40; i++) k += _snprintf(line + k, sizeof(line) - k, "%s$%ld", i ? ", " : "", bt_tot[i] + bt_drag);
            line[sizeof(line) - 1] = 0;
            logf("bptotal: drag cost $%ld (%d row(s)); window totals per type: %s", bt_drag, bt_rows, line);
        }
        if (g_bp_auto) {
            pick = g_bp_auto > 0 && g_bp_auto <= n ? g_bp_auto - 1 : -1;
            r = pick >= 0;
            logf("bridgepick: TEST auto answer (SC3NETMOD_BRIDGEPICK_AUTO=%d): %s", g_bp_auto, r ? c[pick].name : "No");
        } else {
            rz = GetModuleHandleA("sc3resize.dll");
            ask_fn = rz ? (SC3BP_ASK)GetProcAddress(rz, "sc3resize_bridgepick_ask") : NULL;
            if (!ask_fn) { logf("bridgepick: sc3resize.dll has no chooser (sc3resize_bridgepick_ask): stock question"); goto stock_b; }
            for (i = 0; i < n; i++) { it[i].name = c[i].name; it[i].thumb = c[i].thumb[0] ? c[i].thumb : NULL; it[i].price = c[i].price;
                                      it[i].minlen = c[i].minlen; it[i].dflt = c[i].dflt; }
            pick = def;
            if (bt_have) {                                                   /* BPTOTAL: the totals for this window */
                PFN_BptTot tf = (PFN_BptTot)GetProcAddress(rz, "sc3resize_bridgepick_total");
                if (tf) { tf(bt_tot, n, bt_drag, net, bt_rows); InterlockedIncrement(&g_bpt_n_shown); }
                else { logf("bptotal: sc3resize has no sc3resize_bridgepick_total: the window shows the bridge only"); bt_have = 0; }
            }
            r = ask_fn(net, L, it, n, &pick);
            if (r < 0) { logf("bridgepick: the chooser window could not open: stock question"); goto stock_b; }
            if (r && (pick < 0 || pick >= n)) pick = def;
        }
        if (r && !bpr_can_pay(mgr, c[pick].price)) {
            InterlockedIncrement(&g_bpr_n_short);
            logf("bridgepick: %s costs $%ld, not enough funds: the stock no-funds message, nothing built", c[pick].name, c[pick].price);
            ((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, 0x2e0, 0);
            r = 0;
        }
        if (in_batch) { g_bp_bstate = 2; g_bp_bans = r ? 1 : 0; g_bp_bkey = r ? c[pick].key : 0; }
        if (!r) { InterlockedIncrement(&g_bp_n_no); logf("bridgepick: No: nothing built"); return 0; }
        InterlockedIncrement(&g_bp_n_picked);
        if (pick != def) InterlockedIncrement(&g_bp_n_other);
        *esi_io = (DWORD)(c[pick].rec + 3);
        *(LONG *)(ebp - 0x94) = c[pick].price;
        logf("bridgepick: Yes, %s (%s, record minLen %d), $%ld%s", c[pick].name, pick == def ? "the stock pick" : "picked",
             c[pick].minlen, c[pick].price, in_batch ? ", for every row of the drag" : "");
        if (bt_have) {                                                       /* BPTOTAL */
            logf("bptotal: answered: bridge $%ld + drag $%ld = $%ld shown", bt_tot[pick], bt_drag, bt_tot[pick] + bt_drag);
            bpt_answered(mgr, net, c[pick].key, price, L, bt_tot[pick] + bt_drag);
            bpt_row_real(mgr, ebp, c[pick].price);
            if (!in_batch) bpt_drag_end();
        }
        return 1;
    stock_b:
        if (in_batch) g_bp_bstate = 1;
    priced:
        if (ask != price) {
            if (!bpr_can_pay(mgr, ask)) {
                InterlockedIncrement(&g_bpr_n_short);
                logf("bridgeprice: %d water cells, $%ld (stock $%ld): not enough funds, the stock no-funds message", L, ask, price);
                ((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, 0x2e0, 0);
                return 0;
            }
            *(LONG *)(ebp - 0x94) = ask;
            logf("bridgeprice: %d water cells, stock question at $%ld (stock $%ld)", L, ask, price);
        }
        {   /* BPTOTAL: the first question of the drag shows the parts and the total; a later row of a batch is answered by
               roadmenu with the first row's answer (rdm_ask), so it only counts its numbers */
            int later = !bt_first;
            if (!later && bpt_totals(mgr, ebp, net, price, L, c, n, ask, bt_tot, &bt_drag, &bt_rows)) {
                DWORD r2;
                if (g_fb_batch) g_bp_bstate = 1;
                r2 = bpt_stock_question(mgr, msg, bt_tot[BP_MAXC], bt_drag, net, bt_rows);
                if (r2 & 0xff) {
                    bpt_answered(mgr, net, 0, price, L, bt_tot[BP_MAXC] + bt_drag);
                    bpt_row_real(mgr, ebp, ask);
                    if (!g_fb_batch) bpt_drag_end();
                } else g_bpt_shown = -1;
                return r2;
            }
            if (later) bpt_row_real(mgr, ebp, ask);
        }
        return (DWORD)(BYTE)((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, msg, ask);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### bridgepick: fault 0x%08lX: stock question", GetExceptionCode()); }
stock:
    return (DWORD)(BYTE)((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, msg, price);
}

/* MPFORCE: the chooser for a session drag, on the recording PC before its record is sent (see the top of the file).
   mgr = network manager, net 1 road / 2 rail, cells = the drag's cells {x, z} (cell units), hl = their highlight nibbles
   (1 = lit with the tool code 0x23: the cells FUN_10014a23 builds; -1 unknown), n cells, mode = the force span mode the record carries.
   Returns 1 = record it (*key = the look, 0 = the game's own pick; *f100 = this PC's factor for it), 0 = the player said
   No or cannot pay: record nothing (as the stock No builds nothing). */
typedef LONG (__fastcall *PFN_BpCost)(void *bud, void *edx, DWORD what);   /* budget vt+0x54 GetCost */
typedef char (__fastcall *PFN_BpW)(void *t, void *edx, int x, int z);      /* terrain vt+0x54 IsWater, vt+0xd0 InCellBounds */
__declspec(dllexport) int __cdecl sc3_bridgepick_mp_ask(void *mgr_, int net, const LONG *cells, const signed char *hl, int n,
                                                        int mode, DWORD *key, int *f100) {
    static BP_CAND c[BP_MAXC];
    SC3BP_ITEM it[BP_MAXC];
    BYTE *mgr = (BYTE *)mgr_, *terr, *bud;
    const DWORD *vec, *p, *picked = NULL;
    int i, k, ax = -1, L = 0, nc, def, pick, r, sx = 1, sz = 1, m = 0, first = -1;
    LONG price = 0;
    static int xs[4096], zs[4096];
    *key = 0; *f100 = 100;
    if ((!g_bp_on && !g_bpr_on) || !g_bp_m || !mgr || (net != 1 && net != 2) || n < 4 || !cells) return 1;
    __try {
        terr = *(BYTE **)(mgr + 0x30); bud = *(BYTE **)(mgr + 0x38);
        if (!terr || !bud) return 1;
        /* the cells FUN_10014a23 builds: highlight grid low nibble 1 (the tool colour, code 0x23 at grid +0x2c,
           sc3mp_fb.c [CONFIRMED @ SIMSPR 0x1004adcd]); a red cell holds another nibble */
        for (i = 0; i < n && m < 4096; i++) if (!hl || hl[i] < 0 || hl[i] == 1) { xs[m] = cells[2 * i]; zs[m] = cells[2 * i + 1]; m++; }
        if (m < 4) { logf("bridgepick: session drag, %d of %d cells lit: no bridge predicted", m, n); return 1; }
        for (i = 1; i < m; i++) { if (xs[i] != xs[0]) sx = 0; if (zs[i] != zs[0]) sz = 0; }
        if (mode == 2 && (sx ^ sz) && m >= FB_MINCELLS) {   /* forced: fb_prepare's band, the drag minus FB_APPROACH each end */
            L = m - 2 * FB_APPROACH; ax = sz ? 0 : 1;
        } else {                                            /* stock: the builder's walk (FUN_1000122a 0x100012eb) */
            for (i = 0; i < m; i++) {
                int w = ((PFN_BpW)VT(terr, 0xd0))(terr, 0, xs[i], zs[i]) && ((PFN_BpW)VT(terr, 0x54))(terr, 0, xs[i], zs[i]);
                if (w && first < 0) first = i;
                if (!w && first >= 0) { L = i - first; break; }
            }
            if (first <= 0 || L <= 0) return 1;             /* no water run, or it runs to the drag's end: no bridge */
            ax = xs[first + 1 < m ? first + 1 : first] != xs[first] || (first > 0 && xs[first - 1] != xs[first]) ? 0 : 1;
        }
        if (L <= 0 || ax < 0) return 1;
        vec = *(const DWORD **)(g_bp_m + (net == 2 ? BP_VEC_RAIL : BP_VEC_ROAD));
        if (!vec || IsBadReadPtr(vec, 8) || !vec[0] || vec[1] <= vec[0]) return 1;
        for (p = (const DWORD *)vec[0]; p + 3 <= (const DWORD *)vec[1] && p[0] >= 3; p += p[0])
            if ((int)p[1] == ax && (int)p[2] <= L) { picked = p; break; }   /* the game's pick: first record that fits */
        if (!picked) return 1;
        nc = bp_candidates((const DWORD *)vec[0], (const DWORD *)vec[1], picked, net, ax, L, c, &def);
        price = ((PFN_BpCost)VT(bud, 0x54))(bud, 0, 0x3e82) * L;
        for (i = 0; i < nc; i++) c[i].price = bpr_price(price, bpr_f100_local(c[i].look, c[i].minlen, net));
        if (def < 0) { logf("bridgepick: session drag, %d cells, axis %d: the game's pick is not a candidate: stock", L, ax); return 1; }
        if (!g_bp_on || nc < 2) {                           /* no window: the game's pick, this PC's factor for it */
            *key = c[def].key; *f100 = bpr_f100_local(c[def].look, c[def].minlen, net);
            logf("bridgepick: session drag, %d cells, axis %d: %s recorded (no window: %s), factor %d.%02d", L, ax, c[def].name,
                 g_bp_on ? "one type fits" : "chooser off", *f100 / 100, *f100 % 100);
            return 1;
        }
        InterlockedIncrement(&g_bp_n_mpask);
        pick = def;
        if (g_bp_auto) {
            pick = g_bp_auto > 0 && g_bp_auto <= nc ? g_bp_auto - 1 : -1;
            r = pick >= 0;
            logf("bridgepick: session drag, TEST auto answer (SC3NETMOD_BRIDGEPICK_AUTO=%d): %s", g_bp_auto, r ? c[pick].name : "No");
        } else {
            HMODULE rz = GetModuleHandleA("sc3resize.dll");
            SC3BP_ASK ask_fn = rz ? (SC3BP_ASK)GetProcAddress(rz, "sc3resize_bridgepick_ask") : NULL;
            if (!ask_fn) { *key = c[def].key; *f100 = bpr_f100_local(c[def].look, c[def].minlen, net); return 1; }
            for (k = 0; k < nc; k++) { it[k].name = c[k].name; it[k].thumb = c[k].thumb[0] ? c[k].thumb : NULL; it[k].price = c[k].price;
                                       it[k].minlen = c[k].minlen; it[k].dflt = c[k].dflt; }
            r = ask_fn(net, L, it, nc, &pick);
            if (r < 0) { *key = c[def].key; *f100 = bpr_f100_local(c[def].look, c[def].minlen, net); return 1; }
            if (r && (pick < 0 || pick >= nc)) pick = def;
        }
        if (!r) { InterlockedIncrement(&g_bp_n_no); logf("bridgepick: session drag: No, nothing recorded"); return 0; }
        if (!bpr_can_pay(mgr, c[pick].price)) {
            InterlockedIncrement(&g_bpr_n_short);
            logf("bridgepick: session drag: %s costs $%ld, not enough funds: nothing recorded", c[pick].name, c[pick].price);
            ((PFN_BpAsk)VT(mgr, 0x140))(mgr, 0, 0x2e0, 0);
            return 0;
        }
        *key = c[pick].key; *f100 = bpr_f100_local(c[pick].look, c[pick].minlen, net);
        logf("bridgepick: session drag, %d cells, axis %d: %s (%s, key 0x%lX) recorded, factor %d.%02d", L, ax, c[pick].name,
             pick == def ? "the stock pick" : "picked", *key, *f100 / 100, *f100 % 100);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("### bridgepick: fault 0x%08lX predicting a session drag: stock", GetExceptionCode()); }
    *key = 0; *f100 = 100;
    return 1;
}

/* entry: [esp] ret (0x10001502), [esp+4] msg, [esp+8] price; ecx = ebx = manager, esi = record cursor, ebp = the frame */
static __declspec(naked) void bp_q_thunk(void) {
    __asm {
        push esi                        ; the cursor, rewritten by bp_question
        mov eax, esp
        push eax                        ; &cursor
        push ebp
        push dword ptr [esp + 0x14]     ; price
        push dword ptr [esp + 0x14]     ; msg
        push ecx
        call bp_question
        pop esi
        ret 8
    }
}

static void bridgepick_install(BYTE *m) {
    static const BYTE site[] = { 0x8b, 0xcb, 0xff, 0x90, 0x40, 0x01, 0x00, 0x00, 0x84, 0xc0, 0x0f, 0x94, 0x45, 0xa3 };
    static const BYTE loop[] = { 0x8b, 0x06, 0x8b, 0x0c, 0x3e, 0x03, 0xf7, 0x83, 0xe8, 0x03 };   /* 0x10001468 */
    static const BYTE price[] = { 0x89, 0xbd, 0x6c, 0xff, 0xff, 0xff };                          /* 0x100014d0 mov [ebp-0x94], edi */
    char v[16];
    int pick = !env_off("SC3NETMOD_BRIDGEPICK");
    if (!pick) logf("bridgepick: off (SC3NETMOD_BRIDGEPICK=0): the stock bridge question and pick");
    bridgeprice_load();                                    /* BRIDGEPRICE: the factors, same site */
    if (!pick && !g_bpr_on) return;
    if (!bytes_are(m + BP_SITE - 2, site, sizeof(site)) || !bytes_are(m + 0x1468, loop, sizeof(loop))
        || !bytes_are(m + 0x14d0, price, sizeof(price)) || *(DWORD *)(m + 0x2c7bc + 0x144) == 0) {
        logf("### bridgepick: FUN_1000122a question site 0x100014fc differs from the shipped bytes: off (bridgeprice too)");
        g_bpr_on = 0;
        return;
    }
    g_bp_m = m;
    g_bp_all = env_on("SC3NETMOD_BRIDGEPICK_ALL");
    if (GetEnvironmentVariableA("SC3NETMOD_BRIDGEPICK_AUTO", v, sizeof(v))) g_bp_auto = atoi(v);
    if (!write_rel(m + BP_SITE, 0xE8, (void *)bp_q_thunk, 6)) { logf("### bridgepick: site patch failed: off"); g_bpr_on = 0; return; }
    g_bp_on = pick;
    logf("bridgepick: %s (question call 0x100014fc%s)%s%s", pick ? "on" : "chooser off",
         pick ? " -> chooser when a span fits 2+ bridge types" : ", BRIDGEPRICE only",
         g_bp_all ? ", TEST: every record listed" : "", g_bp_auto ? ", TEST: auto answer" : "");
}

/* MPFORCE: the forced-span blocks armed on this PC, for sc3mp's mod-set check (HELLO manifest). Bits: 1 FORCETUNNEL,
   2 FORCEBRIDGE, 4 UNDER, 8 FBWATER, 0x10 BRIDGEPICK chooser, 0x40 question site patched, 0x80 MPFORCE on. Read at
   HELLO (the watcher has installed them by the time a city runs). BRIDGEPRICE itself is left out: each record carries
   its PC's factor, so the bridgeprice.ini files may differ (with the chooser off on both PCs, the site is patched only
   where an ini has factors, and bit 0x40 then refuses the mix). */
__declspec(dllexport) int __cdecl sc3_force_span_caps(void) {
    return (g_ft_on == 1 ? 1 : 0) | (g_fb_armed ? 2 : 0) | (g_fbx_on ? 4 : 0) | (g_fbw_on ? 8 : 0) | (g_bp_on ? 0x10 : 0) |
           (g_bp_m ? 0x40 : 0) | (force_span_mp_enabled() ? 0x80 : 0);
}

static void bridgepick_stats(void) {
    bridgeprice_stats();
    if (g_bpt_n_shown || g_bpt_n_frame_bad || g_bpt_n_mismatch)
        logf("stats(bptotal): totals shown=%ld frame not found=%ld later rows off the prediction=%ld", g_bpt_n_shown,
             g_bpt_n_frame_bad, g_bpt_n_mismatch);
    if (g_bp_n_asked || g_bp_n_stock)
        logf("stats(bridgepick): windows=%ld single-type=%ld yes=%ld other-than-stock=%ld no=%ld later-rows=%ld",
             g_bp_n_asked, g_bp_n_stock, g_bp_n_picked, g_bp_n_other, g_bp_n_no, g_bp_n_batch);
    if (g_bp_n_mp || g_bp_n_mpask)
        logf("stats(bridgepick): session windows=%ld session applies with a recorded type=%ld", g_bp_n_mpask, g_bp_n_mp);
}
