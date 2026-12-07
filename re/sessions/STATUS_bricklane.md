# STATUS bricklane (round 2026-12-06 part 3)

## goal
Brick Lane example style ready for players: names for the style and its 9 buildings (38000..38008) in all 7 languages,
stager + zip ship `mods\styles`, install into `stage\src`, in-game check. No deploy, no publish.

## verdict
Done. Detail: `verify/bricklane/RESULTS.md`.
- Spanish names were missing because bldimport did not write the ENGLISH folder's Spanish twin
  (`overlay\langtwin\es\...\SC3StringsNetpack.IXF`, served by sc3netmod LANGTWIN on a Spanish install). Fixed in
  bldimport.py + bldweb.js (models.json `"names"` per language, twin written). Applies to every bldimport building.
- Stager ships `mods\styles` (package styles only). New `zip_sync.py` makes the zip folder from the previous zip + the
  stage; it reproduces 12-06b exactly (folder: only README differs, zip: same SHA-256).
- stage\src has Brick Lane installed (backup `stage\src_backup_bricklane_20261207`). Stage vs release_1206b: 3 added,
  11 changed, nothing else.

## built
No DLL changes. Tools only.

## proven game-side vs static only
Game-side (Spanish install): Styles window lists "Calle de ladrillo", City Properties box, pick Brick Lane only
(`boxes 00000008`), editor shows the 9 Spanish names, 187 Brick Lane buildings grew in Berlin (residential, no
commercial-light growth in that run at all), save loads with mods off (Frida read-only probe, no picture: desktop
covered), Europolis 1024 loads and runs.
Tools: importer suite `run_all.sh` (3 arguments) 26 of 26 steps passed, Brick Lane golden case 13 of 13.
Static only: names in the de / fr / it / nl / sv / en folders (read back from the files).

## blocked on
-

## files owned
Worktree `dev\bricklane\wt` (not committed):
- `re/tools/bldimport/bldimport.py`, `re/tools/bldimport/bldweb.js`
- `re/tools/styles/examples/brick_lane/make_models.py`, `style.json`, `README.md`
- `re/scripts/lan_release/stage_lan_release.py`
- NEW `re/scripts/lan_release/zip_sync.py` (hidden by `/re/scripts/*`: needs `git add -f`)
MAIN: `verify/bricklane/RESULTS.md`, `verify/bricklane/manifest_compare_vs_release1206b.txt`, this file.
Local only: `verify/bricklane/{owner_shots,work,logs}`.

## outside the worktree
- `stage\src`: Brick Lane installed (14 added / 11 changed files, list in RESULTS section 3)
- new: `stage\src_backup_bricklane_20261207`, `stage\pack_src_1207\brick_lane`, `stage\release_bricklane`,
  `stage\zip_bricklane`
- `dev\bricklane\tree` relinked from `stage\release_bricklane` (old tree in `dev\bricklane\tree_1206_old`)

## owner calls
1. Brick Lane has `Default=1` (ticked in every new city, as stylesets shipped it). Kept. Players who do not want it
   untick it once in the Styles window ("Marcado en las ciudades nuevas"). Say if it should ship unticked.
2. Building names: my translations (table in RESULTS section 1). Swedish style name corrected to "Tegelgatan".
3. README.txt of the next zip should mention `mods\styles\` in WHAT'S INSIDE (release maker's text, not written here).
