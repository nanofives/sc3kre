# STATUS pendtests (round 2026-12-09 part 2): tests never run this round

Workspace `dev\pendtests\{wt,tree,inst}` (branch child/pendtests, main 743a9fba). Tests only: no source changed. Results:
`verify/pendtests/RESULTS.md`. Pictures: `verify/pendtests/owner_shots/` (49 JPEG, local only).

## goal
Run the five cases the earlier streams left untested: boulevard + chooser + price, undo / redo of a picked bridge, optional looks
of `extras\bridge_looks`, crossings under bridges on a 1024 map, tool panel with the Mover and non-square plops.

## verdict
All five run. Pass: 1 (boulevard), 2 (undo / redo, single road and avenue), 3 (7 of 7 extras looks, plus the refusal reason),
5 (Mover real, non-square synthetic). Case 4: x axis 12 of 12 and z obelisks 4 of 4 pass on Big One; z towers / lamps fail on
Big One (7 of 8 bridges not built, 1 built without a crossing) while the same cases pass 4 of 4 on the small map.
Two release-stage findings: `bridgeprice.ini` + chooser pictures missing from the stage, and the staged `bridge_underpass`
is 0.3.0 (0.4.0 not staged), so no decorated or extras look has a crossing in a release built from the current stage.

## built
Nothing in the repo. Tree: main's DLLs (2026-12-09 19:03), by-hand `mods\netmod\bridgeprice.ini` and `bridgepick\*.bmp`, packs +
ledger linked from `stage\src` so `netpack.py` could swap packages: statues -> arch_green, underpass 0.3.0 -> 0.4.0.

## proven game-side vs static only
Game: everything in RESULTS.md (cases 1, 2, 3, 4 except the z-axis failures' cause, 5 Mover). Synthetic: case 5 non-square (armed
stock 1x1 reward, tool +0x117 written to 2). Not run: a real non-square plop (needs the SC4 importer test models), Mover
cancel with Escape (posted VK_ESCAPE did not cancel with this driver), a real Road tool drag on Big One, multiplayer.

## blocked on
nothing

## files owned
`verify/pendtests/RESULTS.md`, `re/sessions/STATUS_pendtests.md`, `verify/pendtests/work/*` (pt_manual.py, pt_drive.py, look.py,
look_test.sh, look_finish.sh, undo.py, snap.sh, ub_lab_pt.py, pt_ns.py, plans and result JSON). New files only.

## game-harness need
none left (my game stopped; harness claim was held by bpfps all session, my games ran from my own tree with Frida only, no
sc3probe build or injection).

## asks of other sessions
- Orchestrator / release: stage `bridgeprice.ini` and the 16 chooser pictures, stage `bridge_underpass` 0.4.0 and rebuild the
  extras folders from the main packages before the next release (findings 1 and 2).
- Someone with the z-axis forced bridge code: Big One z axis towers / lamps (finding 3, repro in RESULTS.md).
- `dev\pendtests` stays until the orchestrator removes it (`sc3dev.ps1 remove pendtests`, not `prune`): its tree is not a release stage.
