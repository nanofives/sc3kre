# mptrees: mixed tree styles and forced bridges over water pipes in a two-player session (2026-12-22)

Stream "mptrees". Two games on the test PC in one loopback session, windowed, posted input, sc3mp test lines and Frida reads,
test slot, my PIDs only. Driver: `re/tools/sc3mp/mptrees_test.py` (new). Two separate fixes live in this stream: the
**pipe fix** (this part, ships first, alone) and the **slow start fix** (last section, a later release).

## Verdict: pipe-only build, 230 of 230 checks in one run (p1), none skipped

- Bug (single player too, not a desync): a forced bridge across side-by-side pipe or subway lines lost pipe cells beside the
  road. Fixed by block FBPIPEHOLD2 in sc3netmod (`SC3NETMOD_FBPIPEHOLD2=0` = old behaviour).
- Forced bridges over pipes from host and guest, on both axes, as Road, Avenue and Boulevard, and over subway: pieces, vertex
  heights and pipe pieces equal on both games, 0 pipe cells lost, one undo restores everything.
- TREEMIX holds in a session: every tree has the same id and style on both games at every compare point.
- 0 hash mismatches in the three sessions, saves equal, 14 starts with 0 crashes. LMBUFF was on in all 14 (7.3 to 12.7 s).

## What was tested (the bytes)

| DLL | build |
|---|---|
| **sc3netmod.dll, the one file that ships** | main 963bbd68 + only the `sc3netmod_forcebridge.c` change, worktree `dev/mptrees_pipe/wt`. 738,816 bytes, SHA-256 `8eb9f4f7a0d8e8984c61b84fd106caa79fc133e571e09ffc91e5159f5f618705`, the same before and after the run |
| sc3mp.dll, test only, does NOT ship | main + the `treedump` test line. SHA-256 `b50a03d24dec17278d17b5a312078b85690cf6c052845768aec76be7bc53252f` |
| the other 10 mod DLLs and the loader sc3mods.dll | byte-equal to `stage/bins_1218b` |

Control: main without the change, built the same way, differs from the shipped 12-18b sc3netmod.dll in 6 bytes, all in the
version resource (PE timestamp, checksum and debug records masked). The pair "new sc3netmod.dll + the shipped sc3mp.dll" was
not run.

## Does the session hash cover the tree style?

