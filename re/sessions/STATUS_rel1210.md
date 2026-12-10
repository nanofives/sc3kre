# STATUS rel1210: release prep sc3mods-2026-12-10 + Simtropolis post

## goal
Prepare (not publish) sc3mods-2026-12-10 from main 3cc184f0 (everything merged since sc3mods-2026-12-09) and draft the
Simtropolis post. Orchestrator publishes: commit, push, `stage\release` swap, LAN deploy, GitHub release.

## verdict
Ready to publish (2026-12-10 17:2x). `stage/sc3mods_2026-12-10.zip` 1,991,793,109 bytes, 2,667 entries, testzip clean,
SHA-256 0205BC3D...677C82F3: 1.855 GiB, under GitHub's 2 GiB asset limit by about 156 MB (owner call 1). 3 DLLs changed,
Jotti 0 of 13 each. Stage vs LAN 12-09: 100 A, 168 M, 0 R. Validate 8 packages exit 0, selftest 47 ok. Smoke 11 of 11
PASS. Detail and the publish commands: `verify/mods_release_1210/RESULTS.md`.

## built
- 13 DLLs from `dev/rel1210/wt` (main 3cc184f0) into `stage/build_1210`; 3 changed (sc3resize, sc3netmod, sc3undo),
  `stage/bins_1210` = those 3 + the 10 unchanged 12-09 files.
- `stage/src`: diagonal_avenue 0.9.1, bridge_onepiece 0.4.0, avenue_bridge 0.4.1, the 4 bridge_deco_* (new middle-row
  art), bridge_underpass 0.5.0 by one remanifest; tunnel_twin 2.0.0 and avenue_underpass 0.1.0 installed. Backup
  `stage/src_backup_rel1210`.
- `stage/release_1210` (label 2026-12-10), `stage/zip_1210`, `stage/sc3mods_2026-12-10.zip`.
- `stage/bridge_looks_1210` (7 looks), `stage/extras_1210/avenue_underpass_more` (optional add-on).
- Post: `verify/mods_release_1210/simtropolis_post_1210.html` + `_links.html`.

## proven game-side vs static only
Game-side on the staged files (tree `dev/rel1210/tree_c`, `tree_x`): 12-09 Berlin save loads, wide avenue tunnel portal,
soak + save + reload, avenue under statues bridge (twins, trimmed column), rail under rail, bent avenue + snap, Undo/Redo
saves byte-identical, stock game loads both new saves, avenue_underpass_more add-on (drop-0 twins), one optional look.
Static only: multiplayer, 1024 maps, boulevard cases (streams' results).

## blocked on
Nothing.

## files owned (repo, all under verify/ or re/sessions/: commit with -f)
`re/sessions/STATUS_rel1210.md`, `verify/mods_release_1210/` text files and `work/` scripts listed in RESULTS section 10.
Not for the repo: `owner_shots/`, `logs/`, `work/post_pics/`, `work/frames/`, the post HTML if game art must stay out.
No source change in `dev/rel1210/wt` (tracked `__pycache__/*.pyc` rewritten by tool runs were restored).

## game-harness need
Harness claimed as `rel1210` during the smoke, released at the end.

## asks of other sessions
None.
