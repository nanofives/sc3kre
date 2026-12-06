/* ====================================================================================================== WATERHINT + XFERHINT
 * (child placehints5, round 2026-12-06). #included by sc3resize_placehints.c after ph_station (it uses ph_mark,
 * ph_mark_up, ph_push, ph_station_links, ph_station_dest_ex). Evidence: re/sessions/STATUS_placehints5.md,
 * verify/placehints5/RESULTS.md.
 *
 * Owner: "i want water installations to highlight whether the place where i will install them will be valid or not"
 * and "subway to train interchange should have an indicator when it's valid and will be useful".
 *
 * Shown: the footprint colour and a short verdict line ALWAYS while the tool is held (green = works, red = placed but it
 * will not work, the tool's own colour = valid but not useful), the detail (expected output, which side is missing)
 * with Shift, like the other placement hints. The stock refusal (tool +0x38..+0x3a) keeps its red and is not recoloured.
 *
 * WATER, the game's own rule. Water sources live in the plumbing layer P = city vt+0x154 (SIMUTIL vtable 0x10022944).
 *  - On placement FUN_1000dd9f dispatches by occupant type (vt+0x88): 0x320a (12810, pump) -> FUN_1000e0b5 (source type 3),
 *    0x321e (12830, desalination plant) -> FUN_1000e675 (type 5), 0x3228 (12840, water tower) -> FUN_1000e366 (type 2),
 *    anything else (treatment plant 12820, pipes) -> FUN_1000dff3, not a source [CONFIRMED @ SIMUTIL 0x1000dd9f].
 *    Capacity per type FUN_1000df24: 2 -> DAT_10028570, 3 -> DAT_10028574, 5 -> DAT_10028578 (SC3WaterLayer.ini
 *    WaterTowerCapa / WaterPumpCapa / DesaltPlantCapa, read by FUN_1000c8e2) [CONFIRMED @ SIMUTIL 0x1000df24, 0x1000c8e2].
 *  - Every sim tick FUN_1000f771 sets each source's output [CONFIRMED @ SIMUTIL 0x1000f771]:
 *      no power at its cell (P+0x28 = city vt+0x150 PowerLayer, vt+0x34(x, z, &b), b == 0) or worn out -> 0;
 *      pump (3): FUN_1000f57d(x-1, z-1, x+1, z+1, 0) -> full capacity; else FUN_1000f57d(x-2, z-2, x+2, z+2, 0) ->
 *        capacity * DAT_1002856c / 100 (WaterPumpDistanceFactor); else 0 (status 3);
 *      desalination (5): FUN_1000f57d(x-1, z-1, x+3, z+3, 1) -> full capacity, else 0;
 *      tower (2): no water test;
 *      then output = output * (max - p) / max with p = water pollution at its cell (P+0x2c = city vt+0x16c, SIMECO vt+0x5c
 *        0x10008e0d, value & 0x7fff) and max = vt+0x88 0x1000a6e1 (0 when p >= max).
 *    FUN_1000f57d walks the perimeter of the box only (not its inside) and is true at the first cell that is in bounds
 *    (DirtBag vt+0xd0 InCellBounds), water (DirtBag vt+0x54 IsWater) and whose salt bit (SIMECO vt+0x50
 *    0x10008d90, bit 30, one bit per 2x2 cells) equals the wanted value. SALTFIX only changes that salt bit, so the hint
 *    follows SALTFIX on and off by calling the same function.
 *  - The preview calls FUN_1000f57d itself, on P, with the footprint's corner cell as x, z (the occupant position the
 *    placement handlers read through vt+0xb8: the desalination ring x-1..x+3 is the ring round a 3x3 from its corner).
 *    Power is not judged before placement (an empty cell is not powered; the pump is powered once a powered building
 *    or line touches it): the detail says "needs power".
 *
 * INTERCHANGE (rail-to-subway station 12361, cell flags 0x3c). SimTransit rule [CONFIRMED @ SimTransit 0x10007f87,
 * 0x10007fe9, 0x1000755e types 4 / 8, re/analysis/STATION_RULE.md 2]: a trip that came in from rail may leave only onto
 * subway and the other way round (parent byte +0x15), through any cell of the footprint's ring (footprint grown by 1,
 * corners excluded, any side). Rail track enters it as a rail station (0x10 with 4), subway as one with 0x20. So:
 *  - not an interchange (red): the ring has no rail cell (4, no 0x10) or no subway cell (8, no 0x10). It still works as a
 *    plain station of the network it touches, the reason line says which;
 *  - valid, not useful (the tool's colour): it touches both, but the rail or the subway it touches leads to no other
 *    station with lots in walking reach and to no map edge (ph_station_dest_ex per network, bus stops not counted);
 *  - useful (green): both networks lead somewhere, so a trip can ride one in and the other out.
 *  Placed stations: the "?" dialog gets the same verdict as a row (pw_sw_xferrow, called by STATIONWARN's sw_qrows).
 *
 * SC3RESIZE_PLACEHINTS_WATER=0: no water hint. SC3RESIZE_PLACEHINTS_XFER=0: the interchange is hinted as before
 * (placehints4 Shift text only) and the "?" row is not added. Both need PLACEHINTS on. */
