/* sc3mp_net.c - sc3mp.dll network layer (stream mpnet, 2026-12-03). MP_DESIGN.md part "net".
 *
 * Winsock TCP, one network thread, length-prefixed frames (sc3mp_int.h), inbound and outbound queues. The game thread
 * calls net_send / net_close / net_send_file; the net thread does every socket call except the listen bind (done on the
 * game thread so mp_host can report a busy port at once).
 *
 * Handled here, without the game thread:
 *   - PING every second on every open connection, PONG answered at once. So a guest whose game thread is busy for
 *     minutes (loading a 1024 city) still answers, and the round trip is the network's, not the game's.
 *     The round trip is timed with QueryPerformanceCounter in microseconds (stream mprejoin, 2026-12-03). mplan saw
 *     GetTickCount's 15.6 ms steps on a LAN (0 / 16 / 31 ms for a 3.5 ms network). The PING payload's second word is
 *     the sender's microsecond clock (low 32 bits): only the sender reads it back, so peers of either build interoperate.
 *     net_rtt reports milliseconds rounded up (a 0.3 ms loopback shows 1, a 3.4 ms LAN shows 4); net_rtt_us the raw
 *     microseconds.
 *   - Timeout: a connection that sent nothing (not even a PONG) for 20 s is closed ("no answer for 20 s").
 *     SC3MP_TIMEOUT_MS overrides (tests).
 *   - Connect timeout 10 s.
 *   - The city file stream: CITY_CHUNK frames are read from disk only while that connection has less than 256 KB
 *     queued, so a 10 MB city to 7 guests never sits in memory 7 times (the game is a 2 GB process that 1024 cities
 *     already push near the limit, memory project-resize-surface-leak).
 * Connection ids are slot | generation << 8, so a late event of a closed connection never lands on the next one that
 * reuses its slot.
 */
#include "sc3mp_int.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma comment(lib, "ws2_32.lib")

#define SEND_LOW      (256u << 10)     /* refill the file stream below this many queued bytes */
#define PING_MS       1000
#define CONNECT_MS    10000

typedef struct conn_t {
    SOCKET s;
    int    used;
    int    gen;
    int    connecting;          /* guest: connect() in progress */
    int    resolving;           /* guest: host name not resolved yet (done on the net thread) */
    int    closing;             /* close after the send queue is empty */
    char   host[256];
    int    port;
    char   peer[64];
    BYTE  *rb; DWORD rlen, rcap;
    BYTE  *sb; DWORD soff, slen, scap;   /* queued bytes are sb[soff .. soff+slen) */
    DWORD  last_rx, last_ping, t_open;
    DWORD  ping_token;
    int    rtt;                 /* ms, rounded up; -1 = not measured yet */
    int    rtt_us;              /* microseconds, last PONG */
    HANDLE fh; DWORD foff, ftotal; BYTE fsha[32];
} conn_t;

static conn_t g_c[NET_MAX_CONN];
static SOCKET g_listen = INVALID_SOCKET;
static CRITICAL_SECTION g_ncs, g_qcs;
static mp_in_t *g_qh, *g_qt;
static HANDLE g_thread;
static volatile LONG g_quit;
static int g_inited;
static DWORD g_timeout_ms = 20000;
static LARGE_INTEGER g_qpf;

/* microseconds since boot, low 32 bits (wraps every 71 minutes; only differences are used) */
static DWORD us_now(void) {
    LARGE_INTEGER t;
    if (!g_qpf.QuadPart) return GetTickCount() * 1000u;
    QueryPerformanceCounter(&t);
    return (DWORD)((unsigned __int64)t.QuadPart * 1000000u / (unsigned __int64)g_qpf.QuadPart);
}

