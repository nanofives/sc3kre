/* ================= REWLOCK (child rewlock, round 2026-12-01 landmarks, round 2; evidence re/analysis/CIVIC_REWARD.md
 * section 10, verify/rewlock/RESULTS.md). #included by sc3resize.c after sc3resize_lmlock.c, whose static helpers it calls
 * (lml_ok, lml_next, lml_num, lml_setuint, lml_settext, lml_notice_name); sc3resize_lmlock.c itself is not
 * changed. On by default (owner 2026-12-01 asked for the view, not for a change of rules): sc3resize.ini [buildings]
 * rewlock=0 or SC3RESIZE_REWLOCK=0 turns it off. [buildings] rewlock_secrets=1 (SC3RESIZE_REWLOCK_SECRETS=1) also lists
 * the Castle (19999), a secret reward, while it is locked.
 *
 * Owner 2026-12-01: the Rewards list also shows the rewards that are still locked, greyed, with their condition as text,
 * the way LMLOCK rows read. OK cannot place a locked one.
 *
 * What the stock game does (SIMADV, City Planner advisor, class 2, ctor 0x10006656; offsets on its base):
 *   list   0x1000b067 answers the catalog's city message {0x2dc6d7f, 0x62e92553} with 0x1000b1dd (call at 0x1000b0a8):
 *          one item per reward of the map at +0xb0 with placed (item vt+0x44) == 0 and unlocked (vt+0x40) == 1 (or the
 *          dead +0x30d branch). Item: catalog NewItem vt+0x1c, string 0x2ebe76b = item vt+0x20, key 0xba64f91e /
 *          0xfa64f93a / 0xfa64f957 = item vt+0x28, string 0x2ebe7cb = item vt+0x10, AddItem vt+0x18.
 *   unlock 0x1000a324 (table in CIVIC_REWARD.md 10.1): population +0x1f8, year +0x204, funds i64 +0x1f0, EQ +0x1fc,
 *          LE +0x1fd, airports +0x21c (building layer vt+0x60(12310)), parks +0x230 (vt+0x60(14310)), industrial supply
 *          +0x1bc (valve 8000 vt+0x28, read by the Lighthouse and National Park rows instead of the population),
 *          ordinances Tourist Promotion +0x1aa and Pro-Reading +0x1ac; ini thresholds +0xcc parks, +0xd0 airports,
 *          +0xd4 LE, +0xd5 EQ (R&D), +0xd6 EQ (University), i64 +0xe0 funds (loader 0x10007989).
 *   grey   the catalog's "not available" state exists only for landmarks: row builder 0x10068abd and selection
 *          0x10069281 test mode == 0x22e92581 before reading item uint 0xc2ebe7d0 (LANDMARK_LOCKS.md 1).
 *
 * Hooks (agreed with the orchestrator 2026-12-01; no other mod patches these, checked over re/harness/src):
 *   SIMADV 0x1000b0a8  call 0x1000b1dd -> rwk_fill: the stock fill, then one item per reward with placed 0 and
 *                      unlocked 0, built as 0x1000b1dd builds its items, plus uint 0xc2ebe7d0 = 2. Appended after the
 *                      stock rows (insertion order: the catalog's sort property +0x14 is 0).
 *   SIMUI  0x10068abd  cmp [edi+0x24], 0x22e92581 (7 bytes) -> rwk_bld_stub: Rewards mode also takes the landmark path,
 *                      which greys a row whose 0xc2ebe7d0 != 0 ("#7D81B5" prefix). Stock reward items have no such
 *                      property (GetUint 0), so only our rows change.
 *   SIMUI  0x10069281  cmp [esi+0x24], 0x22e92581 (7 bytes) -> rwk_sel_stub: in Rewards mode rwk_select runs when the
 *                      list holds one of our rows: a locked row gets the condition in the description block +0x54
 *                      (8 lines; the label +0x58 that LMLOCK uses holds 4) and an empty label, OK (obj+0x64 vt+0x1c) vt+0xf4(2, 0), grey texts and obj+0x29 = 0, the same
 *                      effect as the landmark block 0x10069292..0x10069408; an open row gets OK (2, 1), default colours
 *                      and obj+0x29 = 1. Both leave through 0x100694d3, the stock exit of the other modes. A list with
 *                      none of our rows runs the stock instructions (obj+0x29 = 1, 0x100694d3). OK and double click
 *                      need obj+0x29 (winproc 0x1006751b), so a locked row cannot be placed.
 */

#define RWK_MODE      0x62e92553   /* the Rewards catalog mode */
#define RWK_MODE_LM   0x22e92581   /* the landmark catalog mode */
#define RWK_P_STATE   0xc2ebe7d0   /* item uint: 2 = our locked row */
#define RWK_CASTLE    19999

