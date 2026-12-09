# underbridge2: roads and rail under bridge decks (round 2026-12-09, item 5)

Owner, 2026-12-09: "corregir la lógica para pasar caminos debajo de un puente".

Verdict: fixed for every bridge look the release builds (stone obelisks, statues, gate towers, the lamp viaduct, the
plain / suspension stock decks, the viaduct look, rail viaducts, one-piece avenue and boulevard decks, rail one-piece
decks), at every height the lab covers (ends level, 1, 2 and 3 apart, a valley 2 below), both axes, road and rail
under, both orders. What still cannot pass is refused before anything is built, with the reason in the Engineer's
Report. Nothing stops silently any more in the 192 measured cases.

Code: `re/harness/src/sc3netmod_forcebridge.c` (UNDER block), `sc3netmod_spbridge.c` (crossing rule),
`sc3netmod.c` (one line), package `bridge_underpass` 0.4.0 (ids 34000..34575 of the grant 34000..35999), art kit
`re/tools/netmod/ub_art.py`, lab `re/tools/netmod/ub_lab.py`. Analysis: `re/analysis/FORCE_BRIDGE.md` 4e.

## Method

`ub_lab.py` (Roadless Paradise copy, windowed game, Frida jobs on the game thread, no cursor): per case it shapes the
block's terrain with the game's vertex setter (SIMNTWRK FUN_1001a581), builds a forced bridge (Force bridge mode 2,
manager slot +0xf0 with the full drag line, the cost question answered Yes), then in mode 0 drags the other network
across one deck cell and one column cell (slot +0xf0, 7-cell line) and reads the cells. Verdicts: pass (crossing piece
on the deck cell, the network on both sides), stops (built on both sides, the deck kept: two dead ends), refused
(nothing built, a REFUSED line with the reason). Heights: L = 86, deck = L - 2 = 84 (the forced deck rule):

| profile | ends | ground under the crossing | drop (ground - deck) |
|---|---|---|---|
| level | 86 / 86 | 86 | 2 |
| up1 / up2 / up3 | 86 / 87, 88, 89 | 87, 88, 89 | 3, 4, 5 |
| valley | 86 / 86 | 84 | 0 |

Data: `verify/underbridge2/lab/` (plans `p_*.json`, results before `r_*.json`, after `a_*.json`, save dumps `s_*.json`).

## 1. Inventory before (release sc3mods-2026-12-08b code and packages, 160 lab cases)

Release looks (`r_c1.json`, 80 cases) and the game's own looks (decorated tables removed, `r_c2.json`, 80 cases).
Every cell is 2 cases (axis x and z) unless noted.

| look (span band) | deck pieces | under | level | ends 1 apart | 2 apart | 3 apart | valley | column cell |
|---|---|---|---|---|---|---|---|---|
| obelisks (1..5) | 32600 / 32601 | road, rail | stops | stops | stops | stops | stops | (not in the lab layout) |
| statues (6..9) | 32400 / 32401 | road, rail | stops | stops | stops | stops | stops | (not in the lab layout) |
| gate towers (10..17) | 32200 / 32201 | road, rail | stops | stops | stops | stops | stops | refused (column) |
| lamp viaduct (18+) | 88 / 11271 | road, rail | pass | pass | stops | stops | stops | refused (column) |
| stock plain (1..5) | 88 / 11271 | road, rail | pass | pass | stops | stops | stops | - |
| stock arch (6..9) | 18059..18070 | road, rail | stops | stops | stops | stops | stops | **stops** (18057 / 18067 / 18058 / 18068 not columns) |
| stock suspension (10..17) | 88, 11268, 11269, 82, 81 / z twins | road, rail | pass | pass | stops | stops | stops | refused (column) |
| stock long suspension (18+) | 11266, 11301..11304 / 16048, 16050..16053 | road, rail | stops | stops | stops | stops | stops | **stops** (towers 11300 / 16049 not columns) |

"stops" at 2 / 3 apart and in the valley: the log said `ground 88, deck 84: not 2 or 3 above, no crossing`, written
after the stock drag had built the road on both sides. "stops" on the stone decks: no log line at all (the deck id is
not in the table). Static (from the code, confirmed after the fix): a road under a 2- or 3-row bridge (one-piece avenue
/ boulevard) never got a crossing (`fbx_drag` checked the two cells beside one deck cell, and they were the other row's
deck); a real Rail tool drag stopped one cell before any road deck (below, cause 5). Lab artefact: one block
(statues / arch, valley, axis z) was refused at its approach by an occupant of the base map at (33,130), (44,130).

