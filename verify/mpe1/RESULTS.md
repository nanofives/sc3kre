# mpe1: multiplayer experiment E1, determinism (round 2026-12-02)

Question (re/analysis/MULTIPLAYER_PLAN.md, option E, experiment E1): do two games started from one save, with no input,
stay byte-identical?

Setup: dev tree `dev\mpe1\tree` (DLLs byte-identical to `original\modules`), city `Frankfurt, Germany.sc3`, two games per
run, both **spawned by Frida** so every hook is in place before the first sim DLL maps, started 25 s apart, windowed,
`SC3MODS_MULTI=1`, speed 3 (666 ms per day), no input. Each game stops at exactly load day + N (day counter `clock+0x4c`,
d0 = 2471554 in every game) and saves through the game's own Save command. The saves are then compared record by
record and section by section. Driver `re/tools/mpe1/twin.py` + agent `twin.js`, comparer `cmpsec.py`. Everything ran
under the test slot. Only the PIDs the driver spawned were killed.

## Verdict per run

| run | seeds | mods | disasters | days | result |
|---|---|---|---|---|---|
| 1 `run1_stock` | stock | off (`-Stock`) | off | 60 | **DIFFERENT**: 18 of 60 sections, 383,094 bytes |
| 2 `run2_pin` | pinned | off | off | 60 | **IDENTICAL**, byte for byte (690,953 bytes) |
| 2b `run2b_pin_365` | pinned | off | off | 365 | 1 byte: petitioner ticker id (finding 1) |
| 2c `run2c_pin_365_ticker` | pinned | off | off | 365 | 2 bytes: finding 2's field only (finding 1 did not show this time) |
| 3 `run3_pin_disasters`, `run3b` | pinned | off | on + Fire command at +10 | 60 | 4 bytes: disaster layer field never initialised (finding 2) |
| 3d `run3d_pin_quake` (+ 3e, 3g, 3f, 3h diagnostics) | pinned | off | on + Earthquake command at +10 | 60 | **DIFFERENT**: 25 to 26 of 60 sections, 338,083 to 396,339 bytes (finding 3) |
| M1 `mods_run1_stock` | stock | all 11 | off | 60 | **DIFFERENT**: 18 of 61 sections, 154,760 bytes |
| M2 `mods_run2_pin` | pinned | all 11, `traffic_mt=8` (shipped perf.ini) | off | 60 | **DIFFERENT**: 18 of 61 sections, 109,776 bytes (finding 4) |
| M2' `mods_run2_pin_mt0`, `mt0b` | pinned | all 11, `SC3PERF_TRAFFIC_MT=0` | off | 60 | only finding 2's field (4 and 2 bytes) |

Run 1 and M1 differ in the zone layer (`SC3ZoneLayer`), the occupant list (`e0faadc7:a0ab89f0`, different sizes, so
different buildings grew), crime/pollution/land-value grids and the world layer. That is the expected result of the
clock-seeded RNGs (`project-lotgrow-nonsquare-growables`).

**Bottom line: with every cRZRandom seed pinned, the stock sim is deterministic on one PC over 60 game days, and over
365 days except one cosmetic saved counter. Mods keep that property once sc3perf's threaded traffic is off. Disasters do
not: an earthquake breaks it, and the cause is not yet proven (finding 3).**

## Seed sites: what was pinned, what was not

Pinned: **every call to every copy of `cRZRandom::Seed`**, whatever the argument. There are 21 copies (27-byte body,
found by pattern when each module maps): SC3U 0x00473dc4, AUDIO 0x1001a238, SCENARIO 0x10010ad2, SIMADV 0x10027c3d,
SIMBABLD 0x1205691e, SIMCITY 0x1000addd, SIMDIRT 0x1001bb50, SIMDSTR 0x10022b86, SIMECO 0x10018ae1, SIMGEOM 0x1001614e,
SIMINIT 0x100248f9, SIMMISC 0x1002fcb5, SIMNTWRK 0x1001f217, SIMRCI 0x10039a7f, SIMSERV 0x100134e1, SIMSPR 0x10050eea,
SimTransit 0x1001145a, SIMUI 0x10091210, SIMUTIL 0x10016fb1, STRTSIM 0x1002185d, simvariables 0x10009413
(`re/tools/mpe1/seedscan.py`, static, all modules; the GZ*, GIMEX, MaxisAddOn and UV DLLs have none). The new seed is
`fnv1a("<module>+<call site>#<n>") ^ 0x5eed1202`, n = how often that site has seeded so far. So the value depends only
on the call site and its own call count, not on the order between sites or threads. The call site is the caller of the
ctor when Seed is reached through `cRZRandom::cRZRandom` (its post-call `and [esi+8],0` is recognised).