static int   g_pw = 1, g_pw_xfer = 1;
static BYTE *g_pw_util;

/* the game's ring scan on the plumbing layer: FUN_1000f57d(this = P, short x0, z0, x1, z1, char wanted) */
static int pw_ring(BYTE *P, LONG x0, LONG z0, LONG x1, LONG z1, int salt) {
    DWORD a[5];
    a[0] = (DWORD)(short)x0; a[1] = (DWORD)(short)z0; a[2] = (DWORD)(short)x1; a[3] = (DWORD)(short)z1; a[4] = (DWORD)(salt ? 1 : 0);
    return (rz_thiscall_ret(P, (void *)(g_pw_util + 0xf57d), a, 5) & 0xff) != 0;
}

static void pw_paint(BYTE *tool, void *hl, int state, LONG fx0, LONG fz0, LONG fx1, LONG fz1) {   /* 2 green, 1 tool, 0 red */
    LONG x, z;
    if (!hl || tool[0x38] || tool[0x39] || tool[0x3a] || state == 1) return;   /* stock refusal or nothing to change */
    for (x = fx0; x <= fx1; x++) for (z = fz0; z <= fz1; z++) {
        if (state == 2) ph_mark_up(hl, x, z); else ph_mark(hl, x, z, 0x24);
    }
    ph_push(hl, fx0, fz0, fx1, fz1);
}

static void pw_set(BYTE *tool, const char *verdict0, const char *detail) {
    char verdict[260];
    if (tool[0x38] || tool[0x39] || tool[0x3a])   /* the stock tool refuses this spot: say so first, the verdict is for elsewhere */
        wsprintfA(verdict, SC3TR(ho_spanish(), "waterhint.refused", "No se puede construir aqu\xed (%s)", "Cannot build here (%s)"), verdict0);
    else lstrcpynA(verdict, verdict0, sizeof(verdict));
    g_pw_tool = tool;
    lstrcpynA(g_pw_vtext, verdict, sizeof(g_pw_vtext));
    if (detail && detail[0]) wsprintfA(g_pw_detail, "%s  |  %s", verdict, detail);
    else lstrcpynA(g_pw_detail, verdict, sizeof(g_pw_detail));
}

/* called by ph_bprev for every building preview, after the stock fill. Returns 1 when `type` is a water source and the
   hint was made (the land value hint, if any, still follows in ph_bprev and is appended on Shift). */
