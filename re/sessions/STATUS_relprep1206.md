# STATUS relprep1206 (child of the simtropolis-feedback round orchestrator)

## goal
Prepare sc3mods-2026-12-06 (zip + LAN stage + notes) from main 4df95158 (blitzfix + netnames). Do NOT publish, push,
commit, swap stage/release or deploy.

## verdict
Ready to publish once the home path on line 186 of re/sessions/ROUND_2026-12-02_simtropolis_feedback.md (added in
unpushed 3c532e4f) is masked. Every smoke check PASS. Details: verify/mods_release_1206/RESULTS.md.

## built
- sc3resize 869,376 (6fe3d39a...), sc3perf 229,376 (f45987b4...), sc3bigcity 144,896 (99853c96...), other 10 = 12-05c.
- stage/src: netpack remanifest of 3 packages -> 10 files changed under mods/netmod (6 name containers, 3 manifests,
  ledger). Backup stage/src_netmod_backup_20261206.
- stage/release_1206: 3,718 files, 791.7 MB, vs LAN 12-05c 10 changed, 0 added, 0 removed.
- stage/sc3mods_2026-12-06.zip: 111,780,692 bytes, SHA-256 360C3ACD...09236DEF, 238 entries, vs 12-05c zip 11 changed.

## proven game-side
16BITCOLOR on the tree exe copy: BLTSHIM apphelp, menu x1.5, stretched click opens New City (Enorme 512), Berlin HUD
1.667x. Piece names es / en / fr in the query window. two60 61/61 + saves identical. Load City x2 Frankfurt + Europolis
1024. 5 min soak at speed 4. Jotti 0 of 13 on the 3 changed DLLs.

## blocked on
Orchestrator: mask + commit + LAN deploy + GitHub release (RESULTS section 8).

## files owned
- re/sessions/STATUS_relprep1206.md, verify/mods_release_1206/** (commit list in RESULTS section 6)
- stage/build_1206, stage/bins_1206, stage/release_1206, stage/zip_1206, stage/sc3mods_2026-12-06.zip,
  stage/src_netmod_backup_20261206 (gitignored), stage/src/mods/netmod (the 10 changed files)
- dev/rel1206 (smoke-test tree), dev/relprep1206 (worktree, no changes)

## game-harness need
None left. Harness claim released. No HKCU layer left on the tree exe. No game running.
