# mplan2 results: final LAN rerun of the complete sc3mp, LIVING-PC (host) <-> MARIANO-PA (guest), 2026-12-04

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, Phase 6, stream mplan2. Protocol, build and rehearsal:
PROTOCOL.md (this folder). Code: main 69392747, every mod built in `dev\mplan`; bundle `stage\mplan_bundle.zip`
SHA-256 `85d92090...6c33c6ca6`. Driver: re/tools/mplan/mplan.py (one game per PC, the two sides meet only through the
session), compare: re/tools/mplan/mplan_cmp.py. Host LIVING-PC (Ryzen 7 5800X, Wi-Fi 192.168.68.124), guest MARIANO-PA
(Core Ultra 9 285K, 192.168.68.105), TCP 30300, Frankfurt unless noted, speed 4, 1-day turns. The guest side was run by
the PA child; its out folders were pulled here (`lan_*/guest/`). Saves were compared with cmpsec and then deleted (not
for git). Local paths in the logs are scrubbed. No firewall prompt, no Block rule: the two Allow rules for
`dev\mplan\tree\Apps\SC3U.exe` from mplan were still in place.

## Verdict

**All 10 tests PASS on both PCs. Every save pair is byte-identical, except a 1-2 byte difference in the camera record
620edfce (view state) in three runs. No hash mismatch in any run except the one the resync test forces.**

| # | test | mode | result | host = guest | hashes (host compare) | detail |
|---|---|---|---|---|---|---|
| 1 | two60 | stock (winonly + perf + mp) | PASS | byte-identical 690,918 | 61 / 61 | 14 commands from both mayors; 60 days in 10.8 s on both (4.7 days/s) |
| 2 | pause | stock | PASS | equal except the camera record 620edfce | 31 / 31 | pause from the guest at day 8, both paused at boundary 13, 4 commands applied while paused, day 13 -> 13, resumed, saved at 30 |
| 3 | resync | stock | PASS | byte-identical 690,483 (epoch 2, boundary 40) | 41 / 41 in epoch 2 | the guest's poke at day 12: mismatch at boundary 18 in record e11bcc69:a11bcc54:0 (the funds), RESYNC at 19, epoch 2 running 3.0 s later |
| 4 | rejoin | stock | PASS | byte-identical 689,866 (session day 60 = epoch-2 boundary 20) | 21 / 21 in epoch 2 | guest game killed at day 23; host saw `connection lost (... 10054)` at once and played on alone (26 -> 32), then paused; a fresh game (Farmsville loaded) rejoined as id 1 ("returning, same id", late), join resync at boundary 40, the pause kept on both (boundary 2), the guest resumed; chat both ways |
| 5 | third | stock | PASS | host (Ana, LIVING) = Caro (D, PA) byte-identical 689,200; Beto (B, PA) differs from both in 1 byte of the camera record, 0 of 60 sections | 62 guest boundaries equal in the last epoch | a second game on PA joined as "Caro" at day 8: every list shows 3 players, all start epoch 2 on the same day; one resync = the join, no residual resync this time (mprejoin saw 1-3 after joins into longer sessions) |
| 6 | two60 + window join | all 12 mods, LOCKSTEP | PASS | byte-identical 711,164 | 61 / 61 | posted Join click on the real window registered at once; **all 14 script commands applied** (mplan's 7-of-14 limit with mods on is gone); 60 days in 10.6 s host / 8.2 s guest |
| 7 | undo | all mods | PASS | equal except the camera record | 41 / 41 | mpundo's 12 paused steps, each by one mayor on its own PC: APPLY lines 15 / 15 equal, the 7 test cells read the same on both PCs after each of the 13 probes, undo refused for A (B's road on it) with the line on A only, redo refused for B with the line on B only, A's undo while running refused ("pause first") |
| 8 | modcmd | all mods | PASS | byte-identical 711,045 | 31 / 31 | TAB rotation 1 by A at (131,7), rotation 2 by B at (131,11), B's Mover of A's station to (134,11): APPLY 4 / 4 equal, cells equal |
| 9 | budget | all mods | PASS | byte-identical 710,215 | 41 / 41 | A held Budget 16 s: B saw the hold 1.5 s later, stopped at day 12, got "Ana: Budget (everyone waits)" and "Ana closed Budget: the session goes on"; then B held, A stopped at day 25, same lines |
| 10 | gameover | all mods, Europolis 1024 old | PASS | (the session ends, no save) | 367 / 367 before the firing | fired on both at city day 2488437 (session +367) after 251 s host / 254 s guest, each shows the other's "You're fired!" line; the guest picked Cargar and left 0.5 s later ("Beto was fired and left the session" on the host), then the host picked Cargar and ended the session |

The game-over test uses the pre-repair Europolis 1024 (stage/backup_cities, copied into the host tree as
`Cities\Europolis 1024 old.sc3`): the repaired copy cannot be driven to a firing (PROTOCOL.md section 3: a file treasury
under -100,000 fires at load, the run-time `fundsat` write never reached the advisor in 13 game years).

## Timings

