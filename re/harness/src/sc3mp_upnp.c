/* sc3mp_upnp.c - "Open the port on my router" for the host (stream mpinet, 2026-12-05).
 *
 * Opt-in from the Multiplayer window (or [net] upnp=1 in sc3mp.ini): while this PC hosts, ask the LAN router to forward
 * TCP <port> to this PC, read the router's external address so the window can show what to send a friend, and remove
 * the mapping when the session ends or the game closes. Nothing here leaves the LAN: SSDP multicast
 * 239.255.255.250:1900, HTTP to the router's own description / control URLs, NAT-PMP UDP to the default gateway
 * port 5351. No third-party "what is my IP" service, no Windows Firewall change (the firewall prompt still appears the
 * first time the game listens).
 *
 * Protocols, tried in this order:
 *   1. UPnP IGD (WANIPConnection:2/:1 or WANPPPConnection:1): GetExternalIPAddress, AddPortMapping (lease 2 h, renewed
 *      every 30 min; a router that only takes permanent leases (error 725) gets lease 0 and the mapping is still removed
 *      on leave), GetSpecificPortMappingEntry to read it back, DeletePortMapping on close.
 *   2. NAT-PMP (RFC 6886): opcode 0 = external address, opcode 2 = map TCP (lifetime 2 h, renewed at half), lifetime 0
 *      on close.
 * Reference and LAN check: re/tools/sc3mp/upnp_probe.py (same requests). The LAN router here (TP-Link BE65Pro,
 * MiniUPnPd 2.2.2) answers both (verify/mpinet/RESULTS.md).
 *
 * The external address is classified: public = friends can reach it once mapped; private (10/8, 172.16/12, 192.168/16)
 * = this router sits behind another router (double NAT): the mapping only opens the inner one; 100.64/10 = the ISP's
 * carrier-grade NAT: no port forward can work, only a relay (re/analysis/MP_RELAY_DESIGN.md) or a VPN.
 *
 * Connection check (after a mapping): connect from this PC to <external>:<port>. Routers with NAT loopback send it
 * back to our own listener; a connection proves the forward works. No connection is NOT proof of failure (many
 * routers have no loopback): the line then says only that the check could not confirm it. A friend's join is the
 * real test.
 *
 * Threads: one worker thread per request (open / close / check), never the game thread; it writes the state under
 * g_ucs and the game thread reads it (upnp_state / upnp_line / upnp_notice). Switch: SC3MP_UPNP=0 = never touch the
 * router (the button says so).
 */
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include "sc3mp_int.h"
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma comment(lib, "iphlpapi.lib")

#define UP_LEASE_DEF  7200        /* seconds */
#define UP_RENEW_MS   (30 * 60 * 1000)
#define UP_DESC_DEF   "SimCity 3000 multiplayer"
/* Tests on a real router: SC3MP_UPNP_LEASE=<s> and SC3MP_UPNP_DESC=<text> replace the lease and the description, and
 * while a lease is forced the permanent-lease fallback (error 725) is off, so a test never leaves a mapping without
 * an expiry. */
static int    g_lease = UP_LEASE_DEF;
static int    g_lease_forced;
static char   g_desc[64] = UP_DESC_DEF;
#define UP_LEASE      g_lease
#define UP_DESC       g_desc

static CRITICAL_SECTION g_ucs;
static int    g_uinit;
static volatile LONG g_ustate = UP_OFF;
static volatile LONG g_ubusy;            /* a worker runs */
static volatile LONG g_close_req;        /* the session ended while the open request was still running */
static int    g_uport;                   /* mapped external = internal port */
static int    g_uproto;                  /* 1 = UPnP IGD, 2 = NAT-PMP */
static int    g_uperm;                   /* the router took only a permanent lease */
static char   g_ctl[300], g_stype[100];  /* UPnP control URL + service type */
static char   g_gw[20], g_local[20], g_ext[20], g_model[96];
static int    g_extclass;                /* UPX_* */
static char   g_detail[200];             /* English detail for the log / status (error codes) */
static DWORD  g_mapped_t;
static volatile LONG g_notice;           /* a new result for the chat line (game thread takes it) */
static int    g_check = -1;              /* -1 not run, 0 no loopback answer, 1 reached our listener */
static int    g_off = -1;
static int    g_dry;                     /* SC3MP_UPNP=dry: discovery and the external address only, no mapping (tests) */

