# Issue #4: civic buildings stop the web importer in Chromium ("Name is not allowed.")

nanofives/sc3kre#4, reported on Vivaldi 8.3 (Chromium 156), Windows 10. Branch `child/issue4`.

## Cause

The importer wrote four ini-format files: `Apps/PlugIn/bldimport/bldimport_civic.ini`, `bldimport_landmarks.ini`,
`Apps/PlugIn/bldimport_rewards/bldimport_rewards.ini` and `bldimport_types.ini`. Chromium on Windows refuses to create
any `.ini` name through the File System Access API.

Chain, from the Chromium source (main, read 2026-12-18):

- `content/browser/file_system_access/file_system_access_directory_handle_impl.cc`: `GetFile` / `GetDirectory` /
  `RemoveEntry` call `GetChildURL`, which returns `kInvalidArgument, "Name is not allowed."` when
  `IsSafePathComponent(basename)` fails. Blink turns that into the TypeError in the report.
- `file_system_access_manager_impl.cc` `IsSafePathComponent` (local, non-sandboxed folders): illegal characters, trailing
  `.` / `~` / space, shell extensions `lnk` / `scf` / `url` / `{clsid}`, then
  `permission_context_->IsFileTypeDangerous(name)`, then `base::IsReservedNameOnWindows`.
- `chrome/browser/file_system_access/chrome_file_system_access_permission_context.cc` `IsFileTypeDangerous`: the
  Safe Browsing download danger level of the extension is `DANGEROUS`.
- `components/safe_browsing/content/resources/download_file_types/download_file_types.asciipb`:
  `extension: "ini"` (comment "Generic configuration file."), `platform: PLATFORM_TYPE_WINDOWS`,
  `danger_level: DANGEROUS`. `cfg` is DANGEROUS too. `txt`, `json`, `csv` have no platform setting, so they take the
  default `NOT_DANGEROUS`. `dat`, `pin`, `ixf`, `pak` are not listed (default).

The report matches it step by step: `bldimport.dat` and `bldimport.pin` were written, the temp file
`bldimport_civic.ini.bldimport-tmp` was created (its extension is `bldimport-tmp`), then `th.move('bldimport_civic.ini')`
failed (caught), and the fallback `getFileHandle('bldimport_civic.ini', {create: true})` threw. writeNew never removed
its temp file. Landmarks with a milestone or purpose, and rewards, would have hit the same wall on the next files.

The page tests did not see it because their folder stand-ins (`webtest/pagetest.js` MemDir, `webtest/nodefs.mjs`)
accept every name, and OPFS (the sandboxed file system) skips these checks.

A live Chrome check was tried and could not reach the name check: in headless Chrome 159, a CDP-dropped file gives a
real local handle, but `move()` asks for write permission first (a prompt that headless cannot answer: "PENDING" for
every name, `SecurityError: User activation is required` without a gesture). A CDP-dropped folder gives `null` from
`getAsFileSystemHandle`. So the evidence is the source chain above plus the report's own sequence.

## Fix

- Importer (`re/tools/bldimport/bldweb.js` and `bldimport.py`, same names in both so the outputs stay byte-identical):
  the four files are named `.txt`. Contents unchanged. The game's plugin scan reads only `*.pin` and sprite `*.DAT`, so
  a `.txt` in a plugin folder is ignored by the game itself.
- Mods: `sc3resize` `cv_path` (used by CIVVAR / CIVSTYLE, NEWREWARD, LMBUFF, LMLOCK, LMSEL) resolves a `.ini` leaf to
  its `.txt` twin when that file exists, else to the `.ini`. `sc3mods.dll` (loader, reward types) reads
  `bldimport_types.txt`, else `bldimport_types.ini`. Old installs keep working.
- `handleFS.writeNew`: on any failure it removes its `.bldimport-tmp` and throws
  `BldError("could not write <rel> in the game folder: <browser message> (the browser refuses to create a file with this
  name)")`. Removal of an old entry goes through the handle's own `remove()` when the browser has it (Chrome 110+, seen
  on local handles in Chrome 159), which needs no name, so a `.ini` left by an older install (Python tool, or the .zip
  path) can be removed from Chromium. Falls back to `removeEntry(name)`.
