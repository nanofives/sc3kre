# SC3KU Enhancement Collection 2026-11-09, standalone edition: static map

Stream sc3kuint, 2026-12-06. Static analysis only: nothing in the package was built, run, installed or copied into the
repo. PE parsing and disassembly with pefile + capstone from scratch scripts outside the package folder.

Path shorthands:

- `KU/` = `dev/_ext_sc3ku_1109/x_standalone/`
- `KUSRC/` = `dev/_ext_sc3ku_1109/x_source/`
- `STOCK/` = `original/gog_2.0.949/Apps/` (GOG 2.0.949 install copy, manifest `original/gog_2.0.949/gog_manifest.csv`)
- `MOD/` = `original/modules/` (stock DLLs, hashes in `original/modules/ANCHORS.txt`)

Rules of evidence: every claim cites a file:line, a file offset or an RVA. "Source" claims come from the provided
source. A source file is mapped to a DLL only by string evidence (log strings, cheat phrases, ids found in the binary);
the package itself claims no exact rebuild for these DLLs (`KUSRC/Combined/Source/runtime-entrypoints.json:134-298`,
every standalone plugin listed under `OtherRuntimeModules` with "exact rebuild mapping not established").

---

## 0. Provenance facts that apply to everything below

- `KU/Source` is byte-identical to `KUSRC/Standalone/Source` and to `KUSRC/Combined/Source/Legacy-RC7` (the only
  difference is `ForestFill/build.ps1`, present in Standalone only): `diff -rq`, run 2026-12-06.
- The standalone runtime DLLs are the RC7 builds. The Combined installer catalog accepts them as the "before" state and
  replaces several with newer builds, e.g. `SC3KULargeFire.dll`: standalone 65FDD18E.. is `AllowedBefore`, Combined
  installs AA041C35.. (`KUSRC/Combined/Source/Installer/combined-package.json:1259-1267`).
- The 512+/1024 variants live in `KUSRC/Combined/Source/work/sc3-xl-native/*`, `work/hydro-xl`, `work/waterfront-xl`,
  `Asset-tools/waterfront-xl/patch-piers.py`. They are NOT what the standalone ships.
- Build toolchain recorded in the binaries: Zig / clang 18.1.6 for all `SC3KU*` DLLs except Apache
  (`.debug_line` strings in WF1 at file 0x6ea90: "clang version 18.1.6 (https://github.com/ziglang/zig-bootstrap ...)";
  build dir `/workspace/scratch/c005853f1cc5/luxury_park_work/package` at 0x6ea57). `SC3KUApacheFlyover.dll` carries
  "GCC: (GNU) 13-win32/13-posix" and `./mingw-w64-libraries/winpthreads/src/rwlock.c` (file 0x36d58, 0x35d6c), image
  base 0x61800000, imports `msvcrt.dll`.
- Every module guard in the sources matches our stock modules (TimeDateStamp / SizeOfImage read from `MOD/`):
  SIMGEOM 0x38FD54B7/0x36000, SIMRCI 0x38FD559F/0x60000, SIMDIRT 0x38FD5458/0x2A000, SIMCITY 0x38FD5441/0x1B000,
  SIMSPR 0x38FD55E5/0x7D000, SIMUTIL 0x38FD5698/0x30000, SIMDSTR 0x38FD547C/0x41000. The exe guard
  0x63732172/0x11B000 (`Weather/WeatherDllDirector.cpp:528-529`) matches both the GOG exe (42E30CE0) and our anchor
  (49DD55E1).

---

## 1-2. Per DLL: source and mechanism

### 1a. The building template (parks, waterfront, piers, hydro): one binary, constants patched

Six parks DLLs, seven `SC3KUWaterfront*`, seven `SC3KULuxuryPier*` and `SC3KUDamTest` share one Zig build of
`Source/Native/LuxuryPark/LuxuryParkDirector.cpp`: same TimeDateStamp 0x6ABB1AC8, same `GZDllGetGZCOMDirector` RVA
0x2CE0, same 25 libunwind exports, log format `LUXURY_PARK_V05|%llu|%s` present in parks and waterfront, and the PDB
name `SC3KULuxuryPark.pdb` inside `SC3KUDamTest.dll` (file 0x5a234). Byte diffs:

- Botanical vs KoiGarden: same size 455,168, 15 differing runs / 72 bytes, all in the id immediates
  (.text RVA 0x15EE, 0x1781, 0x19E7, 0x1A00, 0x1A43, 0x1D02, 0x1D19) and the five asset path / log / cheat strings in
  .rdata 0x5200D..0x5225E.
- Waterfront1 vs Waterfront2: same size 465,408, 10 single-byte differences: the piece index 01->02 in the same
  immediates, plus `SC3KUWFront1.log`, `wfront1`, `WFRONT_NATIVE_PIECE_1`.
- Waterfront1 vs LuxuryPier1: 18 runs / 78 bytes: group byte 0x70->0x80 (0x7766_70_32 -> 0x7766_80_32), message
  family byte, names `WFront`/`IvPier`, `Waterfront`/`LuxuryPier` asset paths, and two immediates inside `.wftool`
  (RVA 0x7B865, 0x7B9ED).
- So the 14 waterfront/pier DLLs differ only in constants. The parks differ from the waterfront ones by the two appended
  sections `.wftool` (va 0x7B000, vsz 0x12EC) and `.wfheigh` (va 0x7D000, vsz 0x12DC) and the jumps into them.

Template behaviour (`LuxuryParkDirector.cpp`): `OnStart` -> `AddHook` (:93). `PostAppInit` registers one cheat and
`AddNotification` for it, then message-server notifications for the menu message, PreCity 0x311FDAE5 and PostCity
0x511FDAE5 (:101-103). `DoMessage`: menu message or cheat 0x230E27AC with `dwData1==cheat id` -> `Place()` (:111-112).
`Place()` requires all five asset files (:46-49), SIMCITY 0x38FD5441/0x1B000 with city vtable slot 78 == SIMCITY+0x2B3A
(:61-62), SIMGEOM BuildingLayer slot 21 == SIMGEOM+0x7D5B and slot 28 == +0x7E64 (:67-68), then calls slot 21
`PlaceByKey(key,false,false)` which opens the stock placement cursor (:74-79). No game memory is written.

Constants read from each binary at the template offsets (scratch `tmplconst.py`; .text RVA 0x15E6 instance, 0x15EE group,
0x15F6 type, 0x1781 director, 0x1D02 menu compare, 0x1D19 cheat compare, cheat phrase after `INIT_BEGIN`):