/* ------------------------------------------------------------------ helpers */
static int cid_slot(int id) { int s = id & 0xff; return (s >= 0 && s < NET_MAX_CONN) ? s : -1; }
static conn_t *cid_get(int id) {   /* under g_ncs */
    int s = cid_slot(id);
    if (s < 0 || !g_c[s].used || g_c[s].gen != (id >> 8)) return NULL;
    return &g_c[s];
}
static int cid_of(int slot) { return slot | (g_c[slot].gen << 8); }

static void q_push(int conn, int type, int flags, const void *data, DWORD len) {
    mp_in_t *m = (mp_in_t *)malloc(sizeof(mp_in_t) + len);
    if (!m) { mp_log("NET> out of memory for a %lu byte inbound frame", len); return; }
    m->next = NULL; m->conn = conn; m->type = type; m->flags = flags; m->len = len;
    if (len) memcpy(m->data, data, len);
    m->data[len] = 0;
    EnterCriticalSection(&g_qcs);
    if (g_qt) g_qt->next = m; else g_qh = m;
    g_qt = m;
    LeaveCriticalSection(&g_qcs);
    mp_post_pump();
}
static void q_push_text(int conn, int type, const char *t) { q_push(conn, type, 0, t, (DWORD)strlen(t)); }

mp_in_t *net_take(void) {
    mp_in_t *m;
    if (!g_inited) return NULL;   /* the first pump runs before any host / join started Winsock */
    EnterCriticalSection(&g_qcs);
    m = g_qh;
    if (m) { g_qh = m->next; if (!g_qh) g_qt = NULL; }
    LeaveCriticalSection(&g_qcs);
    return m;
}

static int buf_reserve(BYTE **b, DWORD *cap, DWORD need) {
    BYTE *n;
    DWORD c = *cap ? *cap : 4096;
    if (need <= *cap) return 1;
    while (c < need) c *= 2;
    n = (BYTE *)realloc(*b, c);
    if (!n) return 0;
    *b = n; *cap = c;
    return 1;
}

/* append one frame to c's send queue (under g_ncs) */
static void c_queue(conn_t *c, int type, int flags, const void *a, DWORD alen, const void *b, DWORD blen) {
    DWORD len = alen + blen, at;
    BYTE *p;
    if (c->soff && c->soff > c->scap / 2) {           /* compact */
        memmove(c->sb, c->sb + c->soff, c->slen);
        c->soff = 0;
    }
    if (!buf_reserve(&c->sb, &c->scap, c->soff + c->slen + MP_FRAME_HDR + len)) {
        mp_log("NET> out of memory queueing %lu bytes to %s", len, c->peer);
        return;
    }
    at = c->soff + c->slen;
    p = c->sb + at;
    p[0] = (BYTE)len; p[1] = (BYTE)(len >> 8); p[2] = (BYTE)(len >> 16); p[3] = (BYTE)(len >> 24);
    p[4] = (BYTE)type; p[5] = (BYTE)(type >> 8); p[6] = (BYTE)flags; p[7] = (BYTE)(flags >> 8);
    if (alen) memcpy(p + MP_FRAME_HDR, a, alen);
    if (blen) memcpy(p + MP_FRAME_HDR + alen, b, blen);
    c->slen += MP_FRAME_HDR + len;
}

static void c_free(conn_t *c) {   /* under g_ncs */
    if (c->s != INVALID_SOCKET) closesocket(c->s);
    if (c->fh && c->fh != INVALID_HANDLE_VALUE) CloseHandle(c->fh);
    free(c->rb); free(c->sb);
    c->s = INVALID_SOCKET; c->rb = c->sb = NULL; c->rlen = c->rcap = c->soff = c->slen = c->scap = 0;
    c->fh = NULL; c->used = 0; c->connecting = c->resolving = c->closing = 0;
}

/* close with a reason pushed to the game thread (net thread, under g_ncs) */
static void c_drop(int slot, const char *why) {
    conn_t *c = &g_c[slot];
    int id = cid_of(slot);
    char t[300];
    _snprintf(t, sizeof(t) - 1, "%s", why); t[sizeof(t) - 1] = 0;
    mp_log("NET> conn %d (%s) closed: %s", id, c->peer, why);
    c_free(c);
    q_push_text(id, MPN_CLOSED, t);
}

