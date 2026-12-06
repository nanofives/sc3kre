/* sc3netmod_stylesets.c - STYLESETS (round 2026-12-06, owner: "on game start there should be a checkbox for the styles
 * i want to add in the game" and "be able to add new styles in the game other than the 3 defaults").
 * Included by sc3netmod_stylepick.c (before its filter). SC3NETMOD_STYLESETS=0: no added style is loaded, the three
 * stock styles still take any combination of boxes.
 *
 * A style is one bit of the city's tick mask:
 *   bit 0 North American, bit 1 European, bit 2 Asian (the game's own sets: base ids and the style_mix copies
 *   +400000 / +1500000 / +2600000, as sc3netmod_stylepick.c sorts them), bit 3 + i = added style i.
 * An added style is DATA: one UTF-8 ini per style in <game>\mods\styles\<name>.ini (files starting with '_' are not
 * styles; _defaults.ini holds the "ticked for new cities" choice of the Styles window):
 *
 *   [Style]
 *   Name=Brick Lane              shown when no Name.<lang> matches the mods' language
 *   Name.es=Calle de ladrillo    es en de fr it nl sv
 *   Icon=bricklane.bmp           optional, next to the ini (Styles window)
 *   Default=1                    ticked for new cities (until the Styles window changes it)
 *   Id=0x5C3D7001                optional; else FNV-1a 32 of the lower-case file name (saved in cities: keep it stable)
 *   Author=...  Description=...  free text, shown in the Styles window; Description.<lang>= as Name.<lang>
 *   [Residential] / [Commercial] / [Industrial] / [Other]   every value is an id list: 38000-38011, 36001
 *   [Civic] / [Rewards]                                      looks the style lists (counted; see verify/stylesets)
 *
 * Ids are occupant instances {0x207EDC0E, 0x57E, id} of buildings installed by any tool (bldimport 38000.., bat_growables
 * 37000.., netpack growables, or stock ids). The style does not install art: it groups what is installed.
 * Growth rule (sp_filter): a building listed in an added style grows only while one of its styles is ticked. A stock
 * look (a base id below SS_STOCK_TOP or a style_mix copy) listed in an added style grows when its stock style OR the
 * added style is ticked. Buildings in no added style keep the stock-style rule (stock looks) or always grow (added
 * buildings, today's behaviour). In a family where a ticked added style has a member and no stock box is ticked, the
 * stock looks are left out; with no ticked member there, the stock looks grow as the North American look (fallback).
 * A family is never emptied (the stylepick rule). */

#define SS_NSTOCK    3
#define SS_MAXADD    29                 /* 32-bit tick mask minus the three stock bits */
#define SS_MAXIDS    8192               /* ids over all added styles */
#define SS_STOCK_TOP 12000              /* stock building ids: max 11018 over the 31 BUILDFAM.IXF families (measured 2026-12-06) */
#define SS_BAT_LO    36100              /* BAT Slots (netpack bat_slots, ids 36100..36121): each draws a stock building until */
#define SS_BAT_HI    36121              /* the player puts a .bld on it (its README), so they count as stock looks */
#define SS_STOCKISH(id) ((id) < SS_STOCK_TOP || ((id) >= SS_BAT_LO && (id) <= SS_BAT_HI))
#define SS_NLANG     7
#define SS_MAGIC2    0x32455353u        /* "SSE2": the v2 block of the stylepick save record */
#define SS_KEY_NA    0x53534E41u        /* fixed keys of the stock styles (MP record, Styles window) */
#define SS_KEY_EU    0x53534555u
#define SS_KEY_AS    0x53534153u

