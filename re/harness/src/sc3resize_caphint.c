/* ======================================================================================================== CAPHINT
 * (child capacityhint 2026-12-05, owner: "when placing a hospital show how many beds the city has and how many this one
 * adds; same for buildings with similar figures"). #included by sc3resize_placehints.c, before the label wrap, which
 * adds the text as a group of the cost label of the building tools (always shown, no Shift needed). Display only: it
 * reads the game's own figures and never writes sim state (see PRIME below). Evidence: verify/capacityhint/RESULTS.md,
 * re/sessions/STATUS_capacityhint.md.
 *
 * The building: the tool's agent type (SIMGEOM building tool key tool+0x108 -> attrib vt+0x50, as placehints) tested
 * with the agent type tree IsA (app SIMRCI 0x1003ceec() vt+0x40, tree vt+0x24(ancestor, type)), types from
 * SC3 CitySim.ini [AgentTypes]. City counts: building layer (city vt+0x138, vtable SIMGEOM 0x100292c0) vt+0x60(type) =
 * SIMGEOM 0x10003d85, the count map DAT_10030910 that 0x10003c3b / 0x10003d34 raise / lower for every tracked group
 * equal to or an ancestor of the occupant's type (groups = SC3BuildingLayer.ini [BUILDING_TRACKING_GROUPS], -1 = not
 * tracked) [CONFIRMED @ SIMGEOM 0x10003c3b, 0x10003d85].
 *
 *  kind           types (IsA)      this building adds                                 city now
 *  hospital       13310            beds SIMRCI DAT_100573c4 (SC3Tune [Hospital]       beds res iface vt+0x60, patients vt+0x48
 *                                  OptimalBedCount; every hospital's +0x34 =
 *                                  this global, funding scales doctors only,
 *                                  SIMRCI 0x10006c12)
 *  school         13010            places DAT_10057474 ([School] OptimalDeskCount)    places vt+0x64, pupils vt+0x50
 *  college        13873            places DAT_100572f4 ([College] OptimalDeskCount)   places vt+0x68, students vt+0x58
 *  library        14130            places DAT_1005741c ([Library] PopServed)          places res +0x67c
 *  museum         14140            places DAT_1005745c ([Museum] PopServed)           places res +0x680
 *     (res iface = city vt+0x17c, vtable SIMRCI 0x1004c99c; the monthly pass 0x10024347 sums each list's per-building
 *      figure into +0x668 / +0x670 / +0x678 / +0x67c / +0x680, sc3resize_vdbars.c)
 *  police         13130            1 station                                          count(13130)
 *  fire           13002            1 station                                          count(13002)
 *  jail           13881            places SIMSERV DAT_1002426c ([Jail] InmateCapacity, count(13881) x the same global (the jail
 *                                  one global for every jail: the jail query          query compares every jail with it)
 *                                  0x10003a56 compares obj+0x24 inmates with it)
 *  waste to energy 12853 (before power: it IsA 12101) garbage SIMECO DAT_10020254 (SC3PowerLayer [WasteToEnergyPowerPlant]
 *                                  OptimalGarbageCap x 30, the game's per-type getter 0x10009396) + power as below
 *  power plant    12101            capacity: SIMUTIL map DAT_10028a00 (type -> SC3PowerLayer [PowerPlantCapacities],
 *                                  filled by 0x1000453a, read by 0x100038b7) | supply power layer base+0x70, demand
 *                                  pw vt+0x5c (power iface city vt+0x150 = base + 0x14, vtable SIMUTIL 0x10020550)
 *  water pump / desalination / tower  12810 / 12830 / 12840: base capacity SIMUTIL DAT_10028574 / 78 / 70 (the game's
 *                                  per-type getter 0x100100bb, SC3WaterLayer [TuningParameters]) | supply int64
 *                                  plumbing +0xb0, delivered +0xb8 (city vt+0x154, vtable SIMUTIL 0x10022944)
 *  water treatment 12820           SIMUTIL DAT_100281e0 ([WaterTreatment] OptimalPollutionCap) x 30 a month (the
 *                                  SIMECO pass spends item vt+0x34 x 30, sc3resize_vdbars.c) | water pollution
 *                                  produced / treated last month po+0xe8 / +0xec (po = city vt+0x16c, SIMECO 0x1001b984)
 *  incinerator    12852            garbage SIMECO DAT_10020250 ([Incinerator] OptimalGarbageCap x 30) | garbage made /
 *                                  incinerated last month = the game's own LastMonth getters (pollution iface slots 53 / 57,
 *                                  SIMECO 0x100091a5 / 0x100092c1): int64 po+0x18c / +0x30c + slot * 8, slot = the
 *                                  closed month from city vt+0x1e4 (month 1 -> 11, else month - 2), as gn_key
 *  recycling      12851            [RecyclingCenter] OptimalPctReduction SIMECO DAT_100201f4, OptimalPopServed
 *                                  DAT_100201f8 | garbage made / recycled last month (slot 56, SIMECO 0x1000927a:
 *                                  po+0x2ac). Waste to energy: converted to energy last month (slot 58, 0x10009308:
 *                                  po+0x36c). sc3resize_graphs.c read base+0x388 = po+0x36c as "recycled" until
 *                                  garbgraph 2026-12-09; it now reads base+0x2c8 for Recycled, +0x388 its own line
 *
 * Skipped: landfill, airport, seaport (zones, not building tools; airport / seaport capacity is in the placehints zone
 * hint); universities and the other college-like rewards (13870..13874: which sim class the game builds for them was not
 * read, so their places are not claimed); parks, rewards, stations (placehints has the station hint).
 *
 * PRIME. The SIMRCI / SIMSERV / SIMECO / SIMUTIL per-building globals above (except power, water supply, incinerator
 * and waste to energy, which their layers' StaticInit loads) are read from the INI by the FIRST constructor of that
 * class in the session (guard byte), until then they hold the DLL's built-in defaults (SIMRCI hospital 500 against the
 * INI's 1500, measured from the PE). With the guard clear this block runs that constructor once on its own scratch
 * buffer and then puts every global that constructor writes (and the guard) back as they were, so the game loads them
 * itself later exactly as stock and the sim never sees a changed value; the value read is cached. Constructors and
 * the globals each writes [CONFIRMED @ the decomp]: hospital 0x10006416 (0x100573c4..d8, guard 0x100585a8), school
 * 0x10009eed (0x10057474..8c, 0x100585d4), college 0x10004c2a (0x100572f4..0c, 0x1005859c), library 0x1000793d
 * (0x1005741c..28, 0x100585b4), museum 0x10008aae (0x1005745c..68, 0x100585c0), jail SIMSERV 0x1000357e (0x1002426c,
 * 70, 0x1002494c), recycling SIMECO 0x1000302b (0x100201f4..00, 0x1002080c), water treatment SIMUTIL 0x10001082
 * (0x100281e0..e8, 0x10028978). Each only builds vtables, zeroes fields and reads the INI (bases SIMRCI 0x1003e1e1,
 * SIMSERV 0x10015c4f, SIMECO 0x100138d7, SIMUTIL 0x1001871b: field writes only).
 *
 * SC3RESIZE_CAPHINT=0: nothing. _LOG=1 (or SC3RESIZE_PLACEHINTS_LOG=1): one line per change of the text. */