## 2. Causes (SIMNTWRK, image base 0x10000000; sc3netmod_forcebridge.c as of main 92e108a3)

1. `g_fbx` held 12 stock deck ids and `fbx_find` matched the exact id: every variant id (decorated, material, viaduct
   piers aside, one-piece forms 31003.., 32240..) and the stock long and arch decks were "not a deck", so slot +0x158
   (FUN_10014939 wrapper) kept the stock stop and `fbx_drag` wrote nothing.
2. `fbx_drop_ok` accepted a drop of 2 or 3 only (the two art sets 30100..30143), and `fbx_make` checked it after the
   stock drag FUN_10014a23 had built both sides: a silent stop.
3. `g_fb_cols` (piers and towers) had no arch abutment piers and no long-suspension towers: those cells counted as
   nothing, so a drag across them stopped instead of the column refusal.
4. `fbx_drag` checked the dragged network on the two cells beside each deck cell: in a 2- or 3-row bridge those are
   the other rows' decks. SPB (sc3netmod_spbridge.c) compared looks by id in its twin test, so a crossing in one row
   would also have broken the one-piece look of both rows (a rail-under crossing, base 69, even broke the run walk).
5. The Rail tool's path: its cell test FUN_10010731 asks the drag predicate (path +0x40 vt+0xc); for rail that is
   FUN_1001ade7 (vtable 0x1002c57c, "flags 0x20800 or id 0xe / 0xf", wrapped by CROSS) and it answers 0 on every road
   bridge piece. Measured with Frida on FUN_10010731 during a posted-message Rail drag: cells (13,7)..(13,10) -> 1,
   (13,11) = deck 88 -> 0, so the path never reached the deck, slot +0x158 or the commit.
6. The 0.3.0 art drew no layer 1: rail-under crossings had no front railing, road-under crossings showed the deck's
   stock layer 1 at the crossing's height (2 or 3 units above the deck). Found reading the frames, fixed with the art.

## 3. Fix

| part | what |
|---|---|
| deck table | built at the first drag (`fbx_build`), after every table and SPB line is read: the 32 stock deck pieces of the 8 ROAD records and the RAIL record, and every variant of one (`g_base`), with its look (a one-piece form -> its look through SPB). 152 deck pieces with the release tables |
| crossing ids | from `ubx <crossing> <deck look> <deck state> <under net> <drop>` lines (new manifest key `underpass_lines`, netpack.py + schema), 136 lines in 0.4.0; `fbx_cross_id(k, state, net, drop)`. Without ubx lines (0.3.0 installed, or `SC3NETMOD_FBUNDER2=0`) the 44 fixed ids and the stock decks only, as before |
| checks before the drag | per run of consecutive deck cells along the drag (a 1-, 2- or 3-row bridge): the look has a crossing for this network (else refused `r_ulook`), all cells share the deck height, a drop the look has art for is within `SC3NETMOD_UBADJ` (2) of the ground (else `r_uhigh` / `r_ulow`); the drag ends on the bridge: stock |
| cut / fill | when the ground is not at an art drop or the cell is not level, the run's vertices are set to deck + the nearest art drop (cut first) with the game's vertex setter FUN_1001a581, before the stock drag, so the road builder grades the cells beside the bridge as slopes. A vertex whose 4 cells hold anything but bridge pieces, crossings, trees (major type 5) or the dragged network, or a pipe / subway, refuses (`r_udig`). Put back when the drag builds nothing |
| after the drag | the network on both outer sides of the run: every deck cell becomes the crossing of the piece it holds then (look, state), then an SPB pass over the run |
| columns | `g_fb_cols` + 11300, 16049, 18057, 18067, 18058, 18068; a road drag across a road column refused by the column's own axis (`fb_col_axis`: the twin pier of a one-piece bridge read as "along" before) |
| order b | the layout's look AND state (`fbx_layout2`, `fbx_layout` unchanged) must have a crossing at the measured drop, else `r_ulook` / `r_uhigh` / `r_ulow` before the build. No cut under an existing road |
| Rail tool | the rail path predicate (vtable 0x1002c57c +0xc, chained on CROSS) answers 1 for a road deck or road column only when called from FUN_10010731 (return address 0x10010731..0x100107d1). Off: `SC3NETMOD_UBRAIL=0` |
| SPB | `g_spb_xdeck` / `g_spb_xst` (filled by `fbx_build`): a crossing counts as its deck look in the run walk, the axis test, the twin test and the form mask; crossing looks have their own one-piece forms (`spb` lines in 0.4.0) |
| art | `ub_art.py`: per look (tier A, 18 looks: 88, 11271, the 8 other stock suspension decks, 32200 / 32201, 32400 / 32401, 32600 / 32601, 16002 / 16003), per network under, per drop 0..3, per form (look + masks 1..3), from the look's own frames (package png_dir or stock), both layers shifted by the drop. 544 pieces: the 44 old ids keep their slots (art redrawn with layer 1), 500 new in 34000..34575 |
| texts | `forcebridge.r_ulook`, `r_uhigh`, `r_ulow`, `r_udig` in the 7 tables (`sc3lang.py check`: 0 missing, 0 unknown, 0 format mismatches) |

