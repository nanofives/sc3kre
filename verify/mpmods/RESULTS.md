# mpmods: determinism with the mods on (round 2026-12-03, multiplayer)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpmods. Harness: re/tools/mpe1/twin.py + twin.js (E1), batch
driver re/tools/mpmods/permod.sh. Every twin run: two games spawned by Frida from one save, all 21 `cRZRandom::Seed`
copies pinned, `--fix-b8` (E1 finding 2), disasters off, speed 3, windowed, under the test slot, only spawned PIDs killed.
Saves compared byte for byte and section by section (re/tools/mpe1/cmpsec.py). Mods from the dev\mpmods build of main
c9d7ad60 plus the changes below, shipped `perf.ini`.

## Verdict

- **With `SC3MODS_LOCKSTEP=1` every mod together is deterministic**: Frankfurt byte-identical at +60, +180 and +365
  (r5), Europolis 1024 byte-identical at +30, +60 and +90 (big8). Without it two things diverge: sc3perf's threaded
  traffic (every map) and sc3bigcity's clock-seeded orders (maps over 256).
- **Each mod alone with its default switches** (Frankfurt, +60 / +365): all identical at +60. At +365 eight are
  identical or differ only in the stock petition ticker byte (E1 finding 1), and sc3perf alone differs in 18 sections
  (threaded traffic).
- **sc3perf traffic can be made deterministic without going back to one thread**: TRAFFIC_DET (fixed batches, per-trip
  seed, writes merged in queue order) keeps the 8 workers. Timing window 2026-12-04, quiet PC, Europolis 1024, main's
  sc3perf.dll: inside one game TRAFFIC_DET runs as fast as synchronous threaded routing (122.3 against 122.4 game days
  per 100 s in bench_ab, 117.9 against 115.9 in bench3), serial routing is 96.0 / 98.2. Against the shipped
  TRAFFIC_SMOOTH, game against game: 118.4 against 131.1 days per 100 s (two games each), TRAFFIC_DET is 9.7% slower.
- **The "Save fault" seen in lockstep runs was the harness**: the game's Save called from JavaScript inside a Frida
  hook. Native saves of the same games never failed (as1: 6 of 6; big8 / r5 / big9: 20 of 20).
- **A real bug found on the way**: sc3simrun LOTGROW refused every non-square growable on a PC up 24.9 to 49.7 days
  (fixed, LGTICK).

## 1. Each mod alone and all together (Frankfurt, shipped switches)

Mods not under test are absent; a single mod runs with `sc3winonly.dll` (windowed control) except sc3resize.
"ticker" = only section 206c6e7c:02619041 +0x3fb differs (petition ticker id, stock, E1 finding 1).

| run | mods | +60 | +365 |
|---|---|---|---|
| r1/stock | sc3winonly only | identical | identical |
| r1/resize | sc3resize | identical (= stock a58b5fc0) | ticker |
| r1/bigcity | sc3bigcity | identical (= stock) | identical |
| r1/overscroll | sc3overscroll | identical (= stock) | ticker |
| r1/simrun | sc3simrun | identical (own hash 163decfe) | ticker |
| r1/perf | sc3perf, shipped perf.ini (traffic_mt 8, smooth) | **17 sections differ** | **18 sections differ** |
| r1/netmod | sc3netmod | identical (own hash ffca0f19) | ticker |
| r1/undo | sc3undo | identical (= stock) | identical |
| r1/autosave | sc3autosave | identical (= stock) | ticker |
| r1/landfill | sc3landfill | identical (= stock) | identical |
| r1/dataview | sc3dataview | identical (= stock) | identical |
| r1/restore | sc3restore | identical (= stock) | ticker |
| r1/all | all 11, shipped | **17 sections** | **17 sections** |
| r1/all_mt0 | all 11, SC3PERF_TRAFFIC_MT=0 | identical | identical |
| det1/perf_det | sc3perf, SC3PERF_TRAFFIC_DET=1 | identical | identical |

On Frankfurt eight mods do not change the sim at all (their saves equal stock apart from the ticker byte); sc3simrun,
sc3netmod and sc3perf change it (own hashes), the first two deterministically. The ticker byte depends on real time in
stock (filler news messages on the game thread) and is left to stream mphash.

