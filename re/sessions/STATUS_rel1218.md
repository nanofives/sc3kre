# STATUS rel1218: release prep sc3mods-2026-12-18 + Simtropolis post

## goal
Prepare (not publish) sc3mods-2026-12-18 from main 5a9acb78: 13 DLLs, stage\src (tree_mix, installed by the
orchestrator), stage `stage/release_1218`, main zip + extras zips, smoke test on the staged files, Simtropolis post.
Record: `verify/mods_release_1218/RESULTS.md` (publish commands in its section 11).

## verdict
Ready to publish as three GitHub assets (as 12-11):
- `stage/sc3mods_2026-12-18.zip` 335,185,166 bytes, SHA-256 6683B901...C7652E3C
- `stage/sc3mods_2026-12-18_extras_1.zip` 1,249,800,677 bytes, 1D7DA1AC...F499C5A3
- `stage/sc3mods_2026-12-18_extras_2.zip` 1,214,585,279 bytes, F6A5F7E2...5E4A1101A
All testzip clean, every entry byte-checked. Extras rebuilt (the 12-11 folders lack tree_mix's IXF records).
tree_mix validate OK, 58 of 58 extras switches exact.

## built
- 13 of 13 DLLs, `stage/build_1218`. Changed vs 12-11: sc3resize, sc3netmod, sc3mp, sc3mods. `stage/bins_1218`.
  Jotti 0 of 12 on all four.
- stage\src: tree_mix 1.0.0 (orchestrator install). FOUND: that install skipped the Brick Lane out / back step, so Brick
  Lane's 9 buildings (ids 38000..38008) had dropped out of BUILDFAM, OccupantAttribs, CSAttrib and the name tables.
  Fixed by re-running bldimport build + stylepack (12-11's step 6). Result: BUILDFAM and the 8 name tables are
  record-identical to 12-11, OccupantAttribs +145 and CSAttrib +105 records = tree_mix only (`logs/ixfcmp.log`).
  Backup before any of it: `stage/src_backup_rel1218` (155,792 files, real copy). Selftest 47 ok.
- Stage `stage/release_1218`, label 2026-12-18, 3,994 files; vs LAN 12-11: 4 added, 6 changed, 0 removed.
- Post: `verify/mods_release_1218/simtropolis_post_1218.html` + `_links.html`.

## proven game-side
New City with 3 tree boxes ticked (posted clicks), 12-11 save loads, language picker with a self-made Japanese folder,
stock game opens the new save. Detail in RESULTS section 7.

## blocked on
nothing

## files owned (never committed by me)
- `verify/mods_release_1218/**` (pictures, logs, dumps and work data stay local; commit list in RESULTS section 11)
- `re/sessions/STATUS_rel1218.md`

## game-harness need
done: claimed and released as rel1218, my PIDs only, no BMP dumps

## asks of other sessions
orchestrator: install packages into stage\src with the Brick Lane out / back steps (`bldimport.py restore` before
netpack, `bldimport.py build` + `stylepack.py from-bldimport` after), or run those two after, as done here.