static void u_init(void) {
    char v[8];
    if (g_uinit) return;
    InitializeCriticalSection(&g_ucs);
    g_uinit = 1;
    g_off = GetEnvironmentVariableA("SC3MP_UPNP", v, sizeof(v)) && v[0] == '0';
    g_dry = GetEnvironmentVariableA("SC3MP_UPNP", v, sizeof(v)) && !_stricmp(v, "dry");
    {   char t[64];
        if (GetEnvironmentVariableA("SC3MP_UPNP_LEASE", t, sizeof(t)) && atoi(t) >= 60) { g_lease = atoi(t); g_lease_forced = 1; }
        if (GetEnvironmentVariableA("SC3MP_UPNP_DESC", t, sizeof(t)) && t[0]) {
            char *q;
            for (q = t; *q; q++) if (*q == '<' || *q == '>' || *q == '&') *q = ' ';   /* goes into XML */
            lstrcpynA(g_desc, t, sizeof(g_desc));
        }
    }
}

static void set_state(int st, const char *detail) {
    EnterCriticalSection(&g_ucs);
    g_ustate = st;
    if (detail) lstrcpynA(g_detail, detail, sizeof(g_detail));
    LeaveCriticalSection(&g_ucs);
    InterlockedExchange(&g_notice, 1);
    mp_log("UPNP> state %d: %s", st, detail ? detail : "");
}

/* ------------------------------------------------------------------ addresses */
static int ext_class(const char *ip) {
    unsigned a, b, c, d;
    if (sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || a > 255 || b > 255) return UPX_NONE;
    if (a == 0) return UPX_NONE;
    if (a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168) || (a == 169 && b == 254)) return UPX_PRIVATE;
    if (a == 100 && b >= 64 && b <= 127) return UPX_CGNAT;
    if (a == 127 || a >= 224) return UPX_NONE;
    return UPX_PUBLIC;
}

/* default gateway (lowest metric 0.0.0.0/0 route) and the local address that reaches it */
static int find_gateway(void) {
    MIB_IPFORWARDTABLE *t = NULL;
    ULONG sz = 0;
    DWORD best = 0xffffffff, gw = 0;
    unsigned i;
    SOCKET s;
    struct sockaddr_in sa;
    int l = sizeof(sa);
    if (GetIpForwardTable(NULL, &sz, TRUE) != ERROR_INSUFFICIENT_BUFFER) return 0;
    t = (MIB_IPFORWARDTABLE *)malloc(sz);
    if (!t) return 0;
    if (GetIpForwardTable(t, &sz, TRUE) == NO_ERROR)
        for (i = 0; i < t->dwNumEntries; i++) {
            MIB_IPFORWARDROW *r = &t->table[i];
            if (r->dwForwardDest == 0 && r->dwForwardMask == 0 && r->dwForwardNextHop && r->dwForwardMetric1 < best) {
                best = r->dwForwardMetric1; gw = r->dwForwardNextHop;
            }
        }
    free(t);
    if (!gw) return 0;
    lstrcpynA(g_gw, inet_ntoa(*(struct in_addr *)&gw), sizeof(g_gw));
    /* the local address: a UDP socket "connected" to the gateway (connect on UDP sends nothing) */
    s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return 0;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET; sa.sin_port = htons(5351); sa.sin_addr.s_addr = gw;
    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) == 0 && getsockname(s, (struct sockaddr *)&sa, &l) == 0)
        lstrcpynA(g_local, inet_ntoa(sa.sin_addr), sizeof(g_local));
    closesocket(s);
    return g_local[0] != 0;
}

