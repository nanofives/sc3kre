/* sc3netmod_langtwin.c - included by sc3netmod.c in the OVERLAY block (task lmlang 2026-12-01).
 *
 * LANGTWIN: a netpack text file in a language folder whose text is not the language netpack wrote it in.
 * The folder Res\Text\ENGLISH holds English on a US game and Spanish on the owner's Spanish install (no install has a
 * Spanish folder; the game reads ENGLISH when HKLM ...\Language is missing, FUN_00406c06 / GZServiceD 0x1000b450).
 * netpack writes the English text there (owner 2026-11-17, netpack.py _names: US games showed Spanish piece names), and
 * a twin of each such file with the manifests' Spanish "ENGLISH" values at overlay\langtwin\es\<same path>
 * (netpack.py LANGTWIN / TWINS). An open of overlay file Apps\Res\Text\<F>\X is served from langtwin\<code>\Apps\Res\
 * Text\<F>\X when that twin exists and <code> is the language of folder <F>, decided like the mods' text
 * (sc3mods_lang.c lang_decide):
 *   1. env SC3MODS_LANG, else <mods dir>\sc3resize.ini [hud] lang (mods dir = env SC3MODS_DIR, else sc3mods.dll's folder)
 *   2. else the folder's own Preferences title, record {0x2026960B, 0x029541F4, 0x14E} of Res\Text\<F>\SC3StringsWindow.IXF,
 *      the record sc3mods_lang.c loads through SIMUI 0x1008ebbd. Read from the file here, because the game opens its
 *      text files before SIMUI.DLL is mapped. Titles: ENGLISH "Preferencias" (owner install), English-UK "Preferences".
 * sc3mods_lang() itself is not called: it would run inside this CreateFileA hook while sc3mods may be deciding.
 * Off: SC3NETMOD_LANGTWIN=0 (every folder gets netpack's own file, the 2026-11-17 behaviour).
 * sc3netmod_langtwin() tells sc3resize which language the twins of folder ENGLISH are served in ("" = none). */

#define LT_SLOTS 16
static struct { char folder[32]; char code[8]; } g_lt[LT_SLOTS];
static int g_nlt, g_lt_off = -1;              /* -1 = switch not read yet */
static char g_lt_override[8];
static CRITICAL_SECTION g_lt_cs;
static volatile LONG g_lt_cs_ok, g_lt_served;

static const struct { const char *title; const char *code; } k_lt_titles[] = {
    { "Preferencias", "es" }, { "Preferences", "en" }, { "Pr\xe9" "f\xe9rences", "fr" }, { "Einstellungen", "de" },
    { "Preferenze", "it" }, { "Instellingen", "nl" }, { "Egenskaper", "sv" } };

static void lt_init(void) {                    /* called from overlay_init, before any hook is armed */
    char v[16], dir[MAX_PATH], ini[MAX_PATH], *s;
    int i;
    if (!InterlockedExchange(&g_lt_cs_ok, 1)) InitializeCriticalSection(&g_lt_cs);
    g_lt_off = env_off("SC3NETMOD_LANGTWIN");
    if (g_lt_off) { logf("langtwin: off (SC3NETMOD_LANGTWIN=0) - text folders get netpack's own files"); return; }
    v[0] = 0;
    if (!GetEnvironmentVariableA("SC3MODS_LANG", v, sizeof(v)) || !v[0]) {
        v[0] = 0;
        dir[0] = 0;
        if (!GetEnvironmentVariableA("SC3MODS_DIR", dir, sizeof(dir)) || !dir[0]) {
            HMODULE m = GetModuleHandleA("sc3mods.dll");
            dir[0] = 0;
            if (m && GetModuleFileNameA(m, dir, sizeof(dir)) && (s = strrchr(dir, '\\')) != NULL) *s = 0;
            else dir[0] = 0;
        }
        if (dir[0]) {
            _snprintf(ini, sizeof(ini), "%s\\sc3resize.ini", dir); ini[sizeof(ini) - 1] = 0;
            GetPrivateProfileStringA("hud", "lang", "", v, sizeof(v), ini);
        }
    }
    for (i = 0; v[i]; i++) if (v[i] >= 'A' && v[i] <= 'Z') v[i] += 32;
    lstrcpynA(g_lt_override, v, sizeof(g_lt_override));
    logf("langtwin: on, language %s", g_lt_override[0] ? g_lt_override : "from each text folder's Preferences title");
}

