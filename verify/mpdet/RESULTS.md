# mpdet: sc3mp_det.c, everything that keeps peers identical (round 2026-12-03, multiplayer)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpdet. Base: main ec78dad8 (mpturn merged). Code:
re/harness/src/sc3mp_det.c (new) and the wiring in sc3mp_turn.c / sc3mp_session.c / sc3mp_int.h, plus a live lockstep
export in four mods. Harness: re/tools/sc3mp/mpdet_test.py (on top of mpturn_test.py / mptest.py). Every run: two real
games on LIVING-PC, host + guest through the real session (127.0.0.1:30320), Frankfurt, windowed, one test slot, only our
PIDs stopped, no Frida. Saves (*.sc3) stay out of git; logs have local paths scrubbed.

## Verdict

**The det part works through the DLL, on main 9dc99987 with mpturn's determinism moved in (final2: all six tests pass
with all 11 mods, every save pair byte-identical).** Stock + sc3mp: 365 days with no command, 366 of 366 boundary hashes equal and
the saves at 365 byte-identical with no masking (stock7). Earthquake from the menu: 61 of 61 equal, no resync, saves at
60 byte-identical (stock4, 137 disaster instances). Tornado host-only: the guest skips it, the host resyncs once it is
over, saves 30 days into the new epoch byte-identical (stock7). All 11 mods with `SC3MODS_LOCKSTEP=0` in the environment
(the session's live switch is the only source): 365 quiet days identical (mods1); earthquake identical with no resync in
3 of 4 runs (mods2 693 instances, mods3, final) and one resync in the first (mods1, explained: finding 6, fixed); fire (mods3, 242 instances)
and toxic cloud (final) identical with no resync, saves at 60 byte-identical; tornado host-only (final) equal after the
resync.

Getting there needed six things the Frida twins did not show, because a session starts in a running game while the
twins pinned every seed from process spawn:

| # | finding | evidence | fix |
|---|---|---|---|
| 1 | the SIMDSTR disaster **type** objects (registry `DAT_1003a7b8`, one per disaster, process lifetime) each own a `cRZRandom` seeded `Seed(-1)` = timeGetTime by their constructor; no such seed site runs after a session begins | diag2: seed-site dumps equal on both PCs, quake damage differs from its first minute (first network notification: host x 0x1a..0x1b, guest x 0x15..0x28); diag3/diag4: re-seeded -> equal | DSTRTYPES: at begin and after the load every registry child is re-seeded at its RNG member, found by the vtable its constructor installs (11 constructors disassembled, table in sc3mp_det.c) |
| 2 | `SimPrefs.bEnableDisasters` (app +0x30 +0xc8 -> +0x86) is a per-PC preference the sim reads | diag1: set on each PC at a different moment -> quake streams differ | DISPREF: 0 on every peer for the session, the player's value back at the end. Random disasters are off in a session; the menu works |
| 3 | the turn engine's hold sets acc = ms/day, which ends the day loop but not the clock's **minute** loop (`while acc >= +0x68: tier1()`, SIMCITY 0x1000a8ea, no pause check). A disaster puts its loops in the minute buckets, so a "held" PC ran ~1,439 more game minutes | disassembly 0x1000a854..0x1000a8fa; stock1/stock2: the guest ran 3 days while the host was held | sc3mp_turn.c tick_hook: acc = ms per minute when bucket list +0x04 or +0x08 is not empty |
| 4 | the disaster message was applied with MessagePost, so it started whenever the next frame drained the queue, after the clock was released | stock1: quake applied at 19, 19 records differ at 20 | turn_apply_msg: 0x6373D4E2 delivered with MessageSend at the held boundary |
| 5 | the layer's Save writes the instance lists by walking the same pointer-ordered sets as fix B: same burning tiles, per-process order | stock3: only `e1f6abe2:621cda33` (fire tiles, SIMDSTR 0x10005917) differs, and again right after both PCs loaded the same file | SAVEORD: during the layer's Save (vtable 0x10032558 slot +0x28 = 0x10008de8) the tree nodes hold the instances in creation order, restored after |
| 6 | the SAVEORD permute of finding 5 ran unlocked; with all mods sc3autosave saves on one PC at a wall-clock moment, and a Save that permuted the instance trees while the clock thread walked them changed that PC's tick order and deferred changes | mods1: the det report at the resync counted 4 reordered Saves on the host and 3 on the guest (one extra Save = the autosave); as_nolock (autosave every 15 s, lock off): mismatch at boundary 4, resync; as_lock (same, lock on): PASS, 883 instances | SAVEORD holds the layer's `cRZCriticalSection` (layer +0xe0, a CRITICAL_SECTION, recursive) for the whole Save, and does not permute while a walk runs (+0xc9 set). `SC3MP_DET_SAVELOCK=0` = the old behaviour, tests only |

## What sc3mp_det.c does (all inactive until `mp_det_begin`, stock again after `mp_det_end`)

| part | what | from |
|---|---|---|
| SEEDS | every `cRZRandom::Seed` body (21: exe + 20 DLLs) jumps to a stub: seed = fnv1a("MODULE+0xsite#n") ^ base, n per site since begin | E1, mpturn's temporary copy (same keys) |
| STATICS | global RNGs of static initializers + heap RNGs held by a global, re-seeded at begin and after the load | mpquake cause C, mpturn run 16 |
| DSTRTYPES | the 10 disaster type objects' RNGs (finding 1) | this stream |
| CRT | msvcrt `srand` per thread: game thread at begin, clock / sim threads at their first `mp_det_thread` call | mpturn |
| TICKER | `GetNewMessageID` (SC3U 0x00444b7c, 7 call sites): filler / cheat / our ui lines from 0x40000000 up, the sim's counter 0x1000 at its first use after begin. E1 finding 1 fixed, not masked | mpturn run 17 |
| GEOMRNG | SIMGEOM occupant-pick RNG: the game thread draws from a private copy except inside `mp_det_applying(1..0)` | mpturn run 16 |
| B8 | SIMDSTR layer ctor (one call, 0x100227d9) -> obj+0xb8 = 0; again on the city's layer after the load. E1 finding 2 fixed, not masked | E1 --fix-b8 |
| NETSYNC | GZServiceD vtable 0x10014618 slot +0x10 (MessagePost 0x10003f2a): 0x637C0DAB from any thread but the game thread -> MessageSend | mpquake fix A |
| DSTRORD | serial per instance at its insert (call 0x10008195 -> 0x10007fc9); the two clock loops 0x1000990e / 0x100099a9 replaced (table pointers 0x100326e4 / 0x100326bc) by copies that keep the lock / +0xc9 / FUN_10008b49 sequence and tick in serial order | mpquake fix B, in C |
| SAVEORD | finding 5 | this stream |
| DISPREF | finding 2 | this stream |
| LOCKMODS | `SC3MODS_LOCKSTEP` live, no restart (below) | this stream |
| DISASTER | `mp_det_disaster_mode(id)`: earthquake 0x42963812, fire 0x621CDA33, toxic cloud 0x22963800 -> LOCKSTEP; tornado 0x02963821, riot 0x4296380E, UFO 0xE2963828, whirlpool / locusts / space debris / smite 0x13873254..57 -> HOST_ONLY; any other id of the message (parade) -> NONE | mpquake table |
| TRACE | `SC3MP_DET_TRACE=1` (tests): inserts, loop walks, retiles, SetDisasterActive, instance changes by thread, one line per boundary | this stream |

API (sc3mp_int.h), wired into mpturn's engine: `mp_det_begin(base)` before every session load (host reload, guest
load, resync), `mp_det_after_load(city)` at prestart, `mp_det_end()`, `mp_det_thread(MP_DET_CLOCK|MP_DET_SIM)` in
tick_hook / sched_hook, `mp_det_applying(on)` around apply_list, `mp_det_disaster_mode(id)`, `mp_det_disaster_busy()`,
`mp_det_instances_created()`, `mp_ticker_ui(on)` (moved here), `mp_det_report()`, `mp_det_seed_dump()`. mpturn's
temporary seed block is gone from sc3mp_turn.c (agreed with mpturn).