- Tests: `webtest/pagetest.js` and `webtest/nodefs.mjs` apply the same Chromium name rule (TypeError "Name is not
  allowed."), and their file handles gained `remove()`.

## Evidence (LIVING-PC, 2026-12-18)

| check | result |
|---|---|
| `run_all.sh` normal mode, branch code, old test adapters (`dev\issue4\work\suite.log`) | 25 of 26. golden.mjs (bldweb.js = bldimport.py, every file + frame of 13 cases, civic: `bldimport_civic.txt`, `bldimport_rewards.txt`, `bldimport_types.txt` equal), install_golden, all 11 pagetest cases PASS |
| the one FAIL, `zip_golden.mjs` (2 of 6: "state.json + 11 backups, nothing else (25 entries)", "the file the install created is listed for deletion") | the same 2 FAIL with main's bldweb.js (HEAD~1) on the same inputs: already broken on main, not this change. The kenney case now also creates the bricklane `overlay/langtwin/es/...` file, and the test expects exactly one created file |
| strict adapters (Chrome name rule in `pagetest.js` and `nodefs.mjs`), branch: `SUITE_ONLY='install_golden\|pagetest\.mjs\|sc3pack_golden\.mjs'` (`strict_branch.log`) | 17 of 17 |
| strict adapters, main's bldweb.js, `pagetest.mjs civic` (`strict_main_civic.log`) | FAIL `TypeError: Failed to execute 'getFileHandle' on 'FileSystemDirectoryHandle': Name is not allowed.`, the reporter's error |
| `fsa_names.mjs` (new suite step) | 8 of 8: output names pass, a refused name gives `could not write Apps/PlugIn/bldimport/refused_by_chrome.ini in the game folder: Name is not allowed. (the browser refuses to create a file with this name)` and leaves no temp file, an old `.ini` is found, read and removed through its handle |
| `install_golden.mjs --case civic` (page install, re-install, restore into a hard-linked temp game folder through the strict adapter) | 8 of 8, no `.bldimport-tmp` / `.crswap` left |
| sc3resize.dll and sc3mods.dll build (VC, `sc3dev build issue4`) | clean |
| in game, `.txt` names (`bldimport.py build` of `make_testmodels.py --civmod` + a landmark with milestone and purpose into `dev\issue4\tree`, Farmsville, windowed, no input; logs `dev\issue4\inst\run1_txt`) | loader: `reward types of ...\bldimport_rewards\bldimport_types.txt`, 38001 and 38002 declared. `CIVVAR> base 0xD2: ... "Test police look" ... "Test police look 2x2"`, 2 looks. `NEWREWARD> on: 2 reward row(s) from ...\bldimport_rewards.txt`, then `...bldimport_rewards.txt read by the game's ini class (EnumEntries true): 2 of 2 row(s) are reward items` |
| in game, the same four files renamed back to `.ini` (old install; logs `run2_ini`) | the loader, CIVVAR and NEWREWARD read the `.ini` files, `EnumEntries true`, 2 of 2 |

## Order of release

The page must not go live before a mods release with this change. A released `sc3mods.dll` reads only
`bldimport_types.ini`: a player who placed an imported reward and reinstalls from the new page would get
`bldimport_types.txt` (the old `.ini` removed by the install state), the loader would not declare the reward types,
and the game stops loading that city (sc3resize_civic.c header). Civic looks and landmark rules would silently not
apply. Publishing the page: `py -3.12 re/tools/bldimport/sync_css.py --publish` (it also ships the bricklane
per-language names of 2026-12-07, which `docs/buildings/importer/bldweb.js` does not have yet).

Not fixed here: a run that stops halfway keeps no `state.json`, so the next install adopts what it wrote as game files
(the reporter's `bldimport.dat` / `.pin`). The reply asks the reporter to delete them. `bldimport.py` behaves the same.