| DLL | director | occupant key (type 0x207EDC0E) | menu msg (PMSG) | cheat id | cheat phrase | 0x10001613 |
|---|---|---|---|---|---|---|
| SC3KULuxuryPark | 0x6C757875 | 0x6C757871, 1 | 0x6C757873 | 0x6C757874 | luxury park | stock call |
| SC3KUSLXPark | 0x6C757885 | 0x6C757881, 1 | 0x6C757883 | 0x6C757884 | slx park | stock call |
| SC3KUBotanical | 0x6C757895 | 0x6C757891, 1 | 0x6C757893 | 0x6C757894 | botan park | stock call |
| SC3KUKoiGarden | 0x6C7578A5 | 0x6C7578A1, 1 | 0x6C7578A3 | 0x6C7578A4 | koi garden | stock call |
| SC3KUSportRec | 0x6C7578B5 | 0x6C7578B1, 1 | 0x6C7578B3 | 0x6C7578B4 | sport park | stock call |
| SC3KURecCenter | 0x6C7578C5 | 0x6C7578C1, 1 | 0x6C7578C3 | 0x6C7578C4 | rec center | stock call |
| SC3KUWaterfront1..7 | 0x77667301..07 | 0x77667032, 1..7 | 0x77667101..07 | 0x77667201..07 | wfront1..7 | `call 0x1007B000` (.wftool) |
| SC3KULuxuryPier1..7 | 0x77668301..07 | 0x77668032, 1..7 | 0x77668101..07 | 0x77668201..07 | ivpier1..7 | `call 0x1007B000` (.wftool) |
| SC3KUDamTest | 0x6C7579D5 | 0x6C757AC1, 1 | 0x6C7579D3 | 0x6C7579D4 | dam test | `call 0x1007B000` (.htool) |

Each row's menu msg equals the `PMSG` field of its `[SC3MenuItemInfo]` row in `KU/Patches/parks-menus.json` /
`waterfront-menus.json` / `hydro-menus.json` (decoded list in `verify/sc3kuint/rows_standalone.txt`). Text / occupant /
sprite segment groups per building: text = group-1, occupant = group, sprites = group+1
(`parks-menus.json` Default.ini rows, e.g. `0x6C757870=...Text\SC3KU_LuxuryPark.IXF`,
`0x6C757871=...Occupant\...`, `0x6C757872=...Sprites\...`). Agent types parks 14317..14322
(`parks-menus.json` CitySim.ini rows).

Parks: source = `KU/Source/Native/LuxuryPark/LuxuryParkDirector.cpp` (template only; the other five are the same binary
with constants changed, no separate source). No hooks, no VirtualProtect call in the source (the import exists in every
Zig DLL; the source never calls it).

### 1b. SC3KUWaterfront1..7 / SC3KULuxuryPier1..7: no source

No source file in `KU/` or `KUSRC/` builds `.wftool` / `.wfheigh`. The only related file is
`KUSRC/Combined/Source/Asset-tools/waterfront-xl/patch-piers.py`, which takes these release DLLs and rewrites four
`cmp eax,0x1FC` immediates to 0x3FC (`patch-piers.py:30-47`).

- Exports: `GZDllGetGZCOMDirector` (0x2CE0) + 25 libunwind `_Unwind_*` / `unw_*` exports. Imports: api-ms-win-crt-*,
  KERNEL32 (incl. `VirtualProtect` IAT 0x1005B2A8, `VirtualQuery` 0x1005B2AC, `GetModuleHandleA` 0x1005B25C), no USER32
  keyboard import.
- Strings in `.wftool`/`.wfheigh` (WF1 file 0x7039e..0x71829): `WFRONT_V04|%s|piece=%u|x=%u|z=%u|rotation=%u|deck=%u|
  value=%u|free_visual_test=1`, `INSERT_BEGIN`, `COMMIT`, `ROLLED_BACK`, `SITE_REJECTED`, `TOOL_READY`,
  `WFHEIGHT_V020|%s|x=%u|z=%u|native=%u|deck=%u`, `RECONSTRUCT`, `SHORE_RULE_REJECTED`, `LOAD_READER`,
  `POST_BAD_DIMENSIONS`, `GENERIC_DOCK`, `POST_DOCK`, `POST_SCAN`, `HOOK_PRESENT_OR_CONFLICT`, `INTERFACE_MISMATCH`,
  `PROTECT_FAILED`, `INSTALLED_LOAD_PATHS`, module names SIMGEOM / SIMDIRT / SIMRCI / SIMSPR / SIMMISC.
- `.wftool` (entered from the patched place call at 0x10001613): immediates used include SIMGEOM 0x29504 / 0x294F0 /
  0x29560 (native placement-tool vtables), 0x1BE03 (city getter), 0x7E64 (tool factory), 0x3731 (create by key, IID
  0xE0FAADC7), 0x35FD (insert), 0x414F (remove), 0x214B8, 0x94D9, QI 0xC14F8955, SIMDIRT 0x5AB0 / 0x5AD0 / 0x6DF0 /
  0x6E10, factory arg 0x6856F7 (scratch `wf1_wftool.asm`). These are the same addresses `Hydro/hydro_tool.c` uses for its
  borrowed placement tool (:180, :291, :440-447, :566, :576, :587-589), so `.wftool` uses the same private-tool
  technique. It contains no `VirtualProtect` reference and no reference to DirtBag BlockCell (0xE470).
  Map-size limit: `sub eax,4; cmp eax,0x1FC` at RVA 0x7BB67/0x7BB6A and 0x7BB78/0x7BB7B (dimension 4..512 accepted).
- `.wfheigh` IS A CODE PATCHER. Disassembly (scratch `wf1_wfheigh.asm`):
  - Entry points: the template DoMessage `call [GetTickCount64]` at 0x10001D79 (PreCity log branch) is replaced by
    `call 0x1007D000; nop`, and at 0x10001DB0 (PostCity branch) by `call 0x1007D02A; nop` (diff vs Botanical at the same
    RVAs). 0x1007D000 runs the installer 0x1007D9CE then `jmp [GetTickCount64 IAT]`; 0x1007D02A runs the post-city scan
    0x1007D53B.
  - Installer 0x1007D9CE: returns at once if its "installed" slot `[ebx+0x14]` is set. Gets SIMGEOM and SIMRCI by
    `GetModuleHandleA`, checks SIMGEOM 0x38FD54B7/0x36000 and SIMRCI 0x38FD559F/0x60000 (0x1007DA1A-0x1007DA4A). Checks
    original bytes: SIMRCI+0x3D430 = `84 DB 0F 95 C0`, SIMGEOM+0xBE06 and SIMGEOM+0x36C5 = `FF 90 F4 00 00 00`
    (0x1007DA61-0x1007DAC7). Checks vtable slots +0x88/+0xD0/+0xF4 of four SIMGEOM occupant vtables and SIMRCI
    `[rci+0x4DAC4]==rci+0x3D8A8`, `[rci+0x4DA58]==rci+0x3D686`, `[rci+0x4DCAC]`, `[rci+0x4DC40]==rci+0x63EE`
    (0x1007DAC9-0x1007DB82). Then `VirtualProtect(...,PAGE_EXECUTE_READWRITE)` on the three sites (0x1007DB99-0x1007DBEA)
    and writes:

    | module | RVA | stock bytes (verified in `MOD/`) | written | stock function |
    |---|---|---|---|---|
    | SIMGEOM | 0xBE06 (6 bytes) | `call [eax+0xF4]` | `E8 rel32 -> 0x1007D044`, `90` | inside `sc3_geom_load_tile_grid` 0x1000BC49 (save load) |
    | SIMGEOM | 0x36C5 (6 bytes) | `call [eax+0xF4]` | `E8 rel32 -> 0x1007D057`, `90` | inside `sc3_buildinglayer_insert_building` 0x100035FD |
    | SIMRCI | 0x3D430 (5 bytes) | `test bl,bl; setne al` | `E8 rel32 -> 0x1007D068` | inside `FUN_1003D315` (C0) |

    (0x1007DC36-0x1007DC8F), then restores the old protection (0x1007DC95-0x1007DCB5). No code in `.wfheigh` writes the
    original bytes back (grep for 0xBE06/0x36C5/0x3D430 writes in `wf1_wfheigh.asm`: only the three installs).
    Occupant vt+0xF4 is the altitude setter (`hydro_tool.c:354-361,376-377` comment and use).
  - Stub 0x1007D044 / 0x1007D057 call 0x1007D20A, which checks the occupant's vtable against the known SIMRCI / SIMGEOM /
    SIMMISC classes, calls occupant vt+0x88 and continues only when the result minus 0x3804 is <= 1 (agent types 14340
    "Waterfront Promenade" and 14341 "Ivory Pier", `waterfront-menus.json` CitySim rows), then reads the rect via vt+0xD0
    (0x1007D20A-0x1007D310). Stub 0x1007D068 calls 0x1007D481(esi, bl) and then re-executes `test bl,bl; setne al`.
  - Same section's own size gate: `cmp eax,0x1FC` at 0x1007D67C / 0x1007D689 (dims 4..512).