## SC3MODS_LOCKSTEP for a session: live switch, no restart

The four mods that read it latch a flag (sc3perf at load, sc3bigcity in its watcher, sc3netmod AVFSYNC and sc3simrun
LOTGROW on first use). Restarting every peer into the session would cost a game start per player; a live switch is
cheaper and was already proven for the hardest case (sc3perf DETALT flips `g_det` at batch boundaries in one game). Each
mod now exports `<mod>_lockstep_set(on)` returning its start-time value; `mp_det_begin` turns them on before the load,
`mp_det_after_load` again (counters restart on every PC after the load), `mp_det_end` puts back what each had:

| mod | export | what on does |
|---|---|---|
| sc3perf | `sc3perf_lockstep_set` (LIVELOCK) | applied on the SIM thread at the next trip: smooth queue drained, batch in flight finished, TRAFFIC_DET on with smooth / async off, batch number restarted. Workers now re-check smooth every loop (a 100 ms wait in synchronous mode instead of INFINITE), so they follow either way |
| sc3bigcity | `sc3bigcity_lockstep_set` | LOCKSTEP on, TRAVERSE pass counter and ECOCURSOR state back to their process-start values |
| sc3netmod | `sc3netmod_lockstep_set` | AVFSYNC on |
| sc3simrun | `sc3simrun_lockstep_set` | LOTGROW without the 10 s wall-clock window |

