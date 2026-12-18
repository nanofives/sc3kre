/* sc3mods.c -> sc3mods.dll : loads the sc3kre mods into SC3U.exe through an import of the game exe (2026-10-27, importldr).
 *
 * WHY. The previous loader was a version.dll beside SC3U.exe that forwarded the 17 system version.dll exports and
 * LoadLibrary'd the mods from DllMain (sc3modldr.c, 2026-10-25). Defender flagged it as Program:Win32/Contebrew.A!ml twice
 * (10-25 and 10-27) with an unchanged source: a DLL named like a system DLL, beside the exe, forwarding every export, is
 * the DLL-sideloading fingerprint, and a rebuild only changes the hash until the model catches up again.
 *
 * NOW. This DLL has its own name and no forwarders. SC3U.exe loads it because sc3mods_patch.ps1 (run by the player on
 * their own install) adds an import descriptor for sc3mods.dll to Apps\SC3U.exe: the Windows loader maps it as a static
 * import and runs this DllMain during process init, after the game's own static imports and before the CRT, WinMain and
 * the game's dynamic load of GZGraphicD, which is the moment sc3resize's EARLY loader notification and DPI call need.
 * Nothing in the exe's code is changed and nothing is patched at run time.
 *
 * LOAD DECISION (DllMain):
 *   SC3MODS_OFF=1                 -> load nothing (stock game, exe still patched).
 *   SC3MODS_DIR set (test harness): dir = it, list = SC3MODS_LIST or the built-in default.
 *   SC3MODS_DIR unset (normal start): the built-in default list from this DLL's own folder (Apps), host SC3U.exe only.
 *   SC3MODS_MULTI=1               -> rename the single-instance mutex per pid (parallel test instances).
 *   then <dir>\sc3mods.d\*.ini   -> other packages' DLLs, after ours (EXTRA LOAD LIST below; SC3MODS_EXTRA=0 = none).
 * TEXT: sc3mods_lang() / sc3mods_tr() give every mod the game's text language and the <dir>\sc3lang\<code>.txt tables
 *   (sc3mods_lang.c; SC3MODS_LANGTABLES=0 = each mod's old inline es/en text).
 * Log: <dir>\sc3mods.log, appended, "[pid N t=tick]" prefix. A mod that fails to load is logged and skipped.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* this SC3U.exe build (anchor 49DD55E1...), image-relative - only used by the -multi mutex rename */
#define SLOT_RVA    0x000f4b10             /* pointer to the mutex name, FUN_0040496d reads it */
#define NAME_RVA    0x000f4b24             /* "SimCity 3000 Mutex" */

/* The shipped mods, load order (sc3resize first: it registers the GZGraphicD loader notification the others rely on). */
static const char k_default_list[] =
    "sc3resize.dll;sc3bigcity.dll;sc3overscroll.dll;sc3simrun.dll;sc3perf.dll;sc3netmod.dll;sc3undo.dll;sc3autosave.dll;sc3landfill.dll;sc3dataview.dll;sc3restore.dll;sc3mp.dll";

/* Marker so the patcher and file searches can tell the DLL is ours. */
const char sc3mods_id[] = "sc3mods 1 (2026-10-27, exe import)";

/* The one function the patched exe imports. The game never calls it; the import is what makes the loader map this DLL. */
int __stdcall sc3mods_version(void) { return 1; }

/* Nonzero only on the thread inside load_mods' LoadLibrary loop. Each mod's DllMain asks this (sc3mods_guard.h) and
 * stays inert otherwise, so the game's own *.dll component scan cannot start a mod. */
static volatile DWORD g_loading_tid;
int __stdcall sc3mods_loading(void) { return g_loading_tid && g_loading_tid == GetCurrentThreadId(); }

static char g_dir[MAX_PATH];
static char g_list[1024];
static char g_log[MAX_PATH];
static char g_mutex_name[64];

static void logf(const char *fmt, ...) {
    char line[1024];
    int n;
    va_list ap;
    HANDLE h;
    DWORD w;
    if (!g_log[0]) return;
    n = _snprintf(line, sizeof(line) - 2, "[pid %lu t=%lu] ", GetCurrentProcessId(), GetTickCount());
    va_start(ap, fmt);
    n += _vsnprintf(line + n, sizeof(line) - 2 - n, fmt, ap);
    va_end(ap);
    if (n < 0 || n > (int)sizeof(line) - 2) n = (int)sizeof(line) - 2;
    line[n++] = '\r'; line[n++] = '\n';
    h = CreateFileA(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, line, n, &w, NULL);
    CloseHandle(h);
}

