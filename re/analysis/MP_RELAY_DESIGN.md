# sc3mp relay server: design only (stream mpinet, 2026-12-05)

Status: **design for the owner to decide. No relay code exists and nothing is hosted.** Facts measured in this stream
are cited to `verify/mpinet/RESULTS.md`. Everything else is a proposal.

## 1. The problem a relay solves

A session today is a star over TCP: guests connect to the host's IP and port 30300 (`MP_DESIGN.md`). That works when the
host can receive an inbound connection:

| host's connection | works today? | how |
|---|---|---|
| public IPv4 on the router (most home lines; this LAN: TP-Link BE65Pro, public address) | yes | port forward by hand, or "Abrir puerto" (UPnP / NAT-PMP, sc3mp_upnp.c) |
| two routers in a row (ISP modem in router mode + own router) | yes, with work | forward on both, or put the ISP modem in bridge mode. The window says "Doble router (doble NAT)" when the router's external address is private |
| carrier-grade NAT (the router's external address is 100.64.0.0/10, common on mobile, fibre in some regions, Starlink) | **no** | no inbound connection can reach the host. The window says "Tu proveedor usa CGNAT" |
| the host's network forbids it (university, office, hotel) | no | |

If at least one player in the group has a reachable connection, **that player hosts** and nobody needs a relay. A relay is
only for a group where nobody can receive connections.

## 2. Options, cheapest first

| # | option | code | cost | privacy | notes |
|---|---|---|---|---|---|
| 0 | **Let a reachable player host** | none | 0 | as today | covers every group with one open line. The guide says it first |
| 1 | **Players use an overlay VPN** (Tailscale, ZeroTier, Radmin VPN, Hamachi-style) | none | 0 for small groups | the VPN company sees who connects to whom, not the game data (Tailscale / ZeroTier are end-to-end encrypted) | each player installs a program and joins the same network; the host's address is then a VPN address (100.x for Tailscale) and the game connects to it as on a LAN. Works through CGNAT. Already possible with today's build: only the guide changes |
| 2 | **IPv6** | small (net layer) | 0 | as today | many CGNAT lines (mobile, some fibre) also have public IPv6, where there is no NAT at all. sc3mp listens and connects on IPv4 only (`sc3mp_net.c`: `AF_INET` in the listener and in `getaddrinfo` hints). A dual-stack listener (`[::]`, `IPV6_V6ONLY` 0) and AF_UNSPEC connects would let such hosts play directly. The router still needs an inbound IPv6 rule (UPnP IGD:2 `WANIPv6FirewallControl` pinhole, MiniUPnPd supports it). Not built: design only |
| 3 | **A relay we run** (below) | relay program + a "relay" mode in sc3mp_net.c | a small VPS, or the owner's home line | the relay sees every byte unless the protocol is encrypted | the only option that needs nothing from the players |
| 4 | Public tunnel services (playit.gg, ngrok-style) | none or small | free tiers exist | the service sees the traffic | the host runs the service's agent and shares the address it gives. Third-party dependency; mention only if the owner wants it in the guide |

Recommendation: ship 0 + 1 in the player guide now (done, `verify/mpinet/PLAYER_GUIDE.md`), consider 2 as the next code
step (cheap, no server), and build 3 only if players report groups that 0-2 do not cover.

## 3. The relay (option 3)

### Shape

A small program on a host with a public address. Both the sc3mp host and its guests connect **out** to it, so it works
whatever NAT anyone has. The relay splices bytes, it does not run the game and does not parse sc3mp beyond the frame
header.

```
  guest A ──TCP──┐                     ┌──TCP── host (control: "room ABCD-1234 open")
  guest B ──TCP──┤──  relay :30300  ───┤──TCP── host (data, one per guest, dialled when the relay asks)
                 └─────────────────────┘
```

1. The host clicks "Hospedar por relay". sc3mp opens a **control connection** to the relay and sends `OPEN room-secret`.
   The relay answers with a short room code (`ABCD-1234`). The window shows it instead of an IP.
2. A guest types the room code. sc3mp connects to the relay and sends `JOIN ABCD-1234`.
3. The relay tells the host over the control connection: `NEW <n>`. The host dials a **data connection** and sends
   `DATA ABCD-1234 <n>`. The relay pairs it with guest `n` and from then on copies bytes both ways.
4. From the first sc3mp frame on, both ends see a plain TCP stream: HELLO, CITY_*, TURN, HASH ... unchanged. The
   session layer does not know about the relay. Only `sc3mp_net.c` gains a mode where "accept" means "the relay said
   NEW and the data connection is up" (about 150-250 lines), plus the window field for the room code.

Why per-guest data connections and not one multiplexed host connection: sc3mp already keeps one TCP connection per
guest (timeouts, PING, file streaming per connection, `NET_MAX_CONN`), so the relay mode stays a different way of
obtaining the same sockets.

### What it costs to run

Traffic measured over the WAN proxy (`verify/mpinet/RESULTS.md`, Frankfurt, 2 mayors, 60 days at speed 4, about 26 s):
guest to host 68 KB, host to guest 714 KB, of which about 690 KB is the city file sent at START. So:

| item | per guest |
|---|---|
| steady play (turns, hashes, pings, chat) | about 2.6 KB/s up + down (68 KB / 26 s includes the 4.7 KB HELLO) |
| city transfer at START, at each resync and at each join | the save file: 0.7 MB (Frankfurt), 7.0 MB (Europolis 1024) |

Through a relay every byte crosses it twice (in and out). A 4-player evening of 3 hours with 10 resyncs of a 1024
city: 3 guests x (2.6 KB/s x 10,800 s + 11 x 7 MB) x 2 = about 0.6 GB. Any small VPS covers that. CPU is negligible (a
splice), memory is a few buffers per connection.

Where to run it:

| place | cost | what changes for the owner |
|---|---|---|
| mariano-server (home, behind the same router) | 0 | needs one port forward on the home router to mariano-server (the home address is public, measured). Exposes the home address to every player who joins (they see it as the relay's address) and uses the home upload for every byte twice. Fine for friends, not for public use |
| smallest VPS at a hosting company | a few USD per month | public address of its own, no home exposure. One more machine to patch and watch |
| a free cloud tier | 0 | same as a VPS, with that tier's limits and account terms |

### Privacy and abuse

- **The relay sees the game stream**: player names, chat, the city file, every action. sc3mp has no encryption today.
  Options: (a) accept it for a relay the owner runs for friends, and log nothing; (b) add TLS between each client and
  the relay (the relay still sees plaintext), or (c) end-to-end encryption between host and guest (a key derived from
  the room secret, the relay sees only ciphertext). (c) is the right one for a public relay; (a) is enough for friends.
- **No logs** beyond counters (rooms open, bytes) unless the owner wants them. No IP addresses kept after a room closes.
- **Open-proxy risk**: a relay that copies any TCP stream can be misused as a tunnel. Limits: the first data frame must
  be a valid sc3mp HELLO header (`u32 length | u16 type 1 | u16 flags`, protocol version in the payload); rooms expire
  after 12 h; at most 8 connections per room (`MP_MAX_PLAYERS`); a byte budget per room (for example 2 GB); a cap on
  rooms per source address.
- **Room codes**: 8 characters from an unambiguous alphabet (about 40 bits), random, single room per control connection,
  closed when the host's control connection drops. A host can lock the room after START (sc3mp already refuses late
  HELLOs when `[mp] rejoin=0`).

### Latency

A relay adds the detour host -> relay -> guest. With the relay in the same region as the players that is typically
10-40 ms of extra round trip. The WAN runs in this stream show what that costs: up to a 300 ms round trip the session
runs at full speed with the default input delay 2 and the host's start lag (`RESULTS.md`), so a relay in the right
region does not change how a session feels.

### Work list if the owner says yes

1. `re/tools/sc3mp/relay.py` (asyncio, about 300 lines): OPEN / JOIN / NEW / DATA, splice, limits above, counters.
2. `sc3mp_net.c`: relay mode for the host (control connection, dial data connections on NEW) and for guests (JOIN line
   before the first frame). `mp_host_relay(relay, name)` / `mp_join_relay(relay, code, name)` in `sc3mp.h`.
3. Window: "Hospedar por relay" and a room-code field.
4. Tests: `wanproxy.py` in front of the relay (both sides), `mptest` two / three over the relay, `mpinet_test wan60`.
5. Hosting: the owner picks mariano-server (port forward) or a VPS; a service unit with restart, no logs.
6. Optional: end-to-end encryption (privacy option c) before any public announcement.

## 4. Decisions for the owner

| question | options |
|---|---|
| Is a relay needed now? | no (guide options 0 + 1 cover the groups seen so far) / yes |
| If yes, where? | mariano-server with a port forward / a small VPS / a free cloud tier |
| Who may use it? | friends only (room codes shared by hand) / public |
| Encryption | none (friends) / end-to-end before going public |
| IPv6 direct play (option 2) | build it next / later |