/* ------------------------------------------------------------------ tiny HTTP over TCP (LAN only) */
static int tcp_connect(const char *ip, int port, int ms) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in sa;
    u_long nb = 1;
    fd_set ws, es;
    struct timeval tv;
    if (s == INVALID_SOCKET) return -1;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET; sa.sin_port = htons((u_short)port); sa.sin_addr.s_addr = inet_addr(ip);
    ioctlsocket(s, FIONBIO, &nb);
    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) { closesocket(s); return -1; }
    FD_ZERO(&ws); FD_ZERO(&es); FD_SET(s, &ws); FD_SET(s, &es);
    tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
    if (select(0, NULL, &ws, &es, &tv) != 1 || FD_ISSET(s, &es)) { closesocket(s); return -1; }
    nb = 0;
    ioctlsocket(s, FIONBIO, &nb);
    return (int)s;
}

/* url "http://a.b.c.d:port/path" -> ip, port, path */
static int split_url(const char *url, char *ip, int ipcap, int *port, char *path, int pcap) {
    const char *h, *c, *sl;
    int n;
    if (_strnicmp(url, "http://", 7)) return 0;
    h = url + 7;
    sl = strchr(h, '/');
    c = strchr(h, ':');
    if (c && (!sl || c < sl)) { n = (int)(c - h); *port = atoi(c + 1); }
    else { n = sl ? (int)(sl - h) : lstrlenA(h); *port = 80; }
    if (n <= 0 || n >= ipcap) return 0;
    memcpy(ip, h, n); ip[n] = 0;
    lstrcpynA(path, sl ? sl : "/", pcap);
    return 1;
}

/* GET (body NULL) or SOAP POST; returns the HTTP status code (0 = no answer), body in out (0-terminated, dechunked) */
static int http_req(const char *url, const char *action, const char *body, char *out, int cap) {
    char ip[64], path[256], *req, *p;
    int port, s, n = 0, code = 0, bl = body ? lstrlenA(body) : 0;
    DWORD to = 4000;
    out[0] = 0;
    if (!split_url(url, ip, sizeof(ip), &port, path, sizeof(path))) return 0;
    if (ext_class(ip) != UPX_PRIVATE) { mp_log("UPNP> refused a non-LAN URL %s", url); return 0; }   /* LAN only */
    s = tcp_connect(ip, port, 3000);
    if (s < 0) return 0;
    setsockopt((SOCKET)s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&to, sizeof(to));
    req = (char *)malloc(1024 + bl);
    if (!req) { closesocket((SOCKET)s); return 0; }
    if (body)
        n = _snprintf(req, 1024 + bl, "POST %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n"
                      "SOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\n\r\n%s", path, ip, port, g_stype, action, bl, body);
    else
        n = _snprintf(req, 1024, "GET %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\n\r\n", path, ip, port);
    send((SOCKET)s, req, n, 0);
    free(req);
    n = 0;
    for (;;) {
        int r = recv((SOCKET)s, out + n, cap - 1 - n, 0);
        if (r <= 0) break;
        n += r;
        if (n >= cap - 1) break;
    }
    closesocket((SOCKET)s);
    out[n] = 0;
    if (n > 12 && !_strnicmp(out, "HTTP/1.", 7)) code = atoi(out + 9);
    p = strstr(out, "\r\n\r\n");
    if (!p) return code;
    {   int chunked = 0;
        char *te = out;
        while ((te = strstr(te, "\r\n")) && te < p) { te += 2; if (!_strnicmp(te, "transfer-encoding:", 18) && strstr(te, "chunked") && strstr(te, "chunked") < strstr(te, "\r\n")) chunked = 1; }
        p += 4;
        if (!chunked) memmove(out, p, lstrlenA(p) + 1);
        else {   /* dechunk in place */
            char *w = out;
            while (*p) {
                long len = strtol(p, NULL, 16);
                char *d = strstr(p, "\r\n");
                if (len <= 0 || !d) break;
                d += 2;
                if (d + len > out + n) len = (long)(out + n - d);
                memmove(w, d, len); w += len;
                p = d + len;
                if (p[0] == '\r' && p[1] == '\n') p += 2;
            }
            *w = 0;
        }
    }
    return code;
}