#include "sc3mods_lang.c"   /* modlang 2026-11-02: sc3mods_lang / sc3mods_tr, the mods' language and string tables */

/* host exe base name == "sc3u.exe" ? */
static int host_is_sc3u(void) {
    char exe[MAX_PATH], *b;
    if (!GetModuleFileNameA(NULL, exe, sizeof(exe))) return 0;
    b = strrchr(exe, '\\');
    b = b ? b + 1 : exe;
    return lstrcmpiA(b, "SC3U.exe") == 0;
}

/* -multi: rename the single-instance mutex per pid, so several instances run for tests. A single DWORD write to the
   game's .data (PAGE_READWRITE, restored), validated against the known slot/name pointer first. */
static void unique_mutex(void) {
    unsigned char *base = (unsigned char *)GetModuleHandleA(NULL);
    DWORD *slot = (DWORD *)(base + SLOT_RVA);
    DWORD oldp;
    if (*slot != (DWORD)(base + NAME_RVA)) {
        logf("[!] -multi: mutex name pointer is 0x%08lX, expected 0x%08lX - not renamed", *slot, (DWORD)(base + NAME_RVA));
        return;
    }
    _snprintf(g_mutex_name, sizeof(g_mutex_name), "SimCity 3000 Mutex %lu", GetCurrentProcessId());
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &oldp)) { logf("[!] -multi: VirtualProtect failed %lu", GetLastError()); return; }
    *slot = (DWORD)g_mutex_name;
    VirtualProtect(slot, 4, oldp, &oldp);
    logf("[+] -multi: mutex renamed to \"%s\"", g_mutex_name);
}

/* MODTOGGLE (owner 2026-11-03: "on the mods options add a feature to disable mod features"). The page that writes this
 * is sc3resize's "Activar mods" page (MODSPAGE). <dir>\sc3mods.ini, read once here before any mod loads:
 *   [mods]  <dll>=0    the DLL is not loaded (sc3resize.dll cannot be turned off: it hosts the page)
 *   [env]   NAME=val   set in the process environment before the mods load, unless NAME is already set (a test
 *                      harness or the user's own env wins). Every mod already reads its own NAME=0 off-switch.
 * SC3MODS_INI=0 ignores the file. */
static char g_ini[MAX_PATH];

static int ini_on(void) {
    char v[8];
    if (GetEnvironmentVariableA("SC3MODS_INI", v, sizeof(v)) && v[0] == '0') return 0;
    _snprintf(g_ini, sizeof(g_ini), "%s\\sc3mods.ini", g_dir);
    g_ini[sizeof(g_ini) - 1] = 0;
    return GetFileAttributesA(g_ini) != INVALID_FILE_ATTRIBUTES;
}

static void ini_env(void) {
    char sec[4096], cur[8], *k;
    DWORD n = GetPrivateProfileSectionA("env", sec, sizeof(sec), g_ini);
    int set = 0;
    for (k = sec; n && k < sec + n && *k; k += lstrlenA(k) + 1) {
        char *eq = strchr(k, '=');
        if (!eq || eq == k) continue;
        *eq = 0;
        if (GetEnvironmentVariableA(k, cur, sizeof(cur)) || GetLastError() != ERROR_ENVVAR_NOT_FOUND)
            logf("    [env] %s left as the environment has it", k);
        else if (SetEnvironmentVariableA(k, eq + 1)) { logf("    [env] %s=%s (sc3mods.ini)", k, eq + 1); set++; }
        *eq = '=';
    }
    if (set) logf("[+] sc3mods.ini: %d feature switch(es) set", set);
}

static int ini_mod_off(const char *dll) {
    return g_ini[0] && lstrcmpiA(dll, "sc3resize.dll") && GetPrivateProfileIntA("mods", dll, 1, g_ini) == 0;
}

