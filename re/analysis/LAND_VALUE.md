# Land value: per-building modifiers (`SC3LandValue.ini [AgentIDModifiers]`)

2026-11-02. Module `SIMRCI.DLL` (the land value layer, iOS `goLandValueLayer`). Question answered: do
plopped buildings (police, fire, schools, parks, landmarks...) raise land value, how far, and does
size matter. A per-building workbook (`sc3_building_effects.xlsx`, shared with the owner, not in git) was
generated from `re/data/syspak/*.ini` plus the shipped `Cities/*.sc3` saves (section 6).

## 1. Short answer

- Yes. Every agent type with a row in `[AgentIDModifiers]` (or an ancestor with one) changes land value.
- The row is a **percentage of the cell's base land value**, one signed value each for R, C, I and A.
- It is added **once per footprint cell**: a 3x3 building stamps 9x the row, a 5x5 one 25x.
- The reach comes only from smoothing: about 2 blocks of 4 cells (8 cells) around the building.
- The 45 real-world landmarks (types 18001..18045, parent 18000) have **no row and no ancestor row**:
  no land value effect.
- Only standing buildings count (occupancy state 1); rubble/defunct (state 8) does not.

## 2. Loading the table

`0x1001b54d` `sc3_landvalue_load_tuning` reads `\Sys\SC3LandValue.INI` and registers
`0x1001c532` as the `[AgentIDModifiers]` entry callback `[CONFIRMED @ 0x1001b54d]`.

`0x1001c532` `sc3_landvalue_parse_agent_modifier` `[CONFIRMED @ 0x1001c532]`:
- key = agent type id (the `CitySim.ini [AgentTypes]` id, also the save occupant record `+8`);
- value tokens `<n>:<class>`, class letter `R/C/I/A` (lower case accepted), `n` clamped to -127..127;
- result = 4 signed bytes R (+0), C (+1), I (+2), A (+3), stored in map `DAT_10058688` only if one is non-zero.

## 3. Applying a building: `0x1001d840` (iOS `occupantChanged`)

Called with `0` = add, `1` = subtract `[CONFIRMED @ 0x1001d840]`:

| Caller | When |
|---|---|
| `0x1001dae7` | `OccupantInserted`, slot 3 of `0x1004c5b4` = the layer's `cISC3CityChangeReceiver` at `layer+0x24` |
| `0x1001daf8` | `OccupantRemoved`, slot 4, same vtable (passes 1) |
| `0x1001d3f1` | full rebuild, for every occupant |

The receiver is registered by `0x1001d25c` (`SimulationBegin` shape): occupant manager from city `vt+0x11c`,
then manager `vt+0x28(layer+0x24)` `[CONFIRMED @ 0x1001d25c]`. Interface identity by slot arity, same rule as
`GZCOM_INTERFACE_CATALOGUE.md` (`OccupantInserted(uint32, cISC3Occupant*)`).

Steps inside `0x1001d840`:

1. **Gate.** If the occupant answers QI `0xe0faadc7` and its `vt+0x4c` is not 1, return without stamping.
   iOS: the test is `goBuilding +0x3c` (OccupancyState) `== 1`; `goBuildingLayer::PlaceBuilding` sets 1,
   `BecomeDefunctDueToAge` / `GetCorrespondingBuildingRubble` set 8 `[iOS-HINT]`. Same QI/`+0x4c` gate as the
   valve code (`PORTS_AIRPORTS.md`, `0x1002f5af`).
