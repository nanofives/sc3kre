# mpdis2: disasters in lockstep sessions, round 2 (2026-12-05)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpdis2. Base: main 8eec2255. Code: re/harness/src/sc3mp_dis.c
(new) plus small edits in sc3mp_det.c, sc3mp_turn.c, sc3mp_session.c, sc3mp_cmd.c, sc3mp_int.h. Harness:
re/tools/sc3mp/mpdis2_test.py (on top of mpdet_test.py / mpturn_test.py / mptest.py). Every run: two real games on one PC,
host + guest through the real session (127.0.0.1:30320), Frankfurt, windowed, `SC3MODS_LIST=sc3winonly.dll;sc3mp.dll`,
one test slot, posted input only, only our PIDs stopped, no Frida. Logs in verify/mpdis2/{probe1,r1..r6b,reg*} of the main
checkout (gitignored, local paths scrubbed), saves (*.sc3) next to them.

Test switches (tests only, all default off): `SC3MP_TEST_DISSPEED=1` skips the disaster slow motion on every peer so a
long disaster reaches +60 in minutes (same call at the same sim point on every peer); `SC3MP_DIS_FORCE=lockstep|hostonly`
overrides the per-type table; `SC3MP_AUTO_RESYNC=0` keeps a divergence to the end; `SC3MP_TEST_DISPERIOD=<n>` shortens the
tornado's random period at START on every peer; ctl lines `simdisat <k> <id>`, `citydis <0|1>`.

## Per disaster

| disaster | id | mode now | evidence |
|---|---|---|---|
| earthquake | 0x42963812 | lockstep | unchanged (mpquake, mpdet) |
| fire | 0x621CDA33 | lockstep | unchanged (mpdet); also the debris and riot fires below |
| toxic cloud | 0x22963800 | lockstep | unchanged (mpdet) |
| **tornado** | 0x02963821 | **lockstep (new, TORNSIM)** | r3 + r4 `tornado`: every boundary hash equal, saves at +60 byte-identical, 48 cell changes on each peer (r3), 325 / 440 sim steps on both peers; r4 `sim_tornado` (started outside the command path): equal, no resync; r6 `random` and `tornado`, reg_all (12 mods): PASS. `SC3MP_DIS_TORNSIM=0` puts it back to host-only (reg_hostonly PASS) |
| whirlpool | 0x13873254 | host-only | r3 forced lockstep: mismatch from boundary 12; at +60 one byte differs, the instance's end tick in its history record (222 vs 223) |
| locusts | 0x13873255 | host-only | r3 forced lockstep: 5 records differ at boundary 17 (the end); 2,693 vs 2,918 instance ticks |
| space debris | 0x13873256 | host-only | r3 forced lockstep: equal (saves byte-identical) on one PC, but its landings are game-thread frame-time events |
| smite | 0x13873257 | lockstep (no-op) | r3/r4: no instance on either peer; the id is not in the SIMDSTR type map |
| riot | 0x4296380E | host-only | r4 `sim_riot`: both peers switch to host-only by themselves, host resyncs at boundary 13, saves equal after |
| UFO | 0xE2963828 | host-only | not changed (mpdet: 1,941 vs 15 instance changes) |

### Tornado: TORNSIM (sc3mp_dis.c)

Stock path, all `[CONFIRMED]` from the decompilation unless marked:
- The instance (SIMDSTR vtable 0x1003314c, ctor FUN_10013aca, tick vt+0x1c FUN_100142de -> FUN_100142ec) creates a SIMSPR
  ground sprite in its phase 4 -> 5 (class 0x5223be6c / iface 0x4223be6c, ctor 0x1002f797, init 0x1002f976). Velocity
  sprite+0xe4 / +0xec is set once by vt+0x18 0x1002fbd5 (normalized direction * speed) and never changes.
- The sprite moves on the game thread in sc3spr_entity_tick_ground 0x1002fe84 (pos += dt * 0.001 (DAT_10065c5c) *
  velocity). The frame loop reaches it through the +8 sub-object's slot SIMSPR 0x10066220 -> adjustor thunk 0x1003c393
  (`sub ecx, 4; jmp 0x1002fe84`). Every 4th tick it posts 0x62A343A0 {sprite, x, z}; off the map it posts 0x42A343A0.