Drops with art, from the frames (underside of the deck at the cell centre, zoom 3, in altitude units above the deck
surface): plain / suspension 4.4, arch 4.9..5.0, rail 5.25, long suspension 3.4. A car needs the 1.4 units the 0.3.0
drop-3 case had, so drops 0..3 (long suspension 0..2, tier B).

## 4. Inventory after (same lab, the build of this branch)

`a_c1.json` (80), `a_g2.json` (40: order b + avenues), `a_g3.json` (14: rail decks + avenue columns after the column
fix), `a_c2b.json` (8: the game's own arch / long looks with 0.4.0).

| look | under | level | ends 1 apart | 2 apart | 3 apart | valley | column cell |
|---|---|---|---|---|---|---|---|
| obelisks 32600 / 32601 | road, rail | pass (34456 / 34472 ...) | pass | pass, cut 1 | pass, cut 2 | pass (drop 0 art) | - |
| statues 32400 / 32401 | road, rail | pass | pass | pass, cut 1 | pass, cut 2 | pass | - |
| gate towers 32200 / 32201 | road, rail | pass | pass | pass, cut 1 | pass, cut 2 | pass | refused (column) |
| lamp viaduct 88 / 11271 | road, rail | pass (30112 / 30102) | pass (30134 / 30124) | pass, cut 1 | pass, cut 2 | pass (34000 / 34016) | refused (column) |
| rail viaduct 16002 / 16003 | road | pass | pass | pass | pass | pass | refused (column) |
| avenue (2 rows, one-piece forms), obelisks / statues / towers / lamps | road, rail | pass: both rows, crossing forms (e.g. 34457 / 34458 under 32640 / 32641) | | | | | refused (column) |
| order b (forced bridge over an existing road / rail), statues / towers / lamps | road, rail | pass | pass | **refused** `r_uhigh` (drop 4, no cut under an existing road) | | pass | refused `r_column` (obelisks: the layout puts a pier on the road) |
| stock arch, stock long suspension (only when the decorated tables are removed) | road, rail | **refused** `r_ulook` (no art shipped, tier B) | | | | | refused (column) |

"cut 1 / cut 2": log `ground 88..88 -> 87 (deck 84 + 3): crossing cell levelled`; the road cells beside the bridge
became the stock slope pieces 11201 / 11202 (one unit) or 31 / 32 (two units), rail 16008 / 16009, 46 / 47.

## 5. Other checks (game)

| check | result |
|---|---|
| real Road tool drag (posted window messages, ft_r2.py) across the gate-tower deck, ends 2 apart | road 29 both sides, (141,55) cut 88 -> 87, crossing 34332.0. Picture 02 |
| real Rail tool drag across stock deck 88 (lamp viaduct) and gate-tower deck 32200 | before the predicate fix: lit up to the cell before the deck, nothing crosses (cause 5). After: 30102 at (13,11), 34344 at (45,55) |
| real Rail tool drag across a gate-tower pier 32202 | refused at the commit, "No se puede cruzar aquí: una columna del puente está en el camino" |
| real Road tool drag where the ground stands 7 above the deck (vertices raised for the test) | refused before anything is built, Engineer's Report "No se puede pasar bajo el puente aquí: el suelo está muy alto y la vía tocaría el tablero". Picture 10 |
| bulldozing | one deck cell between two piers: only that cell goes (stock Collapse walk of the plain structure), the crossing stays. The crossing cell itself, or the whole bridge row: the crossing goes and the road / rail under is cut there (dead-end pieces 11225 / 18000) |
| save, reload with the mods | 6,520 cells (every bridge row and cross line of the 80-case lab): 0 network differences (2 tree cells) |
| the same save in the stock game (`sc3dev run -Stock`) | loads; every variant shows its base: rail-under crossings 69 (level crossing, both networks run), road-under crossings the stock deck (88 / 11271, the road under stops, as round 3), decorated decks 87 / 88 / 18051 / 11265 / 11271 / 18050 |
| traffic stays on its level | static: the 256 road-under crossing lane specs of 0.4.0 are identical to 30112's (straight lanes only, matrix x- / x+, z- / z+), the spec round 3 trip-measured in Berlin (147 along the deck, 110 under it, 0 turns); LANEDENSITY evaluates every variant (`lanedensity: ON, mode variants`). Not re-measured |
| one-piece looks | avenue bridges keep the one-piece deck with the crossing in it (pictures 07..09); SPB log `under pass ... 2 bridge run(s), 2 with a twin, 2 cell(s) written` |

## 6. Still refused (by design, with the reason)

- A column (pier, tower, arch pier) on the drag: `r_pier` (owner rule of 2026-12-06).
- Ground more than 2 units away from a drop the look has art for (3+ apart from deck + 3, or a valley deeper than 2
  below the deck): `r_uhigh` / `r_ulow`. `SC3NETMOD_UBADJ` sets the limit (0..6).
- Order b (forced bridge over an existing road) where the road stands 4+ above the deck: `r_uhigh`. Making it pass
  would need a higher deck for that bridge (the deck rule in fb_prepare, outside the UNDER block) or re-grading a
  built road.
- The game's own long suspension and arch looks and the six optional material looks: `r_ulook` (no art in 0.4.0).
  The art kit covers the stock long / arch looks (`ub_art.py --tiers A,B`, slots already fixed in LOOKS, about +670
  pieces / +55 MB of sprites); the material looks need LOOKS entries and their own build in each extras look folder.
- A multiplayer session: the UNDER block is off there, as before (a session replays drags with each PC's own mode).

## 7. Not run

- Undo / redo of a crossing drag (sc3undo): the ft_r2.py undo flow pauses first and its aimed drag did not start
  paused. The crossing write and the cut use the game's own calls inside the drag's Apply, the path sc3undo journals;
  not measured.
- 1024 map: no coordinate limit in the changed code (cell ints, a run of at most 32 deck cells); not run.
- Owner hand check of the real Road panel (Avenue / Boulevard rows dragged under a bridge): rows go through slot +0xf0
  one by one, so a row that meets a pier is refused while the other row may be built (as before).

## 8. Pictures (`owner_shots/`, JPEG ~1400 px, 4 views each unless noted)

| file | what |
|---|---|
| 01_a_towers_road | road under the gate-tower stone deck, ends level (zoom 3) |
| 02_c01_towers_road_ends2apart | two roads under the gate-tower deck, ends 2 apart: the crossing cells cut 1 unit, slopes beside the bridge (zoom 4) |
| 03_c02_towers_rail | rail under the gate-tower deck (zoom 4) |
| 04_c03_obelisks_road_ends3apart | road under the obelisk bridge, ends 3 apart, cut 2 |
| 05_c04_statues_road | road under the statues bridge, axis z |
| 06_c05_lamps_rail | rail under the lamp viaduct, trains under it, front railing continuous (layer 1 now drawn) |
| 07_b_towers_avenue_road | road under a one-piece gate-tower avenue bridge (both rows) |
| 08_b_towers_avenue_rail | rail under the same |
| 09_b_statues_avenue_road | road under a one-piece statues avenue bridge |
| 10_d01_refusal_too_high | one view: the Engineer's Report for ground 7 above the deck |