/* value of the first <tag>...</tag> (any namespace prefix) after `from` */
static int xml_val(const char *xml, const char *tag, char *out, int cap) {
    const char *p = xml;
    int tl = lstrlenA(tag);
    out[0] = 0;
    while ((p = strchr(p, '<')) != NULL) {
        const char *q = p + 1, *colon, *gt = strchr(q, '>');
        if (!gt) return 0;
        colon = (const char *)memchr(q, ':', gt - q);
        if (colon && colon < gt) q = colon + 1;
        if (!_strnicmp(q, tag, tl) && (q[tl] == '>' || q[tl] == ' ')) {
            const char *v = gt + 1, *e = strchr(v, '<');
            int n;
            if (!e) return 0;
            n = (int)(e - v);
            while (n > 0 && (*v == ' ' || *v == '\r' || *v == '\n' || *v == '\t')) { v++; n--; }
            while (n > 0 && (v[n - 1] == ' ' || v[n - 1] == '\r' || v[n - 1] == '\n' || v[n - 1] == '\t')) n--;
            if (n >= cap) n = cap - 1;
            memcpy(out, v, n); out[n] = 0;
            return 1;
        }
        p = gt + 1;
    }
    return 0;
}

static int soap(const char *action, const char *args, char *out, int cap) {
    char body[1500];
    _snprintf(body, sizeof(body), "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
              "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
              action, g_stype, args ? args : "", action);
    body[sizeof(body) - 1] = 0;
    return http_req(g_ctl, action, body, out, cap);
}

/* ------------------------------------------------------------------ UPnP IGD discovery */
static const char *k_wan[] = { "urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1",
                               "urn:schemas-upnp-org:service:WANPPPConnection:1" };

/* device description -> control URL of the first WAN connection service, model name */
static int read_description(const char *loc) {
    static char xml[65536];
    char base[300], ip[64], path[256], ctl[300];
    const char *p;
    int port, i, code = http_req(loc, NULL, NULL, xml, sizeof(xml));
    if (code != 200) { mp_log("UPNP> description %s: HTTP %d", loc, code); return 0; }
    if (!xml_val(xml, "modelName", g_model, sizeof(g_model))) g_model[0] = 0;
    { char fn[64], mf[64];
      if (xml_val(xml, "manufacturer", mf, sizeof(mf)) && mf[0] && _strnicmp(g_model, mf, lstrlenA(mf))) {
          lstrcpynA(fn, g_model, sizeof(fn)); _snprintf(g_model, sizeof(g_model) - 1, "%s %s", mf, fn); } }
    if (!xml_val(xml, "URLBase", base, sizeof(base)) || !base[0]) lstrcpynA(base, loc, sizeof(base));
    if (!split_url(base, ip, sizeof(ip), &port, path, sizeof(path))) return 0;
    for (i = 0; i < 3; i++) {
        p = strstr(xml, k_wan[i]);
        if (!p) continue;
        if (!xml_val(p, "controlURL", ctl, sizeof(ctl)) || !ctl[0]) continue;
        if (!_strnicmp(ctl, "http://", 7)) lstrcpynA(g_ctl, ctl, sizeof(g_ctl));
        else _snprintf(g_ctl, sizeof(g_ctl) - 1, "http://%s:%d%s%s", ip, port, ctl[0] == '/' ? "" : "/", ctl);
        lstrcpynA(g_stype, k_wan[i], sizeof(g_stype));
        mp_log("UPNP> %s: %s at %s (%s)", loc, g_stype, g_ctl, g_model);
        return 1;
    }
    return 0;
}