- probe1 (stock, logged posts): 1,177 units in 2,367 real ms at speed 0.498, so the speed is units per real ms and a
  cell is 256 units (the tick divides by 0x100). The stock tornado instance lived from 29.4 s to before 49.7 s (resync
  requested at 49,671.6 ms), about 40 game minutes in slow motion.
- The instance's handler FUN_10013ca8 (this = instance + 8) takes each position, draws the type RNG (FUN_10013a8c),
  damages a new cell (FUN_10013b70) and counts cells walked (+0x5c against lifetime +0x58). So damage happened at
  frame-time points.

TORNSIM: the sprite's two messages are dropped in the MessagePost hook (sc3mp_det.c ns_post -> dis_drop_post). After every
tier-1 clock tick (SIMCITY call site 0x1000a8ec -> sc3_simclock_tick_tier1 0x1000a915: one game minute, clock lock held)
each live tornado in creation order advances 500 ms of sprite time (the stock slow motion: 720,000 ms per day / 1,440
minutes) in 8 steps of 62.5 ms from the position the sim last saw, with the sprite's own velocity, and the handler gets one
0x62A343A0 per step (0x42A343A0 when a step leaves the map). Same minute count, start and velocity on every peer, so the same
cells in the same order. The visible sprite is drawn at the sim position: the patched slot 0x10066220 presets its position
so its own integration lands there, at most one minute ahead (r4: 1,360 / 1,362 frames drawn so). Cost: one e8 patch, two
slot patches, ~300 lines.

### Whirlpool: frame-driven sprite (host-only)

- The instance (vtable 0x10033638, init sc3_dstr_effect_disaster_init 0x1001cb20) creates SIMSPR sprite class 0x9223be6c /
  iface 0x8223be6c at +0x64 and registers messages 0x6491d942..0x6491d945 for its handler FUN_1001d4b6 (this = instance + 8).
- The sprite's tick sc3spr_entity_tick_flock 0x10036496 moves and bounces on the frame clock, posts 0x6491d943 {x, z}
  when its tick count byte +0xdc is 0x80 (once per 256 frames), and posts 0x6491d942 when an animation timer runs out or it
  leaves the map.
- 0x6491d943 -> sc3_dstr_effect_damage_area 0x1001d589 (damage on the game thread). 0x6491d942 -> Release + instance+0x64 = 0,
  which ends phase 6 of the instance tick sc3_dstr_effect_tick_fsm 0x1001d156.
- r3: the end came one instance tick apart (+0x84 = 222 vs 223, copied into the type's history record by FUN_1001c092 and
  saved by sc3_dstr_save_records_20b 0x1001c53f, section e1f6abe2:c446f87c, +0x48).
- The number of damage events depends on the frame rate, so there is no small fix. A WHIRLSIM like TORNSIM would need the
  bounce (FUN_10036317 / FUN_100363e1), the 256-frame damage cadence and the animation end rebuilt on the sim clock.

### Locusts: phases polled from a frame-driven swarm (host-only)

- The instance tick FUN_1000bde7 (via 0x1000bdd9, vtable 0x1003290c) leaves phase 3 when the +4 sub-object's vt+0x10
  returns 0, and in phase 4 polls the swarm object at +0x14 (vt+0x2c / +0x3c / +0x40).
- r3: 2,693 vs 2,918 instance ticks (history record e1f6abe2:45326359 +0x38). At boundary 17 (its end) 5 records differed:
  206c6e7c:2147c2dd, e1f6abe2:45326359, c2910e7d:82937b60, 206c6e7c:c0a81498, 206c6e7c:20a7ae7f.
- At +60 only the history record still differed. Not a small fix: the swarm runs on the frame loop.

### Space debris: game-thread landings (host-only by default)

- r3 forced lockstep PASSED (60 of 60 boundaries equal, saves byte-identical).
- The 5 projectile landings (0x525EC00B x4, 0x625EC00B x1) reach the SIMDSTR projectile handler FUN_10011b3f on the game
  thread. The 0x625EC00B landing created the fire instance #2 on the game thread.
