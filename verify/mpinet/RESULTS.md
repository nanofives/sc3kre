# mpinet: internet play for sc3mp (2026-12-05)

Stream mpinet of round 2026-12-03 multiplayer. Branch `child/mpinet`, workspace `dev/mpinet`.

## Verdict

- **Router support works on the owner's router, end to end.** TP-Link BE65Pro (MiniUPnPd 2.2.2) answers UPnP IGD and
  NAT-PMP from the LAN and reports a public external address (no CGNAT, no double NAT). With the owner's OK
  (2026-12-05) one test mapping TCP 30300 -> 192.168.68.124:30300, lease 600 s, was added, read back and deleted, once
  through UPnP, once through NAT-PMP, then once through the game's "Abrir puerto" button (picture of the open state).
  After every step the router's table had no 30300 entry and its 3 existing mappings were unchanged. The router does not
  answer the loopback (hairpin) check.
- **Lockstep holds over a bad link.** 14 sixty-day runs (0 to 600 ms round trip, up to 50 ms jitter and 2% loss): every
  pair of 60-day saves byte-identical. A 1024-city resync (8.1 MB) takes 19 s on LAN, 30 s at 10 Mbit/s up, 41 s at
  3 Mbit/s, saves equal afterwards (section 3).
- **A real timing bug was found and fixed: the start offset.** START reaches a guest one network trip late and the
  clock credit keeps that offset for the whole epoch, so the host waited at every boundary once the round trip came
  near the input delay. The host now holds its own start for half the round trip (`[mp] start_lag`, default on).
  At 300 ms / 30 ms jitter, input delay 2: **3430 ms of waits, 32 stalls -> 0 ms, 0 stalls**, 4.67 -> 5.07 days/s.
- **Input delay is now chosen at Start** from the slowest guest's round trip (`[mp] delay_auto`, default on):
  `D = max([mp] delay, ceil((rtt/2 + 100) / 170))`, capped at 12. Result: 2 turns up to about 480 ms, 3 up to about 820 ms.
  With the start lag, 600 ms / 50 ms jitter / 1% loss runs at 4.68 days/s with 2 short stalls in 60 days.
- Guide (ES + EN): `verify/mpinet/PLAYER_GUIDE.md`. Relay design (no code): `re/analysis/MP_RELAY_DESIGN.md`.

## 1. Router (UPnP / NAT-PMP)

Read-only probe from the LAN (`re/tools/sc3mp/upnp_probe.py`, output `verify/mpinet/upnp_probe_readonly.txt/.json`,
external address masked, LAN device names redacted):

| Question | Router answer |
|---|---|
| Gateway | 192.168.68.1 (this PC 192.168.68.124) |
| NAT-PMP (UDP 5351, opcode 0) | result 0, external address public (`x.x.x.x`) |
| SSDP | InternetGatewayDevice:1 and :2, WANIPConnection:1 and :2, server `TP-LINK UPnP/1.1 MiniUPnPd/2.2.2` |
| Device | TP-LINK BE65Pro, WANIPConnection:1 control URL `/dkepn/ctl/IPConn` |
| GetExternalIPAddress | 200 OK, public (same address as NAT-PMP) |
| GetStatusInfo | Connected, ERROR_NONE |
| Existing mappings | 3 (another LAN device, Syncthing over UPnP and over NAT-PMP) |
| GetSpecificPortMappingEntry TCP 30300 | 714 NoSuchEntryInArray (free) |

### Real mapping test (owner OK 2026-12-05, through the orchestrator)

Terms: one mapping TCP 30300 -> 192.168.68.124:30300, lease 600 s, description "SC3 multiplayer test", read back, deleted
within seconds; once via UPnP, once via NAT-PMP, then the in-game button. Nothing else on the router, no firewall
change. Output: `verify/mpinet/upnp_probe_map.txt/.json`, `upnp_probe_after_game.txt/.json` (masked, redacted).