/* ===== EXTRA LOAD LIST (child loadlist 2026-12-06; contract for other authors: re/analysis/LOADER_CONTRACT.md).
 * Another package adds its own DLLs without replacing this loader: it drops one file of its own,
 *   <dir>\sc3mods.d\<package>.ini      (<dir> = this DLL's folder, i.e. Apps; the instance folder under the harness)
 *   [load]
 *   MoonRailNative.dll                 one DLL per line, a path relative to <dir>, loaded in the order listed
 *   mypkg\helper.dll=1                 "=0" skips the line (the package's own switch), anything else loads it
 * Files are read in name order (case-insensitive), after every DLL of ours, on the same thread and with the same
 * sc3mods_loading() gate, so a DLL built with sc3mods_guard.h starts here and stays inert under the game's Apps scan.
 * A line is REFUSED (logged, skipped) when it is empty of a .dll name, holds ':' or starts with '\' or '/' (absolute),
 * has a '.' or '..' part, a wildcard or quote, or names one of our DLLs or sc3mods.dll, or a module of that name is
 * already loaded. A missing file or a failed LoadLibrary is logged and the next line goes on: the game always starts.
 * Off switches: SC3MODS_EXTRA=0 (env, or sc3mods.ini [env]) reads no package; sc3mods.ini [extra] <package>=0 skips
 * one package (sc3resize's "Activar mods" page writes that). sc3mods_extra() reports per package what happened.
 * A drop-in file instead of lines in sc3mods.ini: the package owns its file (install = copy, uninstall = delete, a
 * whole-file hash check works), two packages never edit the same file, and neither our in-game page (which rewrites
 * sc3mods.ini) nor our updates touch it. */
#define EX_PKG_MAX 16
#define EX_DLL_MAX 64
typedef struct { char name[48]; int listed, loaded, skipped, off; } EX_PKG;
static EX_PKG g_ex[EX_PKG_MAX];
static int    g_ex_n, g_ex_dlls;

/* NULL = the path is acceptable, else why not */
static const char *ex_bad(char *p) {
    char *s, *e;
    int n = lstrlenA(p);
    if (n < 5 || lstrcmpiA(p + n - 4, ".dll")) return "not a .dll name";
    if (n > 160) return "longer than 160 characters";
    if (*p == '\\' || *p == '/' || strchr(p, ':')) return "absolute path (relative to the mods folder only)";
    if (strpbrk(p, "*?\"<>|")) return "wildcard or quote in the name";
    for (s = p; *s; s = *e ? e + 1 : e) {
        if (*s == '/') *s = '\\';
        for (e = s; *e && *e != '\\' && *e != '/'; e++) ;
        if (e == s) return "empty folder name";
        if (*s == '.' && (e - s == 1 || (e - s == 2 && s[1] == '.'))) return "'.' or '..' in the path";
        if (*e == '/') *e = '\\';
    }
    return NULL;
}

static int ex_ours(const char *base) {
    char l[sizeof(k_default_list)], *p, *q;
    if (!lstrcmpiA(base, "sc3mods.dll")) return 1;
    lstrcpyA(l, k_default_list);
    for (p = l; p; p = q) { if ((q = strchr(p, ';')) != NULL) *q++ = 0; if (!lstrcmpiA(p, base)) return 1; }
    return 0;
}