static int ssdp_discover(void) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in to, me, from;
    char buf[2048], locs[4][300];
    int i, nloc = 0, ttl = 2, fl;
    DWORD t0 = GetTickCount(), rto = 250;
    const char *st[] = { "urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
                         "urn:schemas-upnp-org:service:WANIPConnection:1" };
    if (s == INVALID_SOCKET) return 0;
    memset(&me, 0, sizeof(me));
    me.sin_family = AF_INET; me.sin_addr.s_addr = inet_addr(g_local);
    bind(s, (struct sockaddr *)&me, sizeof(me));
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_TTL, (const char *)&ttl, sizeof(ttl));
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&me.sin_addr, sizeof(me.sin_addr));
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&rto, sizeof(rto));
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET; to.sin_port = htons(1900); to.sin_addr.s_addr = inet_addr("239.255.255.250");
    for (i = 0; i < 3; i++) {
        int n = _snprintf(buf, sizeof(buf), "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: %s\r\n\r\n", st[i]);
        sendto(s, buf, n, 0, (struct sockaddr *)&to, sizeof(to));
    }
    while (GetTickCount() - t0 < 2500 && nloc < 4) {
        int n;
        fl = sizeof(from);
        n = recvfrom(s, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &fl);
        if (n <= 0) continue;
        buf[n] = 0;
        {   char *l = buf, *e, loc[300];
            loc[0] = 0;
            while ((e = strstr(l, "\r\n")) != NULL) {
                *e = 0;
                if (!_strnicmp(l, "LOCATION:", 9)) { l += 9; while (*l == ' ') l++; lstrcpynA(loc, l, sizeof(loc)); }
                l = e + 2;
            }
            if (loc[0]) {
                int dup = 0, k;
                for (k = 0; k < nloc; k++) if (!lstrcmpiA(locs[k], loc)) dup = 1;
                /* the gateway's answer first */
                if (!dup) {
                    if (!lstrcmpA(inet_ntoa(from.sin_addr), g_gw) && nloc) { memmove(locs[1], locs[0], sizeof(locs[0]) * nloc); lstrcpynA(locs[0], loc, sizeof(locs[0])); }
                    else lstrcpynA(locs[nloc], loc, sizeof(locs[0]));
                    nloc++;
                }
            }
        }
    }
    closesocket(s);
    mp_log("UPNP> SSDP: %d answer(s) in %lu ms", nloc, GetTickCount() - t0);
    for (i = 0; i < nloc; i++) if (read_description(locs[i])) return 1;
    return 0;
}

static int upnp_err(const char *xml) {   /* UPnPError errorCode, 0 = none */
    char v[16];
    return xml_val(xml, "errorCode", v, sizeof(v)) ? atoi(v) : 0;
}

static int igd_external(void) {
    static char x[8192];
    int code = soap("GetExternalIPAddress", NULL, x, sizeof(x));
    char ip[32];
    if (code != 200 || !xml_val(x, "NewExternalIPAddress", ip, sizeof(ip))) return 0;
    lstrcpynA(g_ext, ip, sizeof(g_ext));
    g_extclass = ext_class(ip);
    return 1;
}

/* 1 ok, else -UPnP error code (or -1 no answer) */
static int igd_add(int port, int lease) {
    static char x[8192];
    char args[700];
    int code;
    _snprintf(args, sizeof(args), "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>TCP</NewProtocol>"
              "<NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>"
              "<NewPortMappingDescription>%s</NewPortMappingDescription><NewLeaseDuration>%d</NewLeaseDuration>",
              port, port, g_local, UP_DESC, lease);
    code = soap("AddPortMapping", args, x, sizeof(x));
    if (code == 200) return 1;
    return code ? -(upnp_err(x) ? upnp_err(x) : code) : -1;
}

/* 1 = mapped to this PC, 0 = not mapped, 2 = mapped to another device (client in `who`) */
static int igd_get(int port, char *who, int cap) {
    static char x[8192];
    char args[300], cl[32];
    int code;
    _snprintf(args, sizeof(args), "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>TCP</NewProtocol>", port);
    code = soap("GetSpecificPortMappingEntry", args, x, sizeof(x));
    if (code != 200 || !xml_val(x, "NewInternalClient", cl, sizeof(cl))) return 0;
    if (who) lstrcpynA(who, cl, cap);
    return !lstrcmpA(cl, g_local) ? 1 : 2;
}

static int igd_del(int port) {
    static char x[8192];
    char args[300];
    _snprintf(args, sizeof(args), "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>TCP</NewProtocol>", port);
    return soap("DeletePortMapping", args, x, sizeof(x)) == 200;
}

