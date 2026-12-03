/* sc3mp.c -> sc3mp.dll : multiplayer for SimCity 3000 Unlimited (owner decisions 2026-12-03, re/analysis/MP_DESIGN.md).
 *
 * This file (stream mpnet): DllMain, the log, the game-window subclass and the watcher thread that run the session on
 * the game thread. The other parts are their own files, linked into the same DLL (build_mod.ps1 -Mod sc3mp compiles
 * every sc3mp*.c):
 *   sc3mp_net.c      Winsock TCP, frames, the network thread              (mpnet)
 *   sc3mp_session.c  handshake, mod-set check, city transfer, players, chat, leave / drop, the sc3mp.h API (mpnet)
 *   sc3mp_ui.c       the in-game Multiplayer window                        (mpui; optional, linked weakly below)
 *
 * Off unless a session runs: loading the DLL only subclasses the game window and starts two idle threads. SC3MP=0 in
 * the environment (or sc3mods.ini [env]) disables it entirely: no threads, no subclass, every mp_* call returns
 * MP_E_DISABLED.
 *
 * Log: sc3mp.log beside the DLL (SC3MP_LOG=<path> overrides), appended, one "[pid N tid T +ms]" prefix per line, so
 * several games sharing one mods folder (tests) write one readable file.
 *
 * Test control (no window needed, used by re/tools/sc3mp/mptest.py):
 *   SC3MP_AUTO=host:<port>:<name> | join:<address>:<port>:<name>   done once the game window exists
 *   SC3MP_AUTOSTART=<n>   host: start when n guests are in the lobby and a city is loaded
 *   <dir>\sc3mp_ctl_<pid>.txt  lines "host <port> <name>", "join <addr> <port> <name>", "start", "chat <text>",
 *                         "leave": read and deleted every 250 ms, run on the game thread
 *   <dir>\sc3mp_status_<pid>.txt  written by the session on every change: state, error, players, city file
 */
#include "sc3mp_int.h"
#include "sc3mods_guard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HMODULE g_mp_self;
HWND    g_mp_hwnd;
char    g_mp_dir[MAX_PATH];
char    g_mp_ini[MAX_PATH];
static WNDPROC g_oldproc;
static CRITICAL_SECTION g_logcs;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static LARGE_INTEGER g_freq, g_t0;
static volatile LONG g_pump_posted;
static int g_disabled;

/* ------------------------------------------------------------------ the ui part, weak (sc3mp.h) */
void mp_ui_attach_none(HWND h) { (void)h; }
void mp_ui_detach_none(void) { }
void mp_ui_attach(HWND h);
void mp_ui_detach(void);
#pragma comment(linker, "/alternatename:_mp_ui_attach=_mp_ui_attach_none")
#pragma comment(linker, "/alternatename:_mp_ui_detach=_mp_ui_detach_none")

int mp_disabled(void) { return g_disabled; }

/* ------------------------------------------------------------------ log */
void mp_log(const char *fmt, ...) {
    char buf[1536], line[1700];
    va_list ap;
    LARGE_INTEGER now;
    DWORD wrote;
    int n;
    if (g_log == INVALID_HANDLE_VALUE) return;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    buf[sizeof(buf) - 1] = 0;
    va_end(ap);
    QueryPerformanceCounter(&now);
    n = _snprintf(line, sizeof(line) - 3, "[pid %lu tid %04lx %10.1f ms] %s", GetCurrentProcessId(), GetCurrentThreadId(),
                  (double)(now.QuadPart - g_t0.QuadPart) * 1000.0 / (double)g_freq.QuadPart, buf);
    if (n < 0 || n > (int)sizeof(line) - 3) n = (int)sizeof(line) - 3;
    line[n++] = '\r'; line[n++] = '\n';
    EnterCriticalSection(&g_logcs);
    WriteFile(g_log, line, (DWORD)n, &wrote, NULL);
    LeaveCriticalSection(&g_logcs);
}