2. **Lookup.** Exact type id (`vt+0x88`) in `DAT_10058688`. If absent, walk the map and take the first row for which
   `IsAncestor(rowId, typeId)` is true, then cache that result (zeros included) under the type id. No agent type
   has two ancestor rows, so the walk order never matters. Identity of the call (2026-11-02, section 8):
   - the object is `layer+0x4c`, filled at init by `FUN_1003d02d` = `FUN_1003ceec()` (the app singleton) `vt+0x40`
     `[CONFIRMED @ 0x1001c854]`; `this` of the stamp is the layer base (`0x1001dae7` does `ecx -= 0x24`);
   - SDK `cISC3App` slot 16 (`+0x40`) = `GetAppAgentTypeTree`, slot 20 (`+0x50`) = `GetAppDataDirectory`, which
     is what every SIMRCI ini loader uses `+0x50` for;
   - `cISC3AgentTypeTree`: slots 11/12 are the `IsAncestor` overload pair; with the project's overload-reversal
     rule (`GZCOM_INTERFACE_CATALOGUE.md` 12a) `+0x24` = `IsAncestor(uint, uint)`, `+0x20` = `IsAncestor(uint,
     uint, uint&)`. The call pushes 2 arguments, matching `+0x24`;
   - argument order: other modules call the same slot as `(3000, type)`, `(5000, type)`, `(18000, type)`,
     `(12005, type)` (SIMRCI `0x1002f5af`, SIMGEOM `0x10008599`, SIMECO `0x100095e7`), so it is
     `IsAncestor(ancestor, descendant)`. The land value call passes `(rowId, typeId)`;
   - Linux `libSimInit.so` names the class `cSC3AgentTypeTree`, with `IsAncestor(uint,uint)`,
     `AddISARelationBetweenAgentTypes` and `cSC3App::AgentTypeTree()`;
   - the tree is built from `CitySim.ini [AgentTypeHierarchy]` (`SC3U.exe 0x0040cc08`);
   - the body, `SIMINIT.DLL`, vtable `0x1002f35c` (slot 3 = Init `0x10002eb1`, which registers the
     `sc3agenttype` / `sc3typehierarchy` commands): slot 9 `+0x24` `0x10002f3b` forwards to slot 8 `+0x20`
     `0x10002f56` = `IsAncestor(a, b, &dist)`. That one looks up a (b, a) cache at `this+0x1c`; otherwise it gets
     node A = `GetNode(a)` and node B = `GetNode(b)` (slot 7 `0x10002e88`) and walks B up through its parents
     (node `vt+0x28`), counting steps. Reaching A gives true, with dist = steps. a == b is true with dist 0
     `[CONFIRMED @ SIMINIT 0x10002f56]`.
   So a Small Park (14311, parent 14310) gets the 14310 Park row `[CONFIRMED]`.
3. **Stamp.** For every cell of the occupant's bounding rect (`vt+0xd0`), read-add-write the 4 values into
   `+0x50` = A, `+0x6c` = R, `+0x88` = C, `+0xa4` = I.

## 4. The modifier maps and smoothing

- The 4 maps are int16 cell maps (vtable `0x1004c6b4`) with shift 2 (ctor `0x1001b2b9`): **one value per 4x4
  cells**. Get/set `0x1001edc1` / `0x1001ee43` index `rows[x>>2][y>>2]` `[CONFIRMED]`. Every footprint cell adds
  its row again to the block it lies in, so the total stamped = row x cell count.
- `0x1001d3f1` (iOS `recalcModMaps`): zero the 4 maps, stamp every occupant, then **2 passes** that replace each
  block by the average of its 3x3 block neighbourhood (in bounds only, in place, C integer division)
  `[CONFIRMED @ 0x1001d3f1]`.
- It runs at `SimulationBegin` and from `0x1001d616` each time the 16-step block cursor of the compute wraps.
  Between rebuilds, a newly placed building's stamp sits unsmoothed in its blocks (inserted -> step 3 only).

## 5. The land value formula (`0x1001deca`)

Per 2x2 cells, per cell `[CONFIRMED @ 0x1001deca]`:

- modifier = map value clamped to -150..+150, times 0.01 (`DAT_1004b29c`);
- R map for zone types 1-3, C for 5-7 / 0xe / 0x16, I for 9-0xb / 0xf, A for everything else;
- base = the Res/Com/Ind city-centre curve value (from `0x1001d2fa`) by distance; non-R/C/I cells use base 1, so A
  is nearly invisible;
- value = base x (1 + modifier + pollution/crime/traffic terms + water and hill bonus + homeless ordinance), stored
  as 1..255.

Correction: the earlier `0x1001deca` tracker note called `+0x50..+0xa4` pollution/crime/traffic grids. They are the
four modifier maps.

## 6. Size, measured by replay

