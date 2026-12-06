# capacityhint RESULTS (2026-12-05)

Owner (hand test 12-05): "when placing a hospital show how many beds the city has and how many this one adds; same for
buildings with similar figures".

Build: `dev\capacityhint\inst\sc3resize.dll` from child/capacityhint (main d7098164 + this stream), loader from the same
tree, re-checked after merging main 494e8d33 (ghostfix) at fba5f3c0: same 16 figures. Berlin (and Roadless Paradise for the empty-city case), 1400x875 windowed, `SC3RESIZE_PLACEHINTS_LOG=1`. Driving:
posted input only (`re/tools/caphint_drive.py`: the tool is armed by the game's own building layer call vt+0x54 on the
game thread, then posted mouse moves, frame dumps). No real mouse, keyboard or foreground. Code and every RVA:
`re/harness/src/sc3resize_caphint.c` (header comment).

## What it does

While a building tool is previewing, the cost label gets one more group, always (no Shift): what the city has now, `+`
what this building adds, and the matching demand where the game keeps one. It is recomputed at every label post (every
mouse move), so it follows the city live (power demand moved 156.338 -> 156.798 between two moves in the log).
Display only. `SC3RESIZE_CAPHINT=0` turns it off.

## Building types -> figure -> source

| type (CitySim id, IsA) | label (es) | city now | this building adds |
|---|---|---|---|
| Hospital 13310 | `Camas: 39.000 + 1.500 (pacientes 49.945)` | beds res iface vt+0x60, patients vt+0x48 (city vt+0x17c, SIMRCI 0x1004c99c) | SIMRCI DAT_100573c4 = SC3Tune [Hospital] OptimalBedCount (ctor 0x10006416; funding never changes it, 0x10006c12) |
| School 13010 | `Plazas escolares: 123.000 + 3.000 (alumnos 155.379)` | vt+0x64 / vt+0x50 | DAT_10057474 [School] OptimalDeskCount (0x10009eed) |
| College 13873 | `Plazas universitarias: 45.000 + 7.500 (estudiantes 64.519)` | vt+0x68 / vt+0x58 | DAT_100572f4 [College] OptimalDeskCount (0x10004c2a) |
| Library 14130 | `Plazas de biblioteca: 0 + 41.000` | res +0x67c | DAT_1005741c [Library] PopServed (0x1000793d) |
| Museum 14140 | `Plazas de museo: 581.000 + 83.000` | res +0x680 | DAT_1005745c [Museum] PopServed (0x10008aae) |
| Police station 13130 | `Comisarías: 18 + 1` | building layer vt+0x60(13130) = SIMGEOM 0x10003d85 count map | 1 |
| Fire station 13002 | `Estaciones de bomberos: 19 + 1` | vt+0x60(13002) | 1 |
| Jail 13881 | `Plazas de cárcel: 3.600 + 300 (12 cárceles)` | count(13881) x the global (every jail is compared with it, SIMSERV 0x10003a56) | SIMSERV DAT_1002426c [Jail] InmateCapacity (0x1000357e) |
| Power plants 12101 (coal, oil, gas, ...) | `Energía: 195.168 + 6.000 (demanda 156.338)` | supply power base+0x70, demand pw vt+0x5c (city vt+0x150) | SIMUTIL map DAT_10028a00, exact type (0x1000453a fills it from SC3PowerLayer [PowerPlantCapacities], 0x100038b7 reads it) |
| Water pump / desalination / tower 12810 / 12830 / 12840 | `Agua: 183.681 + hasta 1.500 (entregada 132.271)` | plumbing int64 +0xb0 supply, +0xb8 delivered (city vt+0x154) | SIMUTIL DAT_10028574 / 78 / 70 via the game's getter 0x100100bb (SC3WaterLayer WaterPumpCapa 1500 / DesaltPlantCapa 5000 / WaterTowerCapa 600). "hasta": a pump's output also depends on its site |
| Water treatment 12820 | `Contaminación del agua el mes pasado: 35.745.158, tratada 1.169.162  \|  esta trata hasta 1.800.000 al mes` | po+0xe8 / +0xec (city vt+0x16c) | SIMUTIL DAT_100281e0 [WaterTreatment] OptimalPollutionCap 60000 x 30 (the pass spends the per-period cap x 30 a month) |
| Incinerator 12852 | `Basura el mes pasado: 787.297, quemada 0  \|  esta quema hasta 45.000 al mes` | the game's LastMonth getters: produced po+0x18c (SIMECO 0x100091a5), incinerated po+0x30c (0x100092c1) | SIMECO DAT_10020250 = [Incinerator] OptimalGarbageCap x 30, the game's per-type getter 0x10009396 |
| Waste to energy 12853 | `Basura ...: 787.297, a energía 0  \|  esta quema hasta 52.500 al mes  \|  Energía: 195.168 + 5.000 (...)` | converted to energy po+0x36c (0x10009308) + power as above | DAT_10020254 (x 30) + its power map row 5000 |
| Recycling center 12851 | `Basura el mes pasado: 775.528, reciclada 277.389  \|  este recicla el 45% de la de hasta 50.000 habitantes` | recycled po+0x2ac (0x1000927a) | SIMECO DAT_100201f4 OptimalPctReduction, DAT_100201f8 OptimalPopServed (0x1000302b) |