static int   g_ch = 1, g_ch_log;
static DWORD g_ch_type;          /* agent type of the building tool's last preview, 0 = none (game thread) */
static BYTE *g_ch_tool;          /* that tool */
static char  g_ch_last[260];

enum { CH_NONE, CH_HOSP, CH_SCHOOL, CH_COLLEGE, CH_LIB, CH_MUS, CH_POLICE, CH_FIRE, CH_JAIL, CH_WTE, CH_POWER,
       CH_PUMP, CH_DESAL, CH_TOWER, CH_TREAT, CH_INCIN, CH_RECYC };
static const DWORD k_ch_types[][2] = {   /* IsA order: waste to energy before power plant (12853 is a 12101) */
    { 13310, CH_HOSP }, { 13010, CH_SCHOOL }, { 13873, CH_COLLEGE }, { 14130, CH_LIB }, { 14140, CH_MUS },
    { 13130, CH_POLICE }, { 13002, CH_FIRE }, { 13881, CH_JAIL }, { 12853, CH_WTE }, { 12101, CH_POWER },
    { 12810, CH_PUMP }, { 12830, CH_DESAL }, { 12840, CH_TOWER }, { 12820, CH_TREAT }, { 12852, CH_INCIN },
    { 12851, CH_RECYC } };

static int ch_isa(DWORD base, DWORD type) {
    void *app, *tree;
    if (base == type) return 1;
    app = ((PH_FN0)(g_ph_rci + 0x3ceec))();
    tree = app ? (void *)ho_v(app, 0x40, 0, 0, 0, 0, 0, 0) : NULL;
    return tree && (ho_v(tree, 0x24, 2, base, type, 0, 0, 0) & 0xff);
}
static int ch_kind(DWORD type) {
    static DWORD ct = 0xffffffff; static int ck;
    int i;
    if (type == ct) return ck;
    ck = CH_NONE;
    for (i = 0; i < (int)(sizeof(k_ch_types) / sizeof(k_ch_types[0])); i++)
        if (ch_isa(k_ch_types[i][0], type)) { ck = (int)k_ch_types[i][1]; break; }
    ct = type;
    return ck;
}