- Every one of the 14 DLLs carries the same installer; the first loaded one installs. A later one finds `E8` at the site,
  fails the stock-byte compare (0x1007DA7E / 0x1007DAB8) and logs instead.

### 1c. SC3KUDamTest (hydro)

Source: `KU/Source/Hydro/hydro_tool.c` + `dam_lifecycle.c` + `probe_entry.S` + `probe.ld`, assembled onto the template
by `KUSRC/Combined/Source/Asset-tools/hydro-xl/build_probe.py` (not shipped in `KU/`). String evidence: `DAM_NATIVE_V0837`,
`DAM_LIFE_V082`, `free_test=1`, `SC3KUDamSite.bmp` in the DLL (file 0x74729-0x75209); `PLACEMENT_CHARGED` (XL-only) absent.

PE layout: `.htool` va 0x7B000 vsz 0x6154 RX (0x60000020), `.hkeys` va 0x82000 vsz 0x158 RW (0xC0000040) holding a
rebuilt import directory that adds USER32 `GetAsyncKeyState`, `SetTimer`, `KillTimer` (pe dump; `build_probe.py:128-153`).
Template splices (verified in the DLL): RVA 0x1613 `6A 00 6A 00 50 FF D6` -> `call 0x1007B000; nop; nop`
(`build_probe.py:99-103`), RVA 0x1CC0 DoMessage head -> `jmp 0x1007B01F` (message_entry, `build_probe.py:106-107`,
`probe_entry.S:28-47`), shutdown pointer replaced at .rdata 0x100522F0 -> 0x1007B049 (`build_probe.py:115-121`).
Constants renamed from the Geothermal adapter: 0x6C7578E1->0x6C757AC1, E3->0x6C7579D3, E4->0x6C7579D4,
E5->0x6C7579D5 (`build_probe.py:80-83`).

No byte patch into any game module. It does replace vtable POINTERS of individual live game objects:

- the native placement tool created by BuildingLayer slot 28 (SIMGEOM+0x7E64, key 0x207EDC0E/0x6C757AC1/3, arg
  0x6856F7): its two vtable pointers are pointed at private copies with destroy/hover/click replaced
  (`hydro_tool.c:586-598`); restored to SIMGEOM+0x29504 / +0x294F0 in `destroy` (:566);
- each new dam occupant during insertion only: vtable pointer swapped to a 74-slot copy whose slot 0xF4/4 forces the
  water-surface altitude, restored right after `layer+0x58` returns (:372-381);
- the city's DirtBag object: vtable pointer replaced by a 94-slot private copy with slot 10 (Save) = `life_save`
  (`dam_lifecycle.c:323-329`), restored in `life_stop` (:517).

Messages (`dam_lifecycle.c:551-558`): menu 0x6C7579D3 sets the "open gate" flag to `dwData1==1` (the two menu rows are
`PMSG,0x6C7579D3,0` "Hydro Dam" and `PMSG,0x6C7579D3,1` "Open Gate", `hydro-menus.json` rows 7-8); a message whose type
equals 0x6C7579D4 clears it (the source compares the cheat id against the message TYPE); PreCity -> `life_stop`;
PostCity -> `life_start`. Cheat: "dam test" id 0x6C7579D4 (template). Framework tick service id 0x6C7579D6
(`dam_lifecycle.c:39`), registered with framework slot 8 (:82). Details in section 4.

### 1d. SC3KUCityExtras, SC3KUCityWalls

- `SC3KUCityExtras.dll` (552,448 bytes, own build, no libunwind exports): source
  `KU/Source/Native/CityExtras/CityExtrasDirector-Mixed-Coast.cpp` + beach tools (log `CITY_EXTRAS_COAST_SHORE_TEST`
  at file 0x6a44a = source :72). Director 0x77584535, cheat "city extras" 0x77584534 (:45, :183), menu messages
  0x77585101 chooser / 0x77585102 garden / 0x77585103 radio (:43), occupant group 0x77584531 (:46), PreCity/PostCity.
  Win32 popup chooser (`AppendMenuA`/`TrackPopupMenu`, :121-141). Beaches: `BeachNativeTool.cpp` "Adapted from ... Dam
  v0.8.40 hydro_tool.c. Private native tool tables ... never writes terrain/water tables" (:1-4); budget withdraw
  slot 5 (:297); map gate 5..512 / 9..512 (`BeachNativeTool.cpp:413`, `CoastBeachNativeTool.cpp:422`, etc.);
  `BeachLifecycle.cpp` registers a surface change receiver like the dam, "No shared table, terrain or save-mask changes"
  (:1-2), gate <=512 (:249). No VirtualProtect call in source.
- `SC3KUCityWalls.dll`: source `KU/Source/Native/CityWalls/CityWallsDirector.cpp` (log `CITY_WALLS_V014`, in DLL).
  Director 0x77514C35, cheat "city walls" 0x77514C34, occupant group 0x77514C31 instances 1..40 (:23-28, :53).
  Subscribes 40 menu messages 0x77515001..0x77515028 and 5 style messages 0x77515101..0x77515105 (:130-131); places
  through BuildingLayer slot 21 like the parks (:60-71).

### 1e. Weather, disasters, apache, terrain (all have source)

