# mpquake: why earthquakes diverge, and the fix (round 2026-12-03)

Question (re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpquake): E1 finding 3, an earthquake makes pinned twin
games diverge (25-26 sections). Find the first divergent write, propose the smallest fix, prove it with the twin harness
(+60, two runs), then one twin run for the other disasters.

Setup as E1/E2: dev tree `dev\mpquake\tree`, stock game (`SC3MODS_LIST=sc3winonly.dll`), `Frankfurt, Germany.sc3`, two
games spawned by Frida 25 s apart, windowed, speed 3, `--pin --fix-b8 --drain`, disaster message `{0x6373D4E2, id, 0, 0}`
posted at day +10 on a held clock and a drained sim queue. Every batch under the test slot, at most two games of mine at
a time, only spawned PIDs killed. Saves (`*.sc3`) stay out of git.

## Verdict

**The earthquake diverges for two reasons, both fixed by one agent (re/tools/mpquake/fix.js). With it, the earthquake
twins are sim-identical: 8 of 8 games in four runs give the same sim sections at +12 and +60** (q13 A = B byte for
byte, q17 A = B byte for byte, q14 / q15: all sim sections equal, only the saved camera, a view record, differs in one
game). Fire and toxic cloud stay identical with the fix. Tornado, riot and UFO do not: they are moved by sprite /
street-sim actors animated on the game thread; for those I recommend the design's fallback (host-only + resync, see
the end of the disaster table). A third gap, unpinned static RNGs, is real but did not change any save here.

| # | cause | where | fix (Frida, this stream) | needed? |
|---|---|---|---|---|
| A | network retiles after a removal run on the GAME thread at a wall-time point | SIMGEOM 0x100134fb / 0x1001364f `MessagePost` 0x637C0DAB -> SIMNTWRK 0x10013afe, dispatched from the frame loop | fix.js: that message, posted off the game thread, goes through `MessageSend` (synchronous) | yes: q16 (B off) DIFFERENT |
| B | disaster instances tick in heap-address order | `std::set<instance*>` (insert FUN_10006d6e compares pointers), loops FUN_1000990e / FUN_100099a9 | fix.js: creation serial per instance, both loops walk in serial order | yes: q8 (A only) DIFFERENT |
| C | about 47 global `cRZRandom` objects in the sim DLLs are seeded by static initializers that run before the Seed hook exists, so they keep `Seed(-1)` = `timeGetTime()` | every `push -1 / mov ecx,G / call ctor / ret` initializer, e.g. SIMGEOM 0x1000428d -> 0x100308c0 | twin.js `pinStatics` (with `--pin`): re-seed G+0/G+4 per site | not for these saves: q17 (A + B, C off) IDENTICAL; kept as a cheap guard, the streams do differ |

## How each cause was found

Tools: `re/tools/mpquake/quake.js` (logs every draw of every module's `cRZRandom::RandomUint32Uniform`, both bodies, with
object, thread, caller and sim command index; the quake tile effect; fire starts; every occupant insert / remove with
thread, class and cell, plus backtraces; time imports on the sim command thread; streamed to `<game>/q_*.jsonl`),
`qcmp.py` (first divergent draw per RNG object between A and B), `simeq.py` (save compare with the camera record masked).

1. **Unpinned static RNGs (C, real but not what broke the saves: q17).** q4/q5: the SIMGEOM global RNG used by `sc3_building_query_occupant` 0x100048a1 gives a
   different value at its first 2-way draw during the city LOAD (q5 draw 10: A 1, B 0, same call site, arg 2). Its
   initializer `FUN_1000428d` = `push -1 / mov ecx,0x100308c0 / call 0x10016138 (cRZRandom ctor) / ret`. q5's seed-site
   list (67 sites) contains the exe's initializer (SC3U+0x73d6d, the exe is spawned suspended) but no DLL initializer:
   DLL static initializers run when the DLL initializes, before the module observer installs the Seed hook. Static `-1`
   initializers found by pattern at run time (q6 agent.log "SEED static"): AUDIO 1, SCENARIO 1, SIMADV 1, SIMBABLD 1,
   SIMCITY 1, SIMDIRT 4, SIMDSTR 2, SIMECO 1, SIMGEOM 2, SIMINIT 1, SIMMISC 1, SIMNTWRK 1, SIMRCI 1, SIMSERV 1, SIMSPR 3,
   SimTransit 1, SIMUI 1, SIMUTIL 2, simvariables 1, STRTSIM 19. The values found there before the re-seed were
   timeGetTime-sized (q6 report.json `staticPins`: 0x2d44da in A, 0x2da731 in B for SIMDSTR). With the re-seed the
   SIMGEOM RNG stays equal through load (q6: first diff moved from draw 10 to draw 2,170, a call-path difference after
   the quake).