static int g_rewlock = 1;          /* sc3resize.ini [buildings] rewlock, SC3RESIZE_REWLOCK */
static int g_rwk_secrets;          /* [buildings] rewlock_secrets, SC3RESIZE_REWLOCK_SECRETS */
static int g_rwk_log = 1;          /* SC3RESIZE_REWLOCK_LOG: 2 = every row */
static BYTE *g_rwk_adv, *g_rwk_A, *g_rwk_S;
static DWORD g_rwk_fill_fn, g_rwk_bld_lm, g_rwk_bld_off, g_rwk_sel_lm, g_rwk_sel_exit;

/* ------------------------------------------------------------------------------------------- game reads */
/* a text record of the loaded language: SIMUI resource key 0x1008ebbd(id, group) (type 0x2026960b), 0x1008ebf9 copies
   it into a SIMUI string (as the selection 0x10069029 reads "Ya existente"), 0x1008ebea frees the key */
static int rwk_resstr(DWORD id, DWORD group, char *out, int cap) {
    BYTE key[0x20], s[0x20];
    DWORD a[2];
    int n = 0;
    out[0] = 0;
    if (!g_rwk_S) return 0;
    __try {
        memset(key, 0, sizeof(key)); memset(s, 0, sizeof(s));
        a[0] = id; a[1] = group;
        rz_thiscall_ret(key, g_rwk_S + 0x8ebbd, a, 2);
        a[0] = (DWORD)s;
        rz_thiscall_ret(key, g_rwk_S + 0x8ebf9, a, 1);
        {   const char *b = *(const char **)(s + 4), *e = *(const char **)(s + 8);
            n = (b && e > b && !IsBadReadPtr(b, (UINT)(e - b))) ? (int)(e - b) : 0;
            if (n > cap - 1) n = cap - 1;
            if (n > 0) memcpy(out, b, n);
            out[n > 0 ? n : 0] = 0; }
        ho_str_free(s);
        rz_thiscall_ret(key, g_rwk_S + 0x8ebea, NULL, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { out[0] = 0; n = 0; }
    return n;
}

/* the game month 1..12 of the City Planner's date (+0x200, +0x204 = cISC3City::GetDate outs), with SC3U's own
   cRZDate(ulong, ulong) 0x00475d78 and cRZDate::Month 0x00476133, the pair 0x1000a324 uses (1-based: Mdy 0x00476051) */
static LONG rwk_month(BYTE *adv) {
    BYTE *X = (BYTE *)GetModuleHandleA(NULL), d[16];
    DWORD a[2];
    static const BYTE c0[4] = { 0x56, 0x8b, 0xf1, 0xff }, m0[4] = { 0x55, 0x8b, 0xec, 0x83 };
    if (!X || memcmp(X + 0x75d78, c0, 4) || memcmp(X + 0x76133, m0, 4)) return 0;
    __try {
        memset(d, 0, sizeof(d));
        a[0] = *(DWORD *)(adv + 0x200); a[1] = *(DWORD *)(adv + 0x204);
        rz_thiscall_ret(d, X + 0x75d78, a, 2);
        return (LONG)rz_thiscall_ret(d, X + 0x76133, NULL, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

/* cISC3AppPreferences::GetCountry (vt+0x7c), prefs from SIMADV SL::Prefs 0x10029f6e (app vt+0x60) */
static LONG rwk_country(void) {
    void *p;
    if (!g_rwk_A || g_rwk_A[0x29f6e] != 0xe8) return -1;
    __try { p = ((void *(__cdecl *)(void))(g_rwk_A + 0x29f6e))(); return p ? (LONG)ho_v(p, 0x7c, 0, 0, 0, 0, 0, 0) : -1; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

/* an ordinance's state through the object the snapshot 0x100094e7 asks (snapshot +0x2d8 = base+0x2dc, vt+0xc(id)) */
static int rwk_ordinance(BYTE *adv, DWORD id) {
    void *o = lml_ok(adv, 0x2e0) ? *(void **)(adv + 0x2dc) : NULL;
    return lml_ok(o, 4) ? (int)(ho_v(o, 0x0c, 1, id, 0, 0, 0, 0) & 0xff) : -1;
}

/* the reward item behind a catalog key (walk the map, compare item vt+0x28) */
static void *rwk_item_of(BYTE *adv, const DWORD key[3], DWORD *type) {
    BYTE *head, *n;
    int guard;
    if (!lml_ok(adv, 0x2e0)) return NULL;
    head = *(BYTE **)(adv + 0xb0);
    if (!lml_ok(head, 0x10)) return NULL;
    for (n = *(BYTE **)(head + 8), guard = 0; n != head && guard < 4096; n = lml_next(n), guard++) {
        void *it = *(void **)(n + 0x14);
        DWORD *k = lml_ok(it, 4) ? (DWORD *)ho_v(it, 0x28, 0, 0, 0, 0, 0, 0) : NULL;
        if (lml_ok(k, 12) && k[0] == key[0] && k[1] == key[1] && k[2] == key[2]) { if (type) *type = *(DWORD *)(n + 0x10); return it; }
    }
    return NULL;
}

static BYTE rwk_b(void *it, DWORD slot) { BYTE *p = (BYTE *)ho_v(it, slot, 0, 0, 0, 0, 0, 0); return lml_ok(p, 1) ? *p : 0; }
static DWORD rwk_u(void *it, DWORD slot) { DWORD *p = (DWORD *)ho_v(it, slot, 0, 0, 0, 0, 0, 0); return lml_ok(p, 4) ? *p : 0; }

/* ------------------------------------------------------------------------------------------- text */
static const SC3TXT k_rwk_month[12] = {
    { SC3KEY("rewlock.m1"), "enero", "January" },      { SC3KEY("rewlock.m2"), "febrero", "February" },
    { SC3KEY("rewlock.m3"), "marzo", "March" },        { SC3KEY("rewlock.m4"), "abril", "April" },
    { SC3KEY("rewlock.m5"), "mayo", "May" },           { SC3KEY("rewlock.m6"), "junio", "June" },
    { SC3KEY("rewlock.m7"), "julio", "July" },         { SC3KEY("rewlock.m8"), "agosto", "August" },
    { SC3KEY("rewlock.m9"), "septiembre", "September" }, { SC3KEY("rewlock.m10"), "octubre", "October" },
    { SC3KEY("rewlock.m11"), "noviembre", "November" }, { SC3KEY("rewlock.m12"), "diciembre", "December" } };
static const char *rwk_mname(LONG m, int es) { return (m >= 1 && m <= 12) ? sc3lang_txt(es, &k_rwk_month[m - 1]) : "?"; }

typedef struct { char t[600]; int w, n; int es; } RWK_TXT;
static void rwk_add(RWK_TXT *x, const char *s) {
    if (x->w < (int)sizeof(x->t) - 2) x->w += wsprintfA(x->t + x->w, "%s%.200s", x->n ? ", " : "", s);
    x->n++;
}
/* "<what> (hoy <today>)": what already formatted with the number the code needs */
static void rwk_add_now(RWK_TXT *x, const char *what, const char *now) {
    char t[260];
    wsprintfA(t, SC3TR(x->es, "rewlock.now", "%.180s (hoy %.40s)", "%.180s (now %.40s)"), what, now);
    rwk_add(x, t);
}
static void rwk_add_n(RWK_TXT *x, const char *fmt_es_en, __int64 need, __int64 have, int plain) {
    char a[32], h[32], w[200];
    if (plain) { wsprintfA(a, "%ld", (LONG)need); wsprintfA(h, "%ld", (LONG)have); }
    else { lml_num(a, need, x->es); lml_num(h, have, x->es); }
    wsprintfA(w, fmt_es_en, a);
    rwk_add_now(x, w, h);
}

typedef struct {
    LONG pop, year, eq, le, parks, airports, month;
    DWORD ind;
    __int64 funds;
    int eq_univ, eq_rd, le_med, parks_np, airports_sp;
    __int64 funds_se;
    int tourist, reading;
} RWK_CITY;

static void rwk_snapshot(BYTE *adv, RWK_CITY *c) {
    memset(c, 0, sizeof(*c));
    if (!lml_ok(adv, 0x2e0)) return;
    __try {
        c->pop = *(LONG *)(adv + 0x1f8);        c->year = *(LONG *)(adv + 0x204);
        c->funds = *(__int64 *)(adv + 0x1f0);
        c->eq = adv[0x1fc];                      c->le = adv[0x1fd];
        c->airports = *(LONG *)(adv + 0x21c);    c->parks = *(LONG *)(adv + 0x230);
        c->ind = *(DWORD *)(adv + 0x1bc);
        c->tourist = adv[0x1aa];                 c->reading = adv[0x1ac];
        c->parks_np = *(int *)(adv + 0xcc);      c->airports_sp = *(int *)(adv + 0xd0);
        c->le_med = adv[0xd4];                   c->eq_rd = adv[0xd5];   c->eq_univ = adv[0xd6];
        c->funds_se = *(__int64 *)(adv + 0xe0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    c->month = rwk_month(adv);
}

/* population and year columns, as 0x1000a324 tests them (a <= pop, b <= year); `base` = the field a is compared with */
static void rwk_pop_year(RWK_TXT *x, DWORD a, DWORD b, const RWK_CITY *c) {
    if (a > (DWORD)c->pop) rwk_add_n(x, SC3TR(x->es, "rewlock.pop", "%s habitantes", "population %s"), a, c->pop, 0);
    if (b > (DWORD)c->year) rwk_add_n(x, SC3TR(x->es, "rewlock.year", "a\xf1" "o %s", "year %s"), b, c->year, 1);
}

static void rwk_ord(RWK_TXT *x, DWORD txt_inst, const char *fallback) {
    char nm[96], t[160];
    if (!rwk_resstr(txt_inst, 0xc29a6083, nm, sizeof(nm))) lstrcpynA(nm, fallback, sizeof(nm));   /* SC3StringsSim, ordinance names */
    wsprintfA(t, SC3TR(x->es, "rewlock.ordinance", "la ordenanza %.80s", "the %.80s ordinance"), nm);
    rwk_add(x, t);
}

/* The label for a locked reward of `type` (item `it`): what 0x1000a324 / the deal and petition paths test, the unmet
   parts with today's value. Returns 0 when the reward should not be listed (the Castle without rewlock_secrets). */
static int rwk_text(BYTE *adv, DWORD type, void *it, char *out, int cap) {
    RWK_TXT x;
    RWK_CITY c;
    DWORD a = rwk_u(it, 0x34), b = rwk_u(it, 0x38), pet = rwk_u(it, 0x3c);
    int own = rwk_b(it, 0x48), deal = rwk_b(it, 0x4c), petition = 0, never = 0;
    const char *lead = SC3TR(ho_spanish(), "rewlock.lead", "Se desbloquea con", "Unlocks at");
    memset(&x, 0, sizeof(x));
    x.es = ho_spanish();
    rwk_snapshot(adv, &c);
    out[0] = 0;
    if (deal) {
        /* Budget advisor offer 0x1000548d: treasury under TREASURY_LOW (1,500) for MONTHS_TILL_BUSINESS_DEAL (3) months, the
           deal's year from [BUSINESS_DEALS2] (stock SYS.PAK values below), Casino also Legalized Gambling 0xa0d07129 */
        DWORD yr = type == 19001 ? 1950 : type == 19002 ? 1970 : type == 19003 ? 1915 : type == 19004 ? 1900 : 0;
        char f[40], h[40], t[260];
        if (type == RWK_CASTLE) {
            char hd[120];
            if (!g_rwk_secrets) return 0;
            if (!rwk_resstr(215, 0xc26dd29b, hd, sizeof(hd))) lstrcpyA(hd, "215");   /* Sc3StringsPetitionerHeading 215 */
            wsprintfA(out, SC3TR(x.es, "rewlock.castle", "Secreto: rechaza el trato de la petici\xf3" "n \"%.60s\" y escribe la palabra clave que te dan.",
                                 "Secret: reject the deal in the \"%.60s\" petition and type the codeword you are given."), hd);
            return 1;
        }
        if (!yr) { wsprintfA(out, SC3TR(x.es, "rewlock.deal_any", "Oferta de negocio: llega como petici\xf3" "n y se desbloquea al aceptarla.",
                                        "Business deal: it comes as a petition and unlocks when you accept it."));
                   return 1; }
        lml_num(f, 1500, x.es);
        lml_num(h, c.funds, x.es);
        if (c.funds < 1500) wsprintfA(t, SC3TR(x.es, "rewlock.deal", "Oferta de negocio: llega con el tesoro por debajo de $%s durante 3 meses",
                                               "Business deal: offered when the treasury stays under $%s for 3 months"), f);
        else wsprintfA(t, SC3TR(x.es, "rewlock.deal_now", "Oferta de negocio: llega con el tesoro por debajo de $%s (hoy $%s) durante 3 meses",
                                "Business deal: offered when the treasury stays under $%s (now $%s) for 3 months"), f, h);
        x.w = wsprintfA(x.t, "%s", t);
        if (yr > (DWORD)c.year) x.w += wsprintfA(x.t + x.w, SC3TR(x.es, "rewlock.deal_year_now", ", desde %lu (hoy %ld)", ", from %lu (now %ld)"), yr, c.year);
        else x.w += wsprintfA(x.t + x.w, SC3TR(x.es, "rewlock.deal_year", ", desde %lu", ", from %lu"), yr);
        if (type == 19003 && rwk_ordinance(adv, 0xa0d07129) != 1) {
            char nm[96];
            if (!rwk_resstr(121, 0xc29a6083, nm, sizeof(nm))) lstrcpyA(nm, "Legalized Gambling");
            x.w += wsprintfA(x.t + x.w, SC3TR(x.es, "rewlock.deal_ord", ", con la ordenanza %.80s", ", with the %.80s ordinance"), nm);
        }
        wsprintfA(out, SC3TR(x.es, "rewlock.deal_end", "%.400s. Se desbloquea al aceptarla.", "%.400s. It unlocks when you accept it."), x.t);
        return 1;
    }
    if (!own) {
        int direct = type == 1002 || type == 10110 || type == 10120 || type == 13005 || type == 13871 || type == 14150 || type == 14170;
#ifdef RW_TYPE_LO
        if (rw_is_ours(type)) direct = 1;   /* NEWREWARD: rw_stub at 0x1000a7fa unlocks our types on population and year */
#endif
        petition = type == 14370 || type == 11002 || type == 14600;   /* d = 0 rows answered through 0x1000abb2 */
        if (!direct && !petition) never = 1;
        rwk_pop_year(&x, a, b, &c);
    } else switch (type) {
    case 13874:   /* R&D: a, b, EQ > +0xd5 */
        rwk_pop_year(&x, a, b, &c);
        if (c.eq <= c.eq_rd) rwk_add_n(&x, SC3TR(x.es, "rewlock.eq_gt", "educaci\xf3" "n por encima de %s", "education above %s"), c.eq_rd, c.eq, 1);
        petition = 1; break;
    case 1002:    /* Stock Exchange: a, b, funds > +0xe0 */
        rwk_pop_year(&x, a, b, &c);
        if (c.funds <= c.funds_se) rwk_add_n(&x, SC3TR(x.es, "rewlock.funds_gt", "m\xe1" "s de $%s en el tesoro", "more than $%s in the treasury"), c.funds_se, c.funds, 0);
        break;
    case 11001: { /* Defense Contractor: a, b, the 11002 item placed */
        BYTE *mb = rw_item(adv, 11002);
        rwk_pop_year(&x, a, b, &c);
        if (!mb || rwk_b(mb, 0x44) != 1) {
            char nm[96], t[160];
            DWORD *k = mb ? (DWORD *)ho_v(mb, 0x28, 0, 0, 0, 0, 0, 0) : NULL;
            if (lml_ok(k, 12)) lml_notice_name(k, nm, sizeof(nm)); else lstrcpyA(nm, "11002");
            wsprintfA(t, SC3TR(x.es, "rewlock.built", "%.80s en la ciudad", "%.80s in the city"), nm);
            rwk_add(&x, t);
        }
        petition = 1; break; }
    case 12350:   /* Spaceport: a, b, airports > +0xd0 */
        rwk_pop_year(&x, a, b, &c);
        if (c.airports <= c.airports_sp) rwk_add_n(&x, SC3TR(x.es, "rewlock.airports_gt", "m\xe1" "s de %s edificios de aeropuerto", "more than %s airport buildings"), c.airports_sp, c.airports, 0);
        petition = 1; break;
    case 13871:   /* University: a, b, EQ > +0xd6, Pro-Reading (+0x1ac) */
        rwk_pop_year(&x, a, b, &c);
        if (c.eq <= c.eq_univ) rwk_add_n(&x, SC3TR(x.es, "rewlock.eq_gt", "educaci\xf3" "n por encima de %s", "education above %s"), c.eq_univ, c.eq, 1);
        if (!c.reading) rwk_ord(&x, 122, "Pro-Reading");
        break;
    case 13872:   /* Medical Research: a, b, LE > +0xd4 */
        rwk_pop_year(&x, a, b, &c);
        if (c.le <= c.le_med) rwk_add_n(&x, SC3TR(x.es, "rewlock.le_gt", "esperanza de vida por encima de %s", "life expectancy above %s"), c.le_med, c.le, 1);
        petition = 1; break;
    case 14003:   /* National Park: a against +0x1bc, b, parks > +0xcc */
        if (a > c.ind) {
            char w[120], h[32], nm[48];
            if (!rwk_resstr(356, 0x029541f4, nm, sizeof(nm))) lstrcpyA(nm, "Industry");
            lml_num(h, a, x.es); wsprintfA(w, "%.40s %s", nm, h); lml_num(h, c.ind, x.es); rwk_add_now(&x, w, h);
        }
        if (b > (DWORD)c.year) rwk_add_n(&x, SC3TR(x.es, "rewlock.year", "a\xf1" "o %s", "year %s"), b, c.year, 1);
        if (c.parks <= c.parks_np) rwk_add_n(&x, SC3TR(x.es, "rewlock.parks_gt", "m\xe1" "s de %s parques", "more than %s parks"), c.parks_np, c.parks, 0);
        petition = 1; break;
    case 14325:   /* Theme Park: a, b, airports > 5, Tourist Promotion (+0x1aa) */
        rwk_pop_year(&x, a, b, &c);
        if (c.airports <= 5) rwk_add_n(&x, SC3TR(x.es, "rewlock.airports_gt", "m\xe1" "s de %s edificios de aeropuerto", "more than %s airport buildings"), 5, c.airports, 0);
        if (!c.tourist) rwk_ord(&x, 148, "Tourist Promotion");
        petition = 1; break;
    case 14550:   /* Lighthouse: a against +0x1bc = valve 8000 vt+0x28 (last month's industrial supply), b */
        if (a > c.ind) {
            char w[120], h[32], nm[48];
            if (!rwk_resstr(356, 0x029541f4, nm, sizeof(nm))) lstrcpyA(nm, "Industry");   /* SC3StringsWindow 356 "Industria" / "Industry" */
            lml_num(h, a, x.es); wsprintfA(w, "%.40s %s", nm, h); lml_num(h, c.ind, x.es); rwk_add_now(&x, w, h);
        }
        if (b > (DWORD)c.year) rwk_add_n(&x, SC3TR(x.es, "rewlock.year", "a\xf1" "o %s", "year %s"), b, c.year, 1);
        petition = 1; break;
    case 20001: { /* Haunted House: holiday features, country, a, month 7..9 (no year test) */
        LONG ctry = rwk_country();
        if (ctry == 30 || ctry == 31 || ctry == 32 || ctry == 34 || ctry == 49) {
            wsprintfA(out, SC3TR(x.es, "rewlock.country", "No est\xe1" " disponible en esta versi\xf3" "n del juego.", "Not available in this version of the game."));
            return 1;
        }
        goto holiday; }
    case 20002:   /* Skating Rink: holiday features, a, month 9..11, parks > 29 */
    holiday: {
        BYTE *city = rl_city();
        int on = city ? (int)(ho_v(city, 0x40, 0, 0, 0, 0, 0, 0) & 0xff) : 0;   /* cISC3City::AreHolidayFeaturesEnabled */
        LONG m0 = type == 20001 ? 7 : 9, m1 = type == 20001 ? 9 : 11;
        char t[200];
        if (on != 1) rwk_add(&x, SC3TR(x.es, "rewlock.holidays", "las festividades activadas", "holiday features on"));
        if (a > (DWORD)c.pop) rwk_add_n(&x, SC3TR(x.es, "rewlock.pop", "%s habitantes", "population %s"), a, c.pop, 0);
        if (c.month < m0 || c.month > m1) {
            wsprintfA(t, SC3TR(x.es, "rewlock.months", "fecha entre %s y %s", "a date between %s and %s"), rwk_mname(m0, x.es), rwk_mname(m1, x.es));
            rwk_add_now(&x, t, rwk_mname(c.month, x.es));
        }
        if (type == 20002 && c.parks <= 29) rwk_add_n(&x, SC3TR(x.es, "rewlock.parks_gt", "m\xe1" "s de %s parques", "more than %s parks"), 29, c.parks, 0);
        petition = 1; break; }
    default:
        never = 1;
    }
    if (never) {
        wsprintfA(out, SC3TR(x.es, "rewlock.never", "No se desbloquea en este juego (tipo %lu).", "Does not unlock in this game (type %lu)."), type);
        return 1;
    }
    if (petition) {
        if (!x.n) wsprintfA(out, SC3TR(x.es, "rewlock.pet_due", "Lleg\xf3" " o llega una petici\xf3" "n: ac\xe9" "ptala para desbloquearlo.",
                                       "A petition comes (or came): accept it to unlock this."));
        else wsprintfA(out, SC3TR(x.es, "rewlock.pet", "%s %.420s y aceptando la petici\xf3" "n que llega entonces.",
                                  "%s %.420s and accepting the petition that comes then."), lead, x.t);
    } else {
        if (!x.n) wsprintfA(out, SC3TR(x.es, "rewlock.soon", "Se desbloquea en el pr\xf3" "ximo control del Planificador.",
                                       "Unlocks at the City Planner's next check."));
        else wsprintfA(out, "%s %.420s.", lead, x.t);
    }
    (void)pet; (void)cap;
    return 1;
}

/* ------------------------------------------------------------------------------------------- hooks */
/* SIMADV 0x1000b0a8: thiscall 0x1000b1dd(advisor base, catalog object) */
static BYTE __fastcall rwk_fill(BYTE *adv, void *edx, BYTE *cat) {
    DWORD a[1], r;
    BYTE *head, *n;
    int guard, stock = 0, added = 0;
    (void)edx;
    a[0] = (DWORD)cat;
    r = rz_thiscall_ret(adv, (void *)g_rwk_fill_fn, a, 1);
    if (!g_rewlock) return (BYTE)r;
    __try {
        g_rwk_adv = adv;
        head = *(BYTE **)(adv + 0xb0);
        if (lml_ok(head, 0x10)) for (n = *(BYTE **)(head + 8), guard = 0; n != head && guard < 4096; n = lml_next(n), guard++) {
            void *it = *(void **)(n + 0x14), *ci;
            DWORD type = *(DWORD *)(n + 0x10), *k;
            char why[600];
            if (!lml_ok(it, 4)) continue;
            if (rwk_b(it, 0x44)) continue;                                   /* placed: not listed, as stock */
            if (rwk_b(it, 0x40) == 1 || (adv[0x30d] && !rwk_b(it, 0x4c))) { stock++; continue; }   /* listed by 0x1000b1dd */
            if (!rwk_text(adv, type, it, why, sizeof(why))) continue;        /* the Castle without rewlock_secrets */
            k = (DWORD *)ho_v(it, 0x28, 0, 0, 0, 0, 0, 0);
            if (!lml_ok(k, 12)) continue;
            ci = (void *)ho_v(cat, 0x1c, 0, 0, 0, 0, 0, 0);                  /* NewItem */
            if (!lml_ok(ci, 4)) continue;
            ho_v(ci, 0x18, 2, 0x2ebe76b, ho_v(it, 0x20, 0, 0, 0, 0, 0, 0), 0, 0, 0);
            ho_v(ci, 0x24, 2, 0xba64f91e, k[0], 0, 0, 0);
            ho_v(ci, 0x24, 2, 0xfa64f93a, k[1], 0, 0, 0);
            ho_v(ci, 0x24, 2, 0xfa64f957, k[2], 0, 0, 0);
            ho_v(ci, 0x18, 2, 0x2ebe7cb, ho_v(it, 0x10, 0, 0, 0, 0, 0, 0), 0, 0, 0);
            lml_setuint(ci, RWK_P_STATE, 2);
            ho_v(cat, 0x18, 1, (DWORD)ci, 0, 0, 0, 0);                        /* AddItem */
            added++;
            if (g_rwk_log > 1) logf("REWLOCK>   %lu locked: %s", type, why);
        }
        if (g_rwk_log) logf("REWLOCK> rewards list: %d open (stock rows), %d locked rows added", stock, added);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("REWLOCK> fault 0x%08lX adding the locked rewards", GetExceptionCode()); }
    return (BYTE)r;
}

static void rwk_colour3(BYTE *obj, DWORD col) {
    ho_v(*(void **)(obj + 0x44), 0x24, 1, col, 0, 0, 0, 0);
    ho_v(*(void **)(obj + 0x50), 0x24, 1, col, 0, 0, 0, 0);
    ho_v(*(void **)(obj + 0x4c), 0x24, 1, col, 0, 0, 0, 0);
}

/* called from rwk_sel_stub in Rewards mode (esi = catalog object). 1 = done here, 0 = run the stock instructions. */
static int __cdecl rwk_select(BYTE *obj) {
    if (!g_rewlock) return 0;
    __try {
        DWORD **b = *(DWORD ***)(obj + 8), **e = *(DWORD ***)(obj + 0xc), idx = *(DWORD *)(obj + 0x2c), **p, key[3];
        void *it, *win, *okb, *cs;
        DWORD grey;
        int any = 0, st;
        if (!b || e <= b) return 0;
        for (p = b; p < e; p++) if (lml_ok(*p, 4) && ho_v(*p, 0x30, 1, RWK_P_STATE, 0, 0, 0, 0) == 2) { any = 1; break; }
        if (!any || idx >= (DWORD)(e - b)) return 0;
        it = b[idx];
        st = lml_ok(it, 4) ? (int)ho_v(it, 0x30, 1, RWK_P_STATE, 0, 0, 0, 0) : 0;
        win = (void *)ho_v(*(void **)(obj + 0x34), 0x0c, 0, 0, 0, 0, 0, 0);
        grey = ho_v(win, 0x184, 3, 0x60, 0x60, 0x9f, 0, 0);                   /* the landmark block's grey, 0x100692a4 */
        okb = (void *)ho_v(*(void **)(obj + 0x64), 0x1c, 0, 0, 0, 0, 0, 0);
        ho_v(*(void **)(obj + 0x58), 0x24, 1, grey, 0, 0, 0, 0);
        if (st == 2) {
            char why[600];
            DWORD type = 0;
            void *ri;
            key[0] = ho_v(it, 0x30, 1, 0xba64f91e, 0, 0, 0, 0);
            key[1] = ho_v(it, 0x30, 1, 0xfa64f93a, 0, 0, 0, 0);
            key[2] = ho_v(it, 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
            ri = rwk_item_of(g_rwk_adv, key, &type);
            if (!ri || !rwk_text(g_rwk_adv, type, ri, why, sizeof(why)))
                lstrcpyA(why, SC3TR(ho_spanish(), "rewlock.locked", "Todav\xed" "a no est\xe1" " disponible.", "Not available yet."));
            lml_settext(obj, 0x58, "");                                       /* the label holds 4 lines (measured: a deal row was cut) */
            lml_settext(obj, 0x54, why);                                      /* the description block, 8 lines, same place */
            ho_v(okb, 0xf4, 2, 2, 0, 0, 0, 0);                                /* OK off, as 0x100693c6 */
            rwk_colour3(obj, grey);
            obj[0x29] = 0;
            if (g_rwk_log > 1) logf("REWLOCK> row %lu (%lu) locked: %s", idx, type, why);
        } else {
            lml_settext(obj, 0x58, "");
            ho_v(okb, 0xf4, 2, 2, 1, 0, 0, 0);                                /* OK on, as 0x1006947c */
            cs = ((void *(__cdecl *)(void))(g_rwk_S + 0x85065))();          /* the default text colour, as 0x10069484 */
            cs = cs ? (void *)ho_v(cs, 0x14, 1, 0, 0, 0, 0, 0) : NULL;
            rwk_colour3(obj, cs ? ho_v(cs, 0x2c, 0, 0, 0, 0, 0, 0) : 0);
            obj[0x29] = 1;
        }
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("REWLOCK> fault 0x%08lX on the rewards selection", GetExceptionCode()); }
    return 0;
}

/* replaces SIMUI 0x10068abd (cmp dword [edi+0x24], 0x22e92581): landmark path for both modes, else 0x10068b24 */
static __declspec(naked) void rwk_bld_stub(void) {
    __asm {
        cmp  dword ptr [edi + 0x24], RWK_MODE_LM
        je   lm
        cmp  dword ptr [edi + 0x24], RWK_MODE
        jne  off
        cmp  dword ptr [g_rewlock], 0
        je   off
    lm:
        jmp  dword ptr [g_rwk_bld_lm]
    off:
        jmp  dword ptr [g_rwk_bld_off]
    }
}

/* replaces SIMUI 0x10069281 (cmp dword [esi+0x24], 0x22e92581) */
static __declspec(naked) void rwk_sel_stub(void) {
    __asm {
        cmp  dword ptr [esi + 0x24], RWK_MODE_LM
        je   lm                              /* ZF = 1: 0x10069288 sets +0x29 and falls into the landmark block */
        cmp  dword ptr [esi + 0x24], RWK_MODE
        jne  lm                              /* ZF = 0: 0x10069288 sets +0x29 and its jne leaves at 0x100694d3 */
        pushad
        push esi
        call rwk_select
        add  esp, 4
        test eax, eax
        popad
        jnz  done
        mov  byte ptr [esi + 0x29], 1        /* the stock instructions for the other modes */
    done:
        jmp  dword ptr [g_rwk_sel_exit]
    lm:
        jmp  dword ptr [g_rwk_sel_lm]
    }
}

static void rwk_jmp7(BYTE *site, void *to) {
    DWORD old;
    VirtualProtect(site, 7, PAGE_EXECUTE_READWRITE, &old);
    site[0] = 0xE9; *(DWORD *)(site + 1) = (DWORD)to - (DWORD)(site + 5); site[5] = 0x90; site[6] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), site, 7);
}

static void rwk_install(void) {
    static const BYTE bld[9] = { 0x81, 0x7f, 0x24, 0x81, 0x25, 0xe9, 0x22, 0x75, 0x5e };                       /* 0x10068abd */
    static const BYTE sel[17] = { 0x81, 0x7e, 0x24, 0x81, 0x25, 0xe9, 0x22, 0xc6, 0x46, 0x29, 0x01,
                                  0x0f, 0x85, 0x41, 0x02, 0x00, 0x00 };                                        /* 0x10069281 */
    BYTE *A = NULL, *S = NULL;
    DWORD old, t0 = GetTickCount();
    if (!g_rewlock) { logf("REWLOCK> off (sc3resize.ini [buildings] rewlock=0 or SC3RESIZE_REWLOCK=0): the Rewards list is stock"); return; }
    while ((!(A = (BYTE *)GetModuleHandleA("SIMADV.DLL")) || !(S = (BYTE *)GetModuleHandleA("SIMUI.DLL"))) && arm_more(t0)) { }   /* ARMWAIT */
    arm_note("REWLOCK", t0, A && S);
    if (!A || !S) { logf("REWLOCK> SIMADV / SIMUI not loaded: off"); g_rewlock = 0; return; }
    if (A[0xb0a8] != 0xe8 || (DWORD)(A + 0xb0ad + *(LONG *)(A + 0xb0a9)) != (DWORD)A + 0xb1dd ||
        memcmp(S + 0x68abd, bld, sizeof(bld)) || memcmp(S + 0x69281, sel, sizeof(sel)) ||
        S[0x8ebbd] != 0x8b || S[0x8ebf9] != 0xb8 || S[0x85065] != 0x55) {
        logf("REWLOCK> SIMADV / SIMUI differ from shipped: off"); g_rewlock = 0; return; }
    g_rwk_A = A; g_rwk_S = S;
    g_rwk_fill_fn = (DWORD)A + 0xb1dd;
    g_rwk_bld_lm = (DWORD)S + 0x68ac6; g_rwk_bld_off = (DWORD)S + 0x68b24;
    g_rwk_sel_lm = (DWORD)S + 0x69288; g_rwk_sel_exit = (DWORD)S + 0x694d3;
    if (!VirtualProtect(A + 0xb0a8, 5, PAGE_EXECUTE_READWRITE, &old)) { logf("REWLOCK> SIMADV+0xb0a8 not writable: off"); g_rewlock = 0; return; }
    rwk_jmp7(S + 0x68abd, (void *)rwk_bld_stub);
    rwk_jmp7(S + 0x69281, (void *)rwk_sel_stub);
    InterlockedExchange((LONG volatile *)(A + 0xb0a9), (LONG)((DWORD)rwk_fill - (DWORD)(A + 0xb0ad)));   /* no restore (task onramp) */
    FlushInstructionCache(GetCurrentProcess(), A + 0xb0a8, 5);
    logf("REWLOCK> on: locked rewards listed greyed with their condition (fill SIMADV+0xb0a8, row grey SIMUI+0x68abd, selection +0x69281)%s",
         g_rwk_secrets ? ", secrets shown" : "");
}

static DWORD WINAPI rwk_thread(LPVOID x) { (void)x; rwk_install(); return 0; }
