# mpstep: the day-locked turn engine (round 2026-12-03 multiplayer)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpstep. Plan: re/analysis/MULTIPLAYER_PLAN.md 1.2, 3.5.
Design it feeds: re/analysis/MP_DESIGN.md part "turn" (sc3mp_turn.c). Tools: re/tools/mpstep/ (step.js agent,
lockstep.py controller, matrix.sh timing batch, summarize.py). Every run: two stock games on one PC (sc3winonly,
windowed), Frankfurt, every cRZRandom::Seed pinned, SIMDSTR obj+0xb8 zeroed (fixB8), disasters off, both games spawned
by Frida, one test slot per run, only spawned PIDs killed. Run outputs: MAIN verify/mpstep/<run>/ (saves out of git).

## 1. Verdict

- The engine works. Two games advanced in turns of 1 or 7 days, commands applied in turns, stayed identical.
- **365 days, 365 per-day hashes (mphash), no commands: 365 of 365 boundaries equal, saves identical at +60, +180,
  +365** (`y365_hash`).
- **365 days with 17 commands from two players (mpcmds sc3mp-cmds/1 records, `script365.json`): saves identical at
  +60 and +180, and at +365 / +364 equal in 59 of 60 sections. The one section is the Petitioner Manager
  (`206c6e7c:02619041`), 3 bytes: the ticker message ids of 3 petitions, off by one** (`y365_t1`, `y365_t7`). That is
  E1 finding 1 (ids come from one UI counter that wall-time filler messages also advance), and mphash masks it: the
  turn-7 run's 52 boundary hashes and the turn-1 run's 365 (`y365_t1h`) were all equal. Every command returned the same value and cost in both games, and the
  write journals of the commands are equal entry for entry (423 game-thread + 15 clock-thread writes).
- **The sim after day N does not depend on speed, clock period, turn length, holds or pacing.** Every 60-day save at
  speed 3 (free or in turns) equals E2's reference `a58b5fc0...`; at speed 4, turbo (1 ms per day), 10 ms or 1 ms clock
  period, any turn mode, the save differs from it in 1 byte only: the speed field of the uncompressed date header
  `{0xfa1, 0x617e198d}` (SIMCITY saver 0x1000429d). All 60 sim sections are equal (`cmpsec.py` free_s3 vs free_s4).

Note (mpquake, 2026-12-03): every run here used E1's Seed pin (twin.js as of main c9d7ad60), which misses about 47
static cRZRandom objects built at DLL init. So `a58b5fc0` is the reference for THAT pin only; runs with mpquake's
pinStatics give other hashes. The A = B results above compare two games pinned the same way and stand as measured.

## 2. Engine design (step.js, one game; lockstep.py, the controller)

A turn is L game days. At day k = T x L (tick_day SIMCITY 0x1000aa4d onLeave, clock thread):
1. **Hold**: clock pause count +0x54 += 1, accumulator +0x5c = ms per day +0x60, so the catch-up loop at 0x1000a8ce
   ends after its subtract and the callback skips while paused (0x1000a885) [CONFIRMED by disasm].
2. **Drain, exact**: push a MARKER command (code 0x4d505354) through the sim queue's own push (sched+0x14 vt+0x0c, the
   call FUN_1000155b uses for command 0). `sc3_simthread_run_command` 0x10001675 has no case for it (default branch);
   the loop FUN_100014dc exits only on code 2. One consumer, FIFO: when the marker has run and the queue count (vt+0x70)
   is 0 at a run_command exit on the sim thread, every command queued before the hold is done and nothing is in flight.
   No polling window. The marker is pushed on the clock thread in tick_day's onLeave (`--mark clock`, the lock state in
   which tick_day queues commands 5..8) or from the game thread (`--mark game`, default, 6-22 ms later).
3. **Message sync** (`--msg-sync`): the sim posts messages the game thread handles later (monthly 0xc2a3fd82 to the
   land-value layer, mphash finding). The game thread posts MSGMARK (0x4d50534d) through the same queued post (message
   server vt+0x10) and the boundary waits until `sc3_gzsvc_send_message` (GZServiceD 0x10003922) delivers it on the
   game thread. 100-day check: 100 of 100 hashes equal, month starts +19 / +49 / +80 included (`msgsync100`).
   [UNCERTAIN: the FIFO order of that queue is inferred; the equal month-start hashes are the evidence.]