/* the Preferences title of Res\Text\<folder>\SC3StringsWindow.IXF -> language code, "" when unknown */
static void lt_probe(const char *folder, char *code, int cap) {
    char path[MAX_PATH];
    HANDLE f;
    DWORD sz, got = 0, n;
    BYTE *b;
    code[0] = 0;
    _snprintf(path, sizeof(path), "%sApps\\Res\\Text\\%s\\SC3StringsWindow.IXF", g_root, folder);
    path[sizeof(path) - 1] = 0;
    f = (o_CreateFileA ? o_CreateFileA : CreateFileA)(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { logf("langtwin: %s not readable (%lu): no twin for this folder", path, GetLastError()); return; }
    sz = GetFileSize(f, NULL);
    b = sz != INVALID_FILE_SIZE && sz < (16u << 20) ? (BYTE *)malloc(sz + 1) : NULL;
    if (b && !ReadFile(f, b, sz, &got, NULL)) got = 0;
    CloseHandle(f);
    if (!b) return;
    if (got >= 4 && *(DWORD *)b == 0x80C381D7) {                 /* IXF: magic, then 20-byte records (ixf_parse.py) */
        for (n = 4; n + 20 <= got; n += 20) {
            DWORD *r = (DWORD *)(b + n), off = r[3], size = r[4], L;
            int k;
            if (!r[0] && !r[1] && !r[2]) break;                    /* key triple zero = end of index */
            if (off == 0xFFFFFFFF || size == 0xFFFFFFFF) continue; /* free slot */
            if (r[0] != 0x029541F4 || r[1] != 0x14E || r[2] != 0x2026960B) continue;
            if (size < 4 || off > got || size > got - off) break;
            L = *(DWORD *)(b + off);
            if (L > size - 4) break;
            for (k = 0; k < (int)(sizeof(k_lt_titles) / sizeof(k_lt_titles[0])); k++) {
                DWORD tl = (DWORD)lstrlenA(k_lt_titles[k].title);
                if (L >= tl && !memcmp(b + off + 4, k_lt_titles[k].title, tl)) { lstrcpynA(code, k_lt_titles[k].code, cap); break; }
            }
            logf("langtwin: Res\\Text\\%s Preferences title \"%.*s\" -> %s", folder, (int)(L > 24 ? 24 : L), b + off + 4,
                 code[0] ? code : "no language I know");
            break;
        }
    }
    if (!code[0] && got) logf("langtwin: Res\\Text\\%s: no Preferences title record, no twin", folder);
    free(b);
}

static const char *lt_code(const char *folder) {     /* caller holds g_lt_cs */
    int i;
    for (i = 0; i < g_nlt; i++) if (!lstrcmpiA(g_lt[i].folder, folder)) return g_lt[i].code;
    if (g_nlt == LT_SLOTS) return "";
    lstrcpynA(g_lt[g_nlt].folder, folder, sizeof(g_lt[0].folder));
    if (g_lt_override[0]) lstrcpynA(g_lt[g_nlt].code, g_lt_override, sizeof(g_lt[0].code));
    else lt_probe(folder, g_lt[g_nlt].code, sizeof(g_lt[0].code));
    return g_lt[g_nlt++].code;
}

/* rel = root-relative path of an overlay file. A twin for it in the folder's language -> its overlay path in out, 1 */
static int lt_twin(const char *rel, char *out) {
    char folder[32], twin[MAX_PATH];
    const char *f, *e, *code;
    int i, fl;
    if (g_lt_off || !g_lt_cs_ok || _strnicmp(rel, "Apps\\Res\\Text\\", 14)) return 0;
    f = rel + 14;
    e = strchr(f, '\\');
    fl = e ? (int)(e - f) : 0;
    if (fl <= 0 || fl >= (int)sizeof(folder) || strchr(e + 1, '\\')) return 0;
    memcpy(folder, f, fl); folder[fl] = 0;
    EnterCriticalSection(&g_lt_cs);
    code = lt_code(folder);
    LeaveCriticalSection(&g_lt_cs);
    if (!code[0]) return 0;
    _snprintf(twin, sizeof(twin), "langtwin\\%s\\%s", code, rel);
    twin[sizeof(twin) - 1] = 0;
    for (i = 0; i < g_novfiles; i++) {
        if (!lstrcmpiA(g_ovfiles[i], twin)) {
            _snprintf(out, MAX_PATH, "%s%s", g_ovdir, g_ovfiles[i]);
            out[MAX_PATH - 1] = 0;
            if (InterlockedIncrement(&g_lt_served) <= 64) logf("langtwin: %s served in %s (%s)", rel, code, twin);
            return 1;
        }
    }
    return 0;
}

/* sc3resize (LMLOCK PETITION): the language netpack's ENGLISH texts are served in, "" = the folder's own (English) files. */
__declspec(dllexport) const char *__cdecl sc3netmod_langtwin(void) {
    char pre[40];
    const char *code;
    int i, any = 0;
    if (g_lt_off || !g_lt_cs_ok || !g_ov_on) return "";
    EnterCriticalSection(&g_lt_cs);
    code = lt_code("ENGLISH");
    LeaveCriticalSection(&g_lt_cs);
    if (!code[0]) return "";
    _snprintf(pre, sizeof(pre), "langtwin\\%s\\Apps\\Res\\Text\\ENGLISH\\", code); pre[sizeof(pre) - 1] = 0;
    for (i = 0; i < g_novfiles && !any; i++) any = !_strnicmp(g_ovfiles[i], pre, lstrlenA(pre));
    return any ? code : "";
}