static void sock_setup(SOCKET s) {
    u_long nb = 1;
    int one = 1, buf = 256 << 10;
    ioctlsocket(s, FIONBIO, &nb);
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char *)&buf, sizeof(buf));
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&buf, sizeof(buf));
}

static int slot_new(void) {   /* under g_ncs */
    int i;
    for (i = 0; i < NET_MAX_CONN; i++) {
        if (!g_c[i].used) {
            conn_t *c = &g_c[i];
            int gen = (c->gen + 1) & 0x7fffff;
            memset(c, 0, sizeof(*c));
            c->gen = gen ? gen : 1;
            c->s = INVALID_SOCKET;
            c->used = 1;
            c->rtt = -1;
            c->rtt_us = -1;
            c->t_open = c->last_rx = c->last_ping = GetTickCount();
            return i;
        }
    }
    return -1;
}

/* ------------------------------------------------------------------ frames in */
static void c_parse(int slot) {   /* under g_ncs */
    conn_t *c = &g_c[slot];
    DWORD off = 0;
    while (c->rlen - off >= MP_FRAME_HDR) {
        BYTE *p = c->rb + off;
        DWORD len = p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24);
        int type = p[4] | (p[5] << 8), flags = p[6] | (p[7] << 8);
        if (len > MP_FRAME_MAX) {
            char why[96];
            _snprintf(why, sizeof(why), "bad frame from the other side (length %lu, type %d)", len, type);
            c_drop(slot, why);
            return;
        }
        if (c->rlen - off < MP_FRAME_HDR + len) break;
        p += MP_FRAME_HDR;
        if (type == MPF_PING) {
            c_queue(c, MPF_PONG, 0, p, len, NULL, 0);
        } else if (type == MPF_PONG) {
            if (len >= 8) {
                DWORD tok = p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24);
                DWORD t0 = p[4] | (p[5] << 8) | (p[6] << 16) | ((DWORD)p[7] << 24);
                if (tok == c->ping_token) {
                    DWORD us = us_now() - t0;
                    if (us < 60000000u) { c->rtt_us = (int)us; c->rtt = (int)((us + 999) / 1000); }
                }
            }
        } else {
            q_push(cid_of(slot), type, flags, p, len);
        }
        off += MP_FRAME_HDR + len;
    }
    if (off) { memmove(c->rb, c->rb + off, c->rlen - off); c->rlen -= off; }
}

/* ------------------------------------------------------------------ file stream (net thread, under g_ncs) */
static void c_file_fill(int slot) {
    conn_t *c = &g_c[slot];
    static BYTE buf[MP_CHUNK + 4];
    DWORD want, got = 0;
    while (c->fh && c->slen < SEND_LOW) {
        if (c->foff >= c->ftotal) {
            int id = cid_of(slot);
            c_queue(c, MPF_CITY_END, 0, c->fsha, 32, NULL, 0);
            CloseHandle(c->fh); c->fh = NULL;
            mp_log("NET> conn %d: city stream done, %lu bytes", id, c->ftotal);
            q_push(id, MPN_SENT_FILE, 0, NULL, 0);
            return;
        }
        want = c->ftotal - c->foff;
        if (want > MP_CHUNK) want = MP_CHUNK;
        buf[0] = (BYTE)c->foff; buf[1] = (BYTE)(c->foff >> 8); buf[2] = (BYTE)(c->foff >> 16); buf[3] = (BYTE)(c->foff >> 24);
        if (!ReadFile(c->fh, buf + 4, want, &got, NULL) || got != want) {
            char why[96];
            _snprintf(why, sizeof(why), "reading the city file failed at byte %lu (error %lu)", c->foff, GetLastError());
            CloseHandle(c->fh); c->fh = NULL;
            c_drop(slot, why);
            return;
        }
        c_queue(c, MPF_CITY_CHUNK, 0, buf, 4 + got, NULL, 0);
        c->foff += got;
    }
}