4. **Hash** (`--hash`, mphash.js appended after step.js fills `ST.hashFn`): taken here, held, drained, synced.
5. **Report / wait**: send {turn k, hash}. Barrier (`--window 0`): the controller sends go(k) when every game reported
   k. Window W: the controller grants W turns past the slowest game; a game holds only past its grant, or at a
   boundary with commands, a save or the stop.
6. **Work** on the game thread: save (twin.js doSave) if asked, then the turn's commands (mpcmd.js `mcApplyRecord` via
   its thread timer, or e3.js steps), then a second marker drain, then **release** (`sc3_simclock_resume` 0x1000a145).

Clock pacing found on the way:
- **The clock is a 1000 ms periodic timer.** `sc3_simclock_start` 0x10009d5a registers 0x1000a854 on the
  `cRZCallbackTimer` at clock+0x20 and calls StartPeriodic(1000, 0) (vt+0x14) [CONFIRMED @ 0x10009d5a]. Stock speed 4
  (164 ms per day) therefore runs about 6 days per wake, once a second. A held 1-day turn waits up to 1 s for the next
  wake: 0.99 days/s at speed 4. `--period P` calls `cRZCallbackTimer::SetPeriod` 0x1000bf18 (Stop vt+0x1c, then
  StartPeriodic(0, 0) keeps the new +0x14) from the game thread: 10 ms gives 5.05 days/s.
- **Credit** (`--credit`): at release, the time spent held is added to the accumulator (capped below one turn), so game
  time keeps pace with wall time as in free play while the hold is shorter than a turn.
- **Turbo** (`--ms-per-day 1`): clock +0x60 = 1 ms after the speed message. Days then run as fast as the sim does; the
  throttle FUN_1000155b still pauses the clock at 4 waiting commands. Rates must then be read from the sim's own
  command-5 completions (`rate_sim`), not from tick_day (the clock runs ahead: 30,030 "days/s").

## 3. Turn lengths measured (matrix 1, 60 or 63 days, 2 games, game days per real second, rate over +10..end)

Taken before the PC load rose (the test-slot gate passed at once). Matrix 2 is below this table.

| run | days/s A / B | turn ms: run / mark / drain / wait | notes |
|---|---|---|---|
| free speed 3 | 1.46 / 1.46 | - | nominal 666 ms per day |
| free speed 4 | 5.50 / 5.52 | - | nominal 164 ms per day, 1000 ms wakes |
| free speed 4, period 10 | 5.75 / 5.72 | - | |
| 1-day turns, speed 4, stock period | 0.99 / 0.99 | 429 / 6 / 19 / 556 | waits for the 1 s wake |
| 1-day turns, speed 4, period 10 | 5.05 / 5.05 | 172 / 12 / 9 / 6 | hold restarts the day timer |
| 1-day turns, speed 4, period 10, credit | **5.90 / 5.88** | 84 / 16 / 9 / 61 | faster than free stock speed 4 |
| 7-day turns, speed 4, stock period | 3.76 / 3.51 | 1302 / 19 / 82 / 594 | |
| 7-day turns, speed 4, period 10 | 5.63 / 5.62 | 1208 / 22 / 1 / 11 | |
| 7-day turns, speed 4, period 10, credit | 6.37 / 5.71 | 17 / 17 / 146 / 1010 | |
| 1-day turns, speed 3, period 10 | 1.39 / 1.39 | 679 / 17 / 15 / 7 | |
| 1-day turns, speed 3, period 10, credit | **1.47 / 1.47** | 312 / 17 / 9 / 339 | = free speed 3 |
| 7-day turns, speed 3, stock period | 1.34 / 1.35 | | |
| 7-day turns, speed 3, period 10, credit | 1.59 / 1.48 | | |
| 1-day turns, turbo | **34.1 / 33.5** | 7 / 6 / 13 / 3 | sim-bound |
| 7-day turns, turbo | **51.6 / 51.8** | 13 / 11 / 101 / 7 | sim-bound, 15-18 ms sim per day |
| window 4, 1-day turns, turbo | 25.6 / 53.8 | | grants per 'day' message: RPC-heavy, A lags |