## 2. Lockstep runs (`SC3MODS_LOCKSTEP=1`, all mods, native drained saves)

| run | city | stops | result |
|---|---|---|---|
| r5 | Frankfurt | +60, +180, +365 | identical (339e4a1e, 3bb63332, 87538d1b), ticker equal too |
| big8 | Europolis 1024 | +30, +60, +90 | identical (fe1bfa33, b02f5ae4, bbb02190) |
| big9/big_mt0 | Europolis 1024, traffic_mt=0, no lockstep | +30, +90 | **8 / 21 sections differ** (zone layer 2 MB at +30) |
| big9/big_mt0_bigfix | same + SC3BIGCITY_LOCKSTEP=1 | +30, +90 | identical |
| r2s/save_one_mt0 | Frankfurt, all mods, mt 0, game A saves once more at +30 | +60, +365 | identical at +60 (= all_mt0), ticker at +365 |

The +60 Frankfurt lockstep save is the same file in det1, r3, r4 and r5 (339e4a1e), and the 1024 +30 save is the same
in big, big2 and big8 (fe1bfa33): the results repeat across runs, not only between the two games of a run.

## 3. sc3perf traffic: why it diverged and TRAFFIC_DET

Threaded routing (`traffic_mt=8`) had four inputs set by thread timing:
1. routing reads the congestion grids (SimTransit `sc3_transit_select_next_cell` 0x1000755e reads layer +0x6c / +0x74)
   while other workers deposit into them;
2. the deposits saturate (FUN_10006edd clamps to [0, TrafficMaxDensity]) and the result bits set and clear
   (FUN_10006a72), so the final grids depend on deposit order;
3. every trip draws CRT `rand()` (cell scan start `sc3_cellmap_init_rect_scan_order` 0x10008485 and its shuffle
   0x1000a815), and msvcrt keeps one rand state per thread;
4. batch ends: a flush 500 ms after the first queued trip (wall clock), and TRAFFIC_SMOOTH routes while the sim runs.

TRAFFIC_DET (`traffic_det=1`, `SC3PERF_TRAFFIC_DET=1`, on with `SC3MODS_LOCKSTEP=1`): synchronous batches only (no
smooth, no async, no 500 ms flush: a batch ends at 4096 trips or at a sim-thread flush point); per trip on the worker:
msvcrt `srand(fnv1a(batch number since the layer appeared, index))`, counters started at 0, congestion and result writes
logged instead of written. The sim thread then applies every trip's writes and counters in queue order. Other mods'
writes inside a trip go through the export `sc3perf_det_defer` (sc3netmod AVDEPOSIT uses it). The routes are the same in
every game; they are not the serial ones (a trip does not see the congestion of earlier trips in its batch, the serial
rand stream is not reproduced). Merge cost: about 1 ms per 1000 trips (bench1).

Earlier speed runs (one game, sc3perf `traffic_det_alt=30` A/B windows, Europolis 1024, PC at 85-100% CPU from other
sessions, so indicative only):

| bench | mode | windows | game days per 100 s | routing ms per trip |
|---|---|---|---|---|
| bench1 | synchronous TRAFFIC_MT | 6 | 90.3 | 0.064 |
| bench1 | TRAFFIC_DET | 6 | 84.6 | 0.058 |
| bench2 (stopped early) | synchronous / TRAFFIC_DET / serial | 2 / 1 / 2 | 80.4 / 66.1 / 44.3 | |

The shipped TRAFFIC_SMOOTH mode cannot be switched inside one game; PERFORMANCE.md Finding 24 measured it at 849-853
against 754 game days per 10 min for synchronous batches.

### 3a. Timing window (2026-12-04, LIVING-PC 5800X, quiet PC, one game at a time)

Build: sc3perf.dll and every other mod DLL copied from `dev/mpbuild2/inst` (current main, mpmods merged), main's
`sc3mods.dll` loader, shipped `perf.ini` (traffic_mt 8, smooth on). Europolis 1024, pinned seeds, `--fix-b8`, disasters
off, speed 3, `SC3AUTOSAVE_SECONDS=100000` (no autosave pause inside a measurement). Days are from twin.js's DAY lines.