/* ------------------------------------------------------------------ NAT-PMP */
static int pmp(const BYTE *req, int rl, BYTE *ans, int acap) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in to, from;
    DWORD wait = 250;
    int i, n = -1, fl;
    if (s == INVALID_SOCKET) return -1;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET; to.sin_port = htons(5351); to.sin_addr.s_addr = inet_addr(g_gw);
    for (i = 0; i < 4 && n < 0; i++, wait *= 2) {   /* RFC 6886: 250 ms, doubling */
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, sizeof(wait));
        sendto(s, (const char *)req, rl, 0, (struct sockaddr *)&to, sizeof(to));
        fl = sizeof(from);
        n = recvfrom(s, (char *)ans, acap, 0, (struct sockaddr *)&from, &fl);
        if (n > 0 && from.sin_addr.s_addr != to.sin_addr.s_addr) n = -1;
        if (n < 0 && WSAGetLastError() == WSAECONNRESET) break;   /* ICMP unreachable: no NAT-PMP */
    }
    closesocket(s);
    return n;
}

static int pmp_external(void) {
    BYTE q[2] = { 0, 0 }, a[16];
    int n = pmp(q, 2, a, sizeof(a));
    struct in_addr in;
    if (n < 12 || a[1] != 128 || (a[2] | a[3])) return 0;
    memcpy(&in, a + 8, 4);
    lstrcpynA(g_ext, inet_ntoa(in), sizeof(g_ext));
    g_extclass = ext_class(g_ext);
    return 1;
}

/* map (lifetime > 0) or remove (0); returns the granted lifetime, -1 failed */
static int pmp_map(int port, int life) {
    BYTE q[12], a[16];
    int n;
    q[0] = 0; q[1] = 2; q[2] = q[3] = 0;
    q[4] = (BYTE)(port >> 8); q[5] = (BYTE)port;
    q[6] = life ? (BYTE)(port >> 8) : 0; q[7] = life ? (BYTE)port : 0;   /* RFC 6886: a delete suggests external port 0 */
    q[8] = (BYTE)(life >> 24); q[9] = (BYTE)(life >> 16); q[10] = (BYTE)(life >> 8); q[11] = (BYTE)life;
    n = pmp(q, 12, a, sizeof(a));
    if (n < 16 || a[1] != 130 || (a[2] | a[3])) { mp_log("UPNP> NAT-PMP map %d life %d: %s (%d)", port, life, n < 0 ? "no answer" : "refused", n >= 4 ? (a[2] << 8 | a[3]) : -1); return -1; }
    if (life && ((a[10] << 8) | a[11]) != port) mp_log("UPNP> NAT-PMP gave external port %d, not %d", (a[10] << 8) | a[11], port);
    return (int)((DWORD)a[12] << 24 | (DWORD)a[13] << 16 | (DWORD)a[14] << 8 | a[15]);
}

/* ------------------------------------------------------------------ connection check (router loopback) */
static void loopback_check(void) {
    int s;
    if (g_extclass != UPX_PUBLIC && g_extclass != UPX_PRIVATE) { g_check = -1; return; }
    s = tcp_connect(g_ext, g_uport, 3000);
    g_check = s >= 0;
    if (s >= 0) closesocket((SOCKET)s);
    mp_log("UPNP> loopback check %s:%d: %s", g_ext, g_uport, g_check ? "reached this PC" : "no answer (the router may not loop back)");
}

