# LANDMARK_BUFFS: what a landmark can be given, and a buff per purpose (lmbuff, round 2026-12-01b)

Owner 2026-12-01: "work on giving the landmarks some sort of buff, check what's available and according to the building
style / purpose what we can give". Research and proposal, milestone 1. No game code written. Evidence marks:
`[CONFIRMED @ addr MODULE]` = read in the decompilation or disassembly of the shipped DLL, `[MEASURED]` = in game in
`dev\lmbuff\tree` (`verify/lmbuff/RESULTS.md`), `[DATA file]` = `re/data/syspak/` (extracted SYS.PAK, EA data, rows quoted
by key only), `[UNCERTAIN]` = open.

**Verdict.**

- Five channels are data rows keyed by agent type and applied by stock code with an ancestor fallback: land value,
  aura (desirability, the source of the mayor approval graph), crime, pollution, and valves (residential cap capacity
  3001, commercial demand 5000, commercial cap capacity 5001, industrial 8000 / 8001). Landmarks (18000..18045) have no
  row in any of them. The rows were put on the Melbourne Cricket Ground's type in game: the valve adds are exact, aura
  and land value change on the map at the stadium, crime and pollution did not show in Madison (section 1.2; the
  build found why and measured both, section 6).
- **Built (section 6):** declared types, in-memory retype (type dword, the cached agent type object, the cache vector),
  forced crime / pollution restamp, rows as the netpack package `landmark_buffs`, the Effect line, importer `buff=`.
- Education, health, police and fire coverage are not rows. They come from the occupant's class or a hard-coded type
  test, so they need new code (section 1.3).