Controller RPC per release: 1.2-18 ms mean (two sync RPCs, one per game).

### Matrix 2 (2026-12-04 06:45-06:52, orchestrator's timing window, LIVING-PC)

Clock-thread marker (`--mark clock`), 1 ms timer period, and the cost of an mphash per boundary. Load: CPU 3% at the
start, 10% at the end. 30 s samples during the batch ranged from 3% to 83%, with at most 2 SC3U processes running, both
mine (`verify/mpstep/matrix2.cpu_samples.txt`). This measures the **Frida prototype** (step.js + lockstep.py, the
child/mpstep sources run from `dev/mpstep/proto`, twin.js without mpquake's pinStatics), not the C engine now in
sc3mp.dll on main. mphash: the `dev/mpstep/mphash_snap` snapshot. Rates are game days per real second from the sim's
command-5 completions, over +10..end. The turn ms columns are game A means per turn.

| run | days/s A / B | turn ms: run / drain / hash / wait / total | A = B, hashes |
|---|---|---|---|
| free turbo, period 1 | **47.8 / 50.5** | - | A = B |
| 1-day turns, turbo, period 10, clock mark | 31.3 / 31.3 | 8 / 23 / - / 1 / 32 | A = B |
| 1-day turns, turbo, period 1, clock mark | **32.6 / 32.7** | 7 / 20 / - / 4 / 31 | A = B |
| 1-day turns, turbo, period 1, clock mark, hash | 21.9 / 21.9 | 7 / 22 / 16 / 16 / 46 | A = B, 60 / 60 hashes equal |
| 7-day turns, turbo, period 1, clock mark | **41.3 / 41.1** | 15 / 151 / - / 1 / 167 | A = B |
| 7-day turns, turbo, period 1, clock mark, hash | 23.9 / 37.9 | 21 / 146 / 15 / 135 / 302 | A = B, 9 / 9 hashes equal |
| 1-day turns, speed 4, period 10, credit, clock mark | **5.79 / 5.79** | 72 / 21 / - / 80 / 173 | A = B |
| the same + hash every day | **5.78 / 5.78** | 71 / 23 / 16 / 79 / 173 | A = B, 60 / 60 hashes equal |
| 1-day turns, speed 3, period 10, credit, clock mark | **1.49 / 1.49** | 92 / 23 / - / 557 / 672 | A = B, save = a58b5fc0 |

Read with matrix 1:
- Speeds 3 and 4: 1-day turns cost nothing against free play, with or without a hash every day. Speed 4: 5.79 (5.78
  hashed), against free speed 4 at 5.50 and free speed 4 with a 10 ms period at 5.75 (matrix 1). Speed 3: 1.49,
  against free speed 3 at 1.46. The hash (15-16 ms) and the drain (20-23 ms) fit inside the 164 ms or 666 ms day.
- Turbo is sim-bound. Free play ran 48-51 days/s, 7-day turns 41, 1-day turns 31-33. A turn costs about 10 ms of
  fixed work: wake, marker, report and release. A hash every turn costs 15-16 ms plus the wait for the slower game, so
  1-day hashed turns ran 21.9 days/s.
- Clock mark: the marker push is 0 ms against 6-22 ms from the game thread, but turbo 1-day turns ran 31-33 here against
  34 in matrix 1 (game mark). The sim needed 20-23 ms per day in this batch and 15-18 ms in matrix 1, so turbo rates
  compare only within one batch (`project-perf-between-game-noise`: games land in fast or slow states). Period 1
  against period 10 at turbo: 32.6 against 31.3, within that noise.
- 7-day turns with a hash: A 23.9 against B 37.9 days/s over only 7 turns in the window. A's mean wait is 135 ms
  against a 146 ms drain. Not investigated.

## 4. Where the time goes

- At speeds 1-4 the clock dominates: one game day is 666 ms (speed 3) or 164 ms (speed 4) of waiting, the sim needs
  15-25 ms of it (Frankfurt, 256). With the stock 1000 ms timer, a turn also waits for the next wake. With period
  10 ms and credit, 1-day turns cost nothing measurable against free play (5.90 vs 5.50-5.75 days/s at speed 4,
  1.47 vs 1.46 at speed 3).
- Per turn, the engine adds: marker push 0 ms (clock thread) or 6-22 ms (game thread), drain = the sim's own work for
  the turn (it no longer overlaps the clock's wait), message sync 6-8 ms on an idle PC (100-500 ms when the PC was
  saturated, since it waits for the game thread's frame loop), hash 10-30 ms per boundary (mphash on Frankfurt),
  RPC 1-4 ms, waiting for the slower game.
- At max speed (turbo) the sim is the limit: about 52 days/s with 7-day turns, 34 days/s with 1-day turns (the
  per-turn fixed costs: wake, marker, report, release).

## 5. Recommendation for sc3mp_turn.c

- Turn length 1 day at speeds 1-4, with credit pacing and the clock timer period at 10 ms: no cost against free play,
  and a command is applied at most one day after the host closes it. A turn of 7 days only helps at turbo.
- Input delay (MP_DESIGN T+2): with credit, a peer's wait for the host's TURN message is absorbed while it is shorter
  than one turn (164 ms at speed 4, 666 ms at speed 3). Window 2 matches the design's T+2.
- Boundary order: hold, marker drain, message sync, hash, report, wait for TURN, save if asked, commands, marker
  drain, release. In C the marker is the same 16-byte command pushed through sched+0x14 vt+0x0c and recognised in a
  wrapper of 0x10001675; the message sync is a queued post of a private message id plus a listener.
- Fix, not mask, the petition ticker id (E1 finding 1): it differed in both scripted 365-day runs. A det.c fix: give
  petitions their ids from a counter only the sim advances, or number filler messages (`CreateRandomMessage`
  SC3U 0x00422c4e) from a separate range.

## 6. Runs

| run | what | result |
|---|---|---|
| smoke1 / smoke2 | 1-day turns, speed 4, stock / 10 ms period, 20 / 30 days | A = B |
| matrix/ | 17 timing runs (table above) | A = B in all 17 |
| matrix2/ | 9 timing runs, clock mark, period 1, hash cost (2026-12-04 timing window) | A = B in all 9, 129 / 129 boundary hashes equal |
| matrix2_loaded_20261203/ | first 2 matrix 2 runs under 96-100% CPU from other sessions, superseded | A = B, timings not used |
| msgsync100 | turbo, 1-day turns, hash every day, message sync, 100 days | 100 / 100 hashes equal, A = B |
| y365_hash | turbo, 1-day turns, hash every day, message sync, 365 days | 365 / 365 equal, A = B at +60 / +180 / +365 |
| y365_t1 | speed 4, credit, 1-day turns, 17 commands (hash void: mphash agent mid-edit) | = at +60 / +180, petition ids at +365 |
| y365_t7 | the same with 7-day turns (commands moved to the next boundary) | = at +63 / +182, petition ids at +364, 52 / 52 hashes equal |
| y365_t1h | turbo, 1-day turns, message sync, 17 commands, hash every day | 365 / 365 hashes equal, = at +60 / +180, petition ids at +365, journals and command results equal |

## 7. Reproduce

```
cd dev/<name>/wt
test-slot bash -c 'py -3.12 re/tools/mpstep/lockstep.py --tree ../tree --inst ../inst --city "Frankfurt, Germany.sc3" \
  --out ../../../verify/<name>/y365 --turn 1 --speed 4 --period 10 --credit --mark clock --msg-sync --days 365 \
  --save-at 60,180 --records verify/mpstep/script365.json --journal --hash'
test-slot bash re/tools/mpstep/matrix.sh ../../../verify/<name>/matrix [names]
py -3.12 re/tools/mpstep/summarize.py ../../../verify/<name>/matrix
```
`--mpcmd-js` / `--mphash-js` / `--mphash-dll` default to re/tools/mpcmds and re/tools/mphash(/bin) in the same tree.