Replaying the stamp + two smoothing passes for the Park row (`R = +50`), interior map, values = percent of base R:

| Setup | Stamped | Peak | Note |
|---|---:|---:|---|
| 1x1 park | 50 | +3 | gone after 1 block |
| 3x3 park, one block | 450 | +38 | +15..33 one block out |
| 3x3 park, across 4 blocks | 450 | +32 | flatter |
| nine 1x1 parks, one per block | 450 | +24 | wider |

Shipped footprints (16 `Cities/*.sc3` saves, occupant record flags bits 0-11): Police Station 13130 3x3, Fire
Station 3x3, School 13010 3x3, Hospital 3x3, City College 3x3, University 5x5, Library 2x2, Museum 3x3, Small Park
1x1, Big Park 3x3, Ball Park 4x4, Playground 2x2, Fountain 1x1, Statue 1x1, Mayor's House 2x2, City Hall 3x3.

Every landmark record in those saves has type 18000..18044 (Big Ben, Notre Dame, Statue of Liberty...). None
resolves to a row.

Types with no row and no ancestor row include: SmallPoliceStation 13120 (parent 13001), FreeClinic 13320,
PostOffice 13008, HistoricBuilding 14160, Church 14910, Arcology 1001, Dam 12510, Parking 12260, clean industry
8700/8900/9100, Agriculture 9300, the holiday buildings 20000..20002. Only 13130 Police Station carries the police row.

## 7. Open

- `PostCityInit(mode, kind, path)` modes (corrected 2026-11-02, an earlier version of this line called mode 2 an
  SC2000 import):
  - **1 = the city came from a file.** SIMINIT `sc3_city_import_savefile` `0x10008bf8`; kind = the city
    definition's `GetFileType` (`0x10003d77`): 1 `.sc2` (IFF `FORM`/`SCDH`), 2 SCX (stub, never), 3 any name ending
    in `3` (`.sc3`), 4 `.SCT` (Cities/Terrains), 5 `.ST3` (starter towns), 6 `.snr` (scenarios). Types 3-6 go
    through city slot 5 `Init(cIGZDBSegment*)`, `.sc2` through slot 6 `Init(cISC2Importer*)`. All of them start
    the simulation.
  - **2 = brand-new city.** SIMINIT `0x1000bd2b` = `cSC3CmdNewCity::DoGameNew` (body matches the Linux symbol:
    `0xe` guard, `PostCityInit(2, 7, 0)`), after city slot 7 `Init(cISC3NewCityInfo&)`. Edit mode 2, no
    `StartCitySimulation` at that point. The simulation starts when the player accepts the terrain:
    SIMUI `0x100144f2` reacts to `0x624a8220` by creating the terrain-edit object (window id `0x72e85997`,
    created by `0x1005f44c` = Linux `cSC3WinProcTerrEdit::CreateTerrEditWin`); its button handler
    `0x100607ab` (= Linux `cSC3WinProcTerrEdit::on_btn_clicked`) posts **`0x624a8221`** for button
    `0x72e867a1` "Accept this Terrain" (also the Enter key, `0x1006078d`). The city's `DoMessage` turns that
    into `SetEditMode(1)` + `StartCitySimulation`, so the layers' `SimulationBegin` (land value `0x1001d25c`)
    run at that moment, and the same SIMUI handler closes the terrain window. "Re-Generate Terrain" is
    `0x72e867a2`. Only these two senders of `0x624a8221` exist: `PostCityInit` (file loads) and this button.
  - Side result: the tracker had the city `Init` overloads at slot 6 = DBSegment and slot 7 = importer (C3). The
    call sites above show 5 = DBSegment, 6 = importer, 7 = NewCityInfo (full reversal of the header); corrected.
- Closed 2026-11-02: `IsAncestor` body read (section 3); pollution routine `0x1000a032` read (section 8); caller
  chain of `0x1001d25c` traced (below).

### Who starts the land value layer

`0x1001d25c` is slot 11 (`+0x2c`) of the layer's `cISC3CityLayer` vtable `0x1004c5dc`, i.e. `SimulationBegin`
(slot 5 of the same vtable is `sc3_landvalue_load_tuning` = StaticInit). The chain, each link read:

1. SC3U `0x00407bec` `cISC3App::PostCityInit(mode, int, name)` (vtable `0x004cf59c` slot 8; slot 6 `GetCity` =
   `mov eax,[ecx+0x18]`) sends the city message `0x624a8220` when mode == 2, otherwise `0x624a8221`.
2. SIMCITY `0x10002fa6` `cSC3City::DoMessage`: `0x624a8221` -> `SetEditMode(1)` then `vt+0x1dc`; `0x624a8220` ->
   `SetEditMode(2)` only.
3. SIMCITY `0x10006bfa` = `cSC3City::StartCitySimulation` (vtable `0x10013260` slot 119; alignment checked on slot
   98 `LandValueLayer` = `mov eax,[ecx+0xf0]` and slot 112 `NumberOfLayers`). Among other work it calls `vt+0x2c()`
   on every layer in the vector `city+0x94`.
4. SIMRCI `0x1001d25c`: occupant manager, full modifier rebuild, register as change receiver.

`StartCitySimulation` has no other caller (the other `vt+0x1dc` hits are a framework message switch on a
different object), and only the app sends `0x624a8221`. Init of the layer (slot 9, `0x1001c854`) comes earlier
from SIMCITY `0x100069d8` `sc3_sim_wire_subsystems`, which calls slot 9 on every layer.

## 8. The other three per-building tables

All three use the same gate (QI `0xe0faadc7`, `vt+0x4c == 1`), the same add/subtract mode, and fall back to an
ancestor row when the type has none. No type has two ancestor rows in any of the four tables.

| Table | Row format | Parse | Stamp | Fallback |
|---|---|---|---|---|
| `SC3Aura.ini` | `radius,amount` | SIMMISC `0x100020a3`: first token -> byte `+2` (radius), rest -> signed char in short `+0` (amount); **row dropped if amount == 0** (only `12101=0,0`) | SIMMISC `0x1000314a`: amount added flat to every cell of the occupant rect grown by radius, map `this+0x5c` | first row with `IsAncestor(row, type)` (`this+0x38` = `App vt+0x40` via `FUN_1003216b`) |
| `SC3Crime.ini` | `radius,amount` | SIMSERV `0x1000689e`: first token -> byte `+1` (radius), rest -> `atol` clamped -127..127, byte `+0` (amount) | SIMSERV `0x10007d35`: amount added flat over rect grown by radius | row with smallest ancestor distance via `vt+0x20` = `IsAncestor(a, b, &dist)` |
| `SC3Pollution.ini` | `air:r,water:r,garbage` | SIMECO `0x1000564a` | SIMECO `0x100095e7`: footprint + linear falloff (`PORTS_AIRPORTS.md` 3.1) | walk parents (`GetNode` `vt+0x1c`, parent `vt+0x28`) until a row or type 50 |

Field order: both loaders split with the same 470-byte routine (SIMMISC `0x1002ad9b` = SIMSERV `0x10010741`, identical
after normalising names) that returns the text before the first `,` and removes it plus the comma from the source.
So the **first number is the radius, the second the signed amount** `[CONFIRMED @ 0x100020a3, 0x1000689e]`. This fits
the data: every first field is >= 0 and every second field is signed.

Pollution: recycling 12851, incinerator 12852, waste-to-energy 12853 and water treatment 12820 (and descendants)
first go through `0x1000a032`, then still get the normal table stamp `[CONFIRMED @ SIMECO 0x1000969b]`.
`0x1000a032` does not touch the pollution grids. It only adds the building to (mode 0) or removes it from (mode 1) a
facility list, under the lock at `+0x90`, and keeps a count of members whose `vt+0x20` is true:

| Type | QI | List | Count |
|---|---|---|---|
| 12851 Recycling | `0x634acd1d` | `+0xc0` | `+0xdc` |
| 12852 Incinerator | `0x345777a` | `+0xb8` | `+0xd8` (shared) |
| 12853 Waste-to-Energy | `0x345777a` | `+0xbc` | `+0xd8` (shared) |
| 12820 Water Treatment | `0x4337354e` | `+0xb4` | `+0xd4` |