/* ------------------------------------------------------------------ the net thread */
static void c_resolve_connect(int slot) {   /* under g_ncs (blocks only for a host name lookup) */
    conn_t *c = &g_c[slot];
    struct addrinfo hints, *res = NULL;
    char port[16], why[400];
    int rc;
    SOCKET s;
    c->resolving = 0;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    _snprintf(port, sizeof(port), "%d", c->port);
    rc = getaddrinfo(c->host, port, &hints, &res);
    if (rc || !res) {
        _snprintf(why, sizeof(why), "cannot find the address \"%s\" (error %d)", c->host, rc);
        c_drop(slot, why);
        return;
    }
    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { freeaddrinfo(res); c_drop(slot, "socket() failed"); return; }
    sock_setup(s);
    {   struct sockaddr_in *a = (struct sockaddr_in *)res->ai_addr;
        _snprintf(c->peer, sizeof(c->peer), "%u.%u.%u.%u:%d", a->sin_addr.S_un.S_un_b.s_b1, a->sin_addr.S_un.S_un_b.s_b2,
                  a->sin_addr.S_un.S_un_b.s_b3, a->sin_addr.S_un.S_un_b.s_b4, c->port); }
    rc = connect(s, res->ai_addr, (int)res->ai_addrlen);
    freeaddrinfo(res);
    c->s = s;
    if (rc == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) {
        _snprintf(why, sizeof(why), "cannot connect to %s (error %d)", c->peer, WSAGetLastError());
        c_drop(slot, why);
        return;
    }
    c->connecting = 1;
    c->t_open = GetTickCount();
    mp_log("NET> connecting to %s", c->peer);
}