| Step | Router answer |
|---|---|
| UPnP `AddPortMapping` lease 600 | 200 OK |
| UPnP read back (`GetSpecificPortMappingEntry`) | 200 OK: 192.168.68.124:30300, enabled, "SC3 multiplayer test", lease 600 |
| UPnP `DeletePortMapping` | 200 OK; read back 714 NoSuchEntryInArray |
| Mapping list after UPnP | 3 entries, the same 3 as before, no 30300 |
| NAT-PMP map (opcode 2, lifetime 600) | result 0, internal 30300, external 30300, lifetime 600 |
| NAT-PMP read back through UPnP | 200 OK: 192.168.68.124:30300, "NAT-PMP 30300 tcp" (the router names NAT-PMP entries itself), lease 600 |
| NAT-PMP delete (lifetime 0, external 0, RFC 6886) | result 0; UPnP read back 714 |
| Mapping list after NAT-PMP | the same 3 entries, no 30300 |
| In game: host, "Abrir puerto" (`SC3MP_UPNP_LEASE=600`, `SC3MP_UPNP_DESC`) | state 2 (open) in 6.5 s: SSDP 2.6 s, description 0.6 s, add + read back, loopback check 3 s |
| In game: loopback check (connect from this PC to the router's own public address:30300) | no answer: this router does not loop back. The game says nothing about it, as designed (a failed loopback is not proof) |
| In game: "Cerrar puerto" | "mapping TCP 30300 removed: ok" 4.3 s after it was made |
| Mapping list after the game | the same 3 entries, no 30300 (714) |

The NAT-PMP path of the mod (used only when UPnP fails) was not run in the game; its delete now also sends external
port 0. Lease renewal (every 30 min) was not exercised: every mapping lived under 10 s.

### What the mod does (`sc3mp_upnp.c`, new)

- Opt-in: `[net] upnp=1` in `sc3mp.ini`, set by the "Abrir puerto" / "Cerrar puerto" button in the Multiplayer window
  (row under the status line). Off by default. The firewall is never touched.
- On Host (or on the button while hosting), a worker thread: gateway from the routing table, SSDP (the gateway's
  answer first), description, `GetExternalIPAddress`, `AddPortMapping` TCP port -> this PC, lease 7200 s (0 if the
  router answers 725), read back with `GetSpecificPortMappingEntry`. If UPnP fails, NAT-PMP (map, lifetime 7200).
  Then a loopback check (connect to external:port from this PC).
- HTTP only to private addresses (a description URL outside the LAN is refused). No third-party service: the public
  address shown is the router's answer.
- Lease renewed every 30 min. Removed on leave, on "Cerrar puerto", and at game exit (waits up to 4 s for a request in
  flight). If the session ends while the request is still running, the worker removes the mapping as soon as it lands.
- States shown in two lines: off / working / open (`Abierto en el router: <public>:<port>`, plus the loopback result) /
  failed / no router / conflict (718: the port is mapped to another PC), and the address class: public, private
  (double NAT, the guide explains), CGNAT (100.64/10: nobody can reach this host, use a VPN or another host).
- `SC3MP_UPNP=0` disables it, `SC3MP_UPNP=dry` does discovery + external address only (no write), `SC3MP_UPNP_MASK=1`
  shows `a.b.x.x` (pictures for the repo). Tests on a real router: `SC3MP_UPNP_LEASE=<s>` and `SC3MP_UPNP_DESC=<text>`
  replace the lease and description, and turn the permanent-lease fallback off. `upnp_probe.py` never falls back to a
  permanent lease unless `--allow-permanent` is given.

### Connection check and join messages

- A guest whose connect gets no answer in 10 s now reads, instead of the bare socket error:
  "El anfitrión no contesta en el puerto 30300. Si juega fuera de tu red, tiene que abrir ese puerto en su router
  (guía: reenvío de puertos / UPnP) y permitir el juego en el Firewall" (EN: "The host does not answer on port ...").
- A refused connect (a reachable PC, nothing listening) reads "En esa dirección nadie hospeda en el puerto 30300:
  revisa la dirección y el puerto, o espera a que el anfitrión pulse Hospedar" (EN: "Nobody is hosting on port ...").
- The host sees "En tu red: <LAN ip> puerto 30300" and, with the option on, "Para tus amigos: <public> puerto 30300",
  plus "(comprobado)" when the loopback check reached it (some routers do not loop back; the guide says a failed
  loopback is not proof the port is closed).

## 2. Latency

Method: `re/tools/sc3mp/wanproxy.py` between guest and host on this PC (per-direction delay, half-normal jitter,
order kept, loss modelled as a 300 ms retransmission stall, optional rate cap). `mpinet_test.py wan60`: Frankfurt-size
test city, both players issue the SCRIPT60 command list, speed 4 (fastest), 60 game days, then both cities are saved
and compared byte for byte. Counters come from the sc3mp status file (new in `sc3mp_turn.c`).

Columns: round trip / jitter / loss as set on the proxy; input delay in turns (1 turn = 1 game day, about 170 ms at
speed 4); days/s over the 60 days (baseline 4.6-5.1); boundary waits = total and longest wait of the host (A) and the
guest (B) at day boundaries; stalls = waits of 50 ms or more / 250 ms or more; command latency = from the click to the
command running, average.

### Before the start-lag fix (fixed input delay 2, then auto)

| Link | Input delay | Days/s | Waits A / B (total ms) | Stalls >=50 / >=250 | Command latency host / guest |
|---|---|---|---|---|---|
| 0 ms | 2 | 4.61 | 0 / 0 | 0 / 0 | 421 / 509 ms |
| 50 ms, 5 jitter | 2 | 5.07 | 0 / 0 | 0 / 0 | 409 / 587 ms |
| 150 ms, 15 jitter | 2 | 4.69 | 30 / 0 | 0 / 0 | 446 / 762 ms |
| 300 ms, 30 jitter | 2 | 4.63 | 2144 / 0 | 16 / 0 | 433 / 826 ms |
| 300 ms, 30 jitter, 2% loss | 2 | 4.92 | 4199 / 0 | 34 / 1 (max 331) | 481 / 825 ms |
| 600 ms, 50 jitter, 1% loss | 2 | 4.18 | 3719 / 2819 | 41 / 3 (max 1032) | 557 / 1149 ms |
| 600 ms, 50 jitter, 1% loss | 3 (auto) | 4.58 | 2786 / 114 | 23 / 1 | 674 / 1092 ms |
| 300 ms, 30 jitter, 2% loss | 3 (auto) | 4.50 | 3160 / 0 | 28 / 1 | 737 / 1092 ms |
| 50 ms, 5 jitter | 2 (auto) | 4.69 | 0 / 0 | 0 / 0 | 436 / 530 ms |

The waits were all on the host, one per boundary, of about the same length, even with the auto delay 3. The wait log
(`HOST waits ... last report from P<n> boundary k-D, <ms> ago`) showed the guest's report arriving on time for the
guest's clock, which ran one trip behind the host's: START is sent at the host's prestart, reaches the guest half a
round trip later, the guest's reports take another half trip back, and the clock credit keeps that offset all epoch.
So in effect `D x 170 ms` had to cover the full round trip, not half of it.

### After: host holds its start for rtt/2 (`[mp] start_lag=1`, default)

| Link | Input delay | Days/s | Waits A / B (total ms) | Stalls >=50 / >=250 | Command latency host / guest |
|---|---|---|---|---|---|
| 300 ms, 30 jitter, lag OFF (same build) | 2 | 4.67 | 3430 / 0 | 32 / 0 | 452 / 831 ms |
| 300 ms, 30 jitter, lag ON | 2 | **5.07** | **0 / 0** | **0 / 0** | 460 / 618 ms |
| 300 ms, 30 jitter, 2% loss, lag ON | 2 | 4.68 | 509 / 132 | 4 / 0 | 407 / 708 ms |
| 600 ms, 50 jitter, 1% loss, lag ON | 3 (auto) | 4.68 | 165 / 177 | 2 / 0 | 612 / 992 ms |

All 14 runs PASS with byte-identical saves (the 14th is a first 150 ms trial, only in the raw table). Per-run table: "Raw table" below.

### Chosen input delay

- Default stays `[mp] delay=2` as the floor. With `delay_auto=1` the host picks
  `D = max(2, ceil((rtt/2 + 100 ms) / 170 ms))` at Start from the slowest guest's ping high (a decaying max, so a loss
  spike counts): **2 turns up to about 480 ms round trip, 3 turns up to about 820 ms, 4 above.**
