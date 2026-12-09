# STATUS rel1208b - point release sc3mods-2026-12-08b (prep only) - DONE, ready to publish

## goal
Prepare sc3mods-2026-12-08b from main 17362dd2: 12-08 with only `Apps\sc3resize.dll` replaced (menulbl2 fix).
Orchestrator publishes (push, LAN, GitHub). Record: `verify/mods_release_1208b/RESULTS.md`.

## verdict
Ready. `stage/sc3mods_2026-12-08b.zip` 688,396,348 bytes, 1,190 entries, testzip clean, SHA-256
3EE8ED36600E6580CDB5559652E6C0D3AB4FAA1B7B81BB20F3F6F2BD64406BC9. vs 12-08 zip: 2 changed (sc3resize.dll, README.txt),
0 added, 0 removed, extras unchanged. `stage/release_1208b` (label 2026-12-08b) vs LAN 12-08: 1 changed, 0 added,
0 removed. Jotti 0 of 13 (job peyff22axy).

## built
13 DLLs from 17362dd2 in `dev/rel1208b/build`. The 12 others differ from 12-08 only in the VERSIONINFO date, so the 12-08
bytes ship. New sc3resize.dll SHA-256 913645ca...a09fc3.

## proven game-side vs static only
Game-side on the staged files: menu x1.5 (es) and Auto 1829x1141 (en): New City Options, Load City, Preferences, Styles,
Multiplayer, Exit box clean, labels sharp again at the menu, hover works. New City Huge 512 + 2 min at speed 4. A save
made by the 12-08 build loads and runs (4583 of 4583 variant tiles restored). 0 REFUSE / FAILED. Handled faults: 23 per
session, the same with the 12-08 build (older than this fix).
Not opened here: Starter Town, Play Scenario, Real City Terrain (checked by menulbl2).

## blocked on
nothing

## files owned (no commit by me)
- re/sessions/STATUS_rel1208b.md
- verify/mods_release_1208b/{RESULTS.md, NOTES.md, notes_head.md, readme_new_in.txt, manifest_compare_vs_lan1208.txt,
  check_staged_stock.txt, zip_check.txt, zipsync.log, mkzip.log, stage.log, jotti.log, jotti_results.json}
- verify/mods_release_1208b/work/{start.sh, mkreadme.py, zipcmp.py, maskpath.py, jotti.py}
- local only: verify/mods_release_1208b/{owner_shots, logs, work/shots}
- stage (gitignored): stage/release_1208b, stage/sc3mods_2026-12-08b.zip, stage/bins_1208b, stage/zip_1208b

## game-harness need
none now (no game running, claim released).

## asks of other sessions
none