| DLL | source (string evidence) | director | cheats (id) | messages | game-module patch |
|---|---|---|---|---|---|
| SC3KUForestFill | `Source/ForestFill/ForestFillDirector.cpp` (`forestfill`, `Trees planted`) | 0x4646494C | forestfill 0xD2C01A76 | cheat only | none. Calls SIMGEOM flora methods after checking vtable == SIMGEOM+0x29ABC, slots 21/26/24 == +0xC37D/+0xC1FF/+0xC181 (:76-81); map <=256 (:63, :144); `MessageBoxA` result |
| SC3KUSummerWeather | `Native/SummerWeather/SummerWeather.cpp` (37/65 literals) | 0x53574D10 (also service id) | "summer weather on" 0x53574D21, "summer weather off" 0x53574D22 (`LargeStormPolicy.h:10-11`) | the two ids as menu messages too, PreCity, PostCity, AddToTick/OnIdle (:101-102) | none |
| SC3KUWeatherMenu | `Native/WeatherMenu/WeatherMenu.cpp` (58/79) | 0x57454110 | none of its own | 0x57450200 (PMSG of the Weather button), PreCity, PostCity; observes 14 cheat ids of the other weather DLLs (:54-62, :290) | none |
| SC3KWinterWeather | `Native/Weather/WeatherDllDirector.cpp` v0.1.23 (86/112) | 0x739A50B1 | snowweather on 0xE20AAB37, snowweather off 0x4A51E8C2, fog on/off/winterstatus/higher/lower/low/medium/high/reset/light/normal 0x739A50C1..CB (:71-80) | PreCity, PostCity (:799-800) | none |
| SC3KSnowOverlay | `Native/GroundSnow/SnowOverlayDllDirector.cpp` (10/23) | 0x739A40B1 | snowoverlay on 0xE20A9B37, off 0x4A51D8C2 (:22, :250-251) | PreCity, PostCity | YES, 3 sites in SIMDIRT, see section 2 |
| SC3KULargeFire | `Native/LargeFire/LargeFire.cpp` (39/66) | 0x4C464431 | none | menu 0x4C46494D, PreCity, PostCity, tick/idle (`FirePolicy.h:5-6`, :158) | YES, 14 sites in SIMSPR + SIMDSTR, see section 2 |
| SC3KUXtremeTornado | `Native/XtremeTornado/XtremeDirector.cpp` (43/81) | 0x58545244 | "xtreme tornado" 0x58545201 (:324-326) | menu 0x5854524D, PreCity, PostCity, 0x42A343A0 (:34-47) | none in code; writes fields of the live native tornado instance (below) |
| SC3KULargeHurricane | `Native/LargeHurricane/LargeHurricaneDirector.cpp` (103/143) | 0x4C485544 | "large hurricane" 0x4C485501, "end large storm" 0x4C485502 (:30, `LargeStormPolicy.h:17`) | menu 0x4C48554D (`HurricaneAdvice.h:7`), PreCity, PostCity | none |
| SC3KUApacheFlyover | `Native/Apache/ApacheDirector.cpp` (37/53; binary is a MinGW GCC 13 build) | 0x739A61A1 | apache on/off/pilot/auto/up/down/left/right/patrol/turn 0x739A61A2..0x739A61AB (:30-34, :528-534) | PreCity, PostCity (:536) | none |

Other ids and resources per DLL:

- SC3KWinterWeather: registers its own DB segment group 0x739A5085 from `Res\Sprites\SC3KU_WinterWeather019.IXF`
  through GZResourceD (`kIndexedDBSegmentCLSID` 0x80C381D7, IID 0xC019963E, :86-87, :267-321), 64 attribute records
  type 0x6300 instances 0xFFF97000+0..63 (:83-89). 50 ms `SetTimer` (:917). Ticker headlines: builds an engine string
  with SC3U functions at 0x406F26 / 0x40204B after checking their bytes (:523-543) and sends cheat "simon says ..." id
  0x03546E10 via `SendCheatNotifications` (:546-551). `AddVectoredExceptionHandler` used to observe faults only
  (:23-37, :811). No save records.
- SC3KUSummerWeather: group 0x53574D52, attributes 0xFFF85000.., images 0xFFF81000.., 108 variants
  (`LargeStormPolicy.h:7-9`) from `Res\Sprites\SC3KU_SummerWeather001.IXF` (`NativeStorm.h:53`). Sounds 504/505
  (weather-audio rows) and stock 170 via BoxX `Event` (:27-30, :81-89).
- SC3KUWeatherMenu: text group 0x57454154 (`WeatherMenuRoutes.h:7`). Rain & Clouds = native
  `cISC3WeatherLayer::SetWeather(2,0)` re-issued up to 18 times by a 750 ms timer (`WeatherMenu.cpp:33-34, 90-137`,
  `NativeRainRetry.h:63`); other entries dispatch the other plugins' cheat phrases with `SendCheatNotifications`
  (:139-153, :167-213). Popup via `CreatePopupMenu`/`TrackPopupMenu` (:236-255).
- SC3KULargeFire: resources 0xFFFE1000.. (80 ids, `FireResourceManifest.h:6-`) checked through the SIMSPR sprite DB at
  SIMSPR+0x72BDC slot 13 (`LargeFire.cpp:89-95`); text group 0x4C464954 (disasters-menus row 2). Ignites through the
  stock fire disaster manager 0x621CDA33 and SIMDSTR+0x5E1D (`LargeFire.cpp:126-131`, `FireLineage.h:108-109`). Pins its
  own DLL (`GetModuleHandleExA ... PIN`, :151).
- SC3KUXtremeTornado: native disaster type 0x02963821 (`NativeLifecycle.h:9`), manual start = SIMDSTR+0x12C14
  (`XtremeDirector.cpp:247`), `NotifyOnChange` callback (:259). In the Init callback it writes six dwords at instance
  +0x18,+0x1C,+0x20,+0x24,+0x28,+0x58 and byte +0x44 = 2 into the live native instance (`NativeLifecycle.h:20-36`,
  `XtremeDirector.cpp:126-127`); debris writes a float at particle+`ParticleRiseOffset` (`XtremeDebris.h:53`).
  `DestroyOccupant(occ,8)` via disaster layer slot 16 (SIMDSTR+0x7AE6, :86, :211). Visual resources 0xFFFE5005..
  (`VisualResourceManifest.h:7-`) in `SC3KU_XtremeTornado.DAT` (220 records, group 0, instance high words 0xFFFD/0xFFFE).
  The plugin never opens that file; the exe enumerates every `Res\Sprites\*.DAT` (`re/analysis/NEW_PIECE.md:19`,
  SC3U 0x0040B761). `StormAudio.h` is present but not included by `XtremeDirector.cpp` (:4-31), and the DLL imports no
  WinMM.
- SC3KULargeHurricane: group 0x4C485552, attributes 0xFFF94000.., images 0xFFF90000.. (`LargeStormPolicy.h:18`) from
  `SC3KU_LargeHurricane001.IXF` (`NativeStorm.h:53`). Damage: `DestroyOccupant(occ,8,cost)` up to 320 hits
  (`LargeHurricaneDirector.cpp:129-150`, `HurricaneImpact.h:5`). Holds one `SimHiddenPause` and `SetDisasterActive`
  (`HurricaneCityMode.h:54-69`). Advisor report 0x133 via SIMADV+0x1DA74 after a byte check (`HurricaneAdvice.h:13-21`).
  Sounds 506..510 (`HurricaneLandSound.h:8,17`) and 511 (`HurricanePresentation.h:12`). Crash recorder: VEH + `CreateFileA`
  append (`HurricaneFault.h:15-30`). The `disasters` component re-points three stock text segments (section 7).