static void ex_package(const char *file, EX_PKG *k) {
    char ini[MAX_PATH], sec[4096], path[MAX_PATH], *e, *t, *nx;
    DWORD n;
    _snprintf(ini, sizeof(ini), "%s\\sc3mods.d\\%s", g_dir, file); ini[sizeof(ini) - 1] = 0;
    if (g_ini[0] && GetPrivateProfileIntA("extra", k->name, 1, g_ini) == 0) {
        k->off = 1; logf("[-] extra %s: turned off in sc3mods.ini [extra], not loaded", k->name); return; }
    n = GetPrivateProfileSectionA("load", sec, sizeof(sec), ini);
    if (!n) { logf("[!] extra %s: sc3mods.d\\%s has no [load] lines", k->name, file); return; }
    for (e = sec; e < sec + n && *e; e = nx) {
        char *eq, *base;
        const char *why;
        HMODULE m;
        DWORD a;
        nx = e + lstrlenA(e) + 1;   /* before the line is cut at '=' */
        for (t = e; *t == ' ' || *t == '\t'; t++) ;
        if (!*t || *t == ';' || *t == '#') continue;
        k->listed++;
        if ((eq = strchr(t, '=')) != NULL) {
            char *v = eq + 1;
            while (*v == ' ' || *v == '\t') v++;
            *eq = 0;
            if (v[0] == '0' && !v[1]) { logf("[-] extra %s: %s =0 in its file, skipped", k->name, t); k->skipped++; continue; }
        }
        for (eq = t + lstrlenA(t); eq > t && (eq[-1] == ' ' || eq[-1] == '\t'); ) *--eq = 0;
        if (g_ex_dlls >= EX_DLL_MAX) { logf("[!] extra %s: %s refused: more than %d DLLs in all packages", k->name, t, EX_DLL_MAX); k->skipped++; continue; }
        if ((why = ex_bad(t)) != NULL) { logf("[!] extra %s: \"%s\" refused: %s", k->name, t, why); k->skipped++; continue; }
        base = strrchr(t, '\\'); base = base ? base + 1 : t;
        if (ex_ours(base)) { logf("[-] extra %s: %s is a DLL of sc3mods (loaded by the built-in list), ignored", k->name, t); k->skipped++; continue; }
        if (GetModuleHandleA(base)) { logf("[-] extra %s: a module named %s is already loaded, %s skipped", k->name, base, t); k->skipped++; continue; }
        _snprintf(path, sizeof(path), "%s\\%s", g_dir, t); path[sizeof(path) - 1] = 0;
        a = GetFileAttributesA(path);
        if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) { logf("[!] extra %s: %s not found, skipped", k->name, t); k->skipped++; continue; }
        g_ex_dlls++;
        m = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);   /* its own folder first for its imports */
        if (!m) { logf("[!] extra %s: LoadLibrary %s failed, GetLastError=%lu", k->name, t, GetLastError()); k->skipped++; continue; }
        logf("[+] extra %s: loaded %s (HMODULE 0x%08lX)", k->name, t, (DWORD)m);
        k->loaded++;
    }
}

