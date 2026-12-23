/* ================= LMBUFF (child lmbuff, round 2026-12-01b; evidence re/analysis/LANDMARK_BUFFS.md, verify/lmbuff/RESULTS.md).
 * Landmarks do something for their city, by purpose and size: worship, government, culture, tower, business, palace,
 * monument, square, venue (1..9), each at lmselect's volume class (1..5).
 *
 * How (owner pick 2026-12-01, option a):
 *   - sc3mods.dll declares the 45 agent types 18111..18195 = 18100 + 10 x category + class, parent 18000 (LoadRegistry,
 *     sc3mods.c LANDMARK BUFF TYPES); sc3mods_lmbuff_types() says how many.
 *   - here, once, before the first city's occupants exist, every landmark exemplar (attrib cache, SIMADV 0x10029f5b
 *     -> app vt+0x44, iterator vt+0x2c / vt+0x10, the walk of the stock landmark list SIMADV 0x10008ef2) whose type is
 *     18000..18045 gets its buff type written into the attrib's type dword (attrib vt+0x50 = mov eax,[ecx+8], SIMGEOM
 *     0x1001b405; the occupant asks it every time, vt+0x88 0x1001cf82). Files on disk keep their types, and a save
 *     resolves the key, not the saved type (SIMGEOM 0x100031c7), so the stock game reads a buffed city as stock.
 *   - the rows for the 45 types come from the netpack package landmark_buffs (re/tools/lmbuff_pack.py) through sc3netmod's
 *     overlay SYS.PAK and the stock loaders. Without that package (or with sc3netmod off) LMBUFF does nothing.
 *   - the moment: SIMGEOM building layer cISC3CityLayer slots 0x1c Init(city, segment) (the load) and 0x24 Init(city)
 *     (vtable 0x10029278 = 0x10002cc2 / 0x100023e8), wrapped: the retype runs before the stock one, the first time either
 *     is called. Never again in that session, so OccupantInserted and OccupantRemoved always see the same type.
 *   - the landmark window: "Effect, size n (f %): ..." in the label obj+0x58 of a selected row that is neither placed nor
 *     locked; LMLOCK appends it to its condition for a locked row.
 * Switch: sc3resize.ini [buildings] lmbuff=0 or SC3RESIZE_LMBUFF=0 (the mods page row writes the env): no retype, no
 * label, every landmark keeps its stock type. Category: bldimport_landmarks.ini [0xGROUP,0xINST] buff=<name>|none, then
 * the table of the 108 stock and Maxis-pack keys (sc3resize_lmbuff_tab.h), else monument. */
#include "sc3resize_lmbuff_tab.h"

#define LMB_NCAT    9
#define LMB_MAX     1024
static int g_lmbuff = 1;           /* config: sc3resize.ini [buildings] lmbuff, SC3RESIZE_LMBUFF */
static int g_lmb_on;               /* the retype ran */
static int g_lmb_log = 1;          /* sc3resize.ini [buildings] lmbuff_log, SC3RESIZE_LMBUFF_LOG (2 = a line per landmark) */
static int g_lmb_ready;            /* installed (declared types + package + SIMGEOM as shipped) */
static volatile LONG g_lmb_done;
static DWORD g_lmb_init1, g_lmb_init2, g_lmb_sel;
static const char *k_lmb_name[LMB_NCAT + 1] = { "", "worship", "government", "culture", "tower", "business", "palace",
                                                "monument", "square", "venue" };
static const int k_lmb_pct[6] = { 0, 50, 75, 100, 125, 150 };
typedef struct { DWORD grp, inst; BYTE cat, cls; } LMB_REC;
static LMB_REC g_lmb[LMB_MAX];
static int g_lmb_n;
static BYTE *g_lmb_getter;
static int g_lmb_voff = -1;
static DWORD g_lmb_idm;            /* SIMGEOM sc3_geom_get_id_manager 0x1001bead */

static void lml_after_select(BYTE *obj);   /* sc3resize_lmlock.c (included after this file) */
static int g_lmlock;

static int lmb_ok(const void *p, int n) { return p && !IsBadReadPtr(p, n); }

