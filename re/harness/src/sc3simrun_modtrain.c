/* ============================================================ MODTRAIN (modern trains after a year)
 * Pitouk 2026-12-01 (Simtropolis): "the game keeps the old locomotive appearance even in the years past 2000 ... is
 * there any way to get a more modern locomotive after 1960?". Round 2026-12-02 stream moderntrain, notes in
 * re/sessions/STATUS_moderntrain.md and verify/moderntrain/RESULTS.md. Included by sc3simrun.c.
 *
 * Stock: the street sim's train producer tick STRTSIM 0x10017a36 calls CreateATrain 0x100175c9 (`call` at 0x10017a4c,
 * ecx = producer) `[CONFIRMED @ STRTSIM 0x10017a36]`. CreateATrain picks one train type at random from the producer's
 * attrib (producer +4): RandomUint32Uniform((attrib+0x24 - attrib+0x20) / 0x34), entry = attrib+0x20 + n * 0x34, then
 * creates loco (+0), one of list A (+0x04), 1..4 of list C (+0x1c), 1..5 of list B (+0x10) and one of list D (+0x28),
 * each list a {first, last, end} vector of u32 vehicle ids (VATTRIB.IXF instances, key {0xc25c2bf7, 0x025c2c45, id})
 * `[CONFIRMED @ STRTSIM 0x100175c9]`. The types come from Apps/Res/TRNPROD.IXF instance 1, parsed by 0x10017b12.
 * Every stock type starts with vehicle 59 (sprite 11994, a streamlined steam engine); three of four add vehicle 60
 * (the coal tender). No other locomotive art exists in the game files. The subway unit (vehicles 89 lead / 92 car,
 * both sprite 18098) is the one modern rail sprite, drawn at the same scale.
 *
 * MODTRAIN: when the city year is >= the cut-off, the call at 0x10017a4c runs CreateATrain with attrib+0x20..+0x28
 * pointed at the table below for that one call, then puts the game's three pointers back (also on a fault). The
 * game's own vectors are never written. Year = cISC3City vt+0x1e4 GetDate(&month, &day, &year)
 * `[CONFIRMED @ SIMCITY 0x100052fd: *param_3 = cRZDate::Year]`, city = *(SC3U.exe+0xfa86c) +0x48 (vtable SIMCITY
 * 0x10013260), as FREEZE reads it. Before the year (or with no city) the call is the stock one, byte for byte.
 *
 * Modern table (stock vehicle ids only, no new art):
 *   EMU x2   89 + one 92 + 1..5 of 92                      (electric multiple unit, 3..7 units)
 *   freight  89 + 1..4 of 68/91/58 + 1..5 of 63/64          (tanker, lumber, pipe; boxcar, gondola)
 *   freight  89 + 1..4 of 68/58/91
 * No coal tender, no caboose, no 1930s coaches. Stock: two of four types carry passenger cars, so the share is kept.
 * Vehicle 89's sound id is 169, whose line is commented out in Res/Sound/AUDIO.INI, so the modern lead unit has no
 * train sound defined (not listened to; stock subway units are placed with the same id).
 *
 * Switch: simrun.ini [modtrain] enabled=1 year=1960. Env SC3SIMRUN_MODTRAIN=0 = stock (call site untouched),
 *   SC3SIMRUN_MODTRAIN_YEAR=<n>. Mods page row "Modern trains after 1960" (sc3resize MODTOGGLE) writes
 *   [env] SC3SIMRUN_MODTRAIN=0 when unchecked.
 * Exports: sc3simrun_modtrain(DWORD out[6]) = calls, modern, stock, faults, last year read, cut-off;
 *   sc3simrun_modtrain_year(y) sets the cut-off at run time (y < 0 only reads), returns the old one (A/B in one game). */

#define MT_CALL_RVA  0x17a4c
#define MT_FUNC_RVA  0x175c9