static DWORD WINAPI net_thread(LPVOID unused) {
    static BYTE rbuf[64 << 10];
    DWORD last_ping_round = GetTickCount();
    (void)unused;
    while (!g_quit) {
        fd_set rs, ws, es;
        struct timeval tv = { 0, 20000 };
        int i, n = 0, rc;
        DWORD now;
        FD_ZERO(&rs); FD_ZERO(&ws); FD_ZERO(&es);
        EnterCriticalSection(&g_ncs);
        for (i = 0; i < NET_MAX_CONN; i++)
            if (g_c[i].used && g_c[i].resolving) c_resolve_connect(i);
        if (g_listen != INVALID_SOCKET) { FD_SET(g_listen, &rs); n++; }
        for (i = 0; i < NET_MAX_CONN; i++) {
            conn_t *c = &g_c[i];
            if (!c->used || c->s == INVALID_SOCKET) continue;
            if (c->connecting) { FD_SET(c->s, &ws); FD_SET(c->s, &es); n++; continue; }
            if (c->fh) c_file_fill(i);
            if (!c->used) continue;
            FD_SET(c->s, &rs);
            if (c->slen) FD_SET(c->s, &ws);
            n++;
        }
        LeaveCriticalSection(&g_ncs);
        if (!n) { Sleep(20); continue; }
        rc = select(0, &rs, &ws, &es, &tv);
        if (rc == SOCKET_ERROR) { Sleep(5); }
        now = GetTickCount();
        EnterCriticalSection(&g_ncs);
        if (rc > 0 && g_listen != INVALID_SOCKET && FD_ISSET(g_listen, &rs)) {
            struct sockaddr_in a;
            int al = sizeof(a), slot;
            SOCKET s = accept(g_listen, (struct sockaddr *)&a, &al);
            if (s != INVALID_SOCKET) {
                slot = slot_new();
                if (slot < 0) {
                    closesocket(s);
                    mp_log("NET> accept: no free slot, connection refused");
                } else {
                    conn_t *c = &g_c[slot];
                    sock_setup(s);
                    c->s = s;
                    _snprintf(c->peer, sizeof(c->peer), "%u.%u.%u.%u:%u", a.sin_addr.S_un.S_un_b.s_b1,
                              a.sin_addr.S_un.S_un_b.s_b2, a.sin_addr.S_un.S_un_b.s_b3, a.sin_addr.S_un.S_un_b.s_b4,
                              ntohs(a.sin_port));
                    mp_log("NET> accepted conn %d from %s", cid_of(slot), c->peer);
                    q_push(cid_of(slot), MPN_ACCEPTED, 0, c->peer, (DWORD)strlen(c->peer));
                }
            }
        }
        for (i = 0; i < NET_MAX_CONN; i++) {
            conn_t *c = &g_c[i];
            if (!c->used || c->s == INVALID_SOCKET) continue;
            if (c->connecting) {
                if (rc > 0 && FD_ISSET(c->s, &es)) {
                    int err = 0, el = sizeof(err);
                    char why[160];
                    getsockopt(c->s, SOL_SOCKET, SO_ERROR, (char *)&err, &el);
                    _snprintf(why, sizeof(why), "cannot connect to %s (%s, error %d)", c->peer,
                              err == WSAECONNREFUSED ? "nobody is hosting on that port" :
                              err == WSAETIMEDOUT ? "no answer" : "network error", err);
                    c_drop(i, why);
                } else if (rc > 0 && FD_ISSET(c->s, &ws)) {
                    c->connecting = 0;
                    c->last_rx = c->last_ping = now;
                    mp_log("NET> conn %d connected to %s", cid_of(i), c->peer);
                    q_push(cid_of(i), MPN_CONNECTED, 0, c->peer, (DWORD)strlen(c->peer));
                } else if ((LONG)(now - c->t_open) > CONNECT_MS) {
                    char why[160];
                    _snprintf(why, sizeof(why), "cannot connect to %s (no answer in %d s)", c->peer, CONNECT_MS / 1000);
                    c_drop(i, why);
                }
                continue;
            }
            if (rc > 0 && FD_ISSET(c->s, &rs)) {
                int got = recv(c->s, (char *)rbuf, sizeof(rbuf), 0);
                if (got == 0) { c_drop(i, "the other side closed the connection"); continue; }
                if (got < 0) {
                    int e = WSAGetLastError();
                    if (e != WSAEWOULDBLOCK) {
                        char why[96];
                        _snprintf(why, sizeof(why), "connection lost (%s, error %d)",
                                  e == WSAECONNRESET ? "reset by the other side" : "network error", e);
                        c_drop(i, why);
                        continue;
                    }
                } else {
                    if (!buf_reserve(&c->rb, &c->rcap, c->rlen + (DWORD)got)) { c_drop(i, "out of memory"); continue; }
                    memcpy(c->rb + c->rlen, rbuf, got);
                    c->rlen += got;
                    c->last_rx = now;
                    c_parse(i);
                    if (!c->used) continue;
                }
            }
            if (c->slen && rc > 0 && FD_ISSET(c->s, &ws)) {
                int sent = send(c->s, (const char *)c->sb + c->soff, (int)c->slen, 0);
                if (sent > 0) {
                    c->soff += sent; c->slen -= sent;
                    if (!c->slen) c->soff = 0;
                } else if (sent < 0 && WSAGetLastError() != WSAEWOULDBLOCK) {
                    char why[96];
                    _snprintf(why, sizeof(why), "connection lost while sending (error %d)", WSAGetLastError());
                    c_drop(i, why);
                    continue;
                }
            }
            if (c->closing && !c->slen && !c->fh) {
                mp_log("NET> conn %d (%s) closed after flush", cid_of(i), c->peer);
                shutdown(c->s, SD_SEND);
                c_free(c);
                continue;
            }
            if ((LONG)(now - c->last_rx) > (LONG)g_timeout_ms) {   /* signed: last_rx may be newer than now (set after now was read, e.g. at accept) */
                char why[96];
                _snprintf(why, sizeof(why), "no answer for %lu s", g_timeout_ms / 1000);
                c_drop(i, why);
                continue;
            }
        }
        if ((LONG)(now - last_ping_round) >= PING_MS) {
            last_ping_round = now;
            for (i = 0; i < NET_MAX_CONN; i++) {
                conn_t *c = &g_c[i];
                BYTE pl[8];
                DWORD t_us;
                if (!c->used || c->s == INVALID_SOCKET || c->connecting || c->closing) continue;
                c->ping_token++;
                t_us = us_now();
                memcpy(pl, &c->ping_token, 4); memcpy(pl + 4, &t_us, 4);
                c_queue(c, MPF_PING, 0, pl, 8, NULL, 0);
                c->last_ping = now;
            }
        }
        LeaveCriticalSection(&g_ncs);
    }
    return 0;
}