mods1 log: `LOCKMODS session on: sc3perf.dll=on sc3bigcity.dll=on sc3netmod.dll=on sc3simrun.dll=on`, then the 365-day
run identical. Not covered: a 1024 map (sc3bigcity's orders only apply over 256; mpmods proved them with the env var).

- **A mod that is not loaded** (or an older build without the export): `lockmods` finds no module or no export, logs it
  (`sc3perf.dll=absent` / `NO EXPORT`, stock runs: all four `absent`) and skips it; nothing else changes. The HELLO
  manifest already makes every peer load the same mod builds, so a peer cannot differ here.
- **Session end:** `mp_det_end` calls each export again with the value the first call returned (the mod's start-time
  setting from `SC3MODS_LOCKSTEP` / its ini), only for the mods it switched. sc3perf then finishes the batch in flight,
  turns TRAFFIC_DET off and puts smooth / async back (applied on the sim thread at its next trip, logged `LIVELOCK>
  lockstep off`); sc3bigcity, sc3netmod and sc3simrun clear their flag. A game started with `SC3MODS_LOCKSTEP=1` keeps it.
- The host's warning "this game was not started with SC3MODS_LOCKSTEP=1" (sc3mp_session.c mp_host) is removed: it is no
  longer true. Its key `mp.no_lockstep` is now unused (one of the five keys sc3lang.py lists as untranslated).

## Host-only disasters (sc3mp_turn.c)

The host applies the command, the guest logs "host only, this PC waits for the resync" and skips it. Until it is over
mismatches are logged as expected and not resynced. The host resyncs at the first boundary with no live instance after
one was created (a tornado can start and end inside one turn: stock6 "none started" before the created-count check), or
after 5 boundaries if none was created. stock6/stock7: the host's tornado demolished through the bulldozer Apply on the
game thread, so mpturn's command recorder relayed those demolitions to the guest as host commands (14 `demolish`
records at the next turn) before the resync reloaded the host's city anyway.

## Runs

| run | mods | test | result |
|---|---|---|---|
| stock1 | stock + sc3mp | quake | FAIL: posted disaster + minute-mode hold (findings 3, 4); then resync loop on fire / pollution / crime records |
| stock2 | stock + sc3mp | quake | FAIL after findings 3 + 4: differs one day after the quake |
| diag1..diag3 | stock + sc3mp, trace | quake to 17 | FAIL, first divergence at the first damage: findings 2 and 1 |
| diag4 | stock + sc3mp, trace | quake to 17 | quake not applied before the save (test bug), saves equal |
| stock3 | stock + sc3mp, trace | quake to 60 | resync once (fire record): finding 5 |
| diag5 / diag6 | stock + sc3mp, trace | quake to 9 | diag5 shows finding 5 again after a reload; diag6 (after SAVEORD) PASS (small quake) |
| **stock4** | stock + sc3mp | quake to 60 | **PASS**: 137 instances, 192 retiles synced, 61/61, no resync, byte-identical |
| stock5 / stock6 | stock + sc3mp | tornado | test bugs (log pattern, save day); stock6 shows the short-tornado case |
| **stock7** | stock + sc3mp | tornado, quiet365 | **PASS** both: resync after the tornado, identical 30 days on; 366/366 and byte-identical at 365 |
| **mods1** | all 11, live switch | quiet365, quake | quiet365 **PASS**; quake: resync once at boundary 6 (24 vs 25 live instances), saves at 60 identical after it |
| **mods2** | all 11, trace | quake to 9 | **PASS**: 693 instances, no mismatch; only game-thread instance changes are the quake's own creation at apply |
| **mods3** | all 11, trace | quake, fire | **PASS** both: 61/61, no resync, byte-identical at 60 (fire: 242 instances, one Save reordered by SAVEORD) |
| **final** | all 11, trace, SAVEORD under the layer lock | quake, toxic, tornado | **PASS** all three. quake and toxic: no resync. tornado: 2 resyncs (below), last epoch identical 30 days on |
| mpturn_stock | stock + sc3mp, main 9dc99987 merged | mpturn_test two60, resync, pause | two60 **PASS** (61/61, saves identical), pause **PASS**; resync FAIL by test timing: the guest's poke went in at day 19 instead of 12 and did not change the hashed budget record (no mismatch in 2,736 boundaries) |
| mpturn_stock2 | same | mpturn_test resync | **PASS**: mismatch at boundary 15 = `B49C9077F0054430 vs 5EF980C612BA61EB`, the same two hashes as mpturn's run25 before the move, so the moved det code gives the same state bit for bit |
| resync2 | stock + sc3mp | two resyncs ~5 s apart | both host reloads ok; the test's save bookkeeping across epochs failed (guest still at boundary 4 of epoch 3 when the host stopped) [harness, not fixed] |
| as_nolock / as_lock | all 11, autosave every 15 s | quake to 12 | lock off: resync; lock on: **PASS** (finding 6) |
| **final2** | all 11, main 9dc99987 + everything above | mpturn_test two60 / resync / pause, mpdet quiet365 / quake / tornado | **PASS all six**; all six pairs of saves byte-identical. quake: 925 instances, 1,046 retiles synced, no resync. tornado: one resync (the planned one) |