typedef struct { DWORD *first, *last, *end; } MT_VEC;
typedef struct { DWORD loco; MT_VEC a, b, c, d; } MT_TTYPE;   /* cSSTrainProducerAttrib::tTrainType, 0x34 bytes */

static int g_mtr_on = 1, g_mtr_armed;
static volatile LONG g_mtr_year = 1960;
static volatile LONG g_mtr_calls, g_mtr_modern, g_mtr_stock, g_mtr_fault, g_mtr_lastyear;
static BYTE *g_mtr_strt, *g_mtr_simcity;
static void *g_mtr_orig;

static DWORD k_mtr_emu[]   = { 92 };
static DWORD k_mtr_frc1[]  = { 68, 91, 58 };
static DWORD k_mtr_frb1[]  = { 63, 64 };
static DWORD k_mtr_frc2[]  = { 68, 58, 91 };
#define MTV(a) { (a), (a) + sizeof(a) / sizeof((a)[0]), (a) + sizeof(a) / sizeof((a)[0]) }
#define MTV0   { NULL, NULL, NULL }
static MT_TTYPE k_mtr_types[] = {
    { 89, MTV(k_mtr_emu), MTV(k_mtr_emu), MTV0, MTV0 },          /* loco, A (one), B (1..5), C (1..4), D (one) */
    { 89, MTV(k_mtr_emu), MTV(k_mtr_emu), MTV0, MTV0 },
    { 89, MTV0, MTV(k_mtr_frb1), MTV(k_mtr_frc1), MTV0 },
    { 89, MTV0, MTV0, MTV(k_mtr_frc2), MTV0 },
};
#define MTR_NT ((int)(sizeof(k_mtr_types) / sizeof(k_mtr_types[0])))

static void modtrain_ini(const char *path) {
    char env[16];
    if (path[0]) {
        g_mtr_on = GetPrivateProfileIntA("modtrain", "enabled", 1, path) ? 1 : 0;
        g_mtr_year = (LONG)GetPrivateProfileIntA("modtrain", "year", 1960, path);
    }
    if (GetEnvironmentVariableA("SC3SIMRUN_MODTRAIN", env, sizeof(env))) g_mtr_on = env[0] == '1';
    if (GetEnvironmentVariableA("SC3SIMRUN_MODTRAIN_YEAR", env, sizeof(env))) g_mtr_year = atoi(env);
}

/* city year, or -1 (no city, unknown vtable, fault). Game thread (the street sim tick). */
static LONG mtr_year(void) {
    BYTE *app, *city;
    DWORD *vt, m = 0, d = 0, y = 0;
    typedef void (__fastcall *GETDATE)(void *self, void *edx, DWORD *m, DWORD *d, DWORD *y);
    if (!g_exe || !g_mtr_simcity) return -1;
    app = *(BYTE **)(g_exe + 0xfa86c);
    if (!app) return -1;
    city = *(BYTE **)(app + 0x48);
    if (!city || *(DWORD *)city != (DWORD)g_mtr_simcity + 0x13260) return -1;
    vt = *(DWORD **)city;
    ((GETDATE)vt[0x1e4 / 4])(city, NULL, &m, &d, &y);
    return (LONG)y;
}