static int pw_water(BYTE *tool, void *hl, DWORD type, LONG fx0, LONG fz0, LONG fx1, LONG fz1) {
    BYTE *city, *P, *po;
    int es = ho_spanish(), kind, fresh1 = 0, fresh2 = 0, salt1 = 0, salt2 = 0, state;
    LONG cap = 0, fac = 100, out = 0, pol = 0, pmax = 0, pct = 0;
    char v[200], d[300];
    const char *why = "";
    kind = type == 0x320a ? 3 : type == 0x321e ? 5 : type == 0x3228 ? 2 : 0;
    if (!g_pw || !kind) return 0;
    if (!g_pw_util && !(g_pw_util = (BYTE *)GetModuleHandleA("SIMUTIL.DLL"))) return 0;
    if (!(city = rl_city()) || !(P = (BYTE *)ho_v(city, 0x154, 0, 0, 0, 0, 0, 0)) || IsBadReadPtr(P, 0xc8) ||
        *(DWORD *)P != (DWORD)g_pw_util + 0x22944 || !*(void **)(P + 0x2c) || !*(void **)(P + 0x30)) return 0;
    po = *(BYTE **)(P + 0x2c);
    cap = *(LONG *)(g_pw_util + (kind == 2 ? 0x28570 : kind == 3 ? 0x28574 : 0x28578));
    fac = *(LONG *)(g_pw_util + 0x2856c);
    if (kind == 3) {
        fresh1 = pw_ring(P, fx0 - 1, fz0 - 1, fx0 + 1, fz0 + 1, 0);
        if (!fresh1) fresh2 = pw_ring(P, fx0 - 2, fz0 - 2, fx0 + 2, fz0 + 2, 0);
        if (!fresh1 && !fresh2) salt1 = pw_ring(P, fx0 - 1, fz0 - 1, fx0 + 1, fz0 + 1, 1) || pw_ring(P, fx0 - 2, fz0 - 2, fx0 + 2, fz0 + 2, 1);
        out = fresh1 ? cap : fresh2 ? (LONG)((DWORD)(fac * cap) / 100) : 0;
    } else if (kind == 5) {
        salt2 = pw_ring(P, fx0 - 1, fz0 - 1, fx0 + 3, fz0 + 3, 1);
        if (!salt2) fresh1 = pw_ring(P, fx0 - 1, fz0 - 1, fx0 + 3, fz0 + 3, 0);
        out = salt2 ? cap : 0;
    } else out = cap;
    {   DWORD pv = 0;   /* water pollution at the source's cell, as FUN_1000f771 scales the output */
        ho_v(po, 0x5c, 3, (DWORD)fx0, (DWORD)fz0, (DWORD)&pv, 0, 0);
        pol = (LONG)pv; pmax = (LONG)ho_v(po, 0x88, 0, 0, 0, 0, 0, 0);
        if (pmax > 0 && out > 0) { out = pol < pmax ? (LONG)((DWORD)((pmax - pol) * out) / (DWORD)pmax) : 0; pct = pol * 100 / pmax; }
    }
    state = out > 0 ? 2 : 0;
    if (kind == 3) {
        if (fresh1) lstrcpyA(v, SC3TR(es, "waterhint.ok_pump", "Agua: bombear\xe1 (agua dulce al lado)", "Water: will pump (fresh water next to it)"));
        else if (fresh2) wsprintfA(v, SC3TR(es, "waterhint.ok_pump2", "Agua: bombear\xe1 al %ld%% (agua dulce a 2 celdas)", "Water: will pump at %ld%% (fresh water 2 cells away)"), fac);
        else if (salt1) why = SC3TR(es, "waterhint.dry_salt", "agua salada: necesita una planta desalinizadora", "salt water: needs a desalination plant");
        else why = SC3TR(es, "waterhint.dry_nofresh", "no hay agua dulce a 2 celdas", "no fresh water within 2 cells");
    } else if (kind == 5) {
        if (salt2) lstrcpyA(v, SC3TR(es, "waterhint.ok_desal", "Agua: producir\xe1 (agua salada al lado)", "Water: will produce (salt water next to it)"));
        else if (fresh1) why = SC3TR(es, "waterhint.dry_fresh", "agua dulce: aqu\xed sirve una bomba, no una desalinizadora", "fresh water: a pump works here, not a desalination plant");
        else why = SC3TR(es, "waterhint.dry_nosalt", "no toca agua salada", "touches no salt water");
    } else lstrcpyA(v, SC3TR(es, "waterhint.ok_tower", "Agua: el tanque no necesita agua al lado", "Water: a tower needs no water next to it"));
    if (state == 2 && pmax > 0 && pct > 0 && !fresh2)
        wsprintfA(v + lstrlenA(v), SC3TR(es, "waterhint.polluted_part", ", %ld%% menos por contaminaci\xf3n", ", %ld%% less from pollution"), pct);
    if (!state) {
        if (why[0]) wsprintfA(v, SC3TR(es, "waterhint.dry", "Agua: SECA, %s", "Water: DRY, %s"), why);
        else lstrcpyA(v, SC3TR(es, "waterhint.dry_polluted", "Agua: SECA, el agua est\xe1 demasiado contaminada", "Water: DRY, the water is too polluted"));
    }
    wsprintfA(d, SC3TR(es, "waterhint.detail", "produce %ld de %ld  |  necesita energ\xed" "a", "output %ld of %ld  |  needs power"), out, cap);
    pw_set(tool, v, d);
    pw_paint(tool, hl, state, fx0, fz0, fx1, fz1);
    if (g_ph_log && lstrcmpA(g_ph_lastlog, g_pw_detail))
        logf("PLACEHINTS> water type %lu kind %d refused %d at [%ld %ld .. %ld %ld]: fresh %d/%d salt %d/%d cap %ld factor %ld pollution %ld/%ld -> output %ld",
             type, kind, tool[0x38] || tool[0x39] || tool[0x3a], fx0, fz0, fx1, fz1, fresh1, fresh2, salt1, salt2, cap, fac, pol, pmax, out);
    return 1;
}

/* interchange verdict on a placed or previewed footprint. Returns 0 not an interchange, 1 valid not useful, 2 useful;
   v / d get the verdict and the detail. */