static int lmb_cat_of_name(const char *s) {
    int c;
    for (c = 1; c <= LMB_NCAT; c++) if (!lstrcmpiA(s, k_lmb_name[c])) return c;
    return !lstrcmpiA(s, "none") ? 0 : -1;
}

/* the purpose of a landmark key: importer line, then the stock / pack table, then monument */
static int lmb_category(const DWORD key[3]) {
    char p[MAX_PATH], sec[48], v[32];
    int i, c;
    cv_path(p, sizeof(p), "bldimport\\bldimport_landmarks.ini");
    wsprintfA(sec, "0x%08lX,0x%08lX", key[1], key[2]);
    if (GetPrivateProfileStringA(sec, "buff", "", v, sizeof(v), p) && v[0]) {
        c = lmb_cat_of_name(v);
        if (c >= 0) return c;
        logf("LMBUFF> bldimport_landmarks.ini [%s] buff=%s: not a category, the table / default is used", sec, v);
    }
    for (i = 0; i < (int)(sizeof(k_lmb_keys) / sizeof(k_lmb_keys[0])); i++)
        if (k_lmb_keys[i].grp == key[1] && k_lmb_keys[i].inst == key[2]) return k_lmb_keys[i].cat;
    return 7;   /* monument */
}

static const LMB_REC *lmb_find(const DWORD key[3]) {
    int i;
    for (i = 0; i < g_lmb_n; i++) if (g_lmb[i].grp == key[1] && g_lmb[i].inst == key[2]) return &g_lmb[i];
    return NULL;
}

/* the player's line for a key, empty when it has no buff */
static void lmb_effect(const DWORD key[3], char *out, int cap) {
    static const SC3TXT k_eff[LMB_NCAT] = {   /* category 1..9 at index 0..8 */
        { SC3KEY("resize.lmb_worship"), "m\xe1s valor para las viviendas cercanas, mejor aprobaci\xf3n, menos crimen y m\xe1s sitio para viviendas",
          "homes nearby gain value, better approval, less crime and more room for homes" },
        { SC3KEY("resize.lmb_government"), "m\xe1s valor para los comercios cercanos, mejor aprobaci\xf3n y mucho menos crimen",
          "shops nearby gain value, better approval and much less crime" },
        { SC3KEY("resize.lmb_culture"), "m\xe1s valor para viviendas y comercios cercanos, mejor aprobaci\xf3n y m\xe1s sitio para viviendas",
          "homes and shops nearby gain value, better approval and more room for homes" },
        { SC3KEY("resize.lmb_tower"), "m\xe1s valor para los comercios cercanos, m\xe1s demanda comercial y m\xe1s sitio para comercios",
          "shops nearby gain value, more commercial demand and more room for shops" },
        { SC3KEY("resize.lmb_business"), "m\xe1s valor para comercios e industria cercanos, mucho m\xe1s sitio para comercios y algo de demanda comercial",
          "shops and industry nearby gain value, much more room for shops and some commercial demand" },
        { SC3KEY("resize.lmb_palace"), "mucho m\xe1s valor para las viviendas cercanas, mejor aprobaci\xf3n, menos crimen y m\xe1s sitio para viviendas",
          "homes nearby gain a lot of value, better approval, less crime and more room for homes" },
        { SC3KEY("resize.lmb_monument"), "m\xe1s valor para las viviendas cercanas, mejor aprobaci\xf3n y mucho m\xe1s sitio para viviendas",
          "homes nearby gain value, better approval and much more room for homes" },
        { SC3KEY("resize.lmb_square"), "m\xe1s valor para viviendas y comercios cercanos, aire m\xe1s limpio y algo de demanda comercial",
          "homes and shops nearby gain value, cleaner air and some commercial demand" },
        { SC3KEY("resize.lmb_venue"), "m\xe1s valor para los comercios cercanos, mucha m\xe1s demanda comercial, m\xe1s sitio para viviendas y algo m\xe1s de crimen",
          "shops nearby gain value, much more commercial demand, more room for homes and a little more crime" } };
    const LMB_REC *r = g_lmb_on ? lmb_find(key) : NULL;
    int es = ho_spanish();
    out[0] = 0;
    if (!r || r->cat < 1 || r->cat > LMB_NCAT) return;
    _snprintf(out, cap, SC3TR(es, "resize.lmb_line", "Efecto, tama\xf1o %d (%d %%): %.200s.", "Effect, size %d (%d %%): %.200s."),
              r->cls, k_lmb_pct[r->cls], sc3lang_txt(es, &k_eff[r->cat - 1]));
    out[cap - 1] = 0;
}