- **Type approach: one declared type per (category, volume class), 45 types 18111..18195 under 18000, set on the
  exemplar in memory at run time (the attrib's type dword), declared by the loader the way it declares the reward
  types.** Exemplars on disk and saves stay readable by the stock game: the occupant takes its type from the exemplar
  every time, the load resolves the saved key first, and every stamp map is rebuilt from the live rows (section 2).
- 108 landmarks in 9 categories (section 3), buff table in section 4.

## 1. Effect channels

### 1.1 Inventory

| channel | data | applied by | how | on load | player sees |
|---|---|---|---|---|---|
| land value R/C/I/A | `SC3LandValue.ini [AgentIDModifiers]` `<type>=n:R,n:C,n:I,n:A`, % of base, -127..127 | SIMRCI parse `0x1001c532`, stamp `0x1001d840` | row x every footprint cell, 4x4 blocks, 2 smoothing passes, about 8 cells (`LAND_VALUE.md` 3-6) | zero + full restamp, receiver registered with flag 0 `[CONFIRMED @ 0x1001d290..0x1001d2b0 SIMRCI]` | land value map and graph, property tax, query box |
| aura (desirability) | `SC3Aura.ini [AgentIDModifiers]` `<type>=radius,amount` | SIMMISC parse `0x100020a3`, stamp `0x1000314a` | amount flat over the lot grown by radius | `RegisterChangeReceiver(r, id, byte +0x11)`, +0x11 = 1 set in Init `0x10002226`: every occupant replayed `[CONFIRMED @ 0x10002af4 SIMMISC]` | aura map, approval graph (aura byte + 0x7f, `LANDMARK_LOCKS.md` 2) |
| crime | `SC3Crime.ini [AgentIDModifiers]` `<type>=radius,amount` | SIMSERV parse `0x1000689e`, stamp `0x10007d35` | amount flat over the lot grown by radius | saved stamp map kept only when the saved per-type rows equal the live ini, else map cleared (`+0x74` vt+0x40) and every occupant replayed `[CONFIRMED @ 0x10007635 SIMSERV]` | crime map, crime graph |
| pollution air / water / garbage | `SC3Pollution.ini [AgentIDModifiers]` `<type>=air:r,water:r,garbage` | SIMECO parse `0x1000564a`, stamp `0x100095e7` | footprint + linear falloff (`PORTS_AIRPORTS.md` 3.1), negative cleans | same rule: saved row table against the live table `DAT_10020818`, a mismatch clears the three grids and replays `[CONFIRMED @ 0x10007680 SIMECO]` | pollution map, pollution graph |
| valves | `SC3ValveLayer.ini [AgentValveEffects]` `<type>=valve:supply:demand+...` | SIMRCI `0x1002f4ed` (cache), `0x1002f5af` (apply) | effect x footprint, every month (`PORTS_AIRPORTS.md` 1.3) | recomputed monthly from the occupants, nothing stamped | RCI bars, advisors above cap 75 |
| water use | `SC3WaterLayer.ini [AgentIDModifiers]` `<type>=n` | SIMUTIL (not read here) | consumption | not read | a cost, not a buff |
| placement price | `SC3BudgetLayer.ini [BuildingPlacementCosts]` | budget vt+0x54(type) (`CIVIC_REWARD.md` 1.1) | once | n/a | a cost lever |
| trips | none | SimTransit `0x1000532c`: 18000 and its children are commercial trip destinations | already true for every landmark `[CONFIRMED]` | n/a | traffic |

All five map channels fall back to an ancestor row (`LAND_VALUE.md` 8), and all are applied on OccupantInserted /
OccupantRemoved with the same standing gate (QI `0xe0faadc7`, vt+0x4c == 1), so placing and bulldozing are symmetric
in stock code. A row on 18000 itself would reach every landmark through the fallback.

The replay is real: the surface occupant manager (the SIMGEOM building layer, class `0xe150e7bb`, factory `0x100129e6`)
has `RegisterChangeReceiver` `0x1000dcd0`, which with the flag calls slot 0x38 `PostOccupantAll(receiver)` `0x1000de40`,
one OccupantInserted per occupant `[CONFIRMED @ SIMGEOM, CodeView slot names]`. A city saved with extra rows and opened
without them is restamped from the stock rows. The crime and pollution checks call GetNode on each saved row's type,
and a NULL node (an undeclared type in the stock game) takes the mismatch path, so it restamps too `[CONFIRMED]`.
**Correction (build, section 6.2, measured):** the other direction does not hold. A live row with no saved counterpart
is not a mismatch, so a city saved without our rows keeps its saved crime and pollution maps and never stamps them.
That is why the milestone 1 probe saw no crime or pollution change in Madison. LMBUFF forces the restamp.

Tourism: there is no tourism layer. Tourist Promotion (ordinance `0x62f6e7cf`) is a valve effect `5000,150+8000,-15`
`[DATA SC3ValveLayer.ini [OrdinanceEffects]]`, scaled from last month's demand in the valve month end `0x1002efe8`, and
it is offered when the city has more than `TOURIST_PROMOTION_BUILDINGS=25` buildings of type 5000 (SIMMISC `0x1001a057`
stores the count at `+0x4c`, `0x1001a153` compares) `[CONFIRMED]`. So a "tourism" buff is commercial demand (valve 5000)
and commercial capacity (5001).

Correction to the brief's start list (`PORTS_AIRPORTS.md` 1.2, "parks, landmarks, rewards supply 3001"): no landmark
type has a valve row, and in Madison the stock game made no valve pass for type 18002 in 14 months `[MEASURED]`.

### 1.2 Measured (Madison, Melbourne Cricket Ground, type 18002, 5x5 at (137, 130))

Quigley Castle's stock rows (type 19999 in the four AgentIDModifiers tables) plus a valve row `3001:2000:0+5000:0:20`
were added for type 18002 in the tree's overlay SYS.PAK with netpack's own writer (`re/tools/lmbuff_rows.py`). A = stock
rows, B = with the rows, same city, both 14 game months at speed 4. Details: `verify/lmbuff/RESULTS.md`.

| channel | A (stock) | B (rows) | reading |
|---|---|---|---|
| valve pass for 18002 | 0 | 14, each `supply 3001 +50000`, `demand 5000 +500` | row x 25 cells, exact |
| residential cap (valve 3000) | 21, bar ceiling 1580 | 19, ceiling 1620 | 3001 supply 739,500 -> 789,500 |
| commercial demand (valve 5000) | demand median 26,183, bar 795..1444 | 26,409, bar 1089..1780 | the bar also moves with growth |
| aura map | | 1,735 px changed, around the stadium | visible (`owner_shots/02`) |
| land value map | | 428 px changed, on the stadium | visible |
| crime map | | 41 px | the noise level of the control map (energy, 47 px): Madison already reads "Baja" there |
| pollution map | | 67 px | the same: the area is already clean |

So rows reach a landmark through the stock loaders, and four of the five channels are proven in game. Crime and
pollution use the same row lookup and stamp shape (static) and need a city with crime or smog near the landmark to show.

### 1.3 Not reachable by rows

| effect | why | what it would take |
|---|---|---|
| education (EQ) | museums and libraries are their own GZCOM classes in SIMRCI (museum ctor `0x10008aae`, library ctor `0x1000793d`, tuning `SC3Tune [Museum] / [Library]` PopServed, EQEffect), summed by the residential layer (`GetMuseumSystemCapacity` slot 28, `GetLibrarySystemCapacity` slot 27). No code tests the type ids 14130 / 14140 (byte scan of every SIM*.DLL code section) | a hook that adds landmark capacity to those sums: new code, not proven |
| health (LE) | hospital class, same shape (`SC3Tune [Hospital]`) | the same |
| police / fire coverage | type tests `IsA(13130, type)` SIMSERV `0x1000f006`, `IsA(13002, type)` `0x1000b13e` | a type has one parent: under 13130 it stops being IsA 18000 and leaves the landmark list (SIMADV `0x10008f7f`) |
| money | no per-building income exists, landmarks have no upkeep | only through land value -> property tax (`LAND_VALUE.md` 9) |

## 2. The type problem

Stock types group landmarks by city (18001..18045 = Sydney..Wall, `[DATA CitySim.ini [AgentTypeHierarchy]]`), and 22
stock landmarks plus every imported one are 18000 itself. A buff by purpose needs rows per landmark.

### 2.1 What the engine does with a building's type

1. **The occupant has no type of its own.** Occupant vt+0x88 `0x1001cf82` returns `(occ+4)->vt+0x50`, the exemplar
   attrib's type, which is `mov eax, [ecx+8]` at `0x1001b405` (attrib vtables `0x100299a4`, `0x1002b5a8`)
   `[CONFIRMED @ SIMGEOM]`. One dword in the attrib gives the type to every layer, every time it is asked.
2. **A save stores the type, the load uses the key.** Record: position, flags, type (+8), key (+12)
   (`formats/CITY_SAVE.md`). Load loop `0x10002cc2`: the key goes to building layer vt+0x20, create from key
   `0x10003731` (attrib cache lookup, then the attrib's own type). Only when the key is not found is the saved type read
   (`0x100031f2 call 0x1001dc9a`), and then a type IsA 18000 is skipped (`0x10003233 push 0x4650`), any other is created
   by type. The occupant's own record load `0x1001cc11` reads the type field (record vt+0x10) and drops it
   `[CONFIRMED @ SIMGEOM]`.
3. **An undeclared type is fatal only on a live occupant.** `CIVIC_REWARD.md` 5.2 (measured): an occupant whose
   exemplar holds an undeclared type faults the City Planner at SIMADV `0x1000b392`. A saved undeclared type whose key is
   missing loaded with no fault (the reward 38001 with its plugin moved away: empty lot).

### 2.2 The options

| | (a) declared category types, set in memory | (b) code per key in each stamp, no type change | (c) reuse the 45 city ids 18001..18045 |
|---|---|---|---|
| what | 45 types 18111..18195 (18100 + 10 x category + class, parent 18000) declared by the loader; at attrib load the mod writes the attrib's type dword per key; rows for them fed to the stock parsers | hooks in the land value, aura, crime, pollution and valve paths that add a row chosen by key | the same in-memory retype, onto ids the stock ini already declares |
| stock code | all of it: lookup, fallback, add / subtract, caches | rewritten 5 times, each with its own add / subtract and type caches (`DAT_10058688`, `DAT_10049d38`, valve `0x1002f4ed`) | all of it |
| save with mods on | type 181xx in the occupant records, unused by the load (2.1.2) | nothing new | nothing new |
| that save in the stock game or with the switch off | key resolves -> stock exemplar -> stock type; maps restamped from stock rows (1.1) | **residue**: crime and pollution keep the saved map when the saved rows equal the live ones (1.1); with (b) the row tables never hold our amounts, so our stamps stay in the stock game and are never subtracted | as (a) |
| imported landmarks | the exemplar keeps 18000 on disk (a plugin exemplar with an undeclared type faults the stock game, 2.1.3) | n/a | an importer could write the city id itself |
| catches | the loader must declare before the tree is built (it does for rewards: `sc3mods.c` REWARD TYPES, `0x0040bc80` / `0x0040bccb`); retype only when the declaration succeeded | 5 hooks, no clean saves for crime and pollution | rows on 18036 / 18040 also reach other packs that use those ids; the city meaning is lost; the type name is a city name wherever the game prints it `[UNCERTAIN: no place found that prints it]` |

**Recommended: (a).** Every effect runs through stock code that already handles placing, bulldozing, rotation, the
Mover and load; the save and the exemplars on disk stay what the stock game reads; the new data are rows and 45
declarations. (b) is rejected for the residue it leaves. (c) is the fallback if the owner wants no declaration: the 45
ids are not used by any code (byte scan of SC3U.exe and every SIM / GZ DLL code section for immediates 0x4651..0x467d:
only rel32 call / jmp coincidences), and 45 is exactly 9 categories x 5 classes.

For the build (not done): the retype goes in the attrib prop load (SIMGEOM `0x1002286f` stores prop 0x65) or a sweep of
the attrib cache after load; 18111..18195 stay inside the Mover's `18000 <= t < 19000`; the landmark list, "Ya
existente", LMLOCK, LMSEL and the petition key on the key or on IsA 18000, so they are not affected. Rows are fed through
the stock `EnumEntries` callbacks of the five tables from our own ini, the way `rw_load_wrap` feeds the rewards
(`CIVIC_REWARD.md` 5.2), so the buffs do not depend on sc3netmod (the overlay route also works: the probe used it). To
measure at build time: a city saved with buffs opened with `-Stock` and with the switch off.

### 2.3 Imported landmarks

`bldimport_landmarks.ini` `[0xGROUP,0xINST]` gets `buff=<category>` next to `lock=` and `volume=`
(`worship|government|culture|tower|business|palace|monument|square|venue|none`), and the importer's landmark panel a
"Purpose" choice written the way lmimport writes `lock=`. Class = lmselect's `lms_class(key)`, so its `volume=class:N`
override counts. No line: stock and Maxis pack keys use the shipped table (section 3), any other key gets `monument`
(aura, land value, residential capacity, no trade-off) at its measured class. `none` keeps the landmark at 18000 with
no rows.

## 3. The 108 landmarks by purpose

103 stock exemplars (type 18000..18045) and the 5 of the two Maxis packs. Volume and class from `re/tools/lmvolume.py`
(`LANDMARK_SELECTOR.md`), measured here for the 103 and Pack 2. Pack 1 from `verify/lmselect/RESULTS.md` (MOMA,
Transamerica) and its Palace of Fine Arts, which is the stock 9510 art. Class totals 5 / 17 / 34 / 32 / 20, the same as
lmselect's. Table written by `re/tools/lmbuff_classify.py`.

| # | name | key (group, instance) | type | lot | volume | class | category | why |
|---:|---|---|---:|---|---:|---:|---|---|
| 1 | St. Stephen's Cathedral | 0x0000057E, 21092 | 18000 | 5x5 | 40324 | 5 | Worship | cathedral |
| 2 | Hagia Sofia | 0x0000057E, 9578 | 18014 | 5x5 | 24958 | 4 | Worship | basilica / mosque |
| 3 | Helsinki Cathedral | 0x0000057E, 21084 | 18000 | 5x5 | 23964 | 4 | Worship | cathedral |
| 4 | Temple Expiatiori de la Sagrada Familia | 0x0000057E, 9645 | 18024 | 5x5 | 21917 | 4 | Worship | basilica |
| 5 | Gedaechtniskirche | 0x0000057E, 9548 | 18010 | 5x5 | 19923 | 4 | Worship | memorial church |
| 6 | Frauenkirche | 0x0000057E, 21091 | 18000 | 5x5 | 18642 | 4 | Worship | church |
| 7 | The Duomo | 0x0000057E, 9634 | 18000 | 5x5 | 18159 | 4 | Worship | cathedral |
| 8 | Chartres Cathedral | 0x0000057E, 9667 | 18008 | 5x5 | 16526 | 4 | Worship | cathedral |
| 9 | Liverpool Cathedral | 0x0000057E, 21080 | 18000 | 5x5 | 16018 | 4 | Worship | cathedral |
| 10 | Shitennoji | 0x0000057E, 21099 | 18000 | 5x5 | 15927 | 3 | Worship | Buddhist temple |
| 11 | PaulsKirche | 0x0000057E, 21088 | 18000 | 5x5 | 15418 | 3 | Worship | church (Frankfurt St. Paul's) |
| 12 | St. Basil's Cathedral | 0x0000057E, 9577 | 18023 | 4x4 | 15259 | 3 | Worship | cathedral |
| 13 | St Paul's Cathedral | 0x0000057E, 9539 | 18027 | 5x5 | 14213 | 3 | Worship | cathedral |
| 14 | Anglican Cathedral | 0x0000057E, 21083 | 18000 | 5x5 | 12794 | 3 | Worship | cathedral |
| 15 | Notre Dame | 0x0000057E, 9533 | 18009 | 5x5 | 10195 | 3 | Worship | cathedral |
| 16 | Westminster Abbey | 0x0000057E, 9546 | 18027 | 5x5 | 9974 | 3 | Worship | abbey |
| 17 | Dome of the Rock | 0x0000057E, 9633 | 18015 | 5x5 | 9335 | 3 | Worship | shrine |
| 18 | Old North Church | 0x0000057E, 9592 | 18029 | 3x3 | 7470 | 2 | Worship | church |
| 19 | Daibutu | 0x0000057E, 35004 | 18021 | 3x3 | 1484 | 1 | Worship | Great Buddha statue at a temple |
| 20 | United Nations | 0x0000057E, 9514 | 18036 | 5x5 | 39868 | 5 | Government | assembly |
| 21 | Conciergerie | 0x0000057E, 9524 | 18009 | 5x5 | 23138 | 4 | Government | palace of justice |
| 22 | San Francisco City Hall | 0x0000057E, 9500 | 18044 | 5x5 | 22703 | 4 | Government | city hall |
| 23 | White House | 0x0000057E, 9621 | 18043 | 5x5 | 21952 | 4 | Government | head of state |
| 24 | Rotes Rathaus | 0x0000057E, 9555 | 18010 | 5x5 | 17866 | 4 | Government | city hall |
| 25 | DerRoemer | 0x0000057E, 21089 | 18000 | 5x5 | 17730 | 4 | Government | city hall |
| 26 | Congresshalle | 0x0000057E, 9552 | 18010 | 5x5 | 14770 | 3 | Government | congress hall |
| 27 | City Hall or Independence Hall | 0x0000057E, 9654 | 18037 | 5x5 | 12582 | 3 | Government | city hall / assembly hall |
| 28 | United States Capitol | 0x0000057E, 9619 | 18043 | 5x5 | 12036 | 3 | Government | parliament |
| 29 | Taiwan Presidential Building | 0x0000057E, 9676 | 18022 | 5x5 | 11322 | 3 | Government | presidential office |
| 30 | Old State House | 0x0000057E, 9591 | 18029 | 3x3 | 6651 | 2 | Government | former state house |
| 31 | Big Ben | 0x0000057E, 9543 | 18027 | 1x1 | 6544 | 2 | Government | parliament clock tower |
| 32 | Kokkai | 0x0000057E, 35005 | 18021 | 3x3 | 2928 | 1 | Government | national parliament |
| 33 | Capitol Records Bldg | 0x0000057E, 9603 | 18033 | 5x5 | 24811 | 4 | Culture | music label tower |
| 34 | Broadcasting Building | 0x0000057E, 21103 | 18000 | 5x5 | 22751 | 4 | Culture | broadcasting house |
| 35 | Sydney Opera House | 0x0000057E, 9568 | 18001 | 5x5 | 20627 | 4 | Culture | opera |
| 36 | American Museum of Natural History | 0x0000057E, 9511 | 18036 | 5x5 | 19243 | 4 | Culture | museum |
| 37 | Lincoln Center | 0x0000057E, 9508 | 18036 | 5x5 | 16499 | 4 | Culture | performing arts |
| 38 | National Museum | 0x0000057E, 9674 | 18022 | 5x5 | 14792 | 3 | Culture | museum |
| 39 | Museum Of Modern Art (LandmarkPack1) | 0x43B843E4, 9505 | 18040 | 4x4 | 14654 | 3 | Culture | art museum |
| 40 | Shedd Aquarium | 0x0000057E, 9564 | 18030 | 5x5 | 13279 | 3 | Culture | aquarium |
| 41 | Maison de Radio France | 0x0000057E, 9523 | 18009 | 5x5 | 12748 | 3 | Culture | broadcasting house |
| 42 | Adler Planetarium | 0x0000057E, 9561 | 18030 | 5x5 | 12589 | 3 | Culture | planetarium |
| 43 | Guggenheim (LandmarkPack2) | 0x53E119D5, 9517 | 18036 | 5x5 | 12556 | 3 | Culture | art museum |
| 44 | Semper Opera | 0x0000057E, 21090 | 18000 | 5x5 | 10039 | 3 | Culture | opera |
| 45 | NY Public Library (LandmarkPack2) | 0x53E119D5, 9569 | 18036 | 4x4 | 9929 | 3 | Culture | library |
| 46 | Art Institute of Chicago | 0x0000057E, 9563 | 18030 | 4x4 | 8663 | 2 | Culture | art museum |
| 47 | Palace of Fine Arts | 0x0000057E, 9510 | 18000 | 4x4 | 7167 | 2 | Culture | exhibition hall |
| 48 | Palace of Fine Arts (LandmarkPack1) | 0x43B843E4, 9510 | 18040 | 4x4 | 7167 | 2 | Culture | exhibition hall |
| 49 | Smithsonian Castle | 0x0000057E, 9616 | 18043 | 5x5 | 5411 | 2 | Culture | museum institution |
| 50 | Eiffel Tower | 0x0000057E, 9529 | 18009 | 5x5 | 35611 | 5 | Tower | observation tower |
| 51 | NamSam Tower (images from DooRyoTower) | 0x0000057E, 16334 | 18000 | 4x4 | 31775 | 4 | Tower | TV / observation tower |
| 52 | Tokyo Tower | 0x0000057E, 9643 | 18021 | 5x5 | 26843 | 4 | Tower | observation tower |
| 53 | Fernseeturm 2 | 0x0000057E, 9547 | 18010 | 5x5 | 24894 | 4 | Tower | TV / observation tower |
| 54 | Pharos of Alexandria | 0x0000057E, 9626 | 18006 | 5x5 | 23792 | 4 | Tower | lighthouse tower |
| 55 | CN Tower | 0x0000057E, 9624 | 18004 | 5x5 | 21840 | 4 | Tower | observation tower |
| 56 | Coit Tower | 0x0000057E, 9507 | 18044 | 2x2 | 5369 | 2 | Tower | observation tower |
| 57 | One Canada | 0x0000057E, 21081 | 18000 | 5x5 | 134552 | 5 | Business | office tower |
| 58 | World Trade Center A | 0x0000057E, 9519 | 18036 | 4x4 | 115104 | 5 | Business | office tower |
| 59 | World Trade Center B | 0x0000057E, 9677 | 18036 | 4x4 | 115104 | 5 | Business | office tower |
| 60 | 700 Louisiana | 0x0000057E, 9595 | 18032 | 5x5 | 92054 | 5 | Business | office tower |
| 61 | Korea Life Building | 0x0000057E, 21094 | 18000 | 4x4 | 85353 | 5 | Business | office tower |
| 62 | Empire State Building | 0x0000057E, 9516 | 18036 | 5x5 | 77499 | 5 | Business | office tower |
| 63 | Renaissance Center | 0x0000057E, 9594 | 18031 | 5x5 | 76057 | 5 | Business | office complex |
| 64 | Peachtree Tower | 0x0000057E, 9586 | 18028 | 5x5 | 73077 | 5 | Business | office tower |
| 65 | Rockefeller Center | 0x0000057E, 9518 | 18036 | 5x5 | 68981 | 5 | Business | office complex |
| 66 | Bank of America | 0x0000057E, 9502 | 18044 | 5x5 | 68182 | 5 | Business | bank tower |
| 67 | La Tour Montparnasse | 0x0000057E, 9531 | 18009 | 5x5 | 67573 | 5 | Business | office tower |
| 68 | Petronas Twin Tower A | 0x0000057E, 9644 | 18022 | 5x5 | 60533 | 5 | Business | office tower |
| 69 | Petronas Twin Tower B | 0x0000057E, 9678 | 18022 | 5x5 | 60533 | 5 | Business | office tower |
| 70 | Columbia Seafirst Center | 0x0000057E, 9610 | 18039 | 4x4 | 55983 | 5 | Business | office tower |
| 71 | Bank Of China Tower | 0x0000057E, 9625 | 18005 | 5x5 | 53135 | 5 | Business | bank tower |
| 72 | Transamerica Tower (LandmarkPack1) | 0x43B843E4, 9506 | 18040 | 4x4 | 47539 | 5 | Business | office tower |
| 73 | Smith Tower | 0x0000057E, 9609 | 18039 | 3x3 | 28133 | 4 | Business | early office tower |
| 74 | Atlantis Condominium | 0x0000057E, 9606 | 18000 | 5x5 | 22577 | 4 | Business | residential tower, Business is the nearest fit |
| 75 | Liver Building | 0x0000057E, 21085 | 18000 | 5x5 | 21491 | 4 | Business | insurance offices |
| 76 | California Plaza | 0x0000057E, 9666 | 18045 | 4x4 | 15445 | 3 | Business | office plaza |
| 77 | Tower of London | 0x0000057E, 9537 | 18027 | 5x5 | 29230 | 4 | Palace | fortress |
| 78 | Schloss Neuschwanstein | 0x0000057E, 9583 | 18011 | 5x5 | 27762 | 4 | Palace | castle |
| 79 | Himeji Castle | 0x0000057E, 21097 | 18000 | 5x5 | 23306 | 4 | Palace | castle |
| 80 | Palacio Real | 0x0000057E, 9647 | 18025 | 5x5 | 22766 | 4 | Palace | palace |
| 81 | Alcatraz Complex West | 0x0000057E, 9571 | 18044 | 5x5 | 16886 | 4 | Palace | island fortress |
| 82 | Stockholm Palace | 0x0000057E, 21082 | 18000 | 5x5 | 14481 | 3 | Palace | palace |
| 83 | Alcatraz Complex East | 0x0000057E, 9501 | 18044 | 5x5 | 13408 | 3 | Palace | island fortress |
| 84 | konjungjon | 0x0000057E, 21096 | 18000 | 4x4 | 8074 | 2 | Palace | throne hall |
| 85 | Schloss Schoenbrunn | 0x0000057E, 9622 | 18003 | 5x5 | 4713 | 2 | Palace | palace |
| 86 | Eschenheimer Turm | 0x0000057E, 21087 | 18000 | 5x5 | 15082 | 3 | Monument | medieval gate tower |
| 87 | Holsten Tor | 0x0000057E, 9584 | 18012 | 5x5 | 14422 | 3 | Monument | city gate |
| 88 | Dr.  Sun Memorial Hall | 0x0000057E, 9671 | 18022 | 5x5 | 13904 | 3 | Monument | memorial |
| 89 | Great Pyramids | 0x0000057E, 9628 | 18007 | 5x5 | 12072 | 3 | Monument | ancient monument |
| 90 | Sphinx | 0x0000057E, 9627 | 18007 | 5x5 | 11147 | 3 | Monument | ancient monument |
| 91 | Lincoln Memorial | 0x0000057E, 9618 | 18043 | 4x4 | 10969 | 3 | Monument | memorial |
| 92 | Arc de Triomphe | 0x0000057E, 9528 | 18009 | 3x3 | 10730 | 3 | Monument | triumphal arch |
| 93 | Nam Dae moon | 0x0000057E, 21095 | 18000 | 4x4 | 10181 | 3 | Monument | city gate |
| 94 | Parthenon | 0x0000057E, 9629 | 18013 | 5x5 | 9535 | 3 | Monument | ancient temple ruin |
| 95 | Taj Mahal | 0x0000057E, 9632 | 18014 | 5x5 | 8521 | 2 | Monument | mausoleum |
| 96 | Jefferson Memorial | 0x0000057E, 9617 | 18043 | 5x5 | 8513 | 2 | Monument | memorial |
| 97 | CKS Memorial Hall | 0x0000057E, 9672 | 18022 | 5x5 | 8305 | 2 | Monument | memorial |
| 98 | Gateway Arch | 0x0000057E, 9613 | 18041 | 5x5 | 6685 | 2 | Monument | arch |
| 99 | Statue of Liberty | 0x0000057E, 9522 | 18036 | 2x2 | 6529 | 2 | Monument | statue |
| 100 | Brandenburg Gate | 0x0000057E, 9558 | 18010 | 3x3 | 5929 | 2 | Monument | city gate |
| 101 | The Alamo | 0x0000057E, 9655 | 18044 | 2x2 | 4306 | 1 | Monument | historic mission |
| 102 | Washington Monument | 0x0000057E, 9620 | 18043 | 2x2 | 2904 | 1 | Monument | obelisk |
| 103 | Quincy Market/Faneuil | 0x0000057E, 9589 | 18029 | 3x3 | 9511 | 3 | Square | market hall |
| 104 | Trafalgar Square | 0x0000057E, 9538 | 18027 | 5x5 | 4838 | 2 | Square | square |
| 105 | Place de la Concorde | 0x0000057E, 9526 | 18009 | 5x5 | 1250 | 1 | Square | square |
| 106 | Grand Central Station | 0x0000057E, 9521 | 18036 | 5x5 | 41920 | 5 | Venue | rail terminal |
| 107 | Grand Hotel | 0x0000057E, 9673 | 18022 | 5x5 | 22147 | 4 | Venue | hotel |
| 108 | Melbourne Cricket Ground | 0x0000057E, 9580 | 18002 | 5x5 | 10769 | 3 | Venue | stadium |

| category | landmarks | class 1 / 2 / 3 / 4 / 5 |
|---|---:|---|
| Worship | 19 | 1 / 1 / 8 / 8 / 1 |
| Government | 13 | 1 / 2 / 4 / 5 / 1 |
| Culture | 17 | 0 / 4 / 8 / 5 / 0 |
| Tower | 7 | 0 / 1 / 0 / 5 / 1 |
| Business | 20 | 0 / 0 / 1 / 3 / 16 |
| Palace | 9 | 0 / 2 / 2 / 5 / 0 |
| Monument | 17 | 2 / 6 / 9 / 0 / 0 |
| Square | 3 | 1 / 1 / 1 / 0 / 0 |
| Venue | 3 | 0 / 0 / 1 / 1 / 1 |
| total | 108 | 5 / 17 / 34 / 32 / 20 |

## 4. A buff per category

Only channels from 1.1. Values are the class 3 rows. **Class scaling: amounts x 0.5 / 0.75 / 1 / 1.25 / 1.5 for
classes 1..5, radii fixed** (rounded, at least 1), so a category is 5 rows per table and 45 types in all. Land value
and valve rows count per footprint cell and most landmarks are 5x5 (25 cells), so "5x5" sizes below are 25 x the row.

| category | land value per cell | aura radius, amount | crime radius, amount | pollution | valves per cell | idea |
|---|---|---|---|---|---|---|
| Worship (19) | 20:R, 5:C | 15, 3 | 10, -10 | | 3001: 500 | calm, homes want to be near |
| Government (13) | 10:R, 25:C | 20, 4 | 25, -25 | | | order and approval, like City Hall |
| Culture (17) | 15:R, 15:C | 20, 2 | | | 3001: 1500 | the Museum's land value row, more residential room |
| Tower (7) | 5:R, 20:C | 20, 1 | | | 5000 demand 8, 5001: 500 | visitors: commerce |
| Business (20) | 25:C, 5:I | | | | 5001: 1000, 5000 demand 4 | room for commerce to grow |
| Palace (9) | 30:R, 10:C | 25, 4 | 20, -15 | | 3001: 1000 | prestige address |
| Monument (17) | 15:R, 10:C | 20, 3 | | | 3001: 2000 | the Historic Statue's role |
| Square (3) | 30:R, 20:C | 10, 2 | | air -20, radius 10 | 5000 demand 4 | a park with shops |
| Venue (3) | 15:C | 20, 2 | 16, +10 | | 5000 demand 12, 3001: 1000 | crowds: commerce, a little crime (the Stadium's trade-off) |

Size against stock references (5x5, class 3 unless said):

| channel | this proposal | stock reference |
|---|---|---|
| land value | Worship 20:R x 25 = 500 stamped | Big Park 3x3: 450 stamped, peak +38 % of base R (`LAND_VALUE.md` 6). The probe's 100 x 25 = 2,500 was visible on the map |
| land value, largest | Palace class 4 (no Palace is class 5): 38:R x 25 = 950 | Quigley Castle reward: 100 all classes |
| aura | 20, 2..4 | City Hall 20, 3; Museum 20, 1; Big Park 8, 2; Quigley 30, 30 (probe: visible) |
| crime | Government 25, -25 | City Hall 20, -20; Courthouse 30, -30; Quigley 40, -80 |
| residential capacity 3001 | Monument 2,000 x 25 = 50,000 | the probe's row exactly: Madison cap 21 -> 19, ceiling +40 of 2,000. Historic Statue 10,000 (1x1), Stadium 5,000 a cell |
| residential capacity, smallest | Monument class 1 (Washington Monument 2x2): 1,000 x 4 = 4,000 | one Small Park: 250 |
| commercial demand 5000 | Venue 12 x 25 = 300 a month; Tower 8 x 25 = 200 | the probe's 500 a month moved Madison's bar from a median of about 1,100 to about 1,400 of 2,000 |
| commercial capacity 5001 | Business 1,000 x 25 = 25,000; class 5 37,500 | one airport cell 500; one road neighbour connection 12,000 (`PORTS_AIRPORTS.md` 1.3) |
| air | Square -20, radius 10 | Big Park -20, radius 10 |

A giant business tower is two to three road connections of commercial room. A Monument is one probe's worth of
residential room, which Madison felt as 2 points of cap. Nothing here reaches Quigley Castle (the strongest stock row)
and the largest land value stamp, a class 4 Palace, is under half of it. Business has 16 of its 20 in class 5, so it is the
category the 1.5 factor matters most for.

What the player sees: the stock data views (aura, land value, crime, pollution), the approval, land value, crime and
pollution graphs, the commercial bar and the residential cap. Proposed with the build: the landmark window's description
block gets one line per buff ("Effect: commerce +, residential room +"), from our language tables, as LMLOCK writes its
condition there.

Proposed defaults for the owner to pick: buffs on by default (a switch `SC3RESIZE_LMBUFF` / mods page row, off = no
retype and no rows), the class factors above, Atlantis Condominium (a residential tower) in Business because no
category adds homes (a residential row would be valve 3000 supply, which lowers residential demand: the opposite of a
buff).

## 5. Open

- Where the agent type name is printed, if anywhere (matters only for option c).
- The real unpatched stock exe on a city saved with LMBUFF: run here as the closest stand-in (mods off, nothing
  declared, section 6.4); the bare exe goes fullscreen, so it is on the owner's check list.
- Closed (round 2): placing from the window, bulldozing, the mods page and English (verify/lmbuff/RESULTS.md 10).
- The Tourist Promotion factor `150` in `[OrdinanceEffects]`: the valve month end multiplies it by last month's demand
  as a float; its scale was not read.
- EQ / LE through the museum and hospital capacity sums: a code channel, not proposed for this round.

## 6. Built (round 2026-12-01b, owner picks: as recommended)

Code: `re/harness/src/sc3resize_lmbuff.c` (+ the generated `sc3resize_lmbuff_tab.h`), the LANDMARK BUFF TYPES block in
`sc3mods.c` (export `sc3mods_lmbuff_types`), two calls in `sc3resize_lmlock.c`, the mods page row in `sc3resize.c`.
Data: netpack package `re/tools/netmod/examples/landmark_buffs` (150 rows), written with the C table by
`re/tools/lmbuff_pack.py` from `re/tools/lmbuff_keys.csv`. Importer: `buff=` in `bldimport_landmarks.ini`. Measurements:
`verify/lmbuff/RESULTS.md` 4-9.

### 6.1 Three things the static plan missed (all measured)

1. **The attrib caches its agent type object.** SIMGEOM `sc3_building_occupant_load_props` `0x1002286f` stores the
   type (prop 0x65) at `this+4` and right after it `this+0x2c = sc3_geom_get_id_manager()->vt+0x1c(type)`
   `[CONFIRMED @ 0x1002286f]`. On the attrib interface (`this-4`) that is `+0x30`. Every occupant copies the pointer to
   occupant `+0x18` (object `+0x1c`), and the simulation runs an occupant's layer manipulators from it (SIMCITY
   `sc3_simcity_simulate_group` `0x1000e93f`, called by `sc3_simcity_iterate_registry` `0x10001914`). Measured with the
   type dword changed alone: the four Madison landmarks reported 18123 / 18133 / 18134 / 18193 from vt+0x88 but were
   simulated as 18043 / 18030 / 18036 / 18002, so no valve row ran (`lmbuff_bind_probe.py`: the agent type pointer at
   occupant +0x18 equals attrib +0x30). The retype now sets both, after checking that +0x30 holds the stock type's
   object. Land value, aura, crime and pollution read vt+0x88 and were not affected.
2. **Live rows with no saved row are not a mismatch** (section 1.1 corrected). Crime (SIMSERV `0x10007635`) and
   pollution (SIMECO `0x10007680`) keep the saved stamp map when every saved row equals its live row; a city saved
   without our rows therefore never stamped them, and a later bulldoze would have subtracted what was never added.
   LMBUFF turns the one instruction that clears their restamp flag into nops (`0x1000776e` `80 65 f0 00`, `0x100077d7`
   `80 65 e8 00`): both always take the stock mismatch branch (clear, replay every occupant). Measured: before, no
   landmark stamp ran at load (`lmbuff_stamp_probe.py`, Seoul); after, every landmark's crime and pollution stamp ran.
3. **The type getter sits behind a jmp thunk** (attrib vt+0x50 in the cache's objects points at `e9 rel32` in front of
   SIMGEOM `0x1001b405`); and SIMGEOM is relocated in this process (seen at 0x03650000..0x03800000). The retype follows up
   to two jmps and accepts `mov eax, [ecx+d8]; ret`, and writes at d8 only when the getter returns that dword.

The retype also writes the cache summary vector's type copy (SIMINIT `0x1000c428` entries, type at +0xc, found at cache
+0x28 by shape), so the by-type lookup `0x1000cc22` agrees. It runs once, from sc3resize's start-up thread as soon as the
loader has declared the 45 types and the attrib cache stops growing (about 2.4 s, before the first city), with the
building layer's two Init slots wrapped as the fallback.

### 6.2 What is on, and where

| piece | where | switch |
|---|---|---|
| 45 types 18111..18195 declared | sc3mods.c, LoadRegistry `0x0040bc80` / `0x0040bccb` (the reward types' hooks), every run of the loader | none (`SC3MODS_DECLARE=0` test only) |
| retype (attrib type dword, attrib +0x30, cache vector) | sc3resize_lmbuff.c `lmb_retype` | `[buildings] lmbuff=0`, `SC3RESIZE_LMBUFF=0`, mods page row "Landmarks: effects" |
| crime / pollution restamp on load | SIMSERV `0x1000776e`, SIMECO `0x100077d7` (4 nops each) | the same |
| Effect line | label obj+0x58 after the stock selection `0x10069029`; SIMUI `0x1006759f` when LMLOCK is off, LMLOCK's `lml_select` when on, LMSEL's `g_lms_after_select` for its own call | the same |
| rows | netpack package `landmark_buffs` in sc3netmod's overlay SYS.PAK | LMBUFF stays off when sc3netmod is not loaded or the ledger lacks the package |

Route for the rows: the overlay, not the loader's own ini. The five tables are read by layer StaticInit in four DLLs
through module-local `cRZString` callbacks; feeding them from code would mean five call-site hooks with their own
timing. The overlay is read by the stock loaders exactly as the milestone 1 probe measured, the rows sit on types only
LMBUFF gives to buildings (with LMBUFF off no building has them, so no value changes), and the release already installs
packages this way (`landmark_petitions`). The cost: LMBUFF needs sc3netmod and the package, and checks both.

### 6.3 Save and stock (measured, section 9 of RESULTS)

A Madison copy loaded with LMBUFF on and saved holds the four landmarks with types 18123 / 18134 / 18133 / 18193 in its
occupant records. Opened with LMBUFF off: the landmarks run as 18043 / 18036 / 18030 / 18002. Opened with every mod off
and nothing declared (`-Stock`, `SC3MODS_DECLARE=0`): all four records were created from their keys (SIMGEOM `0x10003731`
returned 1), the City Planner's occupant-inserted handler (`0x1000b32a`, where an undeclared type faults) ran 23,240 times
and the game was still running after 60 s. Opened again with LMBUFF on: 18123 / 18133 / 18134 / 18193 again.