static void load_extra(void) {
    char pat[MAX_PATH], v[8], names[EX_PKG_MAX][48], tmp[48];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int nf = 0, i, j, loaded = 0;
    if (GetEnvironmentVariableA("SC3MODS_EXTRA", v, sizeof(v)) && v[0] == '0') { logf("[-] extra: SC3MODS_EXTRA=0, sc3mods.d not read"); return; }
    _snprintf(pat, sizeof(pat), "%s\\sc3mods.d\\*.ini", g_dir); pat[sizeof(pat) - 1] = 0;
    if ((h = FindFirstFileA(pat, &fd)) == INVALID_HANDLE_VALUE) return;   /* no folder or no file: nothing to say */
    do {
        int n = lstrlenA(fd.cFileName);
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n < 5 || lstrcmpiA(fd.cFileName + n - 4, ".ini")) continue;
        if (n >= (int)sizeof(names[0])) { logf("[!] extra: sc3mods.d\\%s refused: name longer than %d characters", fd.cFileName, (int)sizeof(names[0]) - 1); continue; }
        if (nf >= EX_PKG_MAX) { logf("[!] extra: sc3mods.d\\%s refused: more than %d package files", fd.cFileName, EX_PKG_MAX); continue; }
        lstrcpyA(names[nf++], fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (i = 1; i < nf; i++)   /* name order, whatever order the file system lists them in */
        for (j = i; j > 0 && lstrcmpiA(names[j - 1], names[j]) > 0; j--) { lstrcpyA(tmp, names[j]); lstrcpyA(names[j], names[j - 1]); lstrcpyA(names[j - 1], tmp); }
    for (i = 0; i < nf; i++) {
        EX_PKG *k = &g_ex[g_ex_n++];
        lstrcpynA(k->name, names[i], lstrlenA(names[i]) - 3);   /* without ".ini" */
        ex_package(names[i], k);
        loaded += k->loaded;
    }
    if (nf) logf("[+] extra: %d DLL(s) loaded from %d package file(s) in sc3mods.d", loaded, nf);
}

/* For the "Activar mods" page: the number of package files read; for 0 <= i < that, its name (file name without
   ".ini") and counts[4] = lines listed, DLLs loaded, lines skipped or failed, package turned off in [extra] (0/1). */
int __stdcall sc3mods_extra(int i, char *name, int cap, int *counts) {
    if (i >= 0 && i < g_ex_n) {
        if (name && cap > 0) lstrcpynA(name, g_ex[i].name, cap);
        if (counts) { counts[0] = g_ex[i].listed; counts[1] = g_ex[i].loaded; counts[2] = g_ex[i].skipped; counts[3] = g_ex[i].off; }
    }
    return g_ex_n;
}

/* Loaded straight from DllMain (loader lock held), on the thread that runs process init (the game's main thread). */
static void load_mods(LPVOID res) {
    char list[1024], path[MAX_PATH];
    char *p, *next;
    int n = 0, off = 0;
    lstrcpynA(list, g_list, sizeof(list));
    logf("mod-load start from %s (%s, tid %lu, GZGraphicD loaded now? %s)", g_dir,
         res ? "static import, process init" : "dynamic load", GetCurrentThreadId(),
         GetModuleHandleA("GZGraphicD.dll") ? "YES - too late for sc3resize EARLY" : "no");
    /* An unpatched SC3U.exe still maps this DLL later (the game loads the DLLs in Apps after GZGraphicD). Loading the
     * mods from there hung the game with no window on MARIANO-PC 2026-10-27 (log stopped at "mod-load start"), so a
     * dynamic load loads nothing: the game runs stock until sc3mods_patch.ps1 is run. */
    if (!res) {
        logf("[!] SC3U.exe is not patched (sc3mods.dll was loaded late, not as an import): no mods loaded, the game runs "
             "stock. Run sc3mods_patch.ps1 in the game folder.");
        return;
    }
    if (ini_on()) ini_env(); else g_ini[0] = 0;
    g_loading_tid = GetCurrentThreadId();
    for (p = list; p && *p; p = next) {
        HMODULE m;
        next = strchr(p, ';');
        if (next) *next++ = 0;
        if (!*p) continue;
        if (ini_mod_off(p)) { logf("[-] %s turned off in sc3mods.ini [mods]: not loaded", p); off++; continue; }
        _snprintf(path, sizeof(path), "%s\\%s", g_dir, p);
        m = LoadLibraryA(path);
        if (!m) { logf("[!] LoadLibrary %s failed, GetLastError=%lu", path, GetLastError()); continue; }
        logf("[+] loaded %s (HMODULE 0x%08lX)", p, (DWORD)m);
        n++;
    }
    load_extra();   /* EXTRA LOAD LIST: other packages' DLLs, after ours, same gate */
    g_loading_tid = 0;
    logf("[+] %d mod(s) loaded%s", n, off ? ", some turned off in sc3mods.ini" : "");
}

/* Fill g_dir / g_list from env or the built-in default. Returns 0 if nothing should load. */
static int decide(HINSTANCE self) {
    char v[8];
    if (GetEnvironmentVariableA("SC3MODS_OFF", v, sizeof(v)) && v[0] == '1') return 0;   /* explicit stock */
    if (!host_is_sc3u()) return 0;

    if (GetEnvironmentVariableA("SC3MODS_DIR", g_dir, sizeof(g_dir)) && g_dir[0]) {
        /* test harness: mods from an instance folder */
        if (!GetEnvironmentVariableA("SC3MODS_LIST", g_list, sizeof(g_list)) || !g_list[0])
            lstrcpynA(g_list, k_default_list, sizeof(g_list));
        SetEnvironmentVariableA("SC3MODS_DIR", NULL);   /* a child process must not reload */
        return 1;
    }
    {   char self_path[MAX_PATH], *b;
        if (!GetModuleFileNameA(self, self_path, sizeof(self_path))) return 0;
        b = strrchr(self_path, '\\'); if (!b) return 0; *b = 0;
        lstrcpynA(g_dir, self_path, sizeof(g_dir));
    }
    lstrcpynA(g_list, k_default_list, sizeof(g_list));
    return 1;
}

/* ===== REWARD TYPES (child civmod 2026-11-19, owner call "Loader declares"; re/analysis/CIVIC_REWARD.md 5.2).
 * A building whose type id is not declared like a CitySim.ini [AgentTypes] row has no agent type object: placing it
 * faults the City Planner (SIMADV 0x1000b392) and a city holding one stops the game while it loads. bldimport's new
 * rewards have their own type ids, listed in <PlugIn root>\PlugIn\bldimport_rewards\bldimport_types.ini in the
 * CitySim.ini format ([AgentTypes] <type>=<name>:<text key>, [AgentTypeHierarchy] <type>=<parent>). The declaration lives
 * here, not in a mod, so it is made whenever the loader runs: every mod off on the mods page, sc3resize off, or
 * SC3MODS_OFF=1. cSC3App::LoadRegistry (SC3U 0x0040b761, app init, after this DllMain) reads CitySim.ini with
 * cSC3CompressibleINIFile::EnumEntries (0x00486f55) at 0x0040bc80 ([AgentTypes], callback RegisterAgentTypeCallback
 * 0x0040cb70) and 0x0040bccb ([AgentTypeHierarchy], RegisterAgentRelationCallback 0x0040cc08). The two calls' rel32 go to
 * at_types / at_hier, which run the stock EnumEntries and then hand our rows to the same callback as exe cRZString
 * (char* ctor 0x00402a40, dtor 0x00402a96). The registry categories they fill build the agent type tree (SIMINIT
 * 0x10002eb1). No file: nothing patched. sc3mods_reward_types() tells sc3resize which types were declared (it unlocks
 * only those). SC3MODS_DECLARE=0 (test only) skips it, to reproduce what the bare stock exe sees. */
#define AT_MAX 64
static DWORD g_at_type[AT_MAX];
static int   g_at_n;
static DWORD g_at_enum;
static char  g_at_path[MAX_PATH];

static DWORD at_call(void *self, DWORD fn, DWORD a0, DWORD a1, DWORD a2, int n) {   /* __thiscall with 0..3 args */
    DWORD rv;
    __asm {
        mov  eax, n
        cmp  eax, 3
        jl   at_l2
        push a2
    at_l2:
        cmp  eax, 2
        jl   at_l1
        push a1
    at_l1:
        cmp  eax, 1
        jl   at_l0
        push a0
    at_l0:
        mov  ecx, self
        call fn
        mov  rv, eax
    }
    return rv;
}

typedef void (__cdecl *AT_CB)(void *key, void *value, void *ctx);
/* LANDMARK BUFF TYPES (child lmbuff 2026-12-01, owner pick "approach a"; re/analysis/LANDMARK_BUFFS.md 2): 45 types
 * 18111..18195 = 18100 + 10 x category (1..9) + volume class (1..5), parent 18000 (Landmarks), declared on every run of
 * the loader like the reward types. sc3resize LMBUFF sets them on landmark exemplars in memory only (the attrib's type
 * dword), so no file and no save ever needs them: with LMBUFF off they are declared and unused. */
static int g_lb_n;
static int at_lmbuff_cat(int t) { return t >= 18111 && t <= 18195 && (t - 18100) / 10 >= 1 && (t - 18100) / 10 <= 9 &&
                                         (t % 10) >= 1 && (t % 10) <= 5; }
static void at_one(AT_CB cb, void *ctx, const char *k, const char *v) {
    DWORD exe = (DWORD)GetModuleHandleA(NULL);
    unsigned char ks[0x20], vs[0x20];
    memset(ks, 0, sizeof(ks)); memset(vs, 0, sizeof(vs));
    at_call(ks, exe + 0x2a40, (DWORD)k, 0, 0, 1);          /* cRZString(char const *) */
    at_call(vs, exe + 0x2a40, (DWORD)v, 0, 0, 1);
    cb(ks, vs, ctx);
    at_call(ks, exe + 0x2a96, 0, 0, 0, 0);                 /* ~cRZString */
    at_call(vs, exe + 0x2a96, 0, 0, 0, 0);
}
static void at_feed_lmbuff(int rel, AT_CB cb, void *ctx) {
    char k[16], v[80];
    int t, n = 0;
    for (t = 18111; t <= 18195; t++) {
        if (!at_lmbuff_cat(t)) continue;
        _snprintf(k, sizeof(k), "%d", t); k[sizeof(k) - 1] = 0;
        /* the text key of 18000 "Landmarks" in CitySim.ini [AgentTypes] */
        if (rel) lstrcpyA(v, "18000"); else { _snprintf(v, sizeof(v), "lmbuff%d:0x2026960B,0x41F56C4C,0x41F8379B", t); v[sizeof(v) - 1] = 0; }
        at_one(cb, ctx, k, v);
        n++;
    }
    if (!rel) g_lb_n = n;
    logf("[+] landmark buff types: %d declared [%s] 18111..18195", n, rel ? "AgentTypeHierarchy" : "AgentTypes");
}
static void at_feed(const char *sec, AT_CB cb, void *ctx) {
    DWORD exe = (DWORD)GetModuleHandleA(NULL);
    unsigned char ks[0x20], vs[0x20];
    char buf[8192], k[16], *e, *eq;
    int rel = !lstrcmpA(sec, "AgentTypeHierarchy"), i;
    if (!g_at_path[0] || !GetPrivateProfileSectionA(sec, buf, sizeof(buf), g_at_path)) return;
    for (e = buf; *e; e += lstrlenA(e) + 1) {
        DWORD t = strtoul(e, NULL, 0);
        eq = strchr(e, '=');
        if (*e == ';' || !eq || eq - e >= (int)sizeof(k)) continue;
        if (t < 38000 || t > 38999) { logf("[!] reward types: [%s] %s outside 38000..38999, not declared", sec, e); continue; }
        for (i = 0; i < g_at_n && g_at_type[i] != t; i++) ;
        if (rel ? i == g_at_n : (i < g_at_n || g_at_n >= AT_MAX)) continue;   /* parents only for declared types */
        memcpy(k, e, eq - e); k[eq - e] = 0;
        memset(ks, 0, sizeof(ks)); memset(vs, 0, sizeof(vs));
        at_call(ks, exe + 0x2a40, (DWORD)k, 0, 0, 1);          /* cRZString(char const *) */
        at_call(vs, exe + 0x2a40, (DWORD)(eq + 1), 0, 0, 1);
        cb(ks, vs, ctx);
        at_call(ks, exe + 0x2a96, 0, 0, 0, 0);                 /* ~cRZString */
        at_call(vs, exe + 0x2a96, 0, 0, 0, 0);
        if (!rel) g_at_type[g_at_n++] = t;
        logf("[+] reward types: declared [%s] %s", sec, e);
    }
}
static unsigned char __fastcall at_types(void *ini, void *edx, void *sec, AT_CB cb, void *ctx) {
    unsigned char r = (unsigned char)at_call(ini, g_at_enum, (DWORD)sec, (DWORD)cb, (DWORD)ctx, 3);
    (void)edx;
    at_feed("AgentTypes", cb, ctx);
    at_feed_lmbuff(0, cb, ctx);
    return r;
}
static unsigned char __fastcall at_hier(void *ini, void *edx, void *sec, AT_CB cb, void *ctx) {
    unsigned char r = (unsigned char)at_call(ini, g_at_enum, (DWORD)sec, (DWORD)cb, (DWORD)ctx, 3);
    (void)edx;
    at_feed("AgentTypeHierarchy", cb, ctx);
    at_feed_lmbuff(1, cb, ctx);
    return r;
}
/* the types declared (the game's registry has them before the agent type tree is built) */
int __stdcall sc3mods_reward_types(DWORD *out, int cap) {
    int i;
    for (i = 0; out && i < g_at_n && i < cap; i++) out[i] = g_at_type[i];
    return g_at_n;
}

/* the landmark buff types declared (45 when the loader patched LoadRegistry, 0 otherwise) */
int __stdcall sc3mods_lmbuff_types(void) { return g_lb_n; }

/* <PlugIn root>\PlugIn\bldimport_rewards\bldimport_types.ini; root = Apps\SC3U.ini [Directories] PlugIn=, else Apps\
   (cGZFileSystem::PlugInDirectory, SC3U 0x00482532) */
static void at_install(void) {
    unsigned char *exe = (unsigned char *)GetModuleHandleA(NULL), *c1 = exe + 0xbc80, *c2 = exe + 0xbccb;
    char dir[MAX_PATH], ini[MAX_PATH], root[MAX_PATH], v[8], *b;
    DWORD old;
    if (GetEnvironmentVariableA("SC3MODS_DECLARE", v, sizeof(v)) && v[0] == '0') { logf("[-] reward types: SC3MODS_DECLARE=0, not declared (test)"); return; }
    if (!GetModuleFileNameA(NULL, dir, sizeof(dir)) || !(b = strrchr(dir, '\\'))) return;
    b[1] = 0;
    _snprintf(ini, sizeof(ini), "%sSC3U.ini", dir); ini[sizeof(ini) - 1] = 0;
    GetPrivateProfileStringA("Directories", "PlugIn", "", root, sizeof(root), ini);
    if (!root[0]) lstrcpynA(root, dir, sizeof(root));
    else if (root[lstrlenA(root) - 1] != '\\') lstrcatA(root, "\\");
    /* issue #4 (2026-12-18): the importer writes bldimport_types.txt (Chromium refuses to create a .ini file); the
       .ini name is what an older importer wrote, read when there is no .txt */
    _snprintf(g_at_path, sizeof(g_at_path), "%sPlugIn\\bldimport_rewards\\bldimport_types.txt", root);
    g_at_path[sizeof(g_at_path) - 1] = 0;
    if (GetFileAttributesA(g_at_path) == INVALID_FILE_ATTRIBUTES) {
        _snprintf(g_at_path, sizeof(g_at_path), "%sPlugIn\\bldimport_rewards\\bldimport_types.ini", root);
        g_at_path[sizeof(g_at_path) - 1] = 0;
    }
    if (GetFileAttributesA(g_at_path) == INVALID_FILE_ATTRIBUTES) g_at_path[0] = 0;   /* no reward types; the landmark
                                                                                          buff types still go in */
    if (c1[-6] != 0x68 || *(DWORD *)(c1 - 5) != (DWORD)exe + 0xcb70 || c1[0] != 0xe8 ||
        c2[-6] != 0x68 || *(DWORD *)(c2 - 5) != (DWORD)exe + 0xcc08 || c2[0] != 0xe8 ||
        (DWORD)(c1 + 5 + *(LONG *)(c1 + 1)) != (DWORD)exe + 0x86f55 || (DWORD)(c2 + 5 + *(LONG *)(c2 + 1)) != (DWORD)exe + 0x86f55) {
        logf("[!] reward types: SC3U LoadRegistry differs from shipped, %s not declared", g_at_path); return; }
    if (!VirtualProtect(c1, 0x50, PAGE_EXECUTE_READWRITE, &old)) { logf("[!] reward types: VirtualProtect failed %lu", GetLastError()); return; }
    g_at_enum = (DWORD)exe + 0x86f55;
    *(LONG *)(c1 + 1) = (LONG)((DWORD)at_types - (DWORD)(c1 + 5));
    *(LONG *)(c2 + 1) = (LONG)((DWORD)at_hier - (DWORD)(c2 + 5));
    /* protection left writable on purpose: a restore can land mid-write in a mod patching the same page (task onramp) */
    FlushInstructionCache(GetCurrentProcess(), c1, 0x50);
    logf("[+] reward types of %s and the landmark buff types go after CitySim.ini's (SC3U 0x0040bc80 / 0x0040bccb)",
         g_at_path[0] ? g_at_path : "(no reward file)");
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res) {
    char v[8];
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        lang_init();
        if (decide(inst)) {
            _snprintf(g_log, sizeof(g_log), "%s\\sc3mods.log", g_dir);
            if (GetEnvironmentVariableA("SC3MODS_MULTI", v, sizeof(v)) && v[0] == '1') unique_mutex();
            load_mods(res);
        }
        /* REWARD TYPES: whenever the patched exe maps the loader as a static import, mods on or off. A late dynamic
           load (unpatched exe) loads no mods and that game runs stock: nothing declared there. */
        if (res && host_is_sc3u()) {
            if (!g_log[0]) {   /* SC3MODS_OFF=1: the log beside this DLL */
                char self[MAX_PATH], *s;
                if (GetModuleFileNameA(inst, self, sizeof(self)) && (s = strrchr(self, '\\'))) { *s = 0; _snprintf(g_log, sizeof(g_log), "%s\\sc3mods.log", self); }
            }
            at_install();
        }
    }
    return TRUE;
}