**In one game, 3-way** (`SC3PERF_TRAFFIC_DET_ALT=30`, `SC3PERF_TRAFFIC_DET_ALT_SERIAL=1`: the mode changes every 30 s at a
batch boundary, in the order DET / serial / sync). Windows 2-10 (window 1 holds the load; from window 11 on the sim had
stopped, see the +367 stall below), so 3 windows per mode per game:

| game | mode | game days per 100 s | routing ms per trip | sim thread waited, ms per 1000 trips | merge, ms per 1000 trips |
|---|---|---|---|---|---|
| bench_ab | synchronous TRAFFIC_MT | 122.4 | 0.0405 | 40.4 | |
| bench_ab | TRAFFIC_DET | 122.3 | 0.0371 | 36.5 | 0.48 |
| bench_ab | serial (traffic_mt off) | 96.0 (108.7 without window 2) | | | |
| bench3 | synchronous TRAFFIC_MT | 115.9 | 0.0487 | 48.5 | |
| bench3 | TRAFFIC_DET | 117.9 | 0.0436 | 43.1 | 0.43 |
| bench3 | serial (traffic_mt off) | 98.2 (110.2 without window 2) | | | |

Window 2 is always a serial window and is the slowest window of every mode position (21-23 days against 30-39), so the
serial figure is given with and without it.

**Whole games, shipped smooth against TRAFFIC_DET** (smooth cannot switch inside a game; days +30 to +300, games run
alternately, `detalt_summary.py --rate`):

| game | mode | game days per 100 s | +300 save |
|---|---|---|---|
| smooth2 | shipped TRAFFIC_SMOOTH | 129.6 | ok |
| smooth3 | shipped TRAFFIC_SMOOTH | 132.6 | ok |
| det1 | TRAFFIC_DET (`SC3PERF_TRAFFIC_DET=1`) | 119.6 | ok |
| det2 | TRAFFIC_DET | 117.1 | ok |

Mean 131.1 smooth against 118.4 TRAFFIC_DET: the lockstep traffic costs 9.7% of game speed against the shipped mode on
this map, and nothing against synchronous threaded batches. smooth1 is not counted: twin.js logged no DAY line in it and
missed its +300 stop (the game ran on to +368), so it was rerun as smooth3.

CPU load (Win32_Processor LoadPercentage, one sample before the game starts and one after it exits, SC3U count 0 at every
sample, so the figure is the rest of the PC): bench3 1% at start (14% and 3% mid-run with the bench game running),
bench_ab 6% / 8%, smooth1 20% / 24%, det1 25% / 63%, smooth2 5% / 5%, det2 7% / 5%, smooth3 6% / 4%. det1 ended with
other load on the PC; its rate is within 2.5 days of det2.

**+367 stall (closed 2026-12-04, verify/mpstall/RESULTS.md: the stock "fired for debt" dialog; Europolis 1024 ends its first year at about -3.3 million, use `Europolis 1024 funded.sc3` from re/tools/mpstall/city_funds.py to run past a year):** every timing game that ran past a year (bench3, bench_ab, smooth1) stopped
advancing at day +367 / +368 (from d0 2488070) with the twin.js pause count at 3 and the game still drawing at 60 fps,
until the 3000 s timeout. Lockstep runs past +365 on Frankfurt (r5) did not show it. A 1024 run that needs more than a
year should look at what holds the pause there first.

## 3b. The Save fault (closed: harness)