/* ---------------------------------------------------------------------------------------------- PRIME */
typedef void *(__fastcall *CH_CTOR)(void *self);
typedef struct { const char *mod; DWORD ctor, lo, hi, guard, val; } CH_PRIME;
static CH_PRIME k_ch_prime[] = {   /* index = kind order below (ch_prime_idx) */
    { "SIMRCI.DLL",  0x10006416, 0x100573c4, 0x100573dc, 0x100585a8, 0x100573c4 },   /* hospital beds */
    { "SIMRCI.DLL",  0x10009eed, 0x10057474, 0x10057490, 0x100585d4, 0x10057474 },   /* school places */
    { "SIMRCI.DLL",  0x10004c2a, 0x100572f4, 0x10057310, 0x1005859c, 0x100572f4 },   /* college places */
    { "SIMRCI.DLL",  0x1000793d, 0x1005741c, 0x1005742c, 0x100585b4, 0x1005741c },   /* library PopServed */
    { "SIMRCI.DLL",  0x10008aae, 0x1005745c, 0x1005746c, 0x100585c0, 0x1005745c },   /* museum PopServed */
    { "SIMSERV.DLL", 0x1000357e, 0x1002426c, 0x10024274, 0x1002494c, 0x1002426c },   /* jail InmateCapacity */
    { "SIMECO.DLL",  0x1000302b, 0x100201f4, 0x10020204, 0x1002080c, 0x100201f4 },   /* recycling pct (+4 PopServed) */
    { "SIMUTIL.DLL", 0x10001082, 0x100281e0, 0x100281ec, 0x10028978, 0x100281e0 } }; /* treatment OptimalPollutionCap */
#define CH_NPRIME (sizeof(k_ch_prime) / sizeof(k_ch_prime[0]))
static DWORD g_ch_pv[CH_NPRIME][2];   /* cached: the global (and the next one) after the INI load */
static int   g_ch_pdone[CH_NPRIME];   /* 1 = read, -1 = failed */

/* the INI value of a lazily loaded per-building global: the live one when the game already loaded it, else the
   constructor's load with every global it writes put back (see PRIME) */
