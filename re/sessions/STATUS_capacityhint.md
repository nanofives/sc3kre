# STATUS capacityhint (2026-12-05)

## Goal
Owner hand test 12-05: while placing a hospital show the city's beds and what this one adds; the same for buildings
with an equivalent figure. Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, "Stream capacityhint".

## Verdict
Done. A CAPHINT group in the building tools' cost label, always shown, live, display only. 16 building types,
every figure from the game's own data (RVA table in verify/capacityhint/RESULTS.md and the header of
re/harness/src/sc3resize_caphint.c). Deciding RVAs: SIMRCI ctor guards (hospital 0x10006416 / DAT_100573c4), SIMGEOM
count map 0x10003d85, SIMUTIL power map 0x100038b7, SIMECO LastMonth getters 0x100091a5..0x10009308.

## Built
dev\capacityhint\inst\sc3resize.dll (main d7098164 + this stream). Off switch SC3RESIZE_CAPHINT=0, log
SC3RESIZE_CAPHINT_LOG=1 (or SC3RESIZE_PLACEHINTS_LOG=1).

## Proven game-side vs static only
- Game-side: all 16 types in Berlin (es + en), counts x per-building value match the city totals, live change between
  moves, first-of-a-kind priming in Roadless Paradise with the globals restored, then a real hospital placed and the
  game's own load measured (1500, guard 1).
- Static only: nothing shown is static only. The skipped types are listed in RESULTS.

## Blocked on
Nothing.

## Merge with main (orchestrator 12-05)
child/capacityhint: 6981017f (this stream's work, committed so main could be merged) + fba5f3c0 (merge of main
494e8d33, ghostfix). No conflicts. After the merge: sc3lang extract no diff, check 655 keys 0 missing in all 7 tables,
rebuild clean, Berlin re-run all 16 types with the same figures (hospital 26 x 1.500 = 39.000, recycled 274.098 ...).

## Files owned (worktree dev\capacityhint\wt, branch child/capacityhint, commits 6981017f + merge fba5f3c0)
- re/harness/src/sc3resize_caphint.c (NEW; ignored by the deny-by-default /re/* rule, needs `git add -f` like the
  other harness sources)
- re/harness/src/sc3resize_placehints.c (include, type capture in ph_bprev, label group in ph_label, ph_repost tool,
  env switches)
- re/harness/lang/es.txt en.txt de.txt fr.txt it.txt nl.txt sv.txt (14 caphint.* keys; extract also re-tagged
  cuadros.thousands_sep's source comment)
- re/tools/caphint_drive.py (NEW, posted-input driver)
- MAIN verify/capacityhint/RESULTS.md + owner_shots/*.jpg (34 JPEG)

## Game-harness need
Own tree only (dev\capacityhint). MAIN re/harness was claimed by relprep1205 the whole time and was not touched.
All my games (13504, 15784, 17000, 1068, 9652, 12152) are stopped. Tree text folder restored (ENGLISH = Spanish again).

## Asks of other sessions
- graphs owner: sc3resize_graphs.c k_gn_garb reads base+0x388 as "recycled"; the game's getter 0x1000927a says
  recycled = base+0x2c8, and base+0x388 is "converted to energy" (0x10009308). Not changed here.
- ghostfix: GHOSTPLACE Q re-arm calls ph_repost(new tool); CAPHINT keys the group on the tool its preview saw, so the
  group returns on that preview. No change needed on their side.
