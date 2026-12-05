/* mp_stub.c - TEST ONLY (stream mpui): a fake sc3mp session so sc3mp_ui.c can be built and driven in the game before
 * mpnet's sc3mp.c / sc3mp_session.c are linked. Never shipped: this folder is outside the sc3mp*.c glob that
 * build_mod.ps1 -Mod sc3mp compiles. Built by build_test.ps1 (same folder) into <inst>\sc3mp.dll.
 *
 * Fake behaviour (all on the game thread, from the 250 ms timer the stub owns):
 *   mp_host  -> HOSTING_LOBBY with the host row; a fake guest "Invitado" joins 1.5 s later, ping 20..40 ms.
 *   mp_join  -> JOINING with no players, 1 s later the host row "Anfitrion" + our row (in the lobby).
 *   mp_start -> TRANSFER, 2 s later RUNNING (no city transfer: the city on screen stays).
 *   mp_chat  -> the line comes back as CHAT from us; the fake guest answers "recibido: <text>" 0.5 s later.
 *   mp_leave -> IDLE.  Address "fail" in Join -> ERROR "no route to fail" 1 s later.
 * DllMain: a watcher thread finds the game window (class "Gonzo" of this process), subclasses it, and calls
 * mp_ui_attach on the game thread through a posted message, as sc3mp.c does. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include "../sc3mp.h"

void mp_ui_attach(HWND game_window);
void mp_ui_detach(void);

static char g_log[MAX_PATH];
void mp_log(const char *fmt, ...) {
    char b[1024];
    va_list ap;
    SYSTEMTIME t;
    HANDLE f;
    DWORD w;
    int n;
    GetLocalTime(&t);
    n = wsprintfA(b, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(ap, fmt);
    n += _vsnprintf(b + n, sizeof(b) - n - 3, fmt, ap);
    va_end(ap);
    if (n < 0 || n > (int)sizeof(b) - 3) n = sizeof(b) - 3;
    b[n++] = '\r'; b[n++] = '\n';
    f = CreateFileA(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { WriteFile(f, b, n, &w, NULL); CloseHandle(f); }
}

static int g_state, g_n, g_me = -1;
static mp_player_t g_pl[MP_MAX_PLAYERS];
static void (*g_cb)(int, const void *);
static char g_err[160], g_name[MP_NAME_MAX], g_reply[300];
static DWORD g_t_guest, g_t_lobby, g_t_run, g_t_reply, g_t_fail;

static void ev(int e, const void *d) { if (g_cb) g_cb(e, d); }
static void set_state(int s) { g_state = s; mp_log("STUB> state %d", s); ev(MP_EV_STATE, &s); }
static void add(int id, const char *name, int host, int ping, int ready) {
    mp_player_t *p = &g_pl[g_n++];
    p->id = id; lstrcpynA(p->name, name, MP_NAME_MAX); p->is_host = host; p->ping_ms = ping; p->ready = ready;
    ev(MP_EV_PLAYER_JOINED, p);
}
static void note(const char *t) { mp_chat_t c; c.player_id = -1; c.name = ""; c.text = t; ev(MP_EV_CHAT, &c); }
static DWORD now(void) { return GetTickCount() | 1; }

int mp_host(int port, const char *n) {
    char b[96];
    if (g_state != MP_IDLE) return MP_E_STATE;
    if (port <= 0 || !n || !n[0]) { lstrcpyA(g_err, "Empty name or bad port"); return MP_E_ARG; }
    g_n = 0; g_err[0] = 0; lstrcpynA(g_name, n, MP_NAME_MAX);
    add(0, n, 1, 0, 1); g_me = 0;
    set_state(MP_HOSTING_LOBBY);
    wsprintfA(b, "Listening on port %d", port); note(b);
    g_t_guest = now();
    return MP_OK;
}
int mp_join(const char *h, int port, const char *n) {
    if (g_state != MP_IDLE) return MP_E_STATE;
    if (port <= 0 || !n || !n[0] || !h || !h[0]) { lstrcpyA(g_err, "Empty name, address or bad port"); return MP_E_ARG; }
    g_n = 0; g_err[0] = 0; lstrcpynA(g_name, n, MP_NAME_MAX);
    set_state(MP_JOINING);
    if (!lstrcmpiA(h, "fail")) g_t_fail = now(); else g_t_lobby = now();
    return MP_OK;
}
void mp_leave(void) { g_n = 0; g_t_guest = g_t_lobby = g_t_run = g_t_reply = g_t_fail = 0; g_err[0] = 0; if (g_state != MP_IDLE) set_state(MP_IDLE); }
int mp_state(void) { return g_state; }
int mp_city_loaded(void) { return 1; }
int mp_players(mp_player_t *o, int max) { int i; for (i = 0; i < g_n && i < max; i++) o[i] = g_pl[i]; return i; }
int mp_start(void) { if (g_state != MP_HOSTING_LOBBY) return MP_E_STATE; set_state(MP_TRANSFER); g_t_run = now(); note("Starting: sending the city"); return MP_OK; }
void mp_chat(const char *t) {
    mp_chat_t c;
    if (g_state == MP_IDLE) return;
    c.player_id = g_me < 0 ? 1 : g_me; c.name = g_name; c.text = t; ev(MP_EV_CHAT, &c);
    if (g_n > 1) { _snprintf(g_reply, sizeof(g_reply) - 1, "recibido: %s", t); g_t_reply = now(); }
}
const char *mp_last_error(void) { return g_err; }
void mp_on_event(void (*cb)(int, const void *)) { g_cb = cb; }
int mp_default_port(void) { return MP_DEFAULT_PORT; }
const char *mp_default_name(void) { return "Alcalde"; }

static void CALLBACK stub_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    DWORD n = GetTickCount();
    int i;
    (void)h; (void)m; (void)id; (void)t;
    if (g_t_guest && n - g_t_guest > 1500) { g_t_guest = 0; add(1, "Invitado", 0, 28, 1); note("Invitado joined"); }
    if (g_t_lobby && n - g_t_lobby > 1000) { g_t_lobby = 0; add(0, "Anfitrion", 1, 0, 1); add(1, g_name, 0, 31, 1); g_me = 1; note("Joined Anfitrion's lobby"); ev(MP_EV_STATE, &g_state); }
    if (g_t_fail && n - g_t_fail > 1000) { g_t_fail = 0; lstrcpyA(g_err, "Could not connect to fail:30300 (no route)"); g_state = MP_ERROR; ev(MP_EV_ERROR, g_err); ev(MP_EV_STATE, &g_state); }
    if (g_t_run && n - g_t_run > 2000) { g_t_run = 0; set_state(MP_RUNNING); note("Everyone is ready: game running"); }
    if (g_t_reply && n - g_t_reply > 500) {
        mp_chat_t c; g_t_reply = 0;
        c.player_id = g_me == 0 ? 1 : 0; c.name = g_me == 0 ? "Invitado" : "Anfitrion"; c.text = g_reply; ev(MP_EV_CHAT, &c);
    }
    for (i = 0; i < g_n; i++) if (!g_pl[i].is_host) g_pl[i].ping_ms = 20 + (int)((n / 1000) % 21);
}

/* ---- the watcher (stands in for sc3mp.c) */
static WNDPROC g_orig;
static HWND g_hwnd;
#define WM_STUB_ATTACH (WM_APP + 0x6E0)
static LRESULT CALLBACK sub(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_STUB_ATTACH) { SetTimer(h, 0x5C3E, 250, stub_timer); mp_ui_attach(h); return 0; }
    return CallWindowProcA(g_orig, h, m, w, l);
}
static BOOL CALLBACK find(HWND h, LPARAM l) {
    DWORD pid; char c[32];
    GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && GetClassNameA(h, c, sizeof(c)) && !lstrcmpA(c, "Gonzo")) { *(HWND *)l = h; return FALSE; }
    return TRUE;
}
static DWORD WINAPI watcher(LPVOID a) {
    int i;
    (void)a;
    for (i = 0; i < 1200 && !g_hwnd; i++) { EnumWindows(find, (LPARAM)&g_hwnd); if (!g_hwnd) Sleep(250); }
    if (!g_hwnd) { mp_log("STUB> no game window"); return 0; }
    Sleep(3000);   /* let the game finish its own window setup */
    g_orig = (WNDPROC)SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)sub);
    PostMessageA(g_hwnd, WM_STUB_ATTACH, 0, 0);
    mp_log("STUB> game window 0x%08lX subclassed", (DWORD)g_hwnd);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) {
    (void)p;
    if (r == DLL_PROCESS_ATTACH) {
        char *s;
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_log, MAX_PATH);
        if ((s = strrchr(g_log, '\\')) != NULL) lstrcpyA(s + 1, "sc3mp.log");
        mp_log("STUB> sc3mp.dll TEST BUILD (sc3mp_ui.c + mpui_stub/mp_stub.c), not the real session");
        CloseHandle(CreateThread(NULL, 0, watcher, NULL, 0, NULL));
    } else if (r == DLL_PROCESS_DETACH) mp_ui_detach();
    return TRUE;
}
