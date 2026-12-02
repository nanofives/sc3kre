# lmbuff RESULTS: landmark buffs, milestone 1 probes (round 2026-12-01b)

Analysis and proposal: `re/analysis/LANDMARK_BUFFS.md`. This file holds what was run.

## 1. Probe: per-type rows on a landmark, in game

| item | value |
|---|---|
| tree | `dev\lmbuff\tree` (stage\release base, all mods from main 252abe69) |
| city | Madison, WI (shipped). Melbourne Cricket Ground: key `{0x207EDC0E, 0x57E, 9580}`, type 18002 (the only stock landmark of that type), 5x5 at (137, 130), read from the save with `re/tools/occupant_layer.py` |
| rows (run B) | `re/tools/lmbuff_rows.py --type 18002 --set quigley`: `SC3LandValue` `18002=100:R,100:C,100:I,100:A`, `SC3Aura` `18002=30,30`, `SC3Crime` `18002=40,-80`, `SC3Pollution` `18002=-6000:30,-5000:25,0` (Quigley Castle's stock rows), `SC3ValveLayer` `18002=3001:2000:0+5000:0:20`; written into the tree's overlay SYS.PAK with netpack's `apply_ini` (link broken first, original kept and restored after) |
| run | `re/tools/dataview_lab.py` (posted input only): unpause (P), speed 4, 7 x 12 s, then the 10 Ver datos maps; `re/tools/lmbuff_valve_probe.py` (Frida, Interceptor reads only) attached 70 s after the speed key |
| runs | `MAIN\verify\lmbuff\runs\A_stock`, `B_quigley` (frames, logs, `*_valves.json`) |

### Valves (Frida, 14 month ends each)

| | A stock | B rows |
|---|---|---|
| passes of `0x1002f5af` for type 18002 | 0 | 14 |
| adds per pass | | `supply 3001 +50000`, `demand 3001 0`, `supply 5000 0`, `demand 5000 +500` (= row x 25 cells) |
| valve 3001 supply | 739,500 | 789,500 |
| valve 3000 cap / bar | 21 / 1580 | 19 / 1620 |
| valve 5000 demand, median | 26,183 | 26,409 |
| valve 5000 bar, range | 795..1444 | 1089..1780 |

### Maps (frame diff of A and B, pixels differing by more than 24 grey levels inside the map)

| view | changed px | where |
|---|---:|---|
| aura | 1,735 | around the stadium |
| land value | 428 | on the stadium |
| crime | 41 | scattered |
| pollution (air) | 67 | scattered |
| energy (control, no row) | 47 | scattered: growth between the two runs |

Pictures: `MAIN\verify\lmbuff\owner_shots\01_ab_views_madison_mcg.png` (the four views, A above, B below),
`02_ab_diff.png` (B with the changed pixels in red).

Reading: the valve, aura and land value rows reach a landmark type through the stock loaders and stamps. Crime and
pollution stay at the noise of the control view because Madison's maps already show low crime and clean air around the
stadium. They are static only here.

## 2. Offline: volume classes for the 108

`py -3.12 re/tools/lmvolume.py --game dev\lmbuff\tree --dat LandmarkPack1_qfs.dat --dat LandmarkPack2_qfs.dat --csv
lmvol108.csv` (the packs converted with `sc3plugin.py convert` from `stage\st_packs\maxis_addons_2000`). 103 stock and
Pack 2's two came out (pack 1's three did not: they are added from `verify/lmselect/RESULTS.md`). Then
`py -3.12 re/tools/lmbuff_classify.py lmvol108.csv`: 108 rows, class totals 5 / 17 / 34 / 32 / 20, equal to lmselect's.

## 3. Milestone 1 limits (resolved in the build)

- The stock game on a save with buffs: section 9.
- Crime and pollution did not show in Madison because the layers kept their saved maps (LANDMARK_BUFFS.md 6.1.2), not
  because the city was clean: sections 6 and 7.

# Build (owner picks 2026-12-01: all as recommended)