`[CONFIRMED @ SIMECO 0x1000a032]`. The recycling list feeds `0x10007fd4` `sc3_eco_compute_service_ratio`.

What the count counts: `vt+0x20` is the same body in all three classes (SIMECO `0x100015d9` for incinerator and
recycling, SIMUTIL `0x100017ae` for water treatment). It returns true when the owning occupant is standing
(`vt+0x4c == 1`) **and** `DeclineAge <= age`:

- age (slot 7): `(year*12 + month)` now (sim `vt+0x1e4`) minus the build date the same way = **months since built**
  (`0x10001582`, `0x100035a0`, SIMUTIL `0x10001757`);
- DeclineAge (slot 6) from `SC3Tune.ini`: Incinerator 768, RecyclingCenter 810, WaterTreatment 768 months (the
  water value is clamped to `MaxLifespan/2` if it exceeds `MaxLifespan`).

So the counts are **facilities at or past their decline age** (about 64-68 years old), not working facilities.
Waste-to-Energy shares the incinerator QI and count, but it is a different class: a SIMUTIL power plant
(`sc3_powerplant_wastetoenergy_ctor` `0x10009f0e`). Its `0x345777a` query returns `object+0x54` (vtable
`0x100221b8`), whose slots 6/7/8 thunk to the power-plant base: `sc3_powerplant_get_decline_age` (`+0x20`),
`sc3_powerplant_get_age_months`, `sc3_powerplant_check_ready` (same standing-and-past-decline test). The decline
age is per plant: `sc3_powerplant_set_lifespan` multiplies `[WasteToEnergyPowerPlant]` `MaxLifeSpan=840` and
`DeclineAge=672` by one random factor in `[1-p, 1+p]`, `p = PercentageVariationInLongevity/100 = 0.15`
(SIMUTIL RNG `0x1001705c`: seed `0x12345678`, `state *= 0x278dde6d`). So a Waste-to-Energy plant starts counting
somewhere between 571 and 773 months, against a fixed 768 for incinerators `[CONFIRMED @ SIMUTIL 0x10006ba6]`.

Readings from the resolved tables (workbook "All effects by building"):
- Police Station 13130 has **no crime row**. Police act on crime through coverage (`SC3Police.ini`), not this table.
  City Hall (-20, radius 20), Courthouse (-30, radius 30) and Quigley Castle (-80, radius 40) are the crime reducers.
- Parks: every park type gets the 14310 rows for land value (+50 R), aura (radius 8, +2) and crime (radius 3, +6),
  but has its own pollution row (Small Park -5 air, Big Park -20 air...).
- Schools, police, fire stations and hospitals add a little pollution (air 50-60, radius 10) and garbage.

## 9. The city average, its three readers, and the 255 wrap (lvwrap, 2026-11-14)

Simtropolis report: "land value past 255 turns very low". Cause found static, then reproduced and fixed in game.

### The average

- `0x1001deca` adds every per-cell value into the layer's sum `+0xc8` and, for cells with a zone type, the count
  `+0xcc`, **before** the per-cell 1..255 clamp `[CONFIRMED @ 0x1001deca]`.
- `0x1001d616` (once per land value cycle): `+0xc4 = sum`; count 0 -> `+0xc0 = 0`; sum < 0 -> 0; then
  `div ecx` and `mov byte [esi+0xc0], al` at `0x1001d650`, no clamp; then sum and count are zeroed
  `[CONFIRMED @ 0x1001d616, disassembly]`. A true average of 256 is stored as 0, 300 as 44.
- `GetAverageValue` `0x1001b3b7` = `movzx eax, byte [ecx+0xa4]; ret`, slot `+0x44` of the land value interface
  (vtable `0x1004c624`, interface at layer `+0x1c`, so `+0xa4` = layer `+0xc0`). Callers get it through city
  `vt+0x188` (SIMCITY `0x10002bc6` = `mov eax, [ecx+0xf0]`).
- iOS `goLandValueLayer::doDailySim` keeps the same average in a short (`this+0xe0`) and clamps it to `0xff`
  `[iOS-HINT]`.

### The three readers