static const char *k_ss_lang[SS_NLANG] = { "en", "es", "de", "fr", "it", "nl", "sv" };
typedef struct {
    DWORD key, idhash;
    int   def, has_def, editor;         /* editor: Source=editor (made in the Styles window: may be renamed / deleted there) */
    int   n[6];                         /* 0 residential, 1 commercial, 2 industrial, 3 other, 4 civic, 5 rewards (listed) */
    int   nfam;                         /* listed growables found in a BUILDFAM family */
    int   nmissing;                     /* listed growables found in no family (not installed) */
    char  file[64], name[64], lname[SS_NLANG][64], icon[MAX_PATH], author[64], desc[160], ldesc[SS_NLANG][160];
} SS_STYLE;
typedef struct { DWORD id, mask; } SS_ID;

static int      g_ss_on = 1;            /* SC3NETMOD_STYLESETS */
static SS_STYLE g_ss[SS_MAXADD];
static int      g_ss_n;
static SS_ID    g_ss_ids[SS_MAXIDS];    /* growable id -> mask of added-style bits (bit 3 + i), sorted by id */
static int      g_ss_nids;
static SS_ID    g_ss_civ[SS_MAXIDS / 4];/* civic / reward look id -> styles */
static int      g_ss_nciv;
static int      g_ss_stockn[SS_NSTOCK][4]; /* per stock style: residential, commercial, industrial, other (BUILDFAM scan) */
#define SS_MAXCAT 4096
typedef struct { DWORD id, lu; } SS_CAT;
static SS_CAT   g_ss_cat[SS_MAXCAT];    /* every distinct growable id of BUILDFAM.IXF with its first family's LandUse (editor) */
static int      g_ss_ncat;
static volatile LONG g_ss_mask = 7;     /* the city's tick mask */
static volatile LONG g_ss_pend_on;      /* the dialog's mask on OK is waiting (sc3resize) */
static volatile LONG g_ss_pend_mask;
static DWORD    g_ss_unknown[32];       /* keys a loaded city ticks that no installed style has: written back on save */
static int      g_ss_nunknown;
static char     g_ss_dir[MAX_PATH];

/* ---- small helpers ---- */
static DWORD ss_fnv(const char *s) {
    DWORD h = 0x811C9DC5u;
    for (; *s; s++) { BYTE c = (BYTE)*s; if (c >= 'A' && c <= 'Z') c += 32; h = (h ^ c) * 0x01000193u; }
    return h;
}
static void ss_utf8_to_1252(const char *in, char *out, int cap) {   /* the game's fonts draw cp1252 */
    WCHAR w[256];
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, in, -1, w, 256);
    if (n <= 0) { lstrcpynA(out, in, cap); return; }                 /* not UTF-8: take the bytes as they are */
    if (!WideCharToMultiByte(1252, 0, w, -1, out, cap, "?", NULL)) lstrcpynA(out, in, cap);
    out[cap - 1] = 0;
}
static char *ss_trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t') s++;
    e = s + lstrlenA(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}
static int ss_cmp(const void *a, const void *b) {
    DWORD x = ((const SS_ID *)a)->id, y = ((const SS_ID *)b)->id;
    return x < y ? -1 : x > y;
}
static DWORD ss_lookup(const SS_ID *t, int n, DWORD id) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (t[m].id == id) return t[m].mask;
        if (t[m].id < id) lo = m + 1; else hi = m - 1;
    }
    return 0;
}
static DWORD ss_member(DWORD id) { return g_ss_nids ? ss_lookup(g_ss_ids, g_ss_nids, id) : 0; }

/* one id list "38000-38011, 36001 0x9C40" -> table rows with bit `bit`; returns the number of ids added */
static int ss_ids(char *v, SS_ID *t, int *n, int cap, DWORD bit, DWORD *hash) {
    int added = 0;
    char *p = v;
    while (*p) {
        DWORD a, b, x;
        char *end;
        while (*p && !(*p >= '0' && *p <= '9')) p++;
        if (!*p) break;
        a = strtoul(p, &end, 0); p = end;
        b = a;
        while (*p == ' ') p++;
        if (*p == '-') { p++; while (*p == ' ') p++; b = strtoul(p, &end, 0); p = end; }
        if (b < a || b - a > 4096) continue;
        for (x = a; x <= b && *n < cap; x++) {
            t[(*n)++].id = x; t[*n - 1].mask = bit; added++;
            *hash = (*hash ^ x) * 0x01000193u;
        }
        if (x <= b) break;
    }
    return added;
}

