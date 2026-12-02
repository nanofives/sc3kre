# STATUS relprep1202b (round 2026-12-02 Simtropolis feedback, prepare sc3mods-2026-12-02b, do not publish)

## goal
Prepare sc3mods-2026-12-02b (steamfix, exchbtn, stylepairs, moderntrain, compat3 ZONE12): lang keys, build, stage,
smoke test with shipped files, Jotti, zip, notes. No swap, deploy, push or GitHub release (orchestrator).

## verdict
DONE, READY TO PUBLISH (main 3ed2f20b + 5 lang tables). Record: verify/mods_release_1202b/RESULTS.md, commands in 6.
1. resize.exb_* in de/fr/it/nl/sv: sc3lang check 475 keys x 7, 0 missing. stage/src untouched (no package change).
2. build_1202b: sc3resize 841,216 (1325196C), sc3netmod 555,008, sc3simrun 160,768, sc3bigcity 144,384.
   release_1202b vs LAN 12-02: 12 changed, 0 added, 0 removed. Trap: stage_lan_release.py takes sc3lang from its own
   repo, so it was run from the worktree (commit the tables before the next MAIN stage).
3. Smoke (shipped bytes): globe hover/click (URL logged) es + en, Hide live, mods pages es/en/de/nl both pages (globe
   row, trains row, no overlap), City Properties 5 radios, NA+EU saved (autosave) and reloaded as mode 2, Craterville
   1933 stock trains, Berlin 2067-2069 28/28 modern + picture, 10 min soak at speed 4 alive, -Check clean on a patched
   copy. VEH lines = the 12-02 sites only. No crash.
4. Jotti 0/13 x 4.
5. stage/sc3mods_2026-12-02b.zip 111,431,564 bytes, SHA-256 98E5E6080838695BC43C3A8B6208DABAA453E25B929F7A9ECE7FBC81C6A7380D,
   234 entries, testzip clean, vs 12-02 zip 13 changed, 0 added, 0 removed. Notes verify/mods_release_1202b/NOTES.md.

## blocked on
nothing

## files owned
- worktree dev/relprep1202b/wt (branch child/relprep1202b, no commits): re/harness/lang/{de,fr,it,nl,sv}.txt (commit,
  copy to MAIN). re/harness/src/sc3resize.c there = copy of 3ed2f20b's (do not commit, no change vs main).
- MAIN: verify/mods_release_1202b/RESULTS.md, re/sessions/STATUS_relprep1202b.md (commit, add -f)
- local (ignored): verify/mods_release_1202b/{NOTES.md, readme_new_in.txt, jotti_results.json, build_*.log, stage.log,
  manifest_compare*.txt, mkzip.log, check_*.txt, r*.out, soak_s1.out, logs/, owner_shots/ 11 PNG, work/}
- stage: build_1202b, bins_1202b, release_1202b (final), release_1202b_a, release_1202b_b (superseded), zip_1202b,
  sc3mods_2026-12-02b.zip
- dev/rel1202b (smoke tree, branch child/rel1202b no commits, tree links to release_1202b_a)

## game-harness need
none. All my PIDs stopped. The harness claim was held by 'mpa1' at the end (not forced, not mine to release).

## asks of other sessions
Orchestrator: commit the 5 tables, owner call, then push + swap + LAN deploy + GitHub release (RESULTS section 6).
