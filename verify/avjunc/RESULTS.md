# avjunc round 2026-12-10: avenues reverting near a new road (item 4), avenue x diagonal avenue junction (item 3)

Round `re/sessions/ROUND_2026-12-10_owner_tests.md`, items 3 and 4 (owner_03 / owner_04, local only). Workspace
`dev/avjunc` (branch child/avjunc from main 4539d678, not committed). Flat sandbox `xsect_sandbox_clear.sc3`, posted
input and game-thread calls only, windowed. Cell dumps and logs: `verify/avjunc/lab/` (local evidence, not for the repo:
the logs hold full paths).

## Verdict

| item | cause | fix | proof |
|---|---|---|---|
| 4 avenues turn two-way when a road is built nearby | DAV's main pass runs before AVX and AVL and asks `avl_band_ok()` whether the straight avenue a diagonal crosses or bends into converts. That predicate reads the grid as it stands, so a new stock 43 crossing on that avenue (AVX boxes it later in the same pass) reads "two-way". DAV then reverted the whole diagonal (or gave it the DAVTWO two-way look), AVL found the crossing gone and refused the straight bands on both sides, and the post-AVL pass agreed | **DAVKEEP** (`sc3netmod_dav.c`, `SC3NETMOD_DAVKEEP=0` off): a band whose cells already hold exactly what DAV would write is kept on the main pass when that prediction is its only refusal; the post-AVL pass (AVL's real decision, `avl_dir`) still decides | A/B below: 145 / 86 cells changed away from the road before, 0 / 0 after; save + reload 0 / 0; bulldozing the road gives back the exact cells; old save loads identically |
| same cause for NEW bands (diagpanel finding 1) | a straight avenue drawn between a road and a diagonal bend in one edit: DAV predicted two-way, wrote DAVTWO twins, AVL refused the straight band at the twins | **DAVDEFER** (`SC3NETMOD_DAVDEFER=0` off): in an edit pass a changed band with only that refusal is written one-way and the post-AVL pass decides (it reverts or gives the DAVTWO look when AVL really refuses) | item 5 layout below: twins 18 -> 0, the straight part one-way |
| 5 avenue x avenue boxed only after reload (diagpanel finding 2, orchestrator) | `avx_run` reads the grid once and decides every box on it. The avenue crosses a straight avenue and, two cells on, a road, in one edit: the road crossing is still stock 43 when the avenue x avenue box is judged, so it is not found; AVX then boxes the road crossing only. The load run sees the road box already there and boxes both | **AVXTWICE** (`sc3netmod_avx.c`, `SC3NETMOD_AVXTWICE=0` off): in an edit, a run that wrote cells runs once more on the grid it left | box at the edit (20807 / 21772 / 21773 / 20800), all 54 straight cells one-way, edit vs save + reload 0 of 128 cells differ, load writes 0 |
| 3 "this intersection" (owner_03) | the junction converts in every orientation (12 shapes below). Its paved box sampled stock 43's interior folded every 160 lane units; 43's blotches, a third of a cell wide, repeated over the 2 x 4 cell box as a grid of grey squares | box asphalt repainted (`diagave_paint.SmoothStock`): 43 high-passed (radius 1.2 px at zoom 4, grain clamped to +-8 levels) around road 29's lane asphalt, so the box matches the roads entering it. diagonal_avenue 0.9.1, art of 36 pieces 20553..20588 only (ids, lanes, templates unchanged) | in game, 4 views, 12 shapes, reload, stock game |

Deciding code: piece writes go through the game's writer FUN_10008919 (SIMNTWRK 0x10008919) and the stock retile
FUN_100151f1 (manager vt+0xb0); the pass order is `rb_pass` (sc3netmod_rbt.c: dbv, dav, avx, bv, rbt9, hwave, avl with
its post phase), the predicate `avl_band_ok` (sc3netmod_avl.c), the refusal `STRAIGHT_OK` in `dav_pass`.

## Item 4: repro and A/B (verify/avjunc/item4.py, run_item4.sh)

Two shapes, snapshots of piece.state over a 61 x 61 cell neighbourhood before and after each step:
- cross: straight avenue A along z (x 65/66) crossed by a 30-row diagonal avenue D; then a lone road touching nothing;
  then one road crossing A 19 rows from the junction.
- bend: D (16 rows) bending into a straight avenue C along z (x 141/142); then a lone road; then one road crossing C
  20 rows below the bend.

"near" = within one cell of the new road; "far" = anything else.

