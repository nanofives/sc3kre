# STATUS placehints5 (round 2026-12-06)

## goal
1. Water buildings: while the tool is held, show whether the spot will produce water (green / red + reason, output on Shift).
2. Rail-to-subway station (12361): valid / useful indicator while placing, and on placed ones through stationwarn.

## verdict + deciding RVA
DONE, merge-ready (2026-12-06).
- Water rule = SIMUTIL `0x1000f771` (per-tick output) + ring scan `0x1000f57d`, dispatch `0x1000dd9f`:
  pump 12810 (type 3): fresh water on the 3x3 ring = full WaterPumpCapa; else on the 5x5 ring = WaterPumpDistanceFactor %;
  else 0. Desalination 12830 (type 5): salt water on the ring round its 3x3 = full DesaltPlantCapa, else 0. Tower 12840
  (type 2): no water test. All: 0 without power at its cell (PowerLayer vt+0x34) and scaled by (max - water pollution) / max
  (SIMECO vt+0x5c / vt+0x88). Treatment plant 12820 is not a source (FUN_1000dff3).
- The preview calls `0x1000f57d` itself on the plumbing layer (city vt+0x154), so SALTFIX on / off is followed exactly.
- Interchange: SimTransit `0x10007f87` / `0x10007fe9` (out by the other network than it came in on), ring = footprint
  grown by 1, corners excluded, any side (STATION_RULE.md 2).

## built
- `sc3resize_waterhint.c` (new): WATERHINT + XFERHINT. Verdict line + footprint colour always, detail on Shift.
- placehints.c: label shows the verdict group, sethint prefixes verdict + detail, dest flood with a no-bus-stop mode,
  hooks into ph_bprev / ph_station. stationwarn.c: one "Transbordo:" row in the "?" dialog of a rail-to-subway station.
- When the stock tool refuses the spot the line starts "No se puede construir aqui (...)".
- Fixed on the way: Shift re-post dropped CAPHINT's group (ph_shiftmsg set no g_ph_reptool).
- Build OK (sc3resize.dll 876,544 bytes). sc3lang check: 677 keys, 0 missing in all 7 tables.

## proven game-side vs static only
- Game-side (verify/placehints5/RESULTS.md, 16 JPEGs in owner_shots): pump full / 20% / dry by ring and the pollution
  scale (Berlin 130-spot sweep), pump and desalination on fresh and on lab salt (Liverpool, salt bit set in memory),
  tower, Shift detail, stock-refusal prefix, interchange useful (green) and subway-only (red), "?" row on a placed one.
- Static only: interchange "valid, unused" state (no dead-end site found), 1024 map, multiplayer (display only).

## owner calls
- Validity colour + one verdict line always, output figures on Shift (brief default).
- Reduced-output pump (water 2 cells away) is green too; the line says the %.
- Interchange states: red = not an interchange (touches only one network or none), tool colour = valid but one side
  leads nowhere, green = useful. A bus stop next to it does not count as "useful".
- No new mods-page row: the page has no free row; "Ayudas al colocar" (SC3RESIZE_PLACEHINTS) turns both off, env
  SC3RESIZE_PLACEHINTS_WATER=0 / SC3RESIZE_PLACEHINTS_XFER=0 for each.
- Power is not judged before placement (an empty cell has none): the detail says "needs power".
- Multiplayer: display only, the placed building is the stock Place call, nothing to replay.

## blocked on
- nothing

## files owned (worktree dev/placehints5/wt)
- re/harness/src/sc3resize_waterhint.c (new, needs git add -f: re/harness is ignored)
- re/harness/src/sc3resize_placehints.c
- re/harness/src/sc3resize_stationwarn.c
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt
- re/tools/ph5_sweep.py, ph5_flags.py, ph5_salt.py, ph5_saltset.py (lab drivers, new)
- MAIN: re/sessions/STATUS_placehints5.md, verify/placehints5/RESULTS.md (owner_shots/ never committed)

## game-harness need
- one tree game, posted input + frame dumps.

## asks of other sessions
- none
