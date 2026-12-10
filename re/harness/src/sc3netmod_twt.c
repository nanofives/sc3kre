/* sc3netmod_twt.c - the TWT block of sc3netmod.dll (stream avtunnel, round 2026-12-10): twin / triple road tunnel
 * portals. #included by sc3netmod.c after the SLE block; runs on RBT's two hooks (rb_pass net 1, rb_load_pass).
 * Notes and evidence: verify/avtunnel/RESULTS.md; art re/tools/netmod/twintun_paint.py; package examples/tunnel_twin.
 *
 * Stock: one road portal per axis, 64 (road along x) and 63 (along z). The tunnel builder FUN_1001c102 writes them from
 * the table at 0x10031fd8 (d 0..3 = 64.0, 63.0, 64.2, 63.2) through the piece writer FUN_10008919, which tests no
 * neighbour; nothing else ever changes them (Protected, ROAD_GRND_Protected.txt). In the two front-view rotation slots
 * (64: 0, 1; 63: 0, 3) a portal's layer 1 is the side face that faces the camera, drawn in a later pass than the
 * neighbours' layer 0, so two or three portals side by side (an Avenue / Boulevard tunnel, or tunnels built next to each
 * other) show that face over the next arch. The camera sees the +x and +z faces in view 0, +x / -z in 1, -x / -z in 2,
 * -x / +z in 3 (measured: verify/avtunnel/RESULTS.md), so the face lies on opposite world sides in the two front slots.
 *
 * A package declares `twt <63|64> <a> <b> <ab>` (netpack manifest "tunnel_twin_lines"): ROAD variants of the portal with
 * that layer-1 face left out in the first front slot (a), the second (b), or both (ab). After every ROAD retile (over the
 * work box + 1) and once after a city load (whole map), every cell holding a portal (stock or ours) at state 0 or 2
 * gets: bit 0 = the neighbour on the first front slot's face side holds a portal of the same base, state and altitude,
 * bit 1 = the same on the second slot's face side; 0 -> the stock portal, 1 -> a, 2 -> b, 3 -> ab. Face sides:
 * 64.0: +z, -z; 64.2: -z, +z; 63.0: +x, -x; 63.2: -x, +x (first, second front slot). A row keeps its two outer faces.
 * Write = FUN_10008919 with the cell's own altitude (word0 bits 22..29), the same state, and the tunnel's direction and
 * length from the piece (+0x14 bit 17 set, bits 18..19 direction, 20..27 length: FUN_1000cd01 / FUN_1000ccd3), as the
 * stock builder passes them. Saves: the variant saves as its base (netvariant / SAVEBASE), so a game without the mod
 * loads the stock portal. Off: SC3NETMOD_TWT=0: the passes then write the stock portal on every cell (a save made with
 * the block on also restores its variants through the netvariant section; they go back to stock in the load pass).
 *
 * Stream avtunnel2 (round 2026-12-10 follow-up, owner: "avenue tunnels ... should be wider and have a dedicated
 * texture"): package tunnel_twin 2.0 paints the variants as ONE wide portal across the run (re/tools/netmod/
 * widetun_paint.py), so the end cells of a pair (Avenue: the median at the inner edge) and of a run of 3 or more
 * (Boulevard: lanes go on into the next cell) need different floors. A `twt` line may carry two more ids,
 * <wide a> <wide b>: an end cell (mask 1 or 2) whose neighbour has a matching portal beyond it too takes those.
 * The edit pass therefore runs over the work box + 2. Off: SC3NETMOD_TWTWIDE=0 (a / b on every end cell).
 *
 * TWTRM (removal; off: SC3NETMOD_TWTRM=0). Bulldozing a portal runs manager vt+0x100 = FUN_1001d761 (the only pointer
 * to it is the vtable slot 0x1002c8bc): it builds id * 256 + state from its 5th / 6th arguments, looks that up in the
 * tunnel tables 0x10031fd8..0x10032028, and only on a hit walks along the tunnel to the other portal (its id read with
 * FUN_1001a93d at 0x1001d96d) and removes it [CONFIRMED @ 0x1001d761]. A TWT look is in no table, so bulldozing it
 * removed nothing at either end (measured in Seoul; a stock portal took its partner). The slot gets a wrapper that
 * maps a TWT look in the id argument to its portal, and the call at 0x1001d96d a thunk that does the same for the
 * partner. Only TWT ids are mapped (INHERIT leaves that site alone on purpose for the ramps).
 */