Tree `dev\lmbuff\tree` with the netpack package `landmark_buffs` installed the release way (stage source ledger and
packs copied in, `netpack.py install`: 165 overlay files, the 150 rows read back from the overlay SYS.PAK: land value
45, aura 40, crime 20, pollution 5, valves 40). sc3mods.dll and sc3resize.dll built from `dev\lmbuff\wt`. Harness
claimed for every game run, every game stopped by its own PID. Lab runner `re/tools/lmbuff_lab.sh` (dataview_lab.py +
the valve probe), probes `re/tools/lmbuff_*_probe.py`. Runs in `MAIN\verify\lmbuff\runs\` (gitignored).

## 4. Retype

| check | result |
|---|---|
| loader | `[+] landmark buff types: 45 declared [AgentTypes]` and `[AgentTypeHierarchy]` (sc3mods.log), every start |
| sc3resize | `LMBUFF> attrib cache settled at 3349 exemplars: retype now, before the first city`, about 2.4 s after start |
| landmarks | `103 landmark(s) retyped (worship 19, government 13, culture 13, tower 7, business 19, palace 9, monument 17, square 3, venue 3; class 1..5: 5/16/31/32/19)`: the stock 103 (the Maxis packs are not in this tree) |
| summary vector | `cache summary vector at cache+0x28: 103 entries retyped` |
| agent types the sim runs (Madison, `lmbuff_agent_probe.py`) | before the attrib +0x30 fix: 18002 / 18030 / 18036 / 18043 (stock). After: 18123 / 18133 / 18134 / 18193 |

## 5. Valves per category (Frida, `lmbuff_valve_probe.py --type 18111:18195`, about 12 game months each)

Each monthly pass, from the game's own AddToSupply / AddToDemand, row x footprint:

| city | type | landmark (lot) | adds a month |
|---|---|---|---|
| Madison | 18133 culture 3 | Adler Planetarium (5x5) | 3001 +37,500 |
| Madison | 18134 culture 4 | Lincoln Center (5x5) | 3001 +46,875 |
| Madison | 18193 venue 3 | Melbourne Cricket Ground (5x5) | 5000 demand +300, 3001 +25,000 |
| Seoul | 18113 worship 3 | Notre Dame (5x5) | 3001 +12,500 |
| Seoul | 18144 tower 4 | NamSam Tower (4x4) | 5001 +10,000, 5000 demand +160 |
| Seoul | 18155 business 5 | Bank Of China, Peachtree, Korea Life, WTC A | 5001 +37,500, 5000 demand +150 (5x5) |
| Seoul | 18162 palace 2 | konjungjon (4x4) | 3001 +12,000 |
| Seoul | 18173 monument 3 | Nam Dae moon (4x4) | 3001 +32,000 |
| Madrid | 18144 tower 4 | Pharos of Alexandria (5x5) | 5001 +15,625, 5000 demand +250 |
| Madrid | 18164 palace 4 | Palacio Real (5x5) | 3001 +31,250 |
| Madrid | 18173 monument 3 | Arc de Triomphe (3x3) | 3001 +18,000 |
| Madrid | 18182 square 2 | Trafalgar Square (5x5) | 5000 demand +75 |

Government has no valve row (by design). Madrid A (LMBUFF off) / B (on), medians over the run: 3001 supply 2,005,250 ->
2,067,000, 5001 supply 1,525,500 -> 1,541,125.

## 6. Crime (Frida, `lmbuff_stamp_probe.py --spawn`, the load-time replay)

The stamp's own map writes for each landmark; the amount is the low signed byte of the first delta:

| city | type | cells written | amount | row (class factor) |
|---|---|---:|---:|---|
| Seoul | 18162 palace 2 (4x4) | 1,936 = 44 x 44 | -11 | radius 20, -15 x 0.75 |
| Seoul | 18113 worship 3 (5x5) | 625 = 25 x 25 | -10 | radius 10, -10 |
| Seoul | 18124 government 4 (5x5) | 3,025 = 55 x 55 | -31 | radius 25, -25 x 1.25 |
| Madrid | 18164 palace 4 (5x5) | 2,025 = 45 x 45 | -19 | radius 20, -15 x 1.25 |
| Madrid | 18113 worship 3 | 625 | -10 | |

Categories with no crime row wrote no crime cell. Before the restamp patch (LANDMARK_BUFFS.md 6.1.2) the same probe saw
no landmark stamp at all.

## 7. Pollution (same probe)

Madrid, 18182 square 2 (Trafalgar Square, 5x5): air -15 at the first footprint cell (-20 x 0.75), 493 air cells written
(footprint and the radius 10 falloff). Only squares have a pollution row; the other landmarks wrote 0.

## 8. Maps, the Effect line, the switch

| check | result | picture |
|---|---|---|
| Seoul A (off) / B (on), views aura / crime / land value / pollution | changed px 1,199 / 3,513 / 1,136 / 890; land value and aura clusters at the landmarks, crime and pollution mixed with the growth between two runs (sections 6 and 7 are the measure for those) | owner_shots/06_seoul_ab.png |
| Madrid A / B | 795 / 3,824 / 3,937 / 252, land value around the landmarks | owner_shots/06_madrid_ab.png |
| Effect line, LMLOCK off, LMSEL on | "Efecto, tamaño 1 (50 %): más valor para viviendas y comercios cercanos, aire más limpio y algo de demanda comercial." (Place de la Concorde) | owner_shots/04 |
| LMLOCK on, Gigantes tab, class 5 rule `pop 900000` (test ini) | "Se desbloquea con 900.000 habitantes (hoy 155.390). Efecto (150 %): Torre." (first version appended the long line and overflowed the 4-line label) | owner_shots/05 |
| LMLOCK on, rule met | open rows show the long line, "Efecto, tamaño 5 (150 %): ..." (Torre Eiffel) | runs/B_madison_lock |
| `SC3RESIZE_LMBUFF=0` | log `LMBUFF> off`, no retype, no restamp patch, the sim runs the stock types, no valve pass for 18111..18195 (Madrid A) | |
| language tables | `sc3lang.py check`: 465 keys in all 7, 0 missing, 0 format mismatches | |

## 9. Save and reload (`tree\Cities\lmbuff_save.sc3`, a copy of Madison)

| step | result |
|---|---|
| loaded with LMBUFF on, saved (np_drive cmd 0x10009002) | file 538,963 -> 540,198 bytes; occupant records: (18123, 9619), (18134, 9508), (18133, 9561), (18193, 9580) |
| opened with LMBUFF off | loads, HUD up, landmarks simulated as 18002 / 18030 / 18036 / 18043 |
| opened with every mod off and nothing declared (`sc3winonly.dll` only, `SC3MODS_DECLARE=0`, `lmbuff_stockload_probe.py`) | the four records created from their keys (SIMGEOM 0x10003731 = 1), City Planner occupant-inserted 23,240 calls, no fault, running after 60 s |
| opened with LMBUFF on again | simulated as 18123 / 18133 / 18134 / 18193 |

## 10. Placing from the window, bulldozing, the mods page, English (orchestrator round 2)

Driver `re/tools/lmbuff_place.py` (posted clicks on the landmark window's tab, row and OK, then the game's own camera call
from `netmod/rb_lab.py` and a posted click on the view centre; the stock building tool does the rest). Fresh copy of
Madison `tree\Cities\lmbuff_place.sc3`, client 800x600. The band lmsmoke used (around (42..64, 9..30)) is covered with
trees, which the tool clears.

### 10.1 One landmark per category, placed from the window (`runs\P_place`)

| category | landmark (tab, row) | RELOCATE log: placed at, price | saved type |
|---|---|---|---|
| square | Place de la Concorde (Small, 0) | (50, 13), 30 | 18181 |
| palace | Schloss Schoenbrunn (Medium, 0) | (56, 13), 25 | 18162 |
| venue | Grand Central Station (Giant, 3) | (50, 19), 30 | 18195 |
| business | Bank of China (Giant, 4) | (56, 19), 30 | 18155 |
| culture | Palace of Fine Arts (Medium, 9) | (44, 26), 10 | 18132 |
| government | Kokkai (Small, 3) | (52, 26), 15 | bulldozed (below) |
| tower | Coit Tower (Medium, 2) | (55, 26), 0 | 18142 |
| monument | Washington Monument (Small, 2) | (58, 26), 10 | 18171 |
| worship | Daibutu (Small, 1) | (62, 26), 10 | 18111 |

- **Price:** what the tool charged is the clearing of the ground under the lot (Coit Tower on clear ground: 0). The buff
  types have no `[BuildingPlacementCosts]` row, the same as 18000..18045, so the landmark itself stays free as in stock.
- **Effect line:** each row picked showed its line in the window before OK (`owner_shots/07_placement_picks.png`, all 9).
  Placed rows show greyed in the list afterwards.
- **Stamps at placement** (`lmbuff_stamp_probe.py` attached from the second placement on, mode 0 = insert): venue class 5
  crime +15 over 37 x 37 cells; government class 1 crime -13 over 53 x 53; palace class 2 crime -11 over 1,710 cells
  (45 wide, clipped at the map edge z = 0); worship class 1 crime -5 over 23 x 23; the others no crime row; pollution rows
  only on squares (Concorde was placed before the probe attached).
- **Bulldoze:** Kokkai with the Demolish tool (menu command 0x1000400A, posted click). The probe logged its crime stamp in
  mode 1 over the same 2,809 cells with the opposite delta, so the cells went back to their earlier values; Kokkai is gone
  from the occupant list (`place_direct.py dump`, 23,212 occupants).
- **Save / reload:** saved with the Save command, the record holds the 8 left with the types in the table. Reloaded with
  LMBUFF on: the sim runs all 12 landmarks (8 placed + Madison's 4) as buff types (18111, 18123, 18132, 18133, 18134,
  18142, 18155, 18162, 18171, 18181, 18193, 18195). Reloaded with every mod off and nothing declared
  (`lmbuff_stockload_probe.py`): City Planner occupant-inserted 23,212 calls, no fault, running after 60 s.
- Pictures: `owner_shots/07_placement_picks.png`, `08_placed_group.png` (the placed group, zoom 2).

### 10.2 The mods page (`runs\M_es`, `runs\M_en`)

Preferences > Mod options > "Activar mods..." / "Turn mods and features on or off", 800x600. Spanish and English: the new
row "Destacados: efectos" / "Landmarks: effects" is the last of the left column under "Simulación y edificios" /
"Simulation and buildings", ticked (on by default); the ten mods rows at 13 px, both columns and the three note lines and
"Recalcular agua salada" / "Recalculate salt water" clear of each other and of "Volver" / "Back". Nothing clipped.
Pictures `owner_shots/10_modspage_es.png`, `10_modspage_en.png`.

### 10.3 The Effect line in English (`SC3MODS_LANG=en`, the mods' own text; the game's names stay Spanish)

- Open row (Small tab, Place de la Concorde): "Effect, size 1 (50 %): homes and shops nearby gain value, cleaner air and
  some commercial demand."
- Locked row (Giant tab, test rule `class5=pop 900000`): "Unlocks at population 900.000 (now 148.844). Effect (150 %):
  Tower." The "900.000" with a dot is LMLOCK's number format in English, as before this round.
- Picture `owner_shots/09_effect_line_english.png`. The English tabs are narrower (Giant at dialog-local x 296), noted in
  the driver.

### 10.4 Still for the owner

The real unpatched stock exe on a city saved with LMBUFF (it runs fullscreen):
`MAIN\verify\lmbuff\runs\P_place\lmbuff_place_saved.sc3` (8 placed landmarks plus Madison's 4) or
`MAIN\verify\lmbuff\runs\lmbuff_save_after_S1.sc3`.

## 11. Importer and the building suite

`buff=<category>|none` per landmark (`bldimport.py` BUFF_CATEGORIES, `bldweb.js`, the panel's **Purpose** choice shown
when the selected cards are all landmarks, `landmarks --buff`). Written only when a landmark sets it, and its header line
only then, so installs without one write the same files as before. New golden case `lmbuff` (`golden_setup.py`): two
categories, `none`, one left to the default, one refused (`castle`), one with a milestone beside it.
`run_all.sh` with all six arguments, `SC4INSTALL`, `SC3PACK_PACKS`, `PROYECTOS_TEST_MEM_GB=6`, `PROYECTOS_TEST_HUB=off`,
test slot (`SUITE_CHANGED=1` ran every step because files outside its map changed): **44 of 44 steps passed**, wall 786 s,
golden.mjs 134 of 134 (case lmbuff: bldimport.dat, .pin and bldimport_landmarks.ini equal Python vs page, 60 frames).
Log `dev\lmbuff\work\suite_full.log`.
