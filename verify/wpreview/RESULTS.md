# wpreview: the road drag preview across water (round 2026-12-09 part 3)

Child stream "wpreview", pendtests finding 7. Branch child/wpreview from main e6fed48e, workspace `dev\wpreview\{wt,tree,inst}`.
Game: the dev tree, windowed 800x600, posted window messages and Frida jobs only, harness claimed and released, one game at a
time, every PID mine. City: fresh copies of Roadless Paradise (`wp_lab.sc3`) per run. Drivers (new, `verify/wpreview/work/`):
`wp_probe.py` (the held Road tool's compute through the path vtable slot, so roadmenu and FBWATER both run; per row red cells
and the log lines), `setup.sh` (tool, width by TAB, force mode), `case.sh` (posted hold = preview picture, release = built
picture), `runall.sh` (the 14 cases below, run under test-slot), `tab.py`. Log of the run: `work/runall.log`.
Pictures (JPEG, local, not committed): `owner_shots/<case>_pair.jpg` = preview mid-drag (button held) on the left, the result
after the release on the right; the single `_preview` / `_built` frames are there too.

## Verdict

The preview already used the same rule as the commit. No row was previewed without the bridge allowance, and the rows were not
previewed before the span was known. FBWATER's detour runs in the preview too. Every drag measured showed one of two things. Either
the preview was valid and the release built it, or the preview was red and the release built only the cells that were not red:
nothing for an Avenue / Boulevard, the land cells for a Road. The red pendtests saw appears while the drag END is over water, or
fewer than 4 land cells past it with Force bridge off, or where a side row starts / ends on water on an angled shore. Releasing
there builds nothing, so the red was right.

What misled was the **reason**: it named the terrain of the first red cell, not the rule. So it read "agua" for a water cell
refused by the 4-land-cells rule, and "regla de la calle" for a dry cell refused after a cell sloped across the drag. A single
road gave no reason at all. Fixed in a new sc3resize block **WPREVIEW** (`SC3RESIZE_WPREVIEW=0` off), with a read-only
FBWATER test exported from sc3netmod. Codes, painting, cost and commit are unchanged.

## 1. Cause (RVAs)

- Each row of a drag is the stock drag compute `FUN_1000488d` (path vtable 0x1002c3e8 +0xc), and with Force bridge on the
  FBWATER detour at its entry lifts it (`verify/lowbank/RESULTS.md` 2a). roadmenu's `rdm_compute` calls the same slot once per
  extra row and then for the dragged row. It refuses the band (every cell 0x24, return 0) when any row holds a non-0x23 cell.
  The tool then sets +0x38 and Apply posts refusal 0x1e: nothing is built. A valid band goes to `rdm_build94`, one stock
  +0x94 per row, and is built. `FUN_10014a23` builds only 0x23 cells `[CONFIRMED @ 0x10014a23]`. So the preview IS the commit
  input.