#define TWT_MAX 4
/* [k][mask]: [0] = the base, 1 a, 2 b, 3 ab; stream avtunnel2: [4] / [5] = a / b on the end cell of a run of 3 or more
   portals (a Boulevard), [1] / [2] then only on a pair (an Avenue). A 3-id line repeats a / b in [4] / [5]. */
static WORD g_twt_var[TWT_MAX][6], g_twt_base[TWT_MAX];
static int g_twt_wide = 1;                                 /* SC3NETMOD_TWTWIDE=0: a / b on every end cell (1.0 rule) */
static volatile LONG g_twt_n_wide;
/* g_twt_n, g_twt_on: declared in sc3netmod_rbt.c */
static volatile LONG g_twt_n_pass, g_twt_n_put, g_twt_n_skip;
static int g_twt_revert;                                   /* SC3NETMOD_TWT=0 with tables: only put stock back */

static void twt_line(const char *path, const char *line) {
    unsigned long b, v[5];
    int k, j, nv;
    nv = sscanf(line + 4, "%lu %lu %lu %lu %lu %lu", &b, &v[0], &v[1], &v[2], &v[3], &v[4]) - 1;
    if ((nv != 3 && nv != 5) || (b != 63 && b != 64)) {
        logf("### twt: %s: bad line (not `twt <63|64> <a> <b> <ab> [<wide a> <wide b>]`): '%s'", path, line);
        return;
    }
    if (nv == 3) { v[3] = v[0]; v[4] = v[1]; }
    for (j = 0; j < 5; j++)
        if (!v[j] || v[j] > 0xffff || g_base[v[j]] != b) {
            logf("### twt: %s: %lu is not a variant of portal %lu - line ignored", path, v[j], b);
            return;
        }
    for (k = 0; k < g_twt_n; k++)
        if (g_twt_base[k] == b) { logf("### twt: %s: portal %lu declared twice - ignored", path, b); return; }
    if (g_twt_n >= TWT_MAX) return;
    g_twt_base[g_twt_n] = (WORD)b;
    g_twt_var[g_twt_n][0] = (WORD)b;
    for (j = 0; j < 5; j++) g_twt_var[g_twt_n][j + 1] = (WORD)v[j];
    g_twt_n++;
    logf("twt: %s: portal %lu -> a %lu, b %lu, ab %lu, wide a %lu, wide b %lu", path, b, v[0], v[1], v[2], v[3], v[4]);
}

/* the portal family of an id: index + 1 into the tables, 0 = not a portal we handle */
static int twt_fam(DWORD id) {
    int k;
    for (k = 0; k < g_twt_n; k++)
        if (id == g_twt_var[k][0] || id == g_twt_var[k][1] || id == g_twt_var[k][2] || id == g_twt_var[k][3] ||
            id == g_twt_var[k][4] || id == g_twt_var[k][5]) return k + 1;
    return 0;
}

/* ---------------------------------------------------------------- TWTRM: removal sees the portal */
static DWORD g_twt_orig100, g_twt_a93d;
static volatile LONG g_twt_n_rm_arg, g_twt_n_rm_partner;

static DWORD __stdcall twt_map(DWORD id, volatile LONG *n) {
    int k = (id < 65536) ? twt_fam(id) : 0;
    if (k && id != g_twt_base[k - 1]) { InterlockedIncrement(n); return g_twt_base[k - 1]; }
    return id;
}

/* manager vt+0x100 = FUN_1001d761 __thiscall(layer, x, z, y, id, state, ...): the id is the 5th stack argument
   ([esp+0x14] at entry, its low word read). Map it, then run the original with every register as it was. */
static __declspec(naked) void twt_rm_wrap(void) {
    __asm {
        push eax
        push ecx
        push edx
        movzx eax, word ptr [esp + 0x20]
        push offset g_twt_n_rm_arg
        push eax
        call twt_map
        mov word ptr [esp + 0x20], ax
        pop edx
        pop ecx
        pop eax
        jmp dword ptr [g_twt_orig100]
    }
}

