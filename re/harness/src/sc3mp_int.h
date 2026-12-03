/* sc3mp_int.h - internal interface between the sc3mp.dll parts owned by mpnet (sc3mp.c, sc3mp_net.c,
 * sc3mp_session.c). Not for the ui: it uses sc3mp.h only.
 *
 * Threads:
 *   game thread  - the game window's message loop. Runs the whole session (sc3mp_session.c) from posted messages.
 *   net thread   - sc3mp_net.c: sockets, framing, PING/PONG, timeouts, streaming a file as CITY_CHUNK frames.
 *   watcher      - sc3mp.c: finds and subclasses the game window, posts the 250 ms tick, polls the test control file.
 * The net thread never touches game state. It hands frames to the game thread through the inbound queue and wakes it
 * with WM_MP_PUMP.
 */
#ifndef SC3MP_INT_H
#define SC3MP_INT_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "sc3mp.h"

/* ------------------------------------------------------------------ protocol v1 (MP_DESIGN.md "Topology and protocol")
 * Frame on the wire: u32 length | u16 type | u16 flags | payload. length = payload bytes (the 8-byte header is not
 * counted). Everything little-endian. */
#define MP_PROTO_VERSION   1
#define MP_FRAME_HDR       8
#define MP_FRAME_MAX       (4u << 20)        /* a frame longer than this closes the connection */
#define MP_CHUNK           (64u << 10)        /* CITY_CHUNK payload bytes after the offset */

enum {
    MPF_HELLO = 1,       /* guest -> host: u16 proto, u16 0, then text "key=value\n" lines (sc3mp_session.c manifest) */
    MPF_WELCOME = 2,     /* host -> guest: u32 your id, u32 proto, u32 session flags (0) */
    MPF_REJECT = 3,      /* host -> guest: text reason, then the host closes */
    MPF_CITY_BEGIN = 4,  /* host -> guest: u32 total bytes, u32 chunk bytes, text city file base name */
    MPF_CITY_CHUNK = 5,  /* host -> guest: u32 offset, bytes */
    MPF_CITY_END = 6,    /* host -> guest: u8 sha256[32] of the whole file */
    MPF_READY = 7,       /* guest -> host: u8 ok (1 = city loaded), text error when 0 */
    MPF_START = 8,       /* host -> all: u32 session seed, u32 start game day, u32 turn length in days */
    MPF_CMD = 9,         /* reserved: sc3mp_cmd.c */
    MPF_TURN = 10,       /* reserved: sc3mp_turn.c */
    MPF_HASH = 11,       /* reserved: sc3mp_hash.c */
    MPF_RESYNC = 12,     /* reserved: sc3mp_hash.c */
    MPF_CHAT = 13,       /* guest -> host: u32 0, text. host -> all: u32 player id, text */
    MPF_PING = 14,       /* u32 token, u32 sender tick; answered on the net thread */
    MPF_PONG = 15,       /* echo of the PING payload */
    MPF_BYE = 16,        /* u8 reason (MPB_*), text; the sender closes after it */
    MPF_PLAYERS = 17,    /* host -> all (added by mpnet, not in the MP_DESIGN list): u32 count, then per player
                            u32 id, u8 ready, u8 is_host, u16 ping ms (0xFFFF = none), char name[32] */
    MPF_TYPE_MAX = 17
};
#define MPB_LEAVE    1   /* the player left (mp_leave) */
#define MPB_HOSTEND  2   /* the host ended the session */
#define MPB_KICK     3   /* reserved */
#define MPB_EXIT     4   /* the game is closing */

/* net -> game events in the inbound queue (type values above MPF_TYPE_MAX) */
#define MPN_ACCEPTED   0x100   /* host: a new connection (no HELLO yet) */
#define MPN_CONNECTED  0x101   /* guest: the TCP connect to the host succeeded */
#define MPN_CLOSED     0x102   /* the connection is gone; payload = readable reason text */
#define MPN_SENT_FILE  0x103   /* host: the file stream to this connection finished (CITY_END queued) */

typedef struct mp_in_t {
    struct mp_in_t *next;
    int    conn;               /* connection slot */
    int    type;               /* MPF_* or MPN_* */
    int    flags;
    DWORD  len;
    BYTE   data[1];            /* len bytes, plus one 0 so text payloads are terminated */
} mp_in_t;

/* ------------------------------------------------------------------ sc3mp.c */
extern HMODULE g_mp_self;
extern HWND    g_mp_hwnd;                      /* the game window, once subclassed */
extern char    g_mp_dir[MAX_PATH];             /* folder of sc3mp.dll (no trailing backslash) */
extern char    g_mp_ini[MAX_PATH];             /* <dir>\sc3mp.ini */
void mp_log(const char *fmt, ...);
void mp_post_pump(void);                       /* any thread: wake the game thread (coalesced) */
#define WM_MP_PUMP   (WM_APP + 0x6D0)          /* drain the inbound queue */
#define WM_MP_TICK   (WM_APP + 0x6D1)          /* 250 ms tick from the watcher */
#define WM_MP_START  (WM_APP + 0x6D2)          /* host: do the queued start (save, send, reload) */
#define WM_MP_LOAD   (WM_APP + 0x6D3)          /* guest: load the received city */
#define WM_MP_CTL    (WM_APP + 0x6D4)          /* a test control line is waiting (sc3mp.c ctl queue) */
#define WM_MP_ATTACH (WM_APP + 0x6D5)          /* once: the window is subclassed, call mp_ui_attach */

/* ------------------------------------------------------------------ sc3mp_net.c (game thread unless noted) */
int   net_init(void);                          /* WSAStartup + net thread; 0 = failed */
int   net_listen(int port, char *err, int cap);/* host: bind 0.0.0.0:port. 1 ok */
int   net_connect(const char *host, int port); /* guest: async; MPN_CONNECTED or MPN_CLOSED follows. Returns the slot */
void  net_send(int conn, int type, const void *a, DWORD alen, const void *b, DWORD blen);  /* any thread */
void  net_send_file(int conn, const char *path, DWORD total, const BYTE sha[32]);  /* stream CITY_CHUNK..CITY_END */
void  net_close(int conn, int after_flush);    /* after_flush = close once the queued frames are sent */
void  net_unlisten(void);                      /* host: stop accepting (open connections stay) */
void  net_stop_all(void);                      /* close the listener and every connection now */
int   net_rtt(int conn);                       /* last measured round trip in ms, -1 none */
const char *net_peer(int conn);                /* "a.b.c.d:port" */
mp_in_t *net_take(void);                       /* pop the oldest inbound item (caller frees with free()) */
int   net_pending_bytes(int conn);             /* bytes queued to send on that connection */
void  net_flush(DWORD ms);                     /* wait up to ms for the send queues to empty */
void  net_shutdown(void);                      /* process exit */
#define NET_MAX_CONN (MP_MAX_PLAYERS + 4)      /* a few extra slots so a full session can still REJECT newcomers */

/* ------------------------------------------------------------------ sc3mp_session.c (game thread) */
void  sess_pump(void);                         /* WM_MP_PUMP */
void  sess_tick(void);                         /* WM_MP_TICK */
void  sess_do_start(void);                     /* WM_MP_START */
void  sess_do_load(void);                      /* WM_MP_LOAD */
void  sess_ctl(const char *line);              /* WM_MP_CTL: test control line */
void  sess_init(void);                         /* DllMain time: ini, defaults */
void  sess_exit(void);                         /* DLL_PROCESS_DETACH */

#endif