- SC3KUApacheFlyover: group 0x739A61A0, attributes 0xFFFA9000.. (34) (:36, :117), 20 ms `SetTimer` (:609), keys
  `[` `]` and arrows via `GetAsyncKeyState` (:388-394). Binary imports `LoadLibraryA/W`, `GetProcAddress`,
  `AddVectoredExceptionHandler` that the source never calls (MinGW runtime imports; not determinable which call site
  without full disassembly).

Save-game records: no standalone source registers a serializer or a new save record. Persistent state is native
occupants keyed by the Occupant.ini rows; the dam filters its own blocked bits out of the native DirtBag save
(section 4).

---

## 2. Every byte patch into a game module

| DLL | module | site | stock bytes (checked in `MOD/`) | replacement | when | removed |
|---|---|---|---|---|---|---|
| SnowOverlay | SIMDIRT | vtable 0x2098C slot 27 (.rdata 0x2098C+0x6C) | ptr 0x1001309E (FUN_1001309E) | `SnowColor` | cheat "snowoverlay on" | on "off" / shutdown (`SnowOverlayDllDirector.cpp:177-183, 300-301`) |
| SnowOverlay | SIMDIRT | vtable 0x20A7C slot 27 | ptr 0x100144FF (FUN_100144FF) | `ShoreColor` | same | same |
| SnowOverlay | SIMDIRT | 0x1349C (rel32 of `call` at 0x1349B in `sc3_dirt_draw_tile` 0x10013241) | `E8 B6000000` -> 0x10013556 `sc3_dirt_render_gouraudpoly_flat` | rel32 -> `SnowRaster` (pure pass-through, :50-57) | same | same |
| LargeFire | SIMSPR | .rdata 0x65F38 / 0x65F1C / 0x65F44 | ptrs 0x1002E972 / 0x1002EBA8 / 0x1002E871 | Initialize / Poll / Delete | PostAppInit, refused if a city exists (`LargeFire.cpp:69-83`) | never (DLL pinned) |
| LargeFire | SIMSPR | calls at 0x2E4C7 (-> 0x2E7A6), 0x2E66F, 0x2E6D7, 0x2E743, 0x2E785, 0x2E7D0 (-> 0x2E638) | `E8 rel32` | `E8` to own functions (`FireVisualBank.h:107-118`) | same | never |
| LargeFire | SIMDSTR | call 0x68C6 (in `sc3_dstr_fire_instance_tick`) -> 0x6004 | `E8` | Spread (`FireLineage.h:111-112`) | same | never |
| LargeFire | SIMDSTR | .rdata 0x323FC (ptr 0x100054D8), call 0x5EFB (-> 0x65E4), call 0x53D4 (-> 0x671B), `jmp` 0x659A (-> 0x671B) | as listed | ManagerInit / FireInit / FireStop (`FireLifecycle.h:60-65`) | same | never |
| Waterfront1..7 / Pier1..7 | SIMGEOM | 0xBE06, 0x36C5 | `FF 90 F4 00 00 00` | `E8` -> .wfheigh stubs + `90` | first PreCity | never |
| Waterfront1..7 / Pier1..7 | SIMRCI | 0x3D430 | `84 DB 0F 95 C0` | `E8` -> .wfheigh stub | first PreCity | never |

All LargeFire / SnowOverlay sites check the expected bytes first (`NativePatch.h:28-33, 51-55`;
`SnowOverlayDllDirector.cpp:191-210`) and use `VirtualProtect` + copy/CAS + `FlushInstructionCache`
(`NativePatch.h:34-43`, :58-75, :163-176). Expected bytes for all 23 sites match our stock modules (scratch
`verify_sites.py`). No DLL uses `WriteProcessMemory`; `ReadProcessMemory` on the own process is used for guarded reads
(`NativePatch.h:31`, `XtremeCompositeLease.h:17-21`, `HurricaneAdvice.h:18`).

Files patched by the installer (not at runtime): `SC3U.exe` (section 6), `SIMADV.DLL` (section 5),
`52DB60A0_Advisors.ixf` (section 5).

---

## 3. Weather / fog / snow / rain drawing, and big maps

- Fog and falling snow (SC3KWinterWeather): sprite actors, not a renderer hook. Sprites are created from the private
  attribute records (attr slot 31) and inserted into the city sprite cell map with map slot 64
  (SIMSPR+0xE52A `sc3_spritecellmap_insert_dynamic_sprite`), moved with slot 67 (+0xE83D), removed with slot 65
  (+0xE6D5) (`WeatherDllDirector.cpp:613-618, 693-750`). Translucency: per-sprite flag 0x10000|alpha via sprite slot 10
  (SIMSPR+0x5ADF5, bytes compared first) (:577-598) and one +1 on the map's alpha-blend counter (+0x324) through map
  slot 84 (SIMSPR+0xB4A2 `sc3_spritecellmap_increment_alpha_blend_count`), -1 on stop (:336-365). Ground height read from
  the sprite map rows (:419-432). Water cells skip snow (:679-680). 6 alpha bands {8,22,54,100,143,190} (:90).
- Thunder Storm (SummerWeather) and Hurricane: same sprite-actor method through `large_native::Operations`
  (`NativeStorm.h:132-164`, same slot 64/65/67/94 and slot 10 checks), plus the composite lease (map slot 84,
  `XtremeCompositeLease.h:11-40`).
- Ground snow (SC3KSnowOverlay): recolours terrain by hooking SIMDIRT's land and shore corner-colour functions
  (section 2) and blending RGB (`SnowOverlayDllDirector.cpp:104-148`). Only output RGB is changed; heights and the native
  colour cache are not written (:121-122).
- Rain & Clouds: the stock weather layer (`SetWeather(2,0)`), WeatherMenu only re-requests it (section 1e).
- No palette swap code exists in any weather source (the four Terrain palette files are plain data replacements).

Map-size code in the STANDALONE builds (all refuse, none thins out):

| feature | limit | where |
|---|---|---|
| fog / falling snow | 16..256 | `Weather/WeatherDllDirector.cpp:615` ("Map size outside supported 16-256 range.", string in DLL at 0x2fafe) |
| Thunder Storm, Hurricane | 32..256 | `SummerWeather/NativeStorm.h:137`, `LargeHurricane/NativeStorm.h:137`, `LargeHurricane/LargeStormPolicy.h:55` |
| Xtreme Tornado | 8..256 | `XtremeDirector.cpp:226`, `NativeLifecycle.h:26`, `XtremePolicy.h:39` |
| Large Fire | <=256 | `LargeFire.cpp:108` |
| Apache | 16..256 | `ApacheDirector.cpp:335` |
| Forest Fill | <=256 | `ForestFillDirector.cpp:63, 144` |
| Hydro dam | 12..512 | `hydro_tool.c:583`, `dam_lifecycle.c:535` |
| beaches | <=512 | `BeachNativeTool.cpp:413` and siblings, `BeachLifecycle.cpp:249` |
| waterfront/pier | 4..512 | `.wftool` 0x1007BB6A/7B, `.wfheigh` 0x1007D67C/89 |
| ground snow, native rain | no size check | `SnowOverlayDllDirector.cpp:273-274`, `WeatherMenu.cpp:113-137` |