1. **Property tax, SIMMISC `0x100090a7`** `[CONFIRMED @ 0x100090a7, disassembly + runtime]`, `thiscall(budget, zone)
   ret 4`, zone 0/1/2 = R/C/I:
   - `avg = (budget+0x20)->vt+0x44()`;
   - `n = (budget+0x30)->vt+0x28 / +0x2c / +0x30()` = valve layer (QI `0x40a42f1c`) `+0x40/+0x44/+0x48`, last month's
     sum of footprint area x the building's valve 3000 / 5000 / 8000 supply (accumulated by agent vtable
     `0x1004cfc0` slot `+0x18` = SIMRCI `0x1002f5af`, rotated in `0x1002efe8`);
   - if `n > 0` and `avg < floor` then `avg = floor`, floor = byte `0x100494a8`;
   - `tax = ftol((int64)((rate * n / 100) * avg) * factor)` (integer `rate*n/100`, times avg, then float), rate =
     byte `budget + zone*0x88 + 0x8c` (the tax rate, init 7), factor = float `0x1004949c / a0 / a4` for R / C / I.
   - **The image defaults (factor 0.0143, floor 5) are not what runs.** `sc3_budget_read_ini` `0x100053bb` overwrites
     them at load from `SC3BudgetLayer.INI [TuningParameters]`: factor = `LVToResTaxTransmogrifier` /
     `LVToComTaxTransmogrifier` / `LVToIndTaxTransmogrifier` x 0.0001 (`0x1003c644`), floor = `MinAverageLV`
     (clamped to 255) `[CONFIRMED @ 0x100053bb]`. The shipped INI has 35 / 45 / 50 and `MinAverageLV=35`, so the live
     values are factor 0.0035 / 0.0045 / 0.0050 and floor 35 (read in game from those addresses, below).
   - So tax is linear in `max(avg, 35)`: a wrapped byte under 35 pays as 35, which is 35/255 = 13.7% of the tax at
     255 for the same `n`.
   Callers: `sc3_budget_layer_tick` `0x10007d88` (monthly income per zone), `0x10008c7a` (rest of the year,
   x (12 - month)), `sc3_budgetui_refresh_summary` `0x10023fe1` (budget window). Frame: budget init `0x100067c7`
   runs on `this - 4` of the tick frame (init `+0x10` city = tick `+0x14`), so init's `+0x1c` LandValueLayer is
   `+0x20` here.
2. **Graph "Valor del Terreno"** (Graficas series 11, fixed scale 260, `GRAPH_SERIES.md`): `0x1001d69b` pushes byte
   `+0xc0` into the history object `+0xd0` every month (`vt+0x6c`, yearly and decade roll-ups on day 1); the layer
   hands the series to the Graficas page on message `0x605` (`0x1001f5e5`, sink IID `0x5e8`). The history is saved
   with the city, so **months recorded while the average wrapped stay wrapped in the save** after the fix.
3. **Scenario `cmdGetLandValue`, SCENARIO `0x10007356`**: `(this+0x28)->vt+0x44()` into a script variable (scenario
   init `0x10007bd5` stores the layer at `+0x24`, the same +4 frame shift). Scenario goals on land value saw the
   wrapped value.

Not readers of the average (checked): the R/C/I developers (`load_growth_table` `0x1000f6d8` / `0x10017649` /
`0x10028864` cache the layer at `+0x84` / `+0xb4` / `+0x84`, their `vt+0x44` is on `FUN_1003ceec()`;
`evaluate_tile` / `develop_lot` read cells, `vt+0x34`), the query report SIMMISC `0x1001068c` (cell value
`vt+0x34`, `(cell + 0x80 + aura) / 20 * 2000`), SIMSERV `0x10001a04` (cell), the zone layer (`+0x250`) and RCI
layer (`+0x5c`) fields (stored and released only). Per-cell values are 1..255, so no second wrap was found.

### Measured (verify/lvwrap, Berlin, dev tree with the curves raised)

