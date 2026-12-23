/* sc3mp_session.c - sc3mp.dll session layer (stream mpnet, 2026-12-03). MP_DESIGN.md part "session".
 *
 * Runs on the game thread only (sc3mp.c calls in from posted messages). Implements the sc3mp.h API.
 *
 * FLOW (v1, no turn engine yet: after START every peer runs the received city normally)
 *   host  mp_host        listen on the port                                        -> MP_HOSTING_LOBBY
 *   guest mp_join        connect, send HELLO (name + manifest)                     -> MP_JOINING
 *   host  HELLO          compare the guest's manifest with its own. Mismatch -> REJECT "<file> differs ..." and
 *                        close. Else WELCOME (player id) and PLAYERS to everyone.
 *   host  mp_start       (posted, runs outside the caller's handler) save the city with the game's own Save command
 *                        to Cities\Multiplayer\<city> (mp <host name>).sc3, copy it to a send file, CITY_BEGIN to
 *                        every guest and stream the copy (net thread), then LOAD the saved file itself, so the host
 *                        starts from the same bytes as the guests                 -> MP_TRANSFER
 *   guest CITY_*         write Cities\Multiplayer\<city> (mp <guest name>).sc3.part, check size + SHA-256 at
 *                        CITY_END, rename, load it with the game's own Load command, READY(ok)
 *   host  all READY      START (seed, start game day, turn days) to everyone; everyone unpauses -> MP_RUNNING
 *   any   CHAT           guest -> host -> everyone (host order), host lines go straight to everyone
 *   drop                 a guest that leaves (BYE) or is lost (socket closed, 20 s silent) is removed; the host
 *                        goes on and START waits only for the guests still connected. The host leaving (BYE or lost)
 *                        ends the session on every guest with MP_ERROR and a readable reason; their city keeps
 *                        running single-player.
 *   late join            (stream mprejoin) a HELLO while the session runs (RUNNING or a transfer) is accepted like one in
 *                        the lobby: WELCOME (flags bit 0 = MPW_LATE: the city comes at the next turn), PLAYERS, chat. The
 *                        player is "late": no TURN frames, not waited for at a boundary (mp_guest_ids / mp_broadcast skip
 *                        it). Once the host is RUNNING (and no host-only disaster runs) it asks the turn engine for a
 *                        resync with the reason "join\t<name>": at the next boundary, held and drained, every peer
 *                        reloads the host's save (RESYNC + CITY_* to everyone, the newcomer included) and START opens the
 *                        next epoch, so all PCs run on from the same bytes and the same seed base. A join while a
 *                        transfer runs waits for that transfer's START and then asks. A mayor who comes back under the
 *                        name they had gets their old player id back (g_gone), so their own actions stay theirs.
 *                        [mp] rejoin=0 restores v1's refusal ("the session has already started").
 * SC3PERF REQUIRED (owner decision 2026-12-03, MP_DESIGN "after the LAN test"): Host and Join are refused with a readable
 *                        message when sc3perf.dll is not loaded (the system-memory switch keeps loads under the open
 *                        window at 1-4 s instead of 26-86 s). SC3MP_ALLOW_NOPERF=1 lifts it for stock control tests.
 *
 * MANIFEST (HELLO, the mod-set check). Text lines, compared key by key:
 *   file <NAME>=<sha256> <size> <file version>   SC3U.EXE and every module the process has mapped from the exe folder
 *                                                or the mods folder (game DLLs, sc3mods.dll, every mod DLL, sc3mp.dll),
 *                                                minus display / input wrappers (ddraw, dxgi, d3d8/9, dinput(8),
 *                                                winmm, dsound: they do not touch the sim and players use different
 *                                                ones) and minus [mp] ignore_files=.
 *   file NETPACK <NAME>=<sha256> <size> -        PACKCHECK (2026-12-07): every installed netpack package's table,
 *                                                <root>\mods\netmod\tables\*.txt (variants, bases, block lines):
 *                                                a package one side lacks gives different cell ids, which the state
 *                                                hash reads. SC3MP_PACKCHECK=0 leaves them out (set it on both PCs).
 *                                                The package art (mods\netmod\overlay) is not hashed.
 *   env <NAME>=<value>                           every SC3* environment variable (this is where sc3mods.ini [env]
 *                                                switches land too), minus machine / test / log ones (k_env_skip) and
 *                                                [mp] ignore_env=.
 *   style <file>=<key> <id hash> <name>          STYLESETS (2026-12-06): every added building style sc3netmod loaded
 *                                                (mods\styles\*.ini, sc3netmod_styles_signature): a style one side
 *                                                lacks, or with other buildings, would grow different buildings on
 *                                                each PC. SC3MP_STYLECHECK=0 leaves them out.
 *   env SC3NETMOD_TREEMIX_ACTIVE=<0|1>           TREEMIX (2026-12-17): sc3netmod plants the tree_mix copies (TREEMIX on
 *                                                and the package installed): the other side would plant other tree ids.
 *   env SC3RESIZE_ARMED_<NAME>=<0|1|starting>    ARMWAIT (2026-12-22): how the sc3resize blocks that change the simulated
 *                                                city ended their install on this PC (sc3resize_armed: RELOCATE, ROADOVER,
 *                                                ZONEDEMO, NEWREWARD, LMLOCK, LMBUFF). One that gave up on a slow start is a
 *                                                desync. "starting" on either side = refused with "still starting, try
 *                                                again", never as a difference; the host reads its own again on each HELLO.
 *   ini <file>/<section>/<key>=<value>           every key of the mod ini files in [mp] compare_ini= (default
 *                                                simrun.ini, bigcity.ini, landfill.ini, perf.ini) minus [mp] ignore_ini=
 *                                                (default: perf.ini display keys).
 * Which switches really change the sim is stream mpmods' finding; these lists are the conservative first cut (a false
 * mismatch is a readable refusal, a missed one is a desync).
 *
 * sc3mp.ini beside the DLL, [mp]: port=30300 name=<Windows user name> turn_days=1 start_unpause=1 compare_ini=...
 * ignore_files= ignore_env= ignore_ini= (comma lists; ignore_* add to the built-in lists).
 */
#include "sc3mp_int.h"
#include "sc3lang.h"   /* modlang: SC3TR, text from the per-language tables (keys mp.*) */
#include <wincrypt.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef CALG_SHA_256        /* hidden by _WIN32_WINNT 0x0501 in the shared build flags; present since XP SP3 */
#define CALG_SHA_256 0x0000800c
#endif
#ifndef PROV_RSA_AES
#define PROV_RSA_AES 24
#endif
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "user32.lib")

int mp_disabled(void);   /* sc3mp.c */

/* ------------------------------------------------------------------ state */
typedef struct player_t {
    int  used;
    int  id;
    int  conn;            /* host: the guest's connection; guest: unused */
    char name[MP_NAME_MAX];
    int  ready;
    int  is_host;
    int  ping;
    int  in_transfer;     /* host: this guest got CITY_BEGIN */
    int  late;            /* host: joined a running session, not in the turns until the join resync sends the city */
    int  hold;            /* mpmodal: MP_HOLD_* this mayor has open (the host's list, MPF_HOLD) */
    DWORD hold_t;         /* GetTickCount when it opened */
    int  rtt_hi;          /* mpinet: host: the guest's recent round-trip high (ms), decays ~halving in 11 s; -1 none */
} player_t;

typedef struct pending_t { int used, conn; DWORD t; char peer[64]; } pending_t;

static int   g_state = MP_IDLE;
static int   g_role;                       /* 0 none, 1 host, 2 guest */
static char  g_err[600];                  /* the last error in the game's language (mp_last_error) */
static char  g_err_en[600];               /* the same in English (log, status file, tests) */
static player_t g_pl[MP_MAX_PLAYERS];
static pending_t g_pend[NET_MAX_CONN];
static int   g_my_id = -1, g_next_id = 1;
static char  g_my_name[MP_NAME_MAX];
static int   g_host_conn = -1;             /* guest: connection to the host */
static int   g_port;
static void (*g_cb)(int, const void *);
static int   g_status_dirty = 1;
static DWORD g_last_players, g_last_status;

/* host transfer */
static char *g_host_mf;                    /* host: its own manifest, built at mp_host, freed by sess_reset */
static char  g_city_file[MAX_PATH];        /* the saved city (host loads it, guests get a copy of it) */
static char  g_send_file[MAX_PATH];        /* copy that the net thread streams */
static DWORD g_city_size;
static BYTE  g_city_sha[32];
static char  g_city_base[MAX_PATH];        /* "<city>" for the guests' file names */
static int   g_host_loaded;
static int   g_start_queued;
static DWORD g_transfer_t0;
/* guest transfer */
static HANDLE g_rx = INVALID_HANDLE_VALUE;
static char  g_rx_part[MAX_PATH], g_rx_final[MAX_PATH];
static DWORD g_rx_total, g_rx_got;
static BYTE  g_rx_sha[32];                 /* guest: SHA-256 of the received city (seed pin base) */
static DWORD g_epoch;                      /* host: START count of this session (1 = the start, 2.. = resyncs) */
static int   g_rx_loading;

/* config */
static int   g_cfg_port = MP_DEFAULT_PORT;
static char  g_cfg_name[MP_NAME_MAX];
static int   g_turn_days = 1, g_start_unpause = 1;
static int   g_cfg_rejoin = 1;             /* [mp] rejoin: 1 = a HELLO during a running session joins it (mprejoin) */
/* mpinet (2026-12-05): input delay chosen at START from the guests' pings. D turns must cover the one-way trip plus a
 * margin at the fastest speed (a turn is 1 day = about 170 ms at speed 4, verify/mpinet/RESULTS.md), so
 * D = max([mp] delay, ceil((rtt_max / 2 + margin) / turn_ms)), at most 12. On a LAN that is [mp] delay (2) as before. */
static int   g_cfg_delay_auto = 1;         /* [mp] delay_auto (env SC3MP_DELAY_AUTO) */
static int   g_cfg_turn_ms = 170;          /* [mp] delay_turn_ms: wall ms of one turn at the fastest speed */
static int   g_cfg_margin_ms = 100;        /* [mp] delay_margin_ms: jitter / one lost segment allowance */
static int   g_delay_used = -1;            /* the delay the last START sent (status file) */
static int   g_delay_rtt = -1;             /* the round trip it was chosen from */
static int   g_cfg_start_lag = 1;          /* [mp] start_lag (env SC3MP_START_LAG): host starts its clock rtt/2 later */
/* host: players who left this session, by name, so a returning mayor gets their id back (mprejoin) */
typedef struct gone_t { int used, id; char name[MP_NAME_MAX]; } gone_t;
static gone_t g_gone[16];
static DWORD g_late_req_t;                 /* host: when the last join resync was asked for (log throttle) */
#define MPW_LATE 1                         /* WELCOME flags: the session runs, the city comes at the next turn */
static int   g_resync;                     /* host: the transfer under way is a resync (state RUNNING -> TRANSFER) */
static int   g_resync_paused;              /* host: the session was paused when that resync began (mprejoin) */
static char  g_compare_ini[512] = "simrun.ini,bigcity.ini,landfill.ini,perf.ini";
static char  g_ignore_files[512], g_ignore_env[512];
static char  g_ignore_ini[512] = "perf.ini/perf/overlay,perf.ini/perf/profile,perf.ini/perf/busy_show,perf.ini/perf/rc_trace";
/* mpgameover (owner 2026-12-05 "host decides for all") */
static int   g_go;                         /* host: 1 = picked Cargar / Nueva, waiting for its next city to run */
static int   g_go_pick;                    /* host: that pick (1 Cargar, 2 Nueva) */
static BYTE *g_go_city;                    /* host: the fired city (pointer, day and name tell a new city apart) */
static long  g_go_day;
static char  g_go_name[MAX_PATH];
static DWORD g_go_t, g_go_ready_t;
static int   g_go_news;                    /* guest: the host's last pick news (MPF_GAMEOVER) 1 / 2, 0 = choosing */
static int   g_go_resync;                  /* guest: a "gameover" RESYNC came: the host's next city is on its way */
static DWORD g_go_refused_t;
/* test auto actions */
static char  g_auto[300];
static int   g_auto_done, g_autostart = -1, g_autostart_done;
static char  g_autochat[256];
static int   g_autochat_done;
static DWORD g_first_tick;

static const char *const k_state_name[] = { "IDLE", "HOSTING_LOBBY", "JOINING", "TRANSFER", "RUNNING", "RESYNC", "ERROR" };

/* ------------------------------------------------------------------ events */
static void ev(int e, const void *d) {
    if (!g_cb) return;
    __try { g_cb(e, d); } __except (EXCEPTION_EXECUTE_HANDLER) { mp_log("!!! ui callback threw 0x%08lX (event %d)", GetExceptionCode(), e); }
}
static void set_state(int s) {
    if (s == g_state) return;
    mp_log("STATE> %s -> %s", k_state_name[g_state], k_state_name[s]);
    g_state = s;
    g_status_dirty = 1;
    ev(MP_EV_STATE, &s);
}
/* TEXT (owner 2026-12-03 via mpui: notices showed in English in a Spanish game). Every line a player sees goes through
 * the mods' language tables (sc3lang.h, keys mp.*); the log and the status file keep the English text, so logs read
 * the same on every PC and the tests do not depend on the game's language. The tables get the mp.* keys from
 * `py re/tools/sc3lang.py extract` (es / en from the inline text below); other languages fall back to English. */
static int lang_es(void) { return !lstrcmpA(sc3lang_code(PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH), "es"); }
#define TRL(key, s_es, s_en) SC3TR(lang_es(), key, s_es, s_en)