/* ------------------------------------------------------------------ API (game thread) */
int net_init(void) {
    WSADATA w;
    char v[32];
    int i;
    if (g_inited) return 1;
    if (WSAStartup(MAKEWORD(2, 2), &w)) { mp_log("NET> WSAStartup failed"); return 0; }
    InitializeCriticalSection(&g_ncs);
    InitializeCriticalSection(&g_qcs);
    for (i = 0; i < NET_MAX_CONN; i++) g_c[i].s = INVALID_SOCKET;
    if (GetEnvironmentVariableA("SC3MP_TIMEOUT_MS", v, sizeof(v)) && atoi(v) >= 1000) g_timeout_ms = (DWORD)atoi(v);
    if (!QueryPerformanceFrequency(&g_qpf)) g_qpf.QuadPart = 0;
    g_thread = CreateThread(NULL, 0, net_thread, NULL, 0, NULL);
    g_inited = 1;
    mp_log("NET> ready (Winsock %d.%d, timeout %lu ms)", LOBYTE(w.wVersion), HIBYTE(w.wVersion), g_timeout_ms);
    return 1;
}

int net_listen(int port, char *err, int cap) {
    struct sockaddr_in a;
    SOCKET s;
    BOOL excl = TRUE;
    if (!net_init()) { _snprintf(err, cap, "network start failed"); return 0; }
    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { _snprintf(err, cap, "socket() failed (%d)", WSAGetLastError()); return 0; }
    /* exclusive: a second host on the same port must fail, not share it */
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof(excl));
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof(a)) == SOCKET_ERROR) {
        int e = WSAGetLastError();
        _snprintf(err, cap, "port %d %s (error %d)", port, e == WSAEADDRINUSE || e == WSAEACCES ? "is already in use" : "cannot be opened", e);
        closesocket(s);
        return 0;
    }
    if (listen(s, 8) == SOCKET_ERROR) {
        _snprintf(err, cap, "listen on port %d failed (%d)", port, WSAGetLastError());
        closesocket(s);
        return 0;
    }
    { u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); }
    EnterCriticalSection(&g_ncs);
    if (g_listen != INVALID_SOCKET) closesocket(g_listen);
    g_listen = s;
    LeaveCriticalSection(&g_ncs);
    mp_log("NET> listening on 0.0.0.0:%d", port);
    return 1;
}

int net_connect(const char *host, int port) {
    int slot, id;
    if (!net_init()) return -1;
    EnterCriticalSection(&g_ncs);
    slot = slot_new();
    if (slot < 0) { LeaveCriticalSection(&g_ncs); return -1; }
    lstrcpynA(g_c[slot].host, host, sizeof(g_c[slot].host));
    g_c[slot].port = port;
    g_c[slot].resolving = 1;
    _snprintf(g_c[slot].peer, sizeof(g_c[slot].peer), "%s:%d", host, port);
    id = cid_of(slot);
    LeaveCriticalSection(&g_ncs);
    return id;
}

