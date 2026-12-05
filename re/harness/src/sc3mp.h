/* sc3mp.h - sc3mp.dll public API between the session layer (sc3mp_session.c, stream mpnet) and the in-game window
 * (sc3mp_ui.c, stream mpui). The function list is MP_DESIGN.md "API between ui and session", unchanged.
 *
 * Every function is called on the GAME THREAD only (the thread that runs the game window's message loop). Callbacks
 * registered with mp_on_event are also called on the game thread, from inside the session pump (a posted message
 * handled in the game window's procedure), never from the network thread.
 *
 * sc3mp.dll is one DLL built from every re/harness/src/sc3mp*.c file (build_mod.ps1 -Mod sc3mp compiles them all and
 * links them together). File owners: sc3mp.c, sc3mp_net.c, sc3mp_session.c, sc3mp_int.h = mpnet; sc3mp_ui.c = mpui.
 * sc3mp.c calls two optional functions the ui file may define (linked weakly, so the DLL builds without the ui file):
 *     void mp_ui_attach(HWND game_window);  once, on the game thread, after the game window is subclassed
 *     void mp_ui_detach(void);              at process exit (DLL_PROCESS_DETACH), may do nothing
 */
#ifndef SC3MP_H
#define SC3MP_H

/* mp_state() */
#define MP_IDLE           0   /* no session */
#define MP_HOSTING_LOBBY  1   /* host: listening, players can join, mp_start not called yet */
#define MP_JOINING        2   /* guest: connecting / handshake / in the host's lobby waiting for Start */
#define MP_TRANSFER       3   /* city transfer and load (host: saving + sending + waiting for READY; guest: receiving + loading) */
#define MP_RUNNING        4   /* START done: every peer runs the received city */
#define MP_RESYNC         5   /* guest: the host resyncs (hash mismatch, host-only disaster over, or a player joining) */
#define MP_ERROR          6   /* the session ended with an error, mp_last_error() says why; mp_leave() -> MP_IDLE */

/* return codes of mp_host / mp_join / mp_start */
#define MP_OK             0
#define MP_E_STATE       -1   /* wrong state for this call (already in a session, not the host, ...) */
#define MP_E_ARG         -2   /* bad port / empty name / empty address */
#define MP_E_NET         -3   /* Winsock: bind / listen / resolve failed (mp_last_error has the detail) */
#define MP_E_NOCITY      -4   /* mp_start, or mp_join (v1: guests join from a loaded city), without a loaded city */
#define MP_E_SAVE        -5   /* the game's own save of the city failed */
#define MP_E_DISABLED    -6   /* SC3MP=0 */
#define MP_E_NOPERF      -7   /* mp_host / mp_join: sc3perf.dll is not loaded (sessions require it, owner 2026-12-03) */

#define MP_NAME_MAX      32   /* player name bytes including the terminating 0 (longer names are cut) */
#define MP_MAX_PLAYERS    8   /* host + 7 guests */

typedef struct mp_player_t {
    int  id;                  /* 0 = host, guests 1.. in join order; a mayor who left and joins again under the same
                                 name gets the same id back (mprejoin); never given to anyone else in one session */
    char name[MP_NAME_MAX];
    int  ping_ms;             /* round trip to the host as the host measured it; -1 = not measured yet; host row 0 */
    int  ready;               /* 1 = has the session's city loaded (host: always 1 in the lobby) */
    int  is_host;
    int  hold;                /* mpmodal: MP_HOLD_* = the dialog this mayor has open that holds the sim (everyone waits
                                 for it); MP_HOLD_NONE = none */
} mp_player_t;

/* mpmodal (2026-12-04): dialogs that hold the sim. MP_DESIGN.md "everyone waits": while a mayor has one open, every
 * other peer waits at the next turn boundary. sc3mp_hold.c finds them, the session relays who holds what. */