**Yes.** The hash calls every city layer's own Save through its vtable slot +0x28 (mphash.c, `mph_hash1`). With TREEMIX
on, the flora layer's slot +0x28 is `tx_save` (sc3netmod_treemix.c). It calls the stock Save (one byte per cell: type
and density, no id), then writes record 0x54524545 (ticked styles plus each tree's style) into the same segment. Seen
in the run: host A logged 136 `treemix: save: ... written` lines, one per boundary hash plus the real saves. The hash
does not cover which of the two stock ids of a (type, density) pair a tree has, and neither does the save (see 1e).

Side effect, measured but not changed: because slot +0x28 is no longer SIMGEOM 0x1000beec, mphash's deferred pass
counts the flora layer among the layers that do not walk occupants. It still waits for its list (FastMgr FM_QUEUED),
so the records and their order are the same; it only runs less in parallel. hash_ms_avg 7.7 to 22 ms on this map.

## Cases (run p1)

| case | result |
|---|---|
| Guest without the tree_mix package | its game logs `tree_mix copies ### NOT installed`; refused at the join, `switch SC3NETMOD_TREEMIX_ACTIVE differs (host 1, ...)`; the host keeps hosting |
| Guest with `SC3NETMOD_TREEMIX=0` | refused, the reason names the tree switch |
| Water under the bridge, paired and single line | the police station at the far end is dry before the bridge and with the bridge while the line is unconnected; watered once the near end is joined. 18 and 9 pipe cells kept |
| Single player, `SC3NETMOD_FBPIPEHOLD2=0` | the same two drags lose 8 cells: (101,49) (101,51) (113,49) (113,51) and (121,35) (121,47) (123,35) (123,47) |
| Single player, default | 28 of 28 cells kept on each axis, 24 put back each |
| Europolis 1024, sites A and C | both built, 27 and 21 pipe cells before and after |
| Avenue, along x (host) and z (guest) | 2 rows, 30 pieces, 50 of 50 and 44 of 44 pipe cells kept |
| Boulevard, along x (host) and z (guest) | 3 rows, 45 pieces, 50 of 50 and 44 of 44 kept |
| Road: fbpipe_A, fbpipe_B, fbpipe_Az | 15 pieces each, 29 of 29, 28 of 28 and 28 of 28 kept |
| Road over paired subway lines (guest) | 28 of 28 subway cells kept |
| ONE undo, from host and guest, Road / Avenue / Boulevard | 0 road pieces left, every vertex height and pipe piece as before, on both games |
| Avenue session and Boulevard session, end | boundary 43 each: hash_bad 0 (44 ok), saves equal |
| 1a to 1c: join, planting from both sides, City Properties tree boxes from host and guest | every tree of the map equal on both games, new trees only in the ticked styles, standing trees keep their style |
| 1e: guest killed, fresh game rejoins | 3,269 trees equal on both and 0 changed cell, style, type or density |
| 3: 30 days after the last action | boundary 35: hash_bad 0 (36 ok), last hash equal, saves equal (byte-identical, or only the camera record differs) |

Stock behaviour, not a bug: no tree id is saved. A load draws one of the two ids of a (type, density) pair again (SIMGEOM table
0x100303c8, CreateOccupant 0x1000c882; pairs 12/7056, 7006/7052, 7046/7053, 7054/7055). So the tree checks across a load
compare cell, style, type and density. Every PC draws the same in a session.

## FBPIPEHOLD2: the bug and the fix

`fbpm_slopes` (sc3netmod_forcebridge.c) runs the pipe tool's commit over each run of moved pipe cells. The commit ends in the
tiling rules pass, which goes on to the neighbours of every piece it changed and removes a piece standing on ground with one
raised corner. The old code held each run cell and its 4 neighbours only, so cells further out were lost: the commit on
(102,50) dropped (101,49) and (101,51), and row 2 of an avenue (z 43) dropped (101,41), beyond row 1.

Fix: hold every pipe / subway piece in the run's box grown by 16 cells. A cell that the commit left empty gets its old piece
back, no other cell is touched. (The first round used a radius-2 window. It was too small for Avenue rows.) The switch is an
`SC3*` env, so a session refuses a PC with another setting.

## Players on different versions

The fix changes what a forced bridge over pipes does, so all PCs of a session need the same sc3netmod.dll. The join check covers
it: the manifest holds the SHA-256 of every mod DLL (`manifest_build` / `manifest_compare`, sc3mp_session.c), so a 12-18b PC and a
PC with this build refuse each other. Read in the code, not run with these two versions.

## Not covered

- The City Properties window itself in a session: driven through the calls its OK makes (sc3mp `trees`).
- New City with tree boxes ticked in a session (not a session action).
- Two real PCs: both games ran on one PC over loopback.

## Loading crash at SIMSPR 0x1001CB5C (seen once, open)

Run r18, build with BOTH fixes, host game of the slow start test, normal start. sc3_cityviewiso_plot (0x1001cab9) read the
pointer at view +0x148 while it was still 0; init 0x1001c4a1 sets it, shutdown 0x1001c7cd clears it. The new pipe code runs only
after a forced bridge was built over pipes or subway, and that game's log has no such line. Trigger unknown. Not seen in the 84
starts of r19, r22 and r23, nor in the 14 of p1.

## Pictures (owner_shots, local only, from p1)

`mp_1b_trees_mixed`, `mp_1e_after_rejoin`, `mp_2_fbpipe_A`, `mp_4_avenue_over_pipes`, `mp_4_boulevard_over_pipes`
(`_both_games.jpg`): host left, guest right.

## Files of the pipe fix

- Ships: `re/harness/src/sc3netmod_forcebridge.c` (patch `dev/mptrees/work/pipefix.patch`, worktree `dev/mptrees_pipe/wt`).
- Test only: `sc3mp_cmd.c` line `treedump` (`dev/mptrees/work/treedump_test_only.patch`), `re/tools/netmod/fb_probe.py` (verbs
  `pipes`, `water`), `re/tools/sc3mp/mptrees_test.py` (ignored by .gitignore, needs `git add -f`).
- Logs: `dev/mptrees_pipe/work/p1.log`, `p1/logs`. Frida: one attach per game (14 for 14 games), 0 temp folders left.

---

# Slow start: the 30 s limit in sc3resize (separate fix, for a LATER release)

The owner's decision 2026-12-22: the pipe fix ships first, alone. Nothing in this section is in the pipe-only build.

**Cause.** `lmb_install` (sc3resize_lmbuff.c) waited 300 x 100 ms for the game's DLLs and then stayed off for that run.
Without it SIMSERV 0x1000776e and SIMECO 0x100077d7 keep the stock "tables equal: no replay" branch, so the crime and
pollution per-type tables keep 62 rows where a PC with LMBUFF adds 7 more at every load. The session is then out of sync
from boundary 0 and a resync does not heal it. **It needs a slow HOST**: a slow guest takes the host's tables and stayed
equal over the 3 boundaries compared. 14 more waits had the same limit, and `rz_watcher` above them gave up after 60 s
(HUD, RELOCATE, ROADOVER, ZONEDEMO, NEWREWARD).

**Fix.** One shared wait of 10 minutes (`sc3resize_armwait.c`), still 100 ms per step, no lock, never on the game thread,
ends when the game window is destroyed. `SC3RESIZE_ARMWAIT=30` = the old limits (60 s for `rz_watcher`). One log line when a
block arms later than 30 s. The join manifest carries the real state of the blocks that change simulated state: LMBUFF,
LMLOCK, NEWREWARD, RELOCATE, ROADOVER, ZONEDEMO. Not sim state, no line: PICKER, REWARDLOOK, CIVVAR / CIVSTYLE,
GHOSTPLACE (2 waits), PLACEHINTS, REWLOCK, ROADMENU, HUD. A PC that is still starting is told so and gets in once settled.

**Measured** (runs r19 and r22, same DLLs; 35 s delay setting, 78 s in practice):

| case | result |
|---|---|
| old limit, single player | GHOSTPLACE, LMBUFF, REWLOCK gave up |
| old limit, guest joins | refused: `switch SC3RESIZE_ARMED_LMBUFF differs (host 1, yours 0)` |
| old limit, slow host, join check skipped | out of sync: 3 of 3 hashes bad, 3 resyncs did not heal it |
| new limit, slow host / slow guest | 6 of 6 hashes equal, no resync, in both |
| host or guest still starting | refused with "still starting", joins once settled |
| closing with installs still waiting | r21 1.7 s against 2.5 s, r22 2.6 s against 1.7 s (control) |

A real slow start in r22 (eu1024, PC overloaded): DLLs in after 99.8 s, LMBUFF on at 194.6 s.

**Full runs, none all green:** r19 256 of 258 (two test faults, corrected), r22 253 of 254 (the test gave up on a city
still loading at 600 s), r23 255 of 258
(closing and held-file cases: the PC was overloaded and the test's 5 and 10 minute limits ran out before the menu or the
city was up; every other case passed). The slow start release still needs one all-green run.

**Files:** `dev/mptrees/work/slowstart/slowstart.patch` (applies to main 963bbd68): `sc3resize*.c`, new
`sc3resize_armwait.c` (ignored by .gitignore, needs `git add -f`), `sc3mp_session.c`, 7 lang files. The worktree copy in
`dev/mptrees/wt` is intact. Not changed: sc3perf.c waits 60 s for SIMNTWRK and SIMGEOM.

**Went with it:** ROADOVER was off in every full mod set (slot +0xf0 taken by sc3netmod). Fixed in the next section.

## Next release build `dev/mpnext` (2026-12-22): slow start, water colours, ROADOVER
Main dfa3f132 + slowstart.patch + watersel + the ROADOVER hook under every wrapper (`re/analysis/ROADOVER.md` 2b).
DLLs: sc3resize 0200ee7f42237aa5e7f056a247c6bc81df0be4dd4a007ed923c6915d65571ead, sc3mp
ea55882beb076d719eca6a777ad5974373cc3c31c22a6fb74835485c189b3467, all others as released 12-22. 7 sc3lang files changed.

**Run f2, three parts at once, hashes equal before and after in each:**
| part | checks |
|---|---|
| 1 `close eu avenue boulevard` | 97 of 97 |
| 1 water looks (ws_lab g2), two players with different water | all passed, 0 of 154433 water pixels differ after Original |
| 2 `ro romp late menu nopack` | 131 of 131 |
| 3 `water sp all` | 120 of 124: `water` never ran, its city file was missing (below) |
| 3 rerun `water`, file in place, same DLLs (f2w) | 11 of 11 |

ROADOVER limits: posted drags could not be aimed on the test hill and some banks, so those cases hand exact cells to the drag build.

## Closed: the "frozen" start of f1 (2026-12-22) was a missing test file
f1 start W and f2 part 3 (2 of 2 tries) were all the same test, `water`. Its city `mptrees_water.sc3` was not copied into the new
workspace `dev/mpnext`. The stacks of both f2 starts show the main thread in USER32 `MessageBoxTimeoutA` -> `SoftModalMessageBox`:
an error box waiting for OK. Not a game or mod fault. Every other start in f1, st1 (50) and f2 came up. The f1 start left no
stacks: same test, same missing file, same symptom.
r14's start (existing city, log not kept) is not explained by this and stays a single unexplained case.
