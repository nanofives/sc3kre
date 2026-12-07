# netpack selftest, full run (2026-12-07)

Command (from MAIN): `PROYECTOS_TEST_HUB=off PROYECTOS_TEST_MEM_GB=8 test-slot bash -c 'cd re/tools/netmod && py -3.12 -u netpack.py selftest'`, output teed to `verify/selftest/selftest_raw.log` (local only, NOT gitignored: do not commit it, home paths inside).

Result: **43 pass, 4 FAIL** (47 checks). Total **19374 s (5 h 23 min)** inside the selftest. It has no time limit of its own; the earlier stop was the 1 h background limit. Scratch: `%TEMP%\netpack_selftest_*` (nothing under `stage\`). No game started, no source edited.

Seconds = time since the previous check finished (the log stamps are cumulative). The install round trips dominate: `tree_hashes()` hashes every file of a hard-link copy of MAIN (1.18 to 1.40 M files), 4 passes per mode, 25 to 30 min each.

| # | check | result | s |
|---|---|---|---|
| 1 | U3 merge A+B == B+A, 23 files | pass | 5 |
| 2 | example_blue_road rules == newpiece.py rules_retarget (the game-proven 20029 edit) | pass | 0 |
| 3 | U5 refuses an id with a stock exemplar: example_blue_road variant 1 (id 73): id 73 already has a stock exemplar (Apps/Res/Occupant/OccupantA | pass | 0 |
| 4 | U5 refuses a base on another network: example_blue_road variant 1 (id 20029): base 44 is not in ROAD_GRND_Set.txt (network ROAD) | pass | 0 |
| 5 | U5 refuses an edit whose expect differs from the stock rule: example_blue_road: ROAD_GRND_SimpleRules.txt edit 1 (set_results): rule 15 is { | pass | 0 |
| 6 | U5 refuses two edits of one stock rule (the second sees the first's result): example_blue_road: ROAD_GRND_SimpleRules.txt edit 2 (set_result | pass | 1 |
| 7 | U5 refuses a rule index past the stock file: example_blue_road: ROAD_GRND_SimpleRules.txt edit 1 (set_results): stock rule 100000 does not e | pass | 0 |
| 8 | U5 refuses a PNG whose size differs from the base frame: example_blue_road variant 1 (id 20029): z0_r0.png: image is 7x5 but this record is  | pass | 0 |
| 9 | U7 final-stage result at a neighbour dir (2) and a Simple result at dir 16: FUN_10016327 never checks result dirs: accepted, netrules lint r | pass | 3 |
| 10 | U7 final-stage condition at diagonal dir 5: the 3x3 collector reports it (FUN_1001a056): accepted, netrules lint reports the same 0 finding( | pass | 2 |
| 11 | U7 ComplexRules selector 5: WARNING never-matches, merge passes: accepted, netrules lint reports the same 1 finding(s) | pass | 3 |
| 12 | U7 ComplexRules selector 0x100 and 0: no selector finding: accepted, netrules lint reports the same 0 finding(s) | pass | 2 |
| 13 | U7 a rule shadowed by stock rule 15 (bare, selector 10): WARNING shadowed, merge passes: accepted, netrules lint reports the same 1 finding( | pass | 3 |
| 14 | U7 a result dir 24 (zero offsets at 0x10032164 in the FUN_1002205c table): ERROR, refused (manifest.json does not match the schema: | pass | 0 |
| 15 | U7 netpack_rules.records refuses dir 24: U7: dir 24 is outside the 25-entry table FUN_1002205c reads at 0x10032134 (0..23, 255 = se | pass | 0 |
| 16 | U7 every record rulecheck accepts the schema accepts, dirs both ways | pass | 0 |
| 17 | U7 a `4,0` rule is an ERROR misparse (ROAD_GRND_SimpleRules.txt rule #15 (line 74): the game reads this file as 429 rules, its `) | pass | 1 |
| 18 | U8 Collapse.txt parse + render == stock bytes (19 groups) | pass | 0 |
| 19 | U8 HWAY_GRND_Bridges.txt parse + render == stock bytes (4 records) | pass | 0 |
| 20 | U8 POWR_GRND_Bridges.txt parse + render == stock bytes (2 records) | pass | 0 |
| 21 | U8 RAIL_GRND_Bridges.txt parse + render == stock bytes (2 records) | pass | 0 |
| 22 | U8 ROAD_GRND_Bridges.txt parse + render == stock bytes (8 records) | pass | 0 |
| 23 | U8 example_bridge_style: 10 ROAD records, crossings of 1..5 cells pick the pack's records 6 / 7, 6..9 stock 4 | pass | 3 |
| 24 | U8 example_bridge_style: the variants join their bases' Collapse.txt groups (20087 in group 4, 20088 in 1 and 4) | pass | 0 |
| 25 | U8 refuses a span of 21 (20-slot stack buffer): manifest.json does not match the schema: | pass | 0 |
| 26 | U8 refuses a ramp list of 6 (5-slot buffer): manifest.json does not match the schema: | pass | 0 |
| 27 | U8 refuses an empty pad list (B[0] is read): manifest.json does not match the schema: | pass | 0 |
| 28 | U8 refuses a piece that is not in ROAD_GRND_Set.txt: ROAD bridges (example_bridge_style): e piece 44 is not in ROAD_GRND_Set.txt (merged), s | pass | 2 |
| 29 | U8 refuses axis 2 on a road (0..1): ROAD bridges (example_bridge_style): axis 2; the ROAD builder reads 0..1 | pass | 3 |
| 30 | U8 refuses a PIPE bridge (FUN_10017f98 loads 4 files): manifest.json does not match the schema: | pass | 0 |
| 31 | U8 refuses a delete whose expect differs: ROAD bridges (example_bridge_style): stock record 0 is {'axis': 0, 'min_len': 18, 'a': [[16067, 2] | pass | 2 |
| 32 | U9 example_hway_variant: Convert rows 20073/s -> 73/s, no stage rule places 73 any more, 20073 in the Set | pass | 2 |
| 33 | U10 blue crossing: table line 20029 69 20069, 20069 inherits 69's RAIL Set and ROAD Protected membership | pass | 2 |
| 34 | U10 refuses a crossing over a piece no package declares: example_blue_crossing crossing {'over': 20029, 'crossing': 69, 'piece': 20069}: ove | pass | 1 |
| 35 | U10 refuses a replacement that is not a variant of the crossing piece: example_blue_crossing crossing {'over': 20029, 'crossing': 67, 'piece | pass | 2 |
| 36 | U6 export-art -> png_dir re-import: 20 frames, decoded pixels identical to the stock frames | pass | 0 |
| 37 | U11 80x50 frame + anchors.json -> record 80x50, anchor (8, 31, 72, 19); shared-record split not exercised (road 29 shares no record) | pass | 1 |
| 38 | U12 first_pass false -> flags 0x0, true -> 0x80; taller frames with the bit kept warn: U11: 1 frame(s) are taller than the source frames but | pass | 1 |
| 39 | U1 overlay: nothing under Apps changed after installing both | pass | 6284 |
| 40 | U4 overlay: id clash refused (variant id 20029 is declared by both clash and example_blue_), tree unchanged | FAIL | 1514 |
| 41 | U1 overlay: tree byte-identical after install A, B, uninstall B, A (1177170 files) diff ['dev/bridgemat/inst/obj_sc3netmod/sc3netmod.obj', ' | FAIL | 1449 |
| 42 | U1 overlay: mods\ removed with the last package | pass | 0 |
| 43 | direct: 23 file(s) under Apps written | pass | 6481 |
| 44 | U4 direct: id clash refused (variant id 20029 is declared by both clash and example_blue_), tree unchanged | FAIL | 1476 |
| 45 | U1 direct: tree byte-identical after install A, B, uninstall B, A (1400343 files) diff ['verify/selftest/selftest_raw.log'] | FAIL | 1530 |
| 46 | U1 direct: mods\ removed with the last package | pass | 0 |
| 47 | U2 the 13 stock files the packages replace are unchanged in the hard-link source | pass | 0 |

## Failures: all 4 are the test's own tree-hash comparison, none points at a package or at install code

Mechanism: `cmd_selftest` hard-links the whole of `stock_root` (= `paths.game_root()` = MAIN) into `%TEMP%`, then compares `tree_hashes(t)` before and after. `tree_hashes` skips only `re` and `.git` at the root, so `dev\`, `stage\` and `verify\` are hashed too. Hard links share bytes with MAIN, so any session that rewrites one of those files in place during a 25 to 30 min pass changes the hash.

- **U1 overlay, byte-identical after install/uninstall** (at 9286 s): diff `dev/bridgemat/inst/obj_sc3netmod/sc3netmod.obj`, `dev/bridgemat/inst/sc3netmod.dll`, `dev/bridgemat/tree/Apps/obj_sc3mods/sc3mods.obj`, `dev/bridgemat/tree/Apps/sc3mods.dll`. The child `bridgemat` rebuilt its mods meanwhile.
- **U1 direct, byte-identical** (18773 s): diff `verify/selftest/selftest_raw.log`. My own tee log, written inside MAIN during the run. My mistake: it should have gone outside MAIN.
- **U4 overlay and U4 direct, id clash refused, tree unchanged** (7837 s, 17243 s): the refusal itself worked (`variant id 20029 is declared by both clash and example_blue_...`, raised inside `merge` before any write, `netpack.py` line 1759), but `tree_hashes(t) == mid` was false. The check does not print the diff, so the changed file is not shown. Same mechanism as the U1 failures is the likely cause; not proven.

All other checks passed: U1 overlay Apps unchanged, U2 stock files unchanged in the link source, U3, U5 to U12, direct-mode Apps writes, `mods\` removed at the end of both modes.

## Suggested follow-up (not done)

- Exclude `dev`, `stage`, `verify` from the link and from `tree_hashes`, or link only `Apps`, `Cities`, `Buildings`, `Scripts` and the root files. That would also cut the 5 h to minutes.
- Rerun U1 and U4 after that change, or with other sessions idle, to turn the 4 FAILs green.

## Run 2 (2026-12-07, patched `netpack.py` in worktree `dev/selftestfix/wt`)

Command (from the worktree): `PROYECTOS_TEST_HUB=off PROYECTOS_TEST_MEM_GB=8 test-slot bash -c 'cd re/tools/netmod && py -3.12 -u netpack.py selftest'`, log outside the checkout.

Result: **47 of 47 pass, 0 FAIL, total 87 s** (run 1: 19374 s, 43 pass, 4 FAIL). Every check of run 1 reports the same name and result, and the four former FAILs are now `ok` (U1 overlay and direct byte-identical over 3692 files, U4 overlay and direct tree unchanged). Round trips take 85 s instead of 5 h.

Change (uncommitted, `re/tools/netmod/netpack.py`, CRLF kept, +29 / -4):
- `link_game()` hard-links only `Apps`, `Buildings`, `Cities`, `Scripts` (with `link_tree.skip`) instead of `link_tree.link()` of the whole checkout.
- `tree_hashes()` hashes only those folders plus `mods`, ignoring root files and `dev`, `stage`, `verify`, `re`, `.git`.
- The U4 "tree unchanged" check prints the first differing paths (`first_diffs`) when it fails.