/* a session line in the chat (player_id -1): `loc` shown, `en` logged */
static void notice2(const char *loc, const char *en) {
    mp_chat_t c;
    mp_log("NOTICE> %s", en);
    c.player_id = -1; c.name = ""; c.text = loc;
    ev(MP_EV_CHAT, &c);
}
static void notice_tr(const char *key, const char *s_es, const char *s_en, ...) {
    char loc[400], en[400];
    va_list ap;
    va_start(ap, s_en); _vsnprintf(en, sizeof(en) - 1, s_en, ap); va_end(ap); en[sizeof(en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(loc, sizeof(loc) - 1, TRL(key, s_es, s_en), ap); va_end(ap); loc[sizeof(loc) - 1] = 0;
    notice2(loc, en);
}
/* the error text without a state change (mp_host / mp_join argument errors) */
static void err_tr(const char *key, const char *s_es, const char *s_en, ...) {
    va_list ap;
    va_start(ap, s_en); _vsnprintf(g_err_en, sizeof(g_err_en) - 1, s_en, ap); va_end(ap); g_err_en[sizeof(g_err_en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(g_err, sizeof(g_err) - 1, TRL(key, s_es, s_en), ap); va_end(ap); g_err[sizeof(g_err) - 1] = 0;
}
/* the session ends with an error */
static void fail2(const char *loc, const char *en) {
    lstrcpynA(g_err, loc, sizeof(g_err));
    lstrcpynA(g_err_en, en, sizeof(g_err_en));
    mp_log("ERROR> %s", g_err_en);
    set_state(MP_ERROR);
    ev(MP_EV_ERROR, g_err);
}
static void fail_tr(const char *key, const char *s_es, const char *s_en, ...) {
    char loc[600], en[600];
    va_list ap;
    va_start(ap, s_en); _vsnprintf(en, sizeof(en) - 1, s_en, ap); va_end(ap); en[sizeof(en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(loc, sizeof(loc) - 1, TRL(key, s_es, s_en), ap); va_end(ap); loc[sizeof(loc) - 1] = 0;
    fail2(loc, en);
}

/* ------------------------------------------------------------------ small helpers */
static void put32(BYTE *p, DWORD v) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); p[2] = (BYTE)(v >> 16); p[3] = (BYTE)(v >> 24); }
static DWORD get32(const BYTE *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24); }

static void clean_name(char *out, const char *in) {
    int n = 0;
    while (*in == ' ') in++;
    for (; *in && n < MP_NAME_MAX - 1; in++) {
        unsigned char ch = (unsigned char)*in;
        if (ch < 32 || ch == 127) continue;
        out[n++] = (char)ch;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    if (!n) lstrcpyA(out, "Mayor");
}
static void file_safe(char *out, int cap, const char *in) {
    int n = 0;
    for (; *in && n < cap - 1; in++) out[n++] = strchr("\\/:*?\"<>|", *in) ? '_' : *in;
    out[n] = 0;
}
static int in_list(const char *list, const char *item) {   /* comma list, case-insensitive */
    const char *p = list;
    size_t n = strlen(item);
    while (p && *p) {
        const char *e = strchr(p, ',');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        while (l && *p == ' ') { p++; l--; }
        while (l && p[l - 1] == ' ') l--;
        if (l == n && !_strnicmp(p, item, n)) return 1;
        p = e ? e + 1 : NULL;
    }
    return 0;
}

static int sha256_file(const char *path, BYTE out[32], DWORD *size) {
    HCRYPTPROV prov = 0;
    HCRYPTHASH h = 0;
    static BYTE buf[1 << 16];
    DWORD got, hl = 32;
    HANDLE f;
    int ok = 0;
    *size = 0;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (CryptAcquireContextA(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(prov, CALG_SHA_256, 0, 0, &h)) {
        ok = 1;
        while (ReadFile(f, buf, sizeof(buf), &got, NULL) && got) {
            if (!CryptHashData(h, buf, got, 0)) { ok = 0; break; }
            *size += got;
        }
        if (ok) ok = CryptGetHashParam(h, HP_HASHVAL, out, &hl, 0) && hl == 32;
    }
    if (h) CryptDestroyHash(h);
    if (prov) CryptReleaseContext(prov, 0);
    CloseHandle(f);
    return ok;
}
/* SHA-256 of a module file as sc3mods_patch.ps1 Strip-Signature compares them: a PE whose Authenticode signature
 * is cut off and whose security directory and checksum are zeroed, so a signed (Steam) copy and an unsigned (GOG)
 * copy of the same build hash the same. Non-PE files hash as they are. *size = the hashed length. */
static int sha256_pe(const char *path, BYTE out[32], DWORD *size) {
    HCRYPTPROV prov = 0;
    HCRYPTHASH h = 0;
    HANDLE f;
    DWORD len, got = 0, hl = 32;
    BYTE *b;
    int ok = 0;
    *size = 0;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    len = GetFileSize(f, NULL);
    if (len == INVALID_FILE_SIZE || len > (64u << 20) || !(b = (BYTE *)malloc(len + 1))) { CloseHandle(f); return 0; }
    ok = ReadFile(f, b, len, &got, NULL) && got == len;
    CloseHandle(f);
    if (ok && len > 0x40 && b[0] == 'M' && b[1] == 'Z') {
        DWORD lf = *(DWORD *)(b + 0x3c), opt = lf + 24;
        if (lf + 24 + 0x88 <= len && !memcmp(b + lf, "PE\0\0", 4) && *(WORD *)(b + opt) == 0x10b) {
            DWORD so = *(DWORD *)(b + opt + 0x80), ss = *(DWORD *)(b + opt + 0x84);
            if (so && ss && so + ss >= len - 8 && so <= len) len = so;       /* signature at the end: cut it */
            memset(b + opt + 0x80, 0, 8);                                     /* security directory */
            memset(b + opt + 0x40, 0, 4);                                     /* checksum */
        }
    }
    if (ok) {
        ok = CryptAcquireContextA(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
             CryptCreateHash(prov, CALG_SHA_256, 0, 0, &h) && CryptHashData(h, b, len, 0) &&
             CryptGetHashParam(h, HP_HASHVAL, out, &hl, 0) && hl == 32;
    }
    if (h) CryptDestroyHash(h);
    if (prov) CryptReleaseContext(prov, 0);
    free(b);
    *size = len;
    return ok;
}
static void hex(char *out, const BYTE *b, int n) {
    static const char d[] = "0123456789ABCDEF";
    int i;
    for (i = 0; i < n; i++) { out[2 * i] = d[b[i] >> 4]; out[2 * i + 1] = d[b[i] & 15]; }
    out[2 * n] = 0;
}
static void file_version(const char *path, char *out, int cap) {
    DWORD dummy, n = GetFileVersionInfoSizeA(path, &dummy);
    VS_FIXEDFILEINFO *fi;
    UINT l;
    void *buf;
    lstrcpynA(out, "-", cap);
    if (!n || !(buf = malloc(n))) return;
    if (GetFileVersionInfoA(path, 0, n, buf) && VerQueryValueA(buf, "\\", (void **)&fi, &l) && fi)
        _snprintf(out, cap, "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS),
                  HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
    free(buf);
}

/* ------------------------------------------------------------------ game access (game thread) */
static BYTE *g_exe;
static void *vslot(void *obj, unsigned off) {
    void **vt;
    if (!obj || IsBadReadPtr(obj, 4)) return NULL;
    vt = *(void ***)obj;
    if (!vt || IsBadReadPtr(vt, off + 4)) return NULL;
    return vt[off / 4];
}
/* the loaded city: *(SC3U.exe + 0xfa86c) + 0x48, vtable SIMCITY + 0x13260 (sc3autosave / sc3undo / sc3simrun) */
static BYTE *city_get(void) {
    HMODULE simcity = GetModuleHandleA("SIMCITY.DLL");
    BYTE *app, *city;
    if (!simcity) return NULL;
    __try {
        app = *(BYTE **)(g_exe + 0xfa86c);
        if (!app) return NULL;
        city = *(BYTE **)(app + 0x48);
        if (!city || *(DWORD *)city != (DWORD)simcity + 0x13260) return NULL;
        return city;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
/* game day counter: clock = city+0x130 (vtable SIMCITY+0x13988), day = clock+0x4c (mpe1 twin.js, popslow_meter.py) */
static long city_day(BYTE *city) {
    HMODULE simcity = GetModuleHandleA("SIMCITY.DLL");
    __try {
        BYTE *clk = *(BYTE **)(city + 0x130);
        if (!clk || *(DWORD *)clk != (DWORD)simcity + 0x13988) return -1;
        return *(long *)(clk + 0x4c);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static long city_pause_depth(BYTE *city) {   /* user pause city+0x140 (memory project-sim-hotkeys) */
    __try { return *(long *)(city + 0x140); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
/* city file name (city vt+0x254 = SIMCITY 0x10007116 -> string at city+0x15c), as sc3autosave name_save */
static void city_name(BYTE *city, char *out, int cap) {
    typedef BYTE *(__fastcall *PFN_GetName)(void *, void *);
    out[0] = 0;
    __try {
        BYTE *s = ((PFN_GetName)vslot(city, 0x254))(city, NULL);
        char *b = *(char **)(s + 4), *e = *(char **)(s + 8);
        if (b && e > b && e - b < cap) { memcpy(out, b, e - b); out[e - b] = 0; }
    } __except (EXCEPTION_EXECUTE_HANDLER) { out[0] = 0; }
}
/* post a GZ message to the city (sc3resize rz_city_post: framework *(SC3U+0xFAB74) vt+0x10 -> message service
 * GZServiceD+0x14618, service vt+0x10(msg, 0)) */
static int city_post(DWORD id, DWORD arg) {
    typedef int (__fastcall *GETSVC)(void *self, void *edx, DWORD a, DWORD b, void **out);
    typedef int (__fastcall *POST)(void *self, void *edx, DWORD *msg, int now);
    HMODULE gzsvc = GetModuleHandleA("GZServiceD.dll");
    void *fw, *srv = NULL;
    DWORD msg[4];
    if (!gzsvc || !city_get()) return 0;
    __try {
        fw = *(void **)(g_exe + 0xFAB74);
        if (!fw) return 0;
        ((GETSVC)(*(DWORD **)fw)[0x10 / 4])(fw, NULL, 0x64063387, 0xC1085722, &srv);
        if (!srv || *(DWORD *)srv != (DWORD)gzsvc + 0x14618) return 0;
        msg[0] = id; msg[1] = arg; msg[2] = msg[3] = 0;
        ((POST)(*(DWORD **)srv)[0x10 / 4])(srv, NULL, msg, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}

/* the game's own Save (CLSID 0x410438DD) / Load (CLSID 0x610438A4) commands, recipe of sc3autosave game_save and
 * sc3undo game_cmd (SC3U 0x004108f3). The save is bracketed with city vt+0x21c / vt+0x220 like the menu save. */
typedef void *(__cdecl    *PFN_GNew)(unsigned);
typedef void *(__cdecl    *PFN_GDir)(void);
typedef DWORD (__fastcall *PFN_GCreate)(void *, void *, DWORD, DWORD, void **);
typedef DWORD (__fastcall *PFN_GV0)(void *, void *);
typedef DWORD (__fastcall *PFN_GV1)(void *, void *, void *);
typedef void  (__fastcall *PFN_GVarCtor)(void *);
typedef void  (__fastcall *PFN_GVarU)(void *, void *, DWORD, DWORD);
typedef void  (__fastcall *PFN_GVarB)(void *, void *, DWORD);
typedef void  (__fastcall *PFN_GVarS)(void *, void *, const char *, DWORD);
static void addarg(void *cmd, void *v) {
    ((PFN_GV0)vslot(v, 0x04))(v, NULL);
    ((PFN_GV1)vslot(cmd, 0x0c))(cmd, NULL, v);
    ((PFN_GV0)vslot(v, 0x08))(v, NULL);
}
/* exception filter: note where it happened (module+offset), then handle */
static char g_fault_where[96];
void reload_fault_diag(EXCEPTION_POINTERS *ep);   /* sc3mp_reload.c (mpreload): where every thread was */
void reload_probe(const char *when);               /* sc3mp_reload.c (mpreload): the zone developers */
void reload_window(int on);                        /* sc3mp_reload.c (mpreload): census window around the Load */
static int fault_note(EXCEPTION_POINTERS *ep) {
    MEMORY_BASIC_INFORMATION mbi;
    char path[MAX_PATH], *b;
    DWORD a = (DWORD)ep->ExceptionRecord->ExceptionAddress;
    path[0] = 0;
    if (VirtualQuery((void *)a, &mbi, sizeof(mbi)) && mbi.AllocationBase) GetModuleFileNameA((HMODULE)mbi.AllocationBase, path, sizeof(path));
    b = strrchr(path, 0x5c);
    _snprintf(g_fault_where, sizeof(g_fault_where), "%s+0x%lX (read/write %s 0x%08lX)", b ? b + 1 : "?", a - (DWORD)mbi.AllocationBase,
              ep->ExceptionRecord->NumberParameters >= 2 && ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read",
              ep->ExceptionRecord->NumberParameters >= 2 ? (DWORD)ep->ExceptionRecord->ExceptionInformation[1] : 0);
    g_fault_where[sizeof(g_fault_where) - 1] = 0;
    reload_fault_diag(ep);
    return EXCEPTION_EXECUTE_HANDLER;
}
static int game_cmd(int is_load, const char *path) {
    PFN_GNew gnew = (PFN_GNew)(g_exe + 0xB4890);
    PFN_GDir gdir = (PFN_GDir)(g_exe + 0x84573);
    BYTE *city = city_get();
    PFN_GV0 lock_up = NULL, lock_dn = NULL;
    void *dir, *cmd = NULL, *v;
    DWORD ok = 0;
    int locked = 0;
    if (!is_load && city) { lock_up = (PFN_GV0)vslot(city, 0x21c); lock_dn = (PFN_GV0)vslot(city, 0x220); }
    __try {
        dir = gdir();
        if (!dir) return 0;
        if (!(((PFN_GCreate)vslot(dir, 0x0c))(dir, NULL, is_load ? 0x610438A4 : 0x410438DD, 0x006856F7, &cmd) & 0xff) || !cmd)
            return 0;
        if (lock_up) { lock_up(city, NULL); locked = 1; }
        if (is_load) {
            v = gnew(0x28); ((PFN_GVarU)(g_exe + 0x6F260))(v, NULL, 0x83172AD7, 3); addarg(cmd, v);
            v = gnew(0x28); ((PFN_GVarB)(g_exe + 0x6F33F))(v, NULL, 0);            addarg(cmd, v);
        }
        v = gnew(0x28);
        ((PFN_GVarCtor)(g_exe + 0x6ECC0))(v);
        ((PFN_GVarS)(g_exe + 0x6F896))(v, NULL, path, (DWORD)strlen(path));
        addarg(cmd, v);
        ok = ((PFN_GV0)vslot(cmd, 0x2c))(cmd, NULL) & 0xff;
        ((PFN_GV0)vslot(cmd, 0x08))(cmd, NULL);
    } __except (fault_note(GetExceptionInformation())) {
        mp_log("%s threw 0x%08lX at %s", is_load ? "LOAD" : "SAVE", GetExceptionCode(), g_fault_where);
        ok = 0;
    }
    if (locked) { __try { lock_dn(city, NULL); } __except (EXCEPTION_EXECUTE_HANDLER) { } }
    return (int)ok;
}

/* <exe dir>\..\Cities\Multiplayer (created) */
static void mp_cities_dir(char *out, int cap) {
    char *s;
    GetModuleFileNameA(NULL, out, cap);
    if ((s = strrchr(out, '\\')) != NULL) *s = 0;
    if ((s = strrchr(out, '\\')) != NULL) *s = 0;
    lstrcatA(out, "\\Cities");
    CreateDirectoryA(out, NULL);
    lstrcatA(out, "\\Multiplayer");
    CreateDirectoryA(out, NULL);
}
/* "<city base name>" from a path, without ".sc3" and without an earlier " (mp ...)" */
static void city_base(const char *path, char *out, int cap) {
    const char *b = strrchr(path, '\\');
    char *p;
    b = b ? b + 1 : path;
    if (!*b) b = "Untitled";
    lstrcpynA(out, b, cap);
    if ((p = strrchr(out, '.')) != NULL && !_stricmp(p, ".sc3")) *p = 0;
    if ((p = strstr(out, " (mp ")) != NULL) *p = 0;
    if ((p = strstr(out, " (auto")) != NULL) *p = 0;
    if (!out[0]) lstrcpynA(out, "Untitled", cap);
}

/* ------------------------------------------------------------------ manifest */
static const char *const k_wrappers[] = { "DDRAW.DLL", "DXGI.DLL", "D3D8.DLL", "D3D9.DLL", "DINPUT.DLL", "DINPUT8.DLL",
                                          "WINMM.DLL", "DSOUND.DLL", NULL };
/* environment names that are machine, test-harness or log settings, never sim state */
static const char *const k_env_skip[] = { "SC3MODS_DIR", "SC3MODS_LIST", "SC3MODS_MULTI", "SC3MODS_LANG", "SC3MODS_ANYLOAD",
                                          "SC3MODS_OFF", "SC3MODS_LANGTABLES", "SC3_PID", "SC3_SESSION", "SC3RESIZE_WINMEM",
                                          /* mpforce: the force mode at start (a tool state, carried by each net record) and
                                             the bridge window's test answer (record time only: the record carries the type) */
                                          "SC3NETMOD_FORCESPAN", "SC3NETMOD_BRIDGEPICK_AUTO",
                                          "SC3RESIZE_ARMWAIT",   /* a time limit: SC3RESIZE_ARMED_* says what came of it */ NULL };
static int env_skipped(const char *name) {
    int i;
    char up[128];
    lstrcpynA(up, name, sizeof(up));
    CharUpperA(up);
    if (!strncmp(up, "SC3MP", 5)) return 1;
    for (i = 0; k_env_skip[i]; i++) if (!strcmp(up, k_env_skip[i])) return 1;
    if (strstr(up, "_LOG") || strstr(up, "DIAG") || strstr(up, "TRACE") || strstr(up, "DUMP")) return 1;
    if (!strncmp(up, "SC3AUTOSAVE_", 12)) return 1;   /* when to save, not what the sim does */
    return in_list(g_ignore_env, name);
}

typedef struct mf_t { char *buf; int len, cap; } mf_t;
static void mf_add(mf_t *m, const char *fmt, ...) {
    char line[1200];
    int n;
    va_list ap;
    va_start(ap, fmt);
    n = _vsnprintf(line, sizeof(line) - 2, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    line[n++] = '\n'; line[n] = 0;
    if (m->len + n + 1 > m->cap) {
        int c = m->cap ? m->cap * 2 : 8192;
        char *b;
        while (c < m->len + n + 1) c *= 2;
        if (!(b = (char *)realloc(m->buf, c))) return;
        m->buf = b; m->cap = c;
    }
    memcpy(m->buf + m->len, line, n + 1);
    m->len += n;
}

static int same_dir(const char *path, const char *dir) {
    const char *s = strrchr(path, '\\');
    size_t n = s ? (size_t)(s - path) : 0;
    return n && n == strlen(dir) && !_strnicmp(path, dir, n);
}

/* the manifest text (caller frees). Logs what it took. */
static char *manifest_build(int *out_len) {
    mf_t m = { 0 };
    char exedir[MAX_PATH], *s, path[MAX_PATH], name[MAX_PATH], shahex[65], ver[48];
    BYTE sha[32];
    DWORD size, t0 = GetTickCount();
    HANDLE snap;
    MODULEENTRY32 me;
    int files = 0, envs = 0, inis = 0, i;
    GetModuleFileNameA(NULL, exedir, sizeof(exedir));
    lstrcpynA(path, exedir, sizeof(path));
    if ((s = strrchr(exedir, '\\')) != NULL) *s = 0;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    me.dwSize = sizeof(me);
    if (snap != INVALID_HANDLE_VALUE && Module32First(snap, &me)) {
        do {
            int skip = 0;
            lstrcpynA(path, me.szExePath, sizeof(path));
            if (!same_dir(path, exedir) && !same_dir(path, g_mp_dir)) continue;
            lstrcpynA(name, me.szModule, sizeof(name));
            CharUpperA(name);
            for (i = 0; k_wrappers[i]; i++) if (!strcmp(name, k_wrappers[i])) skip = 1;
            if (skip || in_list(g_ignore_files, name)) continue;
            if (!sha256_pe(path, sha, &size)) { mf_add(&m, "file %s=unreadable", name); continue; }
            hex(shahex, sha, 32);
            file_version(path, ver, sizeof(ver));
            mf_add(&m, "file %s=%s %lu %s", name, shahex, size, ver);
            files++;
        } while (Module32Next(snap, &me));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    {   /* PACKCHECK (stream spbridge2, 2026-12-07): the installed netpack packages. sc3netmod reads every
         * <root>\mods\netmod\tables\*.txt, one per package (sc3netmod.c table_load, root = the parent of the exe's
         * folder, as g_root there): its variants, their bases and the per-block lines (spb, avl, ramp ...). A package
         * one PC lacks writes variant ids there and not on the other, and the state hash reads the in-memory ids
         * (mphash direct network tiles), so the session stayed joined and mismatched (verify/spbridge/RESULTS.md,
         * round 2). Each table becomes a "file NETPACK <NAME>" key, compared like a module (same refusal texts).
         * SC3MP_PACKCHECK=0 leaves them out; [mp] ignore_files= takes "NETPACK <NAME>" too. */
        char v[8], root[MAX_PATH], pat[MAX_PATH], fp[MAX_PATH], up[MAX_PATH + 16];
        WIN32_FIND_DATAA fd;
        HANDLE fh;
        int packs = 0;
        lstrcpynA(root, exedir, sizeof(root));
        if ((s = strrchr(root, '\\')) != NULL) *s = 0;
        if (!(GetEnvironmentVariableA("SC3MP_PACKCHECK", v, sizeof(v)) && v[0] == '0')) {
            _snprintf(pat, sizeof(pat), "%s\\mods\\netmod\\tables\\*.txt", root);
            pat[sizeof(pat) - 1] = 0;
            fh = FindFirstFileA(pat, &fd);
            if (fh != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                    _snprintf(up, sizeof(up), "NETPACK %s", fd.cFileName);
                    up[sizeof(up) - 1] = 0;
                    CharUpperA(up);
                    if (in_list(g_ignore_files, up)) continue;
                    _snprintf(fp, sizeof(fp), "%s\\mods\\netmod\\tables\\%s", root, fd.cFileName);
                    fp[sizeof(fp) - 1] = 0;
                    if (!sha256_file(fp, sha, &size)) { mf_add(&m, "file %s=unreadable", up); continue; }
                    hex(shahex, sha, 32);
                    mf_add(&m, "file %s=%s %lu -", up, shahex, size);
                    packs++;
                } while (FindNextFileA(fh, &fd));
                FindClose(fh);
            }
            mp_log("MANIFEST> %d netpack table(s)", packs);
        }
    }
    {   char *env = GetEnvironmentStringsA(), *e;
        for (e = env; e && *e; e += strlen(e) + 1) {
            char k[128];
            const char *eq = strchr(e + 1, '=');
            if (!eq || _strnicmp(e, "SC3", 3)) continue;
            lstrcpynA(k, e, (int)(eq - e + 1 < (int)sizeof(k) ? eq - e + 1 : sizeof(k)));
            if (env_skipped(k)) continue;
            CharUpperA(k);
            mf_add(&m, "env %s=%s", k, eq + 1);
            envs++;
        }
        if (env) FreeEnvironmentStringsA(env);
    }
    {   /* MPFORCE (stream mpforce 2026-12-09): which forced-span blocks sc3netmod armed on this PC (an install can turn one
         * off at start: a slot or site with other bytes, a start-up order race as in ftberlin). A forced drag replays the
         * same only where the same blocks run, so it is compared like an env switch. */
        typedef int (__cdecl *CAPF)(void);
        HMODULE nm = GetModuleHandleA("sc3netmod.dll");
        CAPF cf = nm ? (CAPF)GetProcAddress(nm, "sc3_force_span_caps") : NULL;
        if (cf) { mf_add(&m, "env SC3NETMOD_FORCESPAN_ARMED=%08X", (unsigned)cf()); envs++; }
    }
    {   const char *p = g_compare_ini;
        while (p && *p) {
            char file[64], ip[MAX_PATH], secs[4096], *sec;
            const char *e = strchr(p, ',');
            int l = e ? (int)(e - p) : (int)strlen(p);
            while (l && *p == ' ') { p++; l--; }
            if (l > 0 && l < (int)sizeof(file)) {
                memcpy(file, p, l); file[l] = 0;
                while (l && file[l - 1] == ' ') file[--l] = 0;
                _snprintf(ip, sizeof(ip), "%s\\%s", g_mp_dir, file);
                if (GetFileAttributesA(ip) != INVALID_FILE_ATTRIBUTES && GetPrivateProfileSectionNamesA(secs, sizeof(secs), ip)) {
                    for (sec = secs; *sec; sec += strlen(sec) + 1) {
                        char keys[8192], *kv;
                        if (!GetPrivateProfileSectionA(sec, keys, sizeof(keys), ip)) continue;
                        for (kv = keys; *kv; kv += strlen(kv) + 1) {
                            char key[300];
                            const char *eq = strchr(kv, '=');
                            if (!eq || *kv == ';') continue;
                            _snprintf(key, sizeof(key), "%s/%s/%.*s", file, sec, (int)(eq - kv), kv);
                            key[sizeof(key) - 1] = 0;
                            CharLowerA(key);
                            if (in_list(g_ignore_ini, key)) continue;
                            mf_add(&m, "ini %s=%s", key, eq + 1);
                            inis++;
                        }
                    }
                }
            }
            p = e ? e + 1 : NULL;
        }
    }
    {   /* STYLESETS: the added building styles (sc3netmod_stylesets.c) */
        typedef int (__cdecl *SIGF)(DWORD *, DWORD *, int);
        typedef int (__cdecl *INFF)(int, void *, int, const char *);
        HMODULE nm = GetModuleHandleA("sc3netmod.dll");
        SIGF sig = nm ? (SIGF)GetProcAddress(nm, "sc3netmod_styles_signature") : NULL;
        INFF inf = nm ? (INFF)GetProcAddress(nm, "sc3netmod_styles_info") : NULL;
        char v[8];
        if (sig && inf && !(GetEnvironmentVariableA("SC3MP_STYLECHECK", v, sizeof(v)) && v[0] == '0')) {
            DWORD keys[32], hs[32];
            struct { DWORD key; int stock, def, ticked, n[6], nmissing; char name[64], file[64], icon[MAX_PATH], author[64], desc[160]; } in;
            int ns = sig(keys, hs, 32), k;
            for (k = 0; k < ns; k++) {
                if (!inf(3 + k, &in, sizeof(in), "en")) continue;
                mf_add(&m, "style %s=%08lX %08lX %s", in.file, keys[k], hs[k], in.name);
            }
            mp_log("MANIFEST> %d added building style(s)", ns);
        }
    }
    {   /* TREEMIX (task treemix 2026-12-17): a PC without TREEMIX or the tree_mix package plants other tree ids */
        typedef int (__cdecl *TAF)(void);
        HMODULE nm = GetModuleHandleA("sc3netmod.dll");
        TAF ta = nm ? (TAF)GetProcAddress(nm, "sc3netmod_trees_active") : NULL;
        mf_add(&m, "env SC3NETMOD_TREEMIX_ACTIVE=%d", ta ? ta() : 0);
    }
    {   /* ARMWAIT: the sim blocks of sc3resize as they really ended (they wait for the game's DLLs in their own threads) */
        typedef int (__cdecl *AMF)(int, char *, int);
        HMODULE rm = GetModuleHandleA("sc3resize.dll");
        AMF am = rm ? (AMF)GetProcAddress(rm, "sc3resize_armed") : NULL;
        char an[32];
        int k, st;
        for (k = 0; am && (st = am(k, an, sizeof(an))) >= 0; k++) {
            char ek[64];
            _snprintf(ek, sizeof(ek), "SC3RESIZE_ARMED_%s", an);
            ek[sizeof(ek) - 1] = 0;
            if (in_list(g_ignore_env, ek)) continue;   /* [mp] ignore_env= (tests) */
            if (st == 2) mf_add(&m, "env SC3RESIZE_ARMED_%s=starting", an);
            else mf_add(&m, "env SC3RESIZE_ARMED_%s=%d", an, st);
            envs++;
        }
    }
    mp_log("MANIFEST> %d files, %d env switches, %d ini keys, %d bytes, %lu ms", files, envs, inis, m.len, GetTickCount() - t0);
    *out_len = m.len;
    if (!m.buf) { m.buf = (char *)malloc(1); m.buf[0] = 0; }
    return m.buf;
}

/* find "kind key=" in a manifest; returns a pointer to the value (to end of line) or NULL */
static const char *mf_find(const char *mf, const char *kind_key, int *vlen) {
    size_t n = strlen(kind_key);
    const char *p = mf;
    while (p && *p) {
        const char *e = strchr(p, '\n');
        if (!strncmp(p, kind_key, n) && p[n] == '=') {
            *vlen = (int)((e ? e : p + strlen(p)) - (p + n + 1));
            return p + n + 1;
        }
        p = e ? e + 1 : NULL;
    }
    return NULL;
}
/* "file NAME=sha size ver" -> "<ver>, SHA-256 1A2B3C4D" (language-neutral) */
static void file_desc(char *out, int cap, const char *v, int vl) {
    char tmp[200], *sp1, *sp2;
    int l = vl < (int)sizeof(tmp) - 1 ? vl : (int)sizeof(tmp) - 1;
    memcpy(tmp, v, l); tmp[l] = 0;
    sp1 = strchr(tmp, ' ');
    sp2 = sp1 ? strchr(sp1 + 1, ' ') : NULL;
    if (sp1 && sp2 && strcmp(sp2 + 1, "-")) _snprintf(out, cap, "%s, SHA-256 %.8s", sp2 + 1, tmp);
    else _snprintf(out, cap, "SHA-256 %.8s", tmp);
    out[cap - 1] = 0;
}
static void field(char *out, int cap, const char *v, int vl) {   /* a value for a tab-separated REJECT line */
    int i, n = vl < cap - 1 ? vl : cap - 1;
    for (i = 0; i < n; i++) out[i] = (v[i] == '\t' || v[i] == '\n' || v[i] == '\r') ? ' ' : v[i];
    out[n] = 0;
}

/* REJECT payload (protocol v1). The host builds it, each side formats it in its own language (reject_text):
 *   line 1  "proto\t<guest>\t<host>" | "started" | "full\t<max>" | "mismatch\t<differences>"
 *   then, for mismatch, up to 4 item lines:
 *   "fdiff\t<FILE>\t<host desc>\t<guest desc>"  "fhost\t<FILE>"  "fyou\t<FILE>"
 *   "swait\t<host|you>\t<SWITCH>"  that PC's mods are still starting (ARMWAIT): try again
 *   "sdiff\t<SWITCH>\t<host>\t<guest>"          "shost\t<SWITCH>\t<host>"  "syou\t<SWITCH>\t<guest>"
 * Returns the number of differences (0 = same mod set, `out` empty). */
static int manifest_compare(const char *host, const char *guest, char *out, int cap) {
    int diffs = 0, shown = 0, pass, n;
    char items[1600];
    items[0] = 0;
    for (pass = 0; pass < 2; pass++) {
        const char *a = pass ? guest : host, *b = pass ? host : guest, *p = a;
        while (p && *p) {
            const char *e = strchr(p, '\n'), *eq = strchr(p, '=');
            char key[300], line[600], d1[100], d2[100], v1[100], v2[100];
            const char *bv, *name;
            int kl, al, bl = 0, is_file, is_style;
            if (!e) e = p + strlen(p);
            if (!eq || eq > e) { p = *e ? e + 1 : NULL; continue; }
            kl = (int)(eq - p);
            if (kl >= (int)sizeof(key)) kl = (int)sizeof(key) - 1;
            memcpy(key, p, kl); key[kl] = 0;
            al = (int)(e - eq - 1);
            is_file = !strncmp(key, "file ", 5);
            is_style = !strncmp(key, "style ", 6);                /* STYLESETS */
            name = key + (is_file ? 5 : is_style ? 6 : 4);        /* "file " / "style " / "env " / "ini " */
            bv = mf_find(b, key, &bl);
            line[0] = 0;
            if (!bv) {
                field(v1, sizeof(v1), eq + 1, al > 60 ? 60 : al);
                if (is_file) _snprintf(line, sizeof(line), "%s\t%s", pass ? "fyou" : "fhost", name);
                else if (is_style) _snprintf(line, sizeof(line), "%s\t%s", pass ? "yyou" : "yhost", name);
                else _snprintf(line, sizeof(line), "%s\t%s\t%s", pass ? "syou" : "shost", name, v1);
            } else if (!pass && !strncmp(key, "env SC3RESIZE_ARMED_", 20) &&
                       ((al == 8 && !strncmp(eq + 1, "starting", 8)) || (bl == 8 && !strncmp(bv, "starting", 8)))) {
                /* not settled yet: neither equal nor different. One line per PC is enough */
                const char *who = al == 8 && !strncmp(eq + 1, "starting", 8) ? "host" : "you";
                _snprintf(line, sizeof(line), "swait\t%s\t%s", who, name);
                if (strstr(items, who[0] == 'h' ? "swait\thost" : "swait\tyou")) { mp_log("MISMATCH> %s", line); line[0] = 0; }
            } else if (!pass && (al != bl || strncmp(eq + 1, bv, al))) {
                if (is_style) {
                    _snprintf(line, sizeof(line), "ydiff\t%s", name);
                } else if (is_file) {
                    file_desc(d1, sizeof(d1), eq + 1, al);
                    file_desc(d2, sizeof(d2), bv, bl);
                    _snprintf(line, sizeof(line), "fdiff\t%s\t%s\t%s", name, d1, d2);
                } else {
                    field(v1, sizeof(v1), eq + 1, al > 40 ? 40 : al);
                    field(v2, sizeof(v2), bv, bl > 40 ? 40 : bl);
                    _snprintf(line, sizeof(line), "sdiff\t%s\t%s\t%s", name, v1, v2);
                }
            }
            line[sizeof(line) - 1] = 0;
            if (line[0]) {
                diffs++;
                mp_log("MISMATCH> %s", line);
                if (shown < 4 && strlen(items) + strlen(line) + 2 < sizeof(items)) {
                    lstrcatA(items, line);
                    lstrcatA(items, "\n");
                    shown++;
                }
            }
            p = *e ? e + 1 : NULL;
        }
    }
    out[0] = 0;
    if (!diffs) return 0;
    n = _snprintf(out, cap - 1, "mismatch\t%d\n%s", diffs, items);
    if (n < 0) out[cap - 1] = 0;
    return diffs;
}

/* REJECT payload -> readable text, in the game's language (loc = 1) or English (loc = 0) */
#define RT(key, s_es, s_en) (loc ? TRL(key, s_es, s_en) : (s_en))
static void reject_text(const char *payload, int loc, char *out, int cap) {
    char buf[2048], *line, *next, *f[4];
    int first = 1, shown = 0, total = 0, len = 0;
    out[0] = 0;
    lstrcpynA(buf, payload, sizeof(buf));
    for (line = buf; line && *line; line = next) {
        char piece[600];
        int k;
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        for (k = 0; k < 4; k++) f[k] = "";
        f[0] = line;
        for (k = 1; k < 4; k++) { char *t = strchr(f[k - 1], '\t'); if (!t) break; *t = 0; f[k] = t + 1; }
        piece[0] = 0;
        if (first) {
            first = 0;
            if (!strcmp(f[0], "proto"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_proto"), "versi\xf3n de protocolo %d, el anfitri\xf3n usa la %d: usen el mismo sc3mp.dll",
                          "protocol version %d, the host runs version %d: use the same sc3mp.dll"), atoi(f[1]), atoi(f[2]));
            else if (!strcmp(f[0], "started"))
                _snprintf(piece, sizeof(piece), "%s", RT(SC3KEY("mp.rj_started"), "la partida ya empez\xf3 y el anfitri\xf3n no acepta jugadores nuevos (rejoin=0 en sc3mp.ini)",
                          "the session has already started and the host does not take new players (rejoin=0 in sc3mp.ini)"));
            else if (!strcmp(f[0], "full"))
            {   /* mpchat: "1 jugador / 1 player" (the count is the host's max players, set in sc3mp.ini) */
                int nf = atoi(f[1]);
                if (nf == 1) _snprintf(piece, sizeof(piece), "%s", RT(SC3KEY("mp.rj_full1"), "la partida est\xe1 llena (1 jugador)", "the session is full (1 player)"));
                else _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_full"), "la partida est\xe1 llena (%d jugadores)", "the session is full (%d players)"), nf);
            }
            else if (!strcmp(f[0], "mismatch")) { total = atoi(f[1]); continue; }
            else _snprintf(piece, sizeof(piece), "%s", f[0]);   /* a reason this build does not know: as it came */
        } else {
            shown++;
            if (!strcmp(f[0], "fdiff"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_fdiff"), "%s no es igual al del anfitri\xf3n (anfitri\xf3n %s, el tuyo %s)",
                          "%s differs from the host's (host %s, yours %s)"), f[1], f[2], f[3]);
            else if (!strcmp(f[0], "fhost"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_fhost"), "%s: el anfitri\xf3n lo tiene cargado, t\xfa no", "%s: the host has it loaded, you do not"), f[1]);
            else if (!strcmp(f[0], "fyou"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_fyou"), "%s: t\xfa lo tienes cargado, el anfitri\xf3n no", "%s: you have it loaded, the host does not"), f[1]);
            else if (!strcmp(f[0], "sdiff"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_sdiff"), "opci\xf3n %s distinta (anfitri\xf3n %s, la tuya %s)", "switch %s differs (host %s, yours %s)"), f[1], f[2], f[3]);
            else if (!strcmp(f[0], "swait"))
                _snprintf(piece, sizeof(piece), "%s", !strcmp(f[1], "host")
                          ? RT(SC3KEY("mp.rj_waithost"), "el juego del anfitri\xf3n todav\xed" "a est\xe1 arrancando, prueba de nuevo en unos segundos", "the host's game is still starting, try again in a few seconds")
                          : RT(SC3KEY("mp.rj_waityou"), "tu juego todav\xed" "a est\xe1 arrancando, prueba de nuevo en unos segundos", "your game is still starting, try again in a few seconds"));
            else if (!strcmp(f[0], "shost"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_shost"), "opci\xf3n %s: el anfitri\xf3n tiene %s, t\xfa no la tienes", "switch %s: the host has %s, you do not set it"), f[1], f[2]);
            else if (!strcmp(f[0], "yhost"))   /* STYLESETS: mods\styles\<file> */
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_yhost"), "estilo de edificios %s: el anfitri\xf3n lo tiene instalado, t\xfa no", "building style %s: the host has it installed, you do not"), f[1]);
            else if (!strcmp(f[0], "yyou"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_yyou"), "estilo de edificios %s: t\xfa lo tienes instalado, el anfitri\xf3n no", "building style %s: you have it installed, the host does not"), f[1]);
            else if (!strcmp(f[0], "ydiff"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_ydiff"), "estilo de edificios %s: no tiene los mismos edificios que el del anfitri\xf3n", "building style %s: its buildings differ from the host's"), f[1]);
            else if (!strcmp(f[0], "syou"))
                _snprintf(piece, sizeof(piece), RT(SC3KEY("mp.rj_syou"), "opci\xf3n %s: la tuya es %s, el anfitri\xf3n no la tiene", "switch %s: yours is %s, the host does not set it"), f[1], f[2]);
            else _snprintf(piece, sizeof(piece), "%s", f[0]);
        }
        piece[sizeof(piece) - 1] = 0;
        if (len + (int)strlen(piece) + 3 < cap) {
            if (len) { lstrcatA(out, "; "); len += 2; }
            lstrcatA(out, piece);
            len += (int)strlen(piece);
        }
    }
    if (total > shown) {
        char more[120];
        _snprintf(more, sizeof(more), RT(SC3KEY("mp.rj_more"), "y %d m\xe1s (ver sc3mp.log en el PC del anfitri\xf3n)", "and %d more (see sc3mp.log on the host)"), total - shown);
        more[sizeof(more) - 1] = 0;
        if (len + (int)strlen(more) + 3 < cap) { lstrcatA(out, "; "); lstrcatA(out, more); }
    }
}
#undef RT

/* ------------------------------------------------------------------ players */
static player_t *pl_by_conn(int conn) {
    int i;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host && g_pl[i].conn == conn) return &g_pl[i];
    return NULL;
}
static player_t *pl_by_id(int id) {
    int i;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].id == id) return &g_pl[i];
    return NULL;
}
static int pl_count(int guests_only) {
    int i, n = 0;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && (!guests_only || !g_pl[i].is_host)) n++;
    return n;
}
static void pl_public(const player_t *p, mp_player_t *o) {
    o->id = p->id;
    lstrcpynA(o->name, p->name, sizeof(o->name));
    o->ping_ms = p->is_host ? 0 : p->ping;
    o->ready = p->ready;
    o->is_host = p->is_host;
    o->hold = p->hold;
}
static player_t *pl_add(int id, int conn, const char *name, int is_host) {
    int i;
    for (i = 0; i < MP_MAX_PLAYERS; i++) {
        if (!g_pl[i].used) {
            player_t *p = &g_pl[i];
            memset(p, 0, sizeof(*p));
            p->used = 1; p->id = id; p->conn = conn; p->is_host = is_host; p->ping = -1;
            lstrcpynA(p->name, name, sizeof(p->name));
            g_status_dirty = 1;
            return p;
        }
    }
    return NULL;
}
static void pl_remove(player_t *p, const char *why) {
    mp_player_t o;
    pl_public(p, &o);
    if (g_role == 1 && !p->is_host) {   /* mprejoin: keep the id for a mayor who comes back under the same name */
        int i, slot = -1;
        for (i = 0; i < 16; i++) if (g_gone[i].used && !lstrcmpiA(g_gone[i].name, p->name)) slot = i;
        for (i = 0; i < 16 && slot < 0; i++) if (!g_gone[i].used) slot = i;
        if (slot < 0) slot = p->id % 16;
        g_gone[slot].used = 1; g_gone[slot].id = p->id;
        lstrcpynA(g_gone[slot].name, p->name, MP_NAME_MAX);
    }
    p->used = 0;
    g_status_dirty = 1;
    mp_log("PLAYER> %d \"%s\" left: %s", o.id, o.name, why);
    ev(MP_EV_PLAYER_LEFT, &o);
}

static void holds_broadcast(void);
/* ------------------------------------------------------------------ holding dialogs (stream mpmodal, sc3mp_hold.c)
 * MP_DESIGN.md "everyone waits": a mayor's modal window holds that PC's sim, so every peer waits at the next turn
 * boundary (sc3mp_turn.c can_go) until it closes. Each PC reports its own holding dialog (mp_hold_local), the host keeps
 * every mayor's in player_t.hold and sends the whole list to all (MPF_HOLD) when it changes and with every PLAYERS. */
const char *mp_hold_name(int kind) {
    switch (kind) {
    case MP_HOLD_WINDOW:   return TRL(SC3KEY("mp.hold_window"), "una ventana", "a window");
    case MP_HOLD_BUDGET:   return TRL(SC3KEY("mp.hold_budget"), "Presupuesto", "Budget");
    case MP_HOLD_PREFS:    return TRL(SC3KEY("mp.hold_prefs"), "Preferencias", "Preferences");
    case MP_HOLD_QUERY:    return TRL(SC3KEY("mp.hold_query"), "Consulta", "Query");
    case MP_HOLD_LIST:     return TRL(SC3KEY("mp.hold_list"), "Edificios destacados / Recompensas", "Landmarks / Rewards");
    case MP_HOLD_GAMEOVER: return TRL(SC3KEY("mp.hold_gameover"), "\xa1Quedas despedido!", "You're fired!");
    }
    return "";
}
/* one player's hold changed (any role): the row, and one line in the chat and the ticker */
static void hold_set(player_t *p, int kind) {
    int old = p->hold;
    DWORD held;
    if (kind < 0 || kind > MP_HOLD_MAX) kind = MP_HOLD_WINDOW;
    if (old == kind) return;
    held = GetTickCount() - p->hold_t;
    p->hold = kind;
    p->hold_t = GetTickCount();
    g_status_dirty = 1;
    mp_log("HOLD> player %d \"%s\": %s -> %s", p->id, p->name, mp_hold_name_en(old), mp_hold_name_en(kind));
    if (g_state != MP_RUNNING && g_state != MP_RESYNC && g_state != MP_TRANSFER) return;
    {   /* the line in the game's language; the log keeps the English names (sc3mp.log reads the same on every PC) */
        char loc[400], en[400];
        loc[0] = en[0] = 0;
        if (kind == MP_HOLD_GAMEOVER) {
            if (p->id == g_my_id && g_role == 1) {   /* mpgameover: the host's pick is the session's */
                _snprintf(en, sizeof(en) - 1, "You were fired for debt: your pick (Load / New / Quit) is for the whole session");
                _snprintf(loc, sizeof(loc) - 1, "%s", TRL(SC3KEY("mp.go_fired_host"), "Te despidieron por las deudas: lo que elijas (Cargar, Nueva o Salir) vale para toda la partida",
                                                          "You were fired for debt: your pick (Load / New / Quit) is for the whole session"));
            } else if (p->id == g_my_id) {
                _snprintf(en, sizeof(en) - 1, "You were fired for debt: the host picks for everyone, wait for the host");
                _snprintf(loc, sizeof(loc) - 1, "%s", TRL(SC3KEY("mp.go_fired_guest"), "Te despidieron por las deudas: el anfitri\xf3n elige por todos. Esperando al anfitri\xf3n",
                                                          "You were fired for debt: the host picks for everyone, wait for the host"));
            } else {
                _snprintf(en, sizeof(en) - 1, "%s: You're fired! (the city is in debt)", p->name);
                _snprintf(loc, sizeof(loc) - 1, TRL(SC3KEY("mp.hold_fired"), "%s: \xa1Quedas despedido! (la ciudad est\xe1 en deuda)",
                                                    "%s: You're fired! (the city is in debt)"), p->name);
            }
        } else if (kind) {
            if (p->id == g_my_id) {
                _snprintf(en, sizeof(en) - 1, "The others wait while you have %s open", mp_hold_name_en(kind));
                _snprintf(loc, sizeof(loc) - 1, TRL(SC3KEY("mp.hold_me"), "Los dem\xe1s esperan mientras tienes %s abierto",
                                                    "The others wait while you have %s open"), mp_hold_name(kind));
            } else {
                _snprintf(en, sizeof(en) - 1, "%s: %s (everyone waits)", p->name, mp_hold_name_en(kind));
                _snprintf(loc, sizeof(loc) - 1, TRL(SC3KEY("mp.hold_on"), "%s: %s (todos esperan)", "%s: %s (everyone waits)"), p->name, mp_hold_name(kind));
            }
        } else if (p->id != g_my_id && held >= 2000 && old != MP_HOLD_GAMEOVER) {   /* a fired mayor's pick leaves: its own line */
            _snprintf(en, sizeof(en) - 1, "%s closed %s: the session goes on", p->name, mp_hold_name_en(old));
            _snprintf(loc, sizeof(loc) - 1, TRL(SC3KEY("mp.hold_off"), "%s cerr\xf3 %s: la partida sigue", "%s closed %s: the session goes on"),
                      p->name, mp_hold_name(old));
        }
        en[sizeof(en) - 1] = loc[sizeof(loc) - 1] = 0;
        if (en[0]) notice2(loc, en);
    }
}
/* host: the whole list to every guest */
static void holds_broadcast(void) {
    BYTE buf[4 + MP_MAX_PLAYERS * 8];
    int i, n = 0;
    if (g_role != 1) return;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].hold) {
        put32(buf + 4 + 8 * n, (DWORD)g_pl[i].id); put32(buf + 8 + 8 * n, (DWORD)g_pl[i].hold); n++;
    }
    put32(buf, (DWORD)n);
    for (i = 0; i < MP_MAX_PLAYERS; i++)
        if (g_pl[i].used && !g_pl[i].is_host) net_send(g_pl[i].conn, MPF_HOLD, buf, 4 + 8 * n, NULL, 0);
}
/* guest: the host's list */
static void holds_apply(const BYTE *d, DWORD len) {
    int i, j, n, k[MP_MAX_PLAYERS];
    if (len < 4) return;
    n = (int)get32(d);
    if (n < 0 || n > MP_MAX_PLAYERS || len < 4 + 8 * (DWORD)n) return;
    for (i = 0; i < MP_MAX_PLAYERS; i++) {
        k[i] = 0;
        if (!g_pl[i].used) continue;
        for (j = 0; j < n; j++) if ((int)get32(d + 4 + 8 * j) == g_pl[i].id) k[i] = (int)get32(d + 8 + 8 * j);
        /* my own row: what is open here wins. The host's list can trail my MPF_HOLD (mpgameover: the session closed my
           fired window, the host's list sent before it heard that marked me fired again for the whole transfer) */
        if (g_pl[i].id == g_my_id) k[i] = hold_local_kind();
    }
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used) hold_set(&g_pl[i], k[i]);
}
/* sc3mp_hold.c: this PC's holding dialog changed (game thread) */
void mp_hold_local(int kind) {
    player_t *me = g_my_id >= 0 ? pl_by_id(g_my_id) : NULL;
    if (g_role == 0 || !me) return;
    hold_set(me, kind);
    if (g_role == 1) holds_broadcast();
    else if (g_host_conn >= 0) { BYTE b[4]; put32(b, (DWORD)kind); net_send(g_host_conn, MPF_HOLD, b, 4, NULL, 0); }
}
/* host: PLAYERS to every guest */
static void players_broadcast(void) {
    BYTE buf[4 + MP_MAX_PLAYERS * 40];
    int i, n = 0;
    BYTE *q = buf + 4;
    for (i = 0; i < MP_MAX_PLAYERS; i++) {
        player_t *p = &g_pl[i];
        int ping;
        if (!p->used) continue;
        if (!p->is_host) p->ping = net_rtt(p->conn);
        ping = p->is_host ? 0 : p->ping;
        put32(q, (DWORD)p->id);
        q[4] = (BYTE)p->ready; q[5] = (BYTE)p->is_host;
        {   unsigned v = ping < 0 ? 0xFFFFu : ping > 0xFFFE ? 0xFFFEu : (unsigned)ping;
            q[6] = (BYTE)v; q[7] = (BYTE)(v >> 8); }
        memset(q + 8, 0, 32);
        lstrcpynA((char *)q + 8, p->name, 32);
        q += 40; n++;
    }
    put32(buf, (DWORD)n);
    for (i = 0; i < MP_MAX_PLAYERS; i++)
        if (g_pl[i].used && !g_pl[i].is_host) net_send(g_pl[i].conn, MPF_PLAYERS, buf, (DWORD)(q - buf), NULL, 0);
    g_last_players = GetTickCount();
    holds_broadcast();
}

/* guest: replace the table from PLAYERS, events for the differences */
static void players_apply(const BYTE *d, DWORD len) {
    player_t nw[MP_MAX_PLAYERS];
    DWORD n, i;
    int j;
    if (len < 4) return;
    n = get32(d);
    if (n > MP_MAX_PLAYERS || len < 4 + n * 40) return;
    memset(nw, 0, sizeof(nw));
    for (i = 0; i < n; i++) {
        const BYTE *q = d + 4 + i * 40;
        int ping = q[6] | (q[7] << 8);
        nw[i].used = 1; nw[i].id = (int)get32(q); nw[i].ready = q[4]; nw[i].is_host = q[5];
        nw[i].ping = ping == 0xFFFF ? -1 : ping;
        memcpy(nw[i].name, q + 8, 31); nw[i].name[31] = 0;
    }
    for (j = 0; j < MP_MAX_PLAYERS; j++) {   /* left */
        int found = 0;
        if (!g_pl[j].used) continue;
        for (i = 0; i < n; i++) if (nw[i].id == g_pl[j].id) found = 1;
        if (!found) pl_remove(&g_pl[j], "not in the host's list any more");
    }
    for (i = 0; i < n; i++) {
        player_t *p = pl_by_id(nw[i].id);
        if (!p) {
            mp_player_t o;
            p = pl_add(nw[i].id, -1, nw[i].name, nw[i].is_host);
            if (!p) continue;
            p->ready = nw[i].ready; p->ping = nw[i].ping;
            pl_public(p, &o);
            mp_log("PLAYER> %d \"%s\" in the session%s", o.id, o.name, o.is_host ? " (host)" : "");
            ev(MP_EV_PLAYER_JOINED, &o);
        } else {
            if (p->ready != nw[i].ready) g_status_dirty = 1;
            p->ready = nw[i].ready; p->ping = nw[i].ping;
            lstrcpynA(p->name, nw[i].name, sizeof(p->name));
        }
    }
}

/* ------------------------------------------------------------------ status file (tests) */
static void status_write(void) {
    char path[MAX_PATH], buf[4096];
    int n, i;
    HANDLE f;
    DWORD w;
    BYTE *city = city_get();
    char cn[MAX_PATH];
    if (city) city_name(city, cn, sizeof(cn)); else cn[0] = 0;
    n = _snprintf(buf, sizeof(buf) - 1, "state=%s\r\nrole=%s\r\nmy_id=%d\r\nname=%s\r\nerror=%s\r\nerror_en=%s\r\ncity=%s\r\nday=%ld\r\npause=%ld\r\nplayers=%d\r\n",
                  k_state_name[g_state], g_role == 1 ? "host" : g_role == 2 ? "guest" : "none", g_my_id, g_my_name, g_err, g_err_en,
                  cn, city ? city_day(city) : -1, city ? city_pause_depth(city) : -1, pl_count(0));
    for (i = 0; i < MP_MAX_PLAYERS && n > 0 && n < (int)sizeof(buf) - 200; i++) {
        player_t *p = &g_pl[i];
        if (!p->used) continue;
        n += _snprintf(buf + n, sizeof(buf) - 1 - n, "player=%d|%s|ping=%d|ready=%d|host=%d|late=%d|ping_us=%d\r\n", p->id, p->name,
                       p->is_host ? 0 : p->ping, p->ready, p->is_host, p->late,
                       g_role == 1 && !p->is_host ? net_rtt_us(p->conn) : -1);
    }
    if (n < 0) n = (int)strlen(buf);
    if (n < (int)sizeof(buf) - 600) { int t = turn_status(buf + n, (int)sizeof(buf) - 1 - n); if (t > 0) n += t; }
    if (n < (int)sizeof(buf) - 400) {   /* mpmodal: holds=<id>:<kind name>,... (the session's view) + this PC's */
        int t = _snprintf(buf + n, (int)sizeof(buf) - 1 - n, "holds=");
        if (t > 0) n += t;
        for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].hold && n < (int)sizeof(buf) - 300) {
            t = _snprintf(buf + n, (int)sizeof(buf) - 1 - n, "%d:%s,", g_pl[i].id, mp_hold_name_en(g_pl[i].hold));
            if (t > 0) n += t;
        }
        t = _snprintf(buf + n, (int)sizeof(buf) - 1 - n, "\r\n");
        if (t > 0) n += t;
        t = hold_status(buf + n, (int)sizeof(buf) - 1 - n);
        if (t > 0) n += t;
    }
    if (n < (int)sizeof(buf) - 300) {   /* mpgameover */
        const char *gl = mp_gameover_line();
        int t = _snprintf(buf + n, (int)sizeof(buf) - 1 - n, "go_wait=%d\r\ngo_pick=%d\r\ngo_news=%d\r\ngo_resync=%d\r\ngo_locked=%d\r\ngo_line=%s\r\n",
                          g_go, g_go_pick, g_go_news, g_go_resync, mp_gameover_locked(), gl ? gl : "");
        if (t > 0) n += t;
    }
    if (n < (int)sizeof(buf) - 400) {   /* mpinet: router mapping */
        char ext[32], model[96], detail[200], l1[96], l2[128];
        int t;
        upnp_info(ext, sizeof(ext), model, sizeof(model), detail, sizeof(detail));
        mp_router_lines(l1, sizeof(l1), l2, sizeof(l2));
        t = _snprintf(buf + n, (int)sizeof(buf) - 1 - n, "router_want=%d\r\nrouter_state=%d\r\nrouter_class=%d\r\nrouter_check=%d\r\n"
                      "router_model=%s\r\nrouter_detail=%s\r\nrouter_l1=%s\r\nrouter_l2=%s\r\n", mp_router_wanted(), mp_router_state(),
                      upnp_ext_class(), upnp_check(), model, detail, l1, l2);
        if (t > 0) n += t;
    }
    _snprintf(path, sizeof(path), "%s\\sc3mp_status_%lu.txt", g_mp_dir, GetCurrentProcessId());
    f = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, buf, (DWORD)n, &w, NULL);
    CloseHandle(f);
    g_status_dirty = 0;
    g_last_status = GetTickCount();
}

/* ------------------------------------------------------------------ reset */
static void rx_abort(void) {
    if (g_rx != INVALID_HANDLE_VALUE) { CloseHandle(g_rx); g_rx = INVALID_HANDLE_VALUE; }
    if (g_rx_part[0]) { DeleteFileA(g_rx_part); g_rx_part[0] = 0; }
    g_rx_total = g_rx_got = 0;
}
static void sess_reset(void) {
    int i;
    if (g_role == 1 && upnp_state() != UP_OFF) upnp_close();   /* mpinet: the host's router mapping ends with the session */
    turn_stop(1, "session end");
    mp_det_end();
    g_epoch = 0; g_resync = 0;
    net_stop_all();
    rx_abort();
    if (g_send_file[0]) { DeleteFileA(g_send_file); g_send_file[0] = 0; }
    for (i = 0; i < MP_MAX_PLAYERS; i++) g_pl[i].used = 0;
    for (i = 0; i < NET_MAX_CONN; i++) g_pend[i].used = 0;
    for (i = 0; i < 16; i++) g_gone[i].used = 0;
    g_late_req_t = 0;
    g_go = 0; g_go_news = 0; g_go_resync = 0;   /* mpgameover */
    g_role = 0; g_my_id = -1; g_next_id = 1; g_host_conn = -1;
    g_host_loaded = 0; g_start_queued = 0; g_rx_loading = 0;
    if (g_host_mf) { free(g_host_mf); g_host_mf = NULL; }
    g_status_dirty = 1;
}

/* ------------------------------------------------------------------ API */
int mp_state(void) { return g_state; }
/* mpwinclose: the window says so at the main menu (join and start need a loaded city, MP_E_NOCITY) */
int mp_city_loaded(void) { return city_get() != NULL; }
const char *mp_last_error(void) { return g_err; }
void mp_on_event(void (*cb)(int event, const void *data)) { g_cb = cb; }
int mp_default_port(void) { return g_cfg_port; }
const char *mp_default_name(void) { return g_cfg_name; }

int mp_players(mp_player_t *out, int max) {
    int i, n = 0;
    for (i = 0; i < MP_MAX_PLAYERS && n < max; i++) {
        if (!g_pl[i].used) continue;
        if (g_role == 1 && !g_pl[i].is_host) g_pl[i].ping = net_rtt(g_pl[i].conn);
        pl_public(&g_pl[i], &out[n++]);
    }
    return n;
}

/* SC3PERF REQUIRED (see the top): 1 = sc3perf.dll is loaded, or the test override is set */
static int perf_ok(void) {
    char v[8];
    if (GetModuleHandleA("sc3perf.dll")) return 1;
    if (GetEnvironmentVariableA("SC3MP_ALLOW_NOPERF", v, sizeof(v)) && v[0] == '1') {
        mp_log("PERF> sc3perf.dll is not loaded; allowed by SC3MP_ALLOW_NOPERF=1 (tests only)");
        return 1;
    }
    err_tr(SC3KEY("mp.err_noperf"), "El multijugador necesita el mod sc3perf: act\xedvalo en la p\xe1gina de mods y reinicia el juego",
           "Multiplayer needs the sc3perf mod: turn it on on the mods page and restart the game");
    mp_log("PERF> refused: %s", g_err_en);
    return 0;
}

int mp_host(int port, const char *player_name) {
    char err[200];
    player_t *me;
    if (mp_disabled()) return MP_E_DISABLED;
    if (g_state != MP_IDLE && g_state != MP_ERROR) { err_tr(SC3KEY("mp.err_busy"), "Ya est\xe1s en una partida", "already in a session"); return MP_E_STATE; }
    if (!perf_ok()) return MP_E_NOPERF;
    if (port <= 0 || port > 65535) { err_tr(SC3KEY("mp.err_port"), "El puerto tiene que ser de 1 a 65535", "port must be 1..65535"); return MP_E_ARG; }
    sess_reset();
    g_err[0] = g_err_en[0] = 0;
    clean_name(g_my_name, player_name ? player_name : "");
    if (!net_listen(port, err, sizeof(err))) {
        err_tr(SC3KEY("mp.err_host"), "No se puede crear la partida: %s", "cannot host: %s", err);
        mp_log("HOST> %s", g_err);
        ev(MP_EV_ERROR, g_err);
        return MP_E_NET;
    }
    g_port = port;
    g_role = 1; g_my_id = 0;
    {   int hl; g_host_mf = manifest_build(&hl); }   /* once, compared against every guest's HELLO */
    me = pl_add(0, -1, g_my_name, 1);
    me->ready = 1; me->ping = 0;
    mp_log("HOST> hosting on port %d as \"%s\"", port, g_my_name);
    if (mp_router_wanted()) upnp_open(port);   /* mpinet: "Open the port on my router" is on */
    /* mpdet: no SC3MODS_LOCKSTEP warning any more. mp_det_begin turns the mods' lockstep on live before every session
     * load (<mod>_lockstep_set, sc3mp_det.c LOCKMODS), whatever the game was started with. */
    set_state(MP_HOSTING_LOBBY);
    { mp_player_t o; pl_public(me, &o); ev(MP_EV_PLAYER_JOINED, &o); }
    return MP_OK;
}

int mp_join(const char *host, int port, const char *player_name) {
    if (mp_disabled()) return MP_E_DISABLED;
    if (g_state != MP_IDLE && g_state != MP_ERROR) { err_tr(SC3KEY("mp.err_busy"), "Ya est\xe1s en una partida", "already in a session"); return MP_E_STATE; }
    if (!host || !*host) { err_tr(SC3KEY("mp.err_addr"), "Escribe la direcci\xf3n del anfitri\xf3n", "type the host's address"); return MP_E_ARG; }
    if (port <= 0 || port > 65535) { err_tr(SC3KEY("mp.err_port"), "El puerto tiene que ser de 1 a 65535", "port must be 1..65535"); return MP_E_ARG; }
    if (!perf_ok()) return MP_E_NOPERF;
    /* v1: a guest joins from a loaded city. At the main menu the game's Load command did not return within 200 s
     * (verify/mpnet/menu.log, run3: the process kept responding; cause not investigated), so the join is refused there. */
    if (!city_get()) { err_tr(SC3KEY("mp.err_joincity"), "Primero carga o empieza una ciudad, despu\xe9s \xfanete", "load or start a city first, then join"); return MP_E_NOCITY; }
    sess_reset();
    g_err[0] = g_err_en[0] = 0;
    clean_name(g_my_name, player_name ? player_name : "");
    g_role = 2;
    g_port = port;
    g_host_conn = net_connect(host, port);
    if (g_host_conn < 0) { sess_reset(); err_tr(SC3KEY("mp.err_net"), "No se pudo iniciar la red", "network start failed"); return MP_E_NET; }
    mp_log("JOIN> %s:%d as \"%s\"", host, port, g_my_name);
    set_state(MP_JOINING);
    return MP_OK;
}

/* ------------------------------------------------------------------ mpinet: router port mapping (sc3mp_upnp.c) */
static int g_rt_want = -1;
int mp_is_host(void) { return g_role == 1; }
int mp_router_wanted(void) {
    if (g_rt_want < 0) g_rt_want = GetPrivateProfileIntA("net", "upnp", 0, g_mp_ini) ? 1 : 0;
    return g_rt_want && !upnp_disabled();
}
int mp_router(int on) {
    if (upnp_disabled()) return 0;
    g_rt_want = on ? 1 : 0;
    WritePrivateProfileStringA("net", "upnp", on ? "1" : "0", g_mp_ini);
    mp_log("ROUTER> option %s (state %d, role %d)", on ? "on" : "off", upnp_state(), g_role);
    if (on && g_role == 1) return upnp_open(g_port);
    if (!on && upnp_state() != UP_OFF) upnp_close();
    return 1;
}
int mp_router_state(void) {
    int st;
    if (upnp_disabled()) return MP_RT_DISABLED;
    st = upnp_state();
    return st == UP_BUSY ? MP_RT_BUSY : st == UP_MAPPED ? MP_RT_MAPPED : st == UP_FAILED ? MP_RT_FAILED :
           st == UP_NOROUTER ? MP_RT_NOROUTER : st == UP_CONFLICT ? MP_RT_CONFLICT : MP_RT_OFF;
}
void mp_router_lines(char *l1, int c1, char *l2, int c2) {
    char ext[32], model[96], detail[200], lan[32];
    int st = mp_router_state(), port = g_role == 1 ? g_port : upnp_port() ? upnp_port() : mp_default_port(), cls = upnp_ext_class();
    const char *who;
    upnp_info(ext, sizeof(ext), model, sizeof(model), detail, sizeof(detail));
    if (!upnp_local_ip(lan, sizeof(lan))) lstrcpyA(lan, "?");
    {   char mv[8];   /* SC3MP_UPNP_MASK=1: pictures for the repo show a.b.x.x, never the owner's full address */
        if (GetEnvironmentVariableA("SC3MP_UPNP_MASK", mv, sizeof(mv)) && mv[0] == '1') {
            char *d1 = strchr(ext, '.'), *d2 = d1 ? strchr(d1 + 1, '.') : NULL;
            if (d2) lstrcpyA(d2 + 1, "x.x");
        }
    }
    l1[0] = l2[0] = 0;
    switch (st) {
    case MP_RT_DISABLED:
        _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_disabled"), "Router: desactivado", "Router: turned off"));
        break;
    case MP_RT_BUSY:
        _snprintf(l1, c1, TRL(SC3KEY("mp.rt_busy"), "Abriendo el puerto %d", "Opening port %d"), port);
        _snprintf(l2, c2, "%s", TRL(SC3KEY("mp.rt_busy2"), "Preguntando al router (UPnP / NAT-PMP)", "Asking the router (UPnP / NAT-PMP)"));
        break;
    case MP_RT_MAPPED:
        if (cls == UPX_CGNAT) {
            _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_cgnat"), "Tu proveedor usa CGNAT", "Your ISP uses CGNAT"));
            _snprintf(l2, c2, "%s", TRL(SC3KEY("mp.rt_cgnat2"), "Desde fuera no se puede entrar: ver la gu\xed" "a (VPN)", "Friends outside cannot connect: see the guide (VPN)"));
        } else if (cls == UPX_PRIVATE) {
            _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_double"), "Doble router (doble NAT)", "Two routers (double NAT)"));
            _snprintf(l2, c2, TRL(SC3KEY("mp.rt_double2"), "Abre tambi\xe9n el puerto %d en el router principal", "Also open port %d on the main router"), port);
        } else {
            _snprintf(l1, c1, upnp_check() == 1 ? TRL(SC3KEY("mp.rt_ok_checked"), "Puerto %d abierto (comprobado)", "Port %d open (checked)")
                                               : TRL(SC3KEY("mp.rt_ok"), "Puerto %d abierto en el router", "Port %d open on the router"), port);
            _snprintf(l2, c2, TRL(SC3KEY("mp.rt_share"), "Para tus amigos: %s  puerto %d", "For your friends: %s  port %d"), ext[0] ? ext : "?", port);
        }
        break;
    case MP_RT_NOROUTER:
        _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_none"), "El router no tiene UPnP", "The router has no UPnP"));
        _snprintf(l2, c2, TRL(SC3KEY("mp.rt_hand"), "Abre a mano TCP %d hacia %s (gu\xed" "a)", "Forward TCP %d to %s by hand (guide)"), port, lan);
        break;
    case MP_RT_CONFLICT:
        who = strstr(detail, " to ") ? strstr(detail, " to ") + 4 : "";
        _snprintf(l1, c1, TRL(SC3KEY("mp.rt_taken"), "El puerto %d ya est\xe1 en uso", "Port %d is already taken"), port);
        _snprintf(l2, c2, TRL(SC3KEY("mp.rt_taken2"), "Va a otro equipo %s: usa otro puerto", "It goes to another device %s: use another port"), who);
        break;
    case MP_RT_FAILED:
        _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_refused"), "El router no abri\xf3 el puerto", "The router did not open the port"));
        _snprintf(l2, c2, TRL(SC3KEY("mp.rt_hand"), "Abre a mano TCP %d hacia %s (gu\xed" "a)", "Forward TCP %d to %s by hand (guide)"), port, lan);
        break;
    default:
        if (g_role == 1) {
            _snprintf(l1, c1, "%s", TRL(SC3KEY("mp.rt_closed"), "Puerto cerrado en el router", "Port closed on the router"));
            _snprintf(l2, c2, TRL(SC3KEY("mp.rt_lan"), "En tu red: %s  puerto %d", "On your network: %s  port %d"), lan, port);
        } else if (g_role == 0) {
            _snprintf(l1, c1, "%s", mp_router_wanted() ? TRL(SC3KEY("mp.rt_auto"), "Se abrir\xe1 al hospedar", "Opens when you host")
                                                       : TRL(SC3KEY("mp.rt_ask"), "Amigos fuera de tu red", "Friends outside your network"));
        }
        break;
    }
    if (c1 > 0) l1[c1 - 1] = 0;
    if (c2 > 0) l2[c2 - 1] = 0;
}
/* the result as a chat line, once per change (game thread) */
static void router_tick(void) {
    char l1[96], l2[128];
    int st;
    upnp_tick();
    if (!upnp_take_notice()) return;
    st = mp_router_state();
    if (st == MP_RT_BUSY || st == MP_RT_OFF || g_state == MP_IDLE) return;
    mp_router_lines(l1, sizeof(l1), l2, sizeof(l2));
    g_status_dirty = 1;
    mp_notice(SC3KEY("mp.rt_notice"), "%s. %s", "%s. %s", l1, l2);
}

/* tell the others we go (BYE), flush up to 500 ms, close everything. State and g_err are left to the caller. */
static void session_end(const char *why) {
    int i;
    if (g_role == 1) {
        BYTE r = MPB_HOSTEND;
        net_unlisten();
        for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host) {
            net_send(g_pl[i].conn, MPF_BYE, &r, 1, why, (DWORD)strlen(why));
            net_close(g_pl[i].conn, 1);
        }
        for (i = 0; i < NET_MAX_CONN; i++) if (g_pend[i].used) net_close(g_pend[i].conn, 0);
        net_flush(500);
    } else if (g_role == 2 && g_host_conn >= 0) {
        BYTE r = MPB_LEAVE;
        net_send(g_host_conn, MPF_BYE, &r, 1, why, (DWORD)strlen(why));
        net_close(g_host_conn, 1);
        net_flush(500);
    }
    sess_reset();
}

void mp_leave(void) {
    if (g_state == MP_IDLE) return;
    mp_log("LEAVE> state %s, role %d", k_state_name[g_state], g_role);
    session_end(g_role == 1 ? "the host ended the session" : "left");
    g_err[0] = g_err_en[0] = 0;
    set_state(MP_IDLE);
}

/* host: the start failed; everyone is told, the session ends with the error */
static void host_abort(const char *key, const char *s_es, const char *s_en, ...) {
    char loc[500], en[500];
    va_list ap;
    va_start(ap, s_en); _vsnprintf(en, sizeof(en) - 1, s_en, ap); va_end(ap); en[sizeof(en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(loc, sizeof(loc) - 1, TRL(key, s_es, s_en), ap); va_end(ap); loc[sizeof(loc) - 1] = 0;
    session_end(en);   /* guests show their own "the host ended the session" */
    fail2(loc, en);
}
/* guest: the transfer or load failed; the host is told (READY 0 + reason), the session ends with the error */
static void guest_abort(const char *key, const char *s_es, const char *s_en, ...) {
    char loc[500], en[500];
    BYTE r = 0;
    va_list ap;
    va_start(ap, s_en); _vsnprintf(en, sizeof(en) - 1, s_en, ap); va_end(ap); en[sizeof(en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(loc, sizeof(loc) - 1, TRL(key, s_es, s_en), ap); va_end(ap); loc[sizeof(loc) - 1] = 0;
    if (g_host_conn >= 0) net_send(g_host_conn, MPF_READY, &r, 1, en, (DWORD)strlen(en));   /* the host logs it */
    if (g_host_conn >= 0) net_close(g_host_conn, 1);
    net_flush(300);
    sess_reset();
    fail2(loc, en);
}

void mp_chat(const char *text) {
    char t[256];
    int n = 0, i;
    const char *s;
    if (!text) return;
    for (s = text; *s && n < 200; s++) if ((unsigned char)*s >= 32 && *s != 127) t[n++] = *s;
    t[n] = 0;
    if (!n) return;
    if (g_role == 1) {
        BYTE id[4];
        mp_chat_t c;
        put32(id, 0);
        for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host) net_send(g_pl[i].conn, MPF_CHAT, id, 4, t, (DWORD)n);
        mp_log("CHAT> 0 \"%s\": %s", g_my_name, t);
        c.player_id = 0; c.name = g_my_name; c.text = t;
        ev(MP_EV_CHAT, &c);
    } else if (g_role == 2 && g_host_conn >= 0 && g_my_id >= 0) {
        BYTE z[4] = { 0 };
        net_send(g_host_conn, MPF_CHAT, z, 4, t, (DWORD)n);   /* shown when the host echoes it, in the host's order */
    }
}

int mp_start(void) {
    if (mp_disabled()) return MP_E_DISABLED;
    if (g_role != 1 || g_state != MP_HOSTING_LOBBY) { err_tr(SC3KEY("mp.err_onlyhost"), "Solo el anfitri\xf3n puede empezar, desde la sala", "only the host can start, from the lobby"); return MP_E_STATE; }
    if (!city_get()) { err_tr(SC3KEY("mp.err_nocity"), "Primero carga o empieza una ciudad", "load or start a city first"); return MP_E_NOCITY; }
    if (g_start_queued) return MP_OK;
    g_start_queued = 1;
    mp_log("START> queued (%d guest(s))", pl_count(1));
    PostMessageA(g_mp_hwnd, WM_MP_START, 0, 0);
    return MP_OK;
}

/* ------------------------------------------------------------------ host: start (posted) */
static void host_send_start_if_ready(void) {
    int i;
    BYTE pl[24];
    BYTE *city;
    DWORD seed;
    int dis;
    long day;
    if (g_role != 1 || g_state != MP_TRANSFER || !g_host_loaded) return;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host && g_pl[i].in_transfer && !g_pl[i].ready) return;
    city = city_get();
    seed = get32(g_city_sha);   /* the seed pin base every peer used for the load (mp_det_begin) */
    day = city ? city_day(city) : -1;
    put32(pl, seed); put32(pl + 4, (DWORD)day); put32(pl + 8, (DWORD)g_turn_days);
    {   /* mpinet: input delay from the slowest guest's round trip */
        int d = turn_cfg_delay(), rtt = -1;
        for (i = 0; i < MP_MAX_PLAYERS; i++)
            if (g_pl[i].used && !g_pl[i].is_host && !g_pl[i].late) {
                int r = net_rtt(g_pl[i].conn);
                if (g_pl[i].rtt_hi > r) r = g_pl[i].rtt_hi;
                if (r > rtt) rtt = r;
            }
        if (g_cfg_delay_auto && rtt > 0 && g_cfg_turn_ms > 0) {
            int want = (rtt / 2 + g_cfg_margin_ms + g_cfg_turn_ms - 1) / g_cfg_turn_ms;
            if (want > d) d = want;
            if (d > 12) d = 12;
        }
        g_delay_used = d; g_delay_rtt = rtt;
        turn_set_start_lag(g_cfg_start_lag && rtt > 0 ? rtt / 2 : 0);
        mp_log("START> input delay %d turn(s) (%s, slowest round trip %d ms, [mp] delay %d)", d,
               g_cfg_delay_auto ? "auto" : "fixed", rtt, turn_cfg_delay());
    }
    put32(pl + 12, (DWORD)g_delay_used); put32(pl + 16, g_epoch);
    /* mpdis2: byte 20 = the host's random-disaster setting (SimPrefs bEnableDisasters), the session's for everyone */
    dis = mp_det_dispref_own();
    put32(pl + 20, (DWORD)(dis > 0));
    /* a late player (joined during this transfer) has not loaded this epoch's city: no START, its join resync follows */
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host && !g_pl[i].late) net_send(g_pl[i].conn, MPF_START, pl, 24, NULL, 0);
    mp_log("START> everyone ready after %lu ms: seed 0x%08lX, day %ld, turn %d day(s), %d guest(s)",
           GetTickCount() - g_transfer_t0, seed, day, g_turn_days, pl_count(1));
    set_state(MP_RUNNING);
    if (pl_count(0) == 1) notice_tr(SC3KEY("mp.started_1"), "La partida empez\xf3 (1 jugador)", "The session has started (1 player)");
    else notice_tr(SC3KEY("mp.started_n"), "La partida empez\xf3 (%d jugadores)", "The session has started (%d players)", pl_count(0));
    if (g_start_unpause && city) {
        long d = city_pause_depth(city), k;
        for (k = 0; k < d && k < 8; k++) city_post(0xc2a35d80, 0);
        mp_log("START> unpause: depth was %ld", d);
    }
    mp_det_dispref_set(dis > 0, "the host's own");
    turn_on_start(seed, day, g_turn_days, g_delay_used, g_epoch);
    /* mprejoin: a resync (a join, a mismatch) while the mayors had paused keeps the pause. START above runs every peer
     * again, so the host queues the stock pause as its own command: every PC stops at the same boundary (input delay). */
    if (g_resync && g_resync_paused) {
        BYTE rec[12 + 17];
        DWORD msg[4] = { MPM_PAUSE, 0, 0, 0 };
        memset(rec, 0, sizeof(rec));
        rec[0] = 21; rec[2] = 17;                 /* class msg, body = 4 dwords + the post sync byte 0 (sc3mp_cmd.c h_post) */
        memcpy(rec + 12, msg, 16);
        turn_local_cmd(rec, sizeof(rec));
        mp_log("START> the session was paused before the resync: pause queued again");
    }
    g_resync_paused = 0;
    players_broadcast();
}

static void host_transfer(void);
void sess_do_start(void) {
    if (!g_start_queued) return;
    g_start_queued = 0;
    if (g_role != 1 || g_state != MP_HOSTING_LOBBY) return;
    if (!city_get()) { notice_tr(SC3KEY("mp.start_nocity"), "No se pudo empezar: no hay ninguna ciudad cargada", "Start failed: no city is loaded"); return; }
    g_resync = 0;
    host_transfer();
}
/* host, RUNNING, called by the turn engine held and drained at a boundary (sc3mp_turn.c do_resync): the same transfer
 * as the start, then START with the next epoch. The file names carry the epoch ("r2", "r3", ...): the files of the
 * earlier epoch were loaded by the game and are not overwritten. */
void mp_host_resync(void) {
    BYTE *c = city_get();
    if (g_role != 1 || g_state != MP_RUNNING) return;
    g_resync = 1;
    g_resync_paused = c && city_pause_depth(c) > 0;
    host_transfer();
}
/* RELOAD GUARD (mpdet, mplan #3): mplan saw the host's reload of its own save FAIL about 600 ms after the previous
 * load (a stale resync request, fixed by mplan, fired a second RESYNC at boundary 1). Not reproduced here (two
 * resyncs about 5 s apart reloaded fine, verify/mpdet resync2); the guard keeps 1.5 s between the end of a load and the
 * host's next reload, pumping the game's own messages meanwhile (what the load left posted runs first), and retries a
 * failed reload once after another second. */
static DWORD g_last_load_end;
static void pump_for(DWORD ms) {
    DWORD t0 = GetTickCount();
    MSG m;
    while (GetTickCount() - t0 < ms) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); return; }
            TranslateMessage(&m); DispatchMessageA(&m);
        }
        Sleep(10);
    }
}
static int host_reload(const char *path) {
    int ok;
    DWORD since = GetTickCount() - g_last_load_end;
    if (g_last_load_end && since < 1500) {
        mp_log("START> reload guard: the previous load ended %lu ms ago, waiting %lu ms", since, 1500 - since);
        pump_for(1500 - since);
    }
    reload_probe("before the reload");
    reload_window(1);
    g_fault_where[0] = 0;
    ok = game_cmd(1, path);
    reload_window(0);
    /* mpreload: a Load that threw left the old city half torn down; mpjoinfix allmods1's retry then faulted in
     * SIMUTIL+0x33F5 (a layer's raster already gone). Only a Load that failed without a fault is retried. */
    if (!ok && g_fault_where[0]) mp_log("START> host reload threw at %s: not retried (the game should be restarted)", g_fault_where);
    else if (!ok && city_get() && g_state == MP_TRANSFER) {
        mp_log("START> host reload FAILED once, retrying after 1 s");
        pump_for(1000);
        ok = game_cmd(1, path);
    }
    g_last_load_end = GetTickCount();
    return ok;
}
static void host_transfer(void) {
    BYTE *city = city_get();
    char dir[MAX_PATH], cur[MAX_PATH], safe[MP_NAME_MAX + 16], tmp[MAX_PATH], tmp_sc3[MAX_PATH + 8];
    BYTE hdr[8];
    DWORD t0 = GetTickCount();
    int i, ok;
    g_epoch++;
    /* the listener stays open: a late HELLO gets the readable "already started" refusal */
    set_state(MP_TRANSFER);
    g_transfer_t0 = t0;
    mp_cities_dir(dir, sizeof(dir));
    city_name(city, cur, sizeof(cur));
    city_base(cur, g_city_base, sizeof(g_city_base));
    file_safe(safe, sizeof(safe), g_my_name);
    if (g_epoch > 1) { size_t l = strlen(safe); _snprintf(safe + l, sizeof(safe) - l, " r%lu", g_epoch); }
    _snprintf(g_city_file, sizeof(g_city_file), "%s\\%s (mp %s).sc3", dir, g_city_base, safe);
    /* the Save command appends .sc3 to a path that does not end in it; save to a temp name first */
    _snprintf(tmp, sizeof(tmp), "%s\\%s (mp %s).tmp", dir, g_city_base, safe);
    _snprintf(tmp_sc3, sizeof(tmp_sc3), "%s.sc3", tmp);
    DeleteFileA(tmp_sc3);
    ok = game_cmd(0, tmp_sc3);
    if (!ok || GetFileAttributesA(tmp_sc3) == INVALID_FILE_ATTRIBUTES) {
        host_abort(SC3KEY("mp.err_save"), "El juego no pudo guardar la ciudad para la partida (%s)", "The game could not save the city for the session (%s)", tmp_sc3);
        return;
    }
    if (!MoveFileExA(tmp_sc3, g_city_file, MOVEFILE_REPLACE_EXISTING)) {
        host_abort(SC3KEY("mp.err_write"), "No se pudo escribir %s (error %lu)", "Could not write %s (error %lu)", g_city_file, GetLastError());
        return;
    }
    _snprintf(g_send_file, sizeof(g_send_file), "%s\\sc3mp_send_%lu.sc3", g_mp_dir, GetCurrentProcessId());
    if (!CopyFileA(g_city_file, g_send_file, FALSE) || !sha256_file(g_send_file, g_city_sha, &g_city_size)) {
        host_abort(SC3KEY("mp.err_prep"), "No se pudo preparar la ciudad para enviarla (error %lu)", "Could not prepare the city file for sending (error %lu)", GetLastError());
        return;
    }
    {   char h[65]; hex(h, g_city_sha, 32);
        mp_log("START> saved \"%s\" in %lu ms: %lu bytes, SHA-256 %s", g_city_file, GetTickCount() - t0, g_city_size, h); }
    put32(hdr, g_city_size); put32(hdr + 4, MP_CHUNK);
    for (i = 0; i < MP_MAX_PLAYERS; i++) {
        player_t *p = &g_pl[i];
        char nm[MAX_PATH];
        if (!p->used || p->is_host) continue;
        p->in_transfer = 1;
        p->ready = 0;
        if (p->late) mp_log("JOIN> player %d \"%s\" gets the city with epoch %lu", p->id, p->name, g_epoch);
        p->late = 0;
        if (g_epoch > 1) _snprintf(nm, sizeof(nm), "%s r%lu", g_city_base, g_epoch); else lstrcpynA(nm, g_city_base, sizeof(nm));
        net_send(p->conn, MPF_CITY_BEGIN, hdr, 8, nm, (DWORD)strlen(nm));
        net_send_file(p->conn, g_send_file, g_city_size, g_city_sha);
    }
    g_host_loaded = 0;
    players_broadcast();
    if (pl_count(1) == 1)
        notice_tr(SC3KEY("mp.sending_1"), "Enviando la ciudad \"%s\" (%lu KB) a 1 jugador", "Sending the city \"%s\" (%lu KB) to 1 player",
                  g_city_base, g_city_size >> 10);
    else notice_tr(SC3KEY("mp.sending"), "Enviando la ciudad \"%s\" (%lu KB) a %d jugadores", "Sending the city \"%s\" (%lu KB) to %d players",
                   g_city_base, g_city_size >> 10, pl_count(1));
    /* the host loads the same file, so every PC starts from the same bytes */
    t0 = GetTickCount();
    mp_det_begin(get32(g_city_sha));
    ok = host_reload(g_city_file);
    mp_log("START> host reload of its own save: %s in %lu ms", ok ? "ok" : "FAILED", GetTickCount() - t0);
    if (!ok || !city_get()) {
        host_abort(SC3KEY("mp.err_hostload"), "El anfitri\xf3n no pudo cargar la ciudad de la partida %s", "The host could not load the session city %s", g_city_file);
        return;
    }
    if (g_state != MP_TRANSFER) return;   /* left during the load */
    g_host_loaded = 1;
    {   BYTE *c = city_get();
        mp_log("START> host city loaded, day %ld, pause depth %ld", c ? city_day(c) : -1, c ? city_pause_depth(c) : -1); }
    /* the load ran a message loop: pending frames (READY) may be waiting */
    sess_pump();
    host_send_start_if_ready();
}

/* ------------------------------------------------------------------ guest: load (posted) */
void sess_do_load(void) {
    DWORD t0 = GetTickCount();
    int ok;
    BYTE r[1];
    BYTE *c;
    if (g_role != 2 || g_state != MP_TRANSFER || !g_rx_loading) return;
    if (!city_get()) {   /* see mp_join: the Load command is only used over a loaded city */
        g_rx_loading = 0;
        guest_abort(SC3KEY("mp.err_loadnocity"), "No hay ninguna ciudad cargada para reemplazar", "no city is loaded to replace");
        return;
    }
    mp_log("LOAD> loading \"%s\"", g_rx_final);
    mp_det_begin(get32(g_rx_sha));
    ok = game_cmd(1, g_rx_final);
    g_last_load_end = GetTickCount();
    c = city_get();
    g_rx_loading = 0;
    mp_log("LOAD> %s in %lu ms, day %ld, pause depth %ld", ok && c ? "ok" : "FAILED", GetTickCount() - t0,
           c ? city_day(c) : -1, c ? city_pause_depth(c) : -1);
    if (g_role != 2 || g_state != MP_TRANSFER) return;   /* the session ended during the load */
    if (ok && c) {
        r[0] = 1;
        net_send(g_host_conn, MPF_READY, r, 1, NULL, 0);
        notice_tr(SC3KEY("mp.loaded_wait"), "Ciudad cargada, esperando a los dem\xe1s", "City loaded, waiting for the others");
    } else {
        guest_abort(SC3KEY("mp.err_load"), "El juego no pudo cargar la ciudad recibida %s", "the game could not load the received city %s", g_rx_final);
    }
}

/* ------------------------------------------------------------------ inbound frames */
static void host_on_hello(int conn, const BYTE *d, DWORD len) {
    char reason[2048], name[MP_NAME_MAX];
    const char *text, *mine, *nm;
    char *host_mf;
    int proto, i, hl, n2;
    player_t *p;
    BYTE w[12];
    for (i = 0; i < NET_MAX_CONN; i++) if (g_pend[i].used && g_pend[i].conn == conn) g_pend[i].used = 0;
    if (len < 4) { net_close(conn, 0); return; }
    proto = d[0] | (d[1] << 8);
    text = (const char *)d + 4;
    nm = mf_find(text, "name", &n2);
    {   char raw[64]; int l = nm ? (n2 < 63 ? n2 : 63) : 0; if (nm) memcpy(raw, nm, l); raw[l] = 0; clean_name(name, raw); }
    reason[0] = 0;
    if (proto != MP_PROTO_VERSION)
        _snprintf(reason, sizeof(reason), "proto\t%d\t%d", proto, MP_PROTO_VERSION);
    else if (g_state != MP_HOSTING_LOBBY && !(g_cfg_rejoin && (g_state == MP_RUNNING || g_state == MP_TRANSFER)))
        _snprintf(reason, sizeof(reason), "started");
    else if (pl_count(0) >= MP_MAX_PLAYERS)
        _snprintf(reason, sizeof(reason), "full\t%d", MP_MAX_PLAYERS);
    else {
        /* the host's own manifest is built once per session (mp_host): one build took 15.1 s on the game thread in
         * verify/mpnet run4 (46 freshly copied files; 31-62 ms in the other runs) */
        if (g_host_mf && strstr(g_host_mf, "=starting\n")) { free(g_host_mf); g_host_mf = NULL; }   /* ARMWAIT: built before every block had settled */
        if (!g_host_mf) g_host_mf = manifest_build(&hl);
        host_mf = g_host_mf;
        mine = strchr(text, '\n');   /* skip the name line: the rest is the manifest */
        if (manifest_compare(host_mf, mine ? mine + 1 : "", reason, sizeof(reason)) == 0) reason[0] = 0;
    }
    if (reason[0]) {
        char en[1200], loc[1200], l2[1400];
        reject_text(reason, 0, en, sizeof(en));
        reject_text(reason, 1, loc, sizeof(loc));
        mp_log("HELLO> \"%s\" from %s REJECTED: %s", name, net_peer(conn), en);
        _snprintf(l2, sizeof(l2) - 1, TRL(SC3KEY("mp.cant_join"), "%s no pudo unirse: %s", "%s could not join: %s"), name, loc);
        l2[sizeof(l2) - 1] = 0;
        {   char e2[1400]; _snprintf(e2, sizeof(e2) - 1, "%s could not join: %s", name, en); e2[sizeof(e2) - 1] = 0; notice2(l2, e2); }
        net_send(conn, MPF_REJECT, reason, (DWORD)strlen(reason), NULL, 0);
        net_close(conn, 1);
        return;
    }
    /* same name as someone in the session: add " (2)", " (3)" */
    {   char base[MP_NAME_MAX];
        int k = 2;
        lstrcpynA(base, name, MP_NAME_MAX - 5);
        for (;;) {
            int clash = 0;
            for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !lstrcmpiA(g_pl[i].name, name)) clash = 1;
            if (!clash) break;
            _snprintf(name, sizeof(name), "%s (%d)", base, k++);
        } }
    {   int id = -1, late = g_state != MP_HOSTING_LOBBY;
        for (i = 0; i < 16; i++)   /* a mayor who comes back under the same name gets their id back */
            if (g_gone[i].used && !lstrcmpiA(g_gone[i].name, name) && !pl_by_id(g_gone[i].id)) { id = g_gone[i].id; g_gone[i].used = 0; }
        p = pl_add(id >= 0 ? id : g_next_id++, conn, name, 0);
        if (!p) { net_close(conn, 0); return; }
        p->late = late;
        put32(w, (DWORD)p->id); put32(w + 4, MP_PROTO_VERSION); put32(w + 8, late ? MPW_LATE : 0);
        net_send(conn, MPF_WELCOME, w, 12, NULL, 0);
        mp_log("HELLO> \"%s\" from %s accepted as player %d%s%s", name, net_peer(conn), p->id, id >= 0 ? " (returning, same id)" : "",
               late ? " (late: the session runs, the city comes at the next turn)" : "");
        {   mp_player_t o; pl_public(p, &o); ev(MP_EV_PLAYER_JOINED, &o); }
        if (late) notice_tr(SC3KEY("mp.joined_late"), "%s se uni\xf3 a la partida en curso: todos recargan la ciudad en el pr\xf3ximo turno",
                            "%s joined the running session: everyone reloads the city at the next turn", name);
        else notice_tr(SC3KEY("mp.joined"), "%s se uni\xf3", "%s joined", name);
    }
    players_broadcast();
}

static void host_on_frame(mp_in_t *m) {
    player_t *p = pl_by_conn(m->conn);
    switch (m->type) {
    case MPN_ACCEPTED: {
        int i;
        for (i = 0; i < NET_MAX_CONN; i++) if (!g_pend[i].used) {
            g_pend[i].used = 1; g_pend[i].conn = m->conn; g_pend[i].t = GetTickCount();
            lstrcpynA(g_pend[i].peer, (const char *)m->data, sizeof(g_pend[i].peer));
            break;
        }
        break; }
    case MPF_HELLO:
        if (p) break;   /* a second HELLO from a player: ignore */
        host_on_hello(m->conn, m->data, m->len);
        break;
    case MPF_READY:
        if (!p || g_state != MP_TRANSFER) break;
        if (m->len >= 1 && m->data[0] == 1) {
            p->ready = 1;
            mp_log("READY> player %d \"%s\" loaded the city (%lu ms after start)", p->id, p->name, GetTickCount() - g_transfer_t0);
            g_status_dirty = 1;
            players_broadcast();
            host_send_start_if_ready();
        } else {
            char why[300];
            _snprintf(why, sizeof(why), "%s could not load the city: %s", p->name, m->len > 1 ? (const char *)m->data + 1 : "?");
            notice_tr(SC3KEY("mp.cant_load_p"), "%s no pudo cargar la ciudad: %s", "%s could not load the city: %s", p->name,
                      m->len > 1 ? (const char *)m->data + 1 : "?");
            net_close(p->conn, 1);
            pl_remove(p, why);
            players_broadcast();
            host_send_start_if_ready();
        }
        break;
    case MPF_CHAT:
        if (p && m->len >= 4) {
            BYTE id[4];
            char t[256];
            mp_chat_t c;
            int i, n = 0;
            const char *s;
            for (s = (const char *)m->data + 4; *s && n < 200; s++) if ((unsigned char)*s >= 32 && *s != 127) t[n++] = *s;
            t[n] = 0;
            if (!n) break;
            put32(id, (DWORD)p->id);
            for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host) net_send(g_pl[i].conn, MPF_CHAT, id, 4, t, (DWORD)n);
            mp_log("CHAT> %d \"%s\": %s", p->id, p->name, t);
            c.player_id = p->id; c.name = p->name; c.text = t;
            ev(MP_EV_CHAT, &c);
        }
        break;
    case MPF_BYE:
    case MPN_CLOSED: {
        int i;
        char why[400];
        for (i = 0; i < NET_MAX_CONN; i++) if (g_pend[i].used && g_pend[i].conn == m->conn) g_pend[i].used = 0;
        if (!p) break;
        if (m->type == MPF_BYE) _snprintf(why, sizeof(why), "left");
        else _snprintf(why, sizeof(why), "connection lost: %s", (const char *)m->data);
        if (m->type == MPF_BYE) net_close(m->conn, 0);
        {   int xfer = p->in_transfer && !p->ready && g_state == MP_TRANSFER;
            char loc[600], en[600];
            if (m->type == MPF_BYE && m->len > 1 && !strncmp((const char *)m->data + 1, "fired", 5)) {   /* mpmodal */
                _snprintf(en, sizeof(en) - 1, "%s was fired and left the session", p->name);
                _snprintf(loc, sizeof(loc) - 1, TRL(SC3KEY("mp.left_fired"), "%s fue despedido y dej\xf3 la partida", "%s was fired and left the session"), p->name);
            } else if (m->type == MPF_BYE) {
                _snprintf(en, sizeof(en) - 1, "%s left%s", p->name, xfer ? " during the city transfer" : "");
                _snprintf(loc, sizeof(loc) - 1, xfer ? TRL(SC3KEY("mp.left_xfer"), "%s se fue durante el env\xedo de la ciudad", "%s left during the city transfer")
                                                     : TRL(SC3KEY("mp.left"), "%s se fue", "%s left"), p->name);
            } else {
                _snprintf(en, sizeof(en) - 1, "%s connection lost: %s%s", p->name, (const char *)m->data, xfer ? " during the city transfer" : "");
                _snprintf(loc, sizeof(loc) - 1, xfer ? TRL(SC3KEY("mp.lost_p_xfer"), "%s perdi\xf3 la conexi\xf3n durante el env\xedo de la ciudad (%s)", "%s lost the connection during the city transfer (%s)")
                                                     : TRL(SC3KEY("mp.lost_p"), "%s perdi\xf3 la conexi\xf3n (%s)", "%s lost the connection (%s)"), p->name, (const char *)m->data);
            }
            en[sizeof(en) - 1] = loc[sizeof(loc) - 1] = 0;
            notice2(loc, en);
        }
        pl_remove(p, why);
        players_broadcast();
        host_send_start_if_ready();
        break; }
    case MPN_SENT_FILE:
        if (p) mp_log("XFER> city sent to player %d \"%s\" (%lu ms after start)", p->id, p->name, GetTickCount() - g_transfer_t0);
        break;
    case MPF_CMD: case MPF_HASH:
        if (p && !p->late) turn_on_frame(p->id, m->type, m->data, m->len);
        break;
    case MPF_HOLD:   /* mpmodal: a guest's holding dialog opened / closed */
        if (p && m->len >= 4) { hold_set(p, (int)get32(m->data)); holds_broadcast(); }
        break;
    default:
        mp_log("FRAME> unexpected type %d (%lu bytes) from conn %d", m->type, m->len, m->conn);
        break;
    }
}

static void guest_on_frame(mp_in_t *m) {
    if (m->conn != g_host_conn) return;   /* stale event of an old connection */
    switch (m->type) {
    case MPN_CONNECTED: {
        int ml;
        char *mf = manifest_build(&ml);
        BYTE hdr[4] = { MP_PROTO_VERSION & 0xff, MP_PROTO_VERSION >> 8, 0, 0 };
        char nl[MP_NAME_MAX + 8];
        int nn = _snprintf(nl, sizeof(nl), "name=%s\n", g_my_name);
        char *buf = (char *)malloc(nn + ml + 1);
        if (buf) {
            memcpy(buf, nl, nn); memcpy(buf + nn, mf, ml); buf[nn + ml] = 0;
            net_send(g_host_conn, MPF_HELLO, hdr, 4, buf, (DWORD)(nn + ml + 1));
            free(buf);
        }
        free(mf);
        mp_log("JOIN> connected to %s, HELLO sent (%d manifest bytes)", (const char *)m->data, ml);
        break; }
    case MPF_WELCOME:
        if (m->len >= 4) g_my_id = (int)get32(m->data);
        mp_log("JOIN> welcomed as player %d%s", g_my_id, m->len >= 12 && (get32(m->data + 8) & MPW_LATE) ? " (the session runs: the city comes at the next turn)" : "");
        notice_tr(SC3KEY("mp.joined_as"), "Te uniste a la partida como jugador %d", "Joined the session as player %d", g_my_id);
        if (m->len >= 12 && (get32(m->data + 8) & MPW_LATE))
            notice_tr(SC3KEY("mp.late_wait"), "La partida est\xe1 en curso: el anfitri\xf3n env\xed" "a la ciudad en el pr\xf3ximo turno",
                      "The session is running: the host sends the city at the next turn");
        g_status_dirty = 1;
        break;
    case MPF_REJECT:
        {   char loc[1200], en[1200];
            reject_text((const char *)m->data, 1, loc, sizeof(loc));
            reject_text((const char *)m->data, 0, en, sizeof(en));
            sess_reset();
            fail_tr(SC3KEY("mp.refused"), "El anfitri\xf3n rechaz\xf3 la conexi\xf3n: %s", "The host refused: %s", loc);
            _snprintf(g_err_en, sizeof(g_err_en) - 1, "The host refused: %s", en);   /* English detail for log readers */
            mp_log("ERROR> (English) %s", g_err_en);
            g_status_dirty = 1;
        }
        break;
    case MPF_PLAYERS:
        players_apply(m->data, m->len);
        break;
    case MPF_CITY_BEGIN: {
        char dir[MAX_PATH], base[MAX_PATH], safe[MP_NAME_MAX + 8], fb[MAX_PATH];
        if (m->len < 8) break;
        rx_abort();
        g_rx_total = get32(m->data);
        g_rx_got = 0;
        lstrcpynA(fb, (const char *)m->data + 8, sizeof(fb));
        file_safe(base, sizeof(base), fb);
        if (!base[0]) lstrcpyA(base, "Untitled");
        file_safe(safe, sizeof(safe), g_my_name);
        mp_cities_dir(dir, sizeof(dir));
        _snprintf(g_rx_final, sizeof(g_rx_final), "%s\\%s (mp %s).sc3", dir, base, safe);
        _snprintf(g_rx_part, sizeof(g_rx_part), "%s.part", g_rx_final);
        g_rx = CreateFileA(g_rx_part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_rx == INVALID_HANDLE_VALUE) {
            DWORD e = GetLastError();
            g_rx_part[0] = 0;
            guest_abort(SC3KEY("mp.err_rxwrite"), "No se pudo guardar la ciudad recibida en %s (error %lu)", "cannot write the received city to %s (error %lu)", g_rx_final, e);
            break;
        }
        g_transfer_t0 = GetTickCount();
        mp_log("XFER> receiving \"%s\", %lu bytes -> %s", fb, g_rx_total, g_rx_part);
        notice_tr(SC3KEY("mp.receiving"), "Recibiendo la ciudad \"%s\" (%lu KB)", "Receiving the city \"%s\" (%lu KB)", fb, g_rx_total >> 10);
        set_state(MP_TRANSFER);
        break; }
    case MPF_CITY_CHUNK: {
        DWORD off, n, w;
        if (g_rx == INVALID_HANDLE_VALUE || m->len < 4) break;
        off = get32(m->data);
        n = m->len - 4;
        if (off != g_rx_got || off + n > g_rx_total) {
            guest_abort(SC3KEY("mp.err_chunk"), "El env\xedo de la ciudad se cort\xf3 (bloque en el byte %lu, se esperaba %lu)", "city transfer broken (chunk at byte %lu, expected %lu)", off, g_rx_got);
            break;
        }
        if (!WriteFile(g_rx, m->data + 4, n, &w, NULL) || w != n) {
            guest_abort(SC3KEY("mp.err_rxfail"), "No se pudo escribir la ciudad recibida (error %lu)", "writing the received city failed (error %lu)", GetLastError());
            break;
        }
        g_rx_got += n;
        break; }
    case MPF_CITY_END: {
        BYTE sha[32];
        DWORD size;
        if (g_rx == INVALID_HANDLE_VALUE || m->len < 32) break;
        CloseHandle(g_rx); g_rx = INVALID_HANDLE_VALUE;
        size = 0;
        if (g_rx_got != g_rx_total || !sha256_file(g_rx_part, sha, &size) || size != g_rx_total || memcmp(sha, m->data, 32)) {
            guest_abort(SC3KEY("mp.err_damaged"), "La ciudad recibida lleg\xf3 da\xf1" "ada (%lu de %lu bytes, SHA-256 %s)", "the received city is damaged (got %lu of %lu bytes, SHA-256 %s)",
                        g_rx_got, g_rx_total, size == g_rx_total ? "differs" : "not checked");
            break;
        }
        if (!MoveFileExA(g_rx_part, g_rx_final, MOVEFILE_REPLACE_EXISTING)) {
            guest_abort(SC3KEY("mp.err_rename"), "No se pudo renombrar %s (error %lu)", "cannot rename %s (error %lu)", g_rx_part, GetLastError());
            break;
        }
        g_rx_part[0] = 0;
        memcpy(g_rx_sha, sha, 32);
        mp_log("XFER> city received in %lu ms, %lu bytes, SHA-256 matches", GetTickCount() - g_transfer_t0, size);
        g_rx_loading = 1;
        PostMessageA(g_mp_hwnd, WM_MP_LOAD, 0, 0);
        break; }
    case MPF_START: {
        BYTE *c;
        if (m->len < 12) break;
        mp_log("START> seed 0x%08lX, start day %ld, turn %lu day(s)", get32(m->data), (long)get32(m->data + 4), get32(m->data + 8));
        set_state(MP_RUNNING);
        g_go_news = 0; g_go_resync = 0;   /* mpgameover: the host's next city runs */
        notice_tr(SC3KEY("mp.started"), "La partida empez\xf3", "The session has started");
        c = city_get();
        if (g_start_unpause && c) {
            long d = city_pause_depth(c), k;
            for (k = 0; k < d && k < 8; k++) city_post(0xc2a35d80, 0);
            mp_log("START> unpause: depth was %ld, my day %ld", d, city_day(c));
        }
        if (m->len >= 24) mp_det_dispref_set(get32(m->data + 20) != 0, "the host's START");   /* mpdis2 */
        if (m->len >= 20)   /* phase 2 START: delay + epoch; a v1 host sends 12 bytes and no turns run */
            turn_on_start(get32(m->data), (long)get32(m->data + 4), (int)get32(m->data + 8), (int)get32(m->data + 12), get32(m->data + 16));
        break; }
    case MPF_CHAT:
        if (m->len >= 4) {
            int id = (int)get32(m->data);
            player_t *p = pl_by_id(id);
            mp_chat_t c;
            c.player_id = id; c.name = p ? p->name : "?"; c.text = (const char *)m->data + 4;
            mp_log("CHAT> %d \"%s\": %s", id, c.name, c.text);
            ev(MP_EV_CHAT, &c);
        }
        break;
    case MPF_BYE:
    case MPN_CLOSED: {
        int was = g_state, welcomed = g_my_id >= 0;   /* read both before sess_reset clears them */
        char reason[300];
        if (was == MP_ERROR || was == MP_IDLE) break;
        lstrcpynA(reason, (const char *)m->data, sizeof(reason));   /* the net layer's reason, English detail */
        sess_reset();
        if (m->type == MPF_BYE && m->len > 1 && !strncmp((const char *)m->data + 1, "fired quit", 10))   /* mpgameover */
            fail_tr(SC3KEY("mp.go_host_quit"), "El anfitri\xf3n eligi\xf3 Salir de SimCity 3000: la partida termin\xf3", "The host picked Quit SimCity 3000: the session is over");
        else if (m->type == MPF_BYE && m->len > 1 && !strncmp((const char *)m->data + 1, "fired", 5))   /* mpmodal (an older host) */
            fail_tr(SC3KEY("mp.host_fired"), "El anfitri\xf3n fue despedido: la partida termin\xf3", "The host was fired: the session is over");
        else if (m->type == MPF_BYE)
            fail_tr(SC3KEY("mp.host_ended"), "El anfitri\xf3n termin\xf3 la partida", "The host ended the session");
        else if (was == MP_JOINING && !welcomed && strstr(reason, "cannot connect") && strstr(reason, "no answer"))   /* mpinet */
            fail_tr(SC3KEY("mp.cant_join_timeout"), "El anfitri\xf3n no contesta en el puerto %d. Si juega fuera de tu red, tiene que abrir ese puerto en su router (gu\xed" "a: reenv\xedo de puertos / UPnP) y permitir el juego en el Firewall",
                    "The host does not answer on port %d. If they play outside your network, they must open that port on their router (guide: port forwarding / UPnP) and allow the game in the firewall", g_port);
        else if (was == MP_JOINING && !welcomed && strstr(reason, "nobody is hosting"))   /* mpinet */
            fail_tr(SC3KEY("mp.cant_join_refused"), "En esa direcci\xf3n nadie hospeda en el puerto %d: revisa la direcci\xf3n y el puerto, o espera a que el anfitri\xf3n pulse Hospedar",
                    "Nobody is hosting on port %d at that address: check the address and the port, or wait until the host clicks Host", g_port);
        else if (was == MP_JOINING && !welcomed)
            fail_tr(SC3KEY("mp.cant_join_net"), "No se pudo unir: %s", "Could not join: %s", reason);
        else if (was == MP_TRANSFER)
            fail_tr(SC3KEY("mp.lost_host_xfer"), "Se perdi\xf3 la conexi\xf3n con el anfitri\xf3n durante el env\xedo de la ciudad (%s)",
                    "Lost the connection to the host during the city transfer (%s)", reason);
        else
            fail_tr(SC3KEY("mp.lost_host"), "Se perdi\xf3 la conexi\xf3n con el anfitri\xf3n (%s)", "Lost the connection to the host (%s)", reason);
        if (was == MP_RUNNING && !(hold_local_kind() == MP_HOLD_GAMEOVER))
            notice_tr(SC3KEY("mp.play_alone"), "Puedes seguir jugando esta ciudad por tu cuenta", "You can keep playing this city on your own");
        if (hold_local_kind() == MP_HOLD_GAMEOVER) {   /* mpgameover: nobody picks for this mayor any more */
            mp_log("GAMEOVER> the session ended while my fired window waited: it takes my pick again");
            notice_tr(SC3KEY("mp.go_yours"), "Tu ventana de despido vuelve a funcionar: elige t\xfa", "Your fired window works again: you pick");
        }
        break; }
    case MPF_GAMEOVER:   /* mpgameover: the host's pick */
        if (m->len >= 4) {
            int c = (int)get32(m->data);
            player_t *h = NULL;
            int i;
            for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].is_host) h = &g_pl[i];
            g_go_news = c == 1 || c == 2 ? c : 0;
            g_status_dirty = 1;
            mp_log("GAMEOVER> the host picked %s", c == 1 ? "Load City" : c == 2 ? "New City" : "nothing yet (its fired window is back)");
            if (c == 1)
                notice_tr(SC3KEY("mp.go_news_load"), "%s eligi\xf3 Cargar ciudad: la ciudad que cargue ser\xe1 la de todos", "%s picked Load City: the city they load is everyone's", h ? h->name : "?");
            else if (c == 2)
                notice_tr(SC3KEY("mp.go_news_new"), "%s eligi\xf3 Nueva ciudad: cuando empiece, ser\xe1 la de todos", "%s picked New City: once it runs, it is everyone's", h ? h->name : "?");
            else
                notice_tr(SC3KEY("mp.go_news_back"), "%s volvi\xf3 a la ventana de despido: sigue eligiendo", "%s is back at the fired window: still picking", h ? h->name : "?");
        }
        break;
    case MPF_HOLD:
        holds_apply(m->data, m->len);
        break;
    case MPF_TURN: case MPF_RESYNC:
        if (m->type == MPF_RESYNC && m->len > 9 && !strncmp((const char *)m->data + 4, "join\t", 5))
            notice_tr(SC3KEY("mp.resync_join"), "%s entra a la partida: recargando la ciudad del anfitri\xf3n",
                      "%s is joining: reloading the host's city", (const char *)m->data + 9);
        if (m->type == MPF_RESYNC && m->len > 13 && !strncmp((const char *)m->data + 4, "gameover\t", 9)) {   /* mpgameover */
            g_go_resync = 1;
            notice_tr(SC3KEY("mp.go_city_comes"), "Llega la nueva ciudad del anfitri\xf3n: la partida sigue en ella", "The host's new city is on its way: the session goes on there");
        }
        if (m->type == MPF_RESYNC && g_state == MP_RUNNING) set_state(MP_RESYNC);
        turn_on_frame(0, m->type, m->data, m->len);
        if (m->type == MPF_RESYNC && hold_local_kind() == MP_HOLD_GAMEOVER) {
            /* mpgameover: this city is replaced by the host's; the fired window closes with no choice, and this city's
             * clock stays stopped until the load (the advisor would otherwise run on a city nobody plays) */
            mp_log("GAMEOVER> the host's city comes: closing my fired window");
            turn_freeze("game over: the host's city comes");
            hold_gameover_close();
        } else if (m->type == MPF_RESYNC && g_go_resync) turn_freeze("game over: the host's city comes");
        break;
    default:
        mp_log("FRAME> unexpected type %d (%lu bytes) from the host", m->type, m->len);
        break;
    }
}

void sess_pump(void) {
    mp_in_t *m;
    int n = 0;
    while ((m = net_take()) != NULL) {
        __try {
            if (g_role == 1) host_on_frame(m);
            else if (g_role == 2) guest_on_frame(m);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            mp_log("!!! frame type %d threw 0x%08lX", m->type, GetExceptionCode());
        }
        free(m);
        if (++n >= 256) { mp_post_pump(); break; }   /* let the game breathe; the rest next message */
    }
}

/* ------------------------------------------------------------------ tick (250 ms) */
static void auto_actions(void) {
    DWORD now = GetTickCount();
    if (!g_first_tick) g_first_tick = now;
    if (g_auto[0] && !g_auto_done && (city_get() || now - g_first_tick > 20000)) {
        char a[300], *f[4] = { 0 }, *p;
        int n = 0, rc = 0;
        g_auto_done = 1;
        lstrcpynA(a, g_auto, sizeof(a));
        for (p = a; p && n < 4; n++) { f[n] = p; p = strchr(p, ':'); if (p) *p++ = 0; }
        if (!_stricmp(f[0], "host") && n >= 2) rc = mp_host(atoi(f[1]), n >= 3 ? f[2] : g_cfg_name);
        else if (!_stricmp(f[0], "join") && n >= 3) rc = mp_join(f[1], atoi(f[2]), n >= 4 ? f[3] : g_cfg_name);
        mp_log("AUTO> %s -> %d %s", g_auto, rc, rc ? g_err : "");
    }
    if (g_autostart >= 0 && !g_autostart_done && g_role == 1 && g_state == MP_HOSTING_LOBBY && pl_count(1) >= g_autostart && city_get()) {
        g_autostart_done = 1;
        mp_log("AUTO> %d guest(s) in the lobby: start -> %d", pl_count(1), mp_start());
    }
    if (g_autochat[0] && !g_autochat_done && ((g_role == 2 && g_my_id >= 0) || (g_role == 1 && pl_count(1) > 0))) {
        g_autochat_done = 1;
        mp_chat(g_autochat);
    }
}

static void gameover_tick(void);
void sess_tick(void) {
    DWORD now = GetTickCount();
    int i;
    static int was_running;
    auto_actions();
    router_tick();   /* mpinet */
    if (g_state != MP_IDLE && city_get()) hold_install();   /* mpmodal: once, chained to what the slots hold */
    hold_tick();                                             /* mpgameover: a pending close of the fired window */
    if (g_role == 1 && g_go) gameover_tick();
    if ((g_state == MP_RUNNING) != was_running) { was_running = g_state == MP_RUNNING; if (was_running) hold_session_start(); }
    turn_tick();
    if (g_role == 1) {
        for (i = 0; i < NET_MAX_CONN; i++)   /* a connection that sends no HELLO in 15 s */
            if (g_pend[i].used && (LONG)(now - g_pend[i].t) > 15000) {
                mp_log("HELLO> none from %s in 15 s, closed", g_pend[i].peer);
                net_close(g_pend[i].conn, 0);
                g_pend[i].used = 0;
            }
        if (pl_count(1) && (LONG)(now - g_last_players) >= 2000) players_broadcast();
        for (i = 0; i < MP_MAX_PLAYERS; i++) {   /* mpinet: recent round-trip high per guest (input delay at START) */
            player_t *p = &g_pl[i];
            int r;
            if (!p->used || p->is_host) continue;
            r = net_rtt(p->conn);
            if (p->rtt_hi > 0) p->rtt_hi -= (p->rtt_hi + 63) / 64;
            if (r > p->rtt_hi) p->rtt_hi = r;
        }
        if (g_state == MP_RUNNING && turn_active()) {   /* mprejoin: late players get the city at the next boundary */
            player_t *late = NULL;
            for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host && g_pl[i].late) late = &g_pl[i];
            if (late && turn_hostonly()) {
                if (!g_late_req_t || now - g_late_req_t > 10000) {
                    g_late_req_t = now;
                    mp_log("JOIN> player %d \"%s\" waits: a host-only disaster runs, its resync brings the city", late->id, late->name);
                }
            } else if (late) {
                char why[MP_NAME_MAX + 8];
                _snprintf(why, sizeof(why), "join\t%s", late->name);
                why[sizeof(why) - 1] = 0;
                if (!g_late_req_t || now - g_late_req_t > 10000) mp_log("JOIN> asking for the join resync (player %d \"%s\")", late->id, late->name);
                g_late_req_t = now;
                turn_resync_request(why);   /* idempotent while one is pending */
            }
        }
    }
    {   /* idle games write the file again when their city changes (loaded / replaced), not only once at start */
        static BYTE *seen_city;
        BYTE *c = city_get();
        if (c != seen_city) { seen_city = c; g_status_dirty = 1; }
    }
    if (g_status_dirty || (g_state != MP_IDLE && now - g_last_status >= 1000)) status_write();
}

/* tests (mprejoin): every writable section of every module mapped from the game's Apps folder or the mods folder, one file each
 * <dir>\<pid>_<MODULE>_<section>_<va>.bin, so two peers paused at the same boundary can be compared offline for state
 * that the city file does not carry (process history) */
static void data_dump(const char *dir) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    MODULEENTRY32 me;
    char exedir[MAX_PATH], *s;
    int files = 0;
    GetModuleFileNameA(NULL, exedir, sizeof(exedir));
    if ((s = strrchr(exedir, '\\')) != NULL) *s = 0;
    CreateDirectoryA(dir, NULL);
    me.dwSize = sizeof(me);
    if (snap != INVALID_HANDLE_VALUE && Module32First(snap, &me)) {
        do {
            BYTE *b = me.modBaseAddr;
            IMAGE_NT_HEADERS *nt;
            IMAGE_SECTION_HEADER *sh;
            int i;
            if (!same_dir(me.szExePath, exedir) && !same_dir(me.szExePath, g_mp_dir)) continue;   /* game DLLs + mods */
            __try {
                nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
                sh = IMAGE_FIRST_SECTION(nt);
                for (i = 0; i < nt->FileHeader.NumberOfSections; i++, sh++) {
                    char path[MAX_PATH], nm[9];
                    HANDLE f;
                    DWORD w;
                    if (!(sh->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
                    memcpy(nm, sh->Name, 8); nm[8] = 0;
                    _snprintf(path, sizeof(path), "%s\\%lu_%s_%s_%08lX.bin", dir, GetCurrentProcessId(), me.szModule,
                              nm[0] == '.' ? nm + 1 : nm, (DWORD)b + sh->VirtualAddress);
                    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
                    if (f == INVALID_HANDLE_VALUE) continue;
                    WriteFile(f, b + sh->VirtualAddress, sh->Misc.VirtualSize, &w, NULL);
                    CloseHandle(f);
                    files++;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) { }
        } while (Module32Next(snap, &me));
    }
    if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
    mp_log("CTL> datadump: %d section(s) written to %s", files, dir);
}

/* tests (mpchat): "uiopen" opens the Multiplayer window as the globe button does. sc3mp_ui.c is linked weakly (sc3mp.c) */
void __cdecl mp_ui_open_none(void) { mp_log("CTL> uiopen: no ui part linked"); }
void __cdecl mp_ui_open(void);
#pragma comment(linker, "/alternatename:_mp_ui_open=_mp_ui_open_none")
/* tests (mpwinclose): "uiclose" = the window's Close button */
void __cdecl mp_ui_close_none(void) { mp_log("CTL> uiclose: no ui part linked"); }
void __cdecl mp_ui_close(void);
#pragma comment(linker, "/alternatename:_mp_ui_close=_mp_ui_close_none")

void sess_ctl(const char *line) {
    char a[512], *arg[4] = { 0 }, *p;
    int n = 0, rc = 0;
    lstrcpynA(a, line, sizeof(a));
    for (p = a; p && *p && n < 4; n++) {
        while (*p == ' ') p++;
        arg[n] = p;
        if (n == 0 && (!_strnicmp(p, "chat ", 5))) { arg[1] = p + 5; p[4] = 0; n = 2; break; }
        p = strchr(p, ' ');
        if (p) *p++ = 0;
    }
    if (!n) return;
    if (!_stricmp(arg[0], "host")) rc = mp_host(arg[1] ? atoi(arg[1]) : g_cfg_port, arg[2] ? arg[2] : g_cfg_name);
    else if (!_stricmp(arg[0], "join")) rc = mp_join(arg[1] ? arg[1] : "127.0.0.1", arg[2] ? atoi(arg[2]) : g_cfg_port, arg[3] ? arg[3] : g_cfg_name);
    else if (!_stricmp(arg[0], "start")) rc = mp_start();
    else if (!_stricmp(arg[0], "chat")) mp_chat(arg[1] ? arg[1] : "");
    else if (!_stricmp(arg[0], "leave")) mp_leave();
    else if (!_stricmp(arg[0], "status")) g_status_dirty = 1;
    else if (!_stricmp(arg[0], "uiopen")) mp_ui_open();
    else if (!_stricmp(arg[0], "router")) rc = mp_router(arg[1] ? atoi(arg[1]) : 1);   /* mpinet: the window's button */
    else if (!_stricmp(arg[0], "uiclose")) mp_ui_close();
    else if (!_stricmp(arg[0], "datadump") && arg[1]) data_dump(line + (arg[1] - a));   /* tests (mprejoin) */
    else if (!_stricmp(arg[0], "load") && arg[1] && g_state == MP_IDLE) {   /* tests (mprejoin): the game's own Load, outside a session */
        rc = game_cmd(1, line + (arg[1] - a)) ? 0 : 1;
        mp_log("CTL> load \"%s\": %s", line + (arg[1] - a), rc ? "FAILED" : "ok");
    }
    else if (!_stricmp(arg[0], "manifest")) {   /* tests: <dir>\sc3mp_manifest_<pid>.txt = what this game sends in HELLO */
        int ml;
        char *mf = manifest_build(&ml), path[MAX_PATH];
        HANDLE f;
        DWORD w;
        _snprintf(path, sizeof(path), "%s\\sc3mp_manifest_%lu.txt", g_mp_dir, GetCurrentProcessId());
        f = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, mf, (DWORD)ml, &w, NULL); CloseHandle(f); }
        free(mf);
    }
    else if (hold_ctl(line)) { }   /* sc3mp_hold.c test lines (dialog budget, endmodal, fundsat) */
    else if (turn_ctl(line)) { }   /* sc3mp_turn.c test lines (saveat, poke, tool, road, funding, ordinance, pause, resume) */
    else mp_log("CTL> unknown command \"%s\"", arg[0]);
    mp_log("CTL> %s -> %d %s", arg[0], rc, rc ? g_err : "");
    g_status_dirty = 1;
}

/* ------------------------------------------------------------------ init / exit */
void sess_init(void) {
    char v[300];
    DWORD n = sizeof(v);
    g_exe = (BYTE *)GetModuleHandleA(NULL);
    g_cfg_port = GetPrivateProfileIntA("mp", "port", MP_DEFAULT_PORT, g_mp_ini);
    if (g_cfg_port <= 0 || g_cfg_port > 65535) g_cfg_port = MP_DEFAULT_PORT;
    /* the default name is NOT the Windows user name: it would go to every other player */
    (void)n;
    GetPrivateProfileStringA("mp", "name", "Mayor", v, sizeof(v), g_mp_ini);
    clean_name(g_cfg_name, v);
    g_turn_days = GetPrivateProfileIntA("mp", "turn_days", 1, g_mp_ini);
    if (g_turn_days < 1) g_turn_days = 1;
    g_start_unpause = GetPrivateProfileIntA("mp", "start_unpause", 1, g_mp_ini) ? 1 : 0;
    g_cfg_rejoin = GetPrivateProfileIntA("mp", "rejoin", 1, g_mp_ini) ? 1 : 0;
    g_cfg_delay_auto = GetPrivateProfileIntA("mp", "delay_auto", 1, g_mp_ini) ? 1 : 0;   /* mpinet */
    g_cfg_turn_ms = GetPrivateProfileIntA("mp", "delay_turn_ms", 170, g_mp_ini);
    g_cfg_margin_ms = GetPrivateProfileIntA("mp", "delay_margin_ms", 100, g_mp_ini);
    if (GetEnvironmentVariableA("SC3MP_DELAY_AUTO", v, sizeof(v))) g_cfg_delay_auto = atoi(v) ? 1 : 0;
    g_cfg_start_lag = GetPrivateProfileIntA("mp", "start_lag", 1, g_mp_ini) ? 1 : 0;
    if (GetEnvironmentVariableA("SC3MP_START_LAG", v, sizeof(v))) g_cfg_start_lag = atoi(v) ? 1 : 0;
    /* turn engine (stream mpturn): input delay in turns, clock timer period, credit pacing, hash per turn, resync on a
     * hash mismatch, a log line per boundary */
    turn_set_config(GetPrivateProfileIntA("mp", "delay", 2, g_mp_ini), GetPrivateProfileIntA("mp", "period_ms", 10, g_mp_ini),
                    GetPrivateProfileIntA("mp", "credit", 1, g_mp_ini), GetPrivateProfileIntA("mp", "hash", 1, g_mp_ini),
                    GetPrivateProfileIntA("mp", "auto_resync", 1, g_mp_ini), GetPrivateProfileIntA("mp", "hash_log", 0, g_mp_ini));
    if (GetEnvironmentVariableA("SC3MP_DELAY", v, sizeof(v)) && atoi(v) >= 0)   /* mpinet: tests */
        turn_set_config(atoi(v), GetPrivateProfileIntA("mp", "period_ms", 10, g_mp_ini),
                        GetPrivateProfileIntA("mp", "credit", 1, g_mp_ini), GetPrivateProfileIntA("mp", "hash", 1, g_mp_ini),
                        GetPrivateProfileIntA("mp", "auto_resync", 1, g_mp_ini), GetPrivateProfileIntA("mp", "hash_log", 0, g_mp_ini));
    GetPrivateProfileStringA("mp", "compare_ini", g_compare_ini, g_compare_ini, sizeof(g_compare_ini), g_mp_ini);
    GetPrivateProfileStringA("mp", "ignore_files", "", g_ignore_files, sizeof(g_ignore_files), g_mp_ini);
    GetPrivateProfileStringA("mp", "ignore_env", "", g_ignore_env, sizeof(g_ignore_env), g_mp_ini);
    if (GetPrivateProfileStringA("mp", "ignore_ini", "", v, sizeof(v), g_mp_ini) && v[0]) {
        size_t l = strlen(g_ignore_ini);
        if (l + strlen(v) + 2 < sizeof(g_ignore_ini)) { g_ignore_ini[l] = ','; lstrcpyA(g_ignore_ini + l + 1, v); }
    }
    if (GetEnvironmentVariableA("SC3MP_AUTO", g_auto, sizeof(g_auto))) mp_log("AUTO> %s (once the game is up)", g_auto);
    if (GetEnvironmentVariableA("SC3MP_AUTOSTART", v, sizeof(v))) g_autostart = atoi(v);
    GetEnvironmentVariableA("SC3MP_AUTOCHAT", g_autochat, sizeof(g_autochat));
    mp_log("INI> port %d, name \"%s\", turn %d day(s), compare_ini %s", g_cfg_port, g_cfg_name, g_turn_days, g_compare_ini);
}

void sess_exit(void) {
    int i;
    upnp_exit();   /* mpinet: never leave a mapping on the router */
    if (g_state == MP_IDLE) return;
    mp_log("EXIT> the game window is closing, state %s", k_state_name[g_state]);
    if (g_role == 1) {
        BYTE r = MPB_HOSTEND;
        for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host)
            net_send(g_pl[i].conn, MPF_BYE, &r, 1, "the host closed the game", 24);
    } else if (g_role == 2 && g_host_conn >= 0) {
        BYTE r = MPB_EXIT;
        net_send(g_host_conn, MPF_BYE, &r, 1, "closed the game", 15);
    }
    net_flush(400);
    rx_abort();
    if (g_send_file[0]) DeleteFileA(g_send_file);
}

/* ------------------------------------------------------------------ helpers for the turn parts (stream mpturn) */
BYTE *mp_city(void) { return city_get(); }
int mp_my_id(void) { return g_my_id; }   /* mpundo: sc3mp_cmd.c (whose undo refusal to show) */
int   mp_city_post(DWORD id, DWORD arg) { return city_post(id, arg); }
int   mp_role(void) { return g_role; }
/* the GZ message server (vtable GZServiceD+0x14618), as city_post finds it */
BYTE *mp_msg_server(void) {
    typedef int (__fastcall *GETSVC)(void *self, void *edx, DWORD a, DWORD b, void **out);
    HMODULE gzsvc = GetModuleHandleA("GZServiceD.dll");
    void *fw, *srv = NULL;
    if (!gzsvc) return NULL;
    __try {
        fw = *(void **)(g_exe + 0xFAB74);
        if (!fw) return NULL;
        ((GETSVC)(*(DWORD **)fw)[0x10 / 4])(fw, NULL, 0x64063387, 0xC1085722, &srv);
        if (!srv || *(DWORD *)srv != (DWORD)gzsvc + 0x14618) return NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
    return (BYTE *)srv;
}
int mp_city_post4(const DWORD *msg) {
    typedef int (__fastcall *POST)(void *self, void *edx, DWORD *msg, int now);
    BYTE *srv = mp_msg_server();
    DWORD m[4];
    if (!srv) return 0;
    memcpy(m, msg, 16);
    __try { ((POST)(*(DWORD **)srv)[0x10 / 4])(srv, NULL, m, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return 1;
}
int mp_game_save(const char *path) { return game_cmd(0, path); }
void mp_send_host(int type, const void *a, DWORD alen, const void *b, DWORD blen) {
    if (g_role == 2 && g_host_conn >= 0) net_send(g_host_conn, type, a, alen, b, blen);
}
void mp_broadcast(int type, const void *a, DWORD alen, const void *b, DWORD blen) {
    int i;
    if (g_role != 1) return;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && !g_pl[i].is_host && !g_pl[i].late) net_send(g_pl[i].conn, type, a, alen, b, blen);
}
/* host: the guests in the turns (a late player is not, until the join resync sends it the city) */
int mp_guest_ids(int *ids, int max) {
    int i, n = 0;
    for (i = 0; i < MP_MAX_PLAYERS && n < max; i++) if (g_pl[i].used && !g_pl[i].is_host && !g_pl[i].late) ids[n++] = g_pl[i].id;
    return n;
}
void mp_notice(const char *key, const char *s_es, const char *s_en, ...) {
    char loc[400], en[400];
    va_list ap;
    va_start(ap, s_en); _vsnprintf(en, sizeof(en) - 1, s_en, ap); va_end(ap); en[sizeof(en) - 1] = 0;
    va_start(ap, s_en); _vsnprintf(loc, sizeof(loc) - 1, TRL(key, s_es, s_en), ap); va_end(ap); loc[sizeof(loc) - 1] = 0;
    notice2(loc, en);
}

/* mpgameover GAME OVER, owner decision 2026-12-05 "host decides for all" (MP_DESIGN.md, verify/mpgameover/RESULTS.md).
 * Every mayor is fired on the same game day (lockstep). A guest's fired window takes no pick while the session lasts
 * (sc3mp_hold.c refuses it) and closes when the host's next city comes. This PC's fired window closed (sc3mp_hold.c
 * w_rel: the choice is posted and runs after this returns): choice = the window's result, 1 Cargar, 2 Nueva, 3 Salir.
 *   host Salir    the session ends for everyone (BYE "fired quit"): guests are told and pick on their own
 *   host Cargar / Nueva   the turns stop; the stock load or new-city flow runs on the host. A cancel in it shows the
 *                 fired window again (stock: DoLoadCity SIMCITY 0x10007b28 / DoNewCity 0x10007a6d re-post 0x724a82e3 while
 *                 the funds are under -100,000), and the host picks again. When the host's next city runs,
 *                 gameover_tick sends it to every guest by the resync path (RESYNC "gameover\t...", then the start's
 *                 transfer: save, send, everyone loads the same bytes, START opens the next epoch). */
static const char *go_name_en(int c) { return c == 1 ? "Load City" : c == 2 ? "New City" : c == 3 ? "Quit" : "none"; }
void mp_gameover_pick(int choice) {
    int role = g_role;
    if (g_state == MP_IDLE || g_state == MP_ERROR || !role) {
        mp_log("GAMEOVER> fired window closed with %s outside a session: the stock action runs", go_name_en(choice));
        return;
    }
    if (role == 2) {
        if (!choice) { mp_log("GAMEOVER> my fired window closed with no choice (state %s)", k_state_name[g_state]); return; }
        /* a pick that was not refused (the hook was missing): the session cannot follow this mayor, leave as mpmodal did */
        mp_log("GAMEOVER> guest picked %s in state %s (not refused): leaving the session", go_name_en(choice), k_state_name[g_state]);
        session_end("fired");
        g_err[0] = g_err_en[0] = 0;
        set_state(MP_IDLE);
        notice_tr(SC3KEY("mp.fired_guest"), "Te despidieron: dejaste la partida", "You were fired: you left the session");
        return;
    }
    if (choice == 3) {
        mp_log("GAMEOVER> the host picked Quit in state %s: the session ends for everyone", k_state_name[g_state]);
        notice_tr(SC3KEY("mp.go_quit_host"), "Elegiste Salir: la partida termin\xf3 para todos", "You picked Quit: the session is over for everyone");
        session_end("fired quit");
        g_err[0] = g_err_en[0] = 0;
        set_state(MP_IDLE);
        return;
    }
    if (choice == 1 || choice == 2) {
        BYTE b[4], *c = city_get();
        g_go = 1; g_go_pick = choice;
        g_go_city = c; g_go_day = c ? city_day(c) : -1;
        g_go_name[0] = 0;
        if (c) city_name(c, g_go_name, sizeof(g_go_name));
        g_go_t = GetTickCount(); g_go_ready_t = 0;
        turn_stop(0, "game over: the host picked");   /* this city is about to be replaced; nobody waits at its boundaries */
        put32(b, (DWORD)choice);
        mp_broadcast(MPF_GAMEOVER, b, 4, NULL, 0);
        g_status_dirty = 1;
        mp_log("GAMEOVER> the host picked %s (fired city \"%s\" day %ld): waiting for its next city", go_name_en(choice), g_go_name, g_go_day);
        if (choice == 1) notice_tr(SC3KEY("mp.go_host_load"), "Elegiste Cargar ciudad: la ciudad que cargues ser\xe1 la de todos", "You picked Load City: the city you load is everyone's");
        else notice_tr(SC3KEY("mp.go_host_new"), "Elegiste Nueva ciudad: cuando empiece, ser\xe1 la de todos", "You picked New City: once it runs, it is everyone's");
        return;
    }
    mp_log("GAMEOVER> the host's fired window closed with no choice: the session goes on");
}
/* host, every tick while g_go: a cancel brings the fired window back; a new city that runs goes to everyone */
static void gameover_tick(void) {
    BYTE *c = city_get();
    DWORD now = GetTickCount();
    char nm[MAX_PATH];
    long d;
    if (g_state != MP_RUNNING) { g_go = 0; return; }
    if (hold_local_kind() == MP_HOLD_GAMEOVER) {   /* the stock re-post after a cancel: the host picks again */
        BYTE b[4] = { 0, 0, 0, 0 };
        g_go = 0;
        mp_broadcast(MPF_GAMEOVER, b, 4, NULL, 0);
        g_status_dirty = 1;
        mp_log("GAMEOVER> the fired window is back (the %s flow was cancelled after %lu ms): the host picks again", go_name_en(g_go_pick), now - g_go_t);
        return;
    }
    if (!c) { g_go_ready_t = 0; return; }   /* main menu, or between cities */
    d = city_day(c);
    nm[0] = 0;
    city_name(c, nm, sizeof(nm));
    if (c == g_go_city && d == g_go_day && !strcmp(nm, g_go_name)) return;   /* still the fired city */
    if (!c[0x12c] || hold_modal_nest() != 0 || hold_local_kind() != MP_HOLD_NONE) { g_go_ready_t = 0; return; }   /* not running yet */
    if (!g_go_ready_t) { g_go_ready_t = now; return; }
    if (now - g_go_ready_t < 1500) return;   /* let the load's own posted work run first */
    {   BYTE hdr[4];
        char why[MAX_PATH + 32];
        g_go = 0;
        _snprintf(why, sizeof(why), "gameover\t%s\t%s", go_name_en(g_go_pick), nm);
        why[sizeof(why) - 1] = 0;
        put32(hdr, g_epoch);
        mp_log("GAMEOVER> the host's next city runs (\"%s\", day %ld, %lu ms after the pick): sending it to everyone", nm, d, now - g_go_t);
        mp_broadcast(MPF_RESYNC, hdr, 4, why, (DWORD)strlen(why) + 1);
        notice_tr(SC3KEY("mp.go_sending"), "Tu nueva ciudad pasa a ser la de la partida: envi\xe1ndola a todos", "Your new city becomes the session's: sending it to everyone");
        g_resync = 1;
        g_resync_paused = 0;
        host_transfer();
    }
}
/* a guest in a session: its fired window takes no pick (the host picks for everyone) */
int mp_gameover_locked(void) {
    return g_role == 2 && g_my_id >= 0 && (g_state == MP_RUNNING || g_state == MP_RESYNC || g_state == MP_TRANSFER);
}
void mp_gameover_refused(int result) {
    DWORD now = GetTickCount();
    player_t *h = NULL;
    int i;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].is_host) h = &g_pl[i];
    mp_log("GAMEOVER> refused my pick %s (result %d): the host picks for everyone", go_name_en(result), result);
    if (g_go_refused_t && now - g_go_refused_t < 3000) return;   /* one line per burst of clicks */
    g_go_refused_t = now;
    notice_tr(SC3KEY("mp.go_refused"), "Solo el anfitri\xf3n elige: esperando a %s", "Only the host picks: waiting for %s", h ? h->name : "?");
}
/* the Multiplayer window's status text while the session is at game over (sc3mp_ui.c), NULL otherwise */
const char *mp_gameover_line(void) {
    static char buf[200];
    player_t *h = NULL;
    int i;
    if (g_state != MP_RUNNING && g_state != MP_RESYNC && g_state != MP_TRANSFER) return NULL;
    for (i = 0; i < MP_MAX_PLAYERS; i++) if (g_pl[i].used && g_pl[i].is_host) h = &g_pl[i];
    if (!h) return NULL;
    if (g_role == 1) {
        if (g_go == 1) return lstrcpynA(buf, g_go_pick == 1 ? TRL(SC3KEY("mp.go_st_host_load"), "Eliges la ciudad de todos", "You pick everyone's city")
                                                          : TRL(SC3KEY("mp.go_st_host_new"), "Tu nueva ciudad ser\xe1 la de todos", "Your new city will be everyone's"), sizeof(buf));
        if (h->hold == MP_HOLD_GAMEOVER) return lstrcpynA(buf, TRL(SC3KEY("mp.go_st_host"), "Despedidos: eliges por todos", "Fired: you pick for everyone"), sizeof(buf));
        return NULL;
    }
    if (g_go_resync) _snprintf(buf, sizeof(buf) - 1, TRL(SC3KEY("mp.go_st_city"), "Llega la ciudad de %s", "%s's city is on its way"), h->name);
    else if (g_go_news == 1) _snprintf(buf, sizeof(buf) - 1, TRL(SC3KEY("mp.go_st_load"), "%s elige qu\xe9 ciudad cargar", "%s picks a city to load"), h->name);
    else if (g_go_news == 2) _snprintf(buf, sizeof(buf) - 1, TRL(SC3KEY("mp.go_st_new"), "%s empieza una ciudad nueva", "%s starts a new city"), h->name);
    else if (h->hold == MP_HOLD_GAMEOVER) _snprintf(buf, sizeof(buf) - 1, TRL(SC3KEY("mp.go_st_wait"), "Despedidos: %s elige por todos", "Fired: %s picks for everyone"), h->name);
    else return NULL;
    buf[sizeof(buf) - 1] = 0;
    return buf;
}