| run | lone road: near / far | road across the avenue: near / far |
|---|---|---|
| fix off (`SC3NETMOD_DAVKEEP=0`), cross | 5 / 0 | 35 / **145** (D back to the stock 43 / 11203 ladder, A two-way on both sides) |
| fix off, bend | 5 / 0 | 35 / **86** (D DAVTWO look, C two-way) |
| DAVKEEP, cross / bend | 5 / 0, 5 / 0 | 35 / 0, 35 / 0 |
| DAVKEEP + DAVDEFER, cross / bend | 5 / 0, 5 / 0 | 35 / 0, 35 / 0 |

Fix-off log (cross): `dav: edit: band axis 0 from (50,50) with 0 junction cell(s), 1 crossing(s) left to the stock
tiler: the straight avenue it crosses stays two-way`, then `avl: edit: band along z from (65,79) rows -11..5 stays
two-way: ... back end (65,67) 11204.1 + (66,67) 39.2 is not a U-turn pair`, `avl: edit pass ...: 6 cell(s) written,
15 reverted`. With the fix: `dav: edit: band axis 0 from (50,50), 30 row(s), unchanged: the straight avenue it crosses
at (65,67) reads two-way before the other blocks wrote - kept, the post-AVL pass decides (DAVKEEP)` and
`avl: edit: band along z from (65,79) rows -12..5 -> one-way (ends: join or edge / join or edge)`.
In the fix-off run the drag call did not answer for 120 s (the DAV revert ran during it); with the fix it answers at once.

Orchestrator's checks (fix on):
1. Save + reload (`item4_checks.py save` / `reload`): both shapes 0 cells differ from the state as saved; load pass
   `dav: load: ... 0 written`, `avx: load run: ... 0 cell(s) written, 0 reverted`.
2. Bulldoze the crossing road (posted bulldozer, `roadover_drive.py`, the two cells it shares with the avenue kept):
   both shapes 0 cells differ from the state before the road. (`nb_drive remove` answered "removed" and left the
   cells: do not use it for this.)