/* ---- the BUILDFAM scan: which listed ids are installed, and the stock styles' counts per zone ---- */
static int ss_zone(DWORD lu) {          /* re/analysis/BUILDING_PICK.md: R 3100..4700, C 5100..6700, I 8100..9300 */
    if (lu >= 3100 && lu <= 4700) return 0;
    if (lu >= 5100 && lu <= 6700) return 1;
    if (lu >= 8100 && lu <= 9300) return 2;
    return 3;
}
static BYTE *ss_read_file(const char *path, DWORD *len) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    BYTE *b = NULL;
    DWORD sz, got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    sz = GetFileSize(h, NULL);
    if (sz != INVALID_FILE_SIZE && sz < (64u << 20) && (b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz + 1)) != NULL) {
        if (!ReadFile(h, b, sz, &got, NULL) || got != sz) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
        else b[sz] = 0;
    }
    CloseHandle(h);
    if (b && len) *len = sz;
    return b;
}
static void ss_scan_buildfam(void) {
    char path[MAX_PATH];
    BYTE *d;
    DWORD len = 0, i;
    static BYTE seen[SS_MAXIDS];
    int fams = 0, k;
    _snprintf(path, sizeof(path), "%smods\\netmod\\overlay\\Apps\\Res\\BUILDFAM.IXF", g_root);
    if (!(d = ss_read_file(path, &len))) {
        _snprintf(path, sizeof(path), "%sApps\\Res\\BUILDFAM.IXF", g_root);
        d = ss_read_file(path, &len);
    }
    if (!d) { logf("stylesets: BUILDFAM.IXF not readable: no counts"); return; }
    memset(seen, 0, sizeof(seen));
    if (len >= 4 && *(DWORD *)d == 0x80C381D7u) {
        for (i = 4; i + 20 <= len; i += 20) {   /* index slot = group, instance, type, offset, size */
            DWORD *s = (DWORD *)(d + i), lu = 0, z, o = s[3], n = s[4];
            char *t, *e, save;
            if (!s[0] && !s[1] && !s[2]) break;
            if (s[2] != 0x81F53D09u || s[0] != 0x01F58D3Du || o >= len || n > len - o) continue;
            fams++;
            t = (char *)d + o; e = t + n; save = *e; *e = 0;
            {   char *l = strstr(t, "LandUse:"); if (l) lu = strtoul(l + 8, NULL, 10); }
            z = (DWORD)ss_zone(lu);
            for (t = strstr(t, "Key:"); t; t = strstr(t + 4, "Key:")) {
                DWORD a, b, id, w, m;
                char *p = t + 4;
                int idx = -1, lo = 0, hi = g_ss_nids - 1;
                a = strtoul(p, &p, 10); if (*p == ',') p++;
                b = strtoul(p, &p, 10); if (*p == ',') p++;
                id = strtoul(p, &p, 10); if (*p == ',') p++;
                w = strtoul(p, &p, 10);
                if (a != 1406 || b != 545184782 || !w) continue;
                {   int c, dup = 0;   /* the editor's catalog: distinct ids, first family wins */
                    for (c = g_ss_ncat - 1; c >= 0 && c >= g_ss_ncat - 4096 && !dup; c--) dup = g_ss_cat[c].id == id;
                    if (!dup && g_ss_ncat < SS_MAXCAT) { g_ss_cat[g_ss_ncat].id = id; g_ss_cat[g_ss_ncat].lu = lu; g_ss_ncat++; }
                }
                while (lo <= hi) { int mm = (lo + hi) / 2; if (g_ss_ids[mm].id == id) { idx = mm; break; } if (g_ss_ids[mm].id < id) lo = mm + 1; else hi = mm - 1; }
                if (idx >= 0 && !seen[idx]) {
                    seen[idx] = 1;
                    m = g_ss_ids[idx].mask >> SS_NSTOCK;
                    for (k = 0; k < g_ss_n; k++) if (m & (1u << k)) g_ss[k].nfam++;
                }
                if (id >= 400000 && id < 400000 + 65536) g_ss_stockn[1][z]++;
                else if (id >= 1500000 && id < 1500000 + 65536) g_ss_stockn[2][z]++;
                else if (id < SS_STOCK_TOP) g_ss_stockn[0][z]++;
            }
            *e = save;
        }
    }
    HeapFree(GetProcessHeap(), 0, d);
    for (k = 0; k < g_ss_n; k++) {
        int listed = g_ss[k].n[0] + g_ss[k].n[1] + g_ss[k].n[2] + g_ss[k].n[3];
        g_ss[k].nmissing = listed - g_ss[k].nfam;
    }
    logf("stylesets: BUILDFAM %s: %d families; family lines North American %d/%d/%d/%d, European %d/%d/%d/%d, Asian %d/%d/%d/%d (R/C/I/other)",
         path, fams, g_ss_stockn[0][0], g_ss_stockn[0][1], g_ss_stockn[0][2], g_ss_stockn[0][3],
         g_ss_stockn[1][0], g_ss_stockn[1][1], g_ss_stockn[1][2], g_ss_stockn[1][3],
         g_ss_stockn[2][0], g_ss_stockn[2][1], g_ss_stockn[2][2], g_ss_stockn[2][3]);
}