To push the true average past 255 the lab tree's `SC3LandValue.INI` (netmod overlay `SYS.PAK`, which is the one the
game opens when netmod is installed) had the three `*CityCenterEffect` curves set to 250 and `WaterEffect=70`.
Stock Berlin is 88. After each store sc3simrun (`SC3SIMRUN_LVWRAP_TAX=1`) called the game's own `0x100090a7` and
logged its inputs read from the same addresses: floor 35, factors 0.0035 / 0.0045 / 0.0050, rates 2 / 3 / 3 %,
`n` R 545k..792k. `(rate*n/100) * max(avg, 35) * factor` from those inputs equals the game's result to within 1
in every store (`runs/d_check`, `d_observe`, `d_cap`).

| true average | stock: byte, R / C / I tax a month | fix: byte, R / C / I tax a month |
|---:|---|---|
| 128 | 128: 7,098 / 5,582 / 2,168 | 128: 7,098 / 5,582 / 2,168 |
| 259 | 3: 1,581 / 1,420 / 574 | 255: 11,482 / 10,698 / 4,201 |
| 270..271 | 15: 1,493 / 1,419 / 554 | 255: 10,682 / 10,695 / 4,049 |

`n` moves between months (R 598k..691k in the stores above), so stock and fix are compared per store, and the ratio
of the two follows `35 / 255` only for equal `n`. Budget window, February 2068 (first A/B run): residential tax so far
1,803 (stock) against 13,000 (fix). Pictures: `verify/lvwrap/owner_shots/AB_budget_ingresos.png`,
`AB_graph_valor_terreno.png`.

### The fix (sc3simrun LVWRAP)

The 10 bytes at `0x1001d64c` (`xor edx,edx / div ecx / mov [esi+0xc0],al`) become `call lv_stub` + 5 nops; the stub
does the same divide, caps the quotient at 255 and stores it (bytes `0x1001d646..0x1001d657` are checked first).
`simrun.ini [lvwrap] mode=1` (default), `0` = stock bytes, `2` = observe (stock wrap kept, true average logged);
env `SC3SIMRUN_LVWRAP=0/1/2`. A city whose true average is over 255 now pays tax as at 255, like iOS.
`SC3SIMRUN_LVWRAP_TAX=1` (lab only) adds the tax line and its inputs after each logged store.

## 10. The city-centre base, map size, and the saved grid (bigtax, 2026-12-04)

### The base scales with the map

In `0x1001deca` the base of a zoned cell is the city-centre curve value `c` (`0x1001d2fa`, curve of valve 3000
`vt+0x28`) minus a linear fall-off with the octagonal distance `d` (`max(dx,dz) + min(dx,dz)/2`) from the centre point
(`(+0x18) vt+0xc`): `d > radius` gives the floor, else `c + d * (floor - c) / radius`, with
`radius = pct * (CellCountX + CellCountZ) / 2 / 100` (city `vt+0xcc` / `vt+0xd0`, minimum 1) `[CONFIRMED @ 0x1001deca]`.
`pct` and the floor are the two numbers before the curve in `ResCityCenterEffect=45+80 ...` (and Com / Ind), parsed by
`sc3_rci_load_demand_curve` `0x1001c204` into floor `0x10058694..96` and pct `0x100579a8..aa`. Read live: floor
45 / 45 / 10, pct 80 / 60 / 100 for R / C / I. So the centre effect is a fixed share of the map width, and the land
value profile of a city is the same on a 256 and a 1024 map. A tiled test city (16 downtowns, one centre) is not:
Europolis 1024 per copy 80 (corners), 112 (edges), 163 (centre) against 134.5 on 256 (`verify/bigtax/RESULTS.md`).

### The grid is saved

Section `0xc0ab8a88` (load `0x1001ce51`, save `0x1001cfb8`): 8-byte frame, one byte per 2x2 cells ((N/2)^2), then
154 bytes of layer state (same size on 256 and 1024 maps). A city loaded without it reads land value 0 everywhere
until each block is recomputed, and the R/C/I evaluators abandon every building they reach first (branch (d) of
`ZONE_REDEVELOPMENT.md` 5.3, no roll). That is what `city_clone.py` did to Europolis 1024 until bigtax
(41% of R abandoned in the first game month). The game writes the grid in every save (`0x1001cfb8`).