- Every resync re-sends START, so the delay and the start lag are recomputed at each resync.
- Cost of a higher delay: one turn = about 170 ms more between the click and the effect for everyone. At 2 turns the
  guest's own commands land 0.6-0.8 s after the click on a 300 ms link.

### Raw table

| run | round trip / jitter / loss | input delay | measured ping | days/s | boundary waits A / B (sum, max ms) | stalls >=50 / >=250 ms (A+B) | own-command latency A / B (avg, max ms) | resync s | saves | result |
|---|---|---|---|---|---|---|---|---|---|---|
| wan60 2026-12-05 17:34 | 150 ms / 0 / 0% | 2 (fixed) | 151 | 5.06 | 0, 0 / 0, 0 | 0 / 0 | 423, 485 / 638, 685 | - | equal | PASS |
| wan60 rtt0_D2 | 0 ms / 0 / 0% | 2 (fixed) | 1 | 4.61 | 0, 0 / 0, 0 | 0 / 0 | 421, 483 / 509, 584 | - | equal | PASS |
| wan60 rtt50_D2 | 50 ms / 5 / 0% | 2 (fixed) | 59 | 5.07 | 0, 0 / 0, 0 | 0 / 0 | 409, 469 / 587, 635 | - | equal | PASS |
| wan60 rtt150j15_D2 | 150 ms / 15 / 0% | 2 (fixed) | 162 | 4.69 | 30, 15 / 0, 0 | 0 / 0 | 446, 516 / 762, 819 | - | equal | PASS |
| wan60 rtt300j30_D2 | 300 ms / 30 / 0% | 2 (fixed) | 338 | 4.63 | 2144, 114 / 0, 0 | 16 / 0 | 433, 517 / 826, 868 | - | equal | PASS |
| wan60 rtt300j30l2_D2 | 300 ms / 30 / 2% | 2 (fixed) | 302 | 4.92 | 4199, 331 / 0, 0 | 34 / 1 | 481, 565 / 825, 919 | - | equal | PASS |
| wan60 rtt600j50l1_D2 | 600 ms / 50 / 1% | 2 (fixed) | 596 | 4.18 | 3719, 1032 / 2819, 381 | 41 / 3 | 557, 1003 / 1149, 1835 | - | equal | PASS |
| wan60 rtt600j50l1_auto | 600 ms / 50 / 1% | 3 (auto) | 603 | 4.58 | 2786, 365 / 114, 114 | 23 / 1 | 674, 748 / 1092, 1271 | - | equal | PASS |
| wan60 rtt300j30l2_auto | 300 ms / 30 / 2% | 3 (auto) | 302 | 4.50 | 3160, 382 / 0, 0 | 28 / 1 | 737, 1046 / 1092, 1231 | - | equal | PASS |
| wan60 rtt50_auto | 50 ms / 5 / 0% | 2 (auto) | 64 | 4.69 | 0, 0 / 0, 0 | 0 / 0 | 436, 457 / 530, 569 | - | equal | PASS |
| wan60 rtt300j30_D2_nolag | 300 ms / 30 / 0% | 2 (fixed) | 372 | 4.67 | 3430, 98 / 0, 0 | 32 / 0 | 452, 498 / 831, 935 | - | equal | PASS |
| wan60 rtt300j30_D2_lag | 300 ms / 30 / 0% | 2 (fixed) | 309 | 5.07 | 0, 0 / 0, 0 | 0 / 0 | 460, 503 / 618, 716 | - | equal | PASS |
| wan60 rtt300j30l2_D2_lag | 300 ms / 30 / 2% | 2 (fixed) | 357 | 4.68 | 509, 248 / 132, 132 | 4 / 0 | 407, 502 / 708, 785 | - | equal | PASS |
| wan60 rtt600j50l1_auto_lag | 600 ms / 50 / 1% | 3 (auto) | 601 | 4.68 | 165, 165 / 177, 98 | 2 / 0 | 612, 653 / 992, 1052 | - | equal | PASS |
| resync 1024v2_lan | 0 ms / 0 / 0% | 2 (auto) | - | - | 0, 0 / 931, 703 | 2 / 1 | 0, 0 / 0, 0 | 19.0 | equal | PASS |
| resync 1024v2_rtt150_up10M | 150 ms / 15 / 0% | 2 (auto) | - | - | 5837, 5286 / 0, 0 | 3 / 2 | 0, 0 / 0, 0 | 30.0 | equal | PASS |
| resync 1024v2_rtt150_up3M | 150 ms / 15 / 0% | 2 (auto) | - | - | 11639, 11570 / 0, 0 | 2 / 1 | 0, 0 / 0, 0 | 41.0 | equal | PASS |

