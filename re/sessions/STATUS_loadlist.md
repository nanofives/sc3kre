# STATUS loadlist (child of the 2026-12-06 round orchestrator)

Updated 2026-12-06 19:10: DONE. Results verify/loadlist/RESULTS.md, contract re/analysis/LOADER_CONTRACT.md (worktree).

## goal
Extra load list so another package (thronekidd's SC3KU) adds its DLLs without replacing our sc3mods.dll.

## verdict / design (built and proven in the game)
- Drop-in files, not lines in sc3mods.ini: `<dir>\sc3mods.d\<package>.ini`, section `[load]`, one DLL path per line
  (relative to `<dir>` = Apps; `=0` skips a line). Files in name order, lines in file order, after all of ours, same
  thread and `sc3mods_loading()` gate. `LoadLibraryExA(..., LOAD_WITH_ALTERED_SEARCH_PATH)`.
- Refused + logged: absolute / drive / leading slash, `.` or `..` parts, empty folder part, wildcard or quote, not
  `.dll`, our own DLL names or sc3mods.dll, a module of that base name already loaded. Missing file / failed
  LoadLibrary: logged, next line goes on.
- Off switches: `SC3MODS_EXTRA=0` (env or sc3mods.ini `[env]`), per package `sc3mods.ini [extra] <package>=0`.
- New export `sc3mods_extra(i, name, cap, counts[4])` (ordinal 7). sc3resize MTEXTRA: "Otros paquetes" rows on page 1
  of "Activar mods" (checkbox per package, unticked = `[extra] <pkg>=0`; 4+ packages: 2 rows + "y N más").
  `SC3RESIZE_MTEXTRA=0` hides it. Ids 0x02F95D70..74.
- His replacement loader (static): Nano `E29018A8` = our 12-02b `8F91799D` with 5 byte runs changed: PE checksum, one
  section-size byte, the two pointers to the default list (file 0x5aa, 0x614) redirected to a new string at file
  0x1cd2c = our list + `;MoonRailNative.dll`. Regular `695C6701` = his own "sc3mods combined" build (11-08) with his
  long list. Neither reads any extra file.

## proven game-side (verify/loadlist/cases/<case>/, driver verify/loadlist/run_cases.py, all 7 PASS, city up + alive)
none, listed (3 DLLs, 2 packages, order a_first then z_last, subfolder DLL; test DLL sees 12/12 of ours mapped,
GZGraphicD not yet), missing, badpath (11 refused lines + 1 loaded), failload (GetLastError 193, next line loads),
off (SC3MODS_EXTRA=0), pkgoff (4 packages, [extra] a_first=0). Page untick + OK wrote `[extra] a_first=0`
(listed case pictures). All 13 DLLs build. `sc3lang.py check`: 0 problems in 7 tables. `-Check` tested on the tree.

## done after the reboot
- `re/analysis/LOADER_CONTRACT.md` (worktree) with the 3-line summary for thronekidd (nothing sent).
- `verify/loadlist/RESULTS.md`, JPEGs in `verify/loadlist/owner_shots/` (not committed).
- Jotti: new sc3mods.dll 0/13, new sc3resize.dll 0/13.

## blocked on
- `harness_claim.ps1 -Claim` refused (BUSY) only because roadmenu and forcebridge games ran in their own trees. I used
  only dev\loadlist\tree and never touched re/harness/bin.

## files owned (worktree dev/loadlist/wt, uncommitted)
- re/harness/src/sc3mods.c, re/harness/src/sc3mods.def (EXTRA LOAD LIST + export)
- re/harness/src/sc3resize.c (MTEXTRA block, own off switch)
- re/harness/src/sc3loadtest.c (test DLL, never shipped)
- re/scripts/build_mod.ps1 (`-Mod sc3loadtest`)
- re/scripts/sc3mods_patch.ps1 (-Check lists sc3mods.d packages)
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (resize.mt_extra, resize.mt_extra_more)
- re/analysis/LOADER_CONTRACT.md (new)
MAIN: verify/loadlist/run_cases.py, verify/loadlist/RESULTS.md, this file. Do not commit verify/loadlist/cases/** (logs hold local paths) or owner_shots/.

## release needs
New sc3mods.dll + sc3resize.dll + lang tables + sc3mods_patch.ps1. No new file in the zip (sc3mods.d is created by
other packages). Jotti scan of sc3mods.dll before publishing.