One hook covers all three clock seed kinds in the plan (1.3):
- `Seed(-1)` = `timeGetTime()` [CONFIRMED @ SIMCITY 0x1000adde..0x1000adf5].
- elapsed-time seeds (`cRZTimer::GetElapsedTime` as the argument). Seen and pinned: SIMADV 0x10019f09, 0x1001a4ae,
  0x1001a581, 0x1001a85f; SIMMISC 0x1001701e, 0x1001761c, 0x10018f14, 0x100285bb. Not reached in any run, covered
  by the same hook: SIMMISC 0x10016678 (new city only) and 0x100170e6.
- SIMMISC 0x1001b1a4 `timeGetTime() >> 1`: it passes the value to Seed (`sc3_timer_set_base` there IS Seed
  0x1002fcb5), seen and pinned at SIMMISC+0x1b257.

85 distinct seed sites fired across all runs. In 60 days (run 3b, both games): 82 sites, the same call count per site in
both games. Table with enclosing functions: `seed_sites_run3b.txt` (`sitemap.py`). Most sites seed once at load on the
game thread. The monthly ones (12 calls per year: SIMADV advisors, SIMMISC neighbour deals 0x1001701e (72 per year),
finance graph 0x100285bb) run on the sim thread.

Not pinned:
- **CRT `rand()`**. Its state is per thread. Sim-thread callers measured in run 3e: SIMRCI+0x33dac (65,535 calls per
  pass), SIMECO+0xaf61, SIMSERV+0x8329, SimTransit+0x8607. Game thread: SIMSPR only (+0x14fe7, +0x1524d, +0x3e1fb,
  +0x3e419). Audio thread: AUDIO+0xd9a9, +0xda35. Runs 2 and M2' are identical without touching it, so in day mode the
  sim thread's rand sequence is reproducible.
- The time imports themselves (timeGetTime, QPC, `time`, `_ftime`): the clock needs real time, and none of the
  identical runs needed them pinned.
- Mods: no mod seeds an RNG of its own (`srand`/clock seeds: none in `re/harness/src/sc3*.c`).

## Finding 1: petitioner ticker id (run 2b, 365 days, 1 byte)

Section `206c6e7c:02619041` = Petitioner Manager (SIMADV GZCLSID 0x02619041, `SIMADV.md` table row 8). Parsed with the
writer's layout (`cISC3CityLayer::Save` SIMADV 0x1001e98d → `FUN_1002427b` → per petition `FUN_10024430`: u32 +0, +4,
+8, +0xc, u8 +0x10..+0x12, flags byte, item list). The last queue entry (petition id 0x12f) holds field +8 = **0x12 in A,
0x13 in B**.
- Field +8 is set when the petition is queued: `param_1[2] = FUN_10023cae(...)` [CONFIRMED @ SIMADV 0x10022fd2]. That
  call sends message 0x82684130 to the newscast and returns the ticker message id the newscast wrote back.
- The id comes from `cGZWinTextTicker::GetNewMessageID`, one counter at ticker+0xf8, `++` and return
  [CONFIRMED @ SC3U 0x00444b7c]. The same counter numbers every ticker message: `cSC3Newscast::AddNewscastMessage`
  0x00421c9c, `AddCheatCodeMessageByID` 0x004218b0, `cGZWinTextTicker::AddMessage` 0x00444768 / 0x004447f3, and the
  filler messages `cSC3Newscast::CreateRandomMessage` 0x00422c4e, which `GetNextMessage` 0x00421e2b calls when the
  ticker runs out [CONFIRMED, call sites in the export].
- So the saved petition carries a UI counter that the game thread advances on its own schedule. Runtime: all 6 ticker
  ids in 60 days came from the game thread at SC3U+0x21cfd (inside 0x00421c9c), the same in both games (run 3b report).
- Runtime (`run2c_pin_365_ticker`, 365 days, id trace): 20 ids per game. 13 of them come from SC3U+0x22d4d, inside
  `CreateRandomMessage`, on the game thread, and that function's cRZRandom site SC3U+0x22c84 seeded 13 times in each
  game. The rest come from SC3U+0x21cfd (inside 0x00421c9c), 5 on the game thread and 2 on the sim thread. The filler
  ids land on **different game days** in the two games (id 10 at day +177 in A and +175 in B, id 15 at +262 and +263,
  ids 16 and 17 one day apart too). So the counter's value at a given game day depends on real time. In run 2c both
  games had made the same number of fillers when the petition was queued, so its id matched. In run 2b they had not.
- Effect on play: none found. The value is the handle of the ticker item.

## Finding 2: disaster layer field never initialised (runs 3, 3b, M2', 3 bytes or fewer)

