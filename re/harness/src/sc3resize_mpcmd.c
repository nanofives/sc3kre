/* ======================================================================================================== MPMODCMD
 * (stream mpmodcmd 2026-12-03, owner order item 2: "mod actions as commands"). #included by sc3resize.c after
 * sc3resize_rotplace.c. Evidence and proofs: verify/mpmodcmd/RESULTS.md. Record layouts: re/analysis/MP_COMMANDS.md 5.
 *
 * In a multiplayer session sc3mp.dll records a player's commit call (building Place, zone PlaceZone, network build),
 * swallows it, and applies the record at a turn boundary on every PC, from sc3mp, not from the tool. Four blocks here act
 * only on calls the game's own tool makes, or follow live switches of the PC they run on:
 *   RELOCATE (Mover) + PLOPOVER + ROTPLACE  the building layer slots read the tool from the key pointer (rl_tool)
 *   ZONEDEMO                                zd_put acts only when PlaceZone's return address is in the zone tool
 *   ROADOVER                                ro_build follows g_plopover ("Construir sobre zonas", a live switch)
 * So the record carries what the context decided on the recording PC (sc3resize_mp_bctx / sc3resize_mp_flags, asked by
 * sc3mp at record time), and sc3mp hands it back around the apply call (sc3resize_mp_begin / _end): g_mpc is the context
 * rl_layer, rp_commit and zd_from_tool read, and g_plopover is the recording PC's value for that one call. A Mover record
 * names the moved building by its cell rect, type and key: at apply it is looked up again on this PC and made "the
 * occupant being moved" for that call only (this PC's own pending move, if any, is set aside and put back; when the moved
 * building was this PC's own pending move, that move ends).
 * Rebuild ("Reconstruir") and the salt recompute are their own record classes; their gates are in rb_rebuild and
 * salt_recalc, their applies are sc3resize_mp_rebuild / sc3resize_mp_salt. Without sc3mp.dll nothing here runs. */
static SC3MP_CTX g_mpc_buf;
static struct {
    int plopover, move;
    void *occ, *found, *tool;
    BYTE *city;
    DWORD key[3], type, rot0;
    LONG cell[4];
    int pct, clear;
} g_mps;

/* bit 0: "Construir sobre zonas" (PLOPOVER / ZONEDEMO / ROADOVER) on this PC */
__declspec(dllexport) int __cdecl sc3resize_mp_flags(void) { return g_plopover ? 1 : 0; }

/* the building tool context of a Place call about to be recorded (keyp = the key pointer the tool passed). 1 = a
   building tool's call: rotation, build-over switch and, for the Mover's tool, the moved building */
