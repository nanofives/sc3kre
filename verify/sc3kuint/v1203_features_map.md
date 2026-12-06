# SC3KU Enhancement Collection v2026.12.03: feature map (static, read-only)

Source: `stage/sc3ku_dl/v2026.12.03/x` (untrusted, never executed). Paths below are relative to that `x` folder
unless prefixed. "11-09" = `dev/_ext_sc3ku_1109` (`x_standalone/manifest.json` components + `Patches/*.json`,
`x_source/Combined/Source/Legacy-RC7`). Method:

- Manifests read with Python (`Regular/Manifest.json`, `Nano/Manifest.json`): 477 / 488 `Files[]` entries, each
  `Path` -> `SharedPayload/<Sha256>`.
- SYS.PAK files extracted with our `re/tools/syspak_parse.py` (read-only parse) and diffed per member against the stock
  `Apps/Sys/SYS.PAK` (sha `172C02D9...`, equal to the manifest's `FreshBefore` / `VerifiedRetailerOriginals`).
  Extracted: Regular `315A49D6`, Regular NoMonorail variant `C428A988`, Nano `AEDD3D83`, netmod overlay `FD6A6E52`,
  overlay NoMonorail variant `CBD0B51B`, `SYS.PAK.agrizone_backup` `7121B07A`.
- DLLs compared byte-wise (game DLLs) or by size / PE timestamp / string set (their DLLs). No disassembler run.
- 11-09 rows: every `new` row of the 11-09 `Patches/*-menus.json` checked for presence in the 12-03 SYS.PAK.

Our id ranges (from the brief) checked for collisions: network 20400..30403 and 36100..36121, landmark agent
types 18111..18195, petitions 0xD9/0xDA/0xDB and 0x4C4D5000..05.

---

## 1. Monorail ("Moonrail")

**Verdict: variants of the stock RAIL network, not a new network type.** Ids 60000..60045 are rail piece variants
registered through our sc3netmod netpack table format, plus a native DLL that swaps train art and intercepts the Rail
menu.

Build:
- DLL `Apps/MoonRailNative.dll` -> `08156FA8D16E...` (Regular and Nano, feature `monorail`). Source
  `Source/Moonrail/MoonrailNative.c` + `MoonrailStation.cpp`. Not a GZCOM director: `DllMain` starts a thread only when
  `sc3mods.dll!sc3mods_loading()` returns true (`MoonrailNative.c:883-893`). Loaded by name from the module list
  compiled into their `sc3mods.dll` (`695C6701...` at file offset 0x61847: `...sc3terrainguard.dll;MoonRailNative.dll`).
- Variant table `mods/netmod/tables/moonrail_prototype.txt` (`414AF9D8...`, header "read by sc3netmod.dll"): 46 rows
  `<variant> <base>`: 60000..60045 on bases 44,46,47,50,51,54,58,59,60,90,91,11651,11652,16036,16038,16040,16041,
  18003,18005,18006,69,71,16006..16009,18000,18002,16002,16003; 60028..60031 -> 44, 60034/60035 -> 58,
  60036/60037 -> 46/47, 60038/60039 -> 16008/16009, 60040..60045 -> 69. Same list in `MoonrailNative.c:30,44`.
  Base 44 = 0x2c, the stock default rail piece (our `re/analysis/NETWORK_TYPES.md:167`).
- Ranges in code: `ismoon` 60000..60045, avenue crossings 60040..60045, mixed rail 60034/60035, terminals
  60013/60014 vs stock 18000/18002 (`MoonrailNative.c:39-44`); slope forward/reverse pairs (`:45-52`).
- TilingRules (overlay, `mods/netmod/overlay/Apps/Res/TilingRules/`): `RAIL_GRND_Set.txt` lists all 46 ids,
  `RAIL_GRND_Protected.txt` 16, `ROAD_GRND_Set/Protected.txt` 7 (60022, 60040..60045), `HWAY_GRND_Set/Protected.txt`
  60024/60025, `POWR_GRND_Set/Protected.txt` 60023, `DIAG_Set.txt` 60003/60004.
- Sprites (overlay `Apps/Res/Sprites/`): `4D520002_monorail.DAT`, `4D520003_moonstation.DAT`,
  `4D520008_moonrail_endcars.DAT`, `4D520009_moonrail_avenue.DAT` (plus netpack DATs 4D520001..07).
- Menu (overlay SYS.PAK `MenuItem.INI`, absent from the main SYS.PAK): `0x10004103=...,0x4D520041,...,COMM,0x42B5DE98`
  "Lay Moonrail" (stock Lay Rail command), `0x10004104=...,0x4D520042,...,COMM,0x22ff058f` "Moonrail Station" (stock Train
  Station command), btn defs `0x00004103/04`, Rail submenu `0xD1004100` grows from 2 to 4 entries. Text ids
  0x4D520041/42 in group 0x225872FE (overlay `SC3StringsMenu.IXF`). Overlay `Default.ini` adds
  `0xa1096a4f` / `0x029541f4` DBSegments for `SC3StringsNetpack*.IXF`.
- Hooks (all guarded by prologue / pointer checks, installed only before a city exists, `:844-845`):
  - SIMUI+0x14d35 Rail menu dispatcher detour: message 0x025f0a91, command 0x10004101 / 0x10004103 sets the
    `enabled` flag, 0x10004104 calls `moonrail_station_place` (`:724-743`, `:861-872`).
  - SIMNTWRK+0x8919 put-piece detour (rewrites a rail id to its 600xx variant) (`:867`), SIMNTWRK+0x14a23 build entry
    (`:869`), SIMNTWRK+0x1c102 tunnel builder (returns "no tunnel", `:866`), SIMNTWRK+0x1547b retile entry + call at
    +0x15bfe (chains sc3netmod's hook when present, `:777-812`), SIMNTWRK call sites +0x13264/+0x13338/+0x1340b
    around load-record 0xd6b3 (slope-direction migration on load, chains sc3netmod, `:820-834`).
  - STRTSIM vtable +0x2bb10 slots 3..6, 15, 16 (train draw) replaced: the car sprite/anim at +0xe0/+0xe4 is swapped to
    art key {0xc25c2bf7, 0x025c2c45, 60089} (cars) or 60088 (end/pavilion cars) while the car is on a 600xx tile
    (`:255-305`, `:874-875`).
  - SIMSPR+0xc6f0 sort-draw-records detour: raises monorail car records to layer 3 (`:306-330`, `:770-776`).
  - AUDIO+0x8d77 detour: build sound 51 -> 53 (subway) while laying monorail; event 0xca on the station plays sound 50
    (`:744-757`, `:813-819`).
  - SIMUI+0x6338f query handler chained only if owned by `sc3nativequery.dll`: adds a "Platform track:" row for
    buildings of agent type 12230 (`:218-253`).
- How trains run: the pieces are rail-network ids (rail Set membership above), so the stock rail traffic uses them; the
  DLL changes only the drawing of cars (above). No separate vehicle or trip code found in the source.
- Station: occupant key {0x207edc0e, 0x57e, 60090} placed through the BuildingLayer PlaceByKey slot 21 (SIMGEOM
  +0x7d5b guard) (`MoonrailStation.cpp:22-45`, key at `:39`). Query/audio code identifies it by agent type 12230
  (`MoonrailNative.c:224,750`).
- Save data: the 600xx piece ids sit in the network layer (load-record wrappers above rewrite slope ids on load).
- Runtime files written: `Apps/MoonRail-native-status.json`, `MoonRail-native-error.log`, `.draw.txt` (`:839,760`).
- NoMonorail variant: `Regular/Variants/NoMonorail/` holds `Apps/sc3mods.dll` (`DF276DCA`: one 19-byte run at 0x61996,
  `;MoonRailNative.dll` zeroed), `Apps/Sys/SYS.PAK` (`C428A988`: differs from `315A49D6` only by comment whitespace on
  `0xD1004100`), overlay `SYS.PAK` (`CBD0B51B`: the 4 Moonrail menu rows removed, Rail submenu back to 2). Used when
  `monorail` is unselected and `Apps/MoonRailNative.dll` is absent (`Source/Setup.ps1:124-127`).
- Manifest `RoadPolicy.PrivateMoonrailVariants: 46` (Regular) matches the 46 table rows. The installer never reads
  `RoadPolicy` (no match in `Source/Setup.ps1` or `Tools/*.ps1`).

Since 11-09: entirely new (no Moonrail file in the 11-09 manifest or sources).

Collision check: 60000..60045, 60088..60090 do not overlap our ranges.

## 2. Brick ("Estate") roads and farm roads

**Verdict: per-road style variants with new piece ids, chosen by a popup when the Roads tool is picked; not a city
style and not a reskin of stock ids.**

Regular:
- DLL `Apps/SC3KUEstateRoads.dll` (`ACDD416C`, feature `roads`); source `Source/RegularRoads/EstateRoads.cpp`,
  `RoadStyle.h`, `EstateMap.h`, `FarmMap.h`; built as `SC3KUEstateRoads-Regular.dll` (`Source/Build.ps1:15`).
  `cRZMessageCOMDirector`, director id `Base+12` = 0x6E45500C (`EstateRoads.cpp:20,143`).
- Ids: Estate 45000..45039 and Farm 46000..46039, 37 pairs each over stock bases 29,31,32,35,39,43,67,69,11201..11203,
  11207..11214,11225,14000..14003,14010..14017,14030..14032,11204,18004 (`EstateMap.h`, `FarmMap.h`; tables
  `mods/netmod/tables/estate_roads.txt` `9B997724`, `farm_roads.txt` `CF099D2B`). Manifest
  `RoadPolicy.NativeRoadStyleVariantsPerStyle: 37`.
- Choice: SYS.PAK `0x10004001` Roads becomes `PMSG,0x6E455005` (was `COMM,0xC2B5DE77`); new `0x10004013` keeps the stock
  road command; `0x10004011/12` (PMSG 0x6E455003/04, "Estate road style"). The director listens to Chooser
  0x6E455005, SelectEstate 0x6E455003, SelectStandard 0x6E455004, 0x025F0A91, 0x311FDAE5 (`EstateRoads.cpp:146`);
  `Choose()` shows a Win32 popup Standard / Estate / Farm (`:114`); `Select()` sends 0x025F0A91 with 0x10004013 (`:113`).
- Mechanism: subclasses the game window; on left button down it snapshots the network grid, after the drag it
  rewrites changed cells to the variant through SIMNTWRK+0x8919 (`:37-92`, `:115-135`). `StyleOf` / `DesiredVariant`
  keep an existing cell's style on edits (`RoadStyle.h:15-33`). On `WM_APP+0x5D1` ("Nano posts this pass after
  restoring the saved variant section", `EstateRoads.cpp:116-124`) it re-applies styles after load. No code patch.
- Files: `Res/Occupant|Text|Sprites/SC3KU_EstateRoads.IXF`, `SC3KU_FarmRoads.IXF`, `Res/Sprites/6E455006_EstateRoads.DAT`,
  `6E465006_FarmRoads.DAT`, DBSegments 0x6E455000..02, 0x6E455006, 0x6E465000..02, 0x6E465006, Occupant entries
  `Entry25=0x6E455001`, `Entry26=0x6E465001` (SYS.PAK `Default.ini`). TilingRules: `ROAD_GRND_Set.txt` contains 74 ids
  in 45000..46999 (= 2 x 37), `ROAD_GRND_Protected.txt` 4, `RAIL_*` 2, `POWR_*` 2, `DIAG_Set.txt` 8. No CSATTRIB or
  TrBlkAtt specific to these ids was identified (the overlay ships full `TrBlkAtt.IXF` / `VPATHATT.IXF` per language;
  not parsed).
- Edition guard: Regular refuses any other `mods/netmod/tables/*.txt` ("Nano road table", `Setup.ps1:152-159`).

Nano:
- `Apps/SC3KUEstateRoads.dll` `8C2B6E3B`, source `Source/Moonrail/Roads/` (same `RoadStyle.h`, larger maps). 1005 pairs
  per style: Estate variants 45000..53103 (blocks 45xxx 145, 47xxx 503, 49xxx 337, 53xxx 20), Farm 46000..54103,
  no overlap between the two. 965 of the bases are in our range 20400..30403 (first 20500, last 30403): Estate/Farm
  copies of our netpack pieces. Manifest `ExpandedRoadStyleVariantsPerStyle: 1005`, `NanoRoadTablesRetained: 23`,
  `Selector: "Nano original; separate demand-only adapter"`. Nano ships our 23 netpack tables plus the 1005-line
  `estate_roads.txt` / `farm_roads.txt`.

Since 11-09: new. 11-09 `roads` shipped loose `TilingRules/{HWAY,RAIL,ROAD}_GRND_{Bridges,Set}.txt`,
`CSATTRIB.IXF`, `5544F8BD_Roads_2.DAT/SII`; all are absent from 12-03; `00000005_Roads.DAT` changed
`3AE7EF53 -> EBF8FD3A`.

Collision check: Regular 45000..46039 clear; Nano 45000..54103 clear of our ids (but they are derived from ours).

## 3. Agricultural zone (Neil_Fairbanks v1.0)

- Patch script `Source/ThirdParty/AgriculturalZone/AgriculturalZone.ps1`: SIMRCI 41 patches, SIMUTIL 5, SIMECO 1 =
  47 (`:11-65`); 14 strings (GUI id 170, Query id 449, `:67-82`); 13 SYS.PAK edits (`:84-98`); PALBASIC row
  0x91,0xCC,0xFA (`:99`).
- Shipped files are pre-patched whole files, not applied by script:
  - `Apps/SIMUTIL.DLL` `AEBA953A` and `Apps/SIMECO.DLL` `4BD4C075` = the v1.0 results measured in
    `dev/compat3/tree/Apps` (same sha).
  - `Apps/SIMRCI.DLL` `0A5A60DB` = v1.0 result `625B450B` + 6 more runs (byte diff): 0x191fe, 0x29a38, 0x42fd0 (6-byte
    jumps) and caves 0x4a170 (41), 0x4a1a0 (23), 0x4a1c0 (23). These are exactly the Super Demand "on" bytes
    (`Source/DemandPatches.h:4-9`, see item 7). No other change.
  - SYS.PAK: the 13 v1.0 edits are present verbatim (`MenuItem.INI` 0x10003304 / 0x00003304 / `0xD1003300` 4 entries;
    `SC3ZoneLayer.ini` row 9 last field 90 -> 0, row 12 added, `12,0x422b55f2` and `12,0xa2c1eda3`; `SC3Tune.ini`
    0xa2c1eda3, PctChanceAg, Min/MaxAg*Pollution, FarmersMarketOrdEffect).
  - `PALBASIC.BMP` `EA86E14E`, 14 string IXFs, and `.agrizone_backup` copies of PALBASIC and the 14 IXFs (stock
    hashes) and of SYS.PAK (`7121B07A` = the collection SYS.PAK minus the 13 agri edits and minus the 12-03 additions).
- `StandaloneModBaselines` "Agricultural Zone v1.0" guards SIMRCI `625B450B`, SIMUTIL `AEBA953A`, SIMECO `4BD4C075`,
  SYS.PAK `4A458806`; when all match, an `Update` without receipt is allowed (`Setup.ps1:101-108,181`).
- Same 47 patches as v1.0: yes (script unchanged in count; shipped SIMUTIL/SIMECO identical; SIMRCI identical outside
  the 6 Super Demand runs).
- PlaceZone zone-12 price bug (`verify/agrilan/RESULTS.md`, switch at SIMRCI 0x10035fc8): **not fixed.** No differing
  byte in 0x35f32..0x35fe6 between `625B450B` and `0A5A60DB`; the only extra runs are the Super Demand ones.

Since 11-09: new (no agri file in 11-09).

## 4. Plymouth Arcology

- `Apps/SIMADV.DLL` shipped whole: `E92E8596` = the 11-09 `plymouth-advisor.json` `outputSha256`. Byte diff vs stock
  `C1183AE8`: 0x1f8 (0x46 -> 0x5d, `.text` VirtualSize low byte), 0x1000a810 `sub ecx,0xa; je` -> `jmp 0x1002f946`, cave
  `cmp ecx,6; je 0x1000a832; sub ecx,0xa; je 0x1000a832; jmp 0x1000a815` (case 6 sent to the case-10 target) inside
  SIMADV `FUN_1000a324` (C0 in our tracker). Unchanged vs 11-09.
- `Apps/Res/UI/Shared/52DB60A0_Advisors.ixf` `3FF5BAE4` = 11-09 `plymouth-portrait.json` output. Unchanged.
- SYS.PAK rows identical to 11-09: `Advisor-CityPlanner.ini` `10116=Plymouth Arcology;150000;2050;251;0`,
  `CitySim.ini` agent type 10116 (`0x2026960B,0x50594133,1`, parent 10001), `PetitionerExtraInfo.ini`
  `0x000000FB=65302,3`, `0x000000C6=4,3`, BudgetLayer `10116=100000`, DBSegments 0x50594131..33.
- `AUDIO.INI` (now shipped whole, `2A93FB9C`) contains `0x139="BuildingArcology"` (11-09 row) plus Ambient Sound Fix
  rows and hurricane/weather rows 504..511.
- Changed: `Res/Occupant/SC3KU_Plymouth.IXF` `45A05EDA -> 4D17DF24` (content not parsed). Petitioner text IXFs,
  sprites, `Res/Text/SC3KU_Plymouth.IXF` same hashes as 11-09.
- Petitions 0xFB/0xC6 do not collide with ours (0xD9..0xDB, 0x4C4D5000..05).

## 5. Hydro Dam / Open Gate

- `Apps/SC3KUDamTest.dll` `DD6F3982 -> C0FAC527` (480768 -> 486400 bytes, same PE timestamp). String changes: removed
  `free_test=1` from the DAM_NATIVE log lines; added `price=%u`, `BLOCKED|native_budget_interface_mismatch`,
  `BLOCKED|map_dimensions|%ux%u`, a longer `native_water_interface_mismatch` line, and the string `sc3undo.dll`.
- Source `Source/Legacy/Hydro/hydro_tool.c` and `dam_lifecycle.c` are byte-identical to 11-09 `Legacy-RC7/Hydro`: the
  shipped DLL change has no matching source change in this ZIP.
- Keys from the (old) source: occupant {0x207edc0e, 0x6c757ac1 dam / 0x6c757bd1 open gate, 19+profile*16+axis*4+i+reverse*8}
  (`hydro_tool.c:437`), tool factory key {.., 0x6c757ac1, 3} (`:586`).
- SYS.PAK rows identical to 11-09 `hydro-menus.json`: agent types 12122 HydroDamSpan, 12123 RiverDamSupport (parent
  12101), DBSegments 0x6C757AC0..C2, menu 0x10005013 / 0x10005015 (PMSG 0x6C7579D3 arg 0/1), Power Plants branch
  `0xD1005014`. `Res/Occupant/SC3KU_DamSpan__.IXF` changed `4267533C -> 65EDD62C`; sprites/text same.

## 6. Regional civic building chooser

- DLL `Apps/SC3KUCivicControls.dll` (`4CD4CFBF`, Regular only; the Nano installer reports it as "Competing selector",
  `Setup.ps1:160-164`). Source `Source/CivicControls/` (`LICENSE.nano`, header "Nano SPMIX adaptation ... nanofives").
  Director id 0x6e435458 (`CivicControlsDirector.cpp:9`).
- Mechanism = occupant key swap, the code of our CIVSTYLE/CIVDLG (`re/harness/src/sc3resize_civic.c`): looks at
  instance `base + 400000` (European), `+1500000` (Asian), `+2600000` (North American), group 0x57E
  (`CivicPicker.c:54-56`), for 18 civic bases (`:59-60`) and 9 reward bases (`:67`). `cv_pick` rewrites the key the
  factory is about to build (`:180-200`); `cs_skin` reads the city's set (0 / 0xE523F3FB / 0x6523F3D5) from
  SIMINIT object at app+0x108 (`:80-92`). No SetCityScheme call, no `[ReplaceableBuildings]` edit.
- Hooks (`CivicControlsRuntime.c:119-148`): SIMGEOM factory pointer +0x2920c (`cd_getcmd`, `CivicPicker.c:416`,
  class->base table `:211`), call at SIMGEOM+0xb1a3 to +0x9443 redirected to `ctl_ctor_stub` -> `cv_pick`, jump at
  SIMGEOM+0x7760 (commit; must already be owned by `sc3nativebuildings.dll`), game WndProc subclass (Tab rotation,
  "ROTPLACE"). Requires `sc3nativebuildings.dll!sc3nativebuildings_install`.
- Look list window: SIMUI catalog class 0xe3091435, mode id 0x3C1D1A10 (`CivicPicker.c:208`, `cd_dialog`).
- Separate "Selected civics" (`Source/CivicControls/Selected civics/SelectedCivics.cpp`, DLL `Apps/SC3KUSelectedCivics.dll`
  `B34F2EFE`): director 0x6E435605, messages 0x6E435611..13 (place) and 0x6E435621..23 (Win32 popup chooser),
  occupants {0x207edc0e, 0x6E435601, 1..3} (Small Historic Fire Station, Neighborhood Police Station, Community
  Hospital six tiles), placement via BuildingLayer slot 21; 1 and 3 need sc3perf's LOTRECT detour at SIMSPR+0x19341
  (`:38-52,61-64`). SYS.PAK: `0x00006002/03/04` now open 0x10007411/12/13 (PMSG 0x6E435621..23) instead of the stock
  Police / Fire / Health submenus; `0x10007401..03` added. `CivicNaming.h` (marked "EXPERIMENTAL, OFF BY DEFAULT")
  hooks SIMMISC tables for naming those 3 keys.
- Data: the +400000/+1500000/+2600000 copies are expected in the occupant attrib cache (`cs_has`, `:117-124`); Regular
  ships overlay `OccupantAttribs.IXF` / `BUILDFAM.IXF` (not parsed for these ids).
- Compared with ours: same offsets and logic as `sc3resize_civic.c:61-82` and `re/analysis/CIVIC_REWARD.md:496-512`;
  `re/analysis/BUILDING_PICK.md:272` documents the +400000 / +1500000 convention.

## 7. Super Demand

- Patch data: `Source/DemandPatches.h` "Patch data from apatuka Always Full RCI v1.1" (`:1`), 6 SIMRCI sites (`:4-9`):
  - 0x10042fd0 (`mov eax,[esi+0x2c]; pop ebx; test eax,eax` -> `jmp 0x1004a170`), cave: if `[esi+8]` is 3000, 5000 or
    8000 then `[esi+0x2c] = [esi+0x24]` (inside SIMRCI `FUN_10042e89`, C0 in our tracker).
  - 0x10029a38 (`sc3_resdev_post_state_change`) and 0x100191fe (`sc3_inddev_post_state_change`) prologues ->
    caves 0x1004a1a0 / 0x1004a1c0: `test byte [esp+0xc],2; jz; xor eax,eax; ret 0xc` = the call returns 0 when the flags
    argument has bit 2 (our tracker: flag 2 = abandon).
- Runtime toggle `Source/DemandRuntime.c`: refuses unless SIMRCI timestamp 0x38fd559f / size 0x60000 (`:63-66`) and each
  site holds either the off or the on bytes (`:27-35`); writes on/off bytes (`:36-49`); state in
  `Apps/SuperDemand.ini [SuperDemand] Enabled` (default 1 in code, `:69-71`; shipped ini has `Enabled=0`, and the
  installer never overwrites an existing `Apps/*.ini`, `Setup.ps1:129,133`). Checkbox "Super Demand" in City Options
  (`:74-80`), applied on OK (`:82-93`).
- The shipped `SIMRCI.DLL` already contains the on bytes on disk (item 3). With the runtime DLL absent or refusing,
  Super Demand stays on.
- Nano: `Apps/SC3KUSuperDemand.dll` (`B64412DC`) from `NanoDemandOnly.c` + `NanoDemandDirector.cpp` (director id
  0x6e535459, class name `NativeStyleDirector`), checkbox id 0x4d524443 (`NanoDemandOnly.c:17`), hooks SIMUI+0x5bb2e and
  chains it only if the current owner is `sc3resize.dll` (`:142-153`). Log `SC3KUSuperDemand.log`.
- Regular: the demand code lives in `Apps/SC3KUNativeStyleOptions.dll` (strings `Super Demand`, `SuperDemand.ini`,
  `DEMAND|...`); see item 8 on its missing source. Default control id 0x5c3d5364 (`DemandRuntime.c:13-16`).
- Installer option: `Regular-Settings.ps1:178` writes `SuperDemand.ini [SuperDemand] Enabled` on On/Off.
- Credit: `CREDITS.txt` (Enrique Benitez / apatuka), notice `Source/License.AlwaysFullRCI.txt` (MIT, 2026).

## 8. Building styles

- Source `Source/BuildingStyles/NativeStyleOptions.c` + `NativeStyleDirector.cpp` (director 0x6e535458). The source is
  a copy of our `sc3resize_stylepick.c` SPMIX block (comment `:109-119`, box id `SPX_BOX 0x5C3D5350` `:120`): adds the
  "Mix all three styles" checkbox to City Properties / New City via a SIMUI+0x5bb2e detour (`:172-176`) and hands the
  value to our `sc3netmod.dll` exports `sc3netmod_stylepick_state` / `sc3netmod_stylepick_pending_mix` (`:127-128`).
  So yes, it touches our STYLEPICK area.
- The shipped Regular binary `Apps/SC3KUNativeStyleOptions.dll` (`2346822B`) does not match that source. Its strings:
  `STYLEMASK|READY|native parse + seven combinations; Nano load/save chained; no network changes`, `Building styles`,
  `North American` / `European` / `Asian`, `Select at least one building style.`, `STYLEMASK|load|record=%lu|mask=%lu`,
  `STYLEMASK|save|mask=%lu|written=%d`, `STYLEMASK|family|mask=...|skin=...`, plus the Super Demand strings. So the
  shipped DLL offers per-style checkboxes (7 combinations), saves a mask record with the city, and carries Super Demand.
  No `STYLEMASK` string exists anywhere in `Source/` (grep). Hook sites and save record id of the shipped binary:
  not determinable from this ZIP without disassembly.
- Nano edition does not ship it (installer conflict "Competing selector").

## 9. Blimps, birds, ambient; NanoTrees; StationFix

**Blimps / birds** (`Apps/AmbientBirds.dll` `F6155085`, feature `apache`; source `Source/BlimpControls/`, build
`Build-Native.ps1`): raw GZCOM director (id 0x53434244) that registers a tick service (id 0x42495244)
(`ambient_motion.c:107,134`); no code patches. Draws through SIMSPR's own sprite view API: AddSprite 0x1000e52a,
MoveSprite 0x1000e83d, RemoveSprite 0x1000e6d5, resource manager 0x1005a97e, view pointer 0x10072bec, copied image
vtable 0x10062b80 with AddRef/Release/FrameKey replaced (`native.c:46-61`); birds also through a transparent overlay
window class `SC3KUAmbientFlockLayer` (`bird_overlay.c`). Blimp art: resource segment from
`Res/Sprites/SC3KU_BlimpNative.IXF`, group 0x739a62b0, instances 0xfffa9300..+15 (`blimp_native.cpp:17,26-43`).
Cheats "hindenburg", "blimps on", "blimps off" (ids 0x739A62C1..C3, `mooring_cheat.cpp:88,114`); state in
`Apps/Blimps.ini [Blimps] Enabled` (shipped `Enabled=1`, `motion_body.c:126-135`). Empire State mooring targets
occupant {0x207edc0e, 1406, 9516} (`empire_mooring.h`). The developer command channel (`util.h:12-15`) is stubbed
in this build (`ambient_motion.c:25,29`: `out_printf` and `mem_write` are no-ops). Credit: GTA Mode by Denis Shiryaev
(`LICENSE-GTA-Mode.txt`).

**NanoTrees** (`Apps/SC3KUTreeChoices.dll`; Regular `007842BE`, Nano `0383B14C`; source `Source/NanoTrees/`, director
0x6e547243): SIMGEOM flora vtable +0x29abc slot 18 (factory) and 24 (plant), init pointers +0x29bb0 / +0x29be4
(`TreeChoices.c:97-116`), SIMUI+0x4c209 Plant Trees button (chains `sc3resize.dll` if it owns it, `:100-111`).
Popup with "Standard" + 10 choices; flora keys {0xffd30c03, 0x80f48961, 50600..51519} (`TreeArt.h`), species 6..15
written into flora state byte (+0x10 bits 16..23), which is saved with the city. Export `sc3tree_plant_adapter` for
Forest Fill (`:70-77`). Assets `Res/Occupant|Sprites/SC3KU_TreeChoices.*`, DBSegments 0x6E547201/02.

**StationFix** (`Source/StationFix/`): `nano-source/` = copies of our `re/harness/src` sources; `nano-native-keys/` =
their adaptations ("adapted from NanoFives' ...", e.g. `sc3nativekeys.c:1`, `sc3nativequery.c:1`). The query module
hooks SIMUI+0x6338f (`sc3nativequery.c:483`); station rows come from `station_query.inc` / `station_scan.inc` (reads
SimTransit+0x1fdb8 trip router, `station_scan.inc:63-64`) and resolve `sc3nativehints.dll!sc3nativehints_station_summary`
at run time (`sc3nativequery.c:206`). Regular retires `sc3nativehints.dll` (`RetiredFiles`) and sets
`EditionPolicy.DisconnectedStationWarning: false`; the shipped `sc3nativequery.dll` (`376FF651`) still contains the
strings "Station warnings" / `sc3nativehints_station`.

## 10. Weather, disasters, Apache, parks, waterfront: changes since 11-09 only

Hash changes (11-09 component file -> 12-03 Regular):

| Feature | Changed | Notes from strings |
|---|---|---|
| weather | `SC3KUSummerWeather.dll` 9E39148A -> 8DDF5C86; `SC3KWinterWeather.dll` 7449A01A -> 52884099 | Winter: "Map size outside supported 16-1024 range" (was 16-256), "City and sprite map dimensions disagree." Summer: same size, build-id only. `SC3KSnowOverlay.dll`, `SC3KUWeatherMenu.dll`, all weather art same |
| disasters | `SC3KULargeFire.dll` 65FDD18E -> AA041C35; `SC3KULargeHurricane.dll` 7442436F -> 901F4B52; `SC3KUXtremeTornado.dll` 670FC7C5 -> 2F012737 | LargeFire adds `large_fire_map_size_unsupported`; Hurricane / Tornado same size. 11-09 shipped a patched `Apps/SC3U.exe` (`72A1189F`) in `disasters`: not shipped in 12-03 |
| apache | `SC3KUApacheFlyover.dll` 03B04E00 -> 931A0E3D (773032 -> 479232 bytes) | art same. New in feature `apache`: `AmbientBirds.dll`, `Blimps.ini`, `SC3KU_BlimpNative.*` |
| parks | `SC3KURecCenter.dll` 3B27EBB2 -> 77B9C1B9; `SC3KUSportRec.dll` 9F9CE2EF -> 5C7A92AD; occupant IXFs of Botanical, KoiGarden, LuxuryPark, RecCenter, SLXPark, SportRec; RecCenter / SportRec sprites; `Res/Text/SC3KU_RecCenter_.IXF`; `SC3KU_Botanical_.DAT` | RecCenter / SportRec now `13CivicDirector`, debug info stripped. New: `SC3KUEuroPlaza.dll`, `SC3KUEuroPckt.dll`, `SC3KUCityGrass.dll` |
| waterfront | `SC3KUCityExtras.dll` F811A551 -> CFBC5321 (strings "European Plaza (2 x 2)", "Grand Marina (5 x 5 WATER)"); `SC3KUWaterfront1..7.dll`, `SC3KULuxuryPier1..7.dll` (same size and timestamp, bytes differ); occupant IXFs CityExtras, CityWalls, LuxuryPier, Waterfront | New: `SC3KUGrandDock.dll`, `SC3KULakeSpray.dll`, `SC3KULandWFC.dll`, `SC3KUNeedle.dll` |
| terrain | `SC3KUForestFill.dll` 7EDE438E -> C385C24B; `PALEDGED/PALEDGEL/PALWATER.BMP` | New `SC3KUTerrainForest.dll`; `455A72B1_LandPalettes.IXF` same |

New SYS.PAK rows vs 11-09 (all 11-09 rows are still present; nothing removed): agent types 14781 Grand Marina, 14782
Floating Fountain, 14801 1 World Financial Center, 14802 Space Needle, 14803 European Plaza, 14804 European Pocket
Park, 14805 Grand Marina (parent 100), 14980 City Grass, with Budget / BuildingLayer / LandValue / Pollution /
Valve (14781/14782 `3001:0:0+7000:0:0`) / Water rows; DBSegments 0x674D61xx..66xx, 0x6E4347xx, 0x6E4356xx,
0x6E4550xx, 0x6E4650xx, 0x6E5472xx; Occupant entries Entry7..Entry29; menu items listed in items 2, 6 and
`0x10007391..96`, `0x100073A0`. None of these ids collide with 18111..18195.

## 11. Installer (security review)

Chain: `Install.cmd` -> `powershell -ExecutionPolicy Bypass -File Tools/Start-Enhancement-Installer.ps1` (`Install.cmd:9`)
-> relaunches `Tools/Enhancement-Installer.ps1` with `-Verb RunAs` whenever the user is not already admin
(`Start-Enhancement-Installer.ps1:8-14`, unconditional) -> `Collection-Installer.ps1` (Regular) or
`Nano-Collection-Installer.ps1` -> `Source/Setup.ps1` (engine) per action Inspect / Install / Update / Verify / Remove.
`Regular-Settings.ps1:236-252` contains a narrower rule (elevate only when the game is under Program Files) but the
entry script elevates regardless; no other reason for elevation is stated in code.

Per-file rules (`Setup.ps1:115-136`):
- Payload integrity: `SharedPayload/<Sha256>` must hash to `Sha256` or the run throws (`:119`).
- `Feature` / `AnyFeatures`: skipped when unselected; existing files left in place (`:121-122`).
- Allowed current state: equals target hash, or in `AllowedBefore`, or missing with `AllowMissing`, or equals the
  receipt's `Installed` hash (`:131`). `Apps/*.ini` that exist are "seed" files: always allowed and never written
  (`:129,133,230`).
- Anything else -> conflict; Install/Update throws "Existing files need review; nothing changed" before writing
  (`:134,178`). Unknown hash = refuse, not overwrite.
- `LegacyBefore` hashes require all `LegacyBaselineGuards` (11-09 exe `D4A35363`, ForestFill, RecCenter, SportRec,
  SYS.PAK `4EE43DA1`) to match, else "nothing changed" (`:109-113,132,180`). `Update` without receipt needs a legacy
  or standalone (agri) baseline (Regular, `:181`) or all `NanoBaselineGuards` (Nano: our `sc3resize/bigcity/overscroll/
  simrun/perf/netmod/undo/autosave/landfill/dataview/restore.dll` hashes, `:182-186`).
- `RetiredFiles`: deleted only if hash in `KnownHashes`, otherwise conflict (`:140-150`).
- Edition guards: Regular refuses unknown `mods/netmod/tables/*.txt` (`:152-159`); Nano refuses
  `SC3KUNativeStyleOptions.dll` / `SC3KUCivicControls.dll` (`:160-164`).
- Paths: must start with `Apps|mods|Buildings|Scripts/`, no duplicates (`:116`); `Inside` rejects rooted paths, `:`,
  escapes, and any reparse point on the way (`:16-27`).
- Manifest keys never read by the scripts: `FreshBefore`, `VerifiedRetailerOriginals`, `RetailerOriginalCatalogs`,
  `DerivedNanoImportedExeHashes`, `EditionPolicy`, `RoadPolicy`, `ExeOriginalSha256`, `ReleaseApproved`,
  `FrozenNanoRelease` (grep over `Source/Setup.ps1`, `Tools/*.ps1`).

Writes and backups: whole-file replace via temp + `File.Replace` (`:61-66`). SYS.PAK and the game DLLs are shipped as
whole files; no row-level SYS.PAK edit and no byte patching of DLLs by the installer. First-time originals go to
`<game>/.SC3KUEnhancements/original/<path>`; `receipt.json` records Original / Installed / Backup (`:231-251`).
Per-run rollback copies under `.SC3KUEnhancements/transaction-<guid>/rollback`, restored in reverse on any failure
(`:239-259`); the transaction dir is deleted recursively after a prefix check (`:261-265`). Remove restores backups
after checking each file is either Installed or Original and each backup hash (`:75-93`); `Apps/*.ini` are left.

SC3U.exe: patched on a scratch copy. Refuses an exe that already imports `sc3mods.dll` with a hash outside
`SupportedExeHashes` (42E30CE0, 796730FF, 85BE3349, E5B6330C) and not in the receipt (`:193-195`). A known LAA exe
(`D4A35363`, the 11-09 output) is first normalised to `42E30CE0` (clear 0x20, zero checksum, `:200-210`). Then runs
`Tools/sc3mods_patch.ps1` (pinned by `ImportPatcherSha256` `5FCE44DB`) on the scratch folder to add the `sc3mods.dll`
import (`:211-220`), then sets IMAGE_FILE_LARGE_ADDRESS_AWARE (0x20) and recomputes the PE checksum (`:221-224`), then
installs it like any other file. Their `sc3mods_patch.ps1` = our 2026-12-02 version (commit 36e97c05) minus the
`-Check` block (our lines 106-235) plus one `Import-Module` line.

Other checks: no network calls, no `Invoke-Expression`, no download (grep for WebRequest/RestMethod/WebClient/iex/curl/
http over `Install.cmd`, `Tools/*.ps1`, `Source/Setup.ps1`). Registry: read-only lookups of
`HKLM\SOFTWARE\[WOW6432Node\]GOG.com\Games\2086050016` and `HKCU\Software\Valve\Steam` to find the game
(`Regular-Settings.ps1:32,37`); no registry writes found. `Start-Transcript` writes `Installer-last-run.log` beside
`Install.cmd` (`Collection-Installer.ps1:117`). Temp feature list in `%TEMP%\sc3ku-features-<guid>.json` (removed in
`finally`). `-ExecutionPolicy Bypass` on every child PowerShell. `Apps/ddraw.dll` (DDrawCompat 0.7.2, `94895CF6`)
replaces the GOG copy when its hash is allowed. Neil_Fairbanks' own scripts in `Source/ThirdParty/` are not invoked by
the installer.

## 12. Licences

| Source subfolder / item | Licence or notice that applies (as written) |
|---|---|
| Collection's own installer / integration (`Tools/*`, `Source/Setup.ps1`, `Source/Build.ps1`, manifests) | `LICENSE.txt`: MIT 2026, no named holder; SCOPE clause: project-owned installer/integration code, build helpers, data recipes, docs; excludes game data, NanoFives' scope, SDK, DDrawCompat, third-party |
| `Tools/sc3mods_patch.ps1` | `Tools/LICENSE.nano` = our MIT text with its scope clause (re/tools, re/scripts, re/analysis, trackers) |
| `Source/BuildingStyles`, `Source/CivicControls` | `LICENSE.nano` in each folder (identical to `Source/LICENSE.nano`, `Licenses/NanoFives-MIT.txt`); file headers "Nano SPMIX adaptation. Copyright (c) 2026 nanofives; MIT". The scope clause in that file names re/tools/, re/scripts/, re/analysis/, trackers; the adapted code comes from our `re/harness/src` |
| `Source/NanoDemandOnly.c` | header "Copyright (c) 2026 nanofives; MIT, see LICENSE.nano" (`:1`) |
| `Source/DemandPatches.h`, `DemandRuntime.c` | `Source/License.AlwaysFullRCI.txt` (MIT, Enrique Benitez / apatuka) per `DemandPatches.h:1` |
| `Source/Nano upstream 2026-12-02b`, `Source/StationFix/nano-source` | our sources; `Source/LICENSE.nano` / `Licenses/NanoFives-MIT.txt` |
| `Source/StationFix/nano-native-keys` | no licence file in the folder; headers "adapted from NanoFives' ... (MIT)" |
| `Source/Moonrail`, `Source/RegularRoads`, `Source/NanoTrees` | no licence file or header found (grep for license/copyright); falls under `LICENSE.txt` SCOPE only as project-owned code |
| `Source/BlimpControls` | `LICENSE-GTA-Mode.txt` (MIT, Denis Shiryaev) for the derived parts (`ambient_motion.c:1-3`, `blimp_native.cpp:1-2`) |
| `Source/Legacy/Hydro` | `LICENSE-plugin.txt` (MIT 2026, no holder); `hydro_tool.c:1` "Copyright 2026. MIT." |
| `Source/Legacy/Native/*` | file headers, e.g. `ApacheDirector.cpp:1-2` "Copyright (c) 2026. MIT licensed." |
| `Source/Legacy/Terrain` | `LEGAL-NOTICE.txt` (fan-made notice, no licence grant) |
| `Source/Legacy/ForestFill` | `README.txt` refers to the SDK licence |
| `Source/ThirdParty/AgriculturalZone`, `AmbientSoundFix` | README + script only; no licence text (grep: no license/copyright) |
| `Source/ThirdParty/DDrawCompat-0.7.2` | its `LICENSE.txt`; `Licenses/DDrawCompat.txt` (0BSD-style "Permission to use, copy, modify...") |
| `Source/SDK` | `Source/SDK/LICENSE.txt`, `Licenses/SC3K-SDK-LGPL-2.1.txt`, `Licenses/SC3K-SDK-Third-Party-Notices.txt` |
| Toolchain | `Licenses/Zig-LICENSE.txt` (MIT Expat) |
| Game data / derived art | `LICENSE.txt` SCOPE and `CREDITS.txt`: no rights granted |

## Open points (not determinable from the ZIP)

- Shipped `SC3KUNativeStyleOptions.dll` (Regular): no matching source; hook sites and save record not determined.
- `SC3KUDamTest.dll`, weather/disaster/parks/waterfront DLL changes: sources in `Source/Legacy` equal 11-09.
- Contents of changed occupant IXFs (Plymouth, DamSpan, parks, waterfront) and of overlay `TrBlkAtt.IXF`,
  `OccupantAttribs.IXF`, `BUILDFAM.IXF`: not parsed in this pass.
- Meaning of the Super Demand cave compare values 3000 / 5000 / 8000 at `[esi+8]` in SIMRCI `FUN_10042e89`.
