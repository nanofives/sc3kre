# SC3KU integration plan (thronekidd's SC3KU Enhancement Collection)

Stream sc3kuint, round 2026-12-06 (complete). Plan and analysis only: no mod code, no game run, nothing of theirs executed or
copied into MAIN, stage\src, stage\release or git. Every statement is static (files, hashes, bytes, source lines).
Where a claim needs a game run it says so and is listed in section 9.

Evidence files (local, `verify/sc3kuint/`, the orchestrator decides what to commit):

| file | content |
|---|---|
| `forum_2026-12-06_notes.md` | orchestrator's notes of the Simtropolis first post (topic 764547) |
| `rows_standalone.txt` | every SYS.PAK / AUDIO.INI row of the 11-09 standalone installer, decoded from `Patches/*.json` |
| `standalone_map.md` | 11-09 standalone: per-DLL mechanism, every byte patch, installer rules, road art diff, licences |
| `combined_src_map.md` | 11-09 Combined sources vs ours: origin, the sc3resize split, shared hook sites, guards, loader, installer, Preferences |
| `v1203_features_map.md` | 12-03: monorail, Estate / farm roads, agri, Plymouth, hydro, civic chooser, Super Demand, styles, blimps, trees, installer, licences |
| `nano_vs_1202b.txt` | 12-03 Nano manifest vs our `stage/sc3mods_2026-12-02b.zip`, per file: ours unchanged / ours replaced / theirs only |
| `gamedll_diff_1203.txt` | 12-03 AUDIO / SIMADV / SIMRCI / SIMECO / SIMUTIL vs stock, every differing run with its VA |

Path shorthands: `KU/` = `dev/_ext_sc3ku_1109/x_standalone/`, `KUSRC/` = `dev/_ext_sc3ku_1109/x_source/`,
`K12/` = `stage/sc3ku_dl/v2026.12.03/x/`.

## 0. Verdict

1. **He already builds on us, and on our formats.** The 12-03 Nano edition installs our 2026-12-02b mod DLLs unchanged
   (11 of 11 `NanoBaselineGuards` = our hashes, `K12/Nano/Manifest.json`; `nano_vs_1202b.txt`: 89 files identical to our
   zip), ships our 12-02b sources byte for byte (`K12/Source/Nano upstream 2026-12-02b/*.c` vs our commit 30d89f70: 0
   differing lines in all 7 files) and our LICENSE unchanged (`K12/Licenses/NanoFives-MIT.txt` = `LICENSE`). His
   monorail and Estate / farm roads are **variants in our netmod format**: rows in `mods/netmod/tables/*.txt` read by our
   `sc3netmod.dll` (`re/harness/src/sc3netmod.c:195`, every `tables\*.txt`), saved in our variant section 0x4E56.
2. **What breaks today is file ownership, not code.** He rebuilds our merged netmod overlay with his pieces in it
   (126 of our 12-02b files replaced: all TilingRules, TrBlkAtt / VPathAtt, 76 netpack DATs, overlay SYS.PAK,
   `overlay_base.txt`), replaces our loader `sc3mods.dll` to add his DLLs to the load list, and ships whole game files
   (SC3U.exe, SYS.PAK, SIMADV, SIMRCI, SIMECO, SIMUTIL, AUDIO, ddraw). So every release of ours and every release of
   his overwrite each other, and each installer refuses the other's files (sections 3.1, 3.2).
3. **Three real behaviour collisions**, each needs one game run to settle (section 9): (a) his SIMRCI blocks every
   abandonment post on disk unless his toggle DLL turns it off, which overrides our SANDBOX / GENTLE choice; (b) his
   monorail detours SIMNTWRK put-piece +0x8919, which our netmod calls directly at 24 sites; (c) his disasters
   component points three stock advisor text containers at one English file for every language.
4. **Best path (ranked in section 6):** make ours a clean base he can install onto without replacing our files: an
   extra-DLL list in `sc3mods.ini`, his roads and monorail as netpack packages merged by our install step, a written id
   registry, and a stable export list. That removes the overwrite war and keeps his features in his hands.

## 1. Sources and trust

| source | what | state |
|---|---|---|
| `dev/_ext_sc3ku_1109/SC3KU-Standalone-2026-11-09.zip` -> `KU/` | runtime: `Install.cmd`, `Installer.ps1`, `ResourcePatches.cs`, `manifest.json` (`0.1.0-RC7-building-options-20261109`), `Patches/*.json`, `Payload/<component>/Apps/...` (393 files) | read only |
| `dev/_ext_sc3ku_1109/SC3KU-Source-2026-11-09.zip` -> `KUSRC/` | `Combined/Source` (797 files) and `Standalone/Source` | read only. The Combined RUNTIME was never on disk |
| `stage/sc3ku_dl/v2026.12.03/zip/...zip` -> `K12/` | 12-03: `Regular/Manifest.json` (477 files), `Nano/Manifest.json` (488), `SharedPayload/<sha256>` (content-addressed), `Source/`, `Tools/`, `Licenses/`, `CREDITS.txt` | read only, owner-approved download (orchestrator, 2026-12-06) |
| `verify/sc3kuint/forum_2026-12-06_notes.md` | forum first post only (no replies read) | second-hand |

Installers reviewed for safety (`standalone_map.md` section 7, `v1203_features_map.md` section 11): no network
access, no `Invoke-Expression`, no downloads, no registry writes (12-03 reads two GOG / Steam keys to find the game,
`K12/Tools/Regular-Settings.ps1:32,37`). Both run PowerShell with `-ExecutionPolicy Bypass`. 12-03 always relaunches
itself elevated (`K12/Tools/Start-Enhancement-Installer.ps1:8-14`) though the code only needs it for a game under
Program Files (`Regular-Settings.ps1:236-252`). 11-09 compiles `ResourcePatches.cs` with `Add-Type` without checking
its hash.

