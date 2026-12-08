# Low-bank Force bridge: exact repro from the rel1208 smoke (2026-12-08)

Build: the staged files of sc3mods-2026-12-08 from main 863b205d (`stage/release_1208`, tree `dev/rel1208/tree`).
City: `Roadless Paradise.sc3` copied to `R8_Roadless.sc3` (fresh, loaded from the command line). Windowed 800x600,
rotation 0, zoom 2, camera on (82,70). Posted input: `re/tools/roadmenu_drive.py press 71,70 94,70 6,3` then
`roadover_drive.py release 94,70` (helper `verify/mods_release_1208/work/bcase.sh`). Logs: `verify/mods_release_1208/logs/road/`.

Site: rows z 70 and 71, water x 74..91 on both rows (18 cells, long suspension band), land x 71..73 and 92..94
(`work/water_w2.txt`, from `re/tools/netmod/spb_water.py`). The strict finder (`spb_water.py --spans 18-40 --width 2`)
reports no valid stock bridge site there: the game's own bridge rule does not accept these banks.

| # | mode | Force bridge | drag | result (sc3resize.log / sc3netmod.log) |
|---|---|---|---|---|
| 1 | Avenida | off | (71,70) -> (94,70), press below-right = side (0,1), rows 70 + 71 | growing preview: up to (73,70) `6 points, 6 valid, ok`; from (75,70) on `0 valid, REFUSED No se puede: fila 2, celda 74,71 (agua)`; release: same refusal, nothing built. Expected (stock rule, force off) |
| 2 | Avenida | **on** (panel box ticked, picture `work/shots/fb2.png`) | same | identical lines: `... 2 rows, 48 points, 0 valid, REFUSED No se puede: fila 2, celda 74,71 (agua)` at 764764 ms and 764964 ms. **No forcebridge line at all** in sc3netmod.log: the road panel's row check refuses before the forced plan runs |
| 3 | Calle | **on** (box still ticked from case 2: it stays ticked across tool re-selects, as `fb2.png` shows; the next click unticked it, `fb3.png`) | (71,70) -> (94,70) | no ROADMENU refusal line, no `forcebridge: net ...` / `ends ...` line. Built 3 cells only, read back: (71,70) 11225, (72,70) 29, (73,70) 27001 (a road to the bank, nothing on the water) |

Controls in the same session, same build:
- Force bridge on land works: (45..57, z 24) -> `forcebridge: ends 82 / 82 ... deck surface 80`, built; (100..119, z 64) -> span 12, built.
- Avenue over water where the stock rule accepts the banks works with force off: (17,133) -> (34,133) (arch, 9 water cells), (102,48) -> (113,48) (plain, 2 water cells): `question 0x28B asked once for 2 row(s)`, built, SPB one-piece.
- Earlier attempts at rows 4/5 (x 9..36) missed: the drag landed on (25,15) (map edge, posted-pixel mapping), not a valid case.

Not measured: where the water / bank altitudes are on rows 70 / 71 (no height read), and whether case 3 reached
forcebridge's slot at all (no log line either way).