/* ---- loading the style files ---- */
static void ss_defaults_path(char *out, int cap) { _snprintf(out, cap, "%s_defaults.ini", g_ss_dir); }
static int ss_load_one(const char *file, SS_STYLE *st, int bit) {
    char path[MAX_PATH], *b, *line, *next, sec[32] = "";
    DWORD len = 0, h = 0x811C9DC5u, key = 0;
    BYTE *raw;
    int i;
    _snprintf(path, sizeof(path), "%s%s", g_ss_dir, file);
    if (!(raw = ss_read_file(path, &len))) return 0;
    b = (char *)raw;
    if (len >= 3 && (BYTE)b[0] == 0xEF && (BYTE)b[1] == 0xBB && (BYTE)b[2] == 0xBF) b += 3;   /* UTF-8 BOM */
    memset(st, 0, sizeof(*st));
    lstrcpynA(st->file, file, sizeof(st->file));
    for (line = b; line && *line; line = next) {
        char *eq, *k, *v;
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        line = ss_trim(line);
        if (!*line || *line == ';' || *line == '#') continue;
        if (*line == '[') { char *e = strchr(line, ']'); if (e) *e = 0; lstrcpynA(sec, line + 1, sizeof(sec)); continue; }
        if (!(eq = strchr(line, '='))) continue;
        *eq = 0; k = ss_trim(line); v = ss_trim(eq + 1);
        if (!lstrcmpiA(sec, "Style")) {
            if (!lstrcmpiA(k, "Name")) ss_utf8_to_1252(v, st->name, sizeof(st->name));
            else if (!_strnicmp(k, "Name.", 5)) {
                for (i = 0; i < SS_NLANG; i++) if (!lstrcmpiA(k + 5, k_ss_lang[i])) ss_utf8_to_1252(v, st->lname[i], sizeof(st->lname[i]));
            }
            else if (!lstrcmpiA(k, "Icon") && *v) _snprintf(st->icon, sizeof(st->icon), "%s%s", g_ss_dir, v);
            else if (!lstrcmpiA(k, "Default")) { st->def = atoi(v) != 0; st->has_def = 1; }
            else if (!lstrcmpiA(k, "Id")) key = strtoul(v, NULL, 0);
            else if (!lstrcmpiA(k, "Author")) ss_utf8_to_1252(v, st->author, sizeof(st->author));
            else if (!lstrcmpiA(k, "Description")) ss_utf8_to_1252(v, st->desc, sizeof(st->desc));
            else if (!_strnicmp(k, "Description.", 12)) {   /* the description in the mods' language, as Name.<lang> */
                for (i = 0; i < SS_NLANG; i++) if (!lstrcmpiA(k + 12, k_ss_lang[i])) ss_utf8_to_1252(v, st->ldesc[i], sizeof(st->ldesc[i]));
            }
            else if (!lstrcmpiA(k, "Source")) st->editor = !lstrcmpiA(v, "editor");
            continue;
        }
        {   static const char *gs[4] = { "Residential", "Commercial", "Industrial", "Other" };
            for (i = 0; i < 4; i++)
                if (!lstrcmpiA(sec, gs[i])) st->n[i] += ss_ids(v, g_ss_ids, &g_ss_nids, SS_MAXIDS, 1u << bit, &h);
            if (!lstrcmpiA(sec, "Civic")) st->n[4] += ss_ids(v, g_ss_civ, &g_ss_nciv, SS_MAXIDS / 4, 1u << bit, &h);
            if (!lstrcmpiA(sec, "Rewards")) st->n[5] += ss_ids(v, g_ss_civ, &g_ss_nciv, SS_MAXIDS / 4, 1u << bit, &h);
        }
    }
    HeapFree(GetProcessHeap(), 0, raw);
    if (!st->name[0]) {   /* the file name without .ini */
        lstrcpynA(st->name, file, sizeof(st->name));
        { char *dot = strrchr(st->name, '.'); if (dot) *dot = 0; }
    }
    st->key = key ? key : ss_fnv(file);
    st->idhash = h;
    if (st->key == SS_KEY_NA || st->key == SS_KEY_EU || st->key == SS_KEY_AS) st->key ^= 0x80000000u;
    return 1;
}
static void ss_merge(SS_ID *t, int *n) {   /* sort, OR the masks of repeated ids */
    int i, j = 0;
    if (*n <= 1) return;
    qsort(t, *n, sizeof(SS_ID), ss_cmp);
    for (i = 1; i < *n; i++) {
        if (t[i].id == t[j].id) t[j].mask |= t[i].mask;
        else t[++j] = t[i];
    }
    *n = j + 1;
}
static void ss_load(void) {
    WIN32_FIND_DATAA fd;
    HANDLE f;
    char pat[MAX_PATH], files[64][64], dp[MAX_PATH];
    int nf = 0, i, j;
    _snprintf(g_ss_dir, sizeof(g_ss_dir), "%smods\\styles\\", g_root);
    if (!g_ss_on) { logf("stylesets: OFF (SC3NETMOD_STYLESETS=0): the three stock styles only"); ss_scan_buildfam(); return; }
    _snprintf(pat, sizeof(pat), "%s*.ini", g_ss_dir);
    if ((f = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '_' || nf >= 64) continue;
            lstrcpynA(files[nf++], fd.cFileName, 64);
        } while (FindNextFileA(f, &fd));
        FindClose(f);
    }
    for (i = 1; i < nf; i++)            /* name order: the same bit order on every PC with the same files */
        for (j = i; j > 0 && lstrcmpiA(files[j - 1], files[j]) > 0; j--) { char t[64]; lstrcpyA(t, files[j]); lstrcpyA(files[j], files[j - 1]); lstrcpyA(files[j - 1], t); }
    ss_defaults_path(dp, sizeof(dp));
    for (i = 0; i < nf; i++) {
        SS_STYLE *st = &g_ss[g_ss_n];
        int dup = 0;
        if (g_ss_n >= SS_MAXADD) { logf("### stylesets: more than %d styles, %s and later not loaded", SS_MAXADD, files[i]); break; }
        if (!ss_load_one(files[i], st, SS_NSTOCK + g_ss_n)) { logf("### stylesets: %s not readable", files[i]); continue; }
        for (j = 0; j < g_ss_n && !dup; j++) if (g_ss[j].key == st->key) dup = j + 1;
        if (dup) {                      /* drop its rows: the bit goes to the next file */
            DWORD bit = 1u << (SS_NSTOCK + g_ss_n);
            int a, w;
            for (a = 0, w = 0; a < g_ss_nids; a++) if (g_ss_ids[a].mask != bit) g_ss_ids[w++] = g_ss_ids[a];
            g_ss_nids = w;
            for (a = 0, w = 0; a < g_ss_nciv; a++) if (g_ss_civ[a].mask != bit) g_ss_civ[w++] = g_ss_civ[a];
            g_ss_nciv = w;
            logf("### stylesets: %s has the Id of %s: not loaded", files[i], g_ss[dup - 1].file);
            continue;
        }
        {   char v[8], kk[16];
            _snprintf(kk, sizeof(kk), "%08lX", st->key);
            if (GetPrivateProfileStringA("Defaults", kk, "", v, sizeof(v), dp) && v[0]) st->def = v[0] == '1';
            else if (!st->has_def) st->def = 1;
        }
        g_ss_n++;
    }
    ss_merge(g_ss_ids, &g_ss_nids);
    ss_merge(g_ss_civ, &g_ss_nciv);
    ss_scan_buildfam();
    for (i = 0; i < g_ss_n; i++)
        logf("stylesets: style %d %s \"%s\" key %08lX: R %d C %d I %d other %d civic %d rewards %d; %d in families, %d not installed%s",
             SS_NSTOCK + i, g_ss[i].file, g_ss[i].name, g_ss[i].key, g_ss[i].n[0], g_ss[i].n[1], g_ss[i].n[2], g_ss[i].n[3],
             g_ss[i].n[4], g_ss[i].n[5], g_ss[i].nfam, g_ss[i].nmissing, g_ss[i].def ? ", default on" : "");
    logf("stylesets: %d added style(s) from %s, %d growable id(s), %d civic/reward id(s)", g_ss_n, g_ss_dir, g_ss_nids, g_ss_nciv);
}