## 3. Resync of a 1024 city over the link

`mpinet_test.py resync` on `Europolis 1024.sc3` (7.5 MB at the first start, 8.1 MB at the resync): both players run to
day 9, the guest's funds are poked at day 8, the host sees the mismatch at boundary 10 and resyncs (save, send, both
load). Resync time = from the host's RESYNC line to both running the new epoch. Then 20 more days, both games stop with
`saveat 20` and the saves are compared. Input delay auto (2 at 150 ms). Uplink cap on the host's side of the proxy.

| Link (round trip, host uplink) | City sent | Resync | Saves at epoch day 20 | Extra resyncs |
|---|---|---|---|---|
| LAN (no proxy delay, no cap) | 8,156,609 bytes | **19.0 s** | equal | 0 |
| 150 ms, 15 jitter, 10 Mbit/s | 8,169,748 bytes | **30.0 s** | equal | 1 (healed) |
| 150 ms, 15 jitter, 3 Mbit/s | 8,112,595 bytes | **41.0 s** | equal | 0 |

- The LAN part (about 19 s) is the host's save + both loads + the 1024 city's prestart; the link adds the transfer time
  (8.1 MB at 3 Mbit/s = about 22 s, at 10 Mbit/s about 6.5 s). So on a typical home uplink a 1024 resync costs 30-45 s.
  The first pass of the same three runs (before a test fix) gave 19.5 / 27.0 / 41.0 s.