2. **Network retile on the game thread (A).** q4: the first divergent draw of the disaster manager RNG (mgr+0x50) is draw 816,
   inside the phase-6 path pass `FUN_10003aa8`: both games draw the same values, but at cell (22,107) the tile effect
   `sc3_dstr_track_apply_tile_effect` 0x1000414f finds an occupant whose origin is that cell in B (draw at 0x100041ea) and
   not in A. So the occupant map differed. q7 (journal from load + backtraces): during the quake the game thread inserts
   and removes about 11,600 network occupants (A 11,566 / B 12,108 in q6), starting at the same moment as the phase-6
   pass (tier-1 tick 4 in A, 6 in B), from `sc3_ntwrk_commit_tile_changes` 0x100165d8 / `sc3_ntwrk_apply_tiling_rules`
   0x1001547b, called by `sc3_ntwrk_mgr_message_handler` 0x10013afe (msg 0x637C0DAB, rect packed in words 2-3) <
   GZServiceD+0x39d7 < +0x41bc < SC3U+0x5d9c5 (frame loop). The posts: SIMGEOM `sc3_geom_enum_region_bbox_notify`
   0x100134fb / `sc3_geom_region_enum_and_notify` 0x1001364f, `FUN_10018460()->vt+0x10` = `cIGZMessageServer::MessagePost`
   [CV], called on the sim thread when the quake removes occupants that touch networks. The game thread drains the queue
   whenever its frame loop runs, so the retiles land between the sim thread's reads at points set by wall time.
   With fix A: 509 messages delivered synchronously in each game, none posted (q8, q13, q14); q9: the disaster manager
   RNG stream and all 4,964 tile effects equal in both games.
3. **Instance tick order (B).** q9/q10 (fix A on): the fire layer RNG still parts at draw 168 with equal state; q10 logs every
   fire tick (cell, flammability, spread count): the first tick matches, the second is a different fire, (175,150) in A
   and (36,117) in B. The disaster layer keeps instances in two `std::set<cISC3DisasterInstance*>` (+0x14, +0x20): insert
   FUN_10006d6e descends with `*key < *(uint*)(node+0x10)` [CONFIRMED @ 0x10006d6e], key = the instance pointer
   (FUN_10007fc9 / FUN_10007e6e). The clock callbacks FUN_1000990e (set +0x20, instance vt+0x1c(1)) and FUN_100099a9
   (set +0x14, vt+0x1c(0)) walk the sets in order, so instances tick in heap-address order, which differs per process.
   The instances share RNGs (fire layer +0x38, manager +0x50) and spread into each other's cells.

## The fixes (re/tools/mpquake/fix.js, re/tools/mpe1/twin.js)

- **Static RNGs** (`pinStatics` in twin.js, on with `--pin`): scan each module for `6a ff b9 G e8 rel c3` whose call target
  is the 22-byte cRZRandom ctor body (`56 8b f1 ff 74 24 08 e8 0a 00 00 00 83 66 08 00 8b c6 5e c2 04 00`), write
  `fnv1a("<module>+<offset>#static") ^ base` to G+0 and G+4 (what Seed writes). In the earthquake run it changed no
  saved byte (q17 = q13); whether it changes the E2 no-disaster file `a58b5fc0...` was not measured [UNCERTAIN].
- **Synchronous network notification**: `Interceptor.replace` of `cGZMessageServer::MessagePost` (GZServiceD vtable
  0x10014618 slot 0x10); a message 0x637C0DAB posted from any thread but the game thread is delivered with
  `MessageSend` (slot 0x0c) on that thread. The network manager then retiles on the sim thread at the point of the
  removal, as the quake's own network removals already do (SIMNTWRK+0x1e483 on the sim thread, q7).
- **Deterministic instance order**: serial number per instance at FUN_10007fc9 (the type-0 insert). Hooks at 0x10009960 /
  0x100099df (before each walk) permute the instance pointers stored in the set's nodes so the in-order walk visits them
  in serial order, and hooks at 0x1000998f / 0x10009a0e (after the walk, before FUN_10008b49 applies the changes the
  layer deferred during the walk) write the original values back. The game's own loop does the ticking. A JS
  replacement of the two loops crashed the sim thread in both games (q11; q12 with an exception logger: an access
  violation inside the Frida callback code on the sim thread), most likely because the ticks can throw to the thread
  loop's catch (FUN_100014dc) through the JS frames; the permute version ran clean in every later game.