/* ---- masks and keys ---- */
static DWORD ss_all_bits(void) { return (DWORD)((g_ss_n >= SS_MAXADD) ? 0xFFFFFFFFu : ((1u << (SS_NSTOCK + g_ss_n)) - 1)); }
static DWORD ss_stock_bit(DWORD set) { return set == SP_EURO ? 2u : set == SP_ASIA ? 4u : 1u; }
static DWORD ss_mode_mask(LONG mode, DWORD p) {   /* the stylepick / stylepairs modes as boxes */
    switch (mode) {
    case 0: return ss_stock_bit(p);
    case 2: return 3; case 3: return 5; case 4: return 6;
    default: return 7;
    }
}
static LONG ss_mask_mode(DWORD m, DWORD *p) {     /* the closest old mode (what an older build reads); 5 = boxes only */
    if (m & ~7u) return 5;
    switch (m & 7) {
    case 7: return 1; case 3: return 2; case 5: return 3; case 6: return 4;
    case 1: *p = 0; return 0;
    case 2: *p = SP_EURO; return 0;
    case 4: *p = SP_ASIA; return 0;
    }
    return 1;
}
static DWORD ss_default_mask(void) {
    char dp[MAX_PATH];
    DWORD m = 0;
    int i;
    ss_defaults_path(dp, sizeof(dp));
    if (GetPrivateProfileIntA("Defaults", "NA", 1, dp)) m |= 1;
    if (GetPrivateProfileIntA("Defaults", "EU", 1, dp)) m |= 2;
    if (GetPrivateProfileIntA("Defaults", "AS", 1, dp)) m |= 4;
    for (i = 0; i < g_ss_n; i++) if (g_ss[i].def) m |= 1u << (SS_NSTOCK + i);
    return m ? m : 7;
}
static int ss_index_of(DWORD key) {
    int i;
    if (key == SS_KEY_NA) return 0;
    if (key == SS_KEY_EU) return 1;
    if (key == SS_KEY_AS) return 2;
    for (i = 0; i < g_ss_n; i++) if (g_ss[i].key == key) return SS_NSTOCK + i;
    return -1;
}
static DWORD ss_key_of(int i) {
    static const DWORD stock[3] = { SS_KEY_NA, SS_KEY_EU, SS_KEY_AS };
    return i < SS_NSTOCK ? stock[i] : g_ss[i - SS_NSTOCK].key;
}
static void ss_mask_text(DWORD m, char *out, int cap) {
    int i, n = 0;
    out[0] = 0;
    for (i = 0; i < SS_NSTOCK + g_ss_n && n < cap - 40; i++)
        if (m & (1u << i)) n += _snprintf(out + n, cap - n, "%s%s", n ? "+" : "", i == 0 ? "NA" : i == 1 ? "EU" : i == 2 ? "Asia" : g_ss[i - SS_NSTOCK].name);
    if (!n) lstrcpynA(out, "(none)", cap);
}