static void log_open(void) {
    char path[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetEnvironmentVariableA("SC3MP_LOG", path, sizeof(path))) _snprintf(path, sizeof(path), "%s\\sc3mp.log", g_mp_dir);
    /* keep it bounded: over 8 MB the old file becomes sc3mp.log.old */
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && (a.nFileSizeHigh || a.nFileSizeLow > (8u << 20))) {
        char old[MAX_PATH + 8];
        _snprintf(old, sizeof(old), "%s.old", path);
        MoveFileExA(path, old, MOVEFILE_REPLACE_EXISTING);
    }
    g_log = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

/* ------------------------------------------------------------------ the game thread */
void mp_post_pump(void) {
    if (!g_mp_hwnd) return;   /* the watcher posts one as soon as the window is subclassed */
    if (InterlockedCompareExchange(&g_pump_posted, 1, 0) == 0)
        if (!PostMessageA(g_mp_hwnd, WM_MP_PUMP, 0, 0)) InterlockedExchange(&g_pump_posted, 0);
}

/* test control lines, from the watcher to the game thread */
#define CTL_MAX 16
static char g_ctl[CTL_MAX][512];
static int g_ctl_n;
static CRITICAL_SECTION g_ctlcs;

static unsigned g_deferred;
static int g_in_handler;   /* WM_MP_* handlers do not nest (a save or load runs a message loop of its own) */
static LRESULT CALLBACK mp_wndproc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m >= WM_MP_PUMP && m <= WM_MP_TURN) {
        if (m == WM_MP_ATTACH) {
            mp_log("UI> mp_ui_attach(0x%08lX)%s", (DWORD)h, (void *)mp_ui_attach == (void *)mp_ui_attach_none ? " (no ui part linked)" : "");
            mp_ui_attach(h);
            return 0;
        }
        if (g_in_handler) {
            /* inside a save or load of ours (they run message loops of their own): run it once the outer handler
             * returns. Re-posting at once would spin for the whole load. Ticks are simply dropped. */
            if (m == WM_MP_PUMP) InterlockedExchange(&g_pump_posted, 0);
            if (m != WM_MP_TICK) g_deferred |= 1u << (m - WM_MP_PUMP);
            return 0;
        }
        g_in_handler = 1;
        __try {
            switch (m) {
            case WM_MP_PUMP: InterlockedExchange(&g_pump_posted, 0); sess_pump(); break;
            case WM_MP_TICK: sess_tick(); break;
            case WM_MP_START: sess_do_start(); break;
            case WM_MP_LOAD: sess_do_load(); break;
            case WM_MP_TURN: turn_pump(); break;   /* sc3mp_turn.c (stream mpturn) */
            case WM_MP_CTL: {
                char line[512];
                int have;
                do {   /* every queued line (a deferred WM_MP_CTL stands for all of them) */
                    have = 0;
                    EnterCriticalSection(&g_ctlcs);
                    if (g_ctl_n) {
                        lstrcpynA(line, g_ctl[0], sizeof(line));
                        memmove(g_ctl[0], g_ctl[1], (size_t)(g_ctl_n - 1) * sizeof(g_ctl[0]));
                        g_ctl_n--;
                        have = 1;
                    }
                    LeaveCriticalSection(&g_ctlcs);
                    if (have) sess_ctl(line);
                } while (have);
                break; }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            mp_log("!!! handler for message 0x%X threw 0x%08lX", m, GetExceptionCode());
        }
        g_in_handler = 0;
        if (g_deferred) {
            unsigned d = g_deferred, i;
            g_deferred = 0;
            for (i = 0; i <= WM_MP_TURN - WM_MP_PUMP; i++)
                if (d & (1u << i)) { if (WM_MP_PUMP + i == WM_MP_PUMP) mp_post_pump(); else PostMessageA(h, WM_MP_PUMP + i, 0, 0); }
        }
        return 0;
    }
    if (m == WM_DESTROY) {   /* not WM_CLOSE: the quit can still be cancelled at "save changes?" */
        static int done;
        if (!done) { done = 1; __try { sess_exit(); } __except (EXCEPTION_EXECUTE_HANDLER) { } }
    }
    return CallWindowProcA(g_oldproc, h, m, wp, lp);
}

