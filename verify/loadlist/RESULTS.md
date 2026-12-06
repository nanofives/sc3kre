# loadlist: extra load list for sc3mods.dll (round 2026-12-06)

Contract for other authors: `re/analysis/LOADER_CONTRACT.md`. Status and files: `re/sessions/STATUS_loadlist.md`.

## Verdict

Other packages add DLLs with a file of their own, `Apps\sc3mods.d\<package>.ini` (`[load]`, one relative path per
line). sc3mods.dll loads those DLLs after all of ours, in file-name order and then line order, with the same
`sc3mods_loading()` gate. Switch for all of them: `SC3MODS_EXTRA=0`. Switch for one package:
`sc3mods.ini [extra] <package>=0`, also written by a new "Otros paquetes" checkbox on the "Activar mods" page. Bad
entries are logged and skipped, and the game started and loaded a city in all 7 cases.

## 1. How the loader works today, and what his replacement does (static)

- Ours (`re/harness/src/sc3mods.c`): the patched `SC3U.exe` imports `sc3mods.dll`, so its `DllMain` runs in process init.
  It loads the built-in `k_default_list` (12 DLLs, `sc3resize.dll` first) from its own folder, or from `SC3MODS_DIR`
  + `SC3MODS_LIST` under the test harness. `sc3mods.ini [mods] <dll>=0` skips a listed DLL and `[env]` sets switches.
  Nothing can be added to the list without rebuilding the DLL.
- His Nano `sc3mods.dll` (`E29018A8`) is our 12-02b build (`8F91799D`, same 127,488 bytes) with 5 changed byte runs:
  the PE checksum (file 0x168), one section header byte (0x238), the two pointers to the default list in `decide()`
  (0x5aa, 0x614) redirected to a new string written into zero padding at 0x1cd2c. That string is our 11-DLL list +
  `;MoonRailNative.dll`.
- His Regular `sc3mods.dll` (`695C6701`, 422,400 bytes) is his own "sc3mods combined 1 (2026-11-08)" build
  (`sc3mods-features.pdb`), with a long list of his split DLLs. It forces `SC3PERF_TRAFFIC_MT`,
  `SC3PERF_TRAFFIC_MT_SMOOTH` and `SC3LANDFILL_INDEPENDENT`.
- Neither of his reads any extra file: every DLL beyond ours needs his binary.

## 2. Design choices

| question | decision | why |
|---|---|---|
| where the list lives | drop-in `<dir>\sc3mods.d\<package>.ini`, not lines in `sc3mods.ini` | the package owns the file (install = copy, uninstall = delete), his installer's whole-file hash checks keep working, two packages never edit one file, our page rewrites `sc3mods.ini` and our zip and updater never touch `sc3mods.d` |
| paths | relative to the folder of sc3mods.dll (Apps); subfolders allowed; no `:`, no leading slash, no `.` / `..` / empty part, no wildcard or quote, must end in `.dll` and exist | the DLL can only sit under the game's Apps |
| order | after every DLL of ours, files by name (case-insensitive), lines in order | ours set up the GZGraphicD notification first, the package controls its own order |
| missing / failed | one log line, next line goes on | game always starts |
| our names | `sc3resize.dll` ... `sc3mp.dll`, `sc3mods.dll`: ignored with a log line; any base name already loaded is skipped | no double load, no shadowing |
| off switch | `SC3MODS_EXTRA=0` (env or `[env]`), `[extra] <package>=0` per package | same pattern as `[mods]` / `[env]` |
| page | "Otros paquetes" on page 1 of "Activar mods": one checkbox per package (3 fit; with 4+, 2 rows and "y N más"), sc3resize MTEXTRA, `SC3RESIZE_MTEXTRA=0` hides it | the player can turn off a broken third-party package without deleting files |
| loader size / AV | 3 new kernel32 imports (`FindFirstFileA`, `FindNextFileA`, `LoadLibraryExA`), nothing injection-like; 127,488 -> 130,048 bytes | |

## 3. Game checks (dev\loadlist\tree, Europolis, posted input only, `verify/loadlist/run_cases.py`)

Each case: built-in list, no `SC3MODS_ANYLOAD` (the real guard), wait for "city HUD became visible", alive 5 s later,
then that PID stopped. Test DLL `sc3loadtest.dll` (`re/harness/src/sc3loadtest.c`, never shipped) writes one line:
whether the guard passed, how many of our 12 DLLs are mapped, whether GZGraphicD is mapped.