3. Old save `stage/sandbox_1117c/xsect_sweep_built.sc3` (11-17 build, avenue x diagonal crossings and T's): 3,855
   network cells, fix off vs on **0 differ**; DAVKEEP / DAVDEFER never fire at load. That save is older than the
   current packages, so the load pass upgrades it in both runs alike (DAV 194 cells written over 90 bands, AVL 128).
   A save made by this build reloads with 0 written (check 1).

## Item 5 and DAVDEFER: diagpanel's layout (verify/avjunc/item5.py)

Read from diagpanel's grid (`verify/diagpanel/work/grid_before_save.txt`): straight avenue x 128/129 (z 20..45), road
x 132, then a bent avenue as two drags (rows z 24 / 25 from x 122, then the diagonal staircases to z 30 / 31).

| switches | S x bent avenue crossing | straight cells 11204 / 21700 | DAVTWO twins | log |
|---|---|---|---|---|
| all off (as main) | stock 43 / 39 | 60 / 0 | 18 | `avl: ... band along x from (134,24) rows 0..5 stays two-way: forward end (140,24) 21835.0 [claimed] ...`; `band along z from (128,21) ... forward end (128,23) 39.2 + (129,23) 39.0 is not a U-turn pair` |
| DAVKEEP + DAVDEFER | stock 43 / 39 | 48 / 12 | 0 | `dav: ... (DAVDEFER)`, `avl: band along x from (134,24) rows 0..5 -> one-way` |
| + AVXTWICE (default) | AVX box 20807 / 21772 / 21773 / 20800 | 0 / 54 | 0 | `avx: edit run: 2 junction box(es), 0 corner junction(s), 18 cell(s) written` (second run) and every band `-> one-way` |

Save + reload of the last: 0 of 128 cells differ, `avx: load run: 2 junction box(es) ... 0 cell(s) written`,
`avl: load pass ... 0 cell(s) written`. Picture `owner_shots/item5_before_after.jpg`.

## Regression: the 77-case junction sweep (verify/avjunc/sweep.py = orthfix's driver, compare.py)

Fresh sandbox per run, every case built in order, then every slot re-read at the end.
- base (`SC3NETMOD_DAVKEEP=0 SC3NETMOD_DAVDEFER=0`, build without AVXTWICE) vs DAVKEEP + DAVDEFER: **77 same, 0 changed**
  (DAVKEEP fired 2 times, DAVDEFER 3 times).
- base vs DAVKEEP + DAVDEFER + AVXTWICE: **77 same, 0 changed**.
Some drags got no reply within 90 s in both configurations (the driver carries on; the cells were still identical).

## Item 3: every orientation, new box art (verify/avjunc/item3.py)

12 shapes: the crossing (X) with the straight avenue along x or z and the diagonal on axis 0 or 1, and the T (diagonal
ending on the straight avenue) in those 4 combinations from either side. All 12 convert with a DAV template
(`1 crossing(s)`), every straight avenue cell one-way 21700, no stock 43 / 39 left, in the order straight first.
owner_03 is the T seen in a view where the diagonal runs across the screen: the box is 2 x 4 cells there.

Pictures (`owner_shots/`, JPEG 1400 px; item 4: `item4_before_after.jpg`): `item3_T_before_after.jpg`, `item3_X_before_after.jpg` (4 views, 0.9.0 above,
0.9.1 below), `item3_all12_after_view2.jpg`.

- Save + reload: 12 shapes, 1,206 variant tiles, 0 cells differ, load pass 0 written.
- Stock game (`sc3dev run -Stock`): the save loads, the shapes draw as stock pieces (two-way 11204, 43 ladder).
- Lanes: unchanged from 0.9.0 (every non-art file of the pack identical except manifest.json): straight through and
  all 8 turns per crossing kind, checked offline by avdiag (19,336 joins, 0 problems). **Not run: cars through the
  junction in game** (the sandbox has no population).
- Repaint method proven: `diagave.py xrepaint --check` with the old asphalt reproduces the shipped frames byte for byte
  (360 / 360 frames, kinds TSX, XSZ).

## Files

Worktree `dev/avjunc/wt` (uncommitted):
- `re/harness/src/sc3netmod_dav.c`: DAVKEEP + DAVDEFER blocks; `re/harness/src/sc3netmod_avx.c`: AVXTWICE (avx_run
  wraps the old body, now avx_run1). Gitignored path: `git add -f`.
- `re/tools/netmod/diagave_paint.py`: `SmoothStock`, `paved()` uses it (`DIAGAVE_PAVE_SMOOTH=0` = old asphalt).
- `re/tools/netmod/diagave.py`: `xrepaint` command.
- `re/tools/netmod/examples/diagonal_avenue/manifest.json` (0.9.1), `README.md` (box asphalt paragraph).
- (Tracked `re/tools/netmod/__pycache__/*.pyc` rewritten by tool runs were restored: not changes.)

MAIN: `verify/avjunc/{item3,item4,item4_checks,item5,defer,dumpall,sweep,compare}.py`, `run_item4.sh`, `run_sweep.sh`,
`launch.sh`, this file. New art (gitignored): `dev/avjunc/work/diagonal_avenue/art/<20553..20588>/`.

Release step (not done): copy those 36 art folders and the 0.9.1 manifest into `stage/src/mods/netmod/packs/diagonal_avenue`
and run `netpack.py remanifest <pack with the 0.9.1 manifest> --tree stage/src --allow-tree` (one rebuild; done this way
in `dev/avjunc/tree`, log `dev/avjunc/work/remanifest1.log`).

---

# Earlier stream: avjunc: junctions on one-way avenues (milestone 2, built, 2026-10-19)

Plan `verify/avjunc/PLAN.md`; conventions `re/analysis/AVENUE_LANES.md` (avcore). Built on child/avcore 4c7e510. Owner
sheet `MAIN\verify\avjunc\owner_shots\avjunc_sheet.png` (game), plan `avjunc_plan.png`. Test tree
`Simcity_stock_avjunc`, instance `inst_avjunc`, packages avenue_lanes (avcore) + avenue_junctions.

## What was built

| part | file |
|---|---|
| lane model (box cell edge modes -> lanes, matrix, curves) + plan sheet | `re/tools/netmod/avjunc.py` |
| the rule, offline twin of the C block (segments, runs, boxes, spans, noses, modes, demotion, validation), city scan and edge check | `re/tools/netmod/avjunc_rule.py` |
| package builder: piece table, lane specs, curves, art, manifest, table lines, lane check | `re/tools/netmod/avjunc_build.py` |
| the AVX block, reworked (avx_run before AVL, avx_post in avcore's post-AVL phase, slot AVL_POST_AVX) | `re/harness/src/sc3netmod_avx.c` |
| package: 61 box pieces + 7 noses, table lines `avxm` / `avxn` (key `avenue_junction_lines`) and `avlj` (avcore's `avenue_lines`) | `re/tools/netmod/examples/avenue_junctions/` (`avjunc_pieces.json`, `box_*.lanes.json`, `nose_*.lanes.json`, `manifest.json`) |
| shared files, marked `task avjunc` | `sc3netmod.c` (table_read skips avxm / avxn), `netpack.py` + `netpack.schema.json` (key `avenue_junction_lines`) |

Pieces: box cells 20805..20809, 20812..20849, 21750..21767 (61, one per outline x modes, saved as 43 / 39 / 11203 / 29
by their closed edges); one-way noses 20800 (no nose) 20801 (E) 20802 (W) 20803 (both) with avcore's 21700 lanes;
two-way noses 20810 / 20811 (AVX's) and 20804 (both). 8 new curve shapes 23700..23707, every lane spec without path
keys and `"mirror_uk": false`.

Changes from the plan: (1) each avenue arm of a box is its own avcore band, so an arm can stay two-way while the
others convert: its edges turn two-way (T); a row / column keeps its one-way flow while any arm of it is one-way
(this keeps the piece count at 61; every movement the two-way arm offers still exists). (2) A box is written only if
every one-way / two-way combination of its arms has a declared piece. (3) Validation: a box whose edges do not meet
its neighbours (all arms one-way) is left stock, the rule re-runs. (4) Every piece saves as its base (no
`avx_save_id` override).

## Offline (15 shipped cities, `avjunc_rule.py check`, `avjunc_build.py check`)

- Boxes after validation: Berlin 415, London 378, Liverpool 243, Madrid 246, Frankfurt 169, Moscow 154, Seoul 147,
  Sacramento 64, Craterville 20, Madison 10 (dropped by validation: 20 / 36 / ... / 4).
- Edge check with avcore's band decisions (twin of its rule, an APPROXIMATION): 50,121 edges meet, 67 do not; all 67
  are stock-identical (a stub road that does not connect, a two-way nose at the map edge).
- Lane specs compile in ENGLISH and English-UK, every lane on a ground (y 0) curve whose end points are the lane's,
  every node has an edge; one-way noses meet avcore's 21700 in all four states, both languages (`avlanes.check`).

## In game

| step | result |
|---|---|
| lab: avenue A (rows 20 / 21) drawn, then a road x avenue, a road T, avenue B crossing (avenue x avenue) and ending on a road, avenue C ending on A | every kind boxed (20805 road x avenue, 20805 / 20806 road T, 20807 x4 ring, 20809 / 20808 / 20807 avenue T, 20812 / 20813 avenue ends on a road), one-way noses beside each box, avcore converted every band (U-turn ends 21701) |
| bug found: AVX reverted boxes and noses outside the seeds of a pass; the revert's retile spread into avcore's converted cells | fixed: reverts only within the edit box + 2 (whole map on load) |
| bug found: the link cells of a crossing avenue (stock T pieces between a box and its straight halves) did not become noses when the box was found from the other avenue | fixed in twin and C: noses also chain out of the crossing spans |
| save | `76 variant tile(s) written as base`; read offline: only stock ids (box cells 43 / 39, noses 11204) |
| reload (lab3_saved) | `load: all 76 variant tiles restored`, load pass converts all bands, avx_post via avcore's post-AVL phase writes nothing more |
| a game WITHOUT sc3netmod (inst_nomod: mods_launch + sc3resize only, PID 21920) on that save | loads stock pieces only (cells 40..76 x 10..36: 11203 8, 11204 84, 11225 5, 29 23, 39 5, 43 9), a sane stock layout (`game_nomod_z3_r0.png`) |
| bulldoze the road T's arm | the T box goes back to stock and avenue A runs one-way through (21700) |
| Seoul load | 150 junction boxes, 106 bands one-way (avcore 1,250 cells; 1,482 with its crossing variants installed), no exceptions |
| Seoul traffic (hwtraffic_probe) | failed trips per full sim month (month 1 after load is partial and not counted): PID 54208 months 2..4 2.05 / 2.02 / 1.91%; PID 41944 month 2 1.59%; PID 47568 month 2 2.12% (probe attached to the running game). Light, one game each (M1's stock-matrix arm: 1.74..2.36%). LANEDENSITY ran 2.08 M evaluations on the variants in one 18-minute game |

### Test trap: Frida hooks installed while paused, then unpaused by the probe

Not a defect of the pieces. Several Seoul games went "Not Responding": a true deadlock (CPU time flat; the main thread
in the street sim's car move STRTSIM FUN_1001b680 / FUN_10018750 -> sprite vt+100 -> SIMSPR -> SIMCITY FUN_1000d310
EnterCriticalSection; two SIMSPR render threads waiting on locks; Frida stacks via `avjunc_stacks.py`). Every hang had
the same sequence: a Frida probe hooked into the game while it was paused (hwtraffic_probe, or a segment tracer), then
unpaused by the probe's `--start`, with one-way junction pieces or avcore's U-turn end on screen at zoom 4. Seoul
copies, test tree Simcity_stock_avjunc, one run each:

| PID | build | view (camera, zoom 4) | Frida | result |
|---|---|---|---|---|
| 54208 | full | box (50,130) | probe --start, then camera call | hang |
| 21768 | full | box (50,130) | probe --start | hang |
| 70424 | AVX + AVL off | (50,130) | probe --start | no hang, 1 month |
| 22968 | AVX on, AVL off (two-way boxes) | (50,130) | probe --start | no hang, 1 month |
| 58120 | full | plain 21700 stretch (22,42), then box (50,130) | probe --start | no hang 1 month, then hang |
| 35512 | full, new curves sort id 0 | box (50,130) | probe --start | hang |
| 7468 | full | avenue ends on a road (33,130), then ring (61,63) | probe --start | no hang 1 month, then hang |
| 5460 | full, box flag 0 | ring (61,63) | probe --start | hang |
| 32452 | full | ring (61,63) | segment tracer + keys | hang |
| 41944 | full, ring left lanes off the radius-80 left | ring (61,63), (50,130), then U-turn (51,63) | probe --start | no hang 1 + 2 months, then hang on the U-turn |
| 15660 | same lanes as 41944 | ring (61,63) | probe --start | hang |
| 47568 | full, original lanes | ring (61,63) 7 min, U-turn (51,63) 5 min, speed 2 by keys | none; then hwtraffic_probe attached to the RUNNING game (2 months) | no hang (2.08 M LANEDENSITY evaluations) |

The single-run bisect first pointed at the radius-80 left-turn curve; 15660 (same lanes as the passing 41944) hung, and
47568 ran clean with no probe hooked at unpause, so that reading was noise. Why hooks installed while paused plus an
unpause deadlock is [UNCERTAIN]. Rule: attach Frida probes after the sim is running, not with `--start` from paused.
The delivered lanes are the original ones (left lane to left lane).

## Rebuild on child/avcore 0b189f8 (merge 2936359): curve sort ids

hwlanes now writes the curve record's trailing u32 (path sort id) by height. Rebuilt and reinstalled avenue_lanes +
avenue_junctions in the test tree: avjunc_build check PASSED; installed overlay VPATHATT, ENGLISH and English-UK: my
shapes 23700..23707 (32 records each) all sort id 0 (stock flat curves: 0); 16 records with 2 are avcore's slope
shapes 23604..23607 (heights -512 / -256 to 0). No change to any tracked avjunc file (the sort id is written at
install). Seoul, PID 17124, nothing hooked, speed 2 by keys, 180 s: 150 boxes / 1,482 avcore cells on load, no hang,
LANEDENSITY 620,983 honoured steps, trips through box cells (20813 at (33,130): exits on several sides, 0 wrong-way)
and noses.

## Not done / open

- Cars keeping their lane through a box was not traced car by car (the shots show traffic on converted avenues and
  junctions; lanes meet by construction, offline check above).
- English-UK not run (no English-UK install here); lane specs compile there.
- Avenue corners (PLAN 6.3) and diagonal joins (avdiag) still refuse the bands that touch them.
- Owner calls: the box look (AVX's), the one-way ring for avenue x avenue.

## Corner junctions (2026-10-19, on child/avjunc 5af604d = avcore ea549c3)

Avenue corners whose OUTER cell is a stock T 39 / X 43 with plain roads (29) leaving its outside (avcore's scope:
"T with one road" 110 ends, "X with two roads" 30). avcore writes the inner bend 21726 and the two halves 21700 and
accepts the outer cell when it holds an avlj-declared piece; AVX owns the outer cell.

| piece | outline / modes (N E S W, state 0) | base, art | avlj |
|---|---|---|---|
| 21768 | ACAA / ICTO (T) | 39, stock 39's | I..O |
| 21769 | ACAA / TCOI (T) | 39, stock 39's | ..OI |
| 21770 | AAAA / ITTO (X) | 43, stock 43's | I..O |

Lanes (`avjunc.cell_lanes(corner=True)`): the avenue's two lanes turn through the cell lane by lane, the curb lane also
turns onto the road, the road keeps two-way lanes. No new curves, no new art. Rule (`avjunc_rule.corner_at`, C
`avx_corners`): the avenue enters the cell from a half running into it and leaves into a half running away, both
halves' medians toward the inner bend diagonal to the cell; the other sides a connected 29 or closed, at least one
road. The state comes from matching the in / out pattern (not the stock state). avx_run writes it; avx_post keeps it
when avl_dir() is set on both halves, else writes the original stock T / X back (no retile). No avl_corner_ok() dry run
in avx_run: there the boxes and noses ending the group's other bands are not written yet, so a load pass refused
every corner (measured: 0 of 28 in London with it, 10 without).

Offline: 73 such outer cells in the 15 cities (London 28, Frankfurt 15, Liverpool 11, Berlin 9, Moscow 4, Madrid 3,
Sacramento 3) = 141 of avcore's 212 T / X ends (two ends per corner; the rest are "T next to T", bends, others: stock).
Lane check PASSED (ENGLISH + English-UK); 48 seam checks against 21700 (3 pieces x 4 states x both avenue sides x 2
languages): 0 problems. avcore's own check of the letters against its rule: every T fits; the X fits at the state the
writer computes.

In game (London, test tree Simcity_stock_avjunc, sim started by keys, no Frida while paused except the reads noted):

| PID | step | result |
|---|---|---|
| 73196 | before avcore accepted outer cells | 28 corners found and written, all put back to stock in post (fallback works) |
| 32692 | load | 10 of 28 converted (2 x 21768, 5 x 21769, 3 x 21770), each with 21700 halves and 21726 diagonal; avl 1,484 cells (1,302 without the corners); the final build (with the refusal below) 1,468 |
| 63124 | run 5 min, nothing hooked | no hang; LANEDENSITY 2.54 M honoured steps; trips through corner (67,174) 21769: 208 / 136 steps on its two entry sides, 0 wrong-way |
| 55716 / 44956 | load, save at once, reload (full-map reads with a long timeout) | 10 corners, 18 inner bends after reload; every cell present in both reads identical; `load: all 3931 variant tiles restored`; avx run / post 0 reverted |

Two fixes found on the way (both for the whole AVX block, not only corners):
- A reload changed the result: the noses chained from link cells (stock T / X joining the halves) were saved and
  restored as ordinary noses, which then counted as band rows, so segments, boxes and noses changed (London: 104 cells
  reverted on reload, avl 157, corners lost through their all-or-nothing groups). Link noses now have their own ids
  (one-way 21771..21774, two-way 21775..21778, same art and lanes) and stay links; a nose on a straight pair stays a
  band row. Offline reload check (`avjunc_reload.py`): London, Berlin, Liverpool, Madrid, Seoul, Frankfurt: 0 boxes
  lost, 0 cells changing on the second pass (before: London 2 lost, 680 cells).
- A box cell next to a piece whose connections the rule does not know (diagonal road pieces 35, 11211..11214, 14030,
  15138..15141 ...) is now refused (left stock) instead of skipped in validation.

Trap noted again: a Frida camera move with the sim RUNNING also deadlocked one game (PID 32692); avcore saw the same with
a camera call while paused followed by an unpause. Run checks with no Frida attached; move the camera and read cells
only as the last steps, and expect a possible hang there.

Piece table: `pieces` regenerated 57 patterns (all inside the committed 61); the committed table is kept so every id
stays where it was (saved cities store variant ids).

Sheet: `MAIN\verify\avjunc\owner_shots\avjunc_corner_sheet.png` (lanes of the three pieces + London (144,57)).

Corner piece states (avcore's check, 49ddf65): the writer takes the state from the in / out pattern. Over the 73 shipped
corners: every T at its stock state (58 of 58, so the stock 39 art lines up), every X at avcore's k = (inner 11203
state - 1) & 3 (15 of 15). London X corners after reload (final build, full-map read): (144,57), (157,102), (194,125) =
21770.0 with inner 21726.1 diagonal, both bands one-way (21700 runs of 5+ cells, two of them ending at our boxes /
noses). Cars through an X corner were not traced one by one (routing counts were read for the T at (67,174) only).