Where "sparse on 512+" comes from: the Combined XL sources raise the limits (fog 1024:
`KUSRC/Combined/Source/work/sc3-xl-native/WinterWeather/WeatherDllDirector.cpp:615-623`; storm 1024:
`.../ThunderStorm/NativeStorm.h:137`; hydro 1024: `work/hydro-xl/hydro_tool.c` diff) but keep fixed sprite counts.
Fog: 9 banks max, `count=(sizeClass+1)*(light?2:3)` with `sizeClass=2` for every side >160 (`FogLayout.h:71-74`, same
file in XL); falling snow 4 emitters per bank, max 36 (`FogLayout.h:7-8`). Thunder Storm: `BankCount` = 20 for every
side >=192 (`LargeStormPolicy.h:8, 34`, same in XL). So a 512 map gets the same sprite count as a 192..256 map over 4x
to 7x the area.

---

## 4. Hydro dam

- Power: `SC3PowerLayer.ini [PowerPlantCapacities]` 12122=5000, 12123=0 (`hydro-menus.json` rows 251-252). Agent types
  12122 HydroDamSpan and 12123 RiverDamSupport, both children of 12101 (rows 0-3). Placement cost rows 12122=15000,
  12123=0 (rows 243-244); the standalone `hydro_tool.c` contains no budget call (the XL file adds `Withdraw`, diff in
  `work/hydro-xl/hydro_tool.c`).
- The 226 occupant keys (`hydro-menus.json` Occupant.ini rows; payload `Res\Occupant\SC3KU_DamSpan__.IXF`, 226 records):
  group 0x6C757AC1 instances 1..114 (1 "River Dam Span Placement Test", 2 "... North-South Placement Test",
  3..10 "River Dam Native Section N", 11..114 "River Dam Terrain Section N") and group 0x6C757BD1 instances 3..114
  ("Hydro Dam Open Gate Section N"). Instance used at placement = `19 + profile*16 + axis*4 + part + reverse*8`
  (`hydro_tool.c:437`): 6 water profiles x 2 axes x 2 outlet directions x 4 parts = 96 keys, 19..114. In the occupant
  IXF the u32 12122 follows tag bytes `03 00 01 00` in instances 1,2,3,7,11,15,...,111 of 0x6C757AC1 and 3,7,...,111 of
  0x6C757BD1 (scratch scan); all others carry 12123. So part 0 of every span carries the 5000 capacity.
- Cache: Default.ini `[OccAttribCache]` gets an entry for 0x6C757AC1 only (`hydro-menus.json` cacheGroups); 0x6C757BD1
  has no cache entry.
- Placement across water (`hydro_tool.c`): tool from BuildingLayer slot 28 (SIMGEOM+0x7E64) with key
  0x207EDC0E/0x6C757AC1/3 (:586-587), vtable redirected to private hover/click (:591-598). Site test reads ground and
  water altitude per vertex with DirtBag slots 19/20 (SIMDIRT+0x5AB0/+0x5AD0) over a 9x3 vertex strip (:184-221); shape
  rule 1..3 dry tiles each end, >=2 wet tiles, banks 1..2 units above water (:25-39, :57-65); flow test needs wet
  same-level cells on both sides (:212-217); surface bounds/occupied via surface slots 0x6C/4 and 0x7C/4 (:218-219).
  Shift cycles four outlet directions (`GetAsyncKeyState(0x10)`, :266-270). Click: 4 x 2x2 objects created by layer +0x20
  (SIMGEOM+0x3731, IID 0xE0FAADC7), QI 0xC14F8955 to the occupant, extent must be 2, `SetCells` +0xF0, angles +0x108,
  rect check +0xD0, building flag +0x50 (:435-449), re-evaluate, then insert each with layer +0x58 (SIMGEOM+0x35FD) at a
  forced common water-plane altitude (:363-382, :456-470); rollback via layer +0x5C (+0x414F) (:491-498). One placement
  per tool open (:506). Open Gate: only profiles 1/2, one 2x2 section skipped (:422-436). Map 12..512 (:583).
- Ships: after a verified insert, every footprint cell not already blocked is set with DirtBag slot 87
  (SIMDIRT+0xE470 `sc3_dirtbag_block_cell`), read back with slot 88 (+0xE4C0 `sc3_dirtbag_is_cell_blocked`), then the
  water graph is rebuilt with slot 83 (+0xE010 `sc3_dirtbag_recompute_seaport_map`) (:326-353). Open Gate leaves the
  gate cells unblocked (:334, `dam_lifecycle.c:353-363`). Pre-existing blocks are never cleared (:335-336).
- Persistence (`dam_lifecycle.c`): a receiver registered on the surface manager (slot 10 SIMGEOM+0xDCD0, :546) creates a
  lease per dam occupant (insert/remove/move callbacks :458-496) and blocks its cells; `life_owns` = key group
  0x6C757AC1 or 0x6C757BD1 and instance 3..114 (:348-351). The DirtBag save is wrapped: during Save the blocked-bit
  buffer at DirtBag+0x5C is swapped for a copy with the dam-owned bits cleared (:301-322), so saves do not store them;
  after load the post-init replay re-blocks them (:546-549, audit :430-457). Long life: occupant interface 0x43680CA9,
  SIMUTIL setters, 12000 / 9600 months (:368-385). Animation driven from a framework tick service, writing the sprite
  program counter in SIMSPR sprite state (:100-154, :241-299).

---

## 5. Plymouth Arcology: SIMADV.DLL and Advisors.ixf

`MOD/SIMADV.DLL` sha256 = c1183ae8e9a0...3004 = `baseSha256` of `KU/Patches/plymouth-advisor.json`; applying the three
ranges gives e92e8596...6a3a = `outputSha256` (scratch `simadv.py`). Image base 0x10000000, e_lfanew 0xF8, `.text`
va 0x1000 vsz 0x2E946 raw 0x1000 rawsize 0x2F000 (raw offset == RVA in this file).

| file offset | old | new | VA | meaning |
|---|---|---|---|---|
| 504 (0x1F8) | `46` | `5D` | header | first section header (+0x1F0) + 8 = `.text` VirtualSize: 0x0002E946 -> 0x0002E95D (+0x17 = 23 bytes, the cave below) |
| 43024 (0xA810) | `83 E9 0A 74 1D` (`sub ecx,0xA; je 0x1000A832`) | `E9 31 51 02 00` (`jmp 0x1002F946`) | 0x1000A810 | detour in the id chain of `FUN_1000A324` |
| 194886 (0x2F946) | 23 x `00` | `cmp ecx,6; je 0x1000A832; sub ecx,0xA; je 0x1000A832; jmp 0x1000A815` | 0x1002F946 | cave in `.text` raw padding |