static int pw_xfer_eval(BYTE *tl, LONG fx0, LONG fz0, LONG fx1, LONG fz1, int trail, int tsub, int drail, int dsub, char *v, char *d) {
    int es = ho_spanish(), st;
    (void)tl; (void)fx0; (void)fz0; (void)fx1; (void)fz1;
    if (!trail || !tsub) {
        st = 0;
        lstrcpyA(v, !trail && !tsub ? SC3TR(es, "xferhint.none", "Transbordo: NO, no toca v\xed" "a ni metro", "Interchange: NO, touches no rail and no subway")
                    : !trail ? SC3TR(es, "xferhint.norail", "Transbordo: NO, no toca la v\xed" "a (solo estaci\xf3n de metro)", "Interchange: NO, touches no rail (works as a subway station only)")
                             : SC3TR(es, "xferhint.nosub", "Transbordo: NO, no toca el metro (solo estaci\xf3n de tren)", "Interchange: NO, touches no subway (works as a train station only)"));
    } else if (!drail || !dsub) {
        st = 1;
        lstrcpyA(v, !drail && !dsub ? SC3TR(es, "xferhint.nodest_both", "Transbordo: v\xe1lido sin uso, ni la v\xed" "a ni el metro llevan a otra estaci\xf3n", "Interchange: valid but unused, neither rail nor subway leads to another station")
                    : !drail ? SC3TR(es, "xferhint.nodest_rail", "Transbordo: v\xe1lido sin uso, la v\xed" "a no lleva a otra estaci\xf3n ni al borde", "Interchange: valid but unused, the rail leads to no other station or map edge")
                             : SC3TR(es, "xferhint.nodest_sub", "Transbordo: v\xe1lido sin uso, el metro no lleva a otra estaci\xf3n ni al borde", "Interchange: valid but unused, the subway leads to no other station or map edge"));
    } else {
        st = 2;
        lstrcpyA(v, SC3TR(es, "xferhint.ok", "Transbordo: S\xcd, tren y metro llevan a otras estaciones", "Interchange: YES, rail and subway both lead to other stations"));
    }
    if (d) lstrcpyA(d, SC3TR(es, "xferhint.rule", "toca por cualquier lado, sin esquinas; del tren sale al metro y del metro al tren",
                            "touches on any side, corners excluded; trips from rail leave by subway and from subway by rail"));
    return st;
}

/* called by ph_station for kind 3 (rail to subway): colours the footprint and sets the verdict */
static void pw_xfer(BYTE *tool, void *hl, BYTE *tl, LONG fx0, LONG fz0, LONG fx1, LONG fz1) {
    char v[200], d[200];
    int trail, tsub, drail, dsub, st;
    if (!g_pw_xfer) return;
    trail = ph_station_links(tl, 1, fx0, fz0, fx1, fz1) > 0;
    tsub = ph_station_links(tl, 2, fx0, fz0, fx1, fz1) > 0;
    drail = trail ? ph_station_dest_ex(tl, 1, fx0, fz0, fx1, fz1, 0) : 0;
    dsub = tsub ? ph_station_dest_ex(tl, 2, fx0, fz0, fx1, fz1, 0) : 0;
    st = pw_xfer_eval(tl, fx0, fz0, fx1, fz1, trail, tsub, drail, dsub, v, d);
    pw_set(tool, v, d);
    pw_paint(tool, hl, st, fx0, fz0, fx1, fz1);
    if (g_ph_log && lstrcmpA(g_ph_lastlog, g_pw_detail))
        logf("PLACEHINTS> interchange refused %d [%ld %ld .. %ld %ld]: rail %d/%d subway %d/%d -> state %d", tool[0x38] || tool[0x39] || tool[0x3a], fx0, fz0, fx1, fz1, trail, drail, tsub, dsub, st);
}

/* STATIONWARN "?" dialog: one row for a placed rail-to-subway station (sw_qrows), from the scan's own touch / flood
   results (trail / tsub / drail / dsub, the same rule). Red unless it is a useful interchange. */
static int pw_sw_xferrow(void *li, SW_ST *s) {
    char v[200];
    const char *val;
    int st;
    if (!g_ph || !g_pw_xfer || !s || s->kind != SW_RS) return 0;
    st = pw_xfer_eval(NULL, s->x0, s->z0, s->x1, s->z1, s->trail, s->tsub, s->drail, s->dsub, v, NULL);
    val = strchr(v, ':');
    val = val ? val + 1 : v;
    while (*val == ' ') val++;
    return sw_row(li, SC3TR(ho_spanish(), "xferhint.row", "Transbordo:", "Interchange:"), val, st != 2);
}

static void pw_install(void) {
    char e[8];
    if (GetEnvironmentVariableA("SC3RESIZE_PLACEHINTS_WATER", e, sizeof(e))) g_pw = atoi(e);
    if (GetEnvironmentVariableA("SC3RESIZE_PLACEHINTS_XFER", e, sizeof(e))) g_pw_xfer = atoi(e);
    logf("PLACEHINTS> water source hint %s, rail-to-subway interchange hint %s", g_pw ? "on" : "off (WATER=0)", g_pw_xfer ? "on" : "off (XFER=0)");
}