- The two games landed within 2.2 ms of each other (A +11,331.3 ms, B +11,333.5 ms after the start). The clock was not paused.
- In this run the fall was inside one game day, so the minute a landing falls in followed real time on both peers. It
  differs when the peers' frame timing differs by more than the time to the next minute edge, or when a turn hold
  stops one clock during the fall.
- Same mechanism as the riot's projectiles. A fix for both (landings delivered from the sim clock) was not attempted.
  `SC3MP_DIS_FORCE=lockstep` runs it in lockstep for a test.

### Smite: no-op

- `cSC3CmdSmiteDisaster::Execute` (SC3U 0x00412511) posts 0x6373D4E2 0x13873257 like the others. SIMDSTR FUN_10007668 looks
  the id up in the type map at DAT_1003a7b8 and calls the type's vt+0x28 only when it is found.
- r4 runtime dump of that map: 10 types (02963821 13873254 13873255 13873256 22963800 4296380E 42963812 621CDA33 C4C90997
  E2963828), no 13873257. So smite starts nothing on any peer.
- The smite instance code exists (vtable 0x10032e14, start FUN_1000f2ff, cap DAT_10039a40 = 1, location stub
  FUN_100101d2 returns 1) but no type object reaches it.

### Riot and UFO: host-only (not made deterministic)

- Riot: STRTSIM street actors (frame loop) throw projectiles. Their landing 0x625EC00B -> STRTSIM FUN_1000e53f -> SIMDSTR
  FUN_1000e2ec (cell check FUN_1000e3f2) -> burning tile FUN_10005e59, on the game thread. r4 `sim_riot`: 10 fire instances
  created on the game thread (tid 081c) within 8 s.
- UFO: sc3_dstr_ufo_execute_attack 0x1001ab55 builds a SIMSPR group (0xa2cc6284) whose hits start fires through
  sc3_dstr_ufo_select_target 0x1001b3a9 (FUN_10005e59).
- Making either deterministic means driving the STRTSIM actors or the UFO group from the turn clock.
- A host relay through commands lands D = 2 turns late, which is 24 real minutes in slow motion (720,000 ms per day).
- Cost not reasonable for this round, so both stay host-only + resync.

## Recorder fix (sc3mp_cmd.c)

r1 locusts: the disaster's own demolitions on the game thread (GZ bulldozer Apply vt+0x58 / +0x5c from SIMDSTR) were
recorded as the local mayor's commands and not executed (`CMD> local demolish`). `from_disaster` passed SIMDSTR callers
only while a host-only disaster ran. It now passes every SIMDSTR caller: a lockstep disaster runs the same demolitions on
every peer, and a host-only one runs only on the host. r3/r4: 0 such records in every test.

## Random disasters in sessions

- The city's own disasters flag (city+0x1f2, City Properties -> SetDisastersEnabled vt+0x9c SIMCITY 0x10007d10) gates the
  random tickers: the layer registers each type's vt+0x2c tick (FUN_100082f0) when it is set, from DoMessage 0x1000819d
  and SimulationBegin 0x100091ad. It travels in the city file and is already a session command (class 20, mpactions).
- `SimPrefs.bEnableDisasters` (prefs+0x86) is a per-PC preference the sim reads (mpdet diag1). mpdet held it at 0 in every
  session. Now START carries the host's value (u32 at byte 20, 24-byte START; a 20-byte START from an older host leaves 0)
  and every peer sets it before the clock runs (`mp_det_dispref_set`). The player's own value comes back at the end
  (`mp_det_end`, unchanged).
- A random start never posts 0x6373D4E2 (the type's random tick calls its start directly, tornado FUN_10013a45 ->
  FUN_10012c47(type, 1)), so it bypasses `turn_apply_msg`. The instance insert hook (SIMDSTR 0x10008195) now reads each new
  instance's type (vt+0x20 is `mov eax, id; ret` for every class but fire, from the PE). For a host-only type it calls
  `turn_hostonly_auto`. The sims are equal up to that minute, so every peer creates it at the same point and enters the
  host-only mode the command path uses, and the host resyncs once the layer is empty.
- A lockstep type started at random just runs on every peer.

Tests:
- r4 `random` (365 days, host on, guest off, city flag as saved): START gave the guest the host's value ("random
  disasters ON ... the host's START"), 373 of 373 hashes equal, saves byte-identical. The sim started no disaster in 365 days.
