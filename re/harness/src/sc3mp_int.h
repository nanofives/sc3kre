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
/* v2 (stream mpforce, 2026-12-09): `net` records always carry the build-over byte and the force tail (mode, bridge type,
 * price factor), and Avenue / Boulevard drags are one netrows record (class 32, sc3mp_cmd.c). A v1 peer would apply those
 * records stock or not at all, so a v1 / v2 mix is refused at HELLO ("protocol version 1, the host runs version 2"). */
#define MP_PROTO_VERSION   2
#define MP_FRAME_HDR       8
#define MP_FRAME_MAX       (4u << 20)        /* a frame longer than this closes the connection */
#define MP_CHUNK           (64u << 10)        /* CITY_CHUNK payload bytes after the offset */

enum {
    MPF_HELLO = 1,       /* guest -> host: u16 proto, u16 0, then text "key=value\n" lines (sc3mp_session.c manifest) */
    MPF_WELCOME = 2,     /* host -> guest: u32 your id, u32 proto, u32 session flags (bit 0: the session runs, the city
                            comes at the next turn: mprejoin) */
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
    MPF_PING = 14,       /* u32 token, u32 sender clock (microseconds since mprejoin, ms before; only the sender reads
                            it back); answered on the net thread */
    MPF_PONG = 15,       /* echo of the PING payload */
    MPF_BYE = 16,        /* u8 reason (MPB_*), text; the sender closes after it */
    MPF_PLAYERS = 17,    /* host -> all (added by mpnet, not in the MP_DESIGN list): u32 count, then per player
                            u32 id, u8 ready, u8 is_host, u16 ping ms (0xFFFF = none), char name[32] */
    MPF_HOLD = 18,       /* mpmodal. guest -> host: u32 kind (MP_HOLD_*, 0 = closed). host -> all: u32 count, then per
                            holding player u32 id, u32 kind (the whole list; a player not listed holds nothing) */
    MPF_GAMEOVER = 19,   /* mpgameover. host -> all: u32 the host's game-over pick (1 Cargar, 2 Nueva: its next city comes
                            to everyone by RESYNC "gameover <tab> ..."; 0 = the fired window is back, the host picks again) */
    MPF_TYPE_MAX = 19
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
int   net_rtt(int conn);                       /* last measured round trip in ms (rounded up), -1 none */
int   net_rtt_us(int conn);                    /* the same in microseconds (QueryPerformanceCounter), -1 none */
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

/* ------------------------------------------------------------------ phase 2 (stream mpturn): cmd / turn / hash
 * Frame payloads (all little-endian):
 *   MPF_CMD    guest -> host: one record (MP_COMMANDS.md section 4: u16 cls, u16 len, u32 seq, i32 day, body)
 *   MPF_TURN   host -> all:   u32 epoch, u32 boundary k, u32 sub (0 = the turn, 1.. = sub-turns while paused at k),
 *                             u32 count, then count records (seq = host order, day = k)
 *   MPF_HASH   guest -> host: u32 epoch, u32 k, u32 hash lo, u32 hash hi, u32 n, n x {u32 type, group, instance, crc}
 *   MPF_RESYNC host -> all:   u32 epoch, text reason. The host then saves and sends the city as at START.
 *   MPF_START  host -> all:   u32 seed, u32 start day, u32 turn days, u32 input delay (turns), u32 epoch, u32 random disasters (mpdis2)
 *                             (the first 12 bytes are protocol v1's; a v1 peer reads only those) */
#define WM_MP_TURN   (WM_APP + 0x6D6)          /* the turn engine has work on the game thread */
#define MPM_PAUSE    0xc2a35d7eu               /* stock pause / resume / speed messages (mpcmds MC_MSG) */
#define MPM_RESUME   0xc2a35d80u
#define MPM_SPEED    0xc2684065u
#define CMD_PASS     0                         /* sc3mp_cmd.c modes */
#define CMD_RECORD   1
#define CMD_REFUSE   2
#ifndef SC3KEY
#define SC3KEY(key) key
#endif

/* sc3mp_session.c helpers for the turn parts (game thread) */
BYTE *mp_city(void);                           /* the loaded city, or NULL */
BYTE *mp_msg_server(void);                     /* the GZ message server (vtable GZServiceD+0x14618), or NULL */
int   mp_city_post(DWORD id, DWORD arg);       /* queued post through the message server (vt+0x10) */
int   mp_city_post4(const DWORD *msg);
int   mp_game_save(const char *path);          /* the game's own Save command; 1 ok */
int   mp_role(void);                           /* 0 none, 1 host, 2 guest */
void  mp_send_host(int type, const void *a, DWORD alen, const void *b, DWORD blen);
void  mp_broadcast(int type, const void *a, DWORD alen, const void *b, DWORD blen);   /* host: to every guest */
int   mp_guest_ids(int *ids, int max);         /* host: ids of the guests in the session */
void  mp_notice(const char *key, const char *s_es, const char *s_en, ...);   /* a session line in the chat */
void  mp_host_resync(void);                    /* host: save, send, reload, START again (new epoch) */

/* sc3mp_turn.c */
void  turn_on_start(DWORD seed, long start_day, int turn_days, int delay, DWORD epoch);
void  turn_stop(int release, const char *why);
void  turn_pump(void);                         /* WM_MP_TURN */
void  turn_tick(void);                         /* WM_MP_TICK (250 ms) */
void  turn_on_frame(int from_id, int type, const BYTE *d, DWORD len);
int   turn_status(char *buf, int cap);
int   turn_ctl(const char *line);              /* test control lines; 1 = handled */
int   turn_active(void);
long  turn_day(void);
void  turn_local_cmd(const BYTE *rec, DWORD len);
DWORD turn_apply_msg(const DWORD *msg, char *out, int cap);
void  turn_set_config(int delay, int period, int credit, int hash, int autoresync, int hashlog);
int   turn_cfg_delay(void);
void  turn_set_start_lag(int ms);              /* mpinet: host, before turn_on_start: hold the prestart this much longer */
void  turn_resync_request(const char *why);   /* host; "join\t<name>" = a late player's join (mprejoin): no resync streak */
int   turn_hostonly(void);                     /* 1 while a host-only disaster runs (its resync is pending) */
void  turn_hostonly_auto(DWORD id);            /* mpdis2: the sim started a host-only disaster by itself */
int   mp_det_dispref_own(void);                /* mpdis2: this player's own random-disaster setting */
void  mp_det_dispref_set(int v, const char *why); /* mpdis2: the session's random-disaster setting (host's START) */
void  dis_test_period(void);                  /* mpdis2 test: SC3MP_TEST_DISPERIOD */

/* sc3mp_cmd.c */
int   cmd_install(BYTE *city, BYTE *msgsrv);
void  cmd_set_mode(int mode);
void  cmd_set_game_tid(DWORD tid);
DWORD cmd_apply(BYTE *city, const BYTE *rec, DWORD len, char *out, int cap);
const char *cmd_class_name(int cls);
void  cmd_stats(DWORD *recorded, DWORD *refused);
BYTE *cmd_cur_tool(void);
int   cmd_test_tool(const char *mod, DWORD apply_rva, DWORD cmdid, LONG x0, LONG z0, LONG x1, LONG z1, int coord);
void  cmd_test_tick(void);
int   cmd_test_road(BYTE *city, DWORD net, LONG x0, LONG z0, LONG x1, LONG z1);
int   cmd_test_funding(BYTE *city, DWORD dept, DWORD pct);
int   cmd_test_ordinance(BYTE *city, DWORD id, DWORD on);
int   cmd_test_ctl(BYTE *city, int n, char a[][64]);   /* mpmodcmd: mod-action test lines; 1 = handled */
void  cmd_test_line(const char *line);                  /* mpactions: the whole line, for text arguments */

/* sc3mp_hash.c */
int   hash_now(BYTE *city, DWORD out[2], BYTE *recs, int cap, int *nrec, DWORD *us);
void  hash_dump_dir(const char *dir);   /* non-NULL: the next hashes write every record's bytes there */

/* ------------------------------------------------------------------ sc3mp_det.c (stream mpdet): determinism
 * Stock behaviour until mp_det_begin; every part is listed at the top of sc3mp_det.c. */
#define MP_DET_CLOCK      1
#define MP_DET_SIM        2
#define MP_DET_NONE       0                    /* not a disaster id */
#define MP_DET_LOCKSTEP   1                    /* mp_det_disaster_mode: runs on every peer from the command */
#define MP_DET_HOST_ONLY  2                    /* only the host runs it, then RESYNC */
void  mp_det_begin(DWORD base);                /* game thread, before every session load (host reload, guest load, resync) */
void  mp_det_after_load(BYTE *city);           /* game thread, after the load, before the clock runs */
void  mp_det_end(void);                        /* game thread, the session is over: stock behaviour again */
void  mp_det_thread(int which);                /* MP_DET_CLOCK / MP_DET_SIM: first thing in a clock / sim-thread hook */
void  mp_det_applying(int on);                 /* 1 .. 0 around applying a turn's commands */
int   mp_det_disaster_mode(DWORD id);          /* disaster type id (message 0x6373D4E2 word 1) -> MP_DET_* */
DWORD mp_det_instances_created(void);         /* disaster instances created since begin */
int   mp_det_disaster_busy(void);           /* live SIMDSTR disaster instances, -1 none seen; sim held */
int   mp_det_active(void);
DWORD mp_det_seed_calls(void);                 /* Seed calls pinned since the last begin */
void  mp_det_report(void);                     /* counters into sc3mp.log */
void  mp_det_trace_boundary(long k);           /* SC3MP_DET_TRACE=1: one line per boundary */
void  mp_det_seed_dump(void);                  /* Seed call sites and counts since begin, into sc3mp.log */
void  mp_ticker_ui(int on);
int   mp_det_dstr_instances(DWORD *out, int cap);   /* mpdis2: live SIMDSTR instances of the city's layer (both sets) */
DWORD mp_det_serial(DWORD inst);               /* mpdis2: an instance's creation serial (DSTRORD), 0 = none */
/* ------------------------------------------------------------------ sc3mp_dis.c (stream mpdis2): disasters in lockstep */
void  dis_install(void);                       /* from det_install */
void  dis_begin(void);                         /* from mp_det_begin */
void  dis_report(void);                        /* from mp_det_report */
int   dis_drop_post(const DWORD *msg);         /* from ns_post: 1 = drop this message post */
int   dis_tornsim_on(void);                    /* TORNSIM installed: the tornado runs in lockstep */                    /* 1 .. 0 around our own news-ticker lines (their ids stay out of the sim's) */

/* ------------------------------------------------------------------ sc3mp_upnp.c (stream mpinet): router port mapping */
#define UP_OFF       0                         /* no mapping */
#define UP_BUSY      1                         /* a request to the router runs */
#define UP_MAPPED    2                         /* TCP port -> this PC, read back from the router */
#define UP_FAILED    3                         /* the router answered but refused */
#define UP_NOROUTER  4                         /* no UPnP IGD / NAT-PMP answer on the LAN */
#define UP_CONFLICT  5                         /* the port already goes to another device */
#define UPX_NONE     0                         /* external address classes */
#define UPX_PUBLIC   1
#define UPX_PRIVATE  2                         /* double NAT: this router sits behind another */
#define UPX_CGNAT    3                         /* 100.64/10: the ISP's NAT, no forward can work */
int   upnp_disabled(void);                     /* SC3MP_UPNP=0 */
int   upnp_open(int port);                     /* game thread: start mapping TCP port -> this PC (worker thread) */
void  upnp_close(void);                        /* remove our mapping (worker thread) */
void  upnp_exit(void);                         /* process exit: remove it now */
void  upnp_tick(void);                         /* 250 ms: lease renewal */
int   upnp_state(void);                        /* UP_* */
int   upnp_port(void);
int   upnp_ext_class(void);                    /* UPX_* */
int   upnp_check(void);                        /* -1 not run, 0 router did not loop back, 1 reached this PC */
int   upnp_take_notice(void);                  /* 1 once after each state change (chat line) */
void  upnp_info(char *ext, int ecap, char *model, int mcap, char *detail, int dcap);
int   upnp_local_ip(char *out, int cap);       /* this PC's LAN address (route to the default gateway), 1 ok */

/* ------------------------------------------------------------------ sc3mp_hold.c (stream mpmodal): holding dialogs */
void  hold_install(void);                      /* game thread: wrap city vt+0x21c / +0x220 once (SC3MP_HOLD=0: never) */
void  hold_session_start(void);                /* a session began: report what is open now */
int   hold_local_kind(void);                   /* MP_HOLD_* open on this PC */
int   hold_status(char *buf, int cap);         /* status file lines */
int   hold_ctl(const char *line);              /* test lines: dialog budget, endmodal n, fundsat k n */
void  hold_at_boundary(long k);                /* sc3mp_turn.c after_apply */
const char *mp_hold_name_en(int kind);
/* sc3mp_session.c */
void  mp_hold_local(int kind);                 /* this PC's holding dialog changed (sc3mp_hold.c) */
void  mp_gameover_pick(int choice);            /* mpgameover: this PC's fired window closed with 1 Cargar / 2 Nueva / 3 Salir / 0 */
int   mp_gameover_locked(void);                /* mpgameover: 1 = a guest in a session: its fired window takes no pick */
void  mp_gameover_refused(int result);         /* mpgameover: a guest's pick was refused (sc3mp_hold.c hook) */
const char *mp_gameover_line(void);            /* mpgameover: the Multiplayer window's game-over status text, or NULL */
/* sc3mp_hold.c (mpgameover) */
void  hold_tick(void);                         /* session tick: a pending close of the fired window */
void  hold_gameover_close(void);               /* close this PC's fired window with no choice (the host's city comes) */
int   hold_modal_nest(void);                   /* the SIMUI window manager's modal depth (-1 unknown) */
/* sc3mp_turn.c (mpgameover) */
void  turn_freeze(const char *why);            /* pause the clock of the city the engine ran (it is about to be replaced) */

#endif