The chain at 0x1000A800 tests the building type (ecx = id) with successive `sub`: 1002, 10110, 10120, 13005, 13871,
14150, 14170 (decompile `re/ghidra_export_simadv/functions/1000a324_FUN_1000a324.c:182-188`). Matches go to 0x1000A832
(`call [vt+0x40]; mov byte [eax],1`). Our analysis names this the City Planner reward unlock
(`re/analysis/CIVIC_REWARD.md:161, 188, 200`). At 0x1000A810 ecx = id-10110; the cave adds `ecx==6`, i.e. id 10116,
before re-doing the original `sub 0xA` test, so type 10116 (Plymouth Arcology, `arcology-menus.json` rows 0-2:
Advisor-CityPlanner `[reward_buildings]` 10116 and CitySim agent 10116) is unlocked like the seven stock ids.
Relative jumps only, no relocation entries needed.

`plymouth-portrait.json` (base 29330d9a.. = `STOCK/Res/UI/Shared/52DB60A0_Advisors.ixf`, output 3ff5bae4.., length
2,777,713): range 1 rewrites 2,920 bytes of the index at offset 1124 (slots 56..202), range 2 appends 21,379 bytes at
the old EOF 2,756,334. Result parsed with `re/tools/ixf_parse.py`: 201 -> 202 records, one added
(type 0x62B9DA24, group 0x52DB60A0, instance 0xFF16 at 2,756,334 size 21,379), no existing record moved or resized.
0xFF16 = 65302, the value of the new `PetitionerExtraInfo.ini` row `0x000000FB=65302,3` (`arcology-menus.json` row 7).

Petitioner text: the arcology component replaces `Res/Text/ENGLISH/Sc3StringsPetitioner{Name,Heading,Message,Ticker}.IXF`
whole. Versus `STOCK/Res/Text/ENGLISH`: 0 changed, added 2 / 4 / 2 / 2 records (0xC6 and 0xFB; Heading also 0xD9, 0xDA).

---

## 6. `large-address-space.json` (SC3U.exe)

GOG exe (`STOCK/SC3U.exe`, 42e30ce0.., also `gameHashes[0]`): e_lfanew 0x108, so FileHeader.Characteristics is at
0x108+4+0x12 = 0x11E = 286. Value 0x010E (EXECUTABLE_IMAGE | LINE_NUMS_STRIPPED | LOCAL_SYMS_STRIPPED | 32BIT_MACHINE)
-> byte 0x0E->0x2E = 0x012E, adding IMAGE_FILE_LARGE_ADDRESS_AWARE (0x0020): the process may use user addresses above
2 GB (up to 4 GB on 64-bit Windows). The result hashes to d4a35363.. = `outputSha256` (recomputed). PE checksum field is 0
(offset e_lfanew+0x58), so nothing else changes. `preserveSha256` 38781bc3.. is the signed Steam exe
(`verify/steamsig/RESULTS.md:4`): the installer returns it unchanged (`Installer.ps1:180`). Our anchor 49DD55E1 has
the same header layout and value 0x010E but is not accepted (section 7).

---

## 7. Installer (`KU/Installer.ps1`, `KU/ResourcePatches.cs`, `KU/manifest.json`)

Decision rules:

1. Game folder from `-GamePath` or `Read-Host`; if it contains SC3U.exe the parent is used; `Apps/SC3U.exe` must exist
   (:212-218). State dir `<game>\EnhancementCollection-Install` (:219-220).
2. Exe gate for any install: SHA-256 of `Apps/SC3U.exe` must be in `gameHashes` = 42e30ce0 (GOG), d4a35363 (GOG + LAA),
   38781bc3 (Steam signed), else throw (:224-227). Our 2.0.0.3 anchor 49DD55E1 is refused here.
3. Components chosen by Y/N prompt or `-Components`; `requires` closure (all empty) (:228-276). All targets must be
   under `<game>\Apps` (:281).
4. Per target, all entries from all selected components are grouped; mixed kinds throw (:286-291).
   - `copy`: package file hash must equal the manifest sha256 (:295-299). THE EXISTING TARGET IS NOT CHECKED: whatever
     is there (stock, modded, missing) is backed up if present and overwritten (:359-374). This applies to EffectSprites
     .dat/.sii, the four terrain palette files, the four ENGLISH petitioner IXFs, `00000005_Roads.DAT`, and also
     CSATTRIB.IXF and the six TilingRules files (stock copies, section 8): a modded copy of any of these is reset.
   - `binary` (SC3U.exe, SIMADV.DLL, Advisors.ixf): target must exist (:303); hash in `preserveSha256` or equal to
     `outputSha256` -> unchanged and skipped from the plan (:180-181, :318); hash != `baseSha256` -> throw "Unsupported
     game file" (:182); else apply ranges, extend to `outputLength`, verify output hash (:183-196). Two components naming
     the same binary must reference the same patch file hash (:310).
   - `pak` (SYS.PAK): each patch passes if the current SYS.PAK hash equals its `baseSha256` (e23d408d.. in all five
     menu patches) or is in `supportedPakHashes` (172c02d9.. = GOG stock); else throw (:120-124). Rows: `"old": null`
     adds the row and fails if the key already exists in that section or the section is missing; `"old"` set must match
     the existing row byte-for-byte (one occurrence) and is replaced, or deleted when `"new"` is null
     (`ResourcePatches.cs:71-97`). Keys match case-insensitively, row text exactly.
   - `menus`: per menu key, every component must give the same `old` row and the same `order`, else "Menu instructions
     conflict"; additions are pooled; `ExtendMenu` checks the stock row format (field 4 = count, ends in END), refuses
     duplicates, keeps only `order` entries that are present, requires the order to cover all of them, rewrites the
     count, and writes through the same exact-match Edit (`Installer.ps1:137-152`, `ResourcePatches.cs:100-114`).
     Weather and disasters share 0xD100A100; parks and waterfront share 0xD1006600, with identical `order` lists.
   - `cacheGroups`/`cacheStart`: all patches must agree on `cacheStart` (7 in every patch); unique groups are added as
     `Default.ini [OccAttribCache] Entry7=..., Entry8=...` in component order (`Installer.ps1:131-136, 153-157`).
   - `audio` (AUDIO.INI): no file hash gate; Latin-1 text split into lines, same row rules as SYS.PAK, newline style kept
     (:161-174).
5. Atomic write: temp file in the target folder, hash verified, `File.Replace`/`Move` (:58-70). Before any write, every
   original is copied to `Backups/<guid>/<target>` with hash verification and a receipt is saved with status
   `prepared` (:357-367). Any failure during install restores from the receipt and marks `rolled-back` (:377-383).
   A second install while a receipt is `installed`/`prepared`/`removing` is refused (:354-356). Game must be closed
   (`Get-Process SC3U`, :77-79, checked before each file).
6. Remove (`-Uninstall`): every target's current hash must equal its recorded original or installed hash and every backup
   must verify, before anything is touched (:84-94); then each file is restored from backup, or deleted if it did not
   exist before (:95-104). Any file changed after install blocks removal ("File changed outside the installer").
7. `-PrepareManual <dir>` writes the computed files to a new folder outside the game (:324-335); `-VerifyOnly` stops
   after checks (:323).