/* the short form for a locked row, after LMLOCK's condition (the label holds 4 lines): "Effect (150 %): Tower." */
static void lmb_effect_short(const DWORD key[3], char *out, int cap) {
    static const SC3TXT k_nm[LMB_NCAT] = {
        { SC3KEY("resize.lmb_n_worship"), "Culto", "Worship" },
        { SC3KEY("resize.lmb_n_government"), "Gobierno", "Government" },
        { SC3KEY("resize.lmb_n_culture"), "Cultura", "Culture" },
        { SC3KEY("resize.lmb_n_tower"), "Torre", "Tower" },
        { SC3KEY("resize.lmb_n_business"), "Negocios", "Business" },
        { SC3KEY("resize.lmb_n_palace"), "Palacio", "Palace" },
        { SC3KEY("resize.lmb_n_monument"), "Monumento", "Monument" },
        { SC3KEY("resize.lmb_n_square"), "Plaza", "Square" },
        { SC3KEY("resize.lmb_n_venue"), "Recinto", "Venue" } };
    const LMB_REC *r = g_lmb_on ? lmb_find(key) : NULL;
    int es = ho_spanish();
    out[0] = 0;
    if (!r || r->cat < 1 || r->cat > LMB_NCAT) return;
    _snprintf(out, cap, SC3TR(es, "resize.lmb_short", "Efecto (%d %%): %.40s.", "Effect (%d %%): %.40s."),
              k_lmb_pct[r->cls], sc3lang_txt(es, &k_nm[r->cat - 1]));
    out[cap - 1] = 0;
}

static void lmb_settext(BYTE *obj, DWORD off, const char *text) {
    BYTE s[0x20];
    void *c = *(void **)(obj + off);
    if (!lmb_ok(c, 4)) return;
    ho_str(s, text);
    ho_v(c, 0x10, 1, (DWORD)s, 0, 0, 0, 0);
    ho_str_free(s);
}

/* the selected landmark row's key and state (0 open, 1 placed, 2 locked by LMLOCK); 0 = not a landmark row */
static int lmb_row(BYTE *obj, DWORD key[3], DWORD *state) {
    DWORD **b, **e, idx;
    void *it;
    if (*(DWORD *)(obj + 0x24) != 0x22e92581) return 0;
    idx = *(DWORD *)(obj + 0x2c);
    b = *(DWORD ***)(obj + 8); e = *(DWORD ***)(obj + 0xc);
    if (!b || idx >= (DWORD)(e - b)) return 0;
    it = b[idx];
    if (!lmb_ok(it, 4)) return 0;
    key[0] = ho_v(it, 0x30, 1, 0xba64f91e, 0, 0, 0, 0);
    key[1] = ho_v(it, 0x30, 1, 0xfa64f93a, 0, 0, 0, 0);
    key[2] = ho_v(it, 0x30, 1, 0xfa64f957, 0, 0, 0, 0);
    *state = ho_v(it, 0x30, 1, 0xc2ebe7d0, 0, 0, 0, 0);
    return 1;
}

