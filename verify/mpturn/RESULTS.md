# mpturn: commands, turns and hash inside sc3mp.dll (round 2026-12-03 multiplayer, phase 2)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpturn. Code: re/harness/src/sc3mp_turn.c, sc3mp_cmd.c,
sc3mp_hash.c (new) and sc3mp_session.c / sc3mp_int.h / sc3mp.c / sc3mp.h / sc3mp_ui.c (wiring). Harness:
re/tools/sc3mp/mpturn_test.py (uses mptest.py's Game / Ctx). Every run: two real games on LIVING-PC, host + guest through
the real session (127.0.0.1:30310), Frankfurt, windowed, one test slot, only our PIDs stopped. Transcripts in this
folder (local paths are in the game logs only, never in git).

## Verdict

| test | stock + sc3mp (`--mods "sc3winonly.dll;sc3mp.dll"`) | all 12 mods, SC3MODS_LOCKSTEP=1, SC3RESIZE_CIVDLG=0 |
|---|---|---|
| two60: both mayors build 60 days | **PASS** (stock_run24): 61 of 61 boundary hashes equal (0..60), 14 commands from both mayors applied in both games (zone R/C/I, dezone, bulldoze, police station, park through the game's own tools; 3 roads; funding, ordinance, bond, speed), saves at boundary 60 **byte-identical** | 61 of 61 equal, saves byte-identical (two60_allmods.txt); only 7 commands: the test's tool lines do not install a tool with the mods on (below) |
| resync: forced mismatch | **PASS** (stock_run25): guest's funds poked at day 12 -> host sees the mismatch at that boundary, RESYNC, save + send + both reload, epoch 2 runs to 40 with 41 of 41 equal, saves at 40 identical | not run |
| pause: pause as a command | **PASS on sim state** (stock_run26): both stop at the same boundary (17), commands from both made while paused apply on both (sub-turns), no day passes, resume, 31 of 31 equal, all 60 sim sections equal at 30; the camera record differs (view state) | not run |

Final pass after merging main 25d61972: final_stock.txt (see the end of this file).

## What is built

**Turn engine (sc3mp_turn.c)**, mpstep's order at every boundary k (turn = 1 day by default):
hold (wrapper of tick_day, call sites SIMCITY 0x1000a8d0 / 0x1000aa2e: clock +0x54 += 1, +0x5c = +0x60) ->
exact drain (MARKER 0x4d505354 through sched+0x14 vt+0x0c; scheduler run_command slot SIMCITY 0x1001315c wrapped: marker
done and queue count 0) -> message sync (MSGMARK 0x4d50534d posted, seen in the message server's send slot GZServiceD
0x10014624) -> hash (guest: HASH frame; host: compare) -> host closes TURN(k+D) -> wait for TURN(k) (host also waits for
every guest's boundary k-D) -> apply the list -> second drain -> release with credit. Clock timer period 10 ms at START.
Prestart: the clock stays held after START until StartCitySimulation (city vt+0x1dc, SIMCITY 0x10006bfa) has set
city+0x12c, plus 300 ms; boundary 0 is hashed there.
Pause / resume / speed are commands (class msg). A pause applied at a boundary keeps the hold and posts the stock pause;
while paused the host relays every command at once as a sub-turn (k, s) and every PC paused at k applies it on arrival
(no drain: the user pause stops the sim thread). Resume releases.
Protocol: CMD (record), TURN (epoch, k, sub, n, records), HASH (epoch, k, lo, hi, n x {type, group, instance, crc}),
RESYNC (epoch, reason), START v2 (seed, start day, turn days, delay, epoch; the first 12 bytes are v1's).
Resync (host, held and drained at a boundary): RESYNC to all, the host's own transfer path again (save, CITY_*, reload,
READY, START with epoch + 1); unapplied turn lists and pending commands are requeued. After 3 resyncs with no equal
boundary in between, automatic resync stops for the session (notice).
sc3mp.ini [mp]: delay=2, period_ms=10, credit=1, hash=1, auto_resync=1, hash_log=0, settle_ms=300, park=0.

**Commands (sc3mp_cmd.c)**: recorders on the LIVE objects' vtable slots, installed at the first START and chained to
what the slot held (sc3resize / sc3undo wrappers stay inside): zone iface 0x1004d1e0+0x88, zone primary +0x3c
(zonecell, only while the water tool is the current tool), demolition layer 0x1002a7b4 +0x58 / +0x5c, network manager
0x1002c7bc +0xf0, building layer 0x100292c0 +0x38..+0x44 (kinds 0..3) and +0x48 (4-piece plops: refused in a session),
DirtBag 0x1002046c +0x118/+0x11c/+0x120/+0x130, flora +0x58, ordinance +0x1c, budget +0x5c (bond), every department's
+0x20 (6 vtables), petitioner +0x24, city +0x94 / +0x9c, message server +0x10 (pause, resume, speed, disasters,
dispatch, emergency), and the tax handler call SIMMISC 0x10021b34. Gate: game thread, top level (one depth counter),
not applying, mode record. A recorded call is SWALLOWED (returns 1, cost 0) and sent; it comes back in the host's TURN
and is applied at the boundary on every PC, this one included. Binary layout = MP_COMMANDS.md section 4.
Funding / autobudget / disasters_on are recorded only when a window (SIMMISC / SIMUI, or the test driver) calls them:
the budget layer's SimulationBegin (SIMMISC 0x10007a59..0x10007bb9) sets every department's funding when the sim starts.

**Hash (sc3mp_hash.c)**: mphash.c linked in (DllMain behind MPH_NO_DLLMAIN), masks SIMDSTR+0x8ecc / SIMADV+0x24471,
group 0x620edfce excluded. 15-30 ms per boundary on Frankfurt (hash_ms_avg in the status files 17-28 ms).

## Determinism holes found in a real session (every one shown by a boundary hash diff)

Host and guest are different processes with different histories (the twin harness spawned both games the same way, so
these did not show there). Fixed in sc3mp_turn.c behind turn_pin_seeds (before every session load) and the prestart
end; stream mpdet moves them into sc3mp_det.c.

| run | symptom | cause | fix |
|---|---|---|---|
| 1-2 | 6 funding records at day 0 | budget layer SimulationBegin calls SetFundingPercentage | caller filter (above) |
| 2 | host crash after the resync START | scheduler pointer kept from the old city | refreshed on every run_command, reset at START |
| 3-6 | boundary 1: flammability 206c6e7c:61448030 (51-53 tiles) | not load timing (8 s settle: same), not plumbing (probe: equal at every boundary), not the registry order (probe: equal) | see run 16-17 |
| 16 | day-1 flammability pass: same 2184 tiles, different results (fingerprints DC7909EA / FD1C5E98) | occupant flammability values: heap cRZRandom objects built once per process by cISC3CityLayer::StaticInit with seed -1 and held by globals: SIMGEOM 0x100022e1 -> [0x10030934], 0x1000ba5e -> [0x1003099c], SIMTRANSIT 0x10003b3b -> [0x1001fd6c] | pinned with the statics (pattern push -1 / call ctor / mov [G], eax); run 17: pass equal (58BF5209 both) |
| 12-13 | (part of the above) | SIMGEOM global RNG 0x100308c0 drawn by sc3_building_query_occupant from the sim thread and the game thread (UI queries) | the 3 calls (0x10004998 / 0x10004aaa / 0x10004b48) use a private copy on the game thread outside the boundary apply; statics re-pinned at prestart end |
| 17 | boundary 20: advisor 013dee82:828d0a2f:b; epoch 2 boundary 0: 8 records off by exactly 1 | ticker ids (GetNewMessageID SC3U 0x00444b7c, ticker+0xf8) stored by advisors, crime, petitions; filler news / cheat lines / our chat advance the counter at wall-clock times | filler (0x00422d48, 0x00422de2), cheat (0x004218f1) and sc3mp_ui lines (mp_ticker_ui) use a 0x40000000+ range; sim counter set to 0x1000 at its first use after each pin |
| 22 | saves at 60 differ in 21f6abca +0x16 (2 bytes) | E1 finding 2: SIMDSTR disaster layer field never initialised (masked in the hash, not in the save) | zeroed at prestart (layer whose vt+0x28 is SIMDSTR 0x10008de8, field +0xb4) |
| - | (preventive) | CRT rand() per-thread state (SIMSERV draws from it) | srand on game, clock, sim threads at each pin; not proven necessary |
| 18-19 | save at 60 hung | the harness passed a relative save path (resolved from Apps\\) | absolute paths |
| 24-25 | pause: the host queued the resume as a normal turn; then the pause itself hung | a marker drain while the user pause stops the sim thread never completes | no drain after a turn or sub-turn that leaves the game paused |

Ruled out on the way (measured): a game-thread park during the drain (run 11 with park, run 19 without: same result once
the RNGs were fixed; `park` stays as a switch, default off), deferring the flammability occupant-message recompute (run
15: those messages run on the sim thread; removed), longer settle before the clock starts (run 6).

## The open question from mpcmds: is the tool UI consistent after a swallowed commit?

Measured with the test driver (the tool's own Apply after its checks): the tool returns success and shows its normal
state (zone tool: Apply 1, tool cost 300, refused 0, nofunds 0). The city changes 2 turns later (T+2, 330-500 ms at
speed 4), the same moment on every PC. Not checked with a real cursor (rule: no real mouse): what the cursor
highlight shows between the click and the apply, and drags that commit many times (terrain: every mouse move is one
record against unchanged terrain, so a long raise drag applies more raises than the player saw) -> needs owner check.

## Known limits / open

- With all mods on, the test's posted menu command (0x025F0A91) does not swap the city view's tool (it stayed on the
  default tool, vtable 0x03AEC06C in that process); the same lines work stock. Cause not investigated; roads, budget,
  ordinance, bond and speed ran through their commit slots in that run.
- Run 20: the guest's load threw 0xC0000005 once with all mods on (not repeated in runs 21-23); game_cmd now logs the
  fault address.
- Network questions (bridge / tunnel) during an applied net command are answered 0 (no): the swallowed commit never
  asked the player. ROTPLACE rotation, PLOPOVER, Mover, landfill, restore, salt fix, undo: not commands yet
  (MP_COMMANDS 3.4).
- Cost at 1024: the hash is 500 ms per boundary (mphash); with 1-day turns that is most of a speed-3 day.
- The engine needs mpdet's full pin (21 Seed copies at process start) for anything seeded before the session pin in
  long-lived non-global objects; this stream pins only what a load re-creates plus the statics and the 3 heap globals.

## Reproduce

```
cd dev/<name>/wt
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst --out ../../../verify/<name> \
   --mods "sc3winonly.dll;sc3mp.dll" two60 resync pause'
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst --out ../../../verify/<name> \
   --env SC3RESIZE_CIVDLG=0 two60'
```
Options: `--hashdump` (record bytes of boundaries 0..3, day-1 flammability pass, probes), `--env K=V`, `--settle MS`.
Test-only control lines (sc3mp_ctl_<pid>.txt): saveat k path, poke, tool MOD applyRVA cmd x0 z0 [x1 z1],
road net x0 z0 x1 z1, funding dept pct, ordinance id on, bond n, speed n, pause, resume, hashnow.

## Final pass (main 25d61972 merged, every mod rebuilt, 2026-12-03 17:30)

- final_stock.txt (stock + sc3mp): two60 PASS (61/61 equal, 14 commands, saves byte-identical), resync PASS (41/41
  equal in epoch 2, saves identical), pause PASS (paused at 17 on both, 4 commands applied while paused on both, no
  day passed, 31/31 equal, saves differ only in the camera record 620edfce).
- final_allmods.txt (12 mods, SC3MODS_LOCKSTEP=1, SC3RESIZE_CIVDLG=0): 61/61 equal, saves equal; 7 of 14 commands
  (the tool lines, see Known limits).
- 60 game days take 12-14 s at speed 4 with 1-day turns (5 days/s), hash 17-28 ms per boundary.
Saves (.sc3) and the hash dumps were deleted after the compare (not for git).
