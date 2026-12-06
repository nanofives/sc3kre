# STATUS sc3kuint (round 2026-12-06, plan and analysis, no code)

## goal
re/analysis/SC3KU_INTEGRATION.md: per SC3KU feature (11-09 and 12-03), how it is built, collisions with ours, what we
can do; ranked plan, first three steps, draft note to thronekidd. DONE 2026-12-06.

## verdict + deciding evidence
He builds on us: 12-03 Nano installs our 12-02b mod DLLs byte-identical (NanoBaselineGuards, verify/sc3kuint/nano_vs_1202b.txt)
and his monorail / Estate / farm roads are rows in our netmod table format. What breaks is file ownership: he replaces
our sc3mods.dll and rebuilds our netmod overlay (126 of our files), we overwrite both on every update. Behaviour
collisions (static, need one run each): his SIMRCI blocks every abandonment on disk (prologue caves at 0x10029a38 /
0x100191fe, Super Demand), his monorail detours SIMNTWRK+0x8919 which our netmod calls at 24 sites, his hurricane rows
point 3 advisor text containers at English-only files for every language. Plan rank 1: sc3mods.ini [extra] load list.

## built
nothing (plan stream)

## proven game-side vs static only
static only, all of it. Section 10 marks the three collisions STATIC ONLY; runtime confirmation = owner action, section 9.

## blocked on
- owner action (orchestrator ruling 2026-12-06: no session runs his installer or DLLs): owner installs 12-03 Nano on a
  spare game copy himself; the confirming runs are in SC3KU_INTEGRATION.md section 9. The three collisions are
  settled statically in section 10 (abandonment block, put-piece detour, our update over his overlay)
- owner call on our LICENSE scope (re/harness/src not named), on sending the note (section 8), on any porting
- not in his ZIP: source of SC3KUNativeStyleOptions.dll (STYLEMASK)

## files owned
- re/analysis/SC3KU_INTEGRATION.md
- re/sessions/STATUS_sc3kuint.md
- verify/sc3kuint/standalone_map.md, combined_src_map.md, v1203_features_map.md, nano_vs_1202b.txt,
  gamedll_diff_1203.txt, update_over_sc3ku.txt, rows_standalone.txt (evidence; rows_standalone.txt is 256 KB of decoded rows, commit optional)
- (forum_2026-12-06_notes.md is the orchestrator's)
Scratch scripts only in the session scratchpad (ku\), nothing of his copied anywhere.

## game-harness need
none so far; step 2 needs one dev tree with his package, no harness claim on sc3probe

## asks of other sessions
- forcetunnel: his MoonRailNative.dll detours SIMNTWRK+0x1c102 (tunnel builder) -> chain
- roadmenu: his SC3KUEstateRoads.dll owns Roads 0x10004001 (PMSG 0x6E455005 popup) and rewrites cells via SIMNTWRK+0x8919
- stylesets: his Regular SC3KUNativeStyleOptions.dll ships per-style checkboxes + a STYLEMASK save record; publish ours