## 2. Inventory

### 2.1 11-09 standalone (9 components)

`KU/manifest.json` `gameHashes`: 42E30CE0 (GOG / Steam 2.0.949), D4A35363 (2.0.949 + their large-address flag),
38781BC3 (Steam signed, `verify/steamsig/RESULTS.md:4`). Our RE anchor 2.0.0.3 (49DD55E1) is refused
(`Installer.ps1:224-227`). `supportedPakHashes` 172C02D9 = stock SYS.PAK (= `Apps/Sys/SYS.PAK` here and the `F` line of
`stage/src/mods/netmod/overlay_base.txt`).

| component | DLLs | game files written | SYS.PAK / AUDIO rows (`rows_standalone.txt`) |
|---|---|---|---|
| terrain | SC3KUForestFill | 4 palette files, replaced whole | none |
| weather | SummerWeather, WeatherMenu, WinterWeather, SnowOverlay | AUDIO.INI, SYS.PAK, SC3U.exe (LAA flag) | Weather submenu 0x57450010/0x57450110, Make Disaster menu 0xD100A100 re-ordered, AUDIO 504-505 |
| disasters | LargeFire, XtremeTornado, LargeHurricane | `EffectSprites.dat/.sii` (stock names, 80 records changed, 80 added), AUDIO.INI, SYS.PAK, SC3U.exe | MenuItem 0x4C464910/11, 0x58545210/11, 0x4C485510/11, advisor topic 0x133, **3 stock DBSegments re-pointed** (0x825ADC5A, 0x225ADC6B, 0xC25B11C3), AUDIO 506-511 |
| roads | none | `00000005_Roads.DAT` (5,926 of 13,352 records changed, 243 object ids, none added), plus 7 files identical to stock (Roads_2 DAT/SII, CSATTRIB.IXF, 6 TilingRules) | none |
| parks | 6 (one Zig build, constants patched) | SYS.PAK | agent types 14317-14322, groups 0x6C757870..C2, Parks menu 0xD1006600 re-ordered |
| arcology | none | SIMADV.DLL (byte patch), `52DB60A0_Advisors.ixf` (1 record added), **ENGLISH `Sc3StringsPetitioner{Name,Heading,Message,Ticker}.IXF` replaced whole**, AUDIO.INI, SYS.PAK | agent type 10116, petitions 0xFB (new) and 0xC6 (new), AUDIO [sparse] 0x139 |
| waterfront | 16 (CityExtras, CityWalls, Waterfront1-7, LuxuryPier1-7; the 14 differ only in constants) | SYS.PAK | agent types 14340-14341, 14960-14963, 15010-15075, 1,118 Occupant keys, Seaport button 0x00003005 changed |
| apache | SC3KUApacheFlyover (MinGW GCC 13 build, 773,032 B) | none | none |
| hydro | SC3KUDamTest | SYS.PAK | agent types 12122 / 12123 under 12101, Power Plants button 0x00005002 changed to a flyout |

Runtime byte patches into game modules (`standalone_map.md` section 2, all byte-checked against our stock modules):
SnowOverlay (SIMDIRT 2 vtable slots + call 0x1349B, removed on "off"), LargeFire (SIMSPR 3 pointers + 6 calls, SIMDSTR
1 pointer + 3 calls + 1 jmp, never removed), Waterfront / Pier (SIMGEOM 0xBE06, 0x36C5, SIMRCI 0x3D430, never removed).
Weather / disasters refuse maps over 256 in this build (`standalone_map.md` section 3).

### 2.2 11-09 Combined (source only)

Base = our release sc3mods-2026-11-04 (57 of 61 files byte-identical, `KUSRC/Combined/Source/Notices/Provenance.txt`).
sc3resize.dll is not shipped: its blocks are split into 11 DLLs (`combined_src_map.md` item 2):

| their DLL | our blocks |
|---|---|
| sc3nativekeys | PAUSEKEY, SPEEDKEYS, MUSICFOCUS |
| sc3nativequery | QUERYID, landfill rows, Restore button, Vida util page, GRAPHAXIS / GRAPHNEW / GRAPHTABS, vdtabs, MODSPAGE / PERFPREFS / MODTOGGLE / CAMSET |
| sc3nativeinterface | CITYZOOM (zoom only works with their exact sc3perf build) |
| sc3nativewindow | FSKEY / WINMEM (fixed sizes), EARLY / STARTRES |
| sc3nativebuildings | RELOCATE, PLOPOVER |
| sc3nativehints | PLACEHINTS, TIPLINES, GHOSTFIX, STATIONWARN |
| sc3tripds | VDBARS TRIPMODES / TRIPCELLS |
| sc3saltwater / sc3renderbounds / sc3language / sc3rcibars | SALTFIX / GRIDB_CLAMP + EFA1_GUARD + REPAINT8 / LANGSEL / RCIBARS |
| sc3terrainguard, sc3rcicleanup | theirs (new) |

Absent from every Combined module: HUDSCALE, DLGSCALE, MENUSCALE, NATIVETEXT, MENUBG, BAR800, VERDATOS, VDSCROLL,
UITOGGLE, PICKER, ZONEDEMO, ROADOVER, NULLBLIT, PRESENTFIX, SURFFREE, DIRTGUARD, ZOOMKEYS, ZOOMCENTER, DPIAWARE, free
window resize. Their loader forces `SC3PERF_TRAFFIC_MT=0`, `SC3LANDFILL_INDEPENDENT=0` and three preview switches when
unset (`sc3mods-combined-features.c:148-164`).