void net_send(int conn, int type, const void *a, DWORD alen, const void *b, DWORD blen) {
    conn_t *c;
    if (!g_inited) return;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c && !c->closing && c->s != INVALID_SOCKET) c_queue(c, type, 0, a, alen, b, blen);
    LeaveCriticalSection(&g_ncs);
}

void net_send_file(int conn, const char *path, DWORD total, const BYTE sha[32]) {
    conn_t *c;
    HANDLE f;
    if (!g_inited) return;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (!c || f == INVALID_HANDLE_VALUE) {
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        LeaveCriticalSection(&g_ncs);
        mp_log("NET> send_file to conn %d: %s", conn, c ? "cannot open the file" : "connection gone");
        return;
    }
    if (c->fh) CloseHandle(c->fh);
    c->fh = f; c->foff = 0; c->ftotal = total;
    memcpy(c->fsha, sha, 32);
    LeaveCriticalSection(&g_ncs);
}

void net_close(int conn, int after_flush) {
    conn_t *c;
    if (!g_inited) return;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c) {
        if (after_flush && c->s != INVALID_SOCKET && !c->connecting) c->closing = 1;
        else c_free(c);
    }
    LeaveCriticalSection(&g_ncs);
}

void net_unlisten(void) {
    if (!g_inited) return;
    EnterCriticalSection(&g_ncs);
    if (g_listen != INVALID_SOCKET) { closesocket(g_listen); g_listen = INVALID_SOCKET; mp_log("NET> listener closed"); }
    LeaveCriticalSection(&g_ncs);
}

void net_stop_all(void) {
    int i;
    if (!g_inited) return;
    EnterCriticalSection(&g_ncs);
    if (g_listen != INVALID_SOCKET) { closesocket(g_listen); g_listen = INVALID_SOCKET; mp_log("NET> listener closed"); }
    for (i = 0; i < NET_MAX_CONN; i++) if (g_c[i].used) c_free(&g_c[i]);
    LeaveCriticalSection(&g_ncs);
    {   mp_in_t *m;   /* events of the closed connections are stale now */
        while ((m = net_take()) != NULL) free(m); }
}

int net_rtt(int conn) {
    conn_t *c;
    int r = -1;
    if (!g_inited) return -1;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c) r = c->rtt;
    LeaveCriticalSection(&g_ncs);
    return r;
}

int net_rtt_us(int conn) {
    conn_t *c;
    int r = -1;
    if (!g_inited) return -1;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c) r = c->rtt_us;
    LeaveCriticalSection(&g_ncs);
    return r;
}

int net_pending_bytes(int conn) {
    conn_t *c;
    int r = 0;
    if (!g_inited) return 0;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c) r = (int)c->slen + (c->fh ? (int)(c->ftotal - c->foff) : 0);
    LeaveCriticalSection(&g_ncs);
    return r;
}

const char *net_peer(int conn) {
    static char out[64];
    conn_t *c;
    out[0] = 0;
    if (!g_inited) return out;
    EnterCriticalSection(&g_ncs);
    c = cid_get(conn);
    if (c) lstrcpynA(out, c->peer, sizeof(out));
    LeaveCriticalSection(&g_ncs);
    return out;
}

/* flush what is queued for up to `ms` (used when the game window closes, so BYE reaches the others) */
void net_flush(DWORD ms) {
    DWORD t0 = GetTickCount();
    int i, busy;
    if (!g_inited) return;
    do {
        busy = 0;
        EnterCriticalSection(&g_ncs);
        for (i = 0; i < NET_MAX_CONN; i++) if (g_c[i].used && g_c[i].slen && !g_c[i].connecting) busy = 1;
        LeaveCriticalSection(&g_ncs);
        if (!busy) break;
        Sleep(10);
    } while (GetTickCount() - t0 < ms);
}

void net_shutdown(void) {
    if (!g_inited) return;
    InterlockedExchange(&g_quit, 1);
    if (g_thread) { WaitForSingleObject(g_thread, 500); CloseHandle(g_thread); g_thread = NULL; }
}