Cross-checks in the log (each line carries the building count of the type's tracked group): 26 hospitals x 1.500 =
39.000 beds, 41 schools x 3.000 = 123.000, 6 colleges x 7.500 = 45.000, 7 museums x 83.000 = 581.000, 12 jails x 300.

## Skipped, and why

- Landfill, airport, seaport: zones, not building tools. Airport / seaport capacity is already in the placehints zone
  hint (Shift).
- Universities and the other college-type rewards (13870..13874): which sim class the game builds for them was not read,
  so their places are not claimed.
- Parks, rewards, landmarks: no capacity figure. Stations: placehints already has the station hint.
- No "MW" or "t" units: the game's own text for these units was not found, so the numbers stand alone.

## The first building of a kind (the case that needed care)

The SIMRCI / SIMSERV / SIMECO / SIMUTIL per-building values are read from the INI by the FIRST constructor of that class
in the session. Until then the globals hold the DLL's built-in defaults (hospital 500 against the INI's 1500). So with
the guard clear the block runs that constructor once on its own scratch buffer, keeps the value, and puts every global
that constructor writes and the guard back. Measured on Roadless Paradise (no hospital, school, jail, treatment plant
or recycling center):

```
CAPHINT> primed SIMRCI.DLL ctor 0x10006416: value 1500 (100), globals restored; live now 0x100573C4 = 500, guard 0
CAPHINT> type 13310 kind 1 (0 buildings of group 13310): Beds: 0 + 1,500 (patients 0)
CAPHINT> primed SIMRCI.DLL ctor 0x10009EED: value 3000 (100), globals restored; live now 0x10057474 = 300, guard 0
CAPHINT> primed SIMSERV.DLL ctor 0x1000357E: value 300 (75), globals restored; live now 0x1002426C = 300, guard 0
CAPHINT> primed SIMUTIL.DLL ctor 0x10001082: value 60000 (840), globals restored; live now 0x100281E0 = 10000, guard 0
CAPHINT> primed SIMECO.DLL ctor 0x1000302B: value 45 (50000), globals restored; live now 0x100201F4 = 45, guard 0
```

Then a real hospital was placed (place_direct, cost 505): the game loaded the INI itself, SIMRCI 0x100573c4 = 1500,
guard 1 (read by Frida). So the sim sees exactly the stock sequence. Berlin had no library: same line for the library
(41000 shown, 60000 left in place).

## Pictures (`verify\capacityhint\owner_shots\`, 1400x875 JPEG)

- Spanish, Berlin: `es_<type>.jpg` for all 16 types (hospital, school, college, library, museum, police, fire, jail,
  coal, pump, tower, desal, treatment, incinerator, wte, recycling).
- English, Berlin (English-UK game text in the dev tree, `SC3MODS_LANG=en`): `en_<type>.jpg`, same 16.
- English, Roadless Paradise, no building of the kind yet: `en_empty_hospital.jpg` ("Beds: 0 + 1,500 (patients 0)"),
  `en_empty_treatment.jpg`.

The red footprints are the stock refusal (the hover point is over buildings), not part of this change.

## Notes

- Values are read at the moment of the post. Right at a month close the power layer's supply read 468 once (the layer
  recomputing) and the next move showed 195.168 again.
- Found on the way, not changed (other file): `sc3resize_graphs.c` `k_gn_garb` reads SIMECO base+0x388 (= po+0x36c) as
  "recycled". By the game's getters that ring is "converted to energy" (0x10009308); recycled is po+0x2ac = base+0x2c8
  (0x1000927a). In Berlin: recycled 277.389, converted 0.
- 7 language tables: `sc3lang.py check` 655 keys, 0 missing, 0 format mismatches in es, en, de, fr, it, nl, sv
  (de / fr / it / nl / sv written by this child, for review like the others).
- Needs owner check: the label with the real mouse, and with ghostfix / mpui3 merged (GHOSTPLACE's Q re-arm calls
  ph_repost with the new tool: the capacity group then comes back on the next mouse move).
