# mplan results: first real LAN session, LIVING-PC (host) <-> MARIANO-PA (guest), 2026-12-03

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mplan. Protocol and phase-1 rehearsal: PROTOCOL.md (this
folder). Driver: re/tools/mplan/mplan.py, one game per PC, the two sides meet only through the session. Host LIVING-PC
(Ryzen 7 5800X, Wi-Fi 192.168.68.124), guest MARIANO-PA (Core Ultra 9 285K, 192.168.68.105), TCP 30300, city
Frankfurt, speed 4, 1-day turns, input delay 2. Guest tree built from the player install + the bundle, 3,700 of 3,700
files hash-equal to the host tree. The guest side was run by the PA child; its out folders were pulled here
(`lan_*/guest/`). Saves were compared with re/tools/mpe1/cmpsec.py and then deleted (not for git). Local paths in the
logs are scrubbed to `<tree>` / `<dev>` / `<main>` / `<home>`.

## Verdict

**Every test passed across the LAN, and every day-60 / day-40 / day-30 save pair is byte-identical, except the 2-byte
camera record after a pause (view state, the same as mpturn's one-PC run).**

| run | mode / join | result | host = guest save | hashes (host compare) | commands applied (both) | start -> running | days 0..N |
|---|---|---|---|---|---|---|---|
| `lan_stock_ctl` | stock + sc3mp, control file | PASS | IDENTICAL, 690,354 bytes `be35cdc7f759...` | 61 of 61 | 14 | host 5.5 s / guest 6.0 s, everyone ready 5.1 s | 60 in 12.7 s host / 11.6 s guest (4.7 / 5.2 days/s) |
| `lan_stock_window` | stock + sc3mp, Multiplayer window (posted Join click) | PASS | IDENTICAL, 690,686 `17cbc7696913...` | 61 of 61 | 14 | 28.1 s / 16.5 s (window open during the load, below) | 60 in 24.1 s / 38.2 s (2.5 / 1.6 days/s) |
| `lan_allmods_window` | all 12 mods, LOCKSTEP=1, window join | PASS | IDENTICAL, 710,212 `e9f1d83ea49f...` | 61 of 61 | 7 (known driver limit with mods on, mpturn) | 5.0 s / 2.5 s | 60 in 12.3 s / 11.6 s (4.9 / 5.2 days/s) |
| `lan_pause` | stock, pause command from the guest at day 8 | PASS | equal except RECORD 620edfce (camera, 2 bytes) | 31 of 31 | 5 | 4.5 s / 3.5 s | both paused at boundary 19, 4 commands applied while paused, day 19 -> 19, resumed, saved at 30 |
| `lan_resync` (try 2) | stock, guest pokes its own funds at day 12 | PASS | IDENTICAL at epoch 2 boundary 40, 690,450 `09b28343e83f...` | mismatch at 16, RESYNC at 17, epoch 2: 41 of 41 | 5 | epoch 2 running 5.5 s / 6.0 s after the RESYNC | |
| `lan_drop` | stock, guest game killed at day 21, fresh guest game rejoins | PASS | (host only) | 24 equal before the drop, 0 bad | 9 | 4.5 s / 3.5 s | host saw the drop 1.0 s after the kill (`NET> conn 256 (...) closed: connection lost (... 10054)`), played alone to 40; rejoin refused on both sides: "the session has already started (joining a running game is not supported yet)" / "El anfitrión rechazó la conexión: la partida ya empezó (...)" |

`lan_resync_try1` is kept as the record of a harness bug (below): its two saves were taken at different boundaries
(host 42, guest 40) and are not comparable; the RESYNC itself worked (mismatch at 20, RESYNC at 22, epoch 2, 41 of 41).

Transfer and load at START, LAN (host log `START>`, guest log `XFER>` / `LOAD>`): host save 1.5-2.2 s, host reload of
its own save 2.3-3.4 s, city transfer 15-250 ms for 0.69-0.71 MB, guest load 1.3-2.7 s with the window closed,
everyone ready 4.5-5.1 s after Start. Hash 19-25 ms per boundary on the host (LIVING), 15-16 ms on the guest (PA).
Longest held boundary (`hold_ms_max`) in the plain runs: 96-162 ms host, 84-830 ms guest.

**Compared with the one-PC run (mpturn: 60 days in 12-14 s at speed 4, 5 days/s), the LAN costs nothing measurable:
4.7-5.2 days/s in the two runs with the window closed.**

Network round trip: sc3mp's ping column showed 0, 16 and 31 ms. Those are 0, 1 and 2 ticks of `GetTickCount`
(15.6 ms), which net_rtt uses (sc3mp_net.c:189). Measured from LIVING-PC with timed TCP handshakes to MARIANO-PA
(Python `perf_counter`, 20 per port): median 3.5 ms (port 445), 5.0 ms (port 135), min 2.6 ms, max 27.6 ms (Wi-Fi
jitter on the host). ICMP was not usable: LIVING-PC's firewall drops echo requests (guest step 2 "no ICMP reply").

## Bugs found, and what was done

| # | where | what | evidence | status |
|---|---|---|---|---|
| 1 | Windows Firewall, LIVING-PC | the prompt for `dev\mplan\tree\Apps\SC3U.exe` ended as two inbound **Block** rules (TCP + UDP, Private), as for every earlier dev tree that hosted; the guest got "cannot connect ... (no answer in 10 s)" 17 times and the host never saw a connection | `Get-NetFirewallApplicationFilter` (read only), guest log attempts 1-17 | the owner switched both rules to Allow at 19:19; attempt 18 joined, no restart needed. Not changed by any session |
| 2 | sc3mp_turn.c (resync) | a guest HASH for the old epoch that arrives during the resync transfer fails its compare and sets `g_resync_req`; the new epoch's start cleared the hash rings but not the request, so a **second RESYNC fired at the new epoch's boundary 1**; that second host reload, about 600 ms after the previous load, FAILED ("The host could not load the session city"), session ERROR | loopback rehearsal 19:36 (host log: MISMATCH boundary 20 -> RESYNC 22 -> MISMATCH boundary 21 logged during the transfer -> START epoch 2 -> RESYNC at boundary 1 -> reload FAILED) | **fixed** in dev\mplan\wt (+5 lines): `g_resync_req = 0` at turn start next to `hashes_clear()`, and HASH frames dropped while `g_ts == TS_OFF` (logged "HASH> ... while no turn runs (resync transfer): dropped"). sc3mp.dll rebuilt (SHA-256 `2ba142f6e3ec444f...`), used by both PCs for resync and drop. The race did not recur in the 3 later resync runs (1 loopback, 2 LAN), so the new lines never fired: the fix is proven by reading, not by a run. Forwarded to mpdet by the orchestrator |
| 3 | game / sc3mp (second reload) | why the host's reload of its own save failed 600 ms after the previous load | the same run | **not investigated**, not reached again after fix 2; for mpdet |
| 4 | stock mode + open Multiplayer window | a city load under the open window takes 81-86 s (LIVING, rehearsal) / 26 s (PA, `lan_stock_window`) instead of 1.3-4 s, and the whole run is slower while it stays open (2.5 / 1.6 days/s): no sc3perf, so sc3mp cannot switch sysmem on; the game thread waits in the NVIDIA driver | rehearsal stack read; guest `LOAD> ok in 26094 ms` | worked around in the driver: `--close-window lobby` closes the window before the transfer. Real fix for players = sysmem without sc3perf, or stock sessions require sc3perf (owner decision) |
| 5 | mplan.py (harness) | the posted Close click did not register once on PA | `lan_stock_window` guest log | Close retried 3 times; registered on the first click in `lan_allmods_window` |
| 6 | mplan.py (harness) | resync: `saveat 40` sent after the RESYNC landed 8.6 s into epoch 2 (the game thread does not read the ctl file while it reloads): host saved at 42, guest at 40 | `lan_resync_try1` | saveat now sent before the poke (sc3mp keeps it across the epoch change); try 2 identical |
| 7 | sc3mp_net.c | ping resolution: RTT timed with GetTickCount, so a LAN ping shows 0 / 16 / 31 ms | session player rows vs TCP handshake 3.5 ms | open: use QueryPerformanceCounter around PING / PONG |

## Open items

- Rejoin after a drop is refused by design (sc3mp v1). Before players can recover from a drop, sc3mp needs either a
  late join (the host sends its current save) or the drop to pause everyone.
- Resync race fix (#2) unproven by a run; second-reload failure (#3) unexplained.
- Window join: the click point is computed for an unscaled window (scale 1.000 at 800x600 on both PCs). DLGSCALE on a
  larger display would move it (the driver falls back to the control file and says so).
- With all mods on, only 7 of the 14 script commands apply (mpturn's known limit: the posted menu command does not
  install the tool). The mod actions as commands are the next item on the owner's list.
- Not tested: more than one guest across PCs, internet (port forwarding), a guest on Wi-Fi, 1024 cities.

## Reproduce

Host (LIVING-PC, MAIN): `PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mplan/wt/re/tools/mplan/mplan.py --role host --tree dev/mplan/tree --inst dev/mplan/inst --out verify/mplan/<run> --mode stock|allmods two60|pause|resync|drop'`
Guest (MARIANO-PA): `run_guest.ps1 -HostIp 192.168.68.124 -Mode stock|allmods -Join ctl|window` for two60, or
`py -3.12 <bundle>\tools\mplan\mplan.py --role guest --peer 192.168.68.124 --tree <PA>\stage\mplan_pa\tree --inst <PA>\stage\mplan_pa\inst --out <PA>\stage\mplan_pa\out\<run> --mode stock pause|resync|drop`.
Loopback rehearsal on one PC: add `--bind-loopback --port 30321` on the host (Frida rewrites the listen bind to
127.0.0.1, so no firewall prompt), guest `--peer 127.0.0.1 --port 30321`.
