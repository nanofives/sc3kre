# mprejoin: rejoin a running session, sc3perf required, QPC ping, resync open items (round 2026-12-03, phase 3)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mprejoin. Base main 55466ade. Code: sc3mp_session.c,
sc3mp_net.c, sc3mp_det.c (two new parts), small lines in sc3mp_turn.c / sc3mp_cmd.c (listed in
re/sessions/STATUS_mprejoin.md). Harness: re/tools/sc3mp/mprejoin_test.py (on mptest.py / mpturn_test.py / mpdet_test.py).
Every run: real games on LIVING-PC, host + guests through the real session on 127.0.0.1:30340, Frankfurt (the joining
game has Farmsville loaded), windowed, one test slot, only our PIDs stopped. Default mod set: sc3winonly + sc3perf (with
the shipped perf.ini) + sc3mp, SC3MODS_LOCKSTEP=0 in the environment (the session's live switch turns lockstep on).
Saves (.sc3) and record dumps were deleted after the compare. Logs in this folder have local paths scrubbed.

## Verdict

| test | what | result |
|---|---|---|
| rejoin60 (run2) | A + B build; B's game killed at day 20; A plays on alone, then pauses; a fresh game C (Farmsville loaded) joins as "Beto" | **PASS**: C gets B's id 1 back, host resyncs for the join at the next boundary, both run epoch 2 from the same day, the pause made before the join is kept (both paused at boundary 2, C resumes), commands from both, chat both ways, 22 of 22 boundaries equal, **saves at session day 60 byte-identical** |
| third (run3) | A + B running; a third game D (Farmsville) joins at day 8; three games | **PASS on sim state**: B is told "Caro is joining", all three start epoch 2 at the same day, every list shows 3 players, 62 guest boundaries equal, D's hash and command count equal the host's; saves at 30: 60 of 60 sections equal, 1 byte of the camera record 620edfce differs (view state, mpturn's compare treats it as equal) |
| noperf (run3) | one game without sc3perf.dll | **PASS**: Host and Join refused, state stays IDLE, the message in the game's language (Spanish here): "El multijugador necesita el mod sc3perf: actívalo en la página de mods y reinicia el juego" |
| hdays (run3) | the host's game simulated days alone, reloaded the same file, hosted; a fresh guest; 40 days | **PASS**: no mismatch (before the TRIPWEEK fix: traffic record differed within 6 days, every epoch, diag5) |
| hloads (diag5) | the host loaded the city 2 more times before hosting | PASS (43 boundaries equal): extra loads alone do no harm |
| ping | QueryPerformanceCounter | loopback 95-186 us measured, shown as 1 ms (rounded up); before: GetTickCount steps (0 / 16 / 31 ms, mplan) |
| tornado (run3, run4, run5) | mpdet's host-only tornado + demolition checks | the guest skips it, the host resyncs when it is over, saves 30 days into the last epoch byte-identical (3 runs); **the tornado demolished nothing in any of the 3 runs**, so the demolition pass-through is not proven by a run (below) |
| all mods (allmods, allmods2) | rejoin60 + third with all 12 mods, SC3RESIZE_CIVDLG=0 | rejoin60 **PASS**, saves byte-identical. third: allmods2 **PASS**, A, B and D saves byte-identical, after 4 automatic resyncs following the join; allmods (first run) the test gave up while those resyncs went on (it waited for epoch 2 exactly; fixed to accept a later epoch) |

Join to everyone running again: 3.3 s on one PC (HELLO at 54.38 s, join resync at the next boundary 0.23 s later, START
at 57.68 s: host save 0.7 s, host reload 2.1 s, guest transfer + load in parallel).

## How a join works (sc3mp_session.c)

1. A HELLO while the host is RUNNING (or in a transfer) passes the same checks as in the lobby (protocol, full, the
   mod-set manifest). The player is added as **late**: WELCOME carries flag MPW_LATE, the newcomer shows "The session is
   running: the host sends the city at the next turn", the host and every guest get the player list and the
   "X joined the running session: everyone reloads the city at the next turn" line. A late player gets no TURN frames and
   the turn engine does not wait for it (mp_guest_ids / mp_broadcast skip it); a CMD / HASH from it is ignored.
2. The host's 250 ms tick asks the turn engine for a resync with the reason "join\t<name>" (not while a host-only
   disaster runs: its own resync brings the city). At the next boundary, held and drained, do_resync sends RESYNC to the
   guests already in the turns (they show "X is joining: reloading the host's city"), then the existing resync transfer
   saves, sends the city to every guest (the newcomer included), reloads, and START opens the next epoch. A join resync
   does not count toward the "3 resyncs without an equal boundary" stop.
3. A mayor who left and joins again under the same name gets the same player id back (the host remembers the names of
   players who left this session), so their own actions stay theirs (mpundo's journal is by mayor).
4. A resync (join or mismatch) while the mayors had paused keeps the pause: START runs every peer again, so the host
   queues the stock pause as its own command and every PC stops at boundary 2 of the new epoch.
5. A HELLO during a transfer waits: no START for it, its join resync follows once the host runs.
6. `[mp] rejoin=0` in sc3mp.ini restores v1's refusal (text reworded: "the host does not take new players (rejoin=0)").

## Two determinism holes found by the join (they also hit normal starts)

A session where every PC starts from a freshly started game (every earlier test) hides state that lives for the whole
process. A fresh game joining a host that has played, or a host that played before hosting, shows it. Both fixed in
sc3mp_det.c, active only in a session.

| part | state | evidence | fix |
|---|---|---|---|
| MODMAPS | crime (SIMSERV DAT_10024968) and pollution (SIMECO DAT_10020818) keep a process-wide std::map of occupant-type modifiers. StaticInit fills it once per process from the tuning INI; an occupant of a type not in the map gets an entry derived from the entries present at that moment (sc3_serv_stamp_building_modifier 0x10007d35) and inserted for good. Save writes the map, Load reads it into the layer (crime +0x90, pollution +0xc0), SimulationBegin (0x10007635 / 0x10007680) compares and recomputes when they differ | run1 / diag2: boundary 0 of every epoch after the join differed in exactly crime 206c6e7c:20a7ae7f (82,528 vs 82,501 bytes) and pollution 206c6e7c:c0a81498 (395,906 vs 395,870), every differing byte in the map at the record's end; the session then never recovered (17 records, resync loop) | hook SimulationBegin (crime vtable SIMSERV 0x1001e9f0 +0x2c, pollution SIMECO 0x1001b93c +0x2c): the process map is made equal to the map the city file carried, through each DLL's own map code (subscript 0x10007f7e / 0x1000a80b, erase 0x100087b2 / 0x1000b46e). Every peer continues the history of the PC that saved. diag3: boundary 0 equal from then on |
| TRIPWEEK | SIMTRANSIT GetManipulator (slot 0x38, 0x10005283) hands each inserted occupant one of four trip manipulators, round robin on the process-wide index DAT_1001fdbc (`+1 & 3`, never reset by a load); the manipulator keeps its index at +0x10 and sc3_transit_issue_building_trips (0x100097b9) lets a building issue trips only when day-of-month / 7 equals it | diag4 (stock, no sc3perf: same) / diag5 hdays: traffic record 206c6e7c:029ca804 differed a few days into every epoch (diag3 dumps: 4,266 bytes, all changed on the host and still at their boundary-0 value on the guest); diag6: writable sections of every game module dumped on both PCs paused at one boundary, compared against a fresh/fresh control pair: DAT_1001fdbc = 2 / 0 was the only SIMTRANSIT difference | index set to 0 before every session load (mp_det_begin); "DET> after load ... trip-week index N" lets peers compare. run2 / run3: equal on both after every load, rejoin60 / hdays / third pass |

Other differences in the diag6 dump, not acted on: SIMGEOM 0x10030b34 / b44 (a cRZCriticalSection's fields at
0x10030b30, transient), SIMCITY 0x10017098 / 0x10017570 and STRTSIM 0x10032ff4 (the host was mid-transfer at the dump,
values of that moment), STRTSIM 0x100333e4 (cRZTimer base, wall clock), SIMNTWRK 0x10032208 (0x4bb1 vs 0x4bb0, no direct
code reference found [UNCERTAIN: which object it belongs to; no mismatch traced to it]).

## Item 4: host-only disaster demolitions

sc3mp_cmd.c `from_disaster()`: while a host-only disaster runs (turn_hostonly()), a demolish / demolish_t whose caller is
SIMDSTR.DLL code (sc3_dstr_track_destroy_tile 0x1001dfed -> vt+0x58, sc3_dstr_ufo_execute_attack 0x1001ab55 ->
vt+0x5c, read statically) runs at once as in stock and is not recorded; the first 8 calls are logged with their caller.
A late player that arrives during a host-only disaster waits for that disaster's resync.

Runs: in run3, run4 and run5 the tornado ended within 1-2 game days and made no demolition call on the host (no
"CMD> demolish ... during a host-only disaster" line, no "host queued demolish" line). The pass-through therefore has
no runtime proof yet [UNCERTAIN: the caller module of a tornado demolition is read from the decompilation only; the
first 8 calls log their caller, so the next tornado that demolishes will show it]. Each tornado run also had 2 extra
resyncs after the planned one (traffic record 206c6e7c:029ca804 at boundary 1 or 2 of the next epoch), the same
pattern as the residual resyncs below; the last epoch then stayed equal.

## Item 5: translations

mp.no_multi, mp.resync, mp.resync_host, mp.resync_loop and the new mp.err_noperf, mp.joined_late, mp.late_wait,
mp.resync_join, plus the reworded mp.rj_started, in de / fr / it / nl / sv (machine translations, marked for native
review by sc3lang.py merge; "turn" uses each table's existing word: Runde, tour, turno, beurt, tur). mp.no_lockstep
removed. The Spanish mp.resync_loop was UTF-8 bytes in a cp1252 source (the game showed "desincronizÃ¡ndose"): now \xe1 /
\xe9 escapes. `py re/tools/sc3lang.py check`: 570 keys, 0 missing, 0 unknown, 0 format mismatches in all 7 tables.

## Residual resyncs after a join into a long session (open)

Measured in every three-player run (stock set run3, all mods allmods2, bisections bis_nonet = all mods without sc3netmod,
bis_nosimbig = all mods without sc3simrun and sc3bigcity): A and B played 128-137 days, D joined.

1. A few days into the join epoch (boundary 5-13) the newcomer D differs in the crime record 206c6e7c:20a7ae7f only
   (one record, players with history stay equal to each other) -> automatic resync.
2. In the next epoch, at boundary 1 or 2, the traffic record 206c6e7c:029ca804 differs, now for B as well as D ->
   1 to 3 more resyncs.
3. Then the epoch holds: 62 guest boundaries equal, saves byte-identical (run3 third, allmods2).

Not mod-related (the stock set shows it, removing sc3netmod / sc3simrun / sc3bigcity does not remove it). Not seen with
a 40-day host (rejoin60: no resync but the join's, in stock and all mods). [UNCERTAIN: cause not traced.] Leads from the
data-section dump of three paused peers (diag8 all mods, diag9 stock; values equal on the two players with history and
different on the newcomer): SIMRCI .data +0x1578 (0x29818 / 0x29958), SIMNTWRK +0x1654 (1 / 0), SIMADV +0x19b4 (1 / 0),
SIMMISC +0xd94, SIMDIRT +0x12a8; with mods also sc3simrun, sc3netmod, sc3bigcity, sc3landfill counters. The crime
case may also come from stamps made during the newcomer's load, before MODMAPS aligns the map at SimulationBegin
(sc3_serv_stamp_building_modifier runs on occupant insertion) [UNCERTAIN: not measured]. The tool to find it is in
place: `datadump <dir>` while paused at one boundary on every peer, and --hashdump for the record bytes.

## Open

- A resync loop is not stopped when each epoch has a few equal boundaries before differing (the stop needs 3 resyncs
  with no equal boundary in between): diag3 ran 190 epochs. Worth a cap per time window (turn engine, not changed here).
- The first epoch after a host-only tornado resync differed once in the traffic record (run3: no demolition happened,
  so this is not the re-applied demolitions mpdet suspected); the next epoch stayed equal for 2,268 boundaries.
  [UNCERTAIN: cause not traced.]
- Window: a late joiner sees the JOINING status line until the city arrives (sc3mp_ui.c not changed).
- Not tested across PCs (mplan's bundle would need the new sc3mp.dll on MARIANO-PA).

## Reproduce

```
cd dev/<name>/wt
test-slot bash -c 'py -3.12 re/tools/sc3mp/mprejoin_test.py --tree ../tree --inst ../inst --out <out> rejoin60 third noperf hdays tornado'
# all mods: --mods "<the 12 mod DLLs>" --env SC3RESIZE_CIVDLG=0 ; --hashdump adds record bytes of boundaries 0..3
# diagnostics: othercity, hloads, hdays, ddplayed / ddfresh (test ctl lines "load <path>", "datadump <dir>")
```
inst needs sc3winonly.dll (sc3dev build -Mods sc3winonly) and the shipped perf.ini.

## Final pass (main 1ce13cc2 with mpundo merged in, every mod rebuilt, 2026-12-04)

| run | result |
|---|---|
| final/noperf | PASS |
| final/rejoin60 (default set) | PASS: only the join resync, 21 boundaries equal, saves at session day 60 byte-identical |
| final/third (default set) | PASS: 62 guest boundaries equal in the last epoch, saves equal except 1 byte of the camera record 620edfce; 2 residual resyncs after the join (crime at boundary 13 for the newcomer, then traffic at boundary 1), the pattern described above |
| final_allmods/rejoin60 (12 mods) | PASS: only the join resync, 17 boundaries equal, saves byte-identical |

Window: the chat log now wraps at 52 characters (was 64; mpundo measured the box at about 53), sc3mp_ui.c UI_LINE_CH.
Translations after the merge: 575 keys, 0 missing in all 7 tables.