- For a lockstep mod DLL: A and B in C. Call `MessageSend` instead of `MessagePost` for 0x637C0DAB off the game thread
  (patch the two SIMGEOM call sites or hook MessagePost), and give the two loops a creation-ordered snapshot (in native
  code an exception can unwind normally, so the loops can be replaced outright). C (re-seed the static RNGs after each
  sim DLL loads) is cheap and worth keeping as a guard, but no save here needed it.

## Proof (earthquake)

| run | fixes | +12 | +60 |
|---|---|---|---|
| q4 (no fix) | pins only (E1) | DIFFERENT | - |
| q6 | + static pins | DIFFERENT | - |
| q8 | + network sync | DIFFERENT (11 sections) | DIFFERENT (21 sections) |
| q13 | + instance order (A + B + C) | **IDENTICAL** `aa3d0771...` | **IDENTICAL** `e1be11e2...` |
| q14 | A + B + C, repeat | A = q13 (`aa3d0771`, `e1be11e2`); B SIM-EQUAL (camera only) | A = q13; B SIM-EQUAL (camera only) |
| q15 | A + B + C, harness rebased on main (`--agent`) | SIM-EQUAL: B = q13, A = q14 B | SIM-EQUAL, same files |
| q16 | static pins + instance order, network sync OFF | DIFFERENT | DIFFERENT |
| q17 | network sync + instance order, static pins OFF | **IDENTICAL** | **IDENTICAL** |

So the minimal fix is A + B (q17). q17's two games saved the same files as q13 (`aa3d0771...` at +12, `e1be11e2...`
at +60): the static re-seed (C) changes no saved byte in this city. Its streams do differ (q5: the SIMGEOM global's
first 2-way draw at load), they just do not reach the save here.

q14 B's camera record (0x620EDFCE, `sc3_cityviewiso_save`) holds centre 216,154 against 214,153: the view followed the
quake slightly differently on the game thread. Every one of the 60 sections is equal (`simeq.py`).

## Disaster table (fixes A + B + C, one twin run each, disaster at +10)

`re/tools/mpquake/disasters.sh verify/mpquake/dis fire tornado riot ufo toxic` (+ the earthquake runs above). SC3U has
no flood and no monster command (cSC3Cmd*Disaster in SC3U: fire, tornado, earthquake, riot, UFO, toxic cloud, whirlpool,
locusts, space debris, smite); UFO stands in for "monster", flood was not run.

| disaster (id) | +12 | +60 | instance changes A / B (thread) | notes |
|---|---|---|---|---|
| earthquake 0x42963812 | IDENTICAL | IDENTICAL | q13, q14 (4 games) | 509 notifications synced per game |
| fire 0x621CDA33 | IDENTICAL | IDENTICAL | 6 / 6 | |
| toxic cloud 0x22963800 | IDENTICAL | IDENTICAL | 3 / 3 | 15 notifications synced per game |
| tornado 0x02963821 | DIFFERENT (7 sections) | DIFFERENT | 75 / 77, all but one on the GAME thread | 93 vs 94 instance loops |
| riot 0x4296380E | DIFFERENT | DIFFERENT | 249 / 255, game thread 12 / 44 | fires started from the game thread |
| UFO 0xE2963828 | DIFFERENT | DIFFERENT | 1,941 / 15 | A burned, B hardly |

Why tornado, riot and UFO still differ (single traced games `bt2_tornado`, `bt2_riot`, ACCURATE backtraces of every
game-thread DisasterInstanceChange 0x10007f3d):
- **Tornado**: every step (instance change types 2 and 3) runs in the tornado instance's message handler FUN_10013ca8,
  which moves the instance to the position carried by message 0x62A343A0 {owner, x, z} and damages the new cell
  (0x42A343A0 ends it). Backtrace: SIMDSTR+0x13d40 < GZServiceD+0x39d7 < +0x41bc < SC3U+0x5d9c5 (frame loop). The
  message is posted by SIMSPR `sc3spr_entity_tick_ground` 0x1002fe84: the tornado's position comes from a sprite entity
  animated on the game thread in real time.
- **Riot**: fires are created on the game thread by SIMDSTR FUN_1000e2ec (+0xe334) called from STRTSIM+0xe56c (the
  STRTSIM handler of the projectile landing message 0x625EC00B, FUN_1000e53f) in the frame loop: rioters are STRTSIM
  street actors, animated in real time.
- **UFO**: not traced; its instance (`sc3_dstr_ufo_instance_init`) references the same projectile messages
  0x425/0x525/0x625EC00B [UNCERTAIN: same mechanism, not traced].
- These are not fixable by a hook at one call site: the actors' movement is frame-paced animation. Making them lockstep
  needs the SIMSPR / STRTSIM entity ticks driven by the sim clock instead of the frame loop (a larger mod), or the
  disaster run on the host only with a resync after it.

