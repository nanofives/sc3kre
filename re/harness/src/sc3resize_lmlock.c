/* ================= LMLOCK (child lmlock, round 2026-12-01 landmarks; evidence re/analysis/LANDMARK_LOCKS.md,
 * verify/lmlock/RESULTS.md). #included by sc3resize.c after sc3resize_lmsel.c (lmselect's file, which defines
 * SC3_LMSEL and lms_class), so the lock-by-class uses lmselect's classes. Off by default (owner 2026-12-01):
 * sc3resize.ini [lmlock] on=1 or SC3RESIZE_LMLOCK=1.
 *
 * Owner 2026-12-01: landmarks locked until city achievements, greyed in the landmark window with their condition,
 * a notice when one unlocks, a placed landmark stays, a city saved with locks on opens without them.
 *
 * Rules (data):
 *   sc3resize.ini [lmlock] class1..class5=<rule>        default per lmselect class (1 small .. 5 skyscraper)
 *   <PlugIn>\bldimport\bldimport_landmarks.ini          [<group>,<instance>] lock=<rule>  per landmark (lmimport)
 *   sc3resize.ini [lmlock_landmarks] <group>,<instance>=<rule>   per landmark, the owner's own overrides (win)
 *   <rule> = none | <measure> <n>[, <measure> <n> ...], all must hold. Measures: pop, year, funds, rating (0..100), eq,
 *            le, rewards, landmarks, landvalue, built <type> <n> (city >= n) and crime, pollution (city <= n).
 *
 * Where the game is read (City Planner advisor, SIMADV class 2, ctor 0x10006656; offsets on its base, the `this` of
 * its reward unlock 0x1000a324, which the tick 0x10009453 calls with edi = iface - 4) [CONFIRMED @ SIMADV 0x100094e7,
 * the snapshot the tick refreshes through the base+4 iface vt+0x90; 0x1000a324 compares the same fields]. The layer
 * pointers it reads are set by its Init 0x10006c7f, which runs on the base+0x14 iface (vtable 0x10030458 slot 0x24), so
 * Init's +X is base+0x14+X and the snapshot's +X is base+4+X:
 *   +0x1f8 u32 population (residential layer, iid 0x4106c508, vt+0x78)   +0x204 u32 year (cISC3City::GetDate, 2nd out)
 *   +0x1f0 i64 funds (layer iid 0xe11bcc69 vt+0x10)    +0x1fc byte workforce EQ (residential vt+0x84)   +0x1fd byte workforce LE (vt+0x8c)
 *   +0x2d0 building layer (iid 0x20631788): vt+0x60(type) = buildings of that type (the snapshot reads 12310, 12330 ...)
 *   mayor rating: the aura layer, city GetSpecificLayer(0x259c03f) (vt+0x1b8, the id Init uses), a cell map: QI
 *          0x40ace11f = its base, signed byte base+0xa4 = the month's average (SIMMISC 0x10002b98); the "Aprobacion"
 *          graph pushes it + 0x7f (0x10002bcb, scale 260). rating = (byte + 127) * 100 / 254.
 *   +0xb0  reward map  (map<type, item*>, node+0x14 item, item +0x4d placed)          [CIVIC_REWARD.md 2.1]
 *   +0xa4  landmark map (map<key, item*>, node+0x10 key, node+0x1c item, vt+0x44 placed byte*) [SIMADV 0x10008ef2]
 *
 * Hooks (agreed with lmselect 2026-12-01: it owns SIMUI 0x100682e5 (the list builder call), we own these):
 *   SIMADV 0x1000b0c9  call 0x1000b0dd (the landmark list fill for catalog mode 0x22e92581): after it, each locked
 *                      not-placed item gets uint 0xc2ebe7d0 = 2. The stock builder 0x10068603 then greys the row
 *                      ("#7D81B5" prefix, 0x10068ae9) and the selection 0x10069029 disables OK and clears obj+0x29,
 *                      so OK and double click (winproc 0x1006751b tests obj+0x29) cannot place it.
 *   SIMUI  0x1006759f  call 0x10069029 (list selection): after it, a value 2 item gets its condition in the label
 *                      obj+0x58 (stock writes "Ya existente" there) and the text block obj+0x54.
 *   SIMADV 0x10009495  call 0x1000a324 (the City Planner tick's reward unlock): after it, landmarks whose rule now
 *                      holds are unlocked (and announced, except on the first tick of a city: silent).
 *   SIMADV 0x1000747f  7 bytes in cISC3CityLayer::Save 0x100073b3 (record {0x206c6e7c, 0xc28d0b6e, 0}): our unlocked
 *                      landmarks are appended to the item vector before the count is written, as entries
 *                      (key, 0, 'L'). The stock load 0x100071ed matches each entry only against the reward map and
 *                      skips any other key, so the stock game and LMLOCK off read the city as before.
 *   SIMADV 0x100072cd  7 bytes in the load loop, after both bytes of an entry are read: an entry with second byte
 *                      'L' and a landmark key goes into our unlocked set.
 *   SIMADV vtable 0x10030458 slot 0x1c (0x10030474, the load 0x100071ed): our set is cleared before the stock load.
 */

#define LML_MODE      0x22e92581   /* the landmark catalog mode */
#define LML_P_STATE   0xc2ebe7d0   /* item uint: placed (stock 1) / locked (ours 2) */
#define LML_MAX       768
#define LML_RULE      120
#define LML_MAGIC     0x4C         /* 'L': the second byte of our save entries (stock writes 0 or 1) */

static int g_lmlock;               /* sc3resize.ini [lmlock] on=1, SC3RESIZE_LMLOCK (also declared in sc3resize_lmbuff.c) */
static int g_lml_log = 1;

typedef struct { DWORD grp, inst; char rule[LML_RULE]; } LML_OVR;
typedef struct { DWORD grp, inst; } LML_KEY;
static LML_OVR g_lml_ovr[LML_MAX];
static int     g_lml_novr;
static char    g_lml_class[7][LML_RULE];    /* [1..5] class rules, [0] no class, [6] spare */
static LML_KEY g_lml_unl[LML_MAX];          /* unlocked in this city (saved) */
static int     g_lml_nunl;
static BYTE   *g_lml_adv;                   /* the City Planner (advisor base), last seen */
static BYTE   *g_lml_city;                  /* the city our set belongs to */
static int     g_lml_loadpend;              /* a load just ran: the next tick adopts the city, silently */
static int     g_lml_silent = 1;            /* the next tick unlocks without notices */
static DWORD   g_lml_fill, g_lml_sel, g_lml_unlock, g_lml_load, g_lml_push;   /* stock targets */
static DWORD   g_lml_save_back, g_lml_load_back;

static BYTE *rl_city(void);                 /* sc3resize.c, RELOCATE */
static int g_lmpet = 1, g_lmp_on;           /* PETITION block (end of file): switch, hooks in */
static int  lmp_take_notes(void);
static void lmp_note_unlock(const DWORD key[3]);
static void lmp_pump(void);
static void lmp_reset(const char *why);
static void lmp_load_entry(const DWORD *key, DWORD b2);
static void lmp_install(BYTE *A);

/* ----------------------------------------------------------------------------------------------- the city */
typedef struct {
    LONG pop, year, eq, le, rating, rewards, landmarks, crime, pollution, landvalue, aura;   /* crime..landvalue: -1 unread; aura = the raw signed byte */
    __int64 funds;
    BYTE *adv;
} LML_CITY;

static int lml_ok(const void *p, int n) { return p && !IsBadReadPtr(p, n); }

/* SGI _Rb_tree increment (the node: color, parent, left, right, value at +0x10) */
static BYTE *lml_next(BYTE *n) {
    BYTE *y;
    if (*(BYTE **)(n + 0xc)) { n = *(BYTE **)(n + 0xc); while (*(BYTE **)(n + 8)) n = *(BYTE **)(n + 8); return n; }
    y = *(BYTE **)(n + 4);
    while (n == *(BYTE **)(y + 0xc)) { n = y; y = *(BYTE **)(y + 4); }
    if (*(BYTE **)(n + 0xc) != y) n = y;
    return n;
}

static int lml_placed(void *item) {
    BYTE *b = (BYTE *)ho_v(item, 0x44, 0, 0, 0, 0, 0, 0);
    return lml_ok(b, 1) ? *b : 0;
}