### 2.3 12-03 (Regular and Nano, one installer)

| | Regular | Nano |
|---|---|---|
| our mod DLLs | our 12-02b sc3landfill byte-identical; sc3netmod, sc3perf, sc3overscroll, sc3simrun, sc3restore under our names with other bytes; plus the 11-09 split DLLs (sc3native*, sc3tripds, ...). Retires sc3bigcity, sc3undo, sc3autosave, sc3nativehints | our 12-02b sc3resize, sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3netmod, sc3undo, sc3autosave, sc3landfill, sc3dataview, sc3restore **byte-identical** (`NanoBaselineGuards`); **plus** their sc3language, sc3rcibars, sc3rcicleanup, sc3renderbounds, sc3saltwater, sc3terrainguard, sc3tripds |
| our loader `sc3mods.dll` | theirs | theirs (E29018A8, ours 8F91799D): adds `MoonRailNative.dll` and the helper DLLs to the list |
| our netmod overlay | theirs (68 TilingRules files) | rebuilt by them: 126 of our files replaced, `mods/netmod/tables/` = our 23 tables + `estate_roads.txt`, `farm_roads.txt`, `moonrail_prototype.txt`, `highway_core.txt` |
| game files shipped whole | SC3U.exe (import patch with their copy of our `sc3mods_patch.ps1` + LAA flag), SYS.PAK, SIMADV, SIMRCI, SIMECO, SIMUTIL, AUDIO.DLL, ddraw.dll (DDrawCompat 0.7.2) | same |
| community add-ons | our Civic Deals / Extra Cheats are not shipped; Apache is their own build (931A0E3D) under the same file name as ours (8065CF4F) | same |

Their `sc3mods_patch.ps1` is our 2026-12-02 version minus the `-Check` block plus one `Import-Module` line
(`v1203_features_map.md` section 11).

## 3. Per feature: how it is built, collisions, what we can do

Legend for (c): **BASE** = make ours a clean base (export, registry, contract), **PORT** = port into our pack with
credit, **LEAVE** = leave alone, document.

### 3.1 Our loader and DLL list (12-03 both editions, 11-09 Combined)

(a) He replaces `Apps/sc3mods.dll` with a build whose list holds his extra DLLs (`v1203_features_map.md` section 1:
`...sc3terrainguard.dll;MoonRailNative.dll` at file 0x61847). `MoonRailNative.dll` starts only when
`sc3mods.dll!sc3mods_loading()` returns true (`K12/Source/Moonrail/MoonrailNative.c:883-893`), our guard export.
(b) Our loader takes its list from `k_default_list` or `SC3MODS_LIST` (`re/harness/src/sc3mods.c:34-35,180-181`);
`sc3mods.ini` can only turn a listed DLL off (`:134`). So he has no way to add a DLL without replacing our loader, and
every sc3mods release of ours removes his monorail and helpers. Our `sc3mods_patch.ps1 -Check` then flags his DLLs as
unknown and his game DLLs as "differ from the known 2.0.949 / 2.0.0.3 files" (`re/scripts/sc3mods_patch.ps1:155-166`).
(c) **BASE**: `sc3mods.ini [extra]` (or `mods\*.load` files) naming DLLs to load after ours, each still gated by
`sc3mods_loading()`. Document `sc3mods_loading` as a stable export. `-Check` learns his known file names and hashes
(a table like `$KnownMods` in `sc3_update.ps1`, `verify/agrilan/RESULTS.md` part 2) and says "SC3KU file, expected".

### 3.2 Our netmod overlay, tables and variant ids (monorail, Estate / farm roads)