/* ------------------------------------------------------------------ worker */
enum { JOB_OPEN = 1, JOB_CLOSE, JOB_RENEW };
static DWORD WINAPI worker(void *arg) {
    int job = (int)(INT_PTR)arg, rc;
    char who[32], d[200];
    if (job == JOB_CLOSE) {
        if (g_uproto == 1) rc = igd_del(g_uport);
        else if (g_uproto == 2) rc = pmp_map(g_uport, 0) >= 0;
        else rc = 1;
        mp_log("UPNP> mapping TCP %d removed: %s", g_uport, rc ? "ok" : "FAILED (it expires by itself)");
        g_uproto = 0;
        set_state(UP_OFF, rc ? "mapping removed" : "removal failed");
        InterlockedExchange(&g_ubusy, 0);
        return 0;
    }
    if (job == JOB_RENEW) {
        rc = g_uproto == 1 ? igd_add(g_uport, g_uperm ? 0 : UP_LEASE) : pmp_map(g_uport, UP_LEASE);
        mp_log("UPNP> renew TCP %d: %d", g_uport, rc);
        g_mapped_t = GetTickCount();
        InterlockedExchange(&g_ubusy, 0);
        return 0;
    }
    /* open */
    g_ctl[0] = g_stype[0] = g_ext[0] = g_model[0] = 0; g_extclass = UPX_NONE; g_check = -1; g_uperm = 0;
    if (!find_gateway()) { set_state(UP_FAILED, "no default gateway"); InterlockedExchange(&g_ubusy, 0); return 0; }
    mp_log("UPNP> gateway %s, this PC %s, port %d", g_gw, g_local, g_uport);
    if (ssdp_discover()) {
        igd_external();
        rc = igd_get(g_uport, who, sizeof(who));
        if (g_dry) {   /* read-only: what the router says, nothing changed */
            char e2[20];
            int pm;
            lstrcpynA(e2, g_ext, sizeof(e2));
            pm = pmp_external();
            _snprintf(d, sizeof(d), "dry run: UPnP %s (%s), external %s class %d, TCP %d %s%s; NAT-PMP %s", g_model, g_stype, e2,
                      ext_class(e2), g_uport, rc == 1 ? "mapped to this PC" : rc == 2 ? "mapped to " : "not mapped", rc == 2 ? who : "",
                      pm ? "answers" : "no answer");
            lstrcpynA(g_ext, e2[0] ? e2 : g_ext, sizeof(g_ext));
            g_extclass = ext_class(g_ext);
            set_state(UP_FAILED, d);
            InterlockedExchange(&g_ubusy, 0);
            return 0;
        }
        if (rc == 2) {
            _snprintf(d, sizeof(d), "TCP %d already forwarded to %s", g_uport, who);
            set_state(UP_CONFLICT, d);
            InterlockedExchange(&g_ubusy, 0);
            return 0;
        }
        rc = igd_add(g_uport, UP_LEASE);
        if (rc == -725 && !g_lease_forced) { g_uperm = 1; rc = igd_add(g_uport, 0); }   /* OnlyPermanentLeasesSupported */
        if (rc == -718) {   /* ConflictInMappingEntry */
            _snprintf(d, sizeof(d), "UPnP: TCP %d is taken on the router (error 718)", g_uport);
            set_state(UP_CONFLICT, d);
            InterlockedExchange(&g_ubusy, 0);
            return 0;
        }
        if (rc == 1 && igd_get(g_uport, NULL, 0) == 1) {
            g_uproto = 1;
            g_mapped_t = GetTickCount();
            if (InterlockedExchange(&g_close_req, 0)) {   /* left meanwhile: take it back at once */
                igd_del(g_uport); g_uproto = 0;
                set_state(UP_OFF, "mapping removed (the session ended while it was made)");
                InterlockedExchange(&g_ubusy, 0);
                return 0;
            }
            loopback_check();
            _snprintf(d, sizeof(d), "UPnP %s: TCP %d -> %s:%d, lease %d s, external %s", g_model, g_uport, g_local, g_uport,
                      g_uperm ? 0 : UP_LEASE, g_ext[0] ? g_ext : "?");
            set_state(UP_MAPPED, d);
            InterlockedExchange(&g_ubusy, 0);
            return 0;
        }
        mp_log("UPNP> UPnP AddPortMapping: %d, trying NAT-PMP", rc);
    }
    if (pmp_external() && pmp_map(g_uport, UP_LEASE) > 0) {
        g_uproto = 2;
        g_mapped_t = GetTickCount();
        if (InterlockedExchange(&g_close_req, 0)) {
            pmp_map(g_uport, 0); g_uproto = 0;
            set_state(UP_OFF, "mapping removed (the session ended while it was made)");
            InterlockedExchange(&g_ubusy, 0);
            return 0;
        }
        lstrcpynA(g_model, "NAT-PMP", sizeof(g_model));
        loopback_check();
        _snprintf(d, sizeof(d), "NAT-PMP: TCP %d, lifetime %d s, external %s", g_uport, UP_LEASE, g_ext);
        set_state(UP_MAPPED, d);
        InterlockedExchange(&g_ubusy, 0);
        return 0;
    }
    set_state(g_stype[0] ? UP_FAILED : UP_NOROUTER, g_stype[0] ? "the router refused the mapping" : "no UPnP / NAT-PMP answer on the LAN");
    InterlockedExchange(&g_ubusy, 0);
    return 0;
}