- r4 `sim_riot` / `sim_tornado`: the start outside the command path at one boundary, as a random start does. Riot ->
  automatic host-only on both + resync; tornado -> lockstep, no resync. Both saves byte-identical.
- r5 / r5b (500 days, `SC3MP_TEST_DISPERIOD=3`, which then set the tornado period for every wait): 4 random tornadoes on
  each peer, same days (2471634, 2471724, 2471815, 2471907), created on the sim thread.
  - r5 (TORNSIM on): all 373 host hashes equal, but the harness sent `saveat` late and A saved at boundary 373, B at 372,
    so the save compare failed. Harness fix: `saveat` at the highest boundary + 40, and the run is timed by clock day.
  - r5b (`SC3MP_DIS_TORNSIM=0`): automatic host-only from boundary 80 on both, equal hashes to 320, mismatches from 321
    (the first sprite phase), no resync by the end: the next tornado was always alive, and the host resyncs only when
    `mp_det_disaster_busy()` sees no live instance of any type. That is the stock behaviour with a 3-day period, so the
    knob now shortens only the first wait (iface +0x64 = 0, +0x68 = n). Later waits use the stock [48, 360].
- r6 `random` (final build, TORNSIM on, 500 days): 1 random tornado on each peer (day 2471634, sim thread), lockstep,
  same start (14848, 57856), same velocity, left the map after 379 sim steps on both. 546 of 546 hashes equal, saves at
  boundary 547 byte-identical. PASS.
- r6 `tornado` (command path, final build): PASS.
- r6b `random` (`SC3MP_DIS_TORNSIM=0`, so the tornado is a host-only type): both peers entered host-only by themselves after
  boundary 80 ("this PC waits for the host's resync" on B), mismatches from boundary 321 as expected, the host resynced at
  boundary 322 when the layer was empty (one reload, 0 commands kept). Epoch 2 started from the host's save. A second random
  tornado started at epoch-2 boundary 62 on both peers and entered host-only again. It was still in its pre-sprite phases
  (about 240 days from start to sprite in both runs), so hashes stayed equal to 220. Saves at boundary 222 byte-identical.
  PASS.

Facts these runs fixed:
- A random tornado spends about 240 game days before its sprite appears (start day 2471634, first mismatch at boundary 321
  in r5b and r6b, started at boundary 80). Up to then it is pure sim state and equal on every peer in either mode.
- In host-only mode the host waits for every live instance (fires included) before it resyncs, so random disasters that
  overlap keep a session host-only longer. With the stock period [48, 360] days (DAT_10039ad0 / DAT_10039ad4) per type,
  and a tornado that lives more than 240 days, a host-only tornado can overlap the next one. With TORNSIM on, tornadoes
  never put a session in host-only mode.
- Not run: host off / guest on. Same code path as r4 with the value reversed (`mp_det_dispref_set` copies the START u32).

## Regression (final build, all 12 mods, SC3MODS_LOCKSTEP=0, SC3RESIZE_CIVDLG=0)

| run | test | result |
|---|---|---|
| reg | mpdet `quake` | PASS: 61 boundaries equal, no resync, saves at +60 byte-identical |
| reg | mpdet `fire` | PASS: same checks |
| reg | mpdet `toxic` | PASS: same checks |
| reg_hostonly | mpdet `tornado`, `SC3MP_DIS_TORNSIM=0` | PASS: the old host-only path, resync at boundary 6, saves 30 days into epoch 2 byte-identical |
| reg_all | mpdis2 `tornado` (TORNSIM) | PASS: same start (40704, 60928) and velocity on both, 61 boundaries equal, no resync, saves at +60 byte-identical |

## Files owned

- re/harness/src/sc3mp_dis.c (new)
- re/harness/src/sc3mp_det.c, sc3mp_turn.c, sc3mp_session.c, sc3mp_cmd.c, sc3mp_int.h (edits)
- re/tools/sc3mp/mpdis2_test.py (new)
- re/analysis/MULTIPLAYER_PLAN.md (one paragraph)
- verify/mpdis2/RESULTS.md, re/sessions/STATUS_mpdis2.md
- sc3mp_dis.c, mpdis2_test.py and STATUS_mpdis2.md are new files under the deny-by-default /re/* rule: `git add -f`.
