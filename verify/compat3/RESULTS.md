# compat3: Agricultural Zone v1.0 (Simtropolis, Neil_Fairbanks) next to sc3mods

Round 2026-12-02 (Simtropolis feedback), stream compat3, Agricultural Zone only (owner 2026-12-02). Workspace
`dev\compat3` from main `2c0b763a` (sc3mods-2026-12-02). Their files are NOT in git, docs or any release.

## Verdict

**Compatible. Nothing of ours breaks, and nothing of theirs breaks.** Their installer applies cleanly on our build
(every byte it checks is stock in our tree), every mod arms next to it, and their zone zones, grows, saves and loads,
with mods on and with mods off. One gap on our side: ZONEDEMO / PLOPOVER ignored zone 12, so Agricultural farms
could not be zoned or plopped over like other zoned buildings. Fixed behind `SC3RESIZE_ZONE12=0`.
Two findings on their side, reported only: zoning Agricultural is free, and the LAN updater undoes their install.

## The zip (untrusted, verified)

`stage\compat3_dl\SC3U_AgriculturalZone_v1.0.zip`, 7534 bytes, SHA-256
`3B56BB9E01A4E2DE0DF2FB8B5C9831718870A0246673EB03A20BB5607F10B568` (matches). Unzipped to the new empty folder
`stage\compat3_dl\agri_unz\`. Four files, all read before anything ran:

| file | what it does |
|---|---|
| `README.txt` (2,664 B) | install/uninstall steps, feature list (zone at the top of the Industrial menu, counts as Light Industry, farms need power + road within 16, 6x6 minimum, lots 6..16 a side, abandon over 3000 pollution, Farmers Market boost) |
| `Install_AgriculturalZone.bat` (102 B) | `powershell -NoProfile -ExecutionPolicy Bypass -File AgriculturalZone.ps1 %*`, then `pause` |
| `Uninstall_AgriculturalZone.bat` (110 B) | the same with `-Uninstall` |
| `AgriculturalZone.ps1` (18,263 B) | the patcher. No network, no downloads, no `Invoke-Expression`, no registry. Finds `Apps\SIMRCI.DLL` (or asks for the path), refuses while any `SC3U` process runs, checks every byte first ("phase 1"), writes only if all files fit ("phase 2"), keeps `<file>.agrizone_backup` once. Uninstall copies the backups back after typing YES |

## What it changes (19 files, all under `Apps\`)

**DLLs: 47 byte patches, every one guarded by its original bytes** (file offsets mapped to VAs with the section
table, all DLLs at 0x10000000; tool `scratchpad\agri_map.py`):

| DLL | sites | where (VA, function from our export) |
|---|---|---|
| SIMRCI.DLL | 41 | 14 one-byte lot-size constants in `sc3_zonedev_place_lots_34` 0x100015ab..0x10001bdd (16 -> 12, 8 -> 4, 4 -> 3) and two `cmp/jle` -> `jmp cave` at 0x10001988 / 0x100019ab; `sc3_zonedev_factory_dispatch` 0x1000bd49; `sc3_inddev_evaluate_tile` 0x10018093 / 0x10018185 / 0x100181e3 / 0x100185da (`je` -> `jmp`) / 0x10018716; `sc3_inddev_develop_lot` 0x10018c71; `sc3_landvalue_compute_map` 0x1001e240 / 0x1001e31b (zone range 9..11 -> 9..12); `sc3_zonedev_tile_matches` 0x100333e6; 0x100353ac; `sc3_zonelayer_get_zone_color` 0x10035532; `sc3_zonelayer_can_zone` 0x10035666 (6x6 minimum) / 0x1003589e (price category); 12 code caves in the .text slack 0x1004a380..0x1004a59f; .data 0x10058160 (3 bytes, `64 64 00` -> `ff c0 80`, the zone colour); .text VirtualSize 0x49162 -> 0x495A0 (SizeOfImage and TimeDateStamp unchanged) |
| SIMUTIL.DLL | 5 | 0x1000ddbc and 0x1000de14 (`sub eax,0x320a` -> `jmp cave`), `sc3_tile_query_object` 0x10011046, caves 0x1001fad0 / 0x1001fb60; .text VirtualSize 0x1EACA -> 0x1EB80 |
| SIMECO.DLL | 1 | 0x10008681 in `sc3_pollution_update_tick`: `cmp eax,0x0b` -> `0x0c` (the zone 9..11 branch becomes 9..12). The landfill test next to it (`cmp byte [ebp-2],0x11`, zone 17) is untouched |

**Data:** `Sys\SYS.PAK` 13 line edits in 3 members (MenuItem.INI: new item 0x10003304 at the top of the Industrial
flyout; SC3ZoneLayer.ini: zone 12 developer + rules, and Light Industry's farm entry `9300,A,1,90,1` -> `9300,A,1,0,1` (no new farms on zone 9); SC3Tune.ini: the
0xa2c1eda3 tune line, PctChanceAg 60, the 4 Ag pollution limits 3000, FarmersMarketOrdEffect 40).
`Res\Dirt\PALETTE\PALBASIC.BMP` one palette row added (53 -> 54 rows, apricot 0x91 0xCC 0xFA).
`Res\Text\<7 languages>\SC3StringsGUI.IXF` and `SC3StringsQuery.IXF`: one string each ("Agricultural", ids 170 / 449).

## Our side, checked

| what | result | evidence |
|---|---|---|
| Their byte checks on our build | all 47 DLL sites read as original in our stage tree, so the installer applies (no "code differs") | `agri_map.py` before install: 47 `orig` |
| Overlap with our hook sites | none. Every SIMRCI/SIMUTIL/SIMECO address in `re/harness/src` checked within +-0x40 of each patch (`xref.py`, `xref2.py`); nearest: sc3simrun's abandonment post guard at 0x10018705 reads 0x100186ff..0x10018712, their patch starts at 0x10018716 | scratchpad `xref2.txt` |
| sc3landfill (SIMECO router 0x100094a2 copy, UpdateCell 0x10019de1, decay 0x1001a549, tick call scan 0x10008249..+0xb3b) | not touched by any patch; armed: `READY: independent=1 (router replaced ...), UpdateCell hook on`; it only reads zone 17 | `logs_run1/sc3landfill.log` |
| LVWRAP (0x1001d64c, a different function from their land value patches) | `LVWRAP: mode=1 ... armed=1` | `logs_run1/sc3simrun.log` |
| LOTGROW (9 rule bodies + TimeDateStamp/SizeOfImage + body hashes) | `9 of 9 rule slots armed`. Their lot code is `place_lots_34` (a fixed layout, not one of the 9) | same |
| CHURN (operands at 0x10018749 / 0x100187a2 / 0x100187cb) | `3 site(s) armed` | same |
| SANDBOX (16 sites incl. farm removals 0x100184fd / 0x100185f0 / 0x100186dc) | `16 of 16 sites armed`, 2 min at speed 4: 14 ind + 3 res abandonments blocked, no fault | `logs_run4_control/sc3simrun.log` |
| dataview, sc3perf LOTRECT, ZONEDEMO, netmod, bigcity, undo, autosave, overscroll | all READY / armed, no "differs" line from any mod on an agri-touched DLL | `logs_run1/*.log` |
| sc3mods_patch.ps1 | patches SC3U.exe only; agri never touches the exe: compatible in either order | static |
| SYS.PAK (shadowed by our netmod overlay) | OVMERGE: `MenuItem.INI taken from theirs`, `SC3Tune.ini taken from theirs`, `SC3ZoneLayer.ini taken from theirs`, 0 conflicts; our overlay changes none of those 3 members. PALBASIC.BMP and the string IXFs are not shadowed | `logs_run1/sc3netmod.log` |
| VEH lines (SC3U+0x84122, +0x6334, KERNEL32+0x1CA9E) | the same handled startup faults appear in `dev\rel1202b` (no agri) | grep over `dev\*\inst` |

## In game (dev tree, windowed, posted input + game calls only)

City: unlinked copy of Farmsville. Zone calls through `zonedemo_probe.py`, drags through `roadover_drive.py`.

| step | result | picture |
|---|---|---|
| CanZone type 12, 5x5 / 6x6; type 9, 5x5 | ok 0 / ok 1 ($240) / ok 1: their 6x6 minimum works with our mods | |
| PlaceZone type 12, x 88..99 z 86..99 | cells x 93..99 zoned 12 (x 88..92 refused by stock CanZone), apricot on the minimap | `00_loaded.png` |
| 3 min at speed 4 | a 6x13 farm grew on the zone-12 cells (x 94..99, z 86..98) | `01_agri_farm_mods_on.png` |
| save (sc3autosave) -> `AgriSaved.sc3` | 248,274 B | |
| load with all mods | zone 12 and the farm intact, same occupant map | `02_reload_mods_on.png` |
| load with mods off (`-Stock`, agri still installed) | zone 12 and the farm intact, ran 60 s at speed 4. The farm had been rebuilt as another farm within about 1 game year (stock anarchy: with mods on CHURN sets anarchy_ind 0) | `03_reload_mods_off.png` |

## What broke on our side, and the fix (ZONE12)

ZONEDEMO and PLOPOVER counted only zone bytes 1..11 as zoned buildings (`ro_zoned`, `zd_class`), and the zone-12
tool fell into the "airport / seaport / landfill: stock" branch. So the Agricultural tool could not zone over other
zoned buildings, R/C/I tools and DeZone could not take Agricultural farms, and PLOPOVER could not plop over them,
while all of that works for a farm on Light Industry (zone 9).

Fix in `re/harness/src/sc3resize.c` (one block before `ro_zoned`, switch `SC3RESIZE_ZONE12=0` = old behaviour):
zone 12 counts as zoned (1..12), has its own ZONEDEMO class 4, is priced at CanZone category 0 (their cave at
0x1004a3e0 jumps 12 to 0x10035907, the 1/5/9 case), and a zone-12 drag under 6 cells on either axis takes nothing,
so their 6x6 refusal (0x10035666 -> cave 0x1004a4b0 -> 0x10035916) stands. Stock SC3U has no zone 12
(SC3ZoneLayer.ini lists 1-3, 5-7, 9-11, 14, 15, 17), so without their mod this changes nothing.

| test (real zone tool, posted input) | result | picture |
|---|---|---|
| T1 Res Low over the Agricultural farm, x 94..99 z 90..92 | `ZONEDEMO> zone 1 over 18 zoned building(s) (18 removed), 18 cell(s): placed, zoning $180 + bulldozing $90; funds 56972 -> 56702`; cells now zone 1 | `11_T1_res_over_agri_preview.png`, `14_after_T1_T2.png` |
| T2 Agricultural 7x7 over the zone-9 farm, x 102..108 z 88..94 | `zone 12 over 45 zoned building(s) (45 removed), 49 cell(s): placed`; cells now zone 12 (a building that reached past the drag was taken whole, as for every class) | `12_T2_agri_over_ind_preview.png` |
| T3 Agricultural 5x5 over the zone-9 farm | refused, no ZONEDEMO line, zones unchanged | `13_T3_agri_5x5_preview.png` |
| control: T1 with `SC3RESIZE_ZONE12=0` | no ZONEDEMO line, farm untouched (the old behaviour) | `15_control_zone12off_res_over_agri.png` |

## Findings on their side (not ours, not changed)

1. **Zoning Agricultural costs nothing.** They added zone 12 to CanZone's price switch (0x1003589e) but not to
   PlaceZone's (tail of `sc3_zonelayer_place_zone` 0x1003591f: 0-3, 5-7, 9-11, 14, 15, 17, else 0)
   [CONFIRMED @ 0x1003591f]. Measured on the stock path in one game: PlaceZone type 9 on 6x6 charged $360
   (56422 -> 56062), type 12 on 6x6 charged $0 while CanZone quoted $360. The preview shows a price, nothing is
   withdrawn. The probe call went to the stock body (ZONEDEMO passes calls from outside the zone tool through) and
   no mod of ours patches PlaceZone, so this is their mod alone (static; not re-measured in a game without our mods).
2. **The LAN updater undoes their install.** `manifest.json` lists the full game tree, including the 19 files they
   patch, so `sc3_update.ps1` re-downloads them (their `.agrizone_backup` files stay). A city with zone 12 then loads
   without their mod, which their README warns against. GitHub zip players are not affected (the zip ships none of
   those files). Not changed: it is the LAN build's design.
3. Their installer refuses while any `SC3U` process runs on the PC (another session's game here). For this test their
   script was copied to the scratchpad with only that one line removed (`diff` = line 129) and pointed at the dev tree
   with `-GameDir`.

## Not done

- Uninstall test (their restore copies the backups back; the 3 DLLs and all 19 files were unlinked in the dev tree first).
- Modern Camera and Ambient Sound Fix: later, per the owner.
- Needs owner check: the Agricultural entry in the Industrial flyout, by hand (only reachable with a real cursor; the
  tool was selected by its menu command 0x10003304 here).