Recommendation per disaster for the lockstep build:

| disaster | recommendation | basis |
|---|---|---|
| earthquake | lockstep, with fix A + B | q13..q17, 8 games sim-equal at +60 |
| fire | lockstep, with fix A + B | dis/fire identical. mpcmds' p8 case (fire after network commands, 2 outcomes) matches mechanism A or B [UNCERTAIN: p8 not rerun with the fix] |
| toxic cloud | lockstep, with fix A + B | dis/toxic identical (15 notifications synced) |
| tornado | host-only + resync | position from a SIMSPR sprite on the game thread (0x62A343A0) |
| riot | host-only + resync | fires started by STRTSIM street actors on the game thread |
| UFO | host-only + resync | diverged (1,941 vs 15 instance changes); same projectile messages [UNCERTAIN: not traced] |
| whirlpool, locusts, space debris, smite | host-only + resync until tested | not run; locusts / debris / smite are sprite effects too [UNCERTAIN] |

## Found on the way

- `sc3_dstr_fire_spread_step` 0x10011e52, reached from SIMSPR projectile landings (`sc3spr_entity_tick_projectile`
  0x100289b0 posts 0x425/0x525/0x625EC00B; SIMDSTR handler 0x10011b3f with owner 0x56773821), draws from the disaster
  manager RNG and can start fires. If those messages are dispatched on the game thread this is one more real-time path.
  The earthquake never reached it (q10: 0 calls).
- The SIMGEOM visible-set RNG (`sc3_geom_reconcile_visible_set` 0x1000f630, this+0x6c) is drawn by the game thread (frame
  driven) and by the sim thread (from the occupant removal path). Its stream differs between games in every traced run
  (q2..q10; the fully fixed runs q13/q14 ran without the tracer). It is drawn on the game thread at frame rate in every
  game, so it cannot be the same in two games, and q13/q14 are sim-equal anyway: whatever it picks does not reach the
  saved sim state in these runs [UNCERTAIN for other cities: not traced with all fixes on].
- `sc3_cal_today` (SIMCITY 0x100092b6, SIMUTIL 0x10015f99) builds a date from `time()` on the sim command thread (5 calls
  in 12 days); the quake FSM overwrites it with the game date at once. Only a real midnight during a turn could matter.
- Harness: twin.js's `simTid` is the CLOCK thread; the sim command thread (runs SIMCITY 0x10001675) is a third thread.
  quake.js's `qday()` reads the clock's day, which runs ahead of the sim, so per-day windows are not aligned between
  games. The occupant journal missed 3 load-time inserts in one game of q7 (a piece it later removes), a gap in the
  logging, not in the game.
- One game's script died at 28 s in q1 (process gone, no WER entry); not seen again.

## Files

`re/tools/mpquake/{fix.js, quake.js, qcmp.py, simeq.py, disasters.sh}`. Harness, on top of main's twin.py / twin.js
(which already have `--agent` and `--xcfg`): twin.js `pinStatics` (with `--pin`, `--xcfg '{"pinStatic": false}'` turns it
off) and `xreport()`; twin.py writes streamed `q_*.jsonl`, ends a game's waits when it detaches, dumps `xreport.json`.
Runs `verify/mpquake/q1..q17`, `dis/`, `bt2_*` (saves stay out of git).

Reproduce:
```
# proof (minimal fix A + B; drop --xcfg for A + B + C)
test-slot bash -c 'py -3.12 re/tools/mpe1/twin.py --tree <MAIN>/dev/mpquake/tree --inst <MAIN>/dev/mpquake/inst    --city "Frankfurt, Germany.sc3" --out verify/mpquake/q17_nostatic --days 12,60 --disasters 1 --pin --fix-b8    --fire-day 10 --disaster-id 0x42963812 --drain --agent re/tools/mpquake/fix.js --xcfg "{\"pinStatic\": false}"'
py -3.12 re/tools/mpquake/simeq.py verify/mpquake/q17_nostatic/A/d60/twin.sc3 verify/mpquake/q17_nostatic/B/d60/twin.sc3
# ablations: --xcfg '{"fixNet": false}' (q16), '{"fixOrder": false}'
# disaster table
TREE=<MAIN>/dev/mpquake/tree INST=<MAIN>/dev/mpquake/inst test-slot bash re/tools/mpquake/disasters.sh verify/mpquake/dis fire tornado riot ufo toxic
# first-divergence tracing: add --trace --agent re/tools/mpquake/quake.js, then
py -3.12 re/tools/mpquake/qcmp.py verify/mpquake/<run>
```