/* after the stock selection 0x10069029: an open row gets its effect in the label (a locked one: LMLOCK appends it) */
static void lmb_after_select(BYTE *obj) {
    if (!g_lmb_on) return;
    __try {
        DWORD key[3], st;
        char t[300];
        if (!lmb_row(obj, key, &st) || st) return;
        lmb_effect(key, t, sizeof(t));
        if (t[0]) lmb_settext(obj, 0x58, t);
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMBUFF> fault 0x%08lX on the landmark selection", GetExceptionCode()); }
}

/* both features after a selection: LMSEL's own direct call (g_lms_after_select) and our call site wrapper */
static void lmb_after_all(BYTE *obj) {
    lml_after_select(obj);   /* does nothing with LMLOCK off */
    lmb_after_select(obj);
}

/* SIMUI 0x1006759f when LMLOCK is off (with LMLOCK on its lml_select owns the site and calls lmb_after_select) */
static DWORD __fastcall lmb_select(BYTE *obj, void *edx, DWORD row) {
    DWORD a[1], r;
    (void)edx;
    a[0] = row;
    r = rz_thiscall_ret(obj, (void *)g_lmb_sel, a, 1);
    lmb_after_select(obj);
    return r;
}

/* the attrib type getter vt+0x50 after up to two jmp thunks (an incremental-link thunk sits in front in some modules):
   mov eax, [ecx+d8]; ret -> d8 (the type dword's offset), else -1. SIMGEOM's is 8b 41 08 c3 at 0x1001b405. */
static int lmb_type_off(BYTE *f, BYTE **at) {
    int k;
    for (k = 0; k < 3 && lmb_ok(f, 5) && f[0] == 0xe9; k++) f = f + 5 + *(LONG *)(f + 1);
    if (at) *at = f;
    if (!lmb_ok(f, 4) || f[0] != 0x8b || f[1] != 0x41 || f[3] != 0xc3) return -1;
    return f[2];
}

/* the retype: every landmark exemplar in the attrib cache, once */
static void lmb_retype(void) {
    BYTE *A = (BYTE *)GetModuleHandleA("SIMADV.DLL");
    void *cache, *it, *a;
    int n = 0, nn = 0, nall = 0, nget = 0, nagent = 0, guard = 0, per[LMB_NCAT + 1] = { 0 }, pcls[6] = { 0 };
    HMODULE ldr = GetModuleHandleA("sc3mods.dll");
    int (__stdcall *nt)(void) = ldr ? (int (__stdcall *)(void))GetProcAddress(ldr, "sc3mods_lmbuff_types") : NULL;
    int decl;
    if (InterlockedExchange(&g_lmb_done, 1)) return;
    decl = nt ? nt() : 0;   /* LoadRegistry has run by the first city */
    if (decl != 45) { logf("LMBUFF> off: sc3mods.dll declared %d landmark buff type(s), 45 needed (older loader or SC3MODS_DECLARE=0)", decl); return; }
    if (!A || A[0x29f5b] != 0xe8) { logf("LMBUFF> SIMADV attrib cache getter not as shipped: off"); return; }
    {   BYTE *G = (BYTE *)GetModuleHandleA("SIMGEOM.DLL");   /* sc3_geom_get_id_manager: call FUN_1001bdb4 */
        g_lmb_idm = (G && G[0x1bead] == 0xe8) ? (DWORD)G + 0x1bead : 0;
        if (!g_lmb_idm) { logf("LMBUFF> SIMGEOM id manager getter not as shipped: off"); return; } }
    __try {
        cache = ((void *(__cdecl *)(void))(A + 0x29f5b))();
        if (!lmb_ok(cache, 4)) { logf("LMBUFF> no attrib cache: off"); return; }
        it = (void *)ho_v(cache, 0x2c, 0, 0, 0, 0, 0, 0);
        if (!lmb_ok(it, 4)) { logf("LMBUFF> no attrib iterator: off"); return; }
        while ((a = (void *)ho_v(it, 0x10, 0, 0, 0, 0, 0, 0)) != NULL && guard++ < 200000) {
            BYTE *get = lmb_ok(a, 4) ? *(BYTE **)(*(BYTE **)a + 0x50) : NULL;
            DWORD t, *kp, key[3];
            BYTE *real = NULL;
            int cat, cls, off;
            nall++;
            if (g_lmb_log > 2 && nall <= 8)
                logf("LMBUFF>   attrib %p vt %p getter %p bytes %02x %02x %02x %02x type(call) %lu", a, lmb_ok(a, 4) ? *(void **)a : NULL,
                     get, get ? get[0] : 0, get ? get[1] : 0, get ? get[2] : 0, get ? get[3] : 0, ho_v(a, 0x50, 0, 0, 0, 0, 0, 0));
            off = lmb_type_off(get, &real);
            if (off < 0) { nget++; continue; }
            t = *(DWORD *)((BYTE *)a + off);
            if (t != ho_v(a, 0x50, 0, 0, 0, 0, 0, 0)) { nget++; continue; }   /* the getter must read that dword */
            if (t < 18000 || t > 18045) continue;
            kp = (DWORD *)ho_v(a, 0x14, 0, 0, 0, 0, 0, 0);
            if (!lmb_ok(kp, 12)) continue;
            key[0] = kp[0]; key[1] = kp[1]; key[2] = kp[2];
            cat = lmb_category(key);
            if (cat <= 0) { nn++; continue; }
            cls = lms_class(key);
            if (cls < 1 || cls > 5) cls = 3;
            if (!g_lmb_getter) { MEMORY_BASIC_INFORMATION mb; char mn[MAX_PATH] = "?";
                if (VirtualQuery(real, &mb, sizeof(mb))) GetModuleFileNameA((HMODULE)mb.AllocationBase, mn, sizeof(mn));
                g_lmb_getter = real;
                logf("LMBUFF> attrib type getter %p (%s +0x%lX): type dword at attrib+0x%x", real, strrchr(mn, '\\') ? strrchr(mn, '\\') + 1 : mn,
                     (DWORD)(real - (BYTE *)mb.AllocationBase), off); }
            {   /* the attrib also caches its type's agent type object, resolved when its props were loaded
                   (SIMGEOM 0x1002286f: this+0x2c = id manager vt+0x1c(type), this = the type dword - 4); every new
                   occupant copies it (occupant +0x18) and the simulation runs the occupant's manipulators from it
                   (valves). Measured: Madison's four landmarks ran as 18002/18030/18036/18043 without this. */
                void **cp = (void **)((BYTE *)a + off + 0x28);
                void *idm = g_lmb_idm ? ((void *(__cdecl *)(void))g_lmb_idm)() : NULL;
                void *old = lmb_ok(idm, 4) ? (void *)ho_v(idm, 0x1c, 1, t, 0, 0, 0, 0) : NULL;
                void *nw = lmb_ok(idm, 4) ? (void *)ho_v(idm, 0x1c, 1, 18100 + 10 * cat + cls, 0, 0, 0, 0) : NULL;
                if (!lmb_ok(cp, 4) || !old || *cp != old || !lmb_ok(nw, 4)) { nagent++;
                    if (g_lmb_log > 1) logf("LMBUFF>   0x%08lX,0x%08lX: agent type object not where expected (%p, %p, %p): type not changed", key[1], key[2], lmb_ok(cp, 4) ? *cp : NULL, old, nw);
                    continue; }
                *cp = nw;
            }
            *(DWORD *)((BYTE *)a + off) = 18100 + 10 * cat + cls;
            if (g_lmb_n < LMB_MAX) { g_lmb[g_lmb_n].grp = key[1]; g_lmb[g_lmb_n].inst = key[2];
                                     g_lmb[g_lmb_n].cat = (BYTE)cat; g_lmb[g_lmb_n].cls = (BYTE)cls; g_lmb_n++; }
            per[cat]++; pcls[cls]++; n++;
            if (g_lmb_log > 1) logf("LMBUFF>   0x%08lX,0x%08lX type %lu -> %d (%s, class %d)", key[1], key[2], t, 18100 + 10 * cat + cls, k_lmb_name[cat], cls);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMBUFF> fault 0x%08lX walking the attrib cache after %d landmark(s)", GetExceptionCode(), n); }
    /* the cache's summary vector keeps its own copy of each exemplar's type (SIMINIT 0x1000c428: 0x1c-byte entries, key
       +0, type +0xc, read by the by-type lookup 0x1000cc22): the same new type there. Found by shape: a begin / end pair
       in the cache object whose first entry starts with the occupant exemplar type 0x207EDC0E. */
    __try {
        BYTE *c = (BYTE *)((void *(__cdecl *)(void))(A + 0x29f5b))(), *b = NULL, *e = NULL;
        int o, k, nv = 0;
        for (o = 0; o <= 0x80 && !b; o += 4) {
            BYTE *b0 = *(BYTE **)(c + o), *e0 = *(BYTE **)(c + o + 4);
            if (lmb_ok(b0, 0x1c) && e0 > b0 && (DWORD)(e0 - b0) % 0x1c == 0 && (DWORD)(e0 - b0) / 0x1c < 200000 &&
                *(DWORD *)b0 == 0x207EDC0E && lmb_ok(e0 - 0x1c, 0x1c)) { b = b0; e = e0; g_lmb_voff = o; }
        }
        for (; b && b < e; b += 0x1c) {
            DWORD *en = (DWORD *)b;
            for (k = 0; k < g_lmb_n; k++)
                if (g_lmb[k].grp == en[1] && g_lmb[k].inst == en[2] && en[3] >= 18000 && en[3] <= 18045) {
                    en[3] = 18100 + 10 * g_lmb[k].cat + g_lmb[k].cls; nv++; break; }
        }
        logf("LMBUFF> cache summary vector at cache+0x%x: %d entr%s retyped", g_lmb_voff, nv, nv == 1 ? "y" : "ies");
    } __except (EXCEPTION_EXECUTE_HANDLER) { logf("LMBUFF> fault 0x%08lX in the cache summary vector", GetExceptionCode()); }
    g_lmb_on = n > 0;
    logf("LMBUFF> %d landmark(s) retyped (worship %d, government %d, culture %d, tower %d, business %d, palace %d, monument %d, "
         "square %d, venue %d; class 1..5: %d/%d/%d/%d/%d), %d with buff=none; %d exemplar(s) walked, %d with another type getter, %d left stock (agent type object)", n, per[1], per[2], per[3], per[4], per[5], per[6],
         per[7], per[8], per[9], pcls[1], pcls[2], pcls[3], pcls[4], pcls[5], nn, nall, nget, nagent);
}

/* SIMGEOM building layer cISC3CityLayer slots 0x1c / 0x24 (thiscall, 2 / 1 args) */
static BYTE __fastcall lmb_init_load(void *self, void *edx, DWORD city, DWORD seg) {
    DWORD a[2];
    (void)edx;
    lmb_retype();
    a[0] = city; a[1] = seg;
    return (BYTE)rz_thiscall_ret(self, (void *)g_lmb_init1, a, 2);
}
static BYTE __fastcall lmb_init_city(void *self, void *edx, DWORD city) {
    DWORD a[1];
    (void)edx;
    lmb_retype();
    a[0] = city;
    return (BYTE)rz_thiscall_ret(self, (void *)g_lmb_init2, a, 1);
}

/* RESTAMP: the crime and pollution layers keep the stamp map saved with the city when every saved per-type row still
   equals the live one (SIMSERV 0x10007635, SIMECO 0x10007680); a live row with no saved counterpart (ours, in a city
   saved without LMBUFF) does not count as a difference, so the landmarks' new rows would never be stamped, and a later
   bulldoze would subtract what was never added. The one instruction that clears their "restamp" flag on a match
   (SIMSERV 0x1000776e and byte [ebp-0x10],0; SIMECO 0x100077d7 and byte [ebp-0x18],0) becomes 4 nops: both layers
   always take the stock mismatch branch (clear the map, replay every occupant with the live rows). */
static int lmb_nop4(const char *mod, DWORD rva, BYTE disp) {
    BYTE *M = (BYTE *)GetModuleHandleA(mod), *c;
    DWORD old;
    if (!M) return 0;
    c = M + (rva - 0x10000000);
    if (c[0] != 0x80 || c[1] != 0x65 || c[2] != disp || c[3] != 0x00) return 0;
    if (!VirtualProtect(c, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    c[0] = c[1] = c[2] = c[3] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), c, 4);
    return 1;
}

/* the package's rows are in the overlay: sc3netmod loaded and its overlay SYS.PAK holds a row of our first type.
   SYS.PAK stores its ini members as plain text (measured on the staged release: "18111=" 4 times with the package, 0
   without). Not ledger.json: the release does not ship it (stage_lan_release.py NETMOD_PARTS), so a check on it turned
   LMBUFF off for every player (relprep1202, 2026-12-02). */
static int lmb_package(void) {
    static const char key[] = "18111=";
    const DWORD kl = sizeof(key) - 1;
    char p[MAX_PATH], *s;
    BYTE *buf;
    HANDLE f;
    DWORD sz, got = 0, i;
    int ok = 0;
    if (!GetModuleHandleA("sc3netmod.dll")) return 0;
    if (!GetModuleFileNameA(NULL, p, sizeof(p)) || !(s = strrchr(p, '\\'))) return 0;
    *s = 0;
    if (!(s = strrchr(p, '\\'))) return 0;   /* <root>\Apps -> <root> */
    lstrcpyA(s, "\\mods\\netmod\\overlay\\Apps\\Sys\\SYS.PAK");
    f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(f, NULL);
    if (sz != INVALID_FILE_SIZE && sz > kl && sz < 64u << 20 && (buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz)) != NULL) {
        if (ReadFile(f, buf, sz, &got, NULL) && got > kl)
            for (i = 1; i + kl <= got && !ok; i++)   /* a row is a string with a 4-byte length before it: high byte 0 */
                if (buf[i - 1] == 0 && !memcmp(buf + i, key, kl)) ok = 1;
        HeapFree(GetProcessHeap(), 0, buf);
    }
    CloseHandle(f);
    return ok;
}

static void lmb_install(void) {
    BYTE *G = NULL, *S = NULL;
    DWORD *v, old, t0 = GetTickCount();
    int restamp = 0;   /* how many of the two restamp patches are in: both, or the block does not count as armed */
    if (!g_lmbuff) { logf("LMBUFF> off (sc3resize.ini [buildings] lmbuff=0 or SC3RESIZE_LMBUFF=0): landmarks keep their stock types"); return; }
    if (!GetModuleHandleA("sc3mods.dll") || !GetProcAddress(GetModuleHandleA("sc3mods.dll"), "sc3mods_lmbuff_types")) {
        logf("LMBUFF> off: this sc3mods.dll does not declare landmark buff types (older loader)"); return; }
    while ((!(G = (BYTE *)GetModuleHandleA("SIMGEOM.DLL")) || !(S = (BYTE *)GetModuleHandleA("SIMUI.DLL")) ||
            !GetModuleHandleA("SIMADV.DLL") || !GetModuleHandleA("SIMSERV.DLL") || !GetModuleHandleA("SIMECO.DLL")) && arm_more(t0)) { }   /* ARMWAIT */
    arm_note("LMBUFF", t0, G && S);
    if (!G || !S) { logf("LMBUFF> SIMGEOM / SIMUI not loaded: off"); return; }
    if (!lmb_package()) { logf("LMBUFF> off: the netpack package landmark_buffs is not installed (no landmark rows in mods\\netmod\\overlay\\Apps\\Sys\\SYS.PAK) or sc3netmod is off"); return; }
    v = (DWORD *)(G + 0x29278);
    if (v[7] != (DWORD)G + 0x2cc2 || v[9] != (DWORD)G + 0x23e8 || *(DWORD *)(G + 0x1b405) != 0xc308418b) {
        logf("LMBUFF> SIMGEOM differs from shipped: off"); return; }
    if (!VirtualProtect(v + 7, 12, PAGE_READWRITE, &old)) { logf("LMBUFF> SIMGEOM vtable not writable: off"); return; }
    g_lmb_init1 = v[7]; g_lmb_init2 = v[9];
    InterlockedExchange((LONG volatile *)(v + 7), (LONG)(DWORD)lmb_init_load);
    InterlockedExchange((LONG volatile *)(v + 9), (LONG)(DWORD)lmb_init_city);
    {   int cr = lmb_nop4("SIMSERV.DLL", 0x1000776e, 0xf0), po = lmb_nop4("SIMECO.DLL", 0x100077d7, 0xe8);
        restamp = (cr ? 1 : 0) + (po ? 1 : 0);
        logf("LMBUFF> restamp on load: crime %s, pollution %s", cr ? "on (SIMSERV 0x1000776e)" : "NOT patched (differs from shipped)",
             po ? "on (SIMECO 0x100077d7)" : "NOT patched (differs from shipped)"); }
    g_lmb_sel = (DWORD)S + 0x69029;
    if (!g_lmlock) {   /* with LMLOCK on its lml_select owns SIMUI 0x6759f and calls lmb_after_select */
        BYTE *c = S + 0x6759f;
        if (c[0] == 0xe8 && (DWORD)(c + 5 + *(LONG *)(c + 1)) == g_lmb_sel && VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old)) {
            InterlockedExchange((LONG volatile *)(c + 1), (LONG)((DWORD)lmb_select - (DWORD)(c + 5)));
            FlushInstructionCache(GetCurrentProcess(), c, 5);
        } else logf("LMBUFF> SIMUI 0x1006759f is not the stock call: no Effect line on selection");
    }
    g_lms_after_select = lmb_after_all;   /* LMSEL's direct selection call (lms_select_first) */
    g_lmb_ready = 1;
    if (restamp == 2) arm_on(ARM_LMBUFF);   /* the retype below may still wait for the first city: the hooks do it then */
    {   /* early: as soon as the loader declared the types and the attrib cache stops growing, before any city exists
           (the sim agent of an occupant takes its type when it is made; the Init wrappers stay as the fallback) */
        BYTE *A = (BYTE *)GetModuleHandleA("SIMADV.DLL");
        HMODULE ldr = GetModuleHandleA("sc3mods.dll");
        int (__stdcall *nt)(void) = ldr ? (int (__stdcall *)(void))GetProcAddress(ldr, "sc3mods_lmbuff_types") : NULL;
        int prev = -1, same = 0, k;
        for (k = 0; k < 600 && !g_lmb_done; k++) {
            int cnt = 0;
            __try {
                /* the getter calls the app interface SIMADV keeps (FUN_10029e7e, vtable 0x004cf59c) at vt+0x44 =
                   cSC3App::GetAppOccupantAttribCache (SC3U 0x0040632e), which reads [this+0xac]+0x18. That interface is
                   app + 0x30 (app = [0x4fa86c], measured with Frida: app 0x00ead148, interface 0x00ead178). While the title
                   screen / menu is up [this+0xac] is NULL and the call faulted every 100 ms (443 caught faults at
                   SC3U.exe+0x6334 in 45 s, stylesets 2026-12-06): read it first and skip the call while it is NULL. */
                BYTE *app = lmb_ok((void *)0x4fa86c, 4) ? *(BYTE **)0x4fa86c : NULL;
                int ready = app && lmb_ok(app + 0x30 + 0xac, 4) && *(void **)(app + 0x30 + 0xac) != NULL;
                void *cache = (ready && A && A[0x29f5b] == 0xe8 && nt && nt() == 45) ? ((void *(__cdecl *)(void))(A + 0x29f5b))() : NULL;
                if (lmb_ok(cache, 0x30)) {
                    BYTE *b = *(BYTE **)((BYTE *)cache + 0x28), *e = *(BYTE **)((BYTE *)cache + 0x2c);
                    if (lmb_ok(b, 4) && e > b) cnt = (int)((e - b) / 0x1c);
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) { cnt = 0; }
            if (cnt > 1000 && cnt == prev) same++; else same = 0;
            prev = cnt;
            if (same >= 3) { logf("LMBUFF> attrib cache settled at %d exemplars: retype now, before the first city", cnt); lmb_retype(); break; }
            Sleep(100);
        }
    }
    logf("LMBUFF> on: package landmark_buffs installed, retype at the first city (when the loader declared the 45 types) (SIMGEOM vtable 0x10029278 slots 0x1c / 0x24)%s",
         g_lmlock ? ", Effect line through LMLOCK's selection hook" : ", Effect line at SIMUI 0x1006759f");
}

static DWORD WINAPI lmb_thread(LPVOID x) { (void)x; lmb_install(); arm_done(ARM_LMBUFF); return 0; }