/* The three city averages the stock graphs push each month (re/analysis/GRAPH_SERIES.md 3):
   crime      cISC3City::CrimeLayer (city vt+0x170): a cell map object, QI 0xa0ace10a (cISC3CityCellMap<uchar>, at the
              object base), byte base+0xc4 = sum / count of the month (SIMSERV 0x10007a59), the "Crimen" graph value
              (SIMSERV 0x100079d1, scale 260)
   land value cISC3City::LandValueLayer (vt+0x188), same QI, byte base+0xc0, the "Valor del Terreno" value (SIMRCI
              0x1001d69b, DoMessage 0x1001d680 at base+0x20; QI table: 0x6098556b at base+0x1c)
   pollution  cISC3City::PollutionLayer (vt+0x16c): (water * 100 / max water + air * 100 / max air) / 2, capped at 100,
              the "Polucion" graph value (SIMECO 0x10007b5d); air vt+0x78 of vt+0x84, water vt+0x7c of vt+0x88
              (sc3resize_graphs.c GRAPHNEW, CONFIRMED @ SIMECO 0x10007b5d, 0x10008249) */
static LONG lml_cellmap_byte(void *city, DWORD slot, DWORD off) {
    void *L, *b = NULL;
    LONG v = -1;
    L = (void *)ho_v(city, slot, 0, 0, 0, 0, 0, 0);
    if (!lml_ok(L, 4)) return -1;
    if ((ho_v(L, 0x00, 2, 0xa0ace10a, (DWORD)&b, 0, 0, 0) & 0xff) && lml_ok(b, off + 1)) {
        v = ((BYTE *)b)[off];
        ho_v(b, 0x08, 0, 0, 0, 0, 0, 0);
    }
    return v;
}
static void lml_city_avgs(LML_CITY *c) {
    BYTE *city = rl_city();
    c->crime = c->pollution = c->landvalue = -1;
    if (!city) return;
    __try {
        void *po;
        c->crime = lml_cellmap_byte(city, 0x170, 0xc4);
        c->landvalue = lml_cellmap_byte(city, 0x188, 0xc0);
        po = (void *)ho_v(city, 0x16c, 0, 0, 0, 0, 0, 0);
        if (lml_ok(po, 4)) {
            DWORD air = ho_v(po, 0x78, 0, 0, 0, 0, 0, 0), wat = ho_v(po, 0x7c, 0, 0, 0, 0, 0, 0);
            DWORD ma = ho_v(po, 0x84, 0, 0, 0, 0, 0, 0), mw = ho_v(po, 0x88, 0, 0, 0, 0, 0, 0);
            LONG v = (LONG)(((mw ? (__int64)wat * 100 / mw : 0) + (ma ? (__int64)air * 100 / ma : 0)) >> 1);
            c->pollution = v > 100 ? 100 : v;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX reading crime / pollution / land value", GetExceptionCode()); }
}

static void lml_snapshot(BYTE *adv, LML_CITY *c) {
    BYTE *head, *n;
    void *aura;
    int guard;
    memset(c, 0, sizeof(*c));
    c->adv = adv;
    if (!lml_ok(adv, 0x2d4)) return;
    __try {
        c->pop = *(LONG *)(adv + 0x1f8);
        c->year = *(LONG *)(adv + 0x204);
        c->funds = *(__int64 *)(adv + 0x1f0);
        c->eq = adv[0x1fc];
        c->le = adv[0x1fd];
        aura = rl_city() ? (void *)ho_v(rl_city(), 0x1b8, 1, 0x259c03f, 0, 0, 0, 0) : NULL;   /* GetSpecificLayer, the id the City Planner Init 0x10006c7f uses */
        c->rating = -1;
        if (lml_ok(aura, 4)) {   /* the "Aprobacion" graph value is this byte + 0x7f (SIMMISC 0x10002bcb) */
            void *b = NULL;
            if ((ho_v(aura, 0x00, 2, 0x40ace11f, (DWORD)&b, 0, 0, 0) & 0xff) && lml_ok(b, 0xa8)) {   /* the signed cell map, at the base (QI table: aura iface 0x4259c018 at base+0x1c) */
                c->aura = (LONG)((signed char *)b)[0xa4];
                c->rating = (c->aura + 127) * 100 / 254;
                ho_v(b, 0x08, 0, 0, 0, 0, 0, 0);
            }
        }
        head = *(BYTE **)(adv + 0xb0);                    /* rewards placed */
        if (lml_ok(head, 0x10)) for (n = *(BYTE **)(head + 8), guard = 0; n != head && guard < 4096; n = lml_next(n), guard++) {
            BYTE *it = *(BYTE **)(n + 0x14);
            if (lml_ok(it, 0x50) && it[0x4d] == 1) c->rewards++;
        }
        head = *(BYTE **)(adv + 0xa4);                    /* landmarks placed */
        if (lml_ok(head, 0x10)) for (n = *(BYTE **)(head + 8), guard = 0; n != head && guard < 4096; n = lml_next(n), guard++) {
            void *it = *(void **)(n + 0x1c);
            if (lml_ok(it, 4) && lml_placed(it)) c->landmarks++;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX reading the City Planner", GetExceptionCode()); }
    lml_city_avgs(c);
}

static LONG lml_count_type(BYTE *adv, DWORD type) {
    void *L;
    if (!lml_ok(adv, 0x2d4)) return 0;
    L = *(void **)(adv + 0x2d0);
    if (!lml_ok(L, 4)) return 0;
    return (LONG)ho_v(L, 0x60, 1, type, 0, 0, 0, 0);
}

/* ----------------------------------------------------------------------------------------------- rules */
typedef struct { int m; DWORD type; __int64 need, have; } LML_COND;
enum { LM_POP = 1, LM_YEAR, LM_FUNDS, LM_RATING, LM_EQ, LM_LE, LM_REWARDS, LM_LANDMARKS, LM_CRIME, LM_POLLUTION, LM_LANDVALUE, LM_BUILT };
static const char *k_lml_meas[] = { "", "pop", "year", "funds", "rating", "eq", "le", "rewards", "landmarks", "crime", "pollution",
                                    "landvalue", "built" };
/* crime and pollution hold when the city is AT OR BELOW the number, every other measure when at or above it */
static int lml_below(int m) { return m == LM_CRIME || m == LM_POLLUTION; }
static int lml_meets(const LML_COND *c) { return c->have >= 0 && (lml_below(c->m) ? c->have <= c->need : c->have >= c->need); }

static const char *lml_skip(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }

/* parse: returns the number of conditions, 0 for "none" / empty, -1 bad */
static int lml_parse(const char *rule, LML_COND *c, int cap) {
    const char *s = lml_skip(rule);
    int n = 0, i, len;
    char w[16];
    if (!*s || !lstrcmpiA(s, "none")) return 0;
    while (*s) {
        if (n >= cap) return -1;
        for (len = 0; s[len] && s[len] != ' ' && s[len] != '\t' && s[len] != ',' && len < 15; len++) w[len] = s[len];
        w[len] = 0;
        s = lml_skip(s + len);
        for (i = 1; i <= LM_BUILT; i++) if (!lstrcmpiA(w, k_lml_meas[i])) break;
        if (i > LM_BUILT) return -1;
        memset(&c[n], 0, sizeof(c[n]));
        c[n].m = i;
        if (i == LM_BUILT) { char *e; c[n].type = strtoul(s, &e, 0); if (e == s) return -1; s = lml_skip(e); }
        {   char *e; c[n].need = _strtoi64(s, &e, 0); if (e == s) return -1; s = lml_skip(e); }
        if (*s == ',') s = lml_skip(s + 1);
        else if (*s) return -1;
        n++;
    }
    return n;
}

static __int64 lml_have(const LML_COND *c, const LML_CITY *ct) {
    switch (c->m) {
    case LM_POP: return ct->pop;
    case LM_YEAR: return ct->year;
    case LM_FUNDS: return ct->funds;
    case LM_RATING: return ct->rating;
    case LM_EQ: return ct->eq;
    case LM_LE: return ct->le;
    case LM_REWARDS: return ct->rewards;
    case LM_LANDMARKS: return ct->landmarks;
    case LM_CRIME: return ct->crime;
    case LM_POLLUTION: return ct->pollution;
    case LM_LANDVALUE: return ct->landvalue;
    case LM_BUILT: return lml_count_type(ct->adv, c->type);
    }
    return 0;
}

static int lml_hex2(const char *s, DWORD *a, DWORD *b) {
    char *e;
    *a = strtoul(s, &e, 0);
    if (e == s) return 0;
    s = lml_skip(e);
    if (*s != ',' && *s != ':') return 0;
    s = lml_skip(s + 1);
    *b = strtoul(s, &e, 0);
    return e != s;
}

static const char *lml_rule_for(const DWORD key[3]);

/* ----------------------------------------------------------------------------------------------- data */
static void lml_path(char *out, int cap, const char *leaf);   /* <PlugIn>\PlugIn\<leaf> */

static void lml_add_ovr(DWORD g, DWORD i, const char *rule, const char *from) {
    int k;
    for (k = 0; k < g_lml_novr; k++) if (g_lml_ovr[k].grp == g && g_lml_ovr[k].inst == i) break;
    if (k == g_lml_novr) { if (g_lml_novr >= LML_MAX) return; g_lml_novr++; }
    g_lml_ovr[k].grp = g; g_lml_ovr[k].inst = i;
    lstrcpynA(g_lml_ovr[k].rule, rule, LML_RULE);
    {   LML_COND cc[8];
        if (lml_parse(rule, cc, 8) < 0) logf("LMLOCK> rule for 0x%08lX,0x%08lX from %s: \"%s\" not understood (unknown measure or number): never unlocks", g, i, from, rule); }
    if (g_lml_log > 1) logf("LMLOCK> rule for 0x%08lX,0x%08lX from %s: %s", g, i, from, rule);
}

static void lml_load_rules(void) {
    static const char *k_def[6] = { "", "pop 2000", "pop 10000", "pop 30000, rating 55",
                                    "pop 75000, eq 100, rewards 2", "pop 150000, funds 100000, rewards 4" };
    char p[MAX_PATH], b[MAX_PATH], names[16384], *e, v[LML_RULE], k[16];
    DWORD g, i;
    LML_COND cc[8];
    int c, n;
    ho_ini_path(p, sizeof(p));
    for (c = 1; c <= 5; c++) {
        wsprintfA(k, "class%d", c);
        GetPrivateProfileStringA("lmlock", k, k_def[c], g_lml_class[c], LML_RULE, p);
        if (lml_parse(g_lml_class[c], cc, 8) < 0) logf("LMLOCK> class %d rule \"%s\": not understood, that class never unlocks", c, g_lml_class[c]);
    }
    lstrcpyA(g_lml_class[0], g_lml_class[3]);   /* a landmark with no class (lmselect absent): the middle class */
    g_lml_log = GetPrivateProfileIntA("lmlock", "log", 1, p);
    g_lml_novr = 0;
    lml_path(b, sizeof(b), "bldimport\\bldimport_landmarks.ini");
    n = (int)GetPrivateProfileSectionNamesA(names, sizeof(names), b);
    for (e = names; n > 0 && *e; e += lstrlenA(e) + 1)
        if (lml_hex2(e, &g, &i) && GetPrivateProfileStringA(e, "lock", "", v, sizeof(v), b) && v[0]) lml_add_ovr(g, i, v, "bldimport_landmarks.ini");
    if (GetPrivateProfileSectionA("lmlock_landmarks", names, sizeof(names), p))
        for (e = names; *e; e += lstrlenA(e) + 1) {
            char *q = strchr(e, '=');
            if (*e == ';' || !q) continue;
            *q = 0;
            if (lml_hex2(e, &g, &i)) lml_add_ovr(g, i, q + 1, "sc3resize.ini [lmlock_landmarks]");
        }
    logf("LMLOCK> rules: class1 \"%s\", class2 \"%s\", class3 \"%s\", class4 \"%s\", class5 \"%s\"; %d per-landmark rule(s)",
         g_lml_class[1], g_lml_class[2], g_lml_class[3], g_lml_class[4], g_lml_class[5], g_lml_novr);
}

static void lml_path(char *out, int cap, const char *leaf) { cv_path(out, cap, leaf); }

static int lml_class_of(const DWORD key[3]) {
#ifdef SC3_LMSEL
    int c = lms_class(key);
    return (c >= 1 && c <= 5) ? c : 0;
#else
    (void)key;
    return 0;
#endif
}

static const char *lml_rule_for(const DWORD key[3]) {
    int k;
    for (k = 0; k < g_lml_novr; k++) if (g_lml_ovr[k].grp == key[1] && g_lml_ovr[k].inst == key[2]) return g_lml_ovr[k].rule;
    return g_lml_class[lml_class_of(key)];
}

/* ----------------------------------------------------------------------------------------------- state */
static int lml_is_unl(DWORD g, DWORD i) {
    int k;
    for (k = 0; k < g_lml_nunl; k++) if (g_lml_unl[k].grp == g && g_lml_unl[k].inst == i) return 1;
    return 0;
}
static void lml_set_unl(DWORD g, DWORD i) {
    if (lml_is_unl(g, i) || g_lml_nunl >= LML_MAX) return;
    g_lml_unl[g_lml_nunl].grp = g; g_lml_unl[g_lml_nunl].inst = i; g_lml_nunl++;
}

/* 1 = locked now; fills `why` with the unmet conditions in the player's text */
static void lml_cond_text(const LML_COND *c, int es, char *out, int cap);
static int lml_locked(const DWORD key[3], const LML_CITY *ct, char *why, int cap, int *bad) {
    LML_COND cc[8];
    int n, i, locked = 0, w = 0;
    const char *rule;
    if (why && cap) why[0] = 0;
    if (bad) *bad = 0;
    if (lml_is_unl(key[1], key[2])) return 0;
    rule = lml_rule_for(key);
    n = lml_parse(rule, cc, 8);
    if (n < 0) { if (bad) *bad = 1; if (why && cap) lstrcpynA(why, rule, cap); return 1; }
    for (i = 0; i < n; i++) {
        cc[i].have = lml_have(&cc[i], ct);
        if (!lml_meets(&cc[i])) {
            locked = 1;
            if (why && w < cap - 40) {
                char t[128];
                lml_cond_text(&cc[i], ho_spanish(), t, sizeof(t));
                w += wsprintfA(why + w, "%s%s", w ? ", " : "", t);
            }
        }
    }
    return locked;
}

/* ----------------------------------------------------------------------------------------------- text */
static void lml_num(char *out, __int64 v, int es) {   /* 12345 -> "12.345" (es) / "12,345" (en) */
    char t[32];
    int n, i, j = 0;
    if (v < 0) { out[j++] = '-'; v = -v; }
    n = wsprintfA(t, "%I64d", v);
    for (i = 0; i < n; i++) { out[j++] = t[i]; if ((n - i - 1) % 3 == 0 && i < n - 1) out[j++] = es ? '.' : ','; }
    out[j] = 0;
}

static void lml_cond_text(const LML_COND *c, int es, char *out, int cap) {
    char a[32];
    lml_num(a, c->need, es);
    switch (c->m) {
    case LM_POP: wsprintfA(out, SC3TR(es, "resize.lml_pop", "%s habitantes", "population %s"), a); break;
    case LM_YEAR: wsprintfA(out, SC3TR(es, "resize.lml_year", "a\xf1" "o %ld", "year %ld"), (LONG)c->need); break;
    case LM_FUNDS: wsprintfA(out, SC3TR(es, "resize.lml_funds", "$%s en caja", "$%s in the treasury"), a); break;
    case LM_RATING: wsprintfA(out, SC3TR(es, "resize.lml_rating", "aprobaci\xf3" "n del alcalde %ld%%", "mayor rating %ld%%"), (LONG)c->need); break;
    /* eq / le = the WORKFORCE values (SIMRCI GetWorkforceEQ / LE 0x100251f6 / 0x10025292 = ages 20..65), the ones the
       stock reward rules test; the Educacion / Salud graphs plot ages 0..89 (vt+0x88 / +0x90 (0, 0x59)), a different
       number (measured Madison 2034: EQ 102 vs graph 93, LE 64 vs 65), so the text names the workforce */
    case LM_EQ: wsprintfA(out, SC3TR(es, "resize.lml_eq", "educació" "n de la fuerza laboral %ld", "workforce education %ld"), (LONG)c->need); break;
    case LM_LE: wsprintfA(out, SC3TR(es, "resize.lml_le", "esperanza de vida laboral %ld", "workforce life expectancy %ld"), (LONG)c->need); break;
    case LM_REWARDS: wsprintfA(out, SC3TR(es, "resize.lml_rewards", "%ld premios construidos", "%ld rewards built"), (LONG)c->need); break;
    case LM_LANDMARKS: wsprintfA(out, SC3TR(es, "resize.lml_landmarks", "%ld edificios destacados", "%ld landmarks built"), (LONG)c->need); break;
    case LM_CRIME: wsprintfA(out, SC3TR(es, "resize.lml_crime", "crimen %ld o menos", "crime %ld or less"), (LONG)c->need); break;
    case LM_POLLUTION: wsprintfA(out, SC3TR(es, "resize.lml_pollution", "contaminació" "n %ld o menos", "pollution %ld or less"), (LONG)c->need); break;
    case LM_LANDVALUE: wsprintfA(out, SC3TR(es, "resize.lml_landvalue", "valor del terreno %ld", "land value %ld"), (LONG)c->need); break;
    case LM_BUILT: wsprintfA(out, SC3TR(es, "resize.lml_built", "%ld edificios del tipo %lu", "%ld buildings of type %lu"), (LONG)c->need, c->type); break;
    default: out[0] = 0;
    }
    (void)cap;
}

/* the unmet conditions, each with today's value: "30.000 habitantes (hoy 12.345), year 1960 (hoy 1955)" */
static void lml_cond_list(const DWORD key[3], const LML_CITY *ct, char *out, int cap) {
    LML_COND cc[8];
    int n, i, es = ho_spanish(), w = 0;
    const char *rule = lml_rule_for(key);
    out[0] = 0;
    n = lml_parse(rule, cc, 8);
    if (n < 0) { wsprintfA(out, SC3TR(es, "resize.lml_badrule", "una regla no entendida (%.80s)", "a rule not understood (%.80s)"), rule); return; }
    for (i = 0; i < n && w < cap - 120; i++) {
        char t[128], h[32];
        cc[i].have = lml_have(&cc[i], ct);
        if (lml_meets(&cc[i])) continue;
        lml_cond_text(&cc[i], es, t, sizeof(t));
        if (cc[i].m == LM_YEAR || cc[i].have < 0) wsprintfA(h, "%ld", (LONG)cc[i].have); else lml_num(h, cc[i].have, es);
        w += wsprintfA(out + w, SC3TR(es, "resize.lml_now", "%s%s (hoy %s)", "%s%s (now %s)"), w ? ", " : "", t, h);
    }
}

/* ----------------------------------------------------------------------------------------------- notices */
/* The notice. Every stock notice (petition, news ticker, advisor advice) takes its text from text records keyed by a
   message id (petitions: {0x2026960b, PETITIONER_STRINGS_* group, petition id}, SIMADV 0x1001fdec), so a landmark
   notice in the stock windows needs new text records and PetitionerManager.ini rows (LANDMARK_LOCKS.md 5). Here the
   nearest thing that needs no data: sc3resize's in-frame message box (PICKER's, drawn into the presented frame by
   pkr_toast_pre while g_pkr_toast_until is ahead), for LML_NOTE_MS. Tentative definitions of sc3resize.c's statics. */
static char  g_pkr_toast[160];
static DWORD g_pkr_toast_until;
#define LML_NOTE_MS 9000
static char g_lml_note[160];
static int  g_lml_nnote, g_lml_ncls;          /* unlocks this tick; their class, -1 = mixed */
static void lml_notice_name(const DWORD key[3], char *nm, int cap);
static void lml_announce(const DWORD key[3]) {
    char nm[96], t[160];
    int es = ho_spanish();
    lml_notice_name(key, nm, sizeof(nm));
    int c = lml_class_of(key);
    if (!g_lml_nnote) g_lml_ncls = c; else if (g_lml_ncls != c) g_lml_ncls = -1;
    if (!g_lml_nnote) wsprintfA(t, SC3TR(es, "resize.lml_unlocked", "Nuevo edificio destacado disponible: %.80s", "New landmark available: %.80s"), nm);
#ifdef SC3_LMSEL
    else if (g_lml_ncls > 0 && lms_class_name(g_lml_ncls))
        wsprintfA(t, SC3TR(es, "resize.lml_unlocked_cls", "%d edificios destacados nuevos (%.30s), entre ellos %.80s",
                           "%d new landmarks (%.30s), among them %.80s"), g_lml_nnote + 1, lms_class_name(g_lml_ncls), nm);
#endif
    else wsprintfA(t, SC3TR(es, "resize.lml_unlocked_n", "%d edificios destacados nuevos, entre ellos %.80s",
                            "%d new landmarks, among them %.80s"), g_lml_nnote + 1, nm);
    logf("LMLOCK> unlocked: %s (0x%08lX,0x%08lX)", nm, key[1], key[2]);
    if (g_lmp_on) lmp_note_unlock(key);          /* PETITION */
    lstrcpynA(g_lml_note, t, sizeof(g_lml_note));
    g_lml_nnote++;
}
static void lml_note_show(void) {
    if (!g_lml_nnote) return;
    if (g_lmp_on && lmp_take_notes()) {          /* PETITION: a petition per class took them; the box is the fallback */
        logf("LMLOCK> notice as a petition: %s", g_lml_note);
        g_lml_nnote = 0;
        return;
    }
    lstrcpynA(g_pkr_toast, g_lml_note, sizeof(g_pkr_toast));
    g_pkr_toast_until = GetTickCount() + LML_NOTE_MS;
    logf("LMLOCK> notice: %s", g_lml_note);
    g_lml_nnote = 0;
}

/* the landmark's name: the attrib's GetName (attrib cache SIMUI 0x8e985 vt+0x18, attrib vt+0x3c), as 0x10069029 */
typedef DWORD (__cdecl *LML_F0)(void);
static void lml_notice_name(const DWORD key[3], char *nm, int cap) {
    BYTE *S = (BYTE *)GetModuleHandleA("SIMUI.DLL"), s[0x20];
    void *cache, *att = NULL;
    DWORD k[3];
    wsprintfA(nm, "0x%08lX", key[2]);
    if (!S) return;
    __try {
        k[0] = key[0]; k[1] = key[1]; k[2] = key[2];
        cache = (void *)((LML_F0)(S + 0x8e985))();
        if (!cache || !(ho_v(cache, 0x18, 2, (DWORD)k, (DWORD)&att, 0, 0, 0) & 0xff) || !att) return;
        ho_str(s, NULL);
        ho_v(att, 0x3c, 1, (DWORD)s, 0, 0, 0, 0);
        {   const char *b = *(const char **)(s + 4), *e = *(const char **)(s + 8);
            int n = (b && e > b) ? (int)(e - b) : 0;
            if (n > cap - 1) n = cap - 1;
            if (n > 0) { memcpy(nm, b, n); nm[n] = 0; } }
        ho_str_free(s);
        ho_v(att, 8, 0, 0, 0, 0, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}

/* Set an item's uint property. The item's SetUint (SIMUI item vtable 0x100a27c8 +0x24 = 0x1000c48a) inserts a new
   holder through +0x10 = 0x1000c2f8, a map insert that keeps an existing key: measured, the stock 0 stayed after it.
   So for a key the item already has: +0xc 0x1000c2c8 finds its holder, holder +0x10 gives the cIGZVariant, and its
   storage is written through AsSint32 (variant +0xac, the slot GetUint 0x1000c5ae reads it back with). */
static int lml_setuint(void *it, DWORD prop, LONG val) {
    void *h = NULL, *var = NULL;
    LONG *p;
    if ((ho_v(it, 0x0c, 2, prop, (DWORD)&h, 0, 0, 0) & 0xff) && lml_ok(h, 4)) {
        ho_v(h, 0x10, 1, (DWORD)&var, 0, 0, 0, 0);
        if (lml_ok(var, 4) && (p = (LONG *)ho_v(var, 0xac, 0, 0, 0, 0, 0, 0)) && !IsBadWritePtr(p, 4)) { *p = val; return 1; }
        return 0;
    }
    ho_v(it, 0x24, 2, prop, (DWORD)val, 0, 0, 0);
    return 1;
}

/* ----------------------------------------------------------------------------------------------- hooks */
/* SIMADV 0x1000b0c9: thiscall 0x1000b0dd(advisor, catalog object) */
static BYTE __fastcall lml_fill(BYTE *adv, void *edx, BYTE *cat) {
    DWORD a[1], r, **b, **e;
    LML_CITY ct;
    int n = 0, m = 0, bad;
    (void)edx;
    a[0] = (DWORD)cat;
    r = rz_thiscall_ret(adv, (void *)g_lml_fill, a, 1);
    if (!g_lmlock) return (BYTE)r;
    __try {
        g_lml_adv = adv;
        lml_snapshot(adv, &ct);
        b = *(DWORD ***)(cat + 8); e = *(DWORD ***)(cat + 0xc);
        for (; b && b < e; b++) {
            void *it = *b;
            DWORD key[3];
            if (!lml_ok(it, 4)) continue;
            n++;
            if (ho_v(it, 0x30, 1, LML_P_STATE, 0, 0, 0, 0)) continue;           /* placed: stock "Ya existente" */
            key[0] = ho_v(it, 0x30, 1, 0xba64f91e, 0, 0, 0, 0);
            key[1] = ho_v(it, 0x30, 1, 0xfa64f93a, 0, 0, 0, 0);
            key[2] = ho_v(it, 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
            if (lml_locked(key, &ct, NULL, 0, &bad)) { lml_setuint(it, LML_P_STATE, 2); m++; }
            if (g_lml_log > 1) logf("LMLOCK>   0x%08lX,0x%08lX class %d %s \"%s\"", key[1], key[2], lml_class_of(key),
                                    ho_v(it, 0x30, 1, LML_P_STATE, 0, 0, 0, 0) == 2 ? "locked" : "open", lml_rule_for(key));
        }
        logf("LMLOCK> landmark list: %d entr%s, %d locked (pop %ld, year %ld, funds %I64d, eq %ld, le %ld, rating %ld (aura %ld), rewards %ld, landmarks %ld, crime %ld, pollution %ld, landvalue %ld)",
             n, n == 1 ? "y" : "ies", m, ct.pop, ct.year, ct.funds, ct.eq, ct.le, ct.rating, ct.aura, ct.rewards, ct.landmarks, ct.crime, ct.pollution, ct.landvalue);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX marking the landmark list", GetExceptionCode()); }
    return (BYTE)r;
}

static void lml_settext(BYTE *obj, DWORD off, const char *text) {
    BYTE s[0x20];
    void *c = *(void **)(obj + off);
    if (!lml_ok(c, 4)) return;
    ho_str(s, text);
    ho_v(c, 0x10, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
}

/* After the stock selection 0x10069029 of a landmark row: a locked row (value 2) gets its condition in the label. Called
   from our call site wrapper and, through g_lms_after_select, after lmselect's own direct call (lms_select_first). */
static void lml_after_select(BYTE *obj) {
    if (!g_lmlock) return;
    __try {
        DWORD **b, **e, idx, key[3];
        void *it;
        LML_CITY ct;
        char lst[400], lbl[460];
        if (*(DWORD *)(obj + 0x24) != LML_MODE) return;
        idx = *(DWORD *)(obj + 0x2c);
        b = *(DWORD ***)(obj + 8); e = *(DWORD ***)(obj + 0xc);
        if (!b || idx >= (DWORD)(e - b)) return;
        it = b[idx];
        if (!lml_ok(it, 4) || ho_v(it, 0x30, 1, LML_P_STATE, 0, 0, 0, 0) != 2) return;
        key[0] = ho_v(it, 0x30, 1, 0xba64f91e, 0, 0, 0, 0);
        key[1] = ho_v(it, 0x30, 1, 0xfa64f93a, 0, 0, 0, 0);
        key[2] = ho_v(it, 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
        lml_snapshot(g_lml_adv, &ct);
        lml_cond_list(key, &ct, lst, sizeof(lst));     /* the unmet conditions, each with today's value */
        if (!lst[0]) lstrcpyA(lst, SC3TR(ho_spanish(), "resize.lml_soon", "el pr\xf3" "ximo mes", "next month"));
        wsprintfA(lbl, SC3TR(ho_spanish(), "resize.lml_label", "Se desbloquea con %.400s.", "Unlocks at %.400s."), lst);
        {   char eff[120];   /* LMBUFF: what it will do, after the condition (short: the label holds 4 lines) */
            lmb_effect_short(key, eff, sizeof(eff));
            if (eff[0] && lstrlenA(lbl) + 1 + lstrlenA(eff) < (int)sizeof(lbl)) { lstrcatA(lbl, " "); lstrcatA(lbl, eff); } }
        lml_settext(obj, 0x58, lbl);   /* where stock writes "Ya existente"; it wraps. +0x54 overlaps it (measured): not used */
        if (g_lml_log > 1) logf("LMLOCK> row %lu locked: %s", idx, lbl);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX on the landmark selection", GetExceptionCode()); }
}

/* SIMUI 0x1006759f: thiscall 0x10069029(catalog object, row) */
static DWORD __fastcall lml_select(BYTE *obj, void *edx, DWORD row) {
    DWORD a[1], r;
    (void)edx;
    a[0] = row;
    r = rz_thiscall_ret(obj, (void *)g_lml_sel, a, 1);
    lml_after_select(obj);
    lmb_after_select(obj);   /* LMBUFF: the Effect line of an open row */
    return r;
}

/* SIMADV 0x10009495: fastcall 0x1000a324(advisor) */
static void __fastcall lml_tick(BYTE *adv) {
    BYTE *head, *n, *city;
    LML_CITY ct;
    int guard, u = 0;
    rz_thiscall_ret(adv, (void *)g_lml_unlock, NULL, 0);
    if (!g_lmlock) return;
    __try {
        city = rl_city();
        if (g_lml_loadpend) { g_lml_loadpend = 0; g_lml_city = city; g_lml_silent = 1; }
        else if (city != g_lml_city) {
            logf("LMLOCK> new city (no saved landmark unlocks read): set cleared");
            g_lml_nunl = 0; g_lml_city = city; g_lml_silent = 1;
            lmp_reset("new city");
        }
        g_lml_adv = adv;
        lml_snapshot(adv, &ct);
        head = *(BYTE **)(adv + 0xa4);
        if (!lml_ok(head, 0x10)) return;
        for (n = *(BYTE **)(head + 8), guard = 0; n != head && guard < 4096; n = lml_next(n), guard++) {
            void *it = *(void **)(n + 0x1c);
            DWORD *k = (DWORD *)(n + 0x10);
            int bad;
            if (lml_is_unl(k[1], k[2]) || !lml_ok(it, 4)) continue;
            if (lml_locked(k, &ct, NULL, 0, &bad)) continue;
            lml_set_unl(k[1], k[2]);
            u++;
            if (!g_lml_silent) lml_announce(k);
        }
        if (u || g_lml_log > 1) logf("LMLOCK> tick: %d landmark(s) unlocked%s (pop %ld, year %ld, %d unlocked in all)", u,
                                     g_lml_silent ? " silently (first tick of this city)" : "", ct.pop, ct.year, g_lml_nunl);
        lml_note_show();
        lmp_pump();                                   /* PETITION: waiting ones, and those read from the save */
        g_lml_silent = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX in the tick", GetExceptionCode()); }
}

/* --- save: fake items for the stock writer loop (vt+0x2c -> obj with vt+0x14 key, vt+0x44 / vt+0x40 byte*) */
typedef struct { void **vt; DWORD key[3]; BYTE b44, b40; void **avt; } LML_FAKE;   /* avt: the "attrib" view at +0x14 */
static LML_FAKE g_lml_fake[LML_MAX + 8];
static int lmp_save_entries(LML_FAKE *f, int cap);   /* PETITION */
static void *__fastcall lml_f_attr(LML_FAKE *f) { return &f->avt; }
static DWORD *__fastcall lml_f_key(void **a) { return ((LML_FAKE *)((BYTE *)a - offsetof(LML_FAKE, avt)))->key; }
static BYTE *__fastcall lml_f_b44(LML_FAKE *f) { return &f->b44; }
static BYTE *__fastcall lml_f_b40(LML_FAKE *f) { return &f->b40; }
static void *g_lml_fvt[18], *g_lml_avt[8];

static void __cdecl lml_save_append(BYTE *vec, BYTE *layer) {
    int k, n = 0, np;
    if (!g_lmlock) return;
    __try {
        if (!g_lml_fvt[0]) {
            for (k = 0; k < 18; k++) g_lml_fvt[k] = (void *)lml_f_b40;
            for (k = 0; k < 8; k++) g_lml_avt[k] = (void *)lml_f_key;
            g_lml_fvt[0x2c / 4] = (void *)lml_f_attr;
            g_lml_fvt[0x40 / 4] = (void *)lml_f_b40;
            g_lml_fvt[0x44 / 4] = (void *)lml_f_b44;
        }
        for (k = 0; k < g_lml_nunl; k++) {
            LML_FAKE *f = &g_lml_fake[k];
            f->key[0] = 0x207EDC0E; f->key[1] = g_lml_unl[k].grp; f->key[2] = g_lml_unl[k].inst;
            f->b44 = 0; f->b40 = LML_MAGIC;
        }
        np = lmp_save_entries(&g_lml_fake[g_lml_nunl], 8);   /* PETITION: petitions still to show */
        for (k = 0; k < g_lml_nunl + np; k++) {
            LML_FAKE *f = &g_lml_fake[k];
            DWORD a[1];
            void *p = f;
            f->vt = g_lml_fvt; f->avt = g_lml_avt;
            a[0] = (DWORD)&p;
            rz_thiscall_ret(vec, (void *)g_lml_push, a, 1);            /* vector<item*>::push_back 0x1000b98f */
            n++;
        }
        if (n) logf("LMLOCK> save: %d unlocked landmark(s)%s appended to the City Planner record", g_lml_nunl, np ? " and petition(s) still to show" : "");
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMLOCK> fault 0x%08lX appending to the save", GetExceptionCode()); }
    (void)layer;
}

/* replaces SIMADV 0x1000747f..0x10007485 (sub eax,[ebp-0x30]; mov edx,[edi]; mov ecx,edi), back to 0x10007486 */
static __declspec(naked) void lml_save_stub(void) {
    __asm {
        pushad
        push dword ptr [ebp - 0x24]
        lea  eax, [ebp - 0x30]
        push eax
        call lml_save_append
        add  esp, 8
        popad
        mov  eax, [ebp - 0x2c]
        sub  eax, [ebp - 0x30]
        mov  edx, [edi]
        mov  ecx, edi
        jmp  dword ptr [g_lml_save_back]
    }
}

static void __cdecl lml_load_entry(const DWORD *key, DWORD b2) {
    __try {
        if ((b2 & 0xff) == LML_MAGIC && key[0] == 0x207EDC0E) {
            lml_set_unl(key[1], key[2]);
            if (g_lml_log > 1) logf("LMLOCK> load: 0x%08lX,0x%08lX unlocked (saved)", key[1], key[2]);
        }
        else lmp_load_entry(key, b2);                  /* PETITION */
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}

/* replaces SIMADV 0x100072cd..0x100072d3 (mov eax,[ebp-0x20]; cmp byte [ebp-0xe],0), back to 0x100072d4 */
static __declspec(naked) void lml_load_stub(void) {
    __asm {
        pushad
        movzx eax, byte ptr [ebp - 0xe]
        push eax
        lea  eax, [ebp - 0x38]
        push eax
        call lml_load_entry
        add  esp, 8
        popad
        mov  eax, [ebp - 0x20]
        cmp  byte ptr [ebp - 0xe], 0
        jmp  dword ptr [g_lml_load_back]
    }
}

/* SIMADV vtable 0x10030458 slot 0x1c: uchar Load(cISC3City *, cIGZDBSegment *) = 0x100071ed */
static BYTE __fastcall lml_load(BYTE *layer, void *edx, void *city, void *seg) {
    DWORD a[2], r;
    (void)edx;
    if (g_lmlock) { g_lml_nunl = 0; g_lml_loadpend = 1; lmp_reset("load"); }
    a[0] = (DWORD)city; a[1] = (DWORD)seg;
    r = rz_thiscall_ret(layer, (void *)g_lml_load, a, 2);
    if (g_lmlock) logf("LMLOCK> City Planner record read: %d landmark unlock(s) restored", g_lml_nunl);
    return (BYTE)r;
}

static int lml_rel32(BYTE *site, DWORD want, void *to) {
    DWORD old;
    if (site[0] != 0xe8 || (DWORD)(site + 5 + *(LONG *)(site + 1)) != want) return 0;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    InterlockedExchange((LONG volatile *)(site + 1), (LONG)((DWORD)to - (DWORD)(site + 5)));
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return 1;
}

static void lml_jmp7(BYTE *site, void *to) {
    DWORD old;
    VirtualProtect(site, 7, PAGE_EXECUTE_READWRITE, &old);
    site[0] = 0xE9; *(DWORD *)(site + 1) = (DWORD)to - (DWORD)(site + 5); site[5] = 0x90; site[6] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), site, 7);
}

static void lml_install(void) {
    static const BYTE sv[7] = { 0x2b, 0x45, 0xd0, 0x8b, 0x17, 0x8b, 0xcf };   /* 0x1000747f */
    static const BYTE ld[7] = { 0x8b, 0x45, 0xe0, 0x80, 0x7d, 0xf2, 0x00 };   /* 0x100072cd */
    BYTE *A = NULL, *S = NULL;
    DWORD *slot, old, t0 = GetTickCount();
    if (!g_lmlock) { logf("LMLOCK> off (sc3resize.ini [lmlock] on=0 or SC3RESIZE_LMLOCK=0): every landmark listed as stock"); return; }
    while ((!(A = (BYTE *)GetModuleHandleA("SIMADV.DLL")) || !(S = (BYTE *)GetModuleHandleA("SIMUI.DLL"))) && arm_more(t0)) { }   /* ARMWAIT */
    arm_note("LMLOCK", t0, A && S);
    if (!A || !S) { logf("LMLOCK> SIMADV / SIMUI not loaded: off"); g_lmlock = 0; return; }
    slot = (DWORD *)(A + 0x30474);
    if (A[0xb0c9] != 0xe8 || (DWORD)(A + 0xb0ce + *(LONG *)(A + 0xb0ca)) != (DWORD)A + 0xb0dd ||
        A[0x9495] != 0xe8 || (DWORD)(A + 0x949a + *(LONG *)(A + 0x9496)) != (DWORD)A + 0xa324 ||
        S[0x6759f] != 0xe8 || (DWORD)(S + 0x675a4 + *(LONG *)(S + 0x675a0)) != (DWORD)S + 0x69029 ||
        memcmp(A + 0x747f, sv, 7) || memcmp(A + 0x72cd, ld, 7) || *slot != (DWORD)A + 0x71ed ||
        A[0xb98f] != 0x8b) {
        logf("LMLOCK> SIMADV / SIMUI differ from shipped: off"); g_lmlock = 0; return; }
    lml_load_rules();
    g_lml_fill = (DWORD)A + 0xb0dd; g_lml_unlock = (DWORD)A + 0xa324; g_lml_sel = (DWORD)S + 0x69029;
    g_lml_load = (DWORD)A + 0x71ed; g_lml_push = (DWORD)A + 0xb98f;
    g_lml_save_back = (DWORD)A + 0x7486; g_lml_load_back = (DWORD)A + 0x72d4;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) { logf("LMLOCK> SIMADV+0x30474 not writable: off"); g_lmlock = 0; return; }
    InterlockedExchange((LONG volatile *)slot, (LONG)(DWORD)lml_load);
    lml_jmp7(A + 0x72cd, (void *)lml_load_stub);
    lml_jmp7(A + 0x747f, (void *)lml_save_stub);
    lml_rel32(A + 0xb0c9, (DWORD)A + 0xb0dd, (void *)lml_fill);
    lml_rel32(A + 0x9495, (DWORD)A + 0xa324, (void *)lml_tick);
    lml_rel32(S + 0x6759f, (DWORD)S + 0x69029, (void *)lml_select);   /* no restore (task onramp) */
#ifdef SC3_LMSEL
    g_lms_after_select = lmb_after_all;      /* lmselect's own direct selection call (lms_select_first): this and LMBUFF */
#endif
    lmp_install(A);                            /* PETITION */
    arm_on(ARM_LMLOCK);
    logf("LMLOCK> on: landmark list SIMADV+0xb0c9, selection SIMUI+0x6759f, tick SIMADV+0x9495, save +0x747f, load +0x72cd / +0x30474%s",
#ifdef SC3_LMSEL
         " (classes from lmselect)"
#else
         " (lmselect not built in: every landmark uses class3)"
#endif
         );
}

static DWORD WINAPI lml_thread(LPVOID x) { (void)x; lml_install(); arm_done(ARM_LMLOCK); return 0; }

/* ================= PETITION (lmpet, round 2026-12-01 round 2; evidence re/analysis/LANDMARK_LOCKS.md 8,
 * verify/lmlock/RESULTS.md 6). A real City Planner style petition when landmarks unlock, in place of the in-frame box.
 * Switch: sc3resize.ini [lmlock] petition=1 (default) / SC3RESIZE_LMPET, acts only when LMLOCK is on.
 *
 * Data (netpack package re/tools/netmod/examples/landmark_petitions, served by sc3netmod's overlay): 6 petition ids
 * LMP_ID0 + class (0 = no class), each with the four records of a stock reward petition (ids 1 / 4 / 7 / 10: NAME,
 * HEADING, MESSAGE, TICKER, no buttons) in the stock groups, per language, and a PetitionerExtraInfo.ini row "2,0"
 * (the reward petitions' face). Without the package GetPetitionerStringGroup (vt+0x2c, SIMADV 0x1001fdec) answers 0
 * for our ids and LMLOCK shows its in-frame box as before.
 *
 * Stock path used [CONFIRMED by static reading, SIMADV]:
 *   raise    0x1002087a(mgr, id, 0, 1) -> 0x100208ac(mgr, id, 0, p3 0, p4 0, p5 1): a 0x1c record, +0x11 = 1 (life),
 *            queued once (0x100230b0 refuses an id already in the queue and sets its seen byte +0x16), arrival ticker
 *            (0x10022fd2 -> 0x10023cae kind 8). Raised again every tick while unanswered, as the stock advisors do
 *            (lmp_pump). The City Planner's reward path 0x1001dcbd passes p3 = 1 (sticky), which keeps an answered
 *            record for ever and would block a second petition of the class; with p3 = 0 the aging 0x100240ab erases
 *            the answered record at the next month, so a class can petition again in the same city.
 *   window   SIMUI 0x1000690a: GetPetitionerStructureFromID (vt+0x1c, slot 0x10031520 = 0x10021b7c -> 0x10023539)
 *            fills the record: [4] name, [5] heading, [6] message (cRZString, vt+0xc assigns (ptr, len)), [7..10]
 *            buttons / reactions (absent = one OK). Our message carries %LANDMARK%, which cSC3String::ReplaceParameters
 *            (0x1002a6d3) leaves alone (not one of the tokens of 0x1002a773); lmp_getrec replaces it.
 *   answer   SIMUI 0x10007c7a -> vt+0x24 PetitionerButtonPressed 0x1002096a(id, 0/1/2): 0x10024033 (ticker X/Y only
 *            for 1/2), 0x100231b6 marks +0x13 answered (needs +0x11, +0x14 or +0x15: our +0x11 = 1), 0x10021180
 *            (sound for 1/2), then `id - 1 < 0x12f` fails for our ids and it returns 0 (no advisor dispatch).
 *   save     cISC3CityLayer::Save 0x1001e98d (vtable 0x1003148c slot 0x28 = 0x100314b4, this = mgr + 8) writes the
 *            queue *(this+0x20) with 0x1002427b: count, then each record. lmp_save unlinks our nodes (list: head =
 *            **(queue+4), node next/prev/record, 0x100246d4) for the stock write and puts them back after, so the
 *            stock game never reads our ids. An unanswered one is kept as an entry of LMLOCK's City Planner record
 *            ({id, landmark group, instance}, second byte = count) and raised again on the first tick after a load.
 */
#define LMP_ID0   0x4C4D5000   /* "LMP": LMP_ID0 + class 0..5. > 0x12f (303), so no answer dispatch; no stock record uses them */
#define LMP_N     6
#define LMP_KIND_MESSAGE 4     /* PETITIONER_STRINGS_* index: ADVICE 0, BUTTON1, BUTTON2, HEADING 3, MESSAGE 4, NAME 5 ... */

typedef struct { int want, count; DWORD grp, inst; } LMP_NOTE;   /* want: to raise; count / first landmark: the message */
static LMP_NOTE g_lmp[LMP_N];
static int      g_lmp_new[LMP_N];          /* unlocks this tick, per class */
static DWORD    g_lmp_newkey[LMP_N][2];
static CRITICAL_SECTION g_lmp_cs;
static DWORD    g_lmp_raise, g_lmp_getrec, g_lmp_save;   /* stock 0x1002087a, 0x10021b7c, 0x1001e98d */
static int      g_lmp_nodata_logged;

static int lmp_ours(DWORD id) { return (DWORD)(id - LMP_ID0) < LMP_N; }
static void *lmp_mgr(void) { BYTE *c = rl_city(); return c ? (void *)ho_v(c, 0x1b4, 0, 0, 0, 0, 0, 0) : NULL; }   /* cISC3City::GetPetitionerManager */

static void lmp_reset(const char *why) {
    if (!g_lmp_on) return;
    EnterCriticalSection(&g_lmp_cs);
    memset(g_lmp, 0, sizeof(g_lmp)); memset(g_lmp_new, 0, sizeof(g_lmp_new));
    LeaveCriticalSection(&g_lmp_cs);
    if (g_lml_log > 1) logf("LMPET> petition state cleared (%s)", why);
}

/* the record of `id` in the petitioner queue (mgr + 0x28), NULL when absent; *ans = its answered byte +0x13 */
static BYTE *lmp_find(void *mgr, DWORD id, int *ans) {
    BYTE *q, *head, *n, *rec = NULL;
    void *lk;
    int guard = 0;
    if (ans) *ans = 0;
    q = *(BYTE **)((BYTE *)mgr + 0x28);
    if (!lml_ok(q, 0x10) || !lml_ok(*(void **)(q + 4), 4)) return NULL;
    lk = *(void **)(q + 0xc);
    if (lml_ok(lk, 4)) ho_v(lk, 4, 0, 0, 0, 0, 0, 0);
    head = **(BYTE ***)(q + 4);
    for (n = *(BYTE **)head; n != head && guard < 4096; n = *(BYTE **)n, guard++) {
        BYTE *r = *(BYTE **)(n + 8);
        if (lml_ok(r, 0x1c) && *(DWORD *)r == id) { rec = r; if (ans) *ans = r[0x13]; break; }
    }
    if (lml_ok(lk, 4)) ho_v(lk, 8, 0, 0, 0, 0, 0, 0);
    return rec;
}

/* task lmlang: the language sc3netmod LANGTWIN serves netpack's Res\Text\ENGLISH texts in, "" = none / older sc3netmod */
static const char *lmp_twin_lang(void) {
    typedef const char *(__cdecl *PFN_LT)(void);
    HMODULE m = GetModuleHandleA("sc3netmod.dll");
    PFN_LT f = m ? (PFN_LT)GetProcAddress(m, "sc3netmod_langtwin") : NULL;
    const char *c = f ? f() : "";
    return c ? c : "";
}
static int lmp_has_text(void *mgr, DWORD id) { return ho_v(mgr, 0x2c, 2, LMP_KIND_MESSAGE, id, 0, 0, 0) != 0; }   /* GetPetitionerStringGroup */

/* every City Planner tick. The queue is a monthly re-confirm list: the aging 0x100240ab erases each record with
   p3 = 0 whose seen byte +0x16 is 0, then 0x10024059 clears +0x16 on all, and an advisor keeps its petition by raising
   it again (0x100230b0 finds the id and sets +0x16 = 1) [measured run A: two petitions queued at 1/6/2033 were gone a
   month later]. So: absent and wanted -> queue it; there and unanswered -> raise again (keeps it); there and answered
   -> leave it, the next aging erases it and a later unlock of that class can petition again. */
static void lmp_pump(void) {
    void *mgr = lmp_mgr();
    int c;
    if (!g_lmp_on || !lml_ok(mgr, 4)) return;
    __try {
        for (c = 0; c < LMP_N; c++) {
            DWORD id = LMP_ID0 + c, a[3];
            int ans;
            BYTE *rec = lmp_find(mgr, id, &ans);
            if (rec && ans) continue;                     /* answered: the aging erases it */
            if (!rec && !g_lmp[c].want) continue;
            a[0] = id; a[1] = 0; a[2] = 1;
            rz_thiscall_ret(mgr, (void *)g_lmp_raise, a, 3);
            if (!rec) {
                rec = lmp_find(mgr, id, &ans);
                logf("LMPET> petition 0x%08lX %s (%d landmark(s), first 0x%08lX,0x%08lX)", id, rec ? "queued" : "NOT queued",
                     g_lmp[c].count, g_lmp[c].grp, g_lmp[c].inst);
            }
            if (rec) g_lmp[c].want = 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMPET> fault 0x%08lX raising a petition", GetExceptionCode()); }
}

/* this tick's unlocks of one class -> its petition. 0 = no petition text (package missing): the caller shows the box */
static int lmp_queue(int c, int n, DWORD grp, DWORD inst) {
    void *mgr = lmp_mgr();
    DWORD id = LMP_ID0 + c;
    int ans = 0;
    BYTE *rec;
    if (!g_lmp_on || !lml_ok(mgr, 4)) return 0;
    __try {
        if (!lmp_has_text(mgr, id)) {
            if (!g_lmp_nodata_logged++) logf("LMPET> no petition text for 0x%08lX (package landmark_petitions not installed, or sc3netmod off): in-frame box", id);
            return 0;
        }
        rec = lmp_find(mgr, id, &ans);
        EnterCriticalSection(&g_lmp_cs);
        if ((rec && !ans) || g_lmp[c].want) g_lmp[c].count += n;   /* a petition of this class is waiting: it now names more */
        else { g_lmp[c].count = n; g_lmp[c].grp = grp; g_lmp[c].inst = inst; }
        if (!rec || ans) g_lmp[c].want = 1;
        LeaveCriticalSection(&g_lmp_cs);
        if (rec && !ans) logf("LMPET> petition 0x%08lX still waiting: now %d landmark(s)", id, g_lmp[c].count);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMPET> fault 0x%08lX on a petition", GetExceptionCode()); return 0; }
    lmp_pump();
    return 1;
}

/* the tick's unlocks, from lml_note_show: 1 = petitions took them all */
static int lmp_take_notes(void) {
    int c, all = 1, any = 0;
    for (c = 0; c < LMP_N; c++) if (g_lmp_new[c]) {
        any = 1;
        if (!lmp_queue(c, g_lmp_new[c], g_lmp_newkey[c][0], g_lmp_newkey[c][1])) all = 0;
        g_lmp_new[c] = 0;
    }
    return any && all;
}

static void lmp_note_unlock(const DWORD key[3]) {
    int c = lml_class_of(key);
    if (c < 0 || c >= LMP_N) c = 0;
    if (!g_lmp_new[c]++) { g_lmp_newkey[c][0] = key[1]; g_lmp_newkey[c][1] = key[2]; }
}

/* vtable 0x10031504 slot 0x1c (0x10031520): bool GetPetitionerStructureFromID(uint32 id, tPetitionerRecord *) */
static BYTE __fastcall lmp_getrec(BYTE *mgr, void *edx, DWORD id, DWORD *rec) {
    DWORD a[2], r;
    (void)edx;
    a[0] = id; a[1] = (DWORD)rec;
    r = rz_thiscall_ret(mgr, (void *)g_lmp_getrec, a, 2);
    if ((r & 0xff) && lmp_ours(id) && rec) __try {
        void *s = (void *)rec[6];                                    /* the message */
        const char *b, *e, *t;
        char nm[96], rep[200], *out;
        LMP_NOTE nt;
        DWORD key[3];
        int n, pre;
        if (!lml_ok(s, 0xc)) return (BYTE)r;
        b = *(const char **)((BYTE *)s + 4); e = *(const char **)((BYTE *)s + 8);
        if (!b || e <= b || e - b > 8000) return (BYTE)r;
        for (t = b; t + 10 <= e && memcmp(t, "%LANDMARK%", 10); t++) ;
        if (t + 10 > e) return (BYTE)r;
        EnterCriticalSection(&g_lmp_cs); nt = g_lmp[id - LMP_ID0]; LeaveCriticalSection(&g_lmp_cs);
        key[0] = 0x207EDC0E; key[1] = nt.grp; key[2] = nt.inst;
        lml_notice_name(key, nm, sizeof(nm));
        /* the phrase follows the records' language, not the UI's: netpack writes the English text into Res\Text\ENGLISH
           (netpack.py _names, owner 2026-11-17), the folder a Spanish game reads, and a Spanish twin that sc3netmod
           LANGTWIN serves when that folder's text is Spanish (task lmlang 2026-12-01). So mods language es -> English
           only when no Spanish twin is served (older sc3netmod, SC3NETMOD_LANGTWIN=0, package installed without twins). */
        if (nt.count > 1) wsprintfA(rep, !lstrcmpA(sc3lang_code(ho_spanish()), "es") && lstrcmpA(lmp_twin_lang(), "es")
                                    ? "%d landmarks, among them %.80s" :
                                    SC3TR(ho_spanish(), "resize.lmp_many", "%d edificios destacados, entre ellos %.80s",
                                          "%d landmarks, among them %.80s"), nt.count, nm);
        else lstrcpynA(rep, nm, sizeof(rep));
        pre = (int)(t - b);
        n = (int)(e - b) - 10 + lstrlenA(rep);
        out = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1);
        if (!out) return (BYTE)r;
        memcpy(out, b, pre);
        memcpy(out + pre, rep, lstrlenA(rep));
        memcpy(out + pre + lstrlenA(rep), t + 10, (e - t) - 10);
        out[n] = 0;
        ho_v(s, 0x0c, 2, (DWORD)out, (DWORD)n, 0, 0, 0);            /* cRZString assign (ptr, len), as 0x1002a46a */
        HeapFree(GetProcessHeap(), 0, out);
        if (g_lml_log > 1) logf("LMPET> petition 0x%08lX shown: %s", id, rep);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMPET> fault 0x%08lX filling a petition", GetExceptionCode()); }
    return (BYTE)r;
}

/* vtable 0x1003148c slot 0x28 (0x100314b4): uchar Save(cISC3City *, cIGZDBSegment *), this = mgr + 8, queue = this+0x20 */
#define LMP_MAXUN 64
static BYTE __fastcall lmp_save(BYTE *lay, void *edx, void *city, void *seg) {
    DWORD a[2], r;
    BYTE *un[LMP_MAXUN], *pv[LMP_MAXUN], *q = NULL, *head, *n, *nx;
    void *lk = NULL;
    int k = 0, i;
    (void)edx;
    __try {
        q = *(BYTE **)(lay + 0x20);
        if (lml_ok(q, 0x10) && lml_ok(*(void **)(q + 4), 4)) {
            lk = *(void **)(q + 0xc);
            if (lml_ok(lk, 4)) ho_v(lk, 4, 0, 0, 0, 0, 0, 0); else lk = NULL;
            head = **(BYTE ***)(q + 4);
            for (n = *(BYTE **)head; n != head && k < LMP_MAXUN; n = nx) {
                BYTE *rec = *(BYTE **)(n + 8);
                nx = *(BYTE **)n;
                if (!lml_ok(rec, 4) || !lmp_ours(*(DWORD *)rec)) continue;
                pv[k] = *(BYTE **)(n + 4);                            /* unlink: prev->next = next, next->prev = prev */
                *(BYTE **)pv[k] = nx; *(BYTE **)(nx + 4) = pv[k];
                un[k++] = n;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMPET> fault 0x%08lX before the petitioner save", GetExceptionCode()); }
    a[0] = (DWORD)city; a[1] = (DWORD)seg;
    r = rz_thiscall_ret(lay, (void *)g_lmp_save, a, 2);
    __try {
        for (i = k - 1; i >= 0; i--) {                                 /* back, in reverse order, each after its old prev */
            BYTE *p = pv[i], *nn = *(BYTE **)p;
            *(BYTE **)un[i] = nn; *(BYTE **)(un[i] + 4) = p;
            *(BYTE **)(nn + 4) = un[i]; *(BYTE **)p = un[i];
        }
        if (lk) ho_v(lk, 8, 0, 0, 0, 0, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMPET> fault 0x%08lX after the petitioner save", GetExceptionCode()); }
    if (k) logf("LMPET> petitioner save: %d landmark petition(s) left out of the record (stock game reads none)", k);
    return (BYTE)r;
}

/* LMLOCK's City Planner record: the petitions still to show, as entries {id, group, instance} + second byte = count */
static int lmp_save_entries(LML_FAKE *f, int cap) {
    void *mgr = lmp_mgr();
    int c, k = 0;
    if (!g_lmp_on || !lml_ok(mgr, 4)) return 0;
    for (c = 0; c < LMP_N && k < cap; c++) {
        int ans = 0;
        BYTE *rec = lmp_find(mgr, LMP_ID0 + c, &ans);
        if (!((rec && !ans) || g_lmp[c].want)) continue;
        f[k].key[0] = LMP_ID0 + c; f[k].key[1] = g_lmp[c].grp; f[k].key[2] = g_lmp[c].inst;
        f[k].b44 = 0; f[k].b40 = (BYTE)(g_lmp[c].count < 1 ? 1 : g_lmp[c].count > 255 ? 255 : g_lmp[c].count);
        k++;
    }
    return k;
}

static void lmp_load_entry(const DWORD *key, DWORD b2) {
    int c = (int)(key[0] - LMP_ID0);
    if (!g_lmp_on || !lmp_ours(key[0])) return;
    g_lmp[c].want = 1; g_lmp[c].count = (int)(b2 & 0xff) ? (int)(b2 & 0xff) : 1; g_lmp[c].grp = key[1]; g_lmp[c].inst = key[2];
    logf("LMPET> load: petition 0x%08lX unanswered at save (%d landmark(s)): raised again on the first tick", key[0], g_lmp[c].count);
}

static int lmp_slot(BYTE *A, DWORD rva, DWORD want, void *to, DWORD *stock) {
    DWORD *slot = (DWORD *)(A + rva), old;
    if (*slot != (DWORD)A + want) return 0;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return 0;
    *stock = *slot;
    InterlockedExchange((LONG volatile *)slot, (LONG)(DWORD)to);
    return 1;
}

static void lmp_install(BYTE *A) {
    if (!g_lmpet) { logf("LMPET> off (sc3resize.ini [lmlock] petition=0 or SC3RESIZE_LMPET=0): unlocks shown in the in-frame box"); return; }
    InitializeCriticalSection(&g_lmp_cs);
    if (*(DWORD *)(A + 0x31530) != (DWORD)A + 0x1fdec || *(DWORD *)(A + 0x2087a) != 0x0c2474ff ||
        *(DWORD *)(A + 0x31520) != (DWORD)A + 0x21b7c || *(DWORD *)(A + 0x314b4) != (DWORD)A + 0x1e98d) {
        logf("LMPET> SIMADV petitioner manager differs from shipped: off (in-frame box)"); return; }
    g_lmp_raise = (DWORD)A + 0x2087a;
    if (!lmp_slot(A, 0x31520, 0x21b7c, (void *)lmp_getrec, &g_lmp_getrec)) { logf("LMPET> slot 0x10031520 not writable: off"); return; }
    if (!lmp_slot(A, 0x314b4, 0x1e98d, (void *)lmp_save, &g_lmp_save)) {
        DWORD old; VirtualProtect(A + 0x31520, 4, PAGE_READWRITE, &old);
        InterlockedExchange((LONG volatile *)(A + 0x31520), (LONG)g_lmp_getrec);
        logf("LMPET> slot 0x100314b4 not writable: off"); return; }
    g_lmp_on = 1;
    logf("LMPET> on: petitions 0x%08X..0x%08X, raise SIMADV+0x2087a, message slot +0x31520, petitioner save slot +0x314b4", LMP_ID0, LMP_ID0 + LMP_N - 1);
}
