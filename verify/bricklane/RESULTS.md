# RESULTS - bricklane: the Brick Lane style ready for players (round 2026-12-06 part 3)

Child "bricklane", branch `child/bricklane` from main 5e586860. Nothing deployed, published or committed.
`stage\release`, `stage\release_1206b` and the prepared 12-06b zip untouched. Windowed game, posted input and one
read-only Frida probe, every PID mine.

**Verdict: done.** In a Spanish game the style and all 9 buildings now show Spanish names (the editor showed "#38002"
before), the other 6 languages carry their own names (read back from the files; not shown in a game in those
languages), the stager and a new zip builder ship `mods\styles`, Brick Lane is installed in `stage\src`, and the in-game
checks pass: listed, picked in City Properties, 187 Brick Lane buildings grew in 3 game years, the save loads with the
mods off, Europolis 1024 loads and runs.

## 1. Names: where each one comes from

| text | source file (repo) | written to | read by |
|---|---|---|---|
| style name, 7 languages | `re/tools/styles/examples/brick_lane/style.json` "name" | `mods\styles\brick_lane.ini` `Name=` / `Name.<es,en,de,fr,it,nl,sv>=` (stylepack.py) | sc3netmod STYLESETS (`sc3netmod_stylesets.c` ss_load_one): box label in New City / City Properties, Styles window list and detail |
| style description, 7 languages | `style.json` "description" | `Description.<lang>=` | Styles window detail |
| 9 building names, 7 languages | `make_models.py` `NAMES` (new) -> `models.json` `"names"` (new field) | bldimport: record `{0x2026960B, 0xA1096A4F, id}` in each `mods\netmod\overlay\Apps\Res\Text\<folder>\SC3StringsNetpack.IXF` in that folder's language, and the Spanish one in `overlay\langtwin\es\Apps\Res\Text\ENGLISH\SC3StringsNetpack.IXF` | the game's attrib manager GetName (query dialog), Styles editor list and picture caption (`sc3resize_stylesets.c` line 401) |
| exemplar name (prop 0x64), BUILDFAM comment | `"name"` (English) | as before | not shown to the player |

Cause of the "#38002" names (packs verdict 1): on a Spanish install the text folder `ENGLISH` holds Spanish, and
sc3netmod LANGTWIN serves `langtwin\es\...\ENGLISH\SC3StringsNetpack.IXF` instead of the folder's own file
(log: `langtwin: Res\Text\English Preferences title "Preferencias" -> es`, then `...SC3StringsNetpack.IXF served in
es`). bldimport wrote the 7 folder files only, so the twin the game reads had no record for 38000..38008. The fix
writes the twin too (whenever it exists, or when an entry has an "es" name; a new twin starts as a copy of the ENGLISH
file). This fixes every bldimport building in a Spanish game, not only Brick Lane.

Folder -> language: DUTCH nl, ENGLISH and English-UK en, FRENCH fr, GERMAN de, ITALIAN it, SWEDISH sv, ENGLISH twin
es. The names (read back from `stage\src`, `work/names_stage_src.txt`):

| id | en | es | de | fr | it | nl | sv |
|---|---|---|---|---|---|---|---|
| 38000 | Brick cottage | Casita de ladrillo | Backsteinhäuschen | Maisonnette en brique | Villino in mattoni | Bakstenen huisje | Tegelstuga |
| 38001 | Brick cottage, tiled roof | Casita de ladrillo con tejas | Backsteinhäuschen mit Ziegeldach | Maisonnette en brique, toit de tuiles | Villino in mattoni con tegole | Bakstenen huisje met pannendak | Tegelstuga med tegeltak |
| 38002 | Brick terrace | Casa adosada de ladrillo | Backstein-Reihenhaus | Maison mitoyenne en brique | Casa a schiera in mattoni | Bakstenen rijtjeshuis | Radhus i tegel |
| 38003 | Brick villa | Villa de ladrillo | Backsteinvilla | Villa en brique | Villa in mattoni | Bakstenen villa | Tegelvilla |
| 38004 | Brick row houses | Hilera de casas de ladrillo | Backstein-Häuserzeile | Rangée de maisons en brique | Fila di case in mattoni | Rij bakstenen huizen | Radhuslänga i tegel |
| 38005 | Brick flats | Pisos de ladrillo | Backstein-Wohnblock | Immeuble en brique | Palazzina in mattoni | Bakstenen flat | Hyreshus i tegel |
| 38006 | Brick corner shop | Tienda de esquina de ladrillo | Backstein-Eckladen | Commerce d'angle en brique | Negozio d'angolo in mattoni | Bakstenen hoekwinkel | Hörnbutik i tegel |
| 38007 | Brick bakery | Panadería de ladrillo | Backstein-Bäckerei | Boulangerie en brique | Panetteria in mattoni | Bakstenen bakkerij | Bageri i tegel |
| 38008 | Brick market hall | Mercado de ladrillo | Backstein-Markthalle | Marché couvert en brique | Mercato coperto in mattoni | Bakstenen markthal | Saluhall i tegel |

