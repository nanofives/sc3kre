# STATUS rel1218b

## goal
Prepare (not publish) the point release sc3mods-2026-12-18b: main 15b5bc7d, the issue4 merge (importer settings files as .txt).

## verdict
Ready to publish. 2 DLLs changed (sc3mods, sc3resize), 11 keep their 12-18 bytes, no data change. Zip
`stage/sc3mods_2026-12-18b.zip` 335,185,810 bytes, SHA-256 DDDBA3E82E627CC7F82AF183CA463D4B0B5CDA8DF286BBE96646F207E58BB580.
Stage `stage/release_1218b`: 0 added, 2 changed, 0 removed against the LAN 12-18 manifest. Jotti 0 of 12 x2.

## built
13 of 13 DLLs, stage, README, zip, notes, reply, record: verify/mods_release_1218b/RESULTS.md.

## proven game-side vs static only
Game-side: start with mods, 12-18 save loads, civic look and rewards read from `.txt` and from `.ini` names.
Static only: importer page (issue4 page tests), docs diff.

## blocked on
Nothing.

## files owned
re/sessions/STATUS_rel1218b.md, verify/mods_release_1218b/* (list in RESULTS.md section 9). Nothing else changed in
the repo. Outside git: stage/{bins_1218b,build_1218b,release_1218b,zip_1218b,sc3mods_2026-12-18b.zip}, dev/rel1218b.

## game-harness need
Released (harness_claim as rel1218b), no process left.

## asks of other sessions
Orchestrator: commit, push, LAN deploy, GitHub release, page publish, reply (RESULTS.md section 9).