- **After a resync over the capped link the host waits 5-12 s at boundary 3 of the new epoch** (`boundary 3 waited
  11570 ms for the guests' reports`). On LAN both players sit in the prestart hold together for about 8 s
  (`city+0x12c 0`); over the link the START reaches the guest after its city is up and that hold is skipped, so the
  guest's first post-load days run slow while the host is already ahead. It costs time once per resync, never a desync.
  Both games run on one PC in these tests, so the two loads compete for the CPU [UNCERTAIN: not measured on two PCs].
- **The 10 Mbit/s run had one unplanned resync**: traffic record `206c6e7c:029ca804` differed at boundary 5 of the
  epoch after the planned resync (`HASH> MISMATCH boundary 5 player 1: 2D6363FD87363E5F vs D40F68C3503D252B`); the
  automatic second resync healed it and the saves 20 days later were byte-identical. LOADDROP was active (host dropped
  796 queued trips before the reload). Same record and same "first epoch after a reload" pattern as mprejoin's open
  item; 1 of 6 runs here. Not chased in this stream [UNCERTAIN: cause not traced].
- Test fix during the stream: the first pass reported FAIL on 2 of 3 runs because `final_checks` compared `hash_last`
  while both games were still running (the host runs ahead by the input delay); the host's own count was
  `hash_ok 21, hash_bad 0` and the guest's log showed the same boundary-20 hash. The test now stops both with `saveat`
  and compares the saves, like `wan60`.

## 4. Window and messages (pictures)

`mpinet_pics.py`, one game, posted control lines only, `--router dry` (discovery + external address, nothing written
to the router), public address masked to `a.b.x.x`. 6/6 steps OK in Spanish and in English. JPEG 800x600 in
`verify/mpinet/owner_shots/`:

| Picture | What it shows |
|---|---|
| `01_<lang>_sin_sesion.jpg` | no session: the new row "Abrir puerto" + "Amigos fuera de tu red" under the status line |
| `02_<lang>_nadie_hospeda.jpg` | join 127.0.0.1 on a closed port: refused after 2.5-3.0 s, "En esa dirección nadie hospeda en el puerto ..." |
| `03_<lang>_no_contesta.jpg` | join an unused LAN address: 10.5 s, "Error: El anfitrión no contesta en el puerto 30300." on the status line, the full hint in the chat |
| `04_<lang>_hospedando_puerto_cerrado.jpg` | hosting with the option off: "Puerto cerrado en el router / En tu red: 192.168.68.124 puerto 30300" |
| `05_<lang>_router_prueba.jpg` | button on in dry mode: the router answered (TP-LINK BE65Pro, WANIPConnection:1, NAT-PMP answers, TCP 30300 not mapped); dry mode makes no mapping, so the row reads "El router no abrió el puerto / Abre a mano TCP 30300 hacia 192.168.68.124 (guía)" |

| `05_es_puerto_abierto.jpg` | real mapping (owner OK), button on: "Cerrar puerto", "Puerto 30300 abierto en el router / Para tus amigos: x.x.x.x puerto 30300" (masked), the same text as a chat notice. Spanish only: one in-game mapping was approved |

