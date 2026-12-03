# mpnet results: sc3mp.dll net + session (round 2026-12-03 multiplayer)

Build: `sc3mp.dll` from `re/harness/src/sc3mp*.c` (branch child/mpnet), loaded by `sc3mods.dll` like the other mods.
Tests: `re/tools/sc3mp/mptest.py` (real games from one test tree, one mods-folder copy per game, 16 s between game
starts, driven through `sc3mp_ctl_<pid>.txt`, read through `sc3mp_status_<pid>.txt`) and `re/tools/sc3mp/fakepeer.py`
(a protocol v1 peer in Python). LIVING-PC, 127.0.0.1, port 30300. At most 2 games at a time, 3 in `three`.
Logs: `<test>.log` (last run of each test), `run1.txt` .. `run6.txt` (transcripts; local paths scrubbed to
`<tree>` / `<dev>` / `<main>` / `<home>`).

## Final run (run6.txt, the build handed over): 9 of 9 PASS

| test | what it proves | result |
|---|---|---|
| fake | 1 game hosts; fake peer joins, chats, gets the city (SHA-256 checked), READY, START, BYE; host removes it | PASS |
| two | host + real guest: lobby, ping measured, chat both ways + the sender's own line back in host order, transfer, both RUNNING on byte-identical files from the same start day, both clocks advance, pause depth 0 on both | PASS |
| three | host + 2 real guests: all list 3 players, C's chat reaches B through the host, all RUNNING, identical files | PASS |
| mismatch | guest with one changed mod DLL refused naming it; guest with an extra SC3* switch refused naming it; protocol 0 refused naming the version; guest without sc3bigcity refused naming it; host stays alone in the lobby | PASS |
| midxfer | fake guest dies after 64 KB of the city, real guest killed during its load: host drops both with reason and phase, starts with the survivor, which gets the verified city and START | PASS |
| hostleave | host leaves while running: guest gets "The host ended the session", host IDLE, guest's city keeps running alone | PASS |
| hostkill | host process killed in the lobby: guest gets "Lost the connection to the host (... error 10054)" within 0.7 s, guest game keeps running | PASS |
| timeout | a guest that stops answering PING is dropped after the timeout (5.0 s with SC3MP_TIMEOUT_MS=5000; default 20 s) | PASS |
| menujoin | a game at the main menu (no city) calling mp_join gets MP_E_NOCITY and the line "Primero carga o empieza una ciudad, después únete" (English in error_en); the host sees no connection | PASS |

Refusal as the guest sees it in a Spanish game (mismatch.log): "El anfitrión rechazó la conexión: SC3OVERSCROLL.DLL no
es igual al del anfitrión (anfitrión 2026.12.3.0, SHA-256 98745F26, el tuyo 2026.12.3.0, SHA-256 74B11C8E)".

## What the earlier runs found (fixed in the final build)
| run | finding | fix |
|---|---|---|
| run2 / run3 | an idle game wrote its status file once, before its city loaded (test-harness signal, not game behaviour) | status rewritten when the city pointer changes |
| run2 | next game started 3 s after the previous one was killed: never got a window in 150 s (the game's startup interlock needs ~15 s, memory project-game-launch-is-serial) | harness waits 16 s between tests, retries the folder clone |
| run3 `menu` | guest at the main menu: the game's Load command (CLSID 0x610438A4) did not return within 200 s, the process kept responding (menu_load_hang.log). Cause NOT investigated | v1 rule: mp_join refuses without a loaded city (MP_E_NOCITY); test `menujoin` |
| run4 | host built its manifest for every HELLO on the game thread; one build took 15,109 ms (31-125 ms in every other build) | host manifest built once at mp_host |
| run4 `hostkill` | after the localisation patch a welcomed guest whose host died read "Could not join" (state read after the reset) | read before the reset |
| run5 `three` | net thread: `now` read before accept(), the new connection's last-receive time after it; when the tick advanced in between, `now - last_rx` wrapped as unsigned and the fresh connection was closed "no answer for 20 s" in the same millisecond | signed differences in every timer check |

## Measured (final run)
- HELLO manifest: 46 files (SC3U.EXE, 30 game DLLs, MSVCP60 / MSVCIRT, sc3mods + 12 mod DLLs incl. sc3mp), 4,727 bytes,
  31-125 ms per build. One 15.1 s outlier in run4 (freshly copied files, see above).
- Host save through the game's own Save command: 2.1-4.6 s (Farmsville 249 KB), 2.5 s (Europolis 762 KB).
- Transfer over loopback: 0-16 ms. Guest load: 3.5-7.7 s. Host reload of its own save: 3.4-7.5 s.
- `mp_start` to everyone RUNNING: 5.9-12.7 s.
- Loaded cities come up paused (user pause depth 1 on every peer); START posts the resume message on each.

## Not covered / known limits
- No turn engine yet (MP_DESIGN parts det / cmd / turn / hash): after START each game runs on its own, the days drift
  (two.log: A 2416617 -> 2416661, B 2416617 -> 2416660 within 8 s).
- Joining after START is refused ("the session has already started"). Joining from the main menu is refused (above).
- LAN / internet not tested (no second PC in this stream, no firewall change made). See STATUS_mpnet.md.