static BOOL CALLBACK find_game_window(HWND h, LPARAM p) {
    DWORD pid = 0;
    char cls[32];
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    if (!GetClassNameA(h, cls, sizeof(cls)) || lstrcmpA(cls, "Gonzo")) return TRUE;
    *(HWND *)p = h;
    return FALSE;
}

static void ctl_poll(void) {
    char path[MAX_PATH], buf[4096], *line, *next;
    HANDLE f;
    DWORD got = 0;
    _snprintf(path, sizeof(path), "%s\\sc3mp_ctl_%lu.txt", g_mp_dir, GetCurrentProcessId());
    f = CreateFileA(path, GENERIC_READ | DELETE, 0, NULL, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
    CloseHandle(f);
    buf[got] = 0;
    for (line = buf; line && *line; line = next) {
        size_t n;
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        n = strlen(line);
        while (n && (line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
        if (!n) continue;
        EnterCriticalSection(&g_ctlcs);
        if (g_ctl_n < CTL_MAX) lstrcpynA(g_ctl[g_ctl_n++], line, sizeof(g_ctl[0]));
        LeaveCriticalSection(&g_ctlcs);
        mp_log("CTL> %s", line);
        PostMessageA(g_mp_hwnd, WM_MP_CTL, 0, 0);
    }
}

static DWORD WINAPI watcher(LPVOID unused) {
    HWND h = NULL;
    (void)unused;
    while (!h) { Sleep(50); EnumWindows(find_game_window, (LPARAM)&h); }
    Sleep(500);                                   /* the other mods subclass first; chaining works either way */
    g_oldproc = (WNDPROC)GetWindowLongA(h, GWL_WNDPROC);
    {   WNDPROC prev = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)mp_wndproc);
        if (prev && prev != g_oldproc) g_oldproc = prev; }
    g_mp_hwnd = h;
    mp_log("### game window 0x%08lX subclassed", (DWORD)h);
    PostMessageA(h, WM_MP_ATTACH, 0, 0);
    mp_post_pump();
    for (;;) {
        Sleep(250);
        if (!IsWindow(h)) return 0;
        PostMessageA(h, WM_MP_TICK, 0, 0);
        ctl_poll();
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        char v[16], *s;
        if (!sc3mods_guard(inst, "sc3mp")) return TRUE;   /* not our loader: stay inert (sc3mods_guard.h) */
        g_mp_self = (HMODULE)inst;
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_logcs);
        InitializeCriticalSection(&g_ctlcs);
        QueryPerformanceFrequency(&g_freq);
        QueryPerformanceCounter(&g_t0);
        GetModuleFileNameA(inst, g_mp_dir, sizeof(g_mp_dir));
        if ((s = strrchr(g_mp_dir, '\\')) != NULL) *s = 0;
        _snprintf(g_mp_ini, sizeof(g_mp_ini), "%s\\sc3mp.ini", g_mp_dir);
        log_open();
        if (GetEnvironmentVariableA("SC3MP", v, sizeof(v)) && v[0] == '0') {
            g_disabled = 1;
            mp_log("### sc3mp loaded, SC3MP=0: disabled");
            return TRUE;
        }
        mp_log("### sc3mp loaded (protocol %d), dir %s", MP_PROTO_VERSION, g_mp_dir);
        sess_init();
        CloseHandle(CreateThread(NULL, 0, watcher, NULL, 0, NULL));
    } else if (reason == DLL_PROCESS_DETACH && g_mp_self) {
        if (!reserved) {   /* FreeLibrary, not process exit: threads still run */
            mp_ui_detach();
            net_shutdown();
        }
    }
    return TRUE;
}