One UI fix came from these pictures: the status line cut the timeout message mid-word ("...Si
juega"); it now ends at the first sentence (`sc3mp_ui.c`, errors longer than 60 characters), the chat keeps the whole
text.

## 5. Guide and relay design

- `verify/mpinet/PLAYER_GUIDE.md`: Spanish then English. LAN play, the button and its states, opening the port by hand,
  the Windows firewall prompt (the game never changes firewall settings), what to send a friend, CGNAT and VPN
  options, troubleshooting table, safety. Example public address uses the documentation range 203.0.113.0/24.
- `re/analysis/MP_RELAY_DESIGN.md`: design only. Options from cheapest (a reachable player hosts, overlay VPN, IPv6,
  own relay, tunnel services), the relay shape (OPEN / JOIN / NEW / DATA, one data connection per guest), measured
  traffic (about 2.6 KB/s per guest in play, city files 0.7 MB Frankfurt-size and 7.0 MB Europolis 1024), hosting
  choices, privacy and abuse limits, work list and the owner's decisions. No relay code, nothing hosted.

## 6. Tools and how to reproduce

All from the Simcity folder, game runs inside `test-slot`:

```
py -3.12 re/tools/sc3mp/upnp_probe.py [--json]                      # read-only router probe (LAN)
py -3.12 re/tools/sc3mp/wanproxy.py --listen 30321 --target 127.0.0.1:30320 --delay 75 --jitter 15 --loss 1
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpinet_test.py --tree dev/<n>/tree --inst dev/<n>/inst \
   --out verify/mpinet/runs --delay 150 --jitter 30 --loss 2 --delay-turns 2 --label rtt300j30l2_D2 wan60'
py -3.12 re/tools/sc3mp/mpinet_table.py verify/mpinet/runs/latency.jsonl
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpinet_pics.py --tree ... --inst ... \
   --out verify/mpinet/owner_shots --lang es --dead-ip <unused LAN address> --router dry'
```

`--delay` on the proxy and the test is ONE-WAY (round trip = 2x). `--delay-turns auto` sets `SC3MP_DELAY_AUTO=1`,
a number sets `SC3MP_DELAY`. `--env SC3MP_START_LAG=0` reproduces the old start.

New config keys (`sc3mp.ini`): `[net] upnp` (0), `[mp] delay_auto` (1), `[mp] delay_turn_ms` (170),
`[mp] delay_margin_ms` (100), `[mp] start_lag` (1). New env: `SC3MP_UPNP=0|dry`, `SC3MP_UPNP_MASK=1`,
`SC3MP_DELAY=<n>`, `SC3MP_DELAY_AUTO=0|1`, `SC3MP_START_LAG=0|1`. New status-file keys: `delay`, `wait_ms_sum`,
`wait_ms_max`, `stalls_50`, `stalls_250`, `ms_per_turn`, `cmd_lat_n/avg/max`, `router_*`. New ctl line: `router 0|1`.

## 7. Limits

- Real mappings tested on one router only (TP-Link BE65Pro). Lease renewal not exercised, the mod's NAT-PMP fallback
  not run in the game, and the loopback check only seen failing (this router does not loop back), so no friend outside
  has actually connected through an opened port.
- The WAN tests run both games on one PC through a proxy: CPU timing is shared and real routers add bufferbloat the
  proxy only models as a rate cap. No test over a real internet path.
- Only 2 players were tested over the link (the round's cap of 2 games at once).
- IPv4 only (sc3mp is AF_INET); the relay design covers IPv6 as an option.

## 8. Files (paths in `dev/mpinet/wt`)

New, need `git add -f` (the deny-by-default `.gitignore` hides them, like the other sc3mp sources):
- `re/harness/src/sc3mp_upnp.c`
- `re/tools/sc3mp/upnp_probe.py`, `wanproxy.py`, `mpinet_test.py`, `mpinet_table.py`, `mpinet_pics.py`

Changed:
- `re/harness/src/sc3mp.h`, `sc3mp_int.h`, `sc3mp_session.c`, `sc3mp_turn.c`, `sc3mp_ui.c`
- `re/harness/lang/en.txt`, `es.txt`, `de.txt`, `fr.txt`, `it.txt`, `nl.txt`, `sv.txt` (24 new keys, `sc3lang.py check`:
  0 missing, 0 format mismatches)

New doc: `re/analysis/MP_RELAY_DESIGN.md`.

Written in MAIN (not the wt): `verify/mpinet/RESULTS.md`, `verify/mpinet/PLAYER_GUIDE.md` (needs `git add -f`),
`verify/mpinet/upnp_probe_readonly.txt/.json`, `upnp_probe_map.txt/.json`, `upnp_probe_after_game.txt/.json` (redacted, optional), `verify/mpinet/runs/` (logs, home paths
scrubbed, optional), `verify/mpinet/owner_shots/` (JPEG), `re/sessions/STATUS_mpinet.md`.
