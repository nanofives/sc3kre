# moderntrain: modern trains after a city year (round 2026-12-02, Simtropolis feedback)

Pitouk 2026-12-01: "the game keeps the old locomotive appearance even in the years past 2000 ... a steam locomotive pass
by a nuclear fusion power plant ... any way to get a more modern locomotive after 1960?"

Verdict: the stock game has one locomotive (vehicle 59, sprite 11994, a streamlined steam engine with coal tender 60) and
no era switch for any automaton. Built: sc3simrun MODTRAIN, which from city year 1960 (ini) builds surface trains from
the game's own subway electric unit (vehicles 89 / 92, sprite 18098) and the stock freight cars. No new art, no data
file changed. Code path and data: `re/analysis/TRAINS.md`.

## How the game picks train art (RVAs)

1. Rail end cap occupant (17002) inserted -> train producer, attrib `DAT_10033054` = `Res/TRNPROD.IXF` inst 1
   (STRTSIM `0x10013ac3`, `0x100179c5`, parser `0x10017b12`).
2. Producer tick `0x10017a36` -> CreateATrain `0x100175c9` (call at `0x10017a4c`): one of 4 train types at random, every
   one led by vehicle 59; vehicles created by id through `0x1001751e`.
3. Vehicle id -> `SSimData/VATTRIB.IXF` record -> anim sprite key (`ANSPRATT.IXF`) -> `Sprites/00000006_Vehicles.DAT`.
4. City year: `cISC3City` vt+0x1e4 = SIMCITY `0x100052fd` GetDate(&month, &day, &year).

## Options with cost

| option | art | cost | state |
|---|---|---|---|
| A. subway electric unit + stock freight cars from a year | none (game's own) | 1 day | **built** |
| B. A + the train sound on the lead unit (new VATTRIB record through the overlay) | none | about half a day | not built |
| C. own or CC0 diesel / electric locomotive through the importer pipeline (144 frames + VATTRIB + ANSPRATT records) | new | several days + an art source | not built |
| D. recolour the steam engine (`sprite_patch.py --import-png`) | edit of EA art | small | not built: keeps the steam shape |

## What was built

- `re/harness/src/sc3simrun_modtrain.c` (new, included by `sc3simrun.c`): the `call` at STRTSIM `0x10017a4c` goes to a
  wrapper. Year >= cut-off: attrib +0x20..+0x28 point at the mod's table for that one call and are put back after it
  (`__finally`). Otherwise the stock call. Byte checks: the call target and the CreateATrain prologue; on a mismatch it
  logs `NOT armed` and leaves the site alone.
- Modern table: EMU x2 (89 + one 92 + 1..5 of 92), freight (89 + 1..4 of tanker / lumber / pipe + 1..5 of boxcar /
  gondola), freight (89 + 1..4 of tanker / pipe / lumber). No tender, caboose or 1930s coaches. Two of four types carry
  passengers, as stock.
- Switches: `simrun.ini [modtrain] enabled=1 year=1960`; env `SC3SIMRUN_MODTRAIN=0` (stock, site untouched),
  `SC3SIMRUN_MODTRAIN_YEAR=<n>`. Exports `sc3simrun_modtrain(out[6])`, `sc3simrun_modtrain_year(y)` (live A/B).
- Mods page: row "Trenes modernos (1960+)" / "Modern trains (1960+)", last in Funciones / Features, default on
  (sc3resize `k_mt_rows`, env `SC3SIMRUN_MODTRAIN`). Feature rows 15 -> 14 px so the 19th row fits (column ends at 350,
  the left column at 364 is still the longer one, notes and city checkbox did not move). Key `resize.mt_modtrain` in all
  7 tables; `sc3lang.py check`: 466 keys each, 0 missing, 0 unknown, 0 format mismatches, 0 outside cp1252.
- Tracker: STRTSIM `0x100175c9` C3, `0x10017b12` / `0x10017a36` / `0x100179c5` / `0x10013ac3` C2.

## Checks (dev tree `dev/moderntrain/tree`, Berlin 2067, windowed 800x600, posted input and frame dumps only)

| run | setup | result |
|---|---|---|
| 1 | `SC3SIMRUN_MODTRAIN_YEAR=9999`, `SC3SIMRUN_RESUME=1` | `### MODTRAIN: on ... armed=1`; first 3 trains `city year 2067, cut-off 9999: stock`; steam engine + tender + cars at the station (138,123) |
| 1 | `sc3simrun_modtrain_year(0)` live | `cut-off year 9999 -> 0`; trains 4..18 `modern`, faults 0. EMU units coupled on the track through the station; freight trains led by 89 with tanker, pipe, boxcar and gondola cars on the second track; trains stop and start as stock trains do (watched 64 s) |
| 1 | mods page, Spanish | row ticked, last in Funciones, nothing overlaps; untick + OK: `MODTOGGLE> SC3SIMRUN_MODTRAIN off at the next start`, `sc3mods.ini [env] SC3SIMRUN_MODTRAIN=0` |
| 2 | restart, no year env | sc3mods.log `[env] SC3SIMRUN_MODTRAIN=0 (sc3mods.ini)`, sc3simrun `### MODTRAIN: off (stock trains ...)`; page shows the row unticked; tick + OK: `SC3SIMRUN_MODTRAIN on at the next start`, key removed |
| 3 | restart, defaults, `SC3MODS_LANG=en` | `### MODTRAIN: on, from year 1960 ...`, first train `city year 2067, cut-off 1960: modern`; English page row "Modern trains (1960+)" fits |

Not checked: a city before 1960 (the cut-off 9999 arm runs the same comparison on the stock side); the lead unit's sound
(not listened to: its id 169 has no line in AUDIO.INI); the other 5 languages' captions on screen (de / fr / it / nl / sv
are 22..28 characters, each shorter than the longest row caption already in that table, 31..36).

## Pictures (`MAIN\verify\moderntrain\owner_shots\`, gitignored, game screenshots)

- `01_before_stock_2067_steam.png`, `01_before_crop_x2.png`: stock, Berlin 2067, steam engine at the station.
- `02_after_emu_2068.png`, `03_after_emu_2069.png`, `03_after_crop_x2.png`: the electric unit through the same station.
- `04_after_freight_and_emu_2073.png`, `05_after_two_trains_2073.png`, `06_after_sequence_crops.png`: freight led by the
  electric unit and an EMU on the other track.
- `07_modspage_es.png`, `08_modspage_es_off_read_from_ini.png`, `09_modspage_en.png`: the mods page row.