__declspec(dllexport) int __cdecl sc3resize_mp_bctx(DWORD keyp, SC3MP_CTX *out) {
    int mine = 0;
    BYTE *t;
    if (!out || out->size != sizeof(SC3MP_CTX) || !g_rl_geom) return 0;
    __try {
        if (!rl_tool(keyp, &mine)) return 0;
        t = (BYTE *)keyp - 0x108;
        out->kind = 1;
        out->plopover = g_plopover;
        out->rot = g_rp ? (rp_rot_of(t, NULL) & 3) : 0;
        out->move = mine;
        if (mine) {
            memcpy(out->cell, g_rl_cell, sizeof(out->cell));
            out->type = g_rl_type;
            memcpy(out->key, g_rl_key, sizeof(out->key));
            out->price_pct = g_rl_price_pct;
            out->clearcost = g_rl_clearcost;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}

/* around one session apply call (game thread). 0 = refused (a Mover record whose building is not at its cells here:
   the same refusal on every PC, since every PC holds the same city) */
__declspec(dllexport) int __cdecl sc3resize_mp_begin(const SC3MP_CTX *c) {
    if (!c || c->size != sizeof(SC3MP_CTX) || g_mpc) return 0;
    memset(&g_mps, 0, sizeof(g_mps));
    g_mpc_buf = *c;
    g_mps.plopover = g_plopover;
    if (c->kind == 1 && c->move) {
        BYTE *city = rl_city();
        void *om = city ? (void *)ho_v(city, 0x11c, 0, 0, 0, 0, 0, 0) : NULL, *o = NULL;
        LONG r[4];
        DWORD type = 0;
        if (!om || !(ho_v(om, 0x7c, 3, (DWORD)c->cell[0], (DWORD)c->cell[1], (DWORD)&o, 0, 0) & 0xff) || !o) {
            logf("MPMODCMD> Mover record: no building at (%ld, %ld)", c->cell[0], c->cell[1]);
            return 0;
        }
        memset(r, 0, sizeof(r));
        __try { ho_v(o, 0xd0, 1, (DWORD)r, 0, 0, 0, 0); type = ho_v(o, 0x88, 0, 0, 0, 0, 0, 0); }
        __except (EXCEPTION_EXECUTE_HANDLER) { type = 0; }
        if (type != c->type || memcmp(r, c->cell, sizeof(r))) {
            logf("MPMODCMD> Mover record: the building at (%ld, %ld) is type %lu cells [%ld %ld %ld %ld], the record says type %lu "
                 "[%ld %ld %ld %ld]: refused", c->cell[0], c->cell[1], type, r[0], r[1], r[2], r[3], c->type, c->cell[0],
                 c->cell[1], c->cell[2], c->cell[3]);
            ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
            return 0;
        }
        g_mps.move = 1;
        g_mps.occ = g_rl_occ; g_mps.city = g_rl_city; g_mps.tool = g_rl_tool; g_mps.type = g_rl_type; g_mps.rot0 = g_rl_rot0;
        memcpy(g_mps.key, g_rl_key, sizeof(g_mps.key)); memcpy(g_mps.cell, g_rl_cell, sizeof(g_mps.cell));
        g_mps.pct = g_rl_price_pct; g_mps.clear = g_rl_clearcost;
        g_mps.found = o;
        g_rl_occ = o; g_rl_city = city; g_rl_tool = NULL;           /* our reference (GetOccupantAtCell AddRef'd it) */
        memcpy(g_rl_key, c->key, sizeof(g_rl_key)); memcpy(g_rl_cell, c->cell, sizeof(g_rl_cell));
        g_rl_type = c->type; g_rl_price_pct = c->price_pct; g_rl_clearcost = c->clearcost;
    }
    g_plopover = c->plopover;
    g_mpc = &g_mpc_buf;
    return 1;
}

__declspec(dllexport) void __cdecl sc3resize_mp_end(int placed) {
    if (!g_mpc) return;
    g_mpc = NULL;
    g_plopover = g_mps.plopover;
    if (g_mps.move) {
        /* placed: rl_layer ended the move (rl_drop released our reference); refused: the reference is still ours */
        if (g_rl_occ) ho_v(g_rl_occ, 0x08, 0, 0, 0, 0, 0, 0);
        g_rl_occ = g_mps.occ; g_rl_city = g_mps.city; g_rl_tool = g_mps.tool; g_rl_type = g_mps.type; g_rl_rot0 = g_mps.rot0;
        memcpy(g_rl_key, g_mps.key, sizeof(g_rl_key)); memcpy(g_rl_cell, g_mps.cell, sizeof(g_rl_cell));
        g_rl_price_pct = g_mps.pct; g_rl_clearcost = g_mps.clear;
        if (placed && g_rl_occ && g_rl_occ == g_mps.found) rl_drop("moved by the session's turn");
        logf("MPMODCMD> Mover record applied: %s%s", placed ? "placed" : "refused",
             g_rl_occ ? " (this PC's own pending move is kept)" : "");
    }
    memset(&g_mps, 0, sizeof(g_mps));
}

/* applies (called by sc3mp at the boundary; the gates inside see sc3mp applying and run) */
__declspec(dllexport) int __cdecl sc3resize_mp_rebuild(LONG x0, LONG z0, DWORD type, char *msg, int cap) {
    void *occ = g_rl_occ, *tool = g_rl_tool;
    BYTE *city = g_rl_city;
    DWORD k[3], t = g_rl_type;
    LONG cell[4];
    int r;
    memcpy(k, g_rl_key, sizeof(k)); memcpy(cell, g_rl_cell, sizeof(cell));
    g_rl_occ = NULL; g_rl_tool = NULL; g_rl_city = NULL;   /* rb_rebuild refuses while a move is pending: set this PC's aside */
    r = rb_rebuild_at(x0, z0, type, 0, msg, cap);
    g_rl_occ = occ; g_rl_tool = tool; g_rl_city = city; g_rl_type = t;
    memcpy(g_rl_key, k, sizeof(k)); memcpy(g_rl_cell, cell, sizeof(cell));
    return r;
}
__declspec(dllexport) int __cdecl sc3resize_mp_salt(void) { return salt_recalc_now(); }

/* TEST ONLY (sc3mp test driver, verify/mpmodcmd): the "Mover" button's work on the building at (x, z), without the "?"
   dialog (and without the reward / landmark filter, so a test can move a plain plop): remember it, start the game's
   building tool for its key 250 ms later (rl_start_tool). 1 = started. */
__declspec(dllexport) int __cdecl sc3resize_test_move(LONG x, LONG z) {
    BYTE *city = rl_city();
    void *om, *occ = NULL, *attr;
    DWORD *k;
    LONG r[4];
    if (!city || !g_rl_geom) return -1;
    if (!g_relocate) return -2;
    om = (void *)ho_v(city, 0x11c, 0, 0, 0, 0, 0, 0);
    if (!om || !(ho_v(om, 0x7c, 3, (DWORD)x, (DWORD)z, (DWORD)&occ, 0, 0) & 0xff) || !occ) return -3;
    attr = (void *)ho_v(occ, 0x80, 0, 0, 0, 0, 0, 0);
    k = attr ? (DWORD *)ho_v(attr, 0x14, 0, 0, 0, 0, 0, 0) : NULL;
    if (!k || IsBadReadPtr(k, 12)) { ho_v(occ, 0x08, 0, 0, 0, 0, 0, 0); return -4; }
    rl_drop("a new move started (test)");
    memset(r, 0, sizeof(r));
    ho_v(occ, 0xd0, 1, (DWORD)r, 0, 0, 0, 0);
    memcpy(g_rl_key, k, 12); memcpy(g_rl_cell, r, sizeof(r));
    g_rl_type = ho_v(occ, 0x88, 0, 0, 0, 0, 0, 0);
    g_rl_rot0 = 0;
    __try { ho_v(occ, 0xb4, 1, (DWORD)&g_rl_rot0, 0, 0, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { g_rl_rot0 = 0; }
    g_rl_rot0 &= 3;
    g_rl_occ = occ; g_rl_city = city; g_rl_tool = NULL;   /* keeps the AddRef GetOccupantAtCell made */
    logf("RELOCATE> MOVE start (test): type %lu key 0x%08lX 0x%08lX 0x%08lX cells [%ld %ld %ld %ld] rotation %lu",
         g_rl_type, g_rl_key[0], g_rl_key[1], g_rl_key[2], r[0], r[1], r[2], r[3], g_rl_rot0);
    if (!SetTimer(NULL, 0, 250, rl_start_tool)) { rl_drop("SetTimer failed"); return 0; }
    return 1;
}
/* TEST ONLY: "Reconstruir" on the rubble at (x, z) (its first cell), the path of the dialog and the list row */
__declspec(dllexport) int __cdecl sc3resize_test_rebuild(LONG x, LONG z, char *msg, int cap) {
    BYTE *city = rl_city();
    void *om = city ? (void *)ho_v(city, 0x11c, 0, 0, 0, 0, 0, 0) : NULL, *o = NULL;
    DWORD type;
    if (!om || !(ho_v(om, 0x7c, 3, (DWORD)x, (DWORD)z, (DWORD)&o, 0, 0) & 0xff) || !o) return -1;
    type = ho_v(o, 0x88, 0, 0, 0, 0, 0, 0);
    ho_v(o, 0x08, 0, 0, 0, 0, 0, 0);
    return rb_rebuild_at(x, z, type, 0, msg, cap);
}
/* TEST ONLY: the mods page's "Recalcular agua salada" on OK */
__declspec(dllexport) int __cdecl sc3resize_test_salt(void) { return salt_recalc(); }