## Open

- **Host reload failing ~600 ms after a load (mplan #3)**: not reproduced (two resyncs about 5 s apart reloaded fine;
  the 600 ms case needed the stale resync request mplan fixed). Guard added in sc3mp_session.c (`host_reload`): at least
  1.5 s between the end of a load and the host's next reload, pumping the game's messages meanwhile, and one retry after
  1 s if the reload fails; both logged (`START> reload guard`, `host reload FAILED once, retrying`). Why the load failed
  is still unknown [UNCERTAIN: no log of that run survived].
- **Tornado demolitions become host commands.** The tornado demolishes through the bulldozer Apply on the host's game
  thread, so mpturn's recorder (sc3mp_cmd.c) records them as the host mayor's commands: final run, 53 of them were
  "kept for after the reload" at the host-only resync and applied again in epoch 2 on both PCs; epoch 2 then differed in
  the pollution record `206c6e7c:c0a81498` at boundary 3, a second resync, epoch 3 identical. Suggested for the cmd part:
  do not record bulldozer calls that do not come from the UI while a host-only disaster runs (the `caller_is_ui` check
  sc3mp_cmd.c already uses for `disasters_on`), or drop the host's recorded demolitions at that resync
  [UNCERTAIN: why the re-applied demolitions made pollution differ; not traced].
- Riot, UFO and the untested four are host-only by table, not run here.
- **Disaster speed: kept as stock (owner decision 2026-12-03).** A disaster drops the city to speed 0 by itself
  (`SetDisasterActive(1)`, SIMCITY 0x100072d8, cISC3City vt+0x44: 720,000 ms per game day, 12 real minutes) and puts the
  previous speed back when it ends. In a session it happens on every peer at the same boundary: the disaster command is
  applied with MessageSend at the held boundary (finding 4), the instance becomes active on the sim thread at the same
  game minute everywhere, and the trace shows `SetDisasterActive(1)` / `(0)` at the same game day on both PCs
  (diag1..diag6, stock3). A speed command from any mayor overrides it as in stock.
- Random disasters are off in a session (finding 2). Keeping them needs the host's value in START and the host-only path
  for a random tornado / riot / UFO, which the sim starts by itself (no command to skip on the guest).
- mphash still masks the two E1 fields for v1 peers (mpturn's choice); with det they no longer differ.

## Reproduce

```
cd dev/<name>/wt
# stock
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpdet_test.py --tree ../tree --inst ../inst --out verify/mpdet/x --mods "sc3winonly.dll;sc3mp.dll" quiet365 quake tornado'
# all mods (inst needs the shipped perf.ini), lockstep only from the session's live switch
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpdet_test.py --tree ../tree --inst ../inst --out verify/mpdet/y --env SC3RESIZE_CIVDLG=0 quiet365 quake fire toxic tornado'
# MPDET_DAYS=17 shortens the disaster tests; --env SC3MP_DET_TRACE=1 adds the DETTR> lines
```