/* replaces `call 0x100175c9` at STRTSIM 0x10017a4c; ecx = producer, no stack args */
static void __fastcall mtr_create(BYTE *prod, void *edx) {
    typedef void (__fastcall *CREATE)(BYTE *self, void *edx);
    BYTE *attr = NULL;
    DWORD save[3];
    LONG y = -1;
    int modern = 0;
    InterlockedIncrement(&g_mtr_calls);
    __try {
        attr = *(BYTE **)(prod + 4);
        y = mtr_year();
        modern = attr && y >= 0 && y >= g_mtr_year;
    } __except (EXCEPTION_EXECUTE_HANDLER) { modern = 0; InterlockedIncrement(&g_mtr_fault); }
    g_mtr_lastyear = y;
    if (g_mtr_calls <= 40 || g_mtr_calls % 100 == 0) {   /* where: the producer's end cap, occupant vt+0xbc(&x, &z) */
        typedef void (__fastcall *LOC)(void *self, void *edx, LONG *x, LONG *z);
        LONG x = -1, z = -1;
        __try { BYTE *occ = *(BYTE **)(prod + 0x14); if (occ) ((LOC)(*(DWORD **)occ)[0xbc / 4])(occ, NULL, &x, &z); }
        __except (EXCEPTION_EXECUTE_HANDLER) { x = z = -2; }
        logf("MODTRAIN> train producer tick %ld at end cap (%ld, %ld), city year %ld, cut-off %ld: %s",
             g_mtr_calls, x, z, y, g_mtr_year, modern ? "modern" : "stock");
    }
    if (!modern) { InterlockedIncrement(&g_mtr_stock); ((CREATE)g_mtr_orig)(prod, edx); return; }
    InterlockedIncrement(&g_mtr_modern);
    memcpy(save, attr + 0x20, sizeof(save));
    *(MT_TTYPE **)(attr + 0x20) = &k_mtr_types[0];
    *(MT_TTYPE **)(attr + 0x24) = &k_mtr_types[MTR_NT];
    *(MT_TTYPE **)(attr + 0x28) = &k_mtr_types[MTR_NT];
    __try { ((CREATE)g_mtr_orig)(prod, edx); }
    __finally { memcpy(attr + 0x20, save, sizeof(save)); }
}

static int modtrain_arm(HMODULE strt, HMODULE simcity) {
    static const BYTE body[] = { 0x55, 0x8b, 0xec, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00 };   /* push ebp / mov ebp,esp / sub esp,0x98 */
    BYTE *S = (BYTE *)strt, *site = S + MT_CALL_RVA, *fn = S + MT_FUNC_RVA;
    DWORD old;
    if (!g_exe) g_exe = (BYTE *)GetModuleHandleA(NULL);
    if (IsBadReadPtr(site, 5) || site[0] != 0xe8 || site + 5 + *(LONG *)(site + 1) != fn) {
        logf("MODTRAIN> STRTSIM+0x%lx is not `call 0x100175c9` - NOT armed (another patch or another build)", (DWORD)MT_CALL_RVA);
        return 0;
    }
    if (IsBadReadPtr(fn, sizeof(body)) || memcmp(fn, body, sizeof(body))) {
        logf("MODTRAIN> CreateATrain STRTSIM+0x%lx prologue differs from shipped - NOT armed", (DWORD)MT_FUNC_RVA);
        return 0;
    }
    g_mtr_strt = S; g_mtr_simcity = (BYTE *)simcity; g_mtr_orig = fn;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(LONG *)(site + 1) = (LONG)((BYTE *)mtr_create - (site + 5));
    /* no restore (task onramp): a restore can land mid-write in another mod on the same page */
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    g_mtr_armed = 1;
    return 1;
}

__declspec(dllexport) void __cdecl sc3simrun_modtrain(DWORD *out) {
    out[0] = (DWORD)g_mtr_calls; out[1] = (DWORD)g_mtr_modern; out[2] = (DWORD)g_mtr_stock;
    out[3] = (DWORD)g_mtr_fault; out[4] = (DWORD)g_mtr_lastyear; out[5] = (DWORD)g_mtr_year;
}

__declspec(dllexport) int __cdecl sc3simrun_modtrain_year(int y) {
    int was = (int)g_mtr_year;
    if (y >= 0) {
        InterlockedExchange(&g_mtr_year, y);
        logf("MODTRAIN> cut-off year %d -> %d (calls %ld, modern %ld, stock %ld, last city year %ld)",
             was, y, g_mtr_calls, g_mtr_modern, g_mtr_stock, g_mtr_lastyear);
    }
    return was;
}