Security review: no network access, no `Invoke-Expression`, no registry access, no process start, no `Invoke-WebRequest`
or WebClient (grep of `Installer.ps1`, `ResourcePatches.cs`, `Install.cmd`, `Remove.cmd`). `Install.cmd`/`Remove.cmd`
run `powershell -ExecutionPolicy Bypass -File Installer.ps1` (Install.cmd:3). `ResourcePatches.cs` is compiled in
process with `Add-Type` (:305); its content only parses/edits byte lists (`using System, IO, Linq, Text`, no I/O beyond
MemoryStream). The installer does not verify the hash of `ResourcePatches.cs` or `manifest.json` itself
(`SHA256SUMS.txt` lists them, lines 6, 9, 163, but the script never reads that file). Path handling refuses rooted
paths, `..` escapes and reparse points (:17-35).

Effect on our trees: `stage/release/Apps/Sys/SYS.PAK` hashes bb4e3126.., neither e23d408d nor 172c02d9, so every
component with a `pak` entry (weather, disasters, parks, arcology, waterfront, hydro) throws there. The disasters stock
DB segment rows replaced (`disasters-menus.json` rows 3-5): 0x825ADC5A / 0x225ADC6B / 0xC25B11C3 from
`Res\Text\%Language%\Sc3StringsAdvisor{Heading,Message,Ticker}.IXF` to language-less
`Res\Text\SC3KU_Hurricane_*.IXF`. Those three files = `STOCK/Res/Text/ENGLISH` versions with 0 changed records plus
3 / 1 / 1 added (0x133, 0x13B, 0x13C; 0x133; 0x133) (scratch `ixfcmp.py`), so every language shows the ENGLISH text
for those three segments.

---

## 8. Roads component vs stock

Stock = `STOCK/` (identical hashes in `stage/release/Apps` for all eight files):

| file | payload sha256 | stock sha256 | result |
|---|---|---|---|
| `Res/Sprites/00000005_Roads.DAT` | 3ae7ef53.. 23,961,131 B | 29b2d4dd.. 15,172,185 B | DIFFERENT |
| `Res/Sprites/5544F8BD_Roads_2.DAT` | 69c252e4.. | 69c252e4.. | identical |
| `Res/Sprites/5544F8BD_Roads_2.SII` | c8de2b6f.. | c8de2b6f.. | identical |
| `Res/Sprites/CSATTRIB.IXF` | ad78cf0f.. | ad78cf0f.. | identical |
| `Res/TilingRules/ROAD_GRND_Set.txt` | 9926948a.. | 9926948a.. | identical |
| `Res/TilingRules/ROAD_GRND_Bridges.txt` | d0886ecb.. | d0886ecb.. | identical |
| `Res/TilingRules/RAIL_GRND_Set.txt` | 93945b85.. | 93945b85.. | identical |
| `Res/TilingRules/RAIL_GRND_Bridges.txt` | 4580ec9a.. | 4580ec9a.. | identical |
| `Res/TilingRules/HWAY_GRND_Set.txt` | 6190e3c5.. | 6190e3c5.. | identical |
| `Res/TilingRules/HWAY_GRND_Bridges.txt` | b67a058b.. | b67a058b.. | identical |

So no tiling rule and no CSATTRIB record is added or changed: these seven files are the GOG stock copies (their only
effect is the overwrite rule in section 7).

`00000005_Roads.DAT` (parsed with `re/tools/ixf_parse.py`, all records group 5): 13,352 records in both, none added or
removed, 5,926 changed by content hash: 5,520 type-0 (image) and 406 type-1 (anchor / bounds) records, across 243 object
ids (instance >> 16): 29..91 (31 ids), 11201..11304 (34 ids), 14000..14999 (19 ids), 15001..15149 (138 ids) and
16002..16055 (35 ids); full list in scratch `datdiff.py` output. Changed anchors mean those frames changed size or
registration. The shipped tool `KU/Source/Tools/fix_road_corners.py` names families 11207..11210 ("Trim excess paving on
the diagonal junction families", :1, :8).

Related, disasters component: `EffectSprites.dat` 1,074 -> 1,154 records: 80 changed (instances 0xFFFD1000..0xFFFD1213)
and 80 added (0xFFFE1100..0xFFFE1133), none removed.

---

## 9. Licences and notices

| file group | terms found | where |
|---|---|---|
| installer / integration code, docs | "project MIT terms", anonymous copyright labels | `KU/LICENSES AND SOURCE.txt:3-5` (no MIT text file at package root) |
| Hydro plugin source | MIT text, plus "vendored SDK has its own LGPL"; "does not relicense third-party game material" | `KU/Source/Hydro/LICENSE-plugin.txt`, headers `hydro_tool.c:1`, `dam_lifecycle.c:1` |
| plugin sources with an MIT header | Apache, CityExtras director + BeachLifecycle, CityWalls, GroundSnow, LuxuryPark, Weather (WinterWeather) | first lines of each file (`grep '\bMIT\b'`) |
| plugin sources with no licence line | LargeFire, LargeHurricane, SummerWeather, WeatherMenu, XtremeTornado, ForestFill, the six beach NativeTool files, all `Source/Tools/*.py`, `Updates/Building-Options` | `grep -L '\bMIT\b'` |
| SDK (`Source/SDK`) | GNU LGPL 2.1 or later; Copyright 2016-2017 Nelson Gomez, 2023-2024 Nicholas Hayes (sc3k-gzcom-dll) | `Source/SDK/LICENSE.txt`, `Source/SDK/Third Party Notices.txt:6-10`, `Source/SDK/src/cRZBaseString.cpp:5-12` |
| Terrain (Classic Natural World palettes) | legal notice only, no licence grant; not affiliated with EA/Maxis | `Source/Terrain/LEGAL-NOTICE.txt` |
| game-derived art and data (Payload sprites, IXF, palettes, patched game files) | no rights granted in EA/Maxis or game-derived assets; "not an unrestricted license to every bundled asset" | `KU/LICENSES AND SOURCE.txt:9-11` |
| NanoFives MIT, DDrawCompat | named as kept (:6-7) but not shipped in the standalone; texts are in `KUSRC/Combined/Source/Notices/NanoFives-MIT.txt` (Copyright 2026 nanofives) and `DDrawCompat.txt` | standalone does not install NanoFives code (`KU/README.txt:32`) |
| compiler runtimes inside the DLLs | libunwind (exported `_Unwind_*`/`unw_*`), mingw-w64 / winpthreads (Apache), clang 18.1.6: no notice file for these in `KU/` | grep for llvm / libunwind / mingw / Apache License in `KU/*.txt|*.json`: none |

---

## Scratch scripts (not in the repo)

`<scratchpad>\ku\`:
`pe_info.py` (hash, sections, imports, exports, strings per DLL into `out\`), `bindiff.py`, `dis.py`, `xref.py`,
`tmplconst.py`, `simadv.py`, `portrait.py`, `datdiff.py`, `ixfcmp.py`, `verify_sites.py`, `fnlookup.py`, `srcmap.py`,
`manifest.py`, `patches.py`, `rows.py`, `vsgog.py`; disassembly listings `out\wf1_wftool.asm`, `out\wf1_wfheigh.asm`.
