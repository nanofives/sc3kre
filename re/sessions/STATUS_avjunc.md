# STATUS avjunc (round 2026-12-10, items 3 and 4, + item 5 from the orchestrator)

## goal
- Item 4: avenues near a new road revert to stock two-way pieces (owner_04). Find the block / pass, fix so an edit only
  changes cells it connects to; before / after cell dumps of the neighbourhood.
- Item 3: orthogonal avenue x diagonal avenue junction draws as plain grey squares (owner_03): real junction look, lanes
  for every movement, both diagonal directions, 4 views.
- Item 5 (orchestrator, from diagpanel RESULTS section 4 item 2): avenue x avenue near an avenue's end stays stock 43 / 39
  and two-way after the edit, boxed only after save + reload.

## verdict + deciding RVA
- Item 4 FIXED (DAVKEEP, sc3netmod_dav.c). DAV's main pass (before AVX / AVL in rb_pass) predicted with avl_band_ok()
  that the straight avenue it crosses / bends into stays two-way, because the same edit's new stock crossing on that
  avenue is boxed by AVX only later in the pass; DAV reverted the whole diagonal (or wrote DAVTWO twins), AVL then
  refused the straight bands. Writes: game piece writer FUN_10008919 (SIMNTWRK), retile FUN_100151f1.
  A/B: off 145 / 86 cells changed away from the road, on 0 / 0. Checks: save + reload 0 / 0, bulldozing the road gives
  back the exact cells (0 / 0), old save (xsect_sweep_built.sc3, 11-17) loads identically fix on / off (0 of 3,855).
- DAVDEFER (same cause, NEW bands, diagpanel finding 1): done. diagpanel's layout rebuilt from their grid: the straight
  part between the road box and the bend goes one-way (DAVTWO twins 18 -> 0).
- Item 3: the junction already converts in all 12 orientations (X and T, straight along x / z, diagonal axis 0 / 1, both
  sides). The look was the box asphalt (stock 43 interior folded = grid of grey squares). Repainted: SmoothStock in
  diagave_paint.py, diagonal_avenue 0.9.1, 36 pieces 20553..20588 art only. In game 4 views, reload 0 differ, stock
  game loads. Lanes unchanged (offline avdiag check stands); cars through it in game NOT run.
- Item 5 FIXED (AVXTWICE, sc3netmod_avx.c): avx_run decides every box on one read of the grid; the avenue x avenue box
  was judged while the nearby road crossing (same edit) was still stock. A second run in the edit when the first wrote
  cells. Box at the edit, all straight cells one-way, edit == save + reload (0 of 128).
- Regression: 77-case junction sweep base vs all switches: 77 same, 0 changed. Item 4 A/B on the final DLL: 0 / 0.

## built
- dev/avjunc/inst/sc3netmod.dll: DAVKEEP, DAVDEFER (sc3netmod_dav.c), AVXTWICE (sc3netmod_avx.c); off with
  SC3NETMOD_DAVKEEP=0 / SC3NETMOD_DAVDEFER=0 / SC3NETMOD_AVXTWICE=0.
- dev/avjunc/tree: diagonal_avenue 0.9.1 (repainted box art) via netpack remanifest.

## proven game-side vs static only
- Game: item 4 A/B + 3 checks, item 3 12 shapes / 4 views / reload / stock load. Static only: item 3 lanes (unchanged).
- Evidence: verify/avjunc/lab/ (local, logs hold full paths), RESULTS.md.

## blocked on
- nothing. Open: cars through the new junction in a populated city (lanes unchanged, not run in game).

## files owned
- dev/avjunc/wt: re/harness/src/sc3netmod_dav.c, re/harness/src/sc3netmod_avx.c, re/tools/netmod/diagave_paint.py,
  re/tools/netmod/diagave.py, re/tools/netmod/examples/diagonal_avenue/{manifest.json,README.md}.
- MAIN: verify/avjunc/{RESULTS.md, item3.py, item4.py, item4_checks.py, item5.py, defer.py, dumpall.py, sweep.py,
  compare.py, run_item4.sh, run_sweep.sh, launch.sh}. Local only (never commit): verify/avjunc/owner_shots/item{3,4,5}_*.jpg,
  verify/avjunc/lab/, verify/avjunc/sweep_*/ (logs hold full paths).
- New art (gitignored): dev/avjunc/work/diagonal_avenue/art/20553..20588 + its 0.9.1 manifest. Release: copy into
  stage/src packs/diagonal_avenue, then `netpack.py remanifest ... --tree stage/src --allow-tree`.

## game-harness need
dev/avjunc/tree only, one game at a time.

## asks of other sessions
- none. diagpanel told about DAVKEEP / DAVDEFER; their findings 1 and 2 are fixed here.