/* ---- exports (sc3resize dialog row and Styles window, sc3mp) ---- */
typedef struct {
    DWORD key;
    int   stock;                        /* 1 = one of the game's three sets */
    int   def;                          /* ticked for new cities */
    int   ticked;                       /* ticked in the city now */
    int   n[6];                         /* R, C, I, other, civic, rewards; stock styles: family lines per zone */
    int   nmissing;                     /* listed growables found in no family */
    char  name[64];                     /* in the mods' language (cp1252); empty for a stock style (the caller names it) */
    char  file[64], icon[MAX_PATH], author[64], desc[160];
} SS_INFO;
__declspec(dllexport) int sc3netmod_styles_count(void) { return SS_NSTOCK + g_ss_n; }
__declspec(dllexport) int sc3netmod_styles_info(int i, SS_INFO *o, int cb, const char *lang) {
    if (!o || cb < (int)sizeof(SS_INFO) || i < 0 || i >= SS_NSTOCK + g_ss_n) return 0;
    memset(o, 0, sizeof(*o));
    o->key = ss_key_of(i);
    o->ticked = (g_ss_mask >> i) & 1;
    if (i < SS_NSTOCK) {
        char dp[MAX_PATH];
        static const char *k[3] = { "NA", "EU", "AS" };
        ss_defaults_path(dp, sizeof(dp));
        o->stock = 1;
        o->def = GetPrivateProfileIntA("Defaults", k[i], 1, dp) != 0;
        memcpy(o->n, g_ss_stockn[i], sizeof(g_ss_stockn[i]));
    } else {
        SS_STYLE *s = &g_ss[i - SS_NSTOCK];
        int j;
        o->def = s->def;
        memcpy(o->n, s->n, sizeof(s->n));
        o->nmissing = s->nmissing;
        lstrcpynA(o->name, s->name, sizeof(o->name));
        for (j = 0; lang && j < SS_NLANG; j++) if (!lstrcmpiA(lang, k_ss_lang[j]) && s->lname[j][0]) lstrcpynA(o->name, s->lname[j], sizeof(o->name));
        lstrcpynA(o->file, s->file, sizeof(o->file));
        lstrcpynA(o->icon, s->icon, sizeof(o->icon));
        lstrcpynA(o->author, s->author, sizeof(o->author));
        lstrcpynA(o->desc, s->desc, sizeof(o->desc));
        for (j = 0; lang && j < SS_NLANG; j++) if (!lstrcmpiA(lang, k_ss_lang[j]) && s->ldesc[j][0]) lstrcpynA(o->desc, s->ldesc[j], sizeof(o->desc));
    }
    return 1;
}
__declspec(dllexport) DWORD sc3netmod_styles_mask(void) { return (DWORD)g_ss_mask; }
__declspec(dllexport) DWORD sc3netmod_styles_default_mask(void) { return ss_default_mask(); }
__declspec(dllexport) int sc3netmod_styles_set_default(int i, int on) {
    char dp[MAX_PATH], kk[16];
    if (i < 0 || i >= SS_NSTOCK + g_ss_n) return 0;
    CreateDirectoryA(g_ss_dir, NULL);
    ss_defaults_path(dp, sizeof(dp));
    if (i < SS_NSTOCK) { static const char *k[3] = { "NA", "EU", "AS" }; lstrcpyA(kk, k[i]); }
    else { _snprintf(kk, sizeof(kk), "%08lX", g_ss[i - SS_NSTOCK].key); g_ss[i - SS_NSTOCK].def = on != 0; }
    if (!WritePrivateProfileStringA("Defaults", kk, on ? "1" : "0", dp)) return 0;
    logf("stylesets: default for new cities: style %d (%s) %s", i, kk, on ? "on" : "off");
    return 1;
}
/* the dialog's boxes on OK (sc3resize SPMIX), before the dialog's command calls SetCityScheme */
__declspec(dllexport) void sc3netmod_styles_pending_mask(DWORD m) {
    m &= ss_all_bits();
    g_ss_pend_mask = (LONG)m;
    InterlockedExchange(&g_ss_pend_on, 1);
}
/* sc3mp: City Properties is recorded at the scheme call; the record carries the boxes as keys */
__declspec(dllexport) int sc3netmod_styles_take_pending_keys(DWORD *keys, int cap) {
    DWORD m;
    int i, n = 0;
    if (!InterlockedExchange(&g_ss_pend_on, 0)) return -1;
    m = (DWORD)g_ss_pend_mask;
    for (i = 0; i < SS_NSTOCK + g_ss_n; i++) if ((m & (1u << i)) && n < cap) keys[n++] = ss_key_of(i);
    return n;
}
/* keys -> mask on this PC; *missing = keys no installed style has (a session where they differ grows differently) */
__declspec(dllexport) DWORD sc3netmod_styles_keys_mask(const DWORD *keys, int n, int *missing) {
    DWORD m = 0;
    int i, miss = 0;
    for (i = 0; i < n; i++) { int x = ss_index_of(keys[i]); if (x >= 0) m |= 1u << x; else miss++; }
    if (missing) *missing = miss;
    return m;
}
/* per-style signature for the session's mod comparison: key + hash of its id lists. Returns the count. */
__declspec(dllexport) int sc3netmod_styles_signature(DWORD *keys, DWORD *hashes, int cap) {
    int i, n = 0;
    for (i = 0; i < g_ss_n && n < cap; i++, n++) { keys[n] = g_ss[i].key; if (hashes) hashes[n] = g_ss[i].idhash; }
    return n;
}

/* ---- the Styles window editor (sc3resize_stylesets.c) ---- */
/* 0 = one of the game's sets, 1 = a package style (read-only in the editor), 2 = made in the editor */
__declspec(dllexport) int sc3netmod_styles_source(int i) {
    if (i < SS_NSTOCK) return 0;
    if (i >= SS_NSTOCK + g_ss_n) return -1;
    return g_ss[i - SS_NSTOCK].editor ? 2 : 1;
}
__declspec(dllexport) int sc3netmod_styles_dir(char *out, int cap) { lstrcpynA(out, g_ss_dir, cap); return lstrlenA(out); }
/* the growables the editor can list: id + lot class (LandUse of its first BUILDFAM family) */
__declspec(dllexport) int sc3netmod_styles_buildings(DWORD *ids, DWORD *lu, int cap) {
    int i;
    for (i = 0; i < g_ss_ncat && i < cap; i++) { if (ids) ids[i] = g_ss_cat[i].id; if (lu) lu[i] = g_ss_cat[i].lu; }
    return g_ss_ncat;
}
/* added styles an id is listed in (bit 3 + i) */
__declspec(dllexport) DWORD sc3netmod_styles_member(DWORD id) { return ss_member(id); }