In lockstep runs with all mods the game's Save, called by twin.js, failed with Frida "system error" at big B +90, big2
A +60, big5 B +60, big6 A +30 and B +90 (Europolis 1024) and det1 A +365 (Frankfurt). After a failed save the game
stayed paused (pause count 2), as sc3autosave's FAULTFIX notes describe for a save that unwinds half way. sc3perf EXCLOG (first vectored handler,
`SC3PERF_EXCLOG=1`) saw no exception at those moments, and an OutputDebugString suspect was ruled out (big6 with ODS a
no-op still failed). A 1024 lockstep game saved by sc3autosave from its own window message, with `__except` logging any
code, saved 6 of 6 times cleanly (as1). twin.js now saves through a new sc3autosave export (`sc3autosave_save_path` /
`sc3autosave_save_state`, the save runs from the game's own message loop) once the sim queue is empty: 20 of 20 saves
clean since (big8 6, r5 6, big9 8). Also found: a save taken 2 s after the clock stop can catch one game mid-command (r4: +180
differed in 11 sections, +365 equal again); saves now wait for an empty queue and an idle sim thread.

## 4. Run-time state per mod that could differ between two games (static audit, file:line in re/harness/src)

Labels: **S** can change the saved sim with no player input, through time / threads / frames. **P** changes the sim only
through a player action (deterministic once the action is a replayed command). **D** changes the sim on the sim thread
with no time or thread input (deterministic; peers need the same config and data files). **?** open, with what is
missing. UI / draw / log-only features are listed after the table.

| mod | feature (switch, default) | input that can differ | verdict | lockstep handling |
|---|---|---|---|---|
| sc3perf | TRAFFIC_MT (`traffic_mt` 8, smooth 1) | trips route on 8 workers: congestion read while others write (SimTransit 0x1000755e reads +0x6c/+0x74), saturating deposits in thread order (FUN_10006edd), CRT rand per thread (0x10008485, shuffle 0x1000a815), 500 ms wall-clock flush, smooth mode routes while the sim runs | **S**, measured (r1 perf / all) | **fixed: TRAFFIC_DET** (`traffic_det=1`, on with SC3MODS_LOCKSTEP=1) |
| sc3perf | SIMCLOCK (`clock_ms` 50) | patches only the clock check period (SIMCITY 0x10009d99 `push 1000`); days per callback follow real time in stock too | S inherited from stock | the turn engine (mpstep) drives days; all twin runs ran with 50 |
| sc3perf | LOTBIG (`lot_big` 1) | an attrib with prop 0x5A3C0066 read before the SIMSPR patch keeps prop 0x66 (sc3perf_lotbig.c:57-61) | ? | its log line ("read before the SIMSPR placeholders were patched") appeared in none of the games run here |
| sc3perf | fast_ceil, fast_ftol, transit_clear, list_count, list_find, refcount family | replacements, no time/thread input; fast_ceil bit-exact except the sign of zero, which goes straight to ftol | D | none needed |
| sc3simrun | LOTGROW (on) | `lg_lotrect_on` compared GetTickCount with `g_lg_lr_next = 0` signed: on a PC up 24.9 to 49.7 days the check never ran and every non-square member was refused, on that PC only (sc3simrun_lotgrow.c:88-94); first check before LOTRECT is in = 10 s wall-clock refusal window | **S** (cross-PC) | **fixed: LGTICK** (always, SC3SIMRUN_LGTICK=0 = old code); no 10 s window under SC3MODS_LOCKSTEP=1 |
| sc3simrun | MODTRAIN (on, 1960) | no RNG of its own; the pick is stock `RandomUint32Uniform` in CreateATrain over a 4-entry table; game-thread street agents | ? | street agents (game thread, frame-driven in stock too) showed no effect on the save in any run |
| sc3simrun | street group (FREEZE, ANIMATE, STRIPS, TICKSTRIP, CARMARGIN, HWYSPEED, SIRENS) | camera frames, 300 ms GetTickCount window, game thread | ? same as stock street sim | same |
| sc3simrun | CHURN, LVWRAP, SANDBOX/GENTLE (off), run_while_scrolling | none; same RNG draws as stock | D / P | none |
| sc3simrun | NOPAUSE (off), RESUME / SPEED (env only, off) | posts pause / speed from a mod thread | P / test only | lockstep sends pause / speed as session commands |
| sc3bigcity | TRAVERSE (on, maps > 256) | pass start offset = GetTickCount (sc3bigcity.c:1180) | **S** on 512-1024, measured (big9) | **fixed: LOCKSTEP** (pass counter) |
| sc3bigcity | ECOCURSOR (on, cursors > 256) | `g_eco_rng ^= GetTickCount()` before the shuffle (sc3bigcity.c:1412) | **S** on 512-1024, measured with TRAVERSE (big9) | **fixed: LOCKSTEP** (xorshift state alone) |
| sc3bigcity | DSTR256, GRIDCAP, QFS24, vertical clamp | patched once at startup | D | none |
| sc3netmod | AVFLOW class sweep (AVFIRST / AVSTART / AVDEPOSIT on) | after an edit pass the grid is re-read 16 rows per posted message (sc3netmod_avflow.c, avf_sweep_step) while trips read it | **S** after any network edit | **fixed: AVFSYNC** (whole grid in the edit pass under SC3MODS_LOCKSTEP=1, or SC3NETMOD_AVF_SYNC=1) |
| sc3netmod | AVDEPOSIT carry (on) | per-cell remainder by CAS from sc3perf's workers | **S** with traffic_mt | **fixed: AVDET** (deferred through sc3perf_det_defer to the DET merge; SC3NETMOD_AVDET=0 = never) |
| sc3netmod | road blocks (RBT, DAV, AVX, BV, DBV, HWY..., AVL, AVP) | no tick or RNG; run inside the stock retile, on player drags and on stock retile messages | P / ? | the stock retile timing is the stock's; the twin runs with no input stayed identical |
| sc3netmod | RBT load pass | posted to the game window after load | ? | the twin runs start the clock 8 s after load; a lockstep start must do the same (wait for the load pass) |
| sc3netmod | LANEDENSITY, RAMPFIRST, AVFIRST, BVCOST rules | per-trip TLS state, no time input | D | none |
| sc3netmod | STYLEPICK, HWASK, TMPL | no RNG | P | record (set, mix) / the answer / (template, rotation, cell) |
| sc3resize | LMBUFF (on) | retype at load once the attrib cache count holds 3 polls of 100 ms (sc3resize_lmbuff.c:383-396); a cache that grows after that leaves later landmarks stock on that PC | ? load-time | measured: 103 retyped in every game logged; a session handshake should compare the count |
| sc3resize | WEATHER (`[weather] rain=0`, off) | with rain=1: SetWeather 3000 ms after a new weather layer, GetTickCount, game thread | ? (off by default) | keep it off in a lockstep session |
| sc3resize | ROTPLACE, RELOCATE, PLOPOVER, ROADOVER, ZONEDEMO / ZONE12, CIVVAR / CIVDLG / CIVSTYLE / REWARDLOOK, RESTORE / REBUILD, LANDFILL empty, SALTFIX recalc, CHEATFIX, FORESTTOOL, TERRPANEL, SPMIX | no RNG (civic looks: the row the player picks, or a per-process cycle counter with CIVDLG off) | P | the command records the result (rotation 0..3, exemplar key, cells), not the key press |
| sc3resize | PAUSEKEY / SPEEDKEYS, NATWORLD reload pause, CIVDLG modal pause | local pause depth | P | pause / speed as explicit session commands |
| sc3resize | NEWREWARD, LMLOCK (off) | none; sim thread | D | same bldimport / lmlock rules on every peer |
| sc3autosave | autosave (on, 5 min) | **wall-clock interval** (sc3autosave.c:874-876); the save holds the sim (city vt+0x21c) and runs the stock Save | D, measured | a save in one game only leaves its sim unchanged (r2s), and sc3autosave's saves of a 1024 lockstep game were 6 of 6 clean (as1) |
| sc3undo | undo (on) | records only while paused; replay writes occupants, zones, terrain, grids, money | P | undo / redo as commands |
| sc3landfill | EMPTY (on) | queued, applied at the next landfill UpdateCell on the sim thread | P | record (x, z) and the tick |
| sc3landfill | router, LFSTALL heal, relabel | none, sim thread | D | pendings are not saved: a resync reloads on both peers |
| sc3restore | restore / rebuild | none; rebuild keys from the per-PC `restore_keys.ini` | P | record (x0, z0, type, max_cost); same key file on peers |
| sc3dataview, sc3overscroll | all | UI thread, camera | U | overscroll's edge push posts synthetic mouse moves: record the tool's cells, not mouse events |

Config that must be the same on every peer: env switches, `sc3mods.ini [env]/[mods]`, `perf.ini`, `sc3resize.ini`
(`[buildings]`, `[lmlock]`, `[weather]`), the bldimport ini files, `restore_keys.ini`, the netmod overlay SYS.PAK and
packages. Every mod arms its patches from a polling thread (`Sleep` loops) as modules map: a lockstep session should
start its clock only after load (the twin runs wait 8 s).

U only: sc3resize HUD / dialog / text / zoom / camera / Ver datos / graphs / station warnings / hints / bars /
picker / mods page; sc3perf overlay, fps cap, sysmem, profiler, busy, sprites, ANIMROT, LOTRECT draw; sc3simrun logs;
sc3bigcity SPRJOURNAL and windowed patches; sc3netmod PTIME / stats; sc3dataview layers; sc3overscroll camera;
sc3autosave indicator.

## 5. What changed, and behind which switch

| file | block | switch | effect |
|---|---|---|---|
| re/harness/src/sc3perf.c | TRAFFIC_DET | `traffic_det=1` / `SC3PERF_TRAFFIC_DET=1`, on with `SC3MODS_LOCKSTEP=1`; default off | section 3 |
| re/harness/src/sc3perf.c | `sc3perf_det_defer` export | (with TRAFFIC_DET) | another mod's write inside a trip runs at the merge, in order |
| re/harness/src/sc3perf.c | DETALT | `traffic_det_alt=N`, `traffic_det_alt_serial=1`; default off | in-game A/B of synchronous / TRAFFIC_DET / serial every N s, `DETALT>` log lines |
| re/harness/src/sc3perf.c | EXCLOG | `SC3PERF_EXCLOG=1`; default off | diagnostic: each distinct exception logged twice with module+offset |
| re/harness/src/sc3netmod_avflow.c | AVDET | on under TRAFFIC_DET; `SC3NETMOD_AVDET=0` = never | the AVDEPOSIT per-cell remainder (CAS on workers) is updated at the merge |
| re/harness/src/sc3netmod_avflow.c | AVFSYNC | `SC3MODS_LOCKSTEP=1` or `SC3NETMOD_AVF_SYNC=1` | the avenue class grid is re-read whole in the edit pass instead of 16 rows per window message |
| re/harness/src/sc3bigcity.c | LOCKSTEP | `SC3MODS_LOCKSTEP=1` or `SC3BIGCITY_LOCKSTEP=1` (`=0` keeps the clock) | TRAVERSE pass start from a pass counter, ECOCURSOR shuffle without GetTickCount |
| re/harness/src/sc3simrun_lotgrow.c | LGTICK | always on; `SC3SIMRUN_LGTICK=0` = old code | fixes the uptime bug; no 10 s wall-clock retry under `SC3MODS_LOCKSTEP=1` |
| re/harness/src/sc3autosave.c | SAVEPATH | exports only, nothing changes unless called | `sc3autosave_save_path(path)` / `sc3autosave_save_state()`: a save to a path from the game's own message loop |
| re/tools/mpe1/twin.py | | | per-game SC3RESIZE_LOG / SC3SIMRUN_LOG, `--extra-save G:day` |
| re/tools/mpe1/twin.js | | `cfg.saveDrain`, `cfg.saveInHook`, `cfg.keepOds` | saves on a drained queue through SAVEPATH when sc3autosave is loaded; save step names in errors; ODS no-op |
| re/tools/mpmods/permod.sh | | | batch driver: one config per twin run, own copy of the city per run |
| re/tools/mpmods/detalt_summary.py | | | DETALT window table, game days from twin's DAY lines |

**Behaviour changed without the owner asking:** LGTICK only (a player-visible bug, see section 4). Everything else is
off unless `SC3MODS_LOCKSTEP=1` or its own switch is set. With `SC3MODS_LOCKSTEP=1` sc3perf routes in synchronous batches
(no TRAFFIC_SMOOTH), which is slower than the shipped default (section 3).

## 6. What a lockstep session still needs (from this stream)

- Every peer: `SC3MODS_LOCKSTEP=1`, the same mod builds, the same `perf.ini`, `sc3mods.ini`, `sc3resize.ini`, bldimport
  files, `restore_keys.ini`, netmod overlay and packages. Fresh game processes loading the same save (TRAVERSE's pass
  counter and ECOCURSOR's xorshift state count from process start).
- Start the clock only after load and the netmod RBT load pass; apply commands and save on a held clock with an empty
  sim queue (E1 rule, now also for saves).
- Leave out or fix the petition ticker byte (stream mphash).
- Open, not fixed: LMBUFF retypes landmarks at load after a polling heuristic (the count, 103 in every game logged here,
  should be compared in the session handshake); WEATHER with `[weather] rain=1` calls SetWeather 3 s after a weather
  layer appears (off by default: keep it off); netmod retiles on stock retile messages run at the stock's timing.
- TRAFFIC_DET costs 9.7% game speed against the shipped TRAFFIC_SMOOTH on Europolis 1024 (section 3a); a faster
  deterministic mode would have to overlap routing with the sim at fixed sim points, not done.

## 7. Harness traps found

- All dev trees hard-link `Cities\*.sc3`, and the game opens the city with no sharing: with many games from several
  sessions a game can stay at the menu (r2, big A). permod.sh copies the city per run and waits 30 s (a game opening a
  freshly written copy failed once, r3 A).
- sc3perf's day counter reads 0 under twin.js (both hook tick_day): detalt_summary.py `--agent` takes days from twin's
  DAY lines.
- Frida 17 has no static `Module.findExportByName` (big7).
- sc3autosave writes `<city> (auto 5 min).sc3` into the tree's Cities during runs longer than 5 min.
- Europolis 1024 stops advancing at +367 (section 3a): the mayor is fired for debt (verify/mpstall). Keep 1024 runs at or under +360, or use a funded copy (`re/tools/mpstall/city_funds.py`).

## Reproduce

```
cd dev/<name>/wt
DAYS=60,180,365 bash re/tools/mpmods/permod.sh ../tree ../inst verify/<name>/r5 1 "all_lockstep:all:SC3MODS_LOCKSTEP=1"
CITY="Europolis 1024.sc3" DAYS=30,60,90 bash re/tools/mpmods/permod.sh ../tree ../inst verify/<name>/big 1 \
    "big_lockstep:all:SC3MODS_LOCKSTEP=1" "big_mt0:all:SC3PERF_TRAFFIC_MT=0" "big_mt0_bigfix:all:SC3PERF_TRAFFIC_MT=0,SC3BIGCITY_LOCKSTEP=1"
# one mod: "perf:sc3winonly.dll;sc3perf.dll"  (inst needs perf.ini and sc3winonly.dll)
# timing (one game at a time, quiet PC): bench_ab + smooth/det whole games, CPU noted in <out>/cpu.txt
bash re/tools/mpmods/timing.sh ../tree ../inst verify/<name>/timing
py -3.12 re/tools/mpmods/detalt_summary.py verify/<name>/timing/bench_ab/A/sc3perf.log --skip 1 --last 10     --agent verify/<name>/timing/bench_ab/A/agent.log
py -3.12 re/tools/mpmods/detalt_summary.py --rate verify/<name>/timing/{smooth,det}*/A/agent.log
# speed A/B in one game by hand:
test-slot py -3.12 re/tools/mpe1/twin.py --tree ../tree --inst ../inst --city <copy of Europolis 1024> --out verify/<name>/bench \
    --days 450 --games 1 --mods --pin --fix-b8 --disasters 0 --speed 3 --timeout 3000 \
    --env SC3PERF_TRAFFIC_DET_ALT=30 --env SC3PERF_TRAFFIC_DET_ALT_SERIAL=1
py -3.12 re/tools/mpmods/detalt_summary.py verify/<name>/bench/A/sc3perf.log --agent verify/<name>/bench/A/agent.log
```

Result folders (saves and logs gitignored): r1, det1, r2s, r4, r5, big2, big5, big6, big8, big9, as1, bench1, bench2, bench3, timing
(bench_ab, smooth1-3, det1-2).