Style name unchanged except Swedish: `Teglgatan` was a misspelling, now `Tegelgatan`.

Checks: `bldimport.py check` on `stage\src`: 0 of 9 failed (it now also compares each folder's name and the twin's).
Every name file before / after: 1,864 -> 1,873 records, 0 lost or changed, the 9 new ones are 38000..38008.
`sc3lang.py check`: 0 missing in all 7 tables (no mod text added).

**Page importer (bldweb.js) kept equal to bldimport.py:** same rule ported. Golden case built by hand (Brick Lane
folder, game `dev\bricklane\tree_1206_old` which has the twin): 13 of 13 files byte-equal (`work/golden_brick.log`).
Full suite: section 5.

## 2. Stager and zip

`re/scripts/lan_release/stage_lan_release.py`: new `package_styles()` ships `<game>\mods\styles\<name>.ini` plus the
`Icon=` file it names, as "own" files. Left out: `_defaults.ini` (the player's ticks) and any `Source=editor` style
(made in the Styles window). `sc3_update.ps1 -Prune` only deletes under `mods\netmod`, so a player's own styles are
never removed.

Test stage `stage\release_bricklane` (stage\src + `stage\bins_1206b`, same arguments as 12-06b) against
`stage\release_1206b` (`manifest_compare_vs_release1206b.txt`): **3 added, 11 changed, 0 removed, nothing else**:

- added: `mods/styles/brick_lane.ini`, `mods/styles/brick_lane.bmp`, `mods/netmod/overlay/Apps/Res/Sprites/B1D10001_bldimport.DAT`
- changed: overlay `BUILDFAM.IXF`, `OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF`, the 7 `Text\<folder>\SC3StringsNetpack.IXF`, `langtwin\es\...\ENGLISH\SC3StringsNetpack.IXF`
- bldimport's own state (`mods\netmod\bldimport\`) is not shipped (not in NETMOD_PARTS), as before.

**Zip builder:** there was none in the repo (12-06b used a one-off `work/mkzip_1206b.py` plus a hand copy). New
`re/scripts/lan_release/zip_sync.py`:
- `sync --prev-zip <old.zip> --stage <stage> --dir <new folder> [--game <stage source>]`: old zip's entries, replaced
  where the stage copy differs, plus new "own" stage files under `mods/` or directly in `Apps/` (and `Apps/sc3lang/`,
  `Apps/sc3mods.d/`), not the community bundle's installed copies, minus `mods/` entries the stage dropped. README.txt
  and PLAYER_GUIDE.md stay the release maker's. The overlay SYS.PAK is taken from `--game` (the stage's copy has the
  community bundle's lines, which the zip never carried).
- `pack --prev-zip <old.zip> --dir <folder> --zip <new.zip>`: old entry order, new entries after their folder.

Proof it does what the hand step did: `sync` 12-06.zip + `stage\release_1206b` = `stage\zip_1206b` except README.txt
(125 changed, 6 added, 0 removed, `work/zipsync_replay_1206b.log`), and `pack` of `stage\zip_1206b` gives the 12-06b
zip byte for byte (SHA-256 BA182745...439ACFB4, the published-candidate hash).

For Brick Lane: `sync` 12-06b.zip + `stage\release_bricklane` -> `stage\zip_bricklane`: 11 changed, 3 added (the same
files as the manifest compare), 0 removed (`work/zipsync_bricklane.log`). No zip file was written.

## 3. Install into stage\src

Backup first: `stage\src_backup_bricklane_20261207` (copies of every file the install touches + the full hash list).
Commands (worktree tools): `make_models.py stage/pack_src_1207/brick_lane`, `bldimport.py build ... --game stage/src`,
`stylepack.py from-bldimport ... --meta .../style.json`. stage\src before / after (44,258 files hashed,
`work/src_diff.txt`): **added** `mods/styles/brick_lane.{ini,bmp}`, `overlay/Apps/Res/Sprites/B1D10001_bldimport.DAT`,
`mods/netmod/bldimport/state.json` + 11 backups under `bldimport/backup/`; **changed** the 11 overlay files listed in
section 2. Nothing else. To take it out again: `bldimport.py restore --game stage/src` and delete
`mods/styles/brick_lane.*` (packs section 1.3).

Order rule unchanged: bldimport after every netpack install (netpack rewrites the name files and the twin).

## 4. In game (dev\bricklane\tree linked from stage\release_bricklane, mods built from main 5e586860)

| case | result | evidence |
|---|---|---|
| style read at start | `stylesets: style 3 brick_lane.ini "Brick Lane" key 20DA6061: R 6 C 3 I 0 ... 9 in families, 0 not installed, default on` | logs/s0_menu |
| main menu, Styles window | 4 styles, "Calle de ladrillo" listed | `a_menu.jpg`, `b_styles_window.jpg` |
| City Properties (Berlin copy) | box "Calle de ladrillo" under the 3 stock boxes; unticked the 3 stock ones, OK: `SetCityScheme from City Properties ... boxes 00000008 = Brick Lane`, `families re-read (City Properties) ... 712 member(s) left out` | `d_city_properties_open.jpg`, `d_city_properties_brick_only.jpg` |
| Styles window in the city | detail "Calle de ladrillo", "Paquete: brick_lane.ini", Spanish description, "Esta ciudad: Calle de ladrillo (Opciones de ciudad)" | `f_styles_in_city_brick.jpg` |
| editor, Origin "Importados (bldimport)" | the 9 buildings by their Spanish names, picture caption "Casa adosada de ladrillo (38002)" | `f_editor_imported_es.jpg` |
| buildings grow (speed 4, 2/9/2067 -> 2/28/2070, saved) | `styleset_count.py`: **187 Brick Lane** new (all R: 3100 79, 3300 57, 3700 39, 3900 12), NA copy 847, base 1,582, 0 European, 0 Asian. No commercial-light class grew at all in that run (classes 5100 / 5500 / 5700 absent from the count), so the 3 shops were not tested here; stylesets measured them (87 C) | `work/growth_berlin.txt`, `e_after4min.jpg` |
| that save, mods off (`sc3dev run -Stock`) | loads and runs: Frida read-only probe after the load, `cSC3App::mpThis` (0x004fa86c, cv_data.tsv) +0x40 mpCityViewWin set, +0x48 mpCity set, +0x169 mbSomeCityHasBeenStartedAlready = 1, `pMainMenuWin` (0x004faa3c) NULL; process alive 3 min. **No picture**: the desktop was covered (another app full screen) and the stock run has no frame dump | `work/cityprobe.py`, logs/s2_stock |
| Europolis 1024 (fresh copy), mods on | loads with `boxes 0000000F = NA+EU+Asia+Brick Lane`, `TRAVERSE: 1024x1024 map`, runs at speed 4 (5/16/2100, 33,059,922 people) | `g_europolis1024_running.jpg`, logs/s3_1024 |

Logs: handled faults only the known ones (46 and 4 x `KERNEL32.DLL+0x1CA9E` = the Blt hook's IsBadReadPtr probe,
1 x `SC3U.exe+0x84122` at start, packs section 3). No crash. Posted clicks at the main menu fall through the Styles
window to the menu button under it (modal main menu), so selecting a row was done in the city.

Not checked in game: the names in a German / French / Italian / Dutch / Swedish / English game (file read-back only).

## 5. Importer suite

`run_all.sh <work> stage\release stage\kits` (normal mode, test slot, hub off, no SC4 arguments: the SC4 steps need
the owner-local SC4 files): **26 of 26 steps passed**, wall 630 s (`dev\bricklane\work\runall.log`). Its pristine
game (`stage\release`) has the Spanish twin, so all 15 golden cases ran the new twin path, Python = page.

## 6. Files

Repo (worktree `dev\bricklane\wt`, not committed):
- `re/tools/bldimport/bldimport.py` (names per language + twin, check), `re/tools/bldimport/bldweb.js` (same rule)
- `re/tools/styles/examples/brick_lane/make_models.py` (NAMES), `style.json` (sv), `README.md`
- `re/scripts/lan_release/stage_lan_release.py` (mods\styles), **new** `re/scripts/lan_release/zip_sync.py`
  (ignored by `/re/scripts/*` in `.gitignore`: commit it with `git add -f`, like the other lan_release files)
- MAIN: `verify/bricklane/RESULTS.md`, `verify/bricklane/manifest_compare_vs_release1206b.txt`, `re/sessions/STATUS_bricklane.md`

Local only: `verify/bricklane/{owner_shots,work,logs}`. Gitignored, outside the worktree: `stage\src` (Brick Lane
installed), `stage\src_backup_bricklane_20261207`, `stage\pack_src_1207\brick_lane`, `stage\release_bricklane`,
`stage\zip_bricklane`, `dev\bricklane\tree` (relinked from release_bricklane, holds `BL Berlin.sc3` / `BL Europolis
1024.sc3`), `dev\bricklane\tree_1206_old` (the old tree, can go).
