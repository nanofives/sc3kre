# STATUS packs (child of the 12-06 round orchestrator, part 2)

## goal
A: install netpack avenue_bridge, bridge_underpass and the Brick Lane style into stage\src (backup first, no
stage\release swap, no LAN, no publish). B: combined smoke on main with everything installed.

## verdict
DONE. Full report: verify/packs/RESULTS.md.
- stage\src: avenue_bridge 0.3.0 (21743..21747) + bridge_underpass 0.3.0 (30100..30143) + Brick Lane (38000..38008).
  29 packages, 1,848 variant ids, 0 collisions, manifest hashes = ledger. Backup stage/src_netmod_backup_20261206b.
- Smoke on main 2db5d182 (road cases on 6885021f): every case PASS. Open points for the release: Brick Lane names
  missing in a Spanish game (bldimport skips the langtwin es container), stage_lan_release.py does not ship mods\styles,
  avenue side rule in rotations 2 / 3 not settled (my presses landed off target), road-under-road-bridge trips not
  measured here.
- Faults: 1024 reload = 226 handled IsBadReadPtr probes from sc3resize's ddraw Blt hook install, same count on the 12-06
  release tree: not new. Berlin load 5 (12-06 tree 21), Berlin reload 0 on both.
- dev\forcebridge is no longer needed by this stream.

## built
- stage/src (installed), stage/pack_src_1206/{bridge_underpass, bridge_underpass_030, brick_lane}, stage/bins_packs
  (main 6885021f DLLs), stage/release_packs (test base, 3,725 files), dev/packs/tree (linked from it), dev/packs/inst
  (main 2db5d182 build + sc3mods.d/packs_demo test package)

## proven game-side
See verify/packs/RESULTS.md section 2 (sessions A to D) and 3 (logs, faults).

## blocked on
- nothing

## files owned
- commit: re/sessions/STATUS_packs.md, verify/packs/RESULTS.md, verify/packs/manifest_compare_vs_release1206.txt
- local: verify/packs/{owner_shots,logs,work}
- gitignored: stage/src (installed packages + Brick Lane), stage/src_netmod_backup_20261206b, stage/pack_src_1206,
  stage/bins_packs, stage/release_packs, dev/packs (worktree child/packs, no source change). dev/ctl1206 (12-06 control
  tree) removed.

## game-harness need
None. No game of mine running.