static int run(int job) {
    HANDLE h;
    if (InterlockedCompareExchange(&g_ubusy, 1, 0) != 0) return 0;
    h = CreateThread(NULL, 0, worker, (void *)(INT_PTR)job, 0, NULL);
    if (!h) { InterlockedExchange(&g_ubusy, 0); return 0; }
    CloseHandle(h);
    return 1;
}

/* ------------------------------------------------------------------ API (game thread) */
int upnp_disabled(void) { u_init(); return g_off; }

int upnp_open(int port) {
    u_init();
    if (g_off) return 0;
    if (g_ustate == UP_MAPPED && g_uport == port) return 1;
    if (g_ustate == UP_MAPPED) upnp_close();
    if (g_ubusy) return 0;
    InterlockedExchange(&g_close_req, 0);
    g_uport = port;
    set_state(UP_BUSY, "asking the router");
    return run(JOB_OPEN);
}

void upnp_close(void) {
    u_init();
    if (g_ustate == UP_BUSY && g_ubusy) { InterlockedExchange(&g_close_req, 1); return; }   /* the open worker removes it */
    if (g_ustate != UP_MAPPED || !g_uproto) { if (g_ustate != UP_BUSY) set_state(UP_OFF, NULL); return; }
    set_state(UP_BUSY, "removing the mapping");
    if (!run(JOB_CLOSE)) set_state(UP_MAPPED, NULL);
}

/* process exit: remove the mapping now, at most ~3 s */
void upnp_exit(void) {
    DWORD t0 = GetTickCount();
    if (!g_uinit) return;
    InterlockedExchange(&g_close_req, 1);
    while (g_ubusy && GetTickCount() - t0 < 4000) Sleep(50);   /* a request in flight: let it finish (it may map) */
    if (!g_uproto) return;
    if (g_uproto == 1) igd_del(g_uport); else pmp_map(g_uport, 0);
    g_uproto = 0;
    mp_log("UPNP> mapping TCP %d removed at exit", g_uport);
}

/* 250 ms tick: renew before the lease ends */
void upnp_tick(void) {
    if (!g_uinit || g_ustate != UP_MAPPED || !g_uproto || (g_uproto == 1 && g_uperm)) return;
    if (GetTickCount() - g_mapped_t > UP_RENEW_MS) { g_mapped_t = GetTickCount(); run(JOB_RENEW); }
}

int upnp_state(void) { u_init(); return g_ustate; }
int upnp_port(void) { return g_uport; }
int upnp_ext_class(void) { return g_extclass; }
int upnp_check(void) { return g_check; }
int upnp_take_notice(void) { return InterlockedExchange(&g_notice, 0); }

void upnp_info(char *ext, int ecap, char *model, int mcap, char *detail, int dcap) {
    u_init();
    EnterCriticalSection(&g_ucs);
    if (ext) lstrcpynA(ext, g_ext, ecap);
    if (model) lstrcpynA(model, g_model, mcap);
    if (detail) lstrcpynA(detail, g_detail, dcap);
    LeaveCriticalSection(&g_ucs);
}

/* this PC's LAN address (cached after the first success; no packet is sent) */
int upnp_local_ip(char *out, int cap) {
    static char cached[20];
    u_init();
    if (!cached[0]) {
        EnterCriticalSection(&g_ucs);
        if (!g_local[0]) find_gateway();
        lstrcpynA(cached, g_local, sizeof(cached));
        LeaveCriticalSection(&g_ucs);
    }
    lstrcpynA(out, cached, cap);
    return cached[0] != 0;
}