static int ch_prime(int i, DWORD *v0, DWORD *v1) {
    CH_PRIME *p = &k_ch_prime[i];
    BYTE *m = (BYTE *)GetModuleHandleA(p->mod), save[0x40], gsave;
    static BYTE obj[0x200];   /* scratch object for the constructor, never used again (largest: 0x4c) */
    if (!m || p->hi - p->lo > sizeof(save)) return 0;
    if (*(m + (p->guard - 0x10000000))) {   /* the game has loaded the INI: read the live value */
        *v0 = *(DWORD *)(m + (p->val - 0x10000000)); *v1 = *(DWORD *)(m + (p->val + 4 - 0x10000000));
        g_ch_pv[i][0] = *v0; g_ch_pv[i][1] = *v1; g_ch_pdone[i] = 1;
        return 1;
    }
    if (g_ch_pdone[i]) { *v0 = g_ch_pv[i][0]; *v1 = g_ch_pv[i][1]; return g_ch_pdone[i] > 0; }
    memcpy(save, m + (p->lo - 0x10000000), p->hi - p->lo);
    gsave = *(m + (p->guard - 0x10000000));
    g_ch_pdone[i] = -1;
    __try {
        memset(obj, 0, sizeof(obj));
        ((CH_CTOR)(m + (p->ctor - 0x10000000)))(obj);
        if (*(m + (p->guard - 0x10000000))) {
            g_ch_pv[i][0] = *(DWORD *)(m + (p->val - 0x10000000));
            g_ch_pv[i][1] = *(DWORD *)(m + (p->val + 4 - 0x10000000));
            g_ch_pdone[i] = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    {   DWORD old;   /* put back what the constructor wrote: the game loads it itself later, as stock */
        BYTE *a = m + (p->lo - 0x10000000);
        if (VirtualProtect(a, p->hi - p->lo, PAGE_READWRITE, &old)) {
            memcpy(a, save, p->hi - p->lo);
            VirtualProtect(a, p->hi - p->lo, old, &old);
        }
        *(m + (p->guard - 0x10000000)) = gsave; }
    if (g_ch_log) logf("CAPHINT> primed %s ctor 0x%08lX: value %lu (%lu), %s; live now 0x%08lX = %lu, guard %u", p->mod, p->ctor,
                       g_ch_pv[i][0], g_ch_pv[i][1], g_ch_pdone[i] > 0 ? "globals restored" : "FAILED, not shown", p->val,
                       *(DWORD *)(m + (p->val - 0x10000000)), *(m + (p->guard - 0x10000000)));
    *v0 = g_ch_pv[i][0]; *v1 = g_ch_pv[i][1];
    return g_ch_pdone[i] > 0;
}

/* ---------------------------------------------------------------------------------------------- city reads */
static BYTE *ch_iface(BYTE *city, DWORD slot, const char *mod, DWORD vt) {
    HMODULE h = GetModuleHandleA(mod);
    BYTE *p = (BYTE *)ho_v(city, slot, 0, 0, 0, 0, 0, 0);
    if (!p || !h || IsBadReadPtr(p, 4) || *(DWORD *)p != (DWORD)h + vt) return NULL;
    return p;
}
static LONG ch_count(BYTE *city, DWORD type) {   /* buildings of a tracked group, -1 = not tracked / no layer */
    BYTE *bl = ch_iface(city, 0x138, "SIMGEOM.DLL", 0x292c0);
    return bl ? (LONG)ho_v(bl, 0x60, 1, type, 0, 0, 0, 0) : -1;
}
static int ch_power_cap(DWORD type, DWORD *cap) {   /* SIMUTIL 0x100038b7: exact type in the map DAT_10028a00 */
    BYTE *ut = (BYTE *)GetModuleHandleA("SIMUTIL.DLL"), *head, *n;
    if (!ut) return 0;
    head = *(BYTE **)(ut + 0x28a00);
    if (!head || IsBadReadPtr(head, 0x10)) return 0;
    for (n = *(BYTE **)(head + 4); n && n != head && !IsBadReadPtr(n, 0x18); ) {
        DWORD k = *(DWORD *)(n + 0x10);
        if (k == type) { *cap = *(DWORD *)(n + 0x14); return 1; }
        n = *(BYTE **)(n + (k < type ? 0xc : 8));
    }
    return 0;
}
static void ch_num(char *o, __int64 v) {   /* full number, the language's thousands separator */
    char th = SC3TR(ho_spanish(), "cuadros.thousands_sep", ".", ",")[0], d[32];
    int n, i, j = 0, neg = v < 0;
    if (neg) v = -v;
    wsprintfA(d, "%lu", (DWORD)(v > 0xffffffffi64 ? 0xffffffffi64 : v));
    if (v > 0xffffffffi64) { DWORD hi = (DWORD)(v / 1000000000i64), lo = (DWORD)(v % 1000000000i64); wsprintfA(d, "%lu%09lu", hi, lo); }
    n = lstrlenA(d);
    if (neg) o[j++] = '-';
    for (i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) o[j++] = th; o[j++] = d[i]; }
    o[j] = 0;
}
static int ch_closed_month(BYTE *city) {   /* ring slot of the last closed month, as the graphs (gn_key) */
    int ci = -1;
    if (gn_key(city, &ci, NULL) < 0 || ci < 0 || ci > 11) return -1;
    return ci;
}

/* the capacity text for building type `type`, "" when it has none. Game thread (the label post). */
static void ch_text(DWORD type, char *t, int cap) {
    BYTE *city = gn_city(), *res, *pw, *wa, *po;
    int es = ho_spanish(), k = ch_kind(type), ci;
    char a[32], b[32], c[32], d[32];
    DWORD v0 = 0, v1 = 0;
    LONG n;
    t[0] = 0;
    if (!city || k == CH_NONE) return;
    switch (k) {
    case CH_HOSP: case CH_SCHOOL: case CH_COLLEGE: {
        static const DWORD sl[3][2] = { { 0x60, 0x48 }, { 0x64, 0x50 }, { 0x68, 0x58 } };   /* capacity, users */
        int i = k - CH_HOSP;
        if (!(res = ch_iface(city, 0x17c, "SIMRCI.DLL", 0x4c99c)) || !ch_prime(i, &v0, &v1)) return;
        ch_num(a, (LONG)ho_v(res, sl[i][0], 0, 0, 0, 0, 0, 0)); ch_num(b, v0);
        ch_num(c, (LONG)ho_v(res, sl[i][1], 0, 0, 0, 0, 0, 0));
        wsprintfA(t, i == 0 ? SC3TR(es, "caphint.hospital", "Camas: %s + %s (pacientes %s)", "Beds: %s + %s (patients %s)")
                   : i == 1 ? SC3TR(es, "caphint.school", "Plazas escolares: %s + %s (alumnos %s)", "School places: %s + %s (pupils %s)")
                            : SC3TR(es, "caphint.college", "Plazas universitarias: %s + %s (estudiantes %s)", "College places: %s + %s (students %s)"),
                  a, b, c);
        break; }
    case CH_LIB: case CH_MUS: {
        BYTE *rl = vb_res();
        int i = k == CH_LIB ? 3 : 4;
        if (!rl || !ch_prime(i, &v0, &v1)) return;
        ch_num(a, *(LONG *)(rl + (k == CH_LIB ? 0x67c : 0x680))); ch_num(b, v0);
        wsprintfA(t, k == CH_LIB ? SC3TR(es, "caphint.library", "Plazas de biblioteca: %s + %s", "Library places: %s + %s")
                                 : SC3TR(es, "caphint.museum", "Plazas de museo: %s + %s", "Museum places: %s + %s"), a, b);
        break; }
    case CH_POLICE: case CH_FIRE:
        if ((n = ch_count(city, k == CH_POLICE ? 13130 : 13002)) < 0) return;
        wsprintfA(t, k == CH_POLICE ? SC3TR(es, "caphint.police", "Comisar\xed" "as: %ld + 1", "Police stations: %ld + 1")
                                    : SC3TR(es, "caphint.fire", "Estaciones de bomberos: %ld + 1", "Fire stations: %ld + 1"), n);
        break;
    case CH_JAIL:
        if ((n = ch_count(city, 13881)) < 0 || !ch_prime(5, &v0, &v1)) return;
        ch_num(a, (__int64)n * v0); ch_num(b, v0);
        wsprintfA(t, SC3TR(es, "caphint.jail", "Plazas de c\xe1rcel: %s + %s (%ld c\xe1rceles)", "Jail places: %s + %s (%ld jails)"), a, b, n);
        break;
    case CH_WTE: case CH_POWER: {
        int g = 0;
        if (k == CH_WTE) {   /* garbage first, then the power line below */
            BYTE *eco = (BYTE *)GetModuleHandleA("SIMECO.DLL");
            if (eco && (po = ch_iface(city, 0x16c, "SIMECO.DLL", 0x1b984)) && (ci = ch_closed_month(city)) >= 0) {
                ch_num(a, *(__int64 *)(po + 0x18c + ci * 8)); ch_num(b, *(__int64 *)(po + 0x36c + ci * 8));
                ch_num(c, *(DWORD *)(eco + 0x20254));
                g = wsprintfA(t, SC3TR(es, "caphint.wte", "Basura el mes pasado: %s, a energí" "a %s  |  esta quema hasta %s al mes",
                                       "Garbage last month: %s, to energy %s  |  this burns up to %s a month"), a, b, c);
            }
        }
        if (!(pw = ch_iface(city, 0x150, "SIMUTIL.DLL", 0x20550)) || !ch_power_cap(type, &v0)) return;
        ch_num(a, *(LONG *)(pw - 0x14 + 0x70)); ch_num(b, v0); ch_num(c, (LONG)ho_v(pw, 0x5c, 0, 0, 0, 0, 0, 0));
        if (g) lstrcatA(t, "  |  ");
        wsprintfA(t + lstrlenA(t), SC3TR(es, "caphint.power", "Energ\xed" "a: %s + %s (demanda %s)", "Power: %s + %s (demand %s)"), a, b, c);
        break; }
    case CH_PUMP: case CH_DESAL: case CH_TOWER: {
        BYTE *ut = (BYTE *)GetModuleHandleA("SIMUTIL.DLL");
        if (!ut || !(wa = ch_iface(city, 0x154, "SIMUTIL.DLL", 0x22944))) return;
        v0 = *(DWORD *)(ut + (k == CH_PUMP ? 0x28574 : k == CH_DESAL ? 0x28578 : 0x28570));
        ch_num(a, *(__int64 *)(wa + 0xb0)); ch_num(b, v0); ch_num(c, *(__int64 *)(wa + 0xb8));
        wsprintfA(t, SC3TR(es, "caphint.water", "Agua: %s + hasta %s (entregada %s)", "Water: %s + up to %s (delivered %s)"), a, b, c);
        break; }
    case CH_TREAT:
        if (!(po = ch_iface(city, 0x16c, "SIMECO.DLL", 0x1b984)) || !ch_prime(7, &v0, &v1)) return;
        ch_num(a, *(LONG *)(po + 0xe8)); ch_num(b, *(LONG *)(po + 0xec)); ch_num(c, (__int64)v0 * 30);
        wsprintfA(t, SC3TR(es, "caphint.treatment", "Contaminaci\xf3n del agua el mes pasado: %s, tratada %s  |  esta trata hasta %s al mes",
                           "Water pollution last month: %s, treated %s  |  this treats up to %s a month"), a, b, c);
        break;
    case CH_INCIN: {
        BYTE *eco = (BYTE *)GetModuleHandleA("SIMECO.DLL");
        if (!eco || !(po = ch_iface(city, 0x16c, "SIMECO.DLL", 0x1b984)) || (ci = ch_closed_month(city)) < 0) return;
        ch_num(a, *(__int64 *)(po + 0x18c + ci * 8)); ch_num(b, *(__int64 *)(po + 0x30c + ci * 8));
        ch_num(c, *(DWORD *)(eco + 0x20250));
        wsprintfA(t, SC3TR(es, "caphint.incinerator", "Basura el mes pasado: %s, quemada %s  |  esta quema hasta %s al mes",
                           "Garbage last month: %s, burnt %s  |  this burns up to %s a month"), a, b, c);
        break; }
    case CH_RECYC:
        if (!(po = ch_iface(city, 0x16c, "SIMECO.DLL", 0x1b984)) || (ci = ch_closed_month(city)) < 0 || !ch_prime(6, &v0, &v1)) return;
        ch_num(a, *(__int64 *)(po + 0x18c + ci * 8)); ch_num(b, *(__int64 *)(po + 0x2ac + ci * 8)); ch_num(d, v1);
        wsprintfA(t, SC3TR(es, "caphint.recycling", "Basura el mes pasado: %s, reciclada %s  |  este recicla el %lu%% de la de hasta %s habitantes",
                           "Garbage last month: %s, recycled %s  |  this recycles %lu%% of it for up to %s people"), a, b, v0, d);
        break;
    }
    (void)cap;
    if (g_ch_log && lstrcmpA(g_ch_last, t)) {   /* + the building count of the kind's group, as a cross-check */
        DWORD base = 0; int q;
        for (q = 0; q < (int)(sizeof(k_ch_types) / sizeof(k_ch_types[0])); q++) if ((int)k_ch_types[q][1] == k) base = k_ch_types[q][0];
        lstrcpynA(g_ch_last, t, sizeof(g_ch_last));
        logf("CAPHINT> type %lu kind %d (%ld buildings of group %lu): %s", type, k, ch_count(city, base), base, t); }
}

/* the building tool's agent type, as ph_bprev reads it (0 = not a building tool / no attrib) */
static DWORD ch_tooltype(BYTE *tool) {
    void *attr = NULL, *db = *(void **)(g_ph_geom + 0x3092c);
    DWORD type;
    if (!tool || !db || tool[0x30]) return 0;
    if (!(ho_v(db, 0x24, 3, (DWORD)(tool + 0x108), 0xe075ef51, (DWORD)&attr, 0, 0) & 0xff) || !attr) return 0;
    type = ho_v(attr, 0x50, 0, 0, 0, 0, 0, 0);
    ho_v(attr, 0x08, 0, 0, 0, 0, 0, 0);
    return type;
}
