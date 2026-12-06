# placehints5 RESULTS (2026-12-06): water source verdict + rail-to-subway interchange verdict

Owner: "i want water installations to highlight whether the place where i will install them will be valid or not" and
"subway to train interchange should have an indicator when it's valid and will be useful".

Build: `dev\placehints5\inst\sc3resize.dll` from child/placehints5 (main 9ec361aa + this stream), windowed,
`SC3RESIZE_PLACEHINTS_LOG=1`. Posted input only: tools armed through the game's own calls (`caphint_drive.py tool`,
menu command 0x10004009 for Rail-to-Subway), posted mouse moves, posted VK_SHIFT, frame dumps. No real mouse, keyboard
or foreground. Code and every RVA: `re/harness/src/sc3resize_waterhint.c` (header comment).

## What the player sees

While the tool is held, before the click, the footprint is coloured and the cost label gets one verdict line (always,
no Shift). With Shift: output figures and the rule. When the stock tool refuses the spot (red, buildings in the way),
the line starts "No se puede construir aqui (...)" so the verdict is not read as "you can place it".

| building | rule (game's own) | green | red |
|---|---|---|---|
| Water pump 12810 | fresh water on the 3x3 ring: full; on the 5x5 ring: WaterPumpDistanceFactor % (20 here); else 0 | "bombeara (agua dulce al lado)" / "bombeara al 20% (agua dulce a 2 celdas)" | "SECA, no hay agua dulce a 2 celdas" / "SECA, agua salada: necesita una planta desalinizadora" |
| Desalination 12830 | salt water on the ring round its 3x3 | "producira (agua salada al lado)" | "SECA, agua dulce: aqui sirve una bomba..." / "SECA, no toca agua salada" |
| Water tower 12840 | no water test | "el tanque no necesita agua al lado" | (never) |
| all three | output x (max - water pollution at the cell) / max, 0 without power | "... N% menos por contaminacion" | "SECA, el agua esta demasiado contaminada" |

Shift detail: "produce N de CAP | necesita energia" (power is not judged before placement: an empty cell has none).
Treatment plant 12820 is not a water source in the game (FUN_1000dff3) and keeps its land value hint only.

Rail-to-subway (12361), three states from the SimTransit rule (STATION_RULE.md 2: a trip leaves by the network it did
not come in on, any side of the footprint, corners excluded):

| state | colour | line |
|---|---|---|
| not an interchange | red | "Transbordo: NO, no toca la via (solo estacion de metro)" / "...no toca el metro (solo estacion de tren)" / "...ni via ni metro" |
| valid, unused | tool colour | "Transbordo: valido sin uso, la via (el metro) no lleva a otra estacion ni al borde" |
| useful | green | "Transbordo: SI, tren y metro llevan a otras estaciones" |

Placed ones: the "?" dialog gets a row "Transbordo: ..." (red unless useful), from STATIONWARN's own scan.

## Checks (in game)

| case | log / result | picture |
|---|---|---|
| Berlin pump sweep, 130 spots | full / 20% / 0 by ring exactly as 0x1000f771; output scaled by pollution (e.g. 1433/11000 -> 260 of 300) | |
| Berlin pump, river next to it | green, "bombeara (agua dulce al lado)", output 1500 | `A1_pump_full` |
| Berlin pump, water 2 cells away | "al 20%", output 300 | `A2_pump_ring2` |
| Berlin pump, inland | red, "SECA, no hay agua dulce a 2 celdas" | `A3_pump_dry`, Shift `A4_pump_dry_shift` |
| Liverpool pump at a lake, placeable | green ghost, "9% menos por contaminacion", output 1363 | `E1_pump_fresh_full`, `E2_pump_fresh_ring2` |
| Liverpool desal at fresh water | red, "agua dulce: aqui sirve una bomba" (stock also refuses: "No se puede construir aqui") | `E3_desal_fresh` |
| same spots, LAB salt (below) | pump red "agua salada: necesita una planta desalinizadora"; desal "producira", output 4634 | `F1_pump_salt`, `F2_desal_salt` |
| desal, Shift | verdict + "produce 4670 de 5000 / necesita energia" + land value; CAPHINT group kept | `F3_desal_salt_shift` |
| desal inland / tower | red "no toca agua salada" / tower "no necesita agua al lado", 548 of 600 | `D3_desal_inland`, `F4_tower` |
| Berlin Rail-to-Subway next to rail + subway | green, "SI", log rail 1/1 subway 1/1 state 2 | `B1_xfer_useful` |
| one row off the rail | red, "no toca la via (solo estacion de metro)" | `B2_xfer_subway_only`, Shift `B3_...` |
| placed one at (141,124), "?" | row "Transbordo: Si, tren y metro llevan a otras estaciones"; stock shows 623 passengers a day | `C1_query_xfer` |

LAB salt: Liverpool has no salt flag at all (scan of the SIMECO bit: 0 blocks; the stock salt rays flagged nothing and
the city predates SALTFIX). For the salt cases the bit was set in memory on the whole map (`re/tools/ph5_saltset.py`, raw
write, never saved). SALTFIX on / off only changes how that bit is written (new terrain, "Recalcular agua salada"); the
hint calls the game's own ring scan 0x1000f57d, which reads the bit, so it follows both.

## Not shown in game (static only)

- The "valid, unused" interchange state: no rail-subway site with a dead-end network was found in Berlin. It is the same
  flood as placehints4's "0 trips" text (ph_station_dest), run per network without bus stops.
- 1024 map: the ring scan and the flood are size-independent (flood buffers sized W x H), not run on a 1024 city.
- Multiplayer: display only. Placement is the stock Place call, which the session already replays.

## Found on the way (fixed, owner did not report it)

- A Shift press re-posted the label without the tool, so CAPHINT's "city has + this adds" group vanished while Shift was
  held (ph_shiftmsg left g_ph_reptool NULL). Fixed in the same block (`F3` shows it kept).