/* call FUN_1001a93d(occ) (one stack arg, ret 4) at 0x1001d96d: the partner portal's id, TWT looks mapped */
static __declspec(naked) void twt_a93d_thunk(void) {
    __asm {
        push dword ptr [esp + 4]
        call dword ptr [g_twt_a93d]
        push offset g_twt_n_rm_partner
        push eax
        call twt_map
        ret 4
    }
}

static void twt_patch_removal(BYTE *m) {
    DWORD *slot = (DWORD *)(m + 0x2c7bc + 0x100), nv = (DWORD)twt_rm_wrap, cur;
    HMODULE owner = NULL;
    if (env_off("SC3NETMOD_TWTRM")) { logf("twtrm: off (SC3NETMOD_TWTRM=0)"); return; }
    if (IsBadReadPtr(slot, 4)) return;
    cur = *slot;
    /* the stock FUN_1001d761, or a wrapper in another module (it then runs inside ours) */
    if (cur != (DWORD)m + 0x1d761 && (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)cur, &owner) || owner == (HMODULE)m)) {
        logf("### twtrm: manager vt+0x100 holds 0x%08lX, not FUN_1001d761 - TWTRM off", cur);
        return;
    }
    g_twt_a93d = retarget_call(m, 0x1d96d, 0x1a93d, (void *)twt_a93d_thunk);
    if (!g_twt_a93d) { logf("### twtrm: +0x1d96d is not `call FUN_1001a93d` - TWTRM off"); return; }
    g_twt_orig100 = cur;
    if (!write_code((BYTE *)slot, &nv, 4)) { logf("### twtrm: slot not writable - TWTRM off (partner site patched)"); return; }
    logf("twtrm: on: manager vt+0x100 wrapped (was 0x%08lX), partner id at +0x1d96d mapped", cur);
}

/* one portal cell: id, state, word0 / word1 of the piece (occupant +0x10 / +0x14); 0 = none */
typedef struct { WORD id; BYTE st, fam; DWORD w0, w1; } TwtCell;

static int twt_read(BYTE *mgr, void *lay, int x, int z, int W, int H, TwtCell *c) {
    void *occ = NULL;
    DWORD vt;
    ZeroMemory(c, sizeof(*c));
    if (x < 0 || z < 0 || x >= W || z >= H) return 0;
    if (!((PFN_At)VT(lay, 0x7c))(lay, 0, x, z, &occ) || !occ) return 0;
    vt = *(DWORD *)occ;
    if (vt >= (DWORD)g_rb_m && vt < (DWORD)g_rb_m + g_rb_msize && ((PFN_Pred)VT(mgr, 0x14c))(mgr, 0, 1, occ)) {
        c->w0 = *(DWORD *)((BYTE *)occ + 0x10);
        c->w1 = *(DWORD *)((BYTE *)occ + 0x14);
        c->id = (WORD)(c->w1 & 0xffff);
        c->st = (BYTE)(c->w0 >> 30);
        c->fam = (BYTE)twt_fam(c->id);
    }
    ((PFN_B0)VT(occ, 8))(occ);
    return c->fam != 0;
}