- Measured through the slot with `wp_probe.py` (Avenue, rows 70 / 71, water x 74..91 on row 71):
  Force off: end 90 / 92 / 93 red, 95 / 96 valid (stock rule a: 4 land cells past the water). Force on: end 90 red ("an end
  cell is water, stock"), 92 / 93 lifted, valid. Real posted holds then releases gave the same answers (cases below).
- The reason: `rdm_reason` (sc3resize_roadmenu.c) tests the first red cell's slope (`0x100108da`), then water
  (terrain vt+0x54), then the cell test `0x10010731`, else "regla de la calle". Under stock rule a, the red starts at the first
  water cell, so it says "agua". Under rule b (`0x100050b1..0x100052d8`, lowbank 1.1) the first cell passes, so the reason
  falls through to "regla de la calle" for the second cell. Example measured: (39..43, 68), corners of (39,68) 81/81/82/82.
- "Is the refusal right?" Yes. An end cell on water is refused by the stock compute and by FBWATER (an approach needs land, lowbank 4), and the
  commit builds nothing there. A dry end on a shore cell is fine (73..92 on row 71 lifted and built a forced bridge, test tA).
  A slope end with no water crossing is refused by stock rule b in both modes (FBWATER only lifts drags that cross water).

## 2. The fix

`re/harness/src/sc3resize_roadmenu.c`, block WPREVIEW (header comment above `wpv_reason`):
- `wpv_reason` reads the row's own point vector right after its compute and names the rule:
  - the row crosses water and starts / ends on water: "empieza / termina en el agua (celda x,z): un puente necesita tierra en
    los dos extremos";
  - Force bridge on, FBWATER kept the stock answer: occupant on the line, fewer than 9 cells, not one straight line, funds;
  - otherwise the stock bank rule: "un puente necesita 4 celdas de tierra antes y después del agua (hay N y M)", or "la
    celda x,z tiene pendiente de costado", or an occupant (cell test 0x10010731 on a dry cell), plus "(se puede con Forzar
    puente)" when FBWATER's test would lift that row;
  - no water: "pendiente de costado en la celda x,z: la calle tiene que ir a lo largo de la pendiente" (a cell up to the first
    red one whose vertex pair across the drag differs), or the occupant;
  - anything else keeps `rdm_reason`.
- Avenue / Boulevard: "No se puede: fila N: ...". When the dragged row is red, it names its own reason, not a side row's.
- Road width (single road): the same reason on the cost label line when part of the drag is red, "Las celdas rojas no se
  construyen: ...", or "No se puede: ..." when nothing is valid. Rail is untouched (its path is not the road path).
- `g_rdm_why` 160 -> 200 chars (the label line holds 200).

`re/harness/src/sc3netmod_forcebridge.c`, FBWATER part only (agreed with zcross, who owns UNDER / FBUNDER2 / UBADJ, fb_prepare,
fb_col*, FBPIPEMOVE): `fbw_compute` split into `fbw_check` (the same tests in the same order, returns a code and a cell) +
`fbw_compute` (lifts on `FBW_LIFT` exactly as before), and the export `sc3_force_bridge_water_why(path, st, en, &x, &z)`
(read-only, -1 FBWATER off, -2 multiplayer session). The only behaviour change: a drag with no water or no red cell now
returns before the straight-line test, so it no longer logs "path is not the straight line" while hovering on land.

Texts: 13 new keys `resize.wpreview_*`. es / en by `sc3lang.py extract`, de / fr / it / nl / sv by `sc3lang.py merge`
(machine translation, marked for review in the tables, the box names match each table's `resize.roadmenu_bridge`).
`sc3lang.py check`: 881 keys, 0 missing, 0 unknown, 0 format mismatches in all 7 tables.

## 3. Checks in game (14 cases, one run, `work/runall.log`; pictures `owner_shots/<case>_pair.jpg`)

| case | drag | preview at the release point (label line) | after the release |
|---|---|---|---|
| c01 road x, Force off, stock site | (68..96, 70) | all 29 valid, no reason line; mid-drag end 91: "termina en el agua (celda 91,70)", end 94: "4 celdas ... (hay 6 y 3) (se puede con Forzar puente)" | stock bridge, Viaducto con farolas $1,800 |
| c02 road x, Force off, 2 land cells past the water | (66..91, 75) | 66..72 valid, 73..91 red: "Las celdas rojas no se construyen: un puente necesita 4 celdas de tierra antes y después del agua (hay 7 y 2) (se puede con Forzar puente)" | road on 66..72 only |
| c03 road x, Force on | (66..91, 77) | all valid (FBWATER lifted) | forced bridge, span 70..87, $1,800 |
| c04 avenue x, Force on | (64..91, 80/81) | all 56 valid; mid-drag end 88: "fila 1: termina en el agua (celda 88,80)" | 2 of 2 rows, forced, $2,000 per row |
| c05 avenue x, Force on, end on water | (64..88, 84/85) | all red: "No se puede: fila 1: termina en el agua (celda 88,84): un puente necesita tierra en los dos extremos" | nothing built, funds unchanged |
| c06 boulevard x, Force off, stock site | (78..102, 17..19) | all 75 valid | 3 of 3 rows, Puente de piedra con torres $1,000 per row |
| c07 boulevard x, Force off, short far bank | (78..96, 22..24) | all red: "fila 1: un puente necesita 4 celdas ... (hay 5 y 2) (se puede con Forzar puente)" | nothing built, funds 12,041 unchanged |
| c08 boulevard x, Force on | (78..96, 27..29) | all 57 valid (3 rows lifted) | 3 of 3 rows, forced, $1,100 per row |
| c09 road z, Force off, stock site | (32, 43..58) | all valid; mid-drag end 55: "(hay 4 y 1)", end 57: "(hay 4 y 3)" | stock bridge, estatuas $800 |
| c10 avenue z, Force on, beside c09's bridge | aimed (32, 44..57), landed (33,45)->(32,57) | all red: "fila 1: Forzar puente cruza solo en línea recta"; mid-drag (33,45)->(33,56): "fila 2: empieza en el agua (celda 34,45)" | nothing built |
| c11 avenue z, Force off | (61, 66..77) | all red: "fila 1: 4 celdas ... (hay 4 y 3) (se puede con Forzar puente)" | nothing built |
| c12 avenue z, Force on | (61, 66..77) | all 24 valid | 2 of 2 rows, forced, obeliscos $400 per row |
| c13 avenue, slope end, no water | (39..43, 68) | all red: "fila 1: pendiente de costado en la celda 39,68: la calle tiene que ir a lo largo de la pendiente" | nothing built |
| c14 road, slope end, no water | (39..43, 68) | 39 valid, 40..43 red, same reason as "Las celdas rojas no se construyen: ..." | road on (39,68) only |

Must-still-hold checks:

| check | result |
|---|---|
| commit unchanged | every row above: valid preview = built, red preview = not built (Road: the valid cells built) |
| cost label | the cost line is unchanged; the reason is the line under it (pictures) |
| single road / rail previews | road codes unchanged (same red cells as before the change, c02 / c14 against the first scans); rail (60..92, 90) and (61..90, 90) force 0 / 2: same codes, FBWATER lift as before, no WPREVIEW line |
| FBWATER after the split | the same drags lift / keep as before the split: 68..93 / 92 lifted, 68..90 "an end cell is water", 73..92 on row 71 lifted, (32, 44..57) row 33 end water |
| forced tunnels, Roads panel untick | no forcetunnel or panel code changed; after the forced builds of the first session (tA single road, tB avenue) the log reads `ROADPANEL> force bridge unticked after the build` (runall sets the mode again before every case, so its log does not show it) |
| off switch | `SC3RESIZE_WPREVIEW=0` (fresh city): `WPREVIEW> off`, the same codes, the old reasons ("fila 2, celda 74,71 (agua)", "fila 1, celda 40,68 (regla de la calle)"), no single-road line |
| multiplayer | from the code, not run: the label is local; in a session the export returns -2, so no Force bridge hint (the box is greyed there); `fbw_compute` still stays out of a session. WPREVIEW paints nothing, so a session record is unchanged |
| texts | `sc3lang.py check` 0 missing in 7 tables |

## 4. Not done / limits

- **Forced planner refusals at the release** (ridge, pipes / subway under an approach, an occupant under the span or beside an
  approach, a column on a network) are still only a dialog at mouse-up after a valid preview. The preview would need a
  read-only pass of `fb_prepare`, which keeps global plan state and opens refusal dialogs. That code is zcross's part this round.
  So the hint "(se puede con Forzar puente)" means FBWATER's test lifts the row, not that the planner will accept it.
- Not run on a 1024 map. The block has no map-size constant (terrain calls and the in-map check vt+0xd0 are the game's).
- Observed, not changed: a single road whose preview is partly red charges the whole drag. c02 cost $260 = 26 cells x $10 for 7
  cells built; c14 cost $50 for 1 cell. The cost label shows the same figure, so the label matches the charge. Not compared with
  the stock game.

## 5. Files

Worktree `dev\wpreview\wt` (uncommitted): `re/harness/src/sc3resize_roadmenu.c` (WPREVIEW), `re/harness/src/sc3netmod_forcebridge.c`
(FBWATER split + export), `re/harness/lang/{es,en,de,fr,it,nl,sv}.txt` (13 keys). MAIN, all **new**: `re/sessions/STATUS_wpreview.md`,
`verify/wpreview/RESULTS.md`, `verify/wpreview/work/{wp_probe.py,setup.sh,case.sh,runall.sh,tab.py,runall.log,grid1.json}`.
Local only: `verify/wpreview/owner_shots/`.