| measure | value |
|---|---|
| network round trip (sc3mp PING / PONG, QueryPerformanceCounter since mprejoin) | 4.4-15.7 ms in the lobby rows of 9 runs, one 49.8 ms (undo run); shown as 5-16 ms in the ping column (mplan: 0 / 16 / 31 ms ticks) |
| Start to RUNNING | host 2.0-6.0 s, guest 0.0-9.5 s (Europolis 1024: 6.0 / 9.5 s) |
| days per second, two60 | 4.7 (stock), 4.75 host / 5.9 guest (all mods): the one-PC rate (mpturn 5 days/s), as in mplan |
| hash per boundary, Frankfurt | 2.3 ms host / 1.6 ms guest (mplan before the fast hash: 19-25 / 15-16 ms) |
| hash per boundary, Europolis 1024 (fast hash) | **44.0 ms host (5800X) / 35.2 ms guest (285K)**, 367 boundaries (mphash1024 one-PC: 44 ms wall) |
| longest held boundary, plain runs | 49-125 ms (two60, resync, third, modcmd); the long holds in pause / rejoin / undo / budget / gameover are the pauses and dialogs themselves |
| join to running again, rejoin | epoch 2 started 2.0 s after the fresh game's join (guest report) |

## Open items

| # | what | evidence | status |
|---|---|---|---|
| 1 | The first posted Close click on the Multiplayer window did not register on MARIANO-PA; the second did | test 6 guest log (PA child report); mplan saw the same on PA on 2026-12-03 | open, PA only, harness retries 3 times. Not seen on LIVING-PC. Needs an owner check with a real click |
| 2 | The 1024 debt game over cannot be produced with the repaired Europolis 1024 | rehearsal `dry/allmods_gameover_fundsat_nofire`, mpstall | test uses the old copy; the `fundsat` test line writes budget +0x38 only (not the second funds field the settlement uses) |
| 3 | Not tested: internet (port forwarding), more than 3 players, a guest on Wi-Fi (the host is on Wi-Fi), rejoin / third with all mods across PCs | | not run (time, reboot of LIVING-PC) |

## Pictures

Each mayor's screen in the LAN runs (JPEG 1400 px, PNG deleted): `lan_allmods_undo/{host,guest}/shots/`
(A_step7_undo_refused, B_step7_no_message, B_step10_redo_refused), `lan_allmods_budget/{host,guest}/shots/`
(A_ana_has_budget_open, A_ana_waits_for_beto_budget, B_beto_has_budget_open, B_beto_waits_for_ana_budget),
`lan_allmods_gameover/{host,guest}/shots/` (A_gameover_ana_fired, A_gameover_ana_after_beto_left, B_gameover_beto_fired,
B_gameover_beto_picked_cargar).

### Fresh pictures (2026-12-04 16:48-17:20, LIVING-PC after the reboot, same build)

`verify/mplan2/owner_shots/`, each as PNG (native size) + JPEG (1400 px wide, the crop scaled up pixel-for-pixel), `es` and `en`.
Two games on loopback port 30331 (Ana host, Beto guest), all mods, posted input only; the window's fields are
prefilled per game through `sc3mp.ini` [ui], so they show the session's mayor and port.

| file | what it shows |
|---|---|
| `01_<L>_sin_sesion` | the Multiplayer window with no session (Ana's game) |
| `02_<L>_anfitrion_sala` | host lobby: "Hosting on port 30331 (2 players)", Ana (host) ready, Beto 1 ms waiting, join line + chat both ways |
| `03_<L>_anfitrion_en_partida` | in game on the host: "In game: 2 players", both ready, ping column, city sent, chat lines |
| `03b_<L>_invitado_en_partida` | the same session from Beto's game |
| `04_<L>_invitado_espera` | Beto waiting: "Waiting for Ana (Budget)", Budget in Ana's row, "* Ana: Budget (everyone waits)" |
| `04b_<L>_anfitrion_presupuesto` | Ana's screen at that moment: the Budget window |
| `05_<L>_pagina_mods` | Preferences > Mod options: "Multijugador..." / "Multiplayer..." button next to "Activar mods...", globe button row with the Multiplayer choice selected |
| `06_<L>_globo_rci_recorte` | crop: the globe tab on top of the RCI meter (x2) |
| `06b_<L>_hud_completo` | the whole screen of that crop |

Made with `re/tools/mplan/mplan_pics.py --lang es|en` and `re/tools/exb_lab.py --mods --lang es|en` with `SC3MODS_LIST`
including sc3mp (sc3wait's default mod list leaves sc3mp out; the worktree's sc3wait.py now lets an explicit
`SC3MODS_LIST` win). Logs (paths scrubbed): `owner_shots/logs/`.

## Reproduce

Host (LIVING-PC, MAIN): `PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mplan/wt/re/tools/mplan/mplan.py --role host --tree dev/mplan/tree --inst dev/mplan/inst --out verify/mplan2/lan_<mode>_<test>/host --mode <mode> [--city "Europolis 1024 old.sc3"] [--shots <dir>] <test>'`
Guest (MARIANO-PA): `pwsh -NoProfile -File <workspace>\Simcity\stage\mplan_bundle\run_guest.ps1 -HostIp 192.168.68.124 -Test <test> -Mode <mode> [-Join window] [-Shots]`
Compare (host, after pulling the guest's out folder): `py -3.12 dev/mplan/wt/re/tools/mplan/mplan_cmp.py <host dir> <guest dir> <test>`