(a) Monorail = 46 RAIL variants 60000..60045 on stock rail bases (`moonrail_prototype.txt`, `MoonrailNative.c:30-52`),
art in overlay DATs 4D520001..09, menu rows in the overlay SYS.PAK (Lay Moonrail 0x10004103, station 0x10004104, Rail
submenu 0xD1004100 grows 2 -> 4), station occupant {0x207edc0e, 0x57e, 60090}, agent type 12230. Hooks: SIMUI+0x14d35
(Rail menu), **SIMNTWRK+0x8919 put-piece detour** (rail id -> 600xx while "Lay Moonrail" is on), SIMNTWRK+0x14a23,
**SIMNTWRK+0x1c102 tunnel builder (returns "no tunnel")**, SIMNTWRK+0x1547b / +0x15bfe and the three load-record call
sites +0x13264 / +0x13338 / +0x1340b (chains sc3netmod's hooks when present), STRTSIM vtable +0x2bb10 slots 3-6, 15, 16
(car art), SIMSPR+0xc6f0, AUDIO+0x8d77, SIMUI+0x6338f only when owned by `sc3nativequery.dll`
(`v1203_features_map.md` section 1). Estate / farm roads = per-road style variants: Regular 37 pairs (45000..45039,
46000..46039), Nano 1,005 pairs (45000..54103), **965 of whose bases are our netpack pieces 20500..30403**; chosen by a
Win32 popup when the Roads button is pressed (SYS.PAK 0x10004001 becomes `PMSG,0x6E455005`); `SC3KUEstateRoads.dll`
snapshots the network grid on mouse down and rewrites changed cells through SIMNTWRK+0x8919 after the drag; re-applies
after load on `WM_APP+0x5D1` posted by Nano (`v1203_features_map.md` section 2).
(b) Collisions:
- **Overlay ownership.** Our overlay is one merged build (`re/analysis/NETPACK.md:52-65`). He ships his own rebuild of
  it. Our next zip / LAN update replaces his TrBlkAtt, TilingRules and DATs while his `tables/*.txt` stay (unzip never
  deletes, memory project-stale-csattrib-crash). A city holding 45000+ / 60000+ variant ids then loads with table rows
  whose art and TrBlkAtt are gone. The last time an overlay and its art went out of step, loads crashed at
  SIMSPR+0x15B9 (verify/crash1127; now guarded by sc3perf NULLIMG). What happens here is **not measured** (section 9).
- **Put-piece detour vs our direct calls.** Our netmod calls SIMNTWRK+0x8919 directly at 24 sites in 13 files, e.g.
  (`sc3netmod_avl.c:1308,1317`, `sc3netmod_avp.c:177,186`, `sc3netmod_avx.c:1434`, `sc3netmod_bv.c:1125,1197,1307`,
  `sc3netmod_cut.c:125`, `sc3netmod_dav.c:1530,1555,1946,1955`, `sc3netmod_davxn.c:73,84,169`, `sc3netmod_dbv.c:1356`, plus `_hwy.c`, `_hwave.c`, `_rbt.c`, `_rbt9.c`, `_sle.c`).
  With his detour in place every one of those goes through his rail-id rewrite while "Lay Moonrail" is on. Only rail ids
  are rewritten per his source, so road / avenue puts pass; a rail crossing written by our avenue blocks while the
  monorail tool is held would become a monorail piece. **Not measured.**
- **Tunnel builder.** His SIMNTWRK+0x1c102 detour returns "no tunnel" (for monorail drags). Our HWASK reads the confirm
  call at 0x1001c102 (`sc3netmod_hwask.c:12`) without hooking it. The **forcetunnel** stream of this round will hook
  the tunnel decision: same function, so the two must chain (message sent, section 9).
- **Roads button.** His chooser takes over Roads 0x10004001. The **roadmenu** stream adds a Road / Avenue / Boulevard
  dropdown to the same tool. Two pickers on one button.
- **Load-record sites.** He chains our hooks at +0x13264 / +0x13338 / +0x1340b (`sc3netmod.c:33,712`) "when present",
  so load order decides who sees the tile first.
(c) **BASE** (rank 1): let his pieces be netpack packages. His tables are already our table format. What is missing is
that our install step merges packages it did not author: his manifest (variants with `base`, `art` from his PNG frames,
`ini` rows for his menu items, `texts`) goes into `mods\netmod\packs\<his name>\`, and a player-side merge (PowerShell,
since players have no Python: memory project-community-mods) rebuilds the overlay from stock + every installed package.
Then neither of us rebuilds the other's overlay, and his ids sit in a registry (3.11). Also publish the ids and the
`WM_APP+0x5D1` "variants restored" message as part of the contract (it is ours: he relies on it).

### 3.3 Agricultural zoning (Neil_Fairbanks v1.0, shipped by him)

(a) 12-03 ships the pre-patched v1.0 SIMUTIL (AEBA953A) and SIMECO (4BD4C075) unchanged and a SIMRCI (0A5A60DB) = v1.0
+ the 6 Super Demand runs (3.4). SYS.PAK carries the 13 v1.0 edits (`v1203_features_map.md` section 3).
(b) Our side is already compatible (verify/compat3: 47 sites, no overlap with our hooks, ZONE12 block on main). The
PlaceZone zone-12 price bug (`verify/agrilan/RESULTS.md`: SIMRCI 0x10035fc8 not patched, zoning costs $0) is **not
fixed** in 12-03 (no differing byte in 0x35f32..0x35fe6). Our LAN updater's `$KnownMods` keeps v1.0 files only when they
sit on our current copy; 12-03's SIMRCI hash is not in that table, so a LAN update would replace it.
(c) **LEAVE** the mod with its author. Tell both authors the price fix (one cave on 0x10035fc8). Add 12-03's SIMRCI to
`$KnownMods` only after 3.4 is settled.

### 3.4 Super Demand (apatuka's Always Full RCI v1.1, credited)

(a) 6 SIMRCI sites (`K12/Source/DemandPatches.h:4-9`): 0x10042fd0 -> cave 0x1004a170 (valves 3000 / 5000 / 8000:
`[esi+0x2c] = [esi+0x24]`), and the prologues of `sc3_resdev_post_state_change` 0x10029a38 and
`sc3_inddev_post_state_change` 0x100191fe -> caves that `return 0` when the flags argument has bit 2 (abandon). The
shipped SIMRCI has the **on** bytes on disk. `DemandRuntime.c` (Regular, inside `SC3KUNativeStyleOptions.dll`) and
`SC3KUSuperDemand.dll` (Nano) write on / off bytes from `Apps/SuperDemand.ini` (shipped `Enabled=0`). Nano's checkbox
hooks SIMUI+0x5bb2e and chains only when the owner is `sc3resize.dll` (`NanoDemandOnly.c:142-153`).
(b) Our sc3simrun SANDBOX / GENTLE patch the 7 CALL sites into those two functions and check that each call still
targets 0x10029a38 / 0x100191fe (`re/harness/src/sc3simrun.c:1309-1317`). His jmp is inside the callee, so both arm
and our counters still count, but while his bytes are on, every abandonment is refused regardless of our SANDBOX
setting and of the player's choice on our mods page. If his toggle DLL is missing or refuses (it checks SIMRCI
TimeDateStamp 0x38FD559F / size 0x60000, `DemandRuntime.c:63-66`), abandonment stays off for good. Multiplayer: two
peers with different SIMRCI bytes diverge (our lockstep pins the sim, memory project-e1-determinism); our session
hash does not cover game DLL bytes today. Not measured (section 9).
(c) **BASE** + **LEAVE**: keep his feature, but (1) ask him to ship the stock SIMRCI bytes at those 3 sites and let his
DLL patch them only when on, and (2) on our side, have SANDBOX log `ABANDON> post_state_change prologue is not stock
(<bytes>): another mod blocks abandonment` so a bug report shows it. Our mp session should refuse or warn when the two
peers' SIMRCI hashes differ.

### 3.5 Plymouth Arcology

(a) SIMADV byte patch, same in 11-09 and 12-03 (E92E8596): `.text` VirtualSize +0x17, `jmp` at 0x1000A810 into a
23-byte cave that adds type 10116 to the City Planner reward-unlock chain in `FUN_1000A324`. Advisors.ixf gains one
portrait record (0xFF16 = 65302, used by petition `0x000000FB=65302,3`). Agent type 10116, reward row
`10116=Plymouth Arcology;150000;2050;251;0` (`standalone_map.md` section 5, `v1203_features_map.md` section 4).
(b) Our NEWREWARD replaces SIMADV 0x1000a7fa..0x1000a7ff after checking 12 bytes at 0xa7fa..0xa805
(`re/harness/src/sc3resize_civic.c:947,969-990`). His jmp is at 0xa810: same function, 11 bytes past our checked
range, no byte overlap, so both install. Whether the combined path unlocks Plymouth and our bldimport rewards in one
city is **not measured**. Our `-Check` reports SIMADV as "differs" (3.1). The ENGLISH petitioner IXFs he ships whole
contain 0xC6, 0xFB and Civic Deals' 0xD9 / 0xDA but **not our 0xDB** (Apache petition, `re/tools/community_bundle.py:100`),
and they replace whatever `community_patch.ps1` wrote, including the Spanish text players have in that folder.
(c) **BASE**: ask him to add his 0xC6 / 0xFB records to the player's IXF (append, like `community_patch.ps1` does)
instead of replacing it. **LEAVE** the reward itself with him. Petition and agent ids go into the registry.

### 3.6 Hydro Dam / Open Gate

(a) Template DLL + `Hydro/*.c`; one span = one HydroDamSpan 12122 (capacity 5000) + RiverDamSupport 12123 sections;
226 occupant keys in groups 0x6C757AC1 / 0x6C757BD1; ships blocked with DirtBag BlockCell, water map rebuilt;
dam cells filtered from saves and re-blocked after load (`standalone_map.md` section 4). 12-03 DLL changed (price,
map-size refusal, a reference to `sc3undo.dll`) with no matching source change (`v1203_features_map.md` section 5).
(b) `re/tools/city_clone.py:57` treats power plants as 12101..12118, so a cloned city drops his 12122 dams; our
power-grid caps (memory project-gridcap-power-water-1024) count by layer, not by id (no id table found). Our
**forcebridge** stream builds bridges over land: his dam also places across water channels; no shared hook site found.
(c) **LEAVE**; small fix on our side: city_clone takes plant ids from CitySim `[AgentTypeHierarchy]` parent 12101
instead of a fixed range.

### 3.7 Regional civic chooser and building styles

(a) `SC3KUCivicControls.dll` (Regular) is an adaptation of our CIVSTYLE / CIVDLG (`sc3resize_civic.c:61-82`): same
+400000 / +1500000 / +2600000 instance offsets, same SIMGEOM factory pointer +0x2920c and call +0xb1a3 hooks, needs
`sc3nativebuildings.dll` to own SIMGEOM+0x7760 (`v1203_features_map.md` section 6). `SC3KUSelectedCivics.dll` adds
3 civic buildings {0x207edc0e, 0x6E435601, 1..3} and replaces the Police / Fire / Health submenu buttons with a
Win32 popup. Regular's `SC3KUNativeStyleOptions.dll` ships **per-style checkboxes with seven combinations**, saved as a
mask record with the city (strings `STYLEMASK|...`), with **no source in the ZIP** (section 8 there). Its published
source is a copy of our SPMIX block calling our exports `sc3netmod_stylepick_state` / `_pending_mix`.
(b) This is exactly what the **stylesets** stream builds this round (one checkbox per style at New City / City
Properties, saved per city). Two different save records for the same choice would make a city carry two masks.
Nano refuses his two selector DLLs as "Competing selector" (`K12/Source/Setup.ps1:160-164`), so in Nano ours is used.
(c) **BASE**: stylesets publishes its record id, format and an export (`sc3_styles_get_mask` / `_set_mask`), and we ask
him to read ours instead of writing his own record. Ask for the STYLEMASK source (his MIT scope covers it).

### 3.8 Weather, disasters, Apache, forest, terrain

(a) Fog / snow / storms are sprite actors; ground snow hooks SIMDIRT; Rain & Clouds re-requests the stock weather; 12-03
widens the map limit to 1024 with fixed sprite counts (9 fog banks, 36 snow emitters, 20 storm banks:
`standalone_map.md` section 3). Apache: his MinGW build, a different binary from our MSVC build of his source (same
file name `SC3KUApacheFlyover.dll`; sprites byte-identical). Forest Fill registers cheat `forestfill`, the same name
as Civic Deals (`grep -a` of both DLLs). Terrain replaces 4 palette files: his 11-09 PALWATER has 221 of 256 rows with a
channel under 16 (stock: 104), which is the colour-wrap condition found in `re/analysis/COMMUNITY_MODS.md` (stcompat).
(b) Collisions: our WEATHER switch and his Weather submenu both drive the stock weather; our FORESTTOOL button appears
only when `SC3KCivicDeals.dll` is loaded (`sc3resize_foresttool.c:166`), which 12-03 no longer ships, so the button is
gone in his editions although his Forest Fill answers the same cheat. Two DLLs registering `forestfill`: which handler
the cheat manager takes is load order (it takes the first prefix match, memory project-community-mods), not measured.
His disasters component re-points the three advisor text containers to `Res\Text\SC3KU_Hurricane_*.IXF`: those are
the stock ENGLISH files plus 3 / 1 / 1 records, so **every language shows English advisor headings, messages and
tickers**, and our owner's Spanish install loses its Spanish advisor text (measured: 212 shared records, all English,
vs `stage/release/Apps/Res/Text/ENGLISH` which holds Spanish here).
(c) **PORT** small: FORESTTOOL accepts `SC3KUForestFill.dll` as well as Civic Deals. **BASE**: for the hurricane texts
he can ship a per-language container with only his 3 records under a new DBSegment key (the way our netpack `texts`
works, `NETPACK.md:37`) instead of re-pointing the stock key. **LEAVE** the rest.

### 3.9 Combined-edition split of sc3resize (11-09; still in 12-03 Regular)

(a) / (b) His DLLs byte-check the same sites as our sc3resize, so with both present the first to load wins and the
other refuses (`combined_src_map.md` item 3). Two places where both can end up active: STARTRES (we patch GZGraphicD
0x10ed1 inline, he swaps slots 0x1edbc / 0x1ef98 that point to it) and REPAINT8 (we patch SIMSPR 0xb4b3, he swaps slot
0x62658). In 12-03 Nano his sc3saltwater, sc3renderbounds, sc3tripds, sc3language, sc3rcibars sit next to our full
sc3resize, which already has SALTFIX, REPAINT8, TRIPCELLS, LANGSEL, RCIBARS: double-install territory, decided by load
order in his loader. Not measured.
(c) **BASE**: the stable export list (3.11) gives him one place to ask "is feature X already on" instead of a second
copy. Ask him to drop the five duplicates from Nano.

### 3.10 Stability guards

`rc_release` = our RCZERO (`re/harness/src/sc3perf.c:2206-2247`). sc3rcicleanup: 4 of 5 parts = our VALVESHUT
(`sc3perf.c:2367-2516`). The fifth, a detach-before-callback drain at SIMRCI 0x2ed17 (`cleanup_detached.inc`), we do
not have. **PORT** candidate only with a symptom: none of his notes ties it to a crash (memory project-sc3ku-fork).

### 3.11 Ids: registry

Every id he uses, checked against ours (stock CitySim from `Apps/Sys/SYS.PAK` 172C02D9; ours from source and packs):

| kind | his | ours | stock nearest | clash |
|---|---|---|---|---|
| agent types | 10116, 12122-12123, 12230 (monorail station), 14317-14322, 14340-14341, 14781-14782, 14801-14805, 14960-14963, 14980, 15010-15075 | 18111-18195 (`sc3mods.c:266`), `bldimport<N>` reward types | 10120, 12118, 14316/14325, 15000 | none |
| network piece / variant ids | 45000-54103 (Estate / farm, Nano), 60000-60045 (+60088-60090 art / station) | 20400-30403, 36100-36121 (ledger packs) | stock pieces under 20000 | none, but 965 of his are copies of ours |
| petitions | 0xC6, 0xFB | 0xD9-0xDB (community), 0x4C4D5000-05 (landmark_petitions) | stock ends at 0xFA | none |
| AUDIO.INI | 504-511, [sparse] 0x139 | none (we only read AUDIO.INI) | | none |
| menu items | 0x1000660D.., 0x10006701.., 0x10005013/15, 0x10004103/04, 0x10004011-13, 0x10007401-03, 0x10007411-13, 0x57450010, 0x4C4649xx.. | ours via netpack `ini` | | none found, but both edit 0x10004001 (Roads) and Rail 0xD1004100 menu rows |
| occupant groups | 0x6C7578xx, 0x6C757AC1/BD1, 0x7766xxxx, 0x7751xxxx, 0x50594131-33, 0x6E43xxxx, 0x6E45xxxx, 0x4D52xxxx | 0x4E3D00xx (netpack), 0xB1D10001 (bldimport) | | none |

Nobody owns this list today. **BASE**: `re/analysis/ID_REGISTRY.md` (ours and his, by kind), and `netpack.py validate`
refuses a package id that another installed package or the registry claims (it already refuses ids of other installed
packages, `NETPACK.md:34`).

## 4. What changed from 11-09 to 12-03

New: monorail, Estate / farm roads, agri (bundled), Super Demand, regional civic chooser + Selected civics, per-style
checkboxes (Regular), blimps / birds (credits GTA Mode, Denis Shiryaev), tree choices, Grand Marina, Floating
Fountain, World Financial Center, Space Needle, European Plaza / Pocket Park, City Grass, Grand Dock, Lake Spray.
Changed: weather / disasters DLLs (map limit 256 -> 1024), Apache rebuilt (773,032 -> 479,232 B), parks and
waterfront DLLs and IXFs, hydro DLL, Forest Fill, 3 palette files, `00000005_Roads.DAT`. Unchanged: SIMADV patch,
Advisors.ixf, every 11-09 SYS.PAK row. Gone: the 11-09 loose TilingRules / CSATTRIB / Roads_2 copies and the
row-level SYS.PAK installer (12-03 ships whole files and refuses any unknown hash: "Existing files need review;
nothing changed", `Setup.ps1:134,178`).

## 5. Licences

| part | terms | source |
|---|---|---|
| his installer / integration code, docs | MIT 2026, no named holder, with a SCOPE clause excluding game data and third-party parts | `K12/LICENSE.txt` |
| our code inside his packages (12-02b mod DLLs and sources, `sc3mods_patch.ps1`, CivicControls / BuildingStyles / NanoDemandOnly adaptations) | our MIT, `LICENSE.nano` / `Licenses/NanoFives-MIT.txt` = our `LICENSE` byte for byte; no header of ours removed (our files have none) | `combined_src_map.md` item 7 |
| Super Demand patch data | MIT, Enrique Benitez (apatuka) | `K12/Source/License.AlwaysFullRCI.txt` |
| blimp / ambient parts | MIT, Denis Shiryaev (GTA Mode) | `K12/Source/BlimpControls/LICENSE-GTA-Mode.txt` |
| Moonrail, RegularRoads, NanoTrees, StationFix `nano-native-keys`, LargeFire / Hurricane / Summer / WeatherMenu / Tornado / ForestFill sources | no licence file or header (only the package-level `LICENSE.txt` scope) | `v1203_features_map.md` section 12, `standalone_map.md` section 9 |
| Agricultural Zone, Ambient Sound Fix (Neil_Fairbanks) | README + script, no licence text | `K12/Source/ThirdParty/` |
| SDK | LGPL 2.1+ (Nelson Gomez, Nicholas Hayes) | `K12/Licenses/SC3K-SDK-LGPL-2.1.txt` |
| DDrawCompat 0.7.2 | its licence (0BSD-style) | `K12/Licenses/DDrawCompat.txt` |
| Zig toolchain | MIT (Expat) | `K12/Licenses/Zig-LICENSE.txt` |
| terrain palettes (Classic Natural World) | legal notice, no grant | `Source/Legacy/Terrain/LEGAL-NOTICE.txt` |
| game-derived art and data (road DAT, palettes, patched game DLLs, SYS.PAK, overlay) | no rights granted | `K12/LICENSE.txt` SCOPE, `CREDITS.txt` |

**Our own gap:** our `LICENSE` scope paragraph (`LICENSE:25-29`) names `re/tools/`, `re/scripts/`, `re/analysis/` and
the trackers, **not `re/harness/src/`** (110 tracked files: the mod sources he copies and adapts). The intent is MIT
(he and we both treat it so), but the text does not say it. Owner call (section 9).

Redistribution: **no decision here.** Porting any of his code into our pack needs the owner's go and the author's
consent per feature; his game-derived art (road DAT, palettes, monorail DATs from stock rail frames) is the same class
as our own road data exception (memory project-sc3kre-publish-policy) and is the owner's call.

## 6. Ranking (player value x cost)

| # | item | kind | player value | cost | why this rank |
|---|---|---|---|---|---|
| 1 | `sc3mods.ini [extra]` load list + `sc3mods_loading` documented + `-Check` knows SC3KU files | BASE | high: Nano players stop losing monorail / helpers on each of our updates, and our check stops reporting his files as broken | small (loader + patch script) | removes the reason he replaces our loader |
| 2 | Netpack contract for third-party packages: player-side overlay merge (PowerShell) from stock + every package in `mods\netmod\packs\`, his roads and monorail as packages | BASE | high: both road sets in one game, no overlay war, no crash risk on update | large (merge without Python, art build, refusal rules) | fixes the biggest collision (3.2); needs his agreement on the format |
| 3 | Id registry (`ID_REGISTRY.md`) + netpack validate against it | BASE | medium (prevents the next clash) | small | cheap, and step 2 needs it |
| 4 | Super Demand on-disk bytes: ask him to ship stock bytes, our SANDBOX logs foreign prologues, mp session compares SIMRCI hashes | BASE | medium: players who never turned Super Demand on currently have no abandonment at all | small on our side | real behaviour change hidden from players |
| 5 | Style mask: stylesets publishes record + export, he reads it | BASE | medium | small, inside the stylesets stream | avoids two save records for one choice |
| 6 | Hurricane advisor texts per language (his side), petitioner IXFs appended not replaced (his side) | BASE (his change) | medium for non-English players | his | one-line ask each |
| 7 | Chain contracts with this round's streams: forcetunnel (SIMNTWRK 0x1c102), roadmenu (Roads button 0x10004001) | BASE | medium | small if agreed now | cheaper before both ship |
| 8 | FORESTTOOL also accepts `SC3KUForestFill.dll`; city_clone power plants by hierarchy | PORT small | low | tiny | |
| 9 | rcicleanup detach drain (SIMRCI 0x2ed17) | PORT | unknown (no symptom) | medium | only with a crash that needs it |
| 10 | Duplicated helper DLLs in Nano (sc3saltwater etc.) | LEAVE + ask | low | his | |

## 7. First three concrete steps

1. **Loader contract (rank 1).** In `re/harness/src/sc3mods.c`, read `sc3mods.ini [extra]` (`name=1` lines, loaded
   after `k_default_list`, each logged, same `sc3mods_loading()` gate, refuse names that are already in the list).
   Add his 12-03 file names and hashes to `sc3mods_patch.ps1 -Check` as "SC3KU Enhancement Collection, expected". One
   small stream next round, no game behaviour change for players without his package.
2. **Measure the three open collisions in one dev tree** (`dev\sc3kuint`, needs the owner's go to install his
   12-03 Nano edition there, section 9): (a) Super Demand off in his ini, our SANDBOX off: is abandonment possible
   (`SC3SIMRUN_ABANDON_LOG=1`)? (b) "Lay Moonrail" held, draw one of our avenue crossings over rail: what id lands?
   (c) install our 12-06 zip over his Nano edition, load a city with Estate roads and monorail: load, crash, or missing
   art? The answers decide how urgent rank 2 is.
3. **Write `re/analysis/ID_REGISTRY.md` and the netpack third-party draft** (rank 3 and the format half of rank 2):
   the table in 3.11, the package layout he would ship (manifest keys he needs: `variants` with `base` and `art`,
   `ini`, `texts`, a `tables` passthrough for his extra table files), and the merge rules. Send the draft with the note
   below so he can say yes or no before we build the merge.

## 8. Draft note to thronekidd (plain English, the owner sends it)

> Hi, I went through the 11-09 and 12-03 packages. Thanks for the credit and for keeping the MIT notice intact.
>
> Your Nano edition installs our 12-02b DLLs unchanged, and your monorail and Estate / farm roads already use our
> netmod table format. That works, but right now we overwrite each other. Your installer replaces our sc3mods.dll and
> rebuilds the netmod overlay, and our next update puts ours back, so a player loses the monorail list or the road art
> depending on who installed last.
>
> Here is what I'd like to do on my side, if it suits you:
>
> 1. sc3mods.ini gets an [extra] section. Any DLL listed there loads after ours with the same sc3mods_loading() gate,
>    so you no longer need your own sc3mods.dll.
> 2. Third-party netpack packages. You ship your roads and monorail as packages in mods\netmod\packs, and the overlay
>    is rebuilt from stock plus every installed package, yours and mine. I'll send the format before building it.
> 3. A shared id list. Yours: agent types 10116, 12122-12123, 12230, 14317-15075, pieces 45000-54103 and 60000-60090,
>    petitions 0xC6 and 0xFB. Mine: pieces 20400-30403 and 36100-36121, agent types 18111-18195, petitions 0xD9-0xDB.
>    No clash today, and I'd like to keep it that way.
>
> Four things I found that you may want to change:
>
> - The 12-03 SIMRCI.DLL ships with the Super Demand bytes already on. Without SC3KUSuperDemand.dll (or when it
>   refuses), abandonment is off for good, whatever SuperDemand.ini says. Shipping the stock bytes and letting the DLL
>   patch them would fix that.
> - The hurricane rows point the three advisor text containers (0x825ADC5A, 0x225ADC6B, 0xC25B11C3) at English-only
>   files, so every language shows English advisor text. A separate container with only your three records, under a new
>   DBSegments key, keeps the player's language.
> - Your ENGLISH petitioner IXFs replace the whole file. That drops record 0xDB (the Apache petition our community
>   patch adds) and any translated text in that folder. Appending your 0xC6 and 0xFB records would keep both.
> - The agricultural zone still charges $0 when you zone (PlaceZone's price switch at SIMRCI 0x10035fc8 has no zone 12
>   case, only CanZone's does). I've told Neil_Fairbanks the same.
>
> Two questions. Could you publish the source of SC3KUNativeStyleOptions.dll (the style checkboxes)? We are adding
> per-style checkboxes this month and I'd rather we use one saved record than two. And is it fine if our check script
> lists your files as expected instead of unknown?

(Checked against VOICE.md rules: no em-dashes, semicolons, emoji, ellipsis or intensifiers; figures are the measured
ones above.)

## 9. Blocked on / owner calls / asks of other streams

Owner calls:
1. Install his 12-03 Nano edition into `dev\sc3kuint\tree` for step 2 (his installer elevates and writes SC3U.exe,
   game DLLs and our overlay: only in that dev tree, never MAIN or stage).
2. Our `LICENSE` scope: add `re/harness/src/` (the mod sources) to the MIT paragraph, or state they are not covered.
3. Whether to send the note in section 8, and whether to offer the netpack contract (rank 2) at all.
4. Any porting of his code or art into our pack (none proposed except FORESTTOOL accepting his DLL name, which copies
   nothing of his).

Not determinable without a game run (all for step 2): abandonment with his SIMRCI and his toggle off; put-piece detour
vs our 24 direct calls; our update over his overlay with his ids in a city; Plymouth + our NEWREWARD in one city; which
`forestfill` handler wins; STARTRES / REPAINT8 double install; his five duplicate helper DLLs beside our sc3resize.

Not determinable from his ZIP: source of `SC3KUNativeStyleOptions.dll` (STYLEMASK record id and hooks), the source
of the 12-03 hydro DLL change, contents of his overlay TrBlkAtt / OccupantAttribs / BUILDFAM.

Asks of other streams (sent through the orchestrator):
- **forcetunnel:** his `MoonRailNative.dll` detours SIMNTWRK+0x1c102 (tunnel builder, returns "no tunnel" for
  monorail); chain to whatever owns it.
- **roadmenu:** his `SC3KUEstateRoads.dll` turns Roads 0x10004001 into `PMSG,0x6E455005` (Win32 Standard / Estate /
  Farm popup) and rewrites cells after each drag through SIMNTWRK+0x8919.
- **stylesets:** his Regular `SC3KUNativeStyleOptions.dll` already ships per-style checkboxes (7 combinations) and a
  STYLEMASK save record; publish our record id and an export.
- **menubtn:** nothing of his touches the main menu in 11-09 or 12-03 (no MAIN.IXF or main-menu UI file in either 12-03 manifest or the 11-09 one; Nano ships our own `menu_bg.bmp` unchanged).