| case | package files | sc3mods.log (extra lines) | test DLL line | city |
|---|---|---|---|---|
| none | none | no extra line, `12 mod(s) loaded` | none | PASS (5 s) |
| listed | `a_first.ini`: `sc3loadtest.dll`, `ltsub/sc3loadtest_b.dll=1`; `z_last.ini`: `sc3loadtest_c.dll` | loaded in that order, `3 DLL(s) loaded from 2 package file(s)` | all 3: `sc3mods_loading=1, 12 of 12 sc3mods DLLs already mapped, GZGraphicD mapped: no` | PASS (6 s) |
| missing | `not_there.dll`, `ltsub\not_there_either.dll`, `sc3loadtest.dll` | 2 x `not found, skipped`, then loaded | 1 line | PASS (5 s) |
| badpath | 11 bad lines + `sc3loadtest.dll` | `..\`, `ltsub\..\`, `.\` -> `'.' or '..'`; `C:\Windows\System32\version.dll`, `\x.dll` -> absolute; `ltsub\\x.dll` -> empty folder name; `x*.dll` -> wildcard; `.log` -> not a .dll; `sc3perf.dll`, `sc3mods.dll` -> ours, ignored; `kernel32.dll` -> already loaded; then loaded | 1 line | PASS (6 s) |
| failload | `ltbad.dll` (text, not a PE), `sc3loadtest.dll` | `LoadLibrary ltbad.dll failed, GetLastError=193`, then loaded | 1 line | PASS (6 s) |
| off | listed's files + `[env] SC3MODS_EXTRA=0` | `SC3MODS_EXTRA=0, sc3mods.d not read` | none | PASS (7 s) |
| pkgoff | listed's + `b_two.ini` (missing DLL) + `b_three.ini` (`=0` line), `[extra] a_first=0` | `a_first: turned off in sc3mods.ini [extra]`, `b_three: ... =0 in its file`, `b_two: not found`, `z_last: loaded` | only `sc3loadtest_c.dll` | PASS (6 s) |

Page (pictures in `owner_shots/`, JPEG, not committed):
- `01_two_packages_page1`: "Otros paquetes" under "Menú principal": `a_first (2/2 DLL)`, `z_last (1/1 DLL)`, clear of
  the notes.
- `02_package_unticked`: `a_first` unticked, then OK: `sc3resize.log` `MTEXTRA> package a_first off at the next start`,
  `sc3mods.ini` = `[extra] a_first=0`. The pkgoff case shows the loader honours that key.
- `03_four_packages_one_off`: 4 package files: `a_first` (off, unticked), `b_three (0/1 DLL)`, "y 2 más (ver
  sc3mods.log)". The column ends at 344, the notes start at 356.

## 4. Other checks

- All 13 DLLs build (`sc3dev build loadlist`), no warnings in the changed files.
- `py re/tools/sc3lang.py check`: 817 keys in 7 tables, 0 missing, 0 format mismatches (2 new keys,
  `resize.mt_extra`, `resize.mt_extra_more`, machine-translated in fr/de/it/nl/sv).
- `sc3mods_patch.ps1 -Check` on the tree with a demo package: `other package demo (sc3mods.d\demo.ini): ...`, notes for
  the refused `..\x.dll` and the missing file, and `sc3loadtest.dll` in Apps not reported as unknown.
- Jotti (13 engines), new `sc3mods.dll` (sha256 `50d7bcac...`): 0/13. New `sc3resize.dll`: 0/13. The built loader has no
  home path, user name or PDB path in it.

## 5. What a release needs

New `sc3mods.dll`, `sc3resize.dll`, the `sc3lang` tables and `sc3mods_patch.ps1`. No new file in the zip.
`sc3mods.d\` is made by other packages. `sc3loadtest.dll` is never shipped. Run a Jotti scan again on the release
build.

Not done / not tested: his real package (rule: never run his installer or load his DLLs). With his Nano edition the
file would be `Apps\sc3mods.d\sc3ku.ini` listing `MoonRailNative.dll`. That is the one DLL his Nano list adds to ours.
Note: `cases/*/sc3mods.log` holds local paths, keep the case folders out of commits.