Section `206c6e7c:21f6abca` = the SC3DisasterLayer manager's own record (`SIMDSTR_CLUSTER2.md`). Saved offset +0x14
differs (run 3: A `0x6d6d6977` = ASCII "wimm", B 0x42; run M2' A 0x4ba, B 0).
- Save `0x10008de8` (cISC3CityLayer slot 0x28, vtable 0x10032558, `edi` = obj+4) writes, in order: [edi+0xb0],
  [edi+0xa4], bool [edi+0xa0], **[edi+0xb4] = obj+0xb8**, bool [edi+0x54] [CONFIRMED @ 0x10008e7c..0x10008edd].
- Load = `Init(cISC3City*, cIGZDBSegment*)`, slot 0x1c of the same vtable = `0x100089c3`. It reads the third and fourth
  values into **byte [edi+0xd0] and [edi+0xd4]**, not into [edi+0xa0] / [edi+0xb4] [CONFIRMED @ 0x10008a79, 0x10008a83].
- The ctor `sc3_dstr_layer_ctor` 0x10007978 zeroes obj+0xb0, +0xb4, +0xbc and **skips obj+0xb8** [CONFIRMED @
  0x10007a4a..0x10007a56].
- Writers of obj+0xb8: `FUN_100076a2` (disaster mode starts: = argument), `FUN_100082b1` (+1 while mode flag +0xa4 is
  set), `FUN_1000837a` (mode ends: = 0).
- Runtime proof, same run: the value read right after the ctor equals the saved value. M2' A: ctor 0x4ba, saved 0x04ba.
  Run 2c B: ctor 0x2c26, saved 0x2c26 (365 days, no disaster). Run 2c A: ctor 0, saved 0. The ctor runs twice per
  load, and the second object is the one saved in all three. (Run 3c, which aborted before its save, also read
  0x6d6d6977 at ctor time, the value run 3 A saved. That is a match across runs only.)
- So obj+0xb8 is heap garbage unless a disaster mode ran since load, and a load never restores it. This is a stock save
  and load mismatch, not a multiplayer issue. A lockstep build either zeroes obj+0xb8 after the ctor or leaves this
  field out of the desync hash.

## Finding 3: an earthquake breaks determinism (runs 3d to 3h)

Every earthquake twin run differs (25 to 26 sections, 338 to 396 KB): zone layer, occupants, grids, the disaster
records. The Earthquake message is `{0x6373D4E2, 0x42963812, 0, 0}` [CONFIRMED @ SC3U 0x0041203a]. It was posted from
the game thread at day +10 while the clock was held (pause count +1 inside `tick_day`'s onLeave), then the clock was
released 1.5 s later. The Fire message (`0x621CDA33`, 0x00411ed8) started a disaster that ended without lasting
damage, so runs 3 and 3b test less than the earthquake does.

What is proven:
- The command is handled on the **game thread** (backtrace: SIMDSTR+0x822a ← GZServiceD dispatch). After that, the
  disaster instances change on the **sim thread** (SIMCITY thread loop `FUN_100014dc` → `sc3_simthread_run_command`
  0x10001675 → SIMDSTR 0x10009989).
- The sim is a command queue that runs **behind the clock**: the clock queues one command 5 per day and one command 3
  per tier-1 (minute) tick, and the sim thread runs them in order. `FUN_1000155b` pauses the clock (city vt+0x22c,
  clock_pause from SIMCITY+0x59e7) when 4 or more commands wait, or a second counter (+0x18 vt+0x34) reaches 0x1f5, and
  queues command 0, which resumes it (`FUN_1000165f` → vt+0x230, clock_resume from +0x5a33) [CONFIRMED @ 0x1000155b,
  0x1000165f, backtraces]. Command 0 ran 40 times in A and 33 in B in run 3f: this throttle is paced by real time.
- During a disaster the clock runs in minute mode (tier-1 ticks with the 50 ms floor, `MULTIPLAYER_PLAN.md` 1.2). The
  day counter stayed at +10 for 37 s to 200 s of wall time.
- **Not the seeds** (all pinned), and **not the injection racing the sim queue**: run 3g posted only after the queue
  was empty (`(*(sched+0x14))->vt+0x70` = 0) and no command was running, in both games. It still differs.
- In run 3g the non-throttle command sequences match for the first 400 commands and the disaster-instance events
  match for the first 121. At event 122, in the same minute tick in both games, the earthquake instance (vtable
  SIMDSTR+0x322c8) ends after a different number of child fire instances: cost 28,573 in A, 28,613 in B.
- The earthquake state machine `sc3_dstr_disaster_tick_fsm` 0x100029fe is identical in both games: 4 calls, phases
  4, 5, 5, 6, the first on the game thread from SIMDSTR+0x263b, the rest on the sim thread from +0x9989 (run 3h). It
  counts its own ticks (+0x28b4), and nothing in SIMDSTR game code uses a cRZTimer.
- The CRT-rand shuffle `sc3_dstr_shuffle_tile_buffer` 0x1001b95d (called by `sc3_dstr_select_target_buildings`
  0x10019cf6) was a suspect, but it never ran in the earthquake (0 calls, run 3e).

Not proven [UNCERTAIN]: what makes the damage of the earthquake's fires differ. Candidates, each with the experiment
that would settle it:
- (a) work the disaster sends to the game thread (building removal or fire messages handled in the frame loop) mixing
  with sim-thread passes on timing. Experiment: log every message the disaster code posts and the thread that handles
  it, around event 122.
- (b) the city lock taken and released by the throttle (vt+0x22c / vt+0x230) flushing deferred work at a point set by
  real time. Experiment: log what vt+0x230 runs, and run with the throttle thresholds raised so it never fires.
- (c) CRT `rand` on the sim thread reached in a different order once (a) or (b) moves work. Experiment: number the
  sim-thread rand calls and compare the two streams up to event 122.

## Finding 4: mods, sc3perf threaded traffic (M2 vs M2')

With the shipped `perf.ini` (`traffic_mt=8`, `traffic_mt_smooth=1`; log: "TRAFFIC_MT> monthly building trips queued
and routed on 8 workers", "8 worker threads, background queue (TRAFFIC_SMOOTH)"), pinned seeds still give 18
differing sections. With `SC3PERF_TRAFFIC_MT=0` (no TRAFFIC_MT line in either game's per-game `sc3perf.log`) two
pinned runs differ only in finding 2's field. So in 60 days **the threaded trip routing is the whole cause of the mod
divergence**, as the plan expected. Not fixed, per the brief. No other mod showed a source.

Mods run 3 (disasters) was not run: the stock earthquake already differs, so a mods run 3 could not separate a mod
cause from finding 3.

## What this means for options D and E

**E (lockstep)**: possible on one PC for the normal sim, which was the open question. The proven requirements:
1. Hook the 21 `cRZRandom::Seed` copies and derive each seed from a session seed + call site + per-site count (the
   twin.js rule). That is enough. The ~170 construction sites need no separate patching.
2. Session rule: sc3perf `traffic_mt=0`.
3. The desync hash leaves out the petition ticker id (finding 1) and the disaster layer obj+0xb8 (finding 2), or the
   mod makes them deterministic (zero obj+0xb8 after the ctor; give petitions ids from their own counter).
4. Apply player commands with the clock held **and** the sim queue drained (the `drain` rule in twin.js): the sim runs
   behind the clock, so a held clock alone does not mean the sim has caught up.
5. **Disasters are the open risk.** Until finding 3's cause is found and patched, a lockstep v1 must turn off random
   disasters, make player disasters host-only, and resync from the host's save after each one (option D's path).
Still unproven for E: E2 (two different PCs: x87 results, CPU vendor) and E3 (the same tool commands on both).

**D (loose co-op + resync)**: without seed pinning, peers drift quickly. After 60 days, 18 sections differ, including
which buildings grew. A D build should still pin seeds (cheap, same hook). Peers then stay identical between disasters,
so a resync is needed only after a disaster or on a hash mismatch, not on a timer.

## Reproduce

```
pwsh re/scripts/build_mod.ps1 -Mod sc3winonly -Src re/harness/src -Out dev/<name>/inst     # once, for -Stock games
test-slot bash -c 'py -3.12 re/tools/mpe1/twin.py --tree dev/<name>/tree --inst dev/<name>/inst \
    --city "Frankfurt, Germany.sc3" --out verify/<name>/run2 --days 60 --disasters 0 --pin'
py -3.12 re/tools/mpe1/cmpsec.py verify/<name>/run2/A/twin.sc3 verify/<name>/run2/B/twin.sc3
#   --mods (all mods, inst needs perf.ini), --env SC3PERF_TRAFFIC_MT=0, --fire-day 10 --disaster-id 0x42963812,
#   --drain (post the event only on an empty sim queue), --trace (rand / time callers, sim commands, quake FSM)
```

Notes for the next user of the harness:
- Frida spawn plus attach before the first sim DLL, and NativeFunctions with `exceptions: 'propagate'`. No deadlock in
  33 game launches, including attaches made before the game unpaused.
- A detach from a mods game hung once after the save. The driver now kills its PID first.
- Each run writes `A/`, `B/`: `agent.log`, `report.json` (seed sites, ticker ids, disaster events, traces), `twin.sc3`,
  `cmp.json` at the run root.
