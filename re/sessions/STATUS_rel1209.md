# STATUS rel1209: release prep sc3mods-2026-12-09 (from main 63437c23)

## goal

Prepare `sc3mods-2026-12-09` (replaces 12-08b): stage\src with highway_fork + bridge_underpass 0.4.0, bridgeprice.ini and
the 16 bridgepick thumbnails staged, extras\bridge_looks rebuilt with 0.4.0, 13 DLLs from main, selftest, stage
`stage\release_1209`, manifest compare vs 12-08b, zip, Jotti, smoke, NOTES / README / Simtropolis post. No push, no gh
release, no LAN deploy, no `stage\release` swap (orchestrator).

## verdict

**Ready to publish.** `stage/sc3mods_2026-12-09.zip`: 985,322,418 bytes, 1,546 entries, testzip clean, SHA-256
BF2833D8B4BE5EFA702E98498940B7BA6C952B504E6F9B49693697D125CBBDCF. Record: `verify/mods_release_1209/RESULTS.md`
(publish commands in section 10).

## built

- 13 DLLs from main 63437c23 (`stage/build_1209`), 4 changed vs 12-08b (sc3resize, sc3netmod, sc3mp, sc3undo), 9 shipped
  as the 12-08b bytes (`stage/bins_1209`).
- `stage\src`: highway_fork 1.0.0 installed, bridge_underpass 0.3.0 -> 0.4.0, remanifest changed nothing, validate exit 0
  for both, selftest 47 ok. Backup `stage\src_backup_rel1209` (53,712 files).
- `stage/release_1209` (label 2026-12-09, 3,814 files): stager + `work/add_bridgepick.py` (the stager does not ship
  `mods\netmod\bridgepick`). vs LAN 12-08b: 60 added, 106 changed, 0 removed.
- 7 optional looks rebuilt (`stage/alt1209`, `stage/bridge_looks_1209`), 56 of 56 switches exact, each with the 0.4.0
  underpass table.
- Jotti: 4 changed DLLs 0 of 13 (sc3resize 0 of 12).

## proven game-side vs static only

Game-side on the staged files (RESULTS section 7, 15 checks, all PASS): main menu; a 12-08b save loads; Berlin fork
junction complete; Roads panel embedded at 1600x900 Auto and floating at 1200x900, TAB; forced tunnel through trees in
Berlin on two starts (asked $7,370 = charged, boxes untick); building panel (look, Girar, Aspectos); Berlin 10-minute
soak, save, reload; avenue across water with the Puente window (shown $2,500 = taken); road under a gate-tower deck
(crossing 34328); garbage graph Recycled / Burnt for power = game getters; Europolis 1024 forced bridge over 2 pipe
lines ($1,188 + $30 pipes); new saves load in the stock game; arch_green look applied by the README and the way back.
Static only: multiplayer (mpforce's record), road under a material look (pendtests).

## blocked on

nothing

## files owned

MAIN, for the repo (verify/ and re/sessions/ need `git add -f`): this file; `verify/mods_release_1209/{RESULTS.md,
NOTES.md, notes_head.md, readme_new_in.txt, extras_readme.txt, manifest_compare_vs_lan1208b.txt, check_staged_stock.txt,
check_patched.txt, zip_check.txt, zipsync.log, mkzip.log, stage.log, jotti.log, jotti_results.json,
simtropolis_post_1209.html, simtropolis_post_1209_links.html}` and the scripts listed in RESULTS section 10.
Local only: `verify/mods_release_1209/{owner_shots,logs,work/shots,work/menu,work/frames}`.
Stage (gitignored): `stage/{build_1209,bins_1209,release_1209,zip_1209,alt1209,bridge_looks_1209,bridgepick_1209,
src_backup_rel1209,sc3mods_2026-12-09.zip}`, test saves `stage/*_saved_by_*.sc3`. `stage\src` changed (the two packages).
No source change in the worktree.

## game-harness need

none left (claim released, no game running).

## asks of other sessions

- Orchestrator: owner calls in RESULTS section 9 (stager and bridgepick pictures, zip size, forum post release list).
