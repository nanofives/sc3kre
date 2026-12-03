# mpe2 E2 protocol: the same pinned save on two PCs (2026-12-03)

Question (re/analysis/MULTIPLAYER_PLAN.md 3.5, open after E1): one save, every `cRZRandom::Seed` pinned, stock game. Are
the saves at day +60 and +365 byte-identical on LIVING-PC (Ryzen 7 5800X, Windows 11 10.0.26300) and MARIANO-PA
(Core Ultra 9 285K, 8 P-cores + 16 E-cores)?

## 1. What both PCs run

| item | value |
|---|---|
| game binaries | SC3U.exe (import-patched, SHA-256 `e5b6330c46e3a3c8...`) and every `Apps\*.dll` / `*.DLL`: **identical on both PCs**, checked 2026-12-03 by pulling all 36 of MARIANO-PA's files (remote_pull) and hashing them against `dev\mpe2\tree\Apps` and `stage\release\Apps` (table 1.1) |
| loader | `Apps\sc3mods.dll` from LIVING-PC's tree (bundle `files\`). MARIANO-PA's own loader is an older build (126,976 bytes, `6917d9e6...`) and is NOT used |
| mods | none. `SC3MODS_LIST=sc3winonly.dll` (windowed stock control, bundle `inst\`), `SC3MODS_MULTI=1`, `SC3RESIZE_WINMEM=0` |
| tree | LIVING: `dev\mpe2\tree` (hard-linked from `stage\release`, label 2026-12-02b). PA: `<game>\stage\mpe2_pa\tree`, built by `mktree.py` from the player install, every file hash-checked against `tree_manifest.json` (3,700 files). The player's mod DLLs and community DLLs in its `Apps\` (SC3KCivicDeals, SC3KExtraCheats, SC3KUApacheFlyover, sc3*.dll) are left out: the game maps every DLL in `Apps\` |
| preferences | `Apps\SC3.cfg`, `SC3Net.cfg`, `SC3U.ini` from LIVING-PC (bundle `files\`). MARIANO-PA's own SC3.cfg differs in 27 bytes from offset 20,500 (player settings) and is NOT used |
| save | `Cities\Frankfurt, Germany.sc3`, SHA-256 `259b4d341cad1a39...`, the same file on both PCs (MAIN, dev tree and MARIANO-PA all hash equal) |
| driver | `re/tools/mpe1/twin.py` + `twin.js` (E1 harness, extended in mpe2): Frida 17.22.1 spawns each game, hooks every Seed copy before the first sim DLL maps |
| seeds | pinned: every call of all 21 `cRZRandom::Seed` copies gets `fnv1a("<module>+<site>#<n>") ^ 0x5eed1202` (E1 rule) |
| disasters | off (`--disasters 0`: SimPrefs `bEnableDisasters` prefs+0x86 = 0) |
| speed | 3 (666 ms per day), started by posted speed + resume messages after an 8 s settle |
| stops | the clock is held inside `tick_day` 0x1000aa4d onLeave at day d0+60 and d0+365 (d0 = 2471554), saved through the Save command (CLSID 0x410438DD) to `<game>\d60\twin.sc3` / `d365\twin.sc3`, the hold released by `sc3_simclock_resume` 0x1000a145 between them |
| fix-b8 | `--fix-b8`: SIMDSTR disaster layer obj+0xb8 = 0 right after its ctor 0x10007978 (E1 finding 2: never initialised, saved, never loaded; heap garbage otherwise) |
| games | 2 per run (A and B, 25 s apart), so each PC also checks itself |
| PA runs | `e2_pa_default` (OS scheduling) and `e2_pa_ecores` (process affinity = the E-cores only, from GetSystemCpuSetInformation EfficiencyClass, set before the game runs) |
| recorded per run | `host.json` (CPU name, Windows build, registry `Software\Electronic Arts\Maxis\SimCity 3000 Unlimited` both hives 32-bit view, user LCID, Python/Frida versions, the SHA-256 of every module game A had loaded, system DLLs included, WOW64 path mapped), per game `agent.log` with the x87 control word and MXCSR of the sim (clock) thread and the game thread (`FPU` lines), `report.json` (seed sites, ticker ids, ...) |

### 1.1 Binary check, MARIANO-PA player install vs LIVING-PC (2026-12-03)

Identical (SHA-256, first 12 hex): AUDIO 5165dd513780, GIMEX b8604f721af2, GZGraphicD 48201f476121, GZResourceD 92e59f0f972f,
GZSOUNDD 06d44d013b91, GZServiceD 751dd05520e9, GZTOOLSD b611ff2c959e, GZWIND 40255ebb0f42, GZWWWD fa229e7c27cf,
MSVCIRT 647f7534aaae, MSVCP60 2b6b93c2d669, MSVCRT 2d5670881a6d, MaxisAddOn 1f5c73b4e22f, SC3U.exe e5b6330c46e3,
SCENARIO 77a111cb04b8, SIMADV c1183ae8e9a0, SIMBABLD c2c6ea4f968b, SIMCITY 565460489634, SIMDIRT f1708fc1c2ab,
SIMDSTR ea34242ad1bf, SIMECO 577ddf14c1c7, SIMGEOM 17a76e833412, SIMINIT 4472eaac040f, SIMMISC a5ef33030065,
SIMNTWRK 693f65724a08, SIMRCI 41378d72f09f, SIMSERV 865f66bb4ca2, SIMSPR eec715009152, SIMUI 2efdf265d3ce,
SIMUTIL ab99cc46a803, STRTSIM c02ce38f8ac7, SimTransit b478ded4a2f3, UV e81ade5b27c8, simvariables 24c6f6b56b8a,
goggame-2086050016 4a23eac1a884, SimUtil2.dat 91f7e1169dbf. Different: sc3mods.dll (loader), SC3.cfg, SC3U.ini (all
replaced from the bundle). The 26 game DLLs also equal `original\modules` where it holds them (SIMCITY, SIMSPR,
GZGraphicD checked).

### 1.2 Bundle v2 (2026-12-03, after the first PA attempt stopped at the tree step)

MARIANO-PA's install is an older LAN update: its `mktree.json` listed 7 critical mismatches, all `Apps/sc3lang/*.txt`
(the mods' text tables), and as notes 36 missing files (`manifest.json`, netmod `SC3StringsNetpack_*.IXF` overlays,
`langtwin/es`) and 3 different (`Cities/Europolis 1024.sc3`, `mods/netmod/overlay/Apps/Sys/SYS.PAK`,
`sc3mods_patch.ps1`). Bundle v2 carries all 45 of those files in `files\` (`mkbundle.py --extra-from` PA's
`mktree.json`), so the PA tree is now byte-identical to LIVING's in all 3,700 files. Zip root = the bundle contents.

Which files a stock E2 game opens (`verify/mpe2/files_opened_stock.txt`, CreateFileA/W hook in twin.js, 3-day run):
379 paths inside the tree, all under `Apps\Res\` (361), `Apps\Sys\` (`SYS.PAK`, `sc3netmap.ini`,
`sc3netmapoverload.ini`, `tickeradvertisements.html`), `Apps\SC3.cfg`, `SC3Net.cfg`, `SC3U.ini` and the test save.
Nothing under `mods\`, `community\` or `Apps\sc3lang\`. So the stock run reads `Apps\Sys\SYS.PAK` (272,564 bytes,
`bb4e31261926...`), which matched on MARIANO-PA. The SYS.PAK that differed there is the netmod overlay copy under
`mods\netmod\overlay\`, which only sc3netmod reads (mods off). The other opens in `Apps\` (`aurora.dll`,
`jengine.dll`, `oculusmedium.exe`, `petromod_nvidia_profile_identifier.ogl`, ...) are files that do not exist there,
probed by the graphics driver, not by the game.

Dry run of v2 on LIVING-PC against a copy of `stage\release` with those 45 files removed: 3,700 of 3,700 placed
(51 from the bundle), 0 critical, both games IDENTICAL at +3 / +6.

Note: the game's `msvcrt.dll` at run time is the SYSTEM one (`C:\WINDOWS\SysWOW64\msvcrt.dll`, a KnownDLL), not
`Apps\MSVCRT.DLL` (LIVING `host.json`). So the CRT math and `rand` code can differ between PCs with different
Windows builds; `host.json` records its hash on each side.

## 2. LIVING-PC half (done 2026-12-03, `verify/mpe2/e2_living/`)

```
test-slot bash -c 'py -3.12 dev/mpe2/wt/re/tools/mpe1/twin.py --tree dev/mpe2/tree --inst dev/mpe2/inst \
   --city "Frankfurt, Germany.sc3" --out verify/mpe2/e2_living --days 60,365 --speed 3 --disasters 0 --pin --fix-b8 --games 2'
```

| save | bytes | SHA-256 | A vs B |
|---|---|---|---|
| `A\d60\twin.sc3`, `B\d60\twin.sc3` | 690,953 | `a58b5fc022516ff373221e7ead1e71f4995da3b44629ad1d5a6fa7e516d64c7a` | IDENTICAL |
| `A\d365\twin.sc3`, `B\d365\twin.sc3` | 689,801 | `b0bd3bfca95abafdc478ba5a8704c039914b29e34775a0b60f4c529a92b61c22` | IDENTICAL |

The +60 save is also byte-identical to E1's `verify/mpe1/run2_pin/A/twin.sc3` (2026-12-02, single stop, no fix-b8).
FPU state, both games: x87 control word `0x27f` (53-bit precision, round to nearest, all exceptions masked) on the
sim thread and the game thread at every read; MXCSR `0x1f80` / `0x1fa0` (they differ only in the sticky
precision-exception flag, bit 5, a status bit, not a control bit). Host: AMD Ryzen 7 5800X, 16 logical CPUs (no hybrid),
Windows 10.0.26300, LCID 0x0c0a, no `SimCity 3000 Unlimited` registry key in either hive.

## 3. MARIANO-PA half (second child)

Bundle: `MAIN\stage\mpe2_bundle\` (folder) or `MAIN\stage\mpe2_bundle.zip` (one file, 3.8 MB), logical path for
remote_pull from MARIANO-PA: `proyectos/Simcity/stage/mpe2_bundle` (or `.../mpe2_bundle.zip`). `bundle_sha256.json`
lists every file.

1. Pull the bundle to `C:\Users\<user>\Desktop\Proyectos\Simcity\stage\mpe2_bundle\` on MARIANO-PA (the player
   install's own `stage\` folder; nothing else in the install is written).
2. `py -3.12 -c "import frida; print(frida.__version__)"` must print 17.22.1. If Frida is missing:
   `py -3.12 -m pip install frida==17.22.1`.
3. No SimCity running (the owner's game would hold its own window; the test games use `SC3MODS_MULTI=1` anyway).
4. `pwsh -NoProfile -File <install>\stage\mpe2_bundle\run_pa.ps1` (from PowerShell; it resolves `py.exe` itself).
   One line per step. It stops at step 2 if any file under `Apps\`, `Buildings\`, `Scripts\` or the test save does not
   match the manifest ("critical mismatches: N"). Then runs `e2_pa_default` and `e2_pa_ecores` (about 6 min each,
   through the workspace test slot when present), and writes `out\compare.txt` (PA A vs PA B, LIVING A vs PA A, at d60
   and d365).
5. Results stay in `<install>\stage\mpe2_pa\out\` for this child to pull: `e2_pa_*\{A,B}\d60|d365\twin.sc3`,
   `e2_pa_*\host.json`, `e2_pa_*\{A,B}\agent.log`, `report.json`, `compare.txt`, `..\mktree.out`.

Dry run of steps 1-5 on LIVING-PC (2026-12-03, `-Game stage\release -Days 3,6 -Runs default`, scratch work folder):
3,700 of 3,700 files placed, 0 critical mismatches, both games IDENTICAL at +3 and +6.

## 4. Phase 2 (this child, after the PA saves are in place)

Pull `proyectos/Simcity/stage/mpe2_pa/out` from MARIANO-PA, then `cmpsec.py` LIVING A vs PA A (and PA A vs PA B) per
stop. Any difference is explained section by section with evidence: `host.json` module hashes (system msvcrt,
ntdll, kernel32), the `FPU` lines (x87 control word, MXCSR per thread), the known saved counters (E1 finding 1:
petition ticker id, section `206c6e7c:02619041`), and the code that writes the differing bytes.