#define MP_HOLD_NONE      0
#define MP_HOLD_WINDOW    1   /* a modal window outside the list below */
#define MP_HOLD_BUDGET    2
#define MP_HOLD_PREFS     3   /* Preferencias (and the mods pages inside it) */
#define MP_HOLD_QUERY     4
#define MP_HOLD_LIST      5   /* landmark list / Rewards list */
#define MP_HOLD_GAMEOVER  6   /* "You're fired!" (debt game over) */
#define MP_HOLD_MAX       6
const char *mp_hold_name(int kind);           /* the dialog's name in the game's language ("" for MP_HOLD_NONE) */

/* mp_on_event events and what `data` points to (valid only for the length of the callback) */
#define MP_EV_PLAYER_JOINED 1 /* const mp_player_t * */
#define MP_EV_PLAYER_LEFT   2 /* const mp_player_t * (the row as it was; reason in mp_last_error() is NOT set) */
#define MP_EV_CHAT          3 /* const mp_chat_t * */
#define MP_EV_STATE         4 /* const int * = the new mp_state() */
#define MP_EV_ERROR         5 /* const char * = readable message (same text as mp_last_error()) */

typedef struct mp_chat_t {
    int         player_id;    /* sender; -1 = a line from the session itself (joined / left / started notices) */
    const char *name;         /* sender's name ("" for session lines) */
    const char *text;         /* the line, without the name */
} mp_chat_t;

int  mp_host(int port, const char *player_name);             /* 0 ok, else error code; starts listening */
int  mp_join(const char *host, int port, const char *player_name);
void mp_leave(void);
int  mp_state(void);          /* MP_IDLE, MP_HOSTING_LOBBY, MP_JOINING, MP_TRANSFER, MP_RUNNING, MP_RESYNC, MP_ERROR */
int  mp_city_loaded(void);     /* 1 = a city is loaded (0 at the main menu: join and start refuse with MP_E_NOCITY) */
int  mp_players(mp_player_t *out, int max);   /* id, name, ping ms, ready, is_host; returns the count written */
int  mp_start(void);          /* host: send the city and start */
void mp_chat(const char *text);
const char *mp_last_error(void);              /* readable, for the window */
/* ui registers callbacks: */
void mp_on_event(void (*cb)(int event, const void *data));   /* PLAYER_JOINED/LEFT, CHAT, STATE, ERROR */

/* sc3mp.log beside the DLL (sc3mp.c): printf-style, one line per call, any thread. The ui may log through it
 * (prefix its lines "UI> " so they stand apart from the session's). */
void mp_log(const char *fmt, ...);

/* sc3mp_det.c (TICKER, moved from mpturn by mpdet): the ui brackets each line it puts in the news ticker with mp_ticker_ui(1) / (0), so the
 * line takes its id from the ui range and not from the counter the sim keeps in saved records. */
void mp_ticker_ui(int on);

/* mpinet (2026-12-05): "Open the port on my router" (sc3mp_upnp.c: UPnP IGD, then NAT-PMP; LAN only). Opt-in: the choice is
 * kept in sc3mp.ini [net] upnp=1, and while it is on every hosted session maps its port and removes the mapping when the
 * session ends. */
#define MP_RT_OFF        0    /* no mapping (and the option is off, or this PC is not hosting) */
#define MP_RT_BUSY       1    /* asking the router */
#define MP_RT_MAPPED     2
#define MP_RT_FAILED     3    /* the router refused */
#define MP_RT_NOROUTER   4    /* no UPnP / NAT-PMP on the LAN */
#define MP_RT_CONFLICT   5    /* the port already goes to another device */
#define MP_RT_DISABLED   6    /* SC3MP_UPNP=0 */
int  mp_router(int on);       /* 1 = turn the option on (and map now if hosting), 0 = off (and remove the mapping) */
int  mp_router_wanted(void);  /* the option */
int  mp_router_state(void);   /* MP_RT_* */
/* two short lines for the window, in the game's language: l1 next to the button (about 34 characters), l2 below
 * (about 52): what the router said and the address to send a friend */
void mp_router_lines(char *l1, int c1, char *l2, int c2);
int  mp_is_host(void);        /* 1 = this PC hosts the current session */

/* defaults (sc3mp.ini [mp] port= / name= override them; the window may read them to prefill its fields) */
#define MP_DEFAULT_PORT  30300
int         mp_default_port(void);
const char *mp_default_name(void);

#endif