static void twt_run(BYTE *mgr, int x0, int z0, int x1, int z1, const char *who) {
    static const signed char FACE[2][2][2] = {             /* [63 / 64][state / 2] -> first front slot's face side */
        { { 1, 0 }, { -1, 0 } },                           /* 63 (road along z): state 0 +x, state 2 -x */
        { { 0, 1 }, { 0, -1 } } };                         /* 64 (road along x): state 0 +z, state 2 -z */
                                                           /* the second front slot's face: the opposite side */
    void *lay = *(void **)(mgr + 0x3c);
    int W = (*(int *)(mgr + 0x5c) >> 8) + 1, H = (*(int *)(mgr + 0x60) >> 8) + 1;
    int x, z, nput = 0, nskip = 0;
    if (!g_twt_on || W < 2 || H < 2 || W > 4096 || H > 4096) return;
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (z1 > H - 1) z1 = H - 1;
    if (x0 > x1 || z0 > z1) return;
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) {
            TwtCell c, n;
            int k, base, alt, m = 0, m0;
            const signed char *d;
            WORD want;
            if (!twt_read(mgr, lay, x, z, W, H, &c) || (c.st & 1)) continue;
            k = c.fam - 1;
            base = g_twt_base[k];
            d = FACE[base == 64][c.st >> 1];
            alt = (int)((c.w0 >> 22) & 0xff);
            if (!g_twt_revert) {
                if (twt_read(mgr, lay, x + d[0], z + d[1], W, H, &n) && n.fam == c.fam && n.st == c.st &&
                    (int)((n.w0 >> 22) & 0xff) == alt) m |= 1;
                if (twt_read(mgr, lay, x - d[0], z - d[1], W, H, &n) && n.fam == c.fam && n.st == c.st &&
                    (int)((n.w0 >> 22) & 0xff) == alt) m |= 2;
            }
            /* stream avtunnel2: an end cell whose neighbour has a matching portal beyond it too (a run of 3 or
               more) takes the wide end look */
            m0 = m;
            if (g_twt_wide && (m == 1 || m == 2)) {
                int sx = (m == 1) ? d[0] : -d[0], sz = (m == 1) ? d[1] : -d[1];
                if (twt_read(mgr, lay, x + 2 * sx, z + 2 * sz, W, H, &n) && n.fam == c.fam && n.st == c.st &&
                    (int)((n.w0 >> 22) & 0xff) == alt) {
                    m += 3;
                    InterlockedIncrement(&g_twt_n_wide);
                }
            }
            want = g_twt_var[k][m];
            if (want == c.id) continue;
            if (!(c.w1 & 0x20000)) {                       /* a portal without tunnel data: never written by stock */
                nskip++;
                if (nskip <= 10) logf("twt: %s: (%d,%d) %u/%u has no tunnel direction / length - left", who, x, z, c.id, c.st);
                continue;
            }
            {
                int pos[3];
                pos[0] = x << 8; pos[1] = z << 8; pos[2] = 0;
                ((PFN_Put)(g_rb_m + 0x8919))(mgr, 0, lay, pos, ((DWORD)want << 8) | c.st, alt, (int)((c.w1 >> 18) & 3),
                                             (int)((c.w1 >> 20) & 0xff));
            }
            nput++;
            if (nput <= 40)
                logf("twt: %s: (%d,%d) %u/%u alt %d dir %lu len %lu -> %u (matching portal at (%d,%d) %s, at (%d,%d) %s)",
                     who, x, z, c.id, c.st, alt, (c.w1 >> 18) & 3, (c.w1 >> 20) & 0xff, want, x + d[0], z + d[1],
                     (m0 & 1) ? "yes" : "no", x - d[0], z - d[1], (m0 & 2) ? "yes" : "no");
        }
    InterlockedIncrement(&g_twt_n_pass);
    InterlockedExchangeAdd(&g_twt_n_put, nput);
    InterlockedExchangeAdd(&g_twt_n_skip, nskip);
    if (nput || !strcmp(who, "load"))
        logf("twt: %s pass over (%d,%d)-(%d,%d): %d portal(s) written", who, x0, z0, x1, z1, nput);
}

static void twt_install(void) {
    if (g_twt_n && env_off("SC3NETMOD_TWT")) {
        g_twt_revert = 1;
        logf("twt: off (SC3NETMOD_TWT=0): twin portals are put back to the stock portal");
    }
    if (!g_twt_n) logf("twt: no twin tunnel portals in the tables");
    if (g_twt_n && env_off("SC3NETMOD_TWTWIDE")) {
        g_twt_wide = 0;
        logf("twt: wide-run ends off (SC3NETMOD_TWTWIDE=0): a / b on every end cell");
    }
}

static void twt_stats(void) {
    static LONG last;
    LONG n = g_twt_n_pass + g_twt_n_put + g_twt_n_rm_arg + g_twt_n_rm_partner;
    if (!g_twt_on || n == last) return;
    last = n;
    logf("stats: twt passes=%ld, portals written=%ld, left (no tunnel data)=%ld; removal ids mapped=%ld, partners mapped=%ld; "
         "wide-run ends seen=%ld", g_twt_n_pass, g_twt_n_put, g_twt_n_skip, g_twt_n_rm_arg, g_twt_n_rm_partner, g_twt_n_wide);
}
