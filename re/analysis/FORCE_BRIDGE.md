# Force bridge: bridges over land (task forcebridge, round 2026-12-06)

Owner request 2026-12-06: "a button to force bridge, be able to build bridges on land". Code:
`re/harness/src/sc3netmod_forcebridge.c` (block FORCEBRIDGE of sc3netmod.dll). Mode switch shared with stream
forcetunnel: `sc3_force_span_set(int)` / `sc3_force_span_get()` (0 none, 1 tunnel, 2 bridge) in
`sc3netmod_forcespan.c`, env `SC3NETMOD_FORCESPAN=2`, temporary key F10 (toggles 0 / 2). Results and pictures:
`verify/forcebridge/RESULTS.md`. SIMNTWRK.DLL, image base 0x10000000, Ghidra VAs.

## 1. The stock rule (static, confirmed by the measurements in section 3)

| step | where | what |
|---|---|---|
| drag commit | manager vt+0xf0 = `FUN_10014a23` | before any bridge decision, manager vt+0x118 levels the drag's end vertices (measured: a refused drag still changed one vertex at its first cell, as a refused water bridge does) |
| bridge call | `FUN_10014a23` | netType 1..3 (road, rail, power line): when that network's Bridges vector is not empty and the path holds more than 3 cells, manager vt+0x144 = `FUN_1000122a`; highway (4) calls vt+0x148 = `FUN_10002693` |
| span | `FUN_1000122a` walk, call 0x100012eb | the first run of path cells where terrain (manager +0x30) vt+0x54 IsWater(x, z) holds (`FUN_10016d69`); a dry cell must follow it |
| occupants | 0x10001302 `call [eax+0x78]` on manager +0x3c | any surface occupant on a run cell sets a flag: no bridge (the drag then builds the plain road) |
| deck surface | `FUN_1001a5b5` at 0x10001368 / 0x100013b9 | lowest vertex altitude (terrain vt+0x48; on water the water surface) over the run |
| record | Bridges vector (`<NET>_GRND_Bridges.txt`) | first record whose axis matches and minLen <= run+1 (ROAD: 18 = long layered 16067 / 11300..11304, 10 = suspension 18051 / 11268.., 6 = 18052 / 18053, 1 = plain 87 / 88; RAIL: one record, minLen 1) |
| cost, question | budget vt+0x54(0x3e82) x (run+1); vt+0x140(0x28b) (0x2d2 for type 3); no funds: 0x2e0 | |
| approach | validate 0x1000986f / place 0x10009613 on the vertices at -4..-1 and +1..+4; approach road manager vt+0x150 = `FUN_100077e7`, whose first test is terrain vt+0x104 | approach height = mean of the two land vertices at -3 / -4, clamped to [surface+1, surface+9]; -1 at surface+5, the first span vertices at surface+3 |
| lowering | `FUN_1001a5b5` at 0x10001dbb / 0x10001df4 + place | every span vertex above the surface is lowered to it (islands in a river) |
| refusal | vt+0x140(0x285, 0) | any validate / place / approach failure; what was already terraformed stays |
| pieces | `FUN_10008919` write | slope pieces, A / B / C (span) / D / E lists of the record, at the surface height |

Every stock bridge piece is in the Protected lists (ROAD: 81-83, 87, 88, 11265-11275, 11300-11304, 16067, 16070,
18050-18053 and more; RAIL: 59, 60, 90, 91, 16002, 16003, 16006, 16007), so the tiler never replaces a bridge cell.

## 2. Force mode

In mode 2, for road and rail, `FUN_1000122a` is wrapped (manager vtable 0x1002c7bc slot +0x144):

- A straight drag of at least 9 cells is a forced bridge. The span is the drag minus 4 cells at each end, so the stock
  approaches (-4..-1, +1..+4) fall inside the drag. Shorter or bent drags: the stock road.
- Refused before the stock builder runs (nothing terraformed, nothing charged; the stock refusal dialog 0x285, the
  reason in sc3netmod.log): a span cell holding a surface occupant other than major type 5 (trees: the stock road test
  `FUN_10009c65` lets a network replace those), a drag cell off the map, span ground higher than both ends (a ridge:
  the tunnel case).
- Deck surface = the lowest vertex of the lower end's approach cells - 2 (`SC3NETMOD_FBRAISE`, default -2).
  Measured: with the surface at ground level the near side was terraformed and then the approach road
  `FUN_100077e7` refused at terrain vt+0x104 (0x285). A stock shore stands 2 above its water (Roadless Paradise 82 /
  80, Berlin 32 / 30), so the stock approach geometry passes with surface = ground - 2.
- The walk reads (water test, occupant test, the two altitude reads) and the lowering loop's two altitude reads answer
  for the span: water, no tree, the deck surface. The lowering loop therefore leaves the ground under the deck as it
  was. Everything else is the stock builder: record by length, cost, question, terraform, pieces, refusals.

## 3. Measured (verify/forcebridge/RESULTS.md)

| case | result |
|---|---|
| road, flat land, 19 cells | suspension bridge 18051 / 11268 11269 83 82 81 x2 / 88, $1,100, ground unchanged |
| road, dry valley (plateau 88, floor 82), 27 cells | long layered bridge 16067 / 11300..11304 at plateau level, floor unchanged |
| road, span half land half water, 27 cells | long layered bridge, surface 80 = the water level |
| rail, flat land, 19 cells | stock rail viaduct 59 / 90 16002 / 59 |
| ridge | refused before the builder |
| forced span over an existing road / bridge cell | refused before the builder |
| stock road dragged across a land bridge (mode 0) | road built on both sides, the bridge cell keeps its piece (Protected), no crossing: two dead road halves. The same as a road dragged across a water bridge |
| save, reload with mods | 94 cells read, 0 differences |
| save, reload with mods off (stock game) | 94 cells read, 0 differences: the stock game keeps a bridge piece whatever is under it |
| Berlin: 11 road cells demolished, forced bridge over the gap | the bridge joins both halves; after 26 game months the 11 bridge cells hold traffic density 62, the same as the road on both sides (surf_live and surf_snap) |
| removing one span tile | the whole bridge goes (stock Collapse walk), slopes stay |

## 4. Networks under the deck (owner call 2026-12-06: networks only, never on a column cell) - BUILT in round 2

Why the stock game cannot: the run split `FUN_1000938b` cuts a drag at any cell where manager vt+0x158
`FUN_10014939` sees another network or a Protected piece (every bridge piece is Protected); the road / rail tool marks
its drag path in SIMSPR's highlight grid only up to that cell and `FUN_10014a23` keeps only marked cells, so the far
side is dropped; the tiler's crossing pre-pass (`FUN_1001547b`, predicate `DAT_100323d8`, surface flag 0x800) sends
only plain straights to the crossing switch `FUN_100167d4` (ids 0x1d, 0x2bc4, 0xe, 0xf, 0x2c, 0x5c, 0x49, 0x3acb pick
the matrix row at 0x100318ac). A chained hook on the switch's own id read and value decode (0x10016821 / 0x10016953)
was tried first and never fired: the bridge cell never reaches it.

What UNDER does (sc3netmod FORCEBRIDGE, off: `SC3NETMOD_FBUNDER=0`):

| part | where | what |
|---|---|---|
| deck table | `g_fbx` | 12 deck pieces: rail 16002 / 16003; road suspension and plain 88, 11268, 11269, 82, 81 (x) and 11271, 11270, 11272, 11274, 11273 (z). Columns (piers / towers) 90, 91, 87, 11265, 83, 11275. From the frames (zoom 4) |
| the tool's path | manager slot +0x158 | a deck cell of the OTHER network does not stop the path; the run split (return address inside `FUN_1000938b`) keeps the stock answer, so both sides are built as two runs (passing it there makes the straight-run builder stop at the deck and drop the far side, measured) |
| the commit | manager slot +0xf0 | path cells after the deck marked in the highlight grid for the call (stopping at the next cell that blocks for any other reason), bytes put back after; a column of the other network on the path refuses the drag first (FB_R_PIER) |
| the crossing | after the drag, deck cells with the dragged network on both sides across the deck | the stock switch's own calls: manager vt+0x48 new occupant {0xc14f8955, variant, state}, old vt+0x74, layer vt+0x48 remove, new vt+0xec position {x, z, ground}, layer vt+0x3c insert, manager +0x34 vt+0x3c notify; only where ground = deck surface + 2 (the art's assumption) |
| order b | `fb_forced` | a span cell holding the other network's straight running across the span is kept (walk occupant check reads it as empty); the stock layout of the chosen Bridges record is predicted (`fbx_layout`: B[0] x ac, C x (L / nC), D[0] x a0) and a column there refuses (FB_R_COLUMN), a piece without a crossing or ground not 2 above refuses (FB_R_UNDER), both before the build; after the build the crossing is written |
| art | package `bridge_underpass`, `fb_underart.py` | variant of 69 per deck piece (ids 30100..30111, grant 30100..30149); frame = the under straight (29 / 44) at its anchor, then the deck frame (2 << zoom) px lower; written at 69.0 (road along x / rail along z) or 69.1 |

Traffic: the router sends road trips under (Berlin, 12 of 12 trips through the crossing along the road, 0 turns, 0
along the viaduct). Saves: the variant comes back with the mod (SAVEBASE); without the mod the cell is a stock level
crossing 69 (road and rail both keep running).

Road under a road bridge: not built. Both are ROAD, one piece per cell; the switch has no road x road entry (the tiler
makes an intersection joining both axes), and the trip router does not follow lane joins: it hops between road cells
the lanes never join (CAR_TRIPS.md verdicts 4 and 6). A road under a road deck would be a junction to the router.
What it would take: a router-side rule refusing the step between the deck and the road under it, per crossing id.
Highway under: not this round. Not covered: the long layered families (16067 / 11300..11304 / 16048..16053, two
layers, states 0 / 2) and 18052 / 18053 (min length 6).

## 4b. Round 2 additions

- Undo (sc3undo): a forced bridge is one journal entry; undo restores the save exactly except the known benign
  flammability section, redo is byte-identical (flat land and dry valley, the real Road tool drag).
- Refusal reasons reach the player in the game's Engineer's Report: the text hook at 0x100060dc (basic_string copy of
  the looked-up string) lives in the shared `sc3netmod_forcespan.c` (`force_span_dialog_install` /
  `force_span_dialog`), used by forcetunnel too. Keys `forcebridge.r_occupied / r_edge / r_ridge / r_column / r_pier /
  r_under` in the 7 tables.
- A stock refusal after terraforming (the approach road `FUN_100077e7` failing) used to leave the near approach
  raised; a forced run now saves the drag box's vertex heights and puts them back (Europolis 1024: 4 vertices).
- 1024 maps: Big One (787..805, 701) builds; Europolis 1024 (flat clone, land 4 above its water level) refuses at
  SIMDIRT `CanPrepareForRoad` with the deck at lower end - 2 and builds with `SC3NETMOD_FBRAISE=-4`.
- Multi-row drags (road tool panel avenue / boulevard rows): `sc3_force_bridge_batch(begin)`; rows after the first on
  the same span reuse its deck surface (row 2 used to read row 1's approach terraform as a ridge).
- Stock rules found on the way: the approach terraform refuses over water pipes / subway under the approach cells
  (validate 0x1000986f checks layers +0x40 / +0x44 too); demolished buildings leave rubble that blocks it as well.
- Diagnostics: `SC3NETMOD_FBTRACE=1` logs every validate / place / approach call of a forced run, the path a drag hands
  to +0xf0, the deck passes and the highlight marks.

## 4c. Round 3 additions

### Europolis 1024 refusal = water pipes under the approach (FBPIPES)

Round 2 blamed SIMDIRT `CanPrepareForRoad`; wrong. The stock builder `FUN_1000122a` moves, on both vertex lines across
the road, lo+3 / hi-2 to deck + 5 and lo+4 / hi-3 to deck + 3 (validate 0x1000986f then place 0x10009613), and its
approach road (manager vt+0x150 `FUN_100077e7` with `CanPrepareForRoad`) grades lo+2 / hi-1 by at most 2 per vertex;
lo, lo+1, hi, hi+1 keep the end height (trace on Europolis and on a stock water bridge at Big One). validate refuses a
vertex move when one of its 4 cells holds, on the surface (+0x3c), pipe (+0x40) or subway (+0x44) layer, an occupant
that is neither major type 5 nor an unprotected piece of the dragged network [CONFIRMED @ 0x1000986f];
`FUN_100077e7` tests the cells around every vertex its grade moves the same way [CONFIRMED @ 0x100077e7]. Europolis
1024 has a water pipe line every 10 to 12 cells (`fb_probe.py under`): every 4-cell approach met one (pipe 334 at
(774,961..962) for the drag 771..789, z 962), while 776..789 (approaches between the pipes) built with the default
deck rule. A stock water bridge with a pipe under its approach is refused the same way (Big One). Not a 1024 or
coordinate limit.

FBPIPES (`SC3NETMOD_FBPIPES=0` off) keeps the stock rule and names it: `fb_prepare` calls validate on those vertices
with their targets before the builder runs and refuses with `forcebridge.r_pipes` (pipe or subway on one of the 4 cells)
or `forcebridge.r_beside` (another occupant). Nothing is terraformed or charged.

### Road under a road deck (FBSAME, `SC3NETMOD_FBSAME=0` off)

Round 2 left it out: both are ROAD (one piece per cell) and the trip router steps to any 4-neighbour road cell, so a
plain junction there would let trips change level. Stream roadmenu's AVB HOP (`AVENUE_LANES.md` 4) showed the router
obeys a piece's own matrix when LANEDENSITY `ld_eval` evaluates the cell; `ld_eval` evaluates every variant
(`g_base[id] != 0`). So the crossing is a variant with a straight-only matrix:

| part | what |
|---|---|
| pieces | `bridge_underpass` 0.3.0, ids 30112..30121, one per road deck piece of `g_fbx` (88, 11268, 11269, 82, 81 along x; 11271, 11270, 11272, 11274, 11273 along z), base = the deck piece, written at state 0 like the deck. Inherits the deck's Protected / Collapse membership. A game without the mod loads the stock deck there (the road under it stops on both sides, round 1 A7) |
| lanes | `under_<id>.lanes.json`: the X 43's four straight lanes (x- 1 -> x+ 1, x+ 2 -> x- 2, z+ 1 -> z- 1, z- 2 -> z+ 2) and walks; turn matrix (exemplar 310) x- / x+, z- / z+ |
| art | `fb_underart.py`: road 29 across at its anchor, the deck frame (2 << zoom) px lower, as round 2 |
| why one cell is enough | the deck cells beside the crossing touch the under road's cells only diagonally; the crossing is the only cell of both, and its matrix lets a trip leave only on the side opposite its entry |
| order a | a road drag passes a road deck (slot +0x158) only when the previous path cell is beside the deck cell across the deck's axis (a drag along a bridge keeps the stock stop); the commit (slot +0xf0) marks the path past the deck and writes the variant when both cells across the deck hold road. A road drag across a road column (towers 87 / 11265 / 83 / 11275, next cell in the drag's direction not a bridge piece) is refused (r_pier), the owner's rule |
| order b | a forced road bridge over a road straight 29 running across the span keeps that cell; the predicted layout must put a road deck with a `same` variant there, ground = deck surface + 2, else r_column / r_under before the build |

### Drop 3 and the row planner

- The crossing art assumed ground = deck surface + 2. With ends one unit apart (packs smoke, Roadless: ends 82 / 81,
  deck 79, ground under the span 82) the drop is 3 and no crossing was written. 0.3.0 adds the same 22 crossings drawn
  for a drop of 3 (30122..30143 = drop-2 id + 22); `fbx_drop_ok` picks by the measured drop (2 or 3, order a and b).
  A drop of 4 or more (ends 2+ apart) still writes no crossing (logged).
- `sc3netmod_forcerows.c` (forcetunnel round 3) plans every forced row before row 1; `fb_pipes_row` gives it the
  FBPIPES test per row, so a pipes refusal on row 2 builds nothing.

### 4d. Round 4 (stream lowbank, 2026-12-08): across water where the stock game offers no bridge (FBWATER)

Release known issue 4 (verify/mods_release_1208): with Force bridge on, a road stopped at the bank and the road panel
refused an avenue. Evidence and pictures: `verify/lowbank/RESULTS.md`. Probe: `re/tools/netmod/lb_probe.py`.

Cause 1, the drag compute (measured in game, compute traced): the road / rail path's compute (path vtable 0x1002c3e8 +0xc
= `FUN_1000488d`) marks every drag cell 0x23 or 0x24 before Apply, and `FUN_10014a23` builds only the 0x23 cells, so the
bridge builder (manager vt+0x144, which FORCEBRIDGE wraps) never sees a span the compute refused. Over water it refuses:

| rule | measured (Roadless Paradise, water 80, land 82, shore cells 81) |
|---|---|
| (a) fewer than 4 land cells inside the drag before or after the water | row 71, water 74..91: 70..95 valid, 71..95 and 70..94 red from the first water cell; x = 32 (water 47..54): 43..58 valid, 44..57 red. Rail the same (19..29 red, 18..30 valid). The 12-08 smoke drags all had 3 land cells on one side |
| (b) a sloped shore cell whose fall line is not along the drag | 39..43 on row 68 (no water at all) is red from 40: the start cell [81,81,82,82] sets the step direction across the drag (the slope branch 0x100050b1..0x100052d8 calls the water test 0x100109ce on (39,67)). 8 of 230 straight crossings with 5 dry cells each side are refused this way, every one also refused as a plain land drag of its first or last 5 cells |
| (c) a second water run | `local_78 < 2` in the cell loop (static) |

Cause 2, fb_prepare (measured, nb_drive build through slot +0xf0 on the same line): "ground under the span (82) higher
than both ends (81): a ridge". The ridge test compared the band with the ENDS, and the deck rule (lower end - 2 = 79)
put the deck below the water surface (80).

FBWATER (`SC3NETMOD_FBWATER=0` off), mode 2, road and rail, not in a session:

| part | what |
|---|---|
| a | `FUN_1000488d` detoured at its entry (5-byte `mov eax, imm32`, the EH_prolog call stays; roadmenu's per-row calls reach it). After the stock compute: a straight drag >= 9 cells that crosses water, both end cells dry, point vector = that line, no cell blocked by the stock occupant rule of 0x10010731 (drag predicate path+0x40 vt+0xc, no occupant on a water cell), cells x path+0x94 <= budget vt+0x10, gets every cell painted 0x23 (highlighter vt+0x2c, rect pushed vt+0x58). Apply then reaches the forced plan |
| b | `fb_deck_rule` (fb_prepare and forcerows): deck surface = lower end - 2, raised to the water surface (lowest `FUN_1001a5b5` vertex of the band's water cells) when the band holds water; the band may hold ground up to deck + 2 (the land rule's own clearance) before it counts as a ridge. Land-only bands: unchanged (ridge = the higher end) |
| c | `fb_level_batch` (forcerows, before row 1, rows sharing axis and span): the end vertices (drag positions lo, lo+1, lo+2 and hi-1, hi, hi+1) of every line of the rows set to one height per position, the value most lines already have (tie: the higher), validate 0x1000986f / place 0x10009613; a refused vertex puts the moved ones back and refuses the drag (r_pipes / r_beside). Why (traced): a later row's approach road `FUN_100077e7` graded a vertex on the line shared with the row built before it, whose cell held that row's ramp (Protected), and refused [CONFIRMED @ 0x100077e7, occupant test with sc3_ntwrk_is_protected_piece], so a boulevard over a low bank built 2 of 3 rows |

Still refused, with the reason in the Engineer's Report: an end cell in water (the drag must start and end on land), an
occupant on a water cell or one the drag predicate refuses (stock), ground in the span more than 2 above the deck
(`r_ridge`), the existing forcebridge refusals (occupied span, pipes / subway or another occupant beside an approach,
columns, edge). Approach cells may be water (a bank-to-bank drag): the stock builder raises their vertices to deck + 5 /
deck + 3 as on land.

### 4e. Round 5 (stream underbridge2, 2026-12-09): every deck look, every height, multi-row, the Rail tool

Owner: "corregir la lógica para pasar caminos debajo de un puente". Lab `re/tools/netmod/ub_lab.py`, 192 game cases
before / after, table and pictures in `verify/underbridge2/RESULTS.md`.

Causes measured: (1) `g_fbx` matched 12 stock deck ids exactly, so every decorated / material look, every one-piece
form and the stock long-suspension and arch decks stopped the road; (2) a crossing only at drop 2 / 3, checked after the
stock drag (silent stop for ends 2+ apart and valleys); (3) arch piers 18057 / 18067 / 18058 / 18068 and long towers
11300 / 16049 were not columns; (4) one deck cell's two neighbours were checked, so 2- and 3-row bridges never got a
crossing, and SPB's twin test compared a crossing's id with the deck look; (5) the Rail tool's path cell test
FUN_10010731 asks the rail drag predicate FUN_1001ade7 (vtable 0x1002c57c, flags 0x20800 or id 0xe / 0xf), which
refuses every road bridge piece, so a real Rail drag stopped one cell before a road deck [measured, Frida on
FUN_10010731]; (6) the 0.3.0 art drew no layer 1 (front railings).

Rules now (switch `SC3NETMOD_FBUNDER2=0`: round 3 rules; `SC3NETMOD_UBADJ` cut / fill limit, default 2;
`SC3NETMOD_UBRAIL=0`: no rail predicate wrap):

| part | rule |
|---|---|
| deck table | `fbx_build` at the first drag: the 32 stock deck pieces of the Bridges records (road x / z, rail) and every variant of one through `g_base`; a one-piece form's look through SPB's `g_spb_base` |
| crossing | `ubx <crossing> <deck look> <deck state> <under net> <drop>` lines (bridge_underpass 0.4.0, manifest key `underpass_lines`): same network = a variant of the deck's stock piece written at the deck's state; other network = a variant of 69 written at axis ^ (deck is rail) |
| before the drag | per run of consecutive deck cells: art for the look and network (`r_ulook`), one deck height, an art drop within `UBADJ` of every vertex (`r_uhigh` / `r_ulow`); the vertices then go to deck + that drop (FUN_1001a581) when they differ, refused when a vertex's 4 cells hold anything but bridge pieces, crossings, trees, the dragged network, or a pipe / subway (`r_udig`); put back when the drag builds nothing |
| after the drag | the network on both outer sides: each deck cell gets the crossing of the piece it holds then, then an SPB pass |
| columns | + long towers and arch piers; road across a road column judged by the column's own axis (`fb_col_axis`) |
| order b | the Bridges record's piece and state at the kept cell (`fbx_layout2`) need a crossing at the measured drop, else refused before the build (no cut under a built road) |
| Rail tool | rail predicate answers 1 for a road deck / road column only when called from FUN_10010731 (return address 0x10010731..0x100107d1) |
| SPB | `g_spb_xdeck` / `g_spb_xst`: a crossing counts as its deck look and deck state in the run walk, the axis test, the twin test and the form mask; crossing looks have SPB forms |

Art drops from the deck undersides (zoom-3 frames, units above the deck surface): plain / suspension 4.4, arch
4.9..5.0, rail 5.25, long suspension 3.4; a car needs about 1.4 (the 0.3.0 drop-3 case): drops 0..3, long 0..2. Tier A
(release looks) is in 0.4.0; tier B (stock long / arch looks) and the material looks are refused with `r_ulook`.

### 4f. Round 6 (stream eu1024, 2026-12-09): pipes and subway under an approach (FBPIPEMOVE)

Release known issue (verify/mods_release_1208): on Europolis 1024 most forced bridges were refused (round 3 FBPIPES,
`r_pipes`). Evidence and pictures: `verify/eu1024/RESULTS.md`.

Cause, measured: the map has 96 pipe lines along z (one every 10 cells or so) and diagonal subway lines (layer scan of the
whole map: 110,112 pipe cells, 106,800 subway cells). Three stock tests refuse an approach vertex move over a pipe or
subway piece, each on the vertex's 4 cells and only when the height changes:

| test | lookups (pipe / subway) | what moves |
|---|---|---|
| validate 0x1000986f | 0x100099ce / 0x10009a58 | lo+3 / hi-2 to deck + 5, lo+4 / hi-3 to deck + 3 |
| place 0x10009613 | 0x1000970e (one call, the 3 layers in turn) | the same vertices (measured: place(306,495) h=78 -> 0 with validate passing) |
| approach road FUN_100077e7 | 0x100079b3 / 0x10007a12 | its grade, which also reaches the vertex line beside the road (measured: (395,516) for a road on z 517) |

A drag along z on or beside a pipe line has the pipe under the whole approach, so no other ramp position or deck height
avoids it.

Rule (`SC3NETMOD_FBPIPEMOVE=0` off: round 3, FBPIPES refuses): the pipes stay and keep working.

| step | what |
|---|---|
| before the builder | fb_approach_check notes the pipe / subway cells of each vertex it finds, when the vertex fails only because of unprotected pipe / subway pieces (surface rule of validate holds; PIPE / SUBW_GRND_Protected.txt via FUN_1001a7f7). The pipe tool's price for them is checked against the funds: `r_pipefunds` if short |
| during the builder | the 5 lookups (each `mov eax,[ecx]; push edx; call [eax+0x78]` -> `push edx; call fbpm_look_thunk`) answer "none" for such a piece on a cell near the drag, game thread, forced run only, and record the cell |
| refused build | fb_forced_core puts the ground back; the pieces never moved |
| built | each recorded piece whose cell corner (x, z) changed height is replaced by a new occupant of the same id and state at the new height (manager vt+0x48, layer vt+0x48 / vt+0xec / vt+0x3c, notify, as fbx_make), then (FBPIPESLOPE, `SC3NETMOD_FBPIPESLOPE=0` off) the pipe tool's commit FUN_10014a23 (net 5 / 6, cost 0) runs over runs of those cells whose new ground is planar: the stock slope pieces 11647 / 11649 (along) and 11650 (across). The commit removes a piece on a cell with one raised corner; every piece of the run and its 4 neighbours is held and put back if it went. Charged: pipe $5, subway $150 per cell whose ground moved (cost table vt+0x54(0x4394) / (0x43f8), WithdrawFunds vt+0x14) |

Dropped on the way (measured): lifting the pieces and laying them again (the pipe commit lays nothing on a cell with one
raised corner: the water line was cut at (493,460) / (493,462)); moving the old object itself for the new height (undo
then kept the new height: the journal holds the object, not its position).

Measured: 7 drags refused with the block off built with it on (road and rail, both axes, 2 with the pipe along the whole
approach), pipe cells identical at every site, the pipe mask the water fill grows through (water layer +0x70) identical
with the control after 13 game months, watered buildings (+0x6c) unchanged around the sites, undo / redo byte-identical
(pipe and subway), the 256 Europolis save loads in the stock game with the same pipe pieces.

Not covered: FBWATER's multi-row levelling (fb_level_batch) and UNDER2's cut / fill (`r_udig`) still refuse over pipes;
a cell with one raised corner keeps a flat pipe piece (the underground view shows a step there, the joins are the same).

### 4g. Round 7 (stream zcross, 2026-12-09): crossings along z on a 1024 map

pendtests case 4 (Big One, `verify/pendtests/RESULTS.md`): road / rail under the gate-tower and lamp-viaduct decks along
z, 7 of 8 bridges not built and 1 crossing missing, while x, the obelisks along z and the small map passed. Measured
(`verify/zcross/RESULTS.md`): not a coordinate limit and not the UNDER block. The lab city ran out of money. Big One
starts at $43,615, the plan ran the x cases first, and every case cost its bridge plus a $1,000 cross drag:

| case | funds before | what refused | where |
|---|---|---|---|
| 17, crossing missing | $2,435, then $875 at the cross drag | the cross drag (cost 1000): no message | FUN_10014a23 GetTotalFunds `call [eax+0x10]` 0x10014b50, `cmp [ebp+0x14],eax / ja 0x10014b41` 0x10014b5b, return 0 |
| 18..24, not built | $875 | stock price GetCost(0x3e82) x L = $1,100 > funds | FUN_1000122a `cmp edi,eax / ja 0x1000150a` 0x100014e1, vt+0x140(0x2e0) at 0x10001515, [ebp-0x5d] = 1, return 1 (Frida probe: 0x1000150a hit with edx:eax 0:875, edi 1100; the question 0x100014fc not reached) |

The lab showed no message because nb_drive's build job answers manager vt+0x140 itself during the build and returns
its own `asked` list, which ub_lab dropped (the per-case `asked` list only saw messages posted after the build, such as
the previous case's column refusal 0x285). Same 8 z cases on a fresh Big One: 8 of 8 pass; all 24 with the funds topped
up: 24 of 24; Europolis 1024 along z over its pipe lines (FBPIPEMOVE re-seats them): towers road and rail under, lamp
viaduct road under, all crossings written. ub_lab now tops the funds up to `--funds-floor` (default 250000, Deposit =
budget vt+0x18) before each case, keeps the build's `asked` list and reports "NOT built (no funds)".

Found on the way, not changed:

- A real Road tool drag across a deck where a cell beside the deck is not planar (Big One x 792, ground 94 west and 92
  east, the low corner is the deck cell's vertex) previews red and the tool never commits (no slot +0xf0 call, so the
  UBADJ cut / fill never runs). The same drag stopping one cell before the deck previews blue. The stock road preview
  cannot grade a vertex that touches the bridge occupant. On planar ground the real drag passes (crossing 34360 at
  (717,925), Big One).
- The approach trace on Europolis 1024 printed the approach rect as (255,255)..(305,480): its minimum reads 255 for
  cells past 255 [UNCERTAIN: where the 255 comes from (SIMDIRT CanPrepareForRoad 0x1000add0 fills the rect) was not
  traced]. The rect only grows, the vertices FUN_100077e7 checks are the ones terrain vt+0x144 marks, and towers and
  lamps along z passed through it on the same map, so no refusal was traced to it.

### 4h. Round 8 (stream underbridge3, 2026-12-10): rail under rail decks, stock arch / long looks, trimmed columns

Owner items 9, 10, 11 of round 12-10. Evidence, lab data and pictures: `verify/underbridge3/RESULTS.md`.

| item | cause (measured) | change |
|---|---|---|
| 9 "can't place underneath tunnel rail" | `fbx_cross` answered 0 for a rail drag on a rail deck (same-network crossings existed for road only, FBSAME), so the rail was laid on both sides with the stock dead ends 18000 (the "tunnel portals" of owner_09) and the deck 16002 / 16003 kept: ub_lab "stops" on both axes, every height; a rail drag across a rail pier 90 / 91 stopped instead of the column refusal | `UBRSAME` (`SC3NETMOD_UBRSAME=0` off, on when bridge_underpass has rail-deck `ubx` lines with net 2): a rail drag ACROSS a rail deck crosses it like a road under a road deck; the crossing is a RAIL variant of the deck piece at its state (ids 34512..34527 under 16002, 34544..34559 under 16003, drops 0..3 with one-piece forms), train lanes straight on both axes: the deck's own line at 1885 - 256 x drop (new VPATHATT curves, shapes 35990..35995 for drops 1..3), the under line at 79 (stock 44 curves); `fbx_col_across` and the Rail tool predicate (vtable 0x1002c57c +0xc, only inside FUN_10010731) cover rail piers / rail decks, so a rail drag across a rail pier is refused (r_pier); order b keeps a rail straight 44 under a forced rail bridge |
| 10 "this bridge doesn't let me place road underneath" | the stock arch and long suspension looks (reachable through the bridge chooser, BRIDGEPICK) had no crossing art: refused r_ulook (0.4.0 shipped tier A only) | tier B of `ub_art.py` shipped in its fixed LOOKS slots (34576..35535): every arch deck 18059..18070 and long deck 11266 / 11301..11304 / 16048 / 16050..16053 (state 0 and the long decks' state 2), road and rail under, the two deepest drops (arch 2, 3; long 1, 2; UBADJ cut / fill reaches the others), no one-piece forms |
| 11 "bridge pillar texture glitches when there's a road going underneath" | every column frame (87, 11265, 83, 11275, 90, 91, the decorated / viaduct columns, 11300 / 16049, 18057 / 18067 / 18058 / 18068) rests at the occupant's height = the deck surface (bottom pixel on the alt-0 footprint, `ub_art.py` frames); a forced land bridge puts the deck surface 2 below the ground (`fb_deck_rule`), so the column reached 2+ units into the ground and its lower part landed on the cells in front: painted over a first-pass road (draw flag 0x80, NET_ART.md 8.1), painted over by the sorted crossing cell (owner_11, reproduced on the statues deck, 4 views) | `UBTRIM` (`SC3NETMOD_UBTRIM=0` off): after a crossing is written (`fbx_make`, both orders), each column beside it along the deck becomes the `ubp` trimmed column of its look for cut = the lowest of its 4 vertices - its height (1..3), written at its own state and height with the stock occupant calls; the trimmed frames are the column's own frames with every pixel under the ground at that cut removed (ground columns: the pixels less than cut units above the column's lowest pixel; every column: the pixels below the cell's front edge raised by cut). Ids 35536 + 16 p + 4 (cut - 1) + form, 22 columns x 3 cuts, one-piece forms for the 16 tier A columns (210 pieces). SPB counts a trimmed column as its column look (`g_spb_xdeck`) |
| found: slope ends beside a crossing | SLE chose the slope pieces beside the crossing during the stock drag, while the deck cell was still a deck (road ends there): 27007 / 27010 at build, SLE's load pass then laid 11201 (measured on reload, 4 cells) | `sle_run` over the crossing's cross line right after the crossing is written (both orders) |

Found on the way, not changed (an engine / sprite-cache matter, reported to the orchestrator): after a long lab session
(50 forced bridges over trees, about 60 view rotations) some tree cells (SIMGEOM occupants) drew pieces of a long
suspension deck on top of their palm, the same pixels after any camera path. Not the art of this package and not its
pieces: swapping the three crossings / trimmed tower next to the site back to stock pieces (same occupant calls) left
them; the same city saved and reloaded with the same overlay showed none. [UNCERTAIN: the mechanism; a freed sprite image
reused by a later decode, the refcount area of the SPR_IMGREF fix, fits but was not traced.]

Not covered: the six material looks (bridge_mat_*, extras) still refuse with r_ulook: with their one-piece forms they need
about 1,976 ids (the grant has 464 left after 0.5.0). Rail
trips (SimTransit type 4 nodes) take the ring scan, not the turn matrix, so a rail trip may step between the deck line and
the under line at a rail-under-rail crossing as at a stock rail junction (LANEDENSITY honours road nodes only); the
animated trains follow the straight lanes.

### 4i. Round 9 (stream avunder, 2026-12-10 follow-up): avenue / boulevard rows under a bridge (AVUNDER)

Owner: "did you fix underneath bridges avenues textures?". Evidence, lab cases and pictures: `verify/avunder/RESULTS.md`.

Causes, measured in game (dev\avunder, Roadless Paradise):

| # | cause | evidence |
|---|---|---|
| 1 | AVL `avl_free` treats an id >= 20000 that is not its own as foreign, so the bridge_underpass crossing C (a variant of the deck piece, or of 69 under a rail deck) ended the band, which then had no acceptable end: both sides stayed two-way. BV's crossing span `bv_xcol` took only the stock bases 69 / 67 / 11258 / 15098 | `avl: edit: band along z from (47,9) rows 0..1 stays two-way: ... forward end (47,11) 34392.0 [claimed] + (48,11) 32400.0 [claimed] is not a U-turn pair, corner or avlj join` |
| 2 | `fbx_drag` writes the crossings after the stock drag's retile pass; nothing ran BV / AVL afterwards, and the stock tiler had already chosen the cells beside the crossing while the deck was a deck (a bend / T 39, AVL's "U-turn with a road") | lamp viaduct, deck 88: `(12,36) 39.2 + (13,36) 39.0` beside crossings 30112, also after a retile with the crossings in place |
| 3 | the crossing art is road 29 with its yellow centre line; no one-way, avenue or boulevard art existed for it | ub_art.py |
| 4 | the Road panel (sc3resize ROADMENU) refuses an Avenue / Boulevard band on any non-0x23 cell, and the stock compute FUN_1000488d marks a row that runs through a road deck red (the whole row, on flat empty ground; the deck pass slot +0x158 answered 0 on every cell, traced with Frida). The single-road tool ignores that colour (its commit keeps what fbx_mark marks), so a road crossed under a bridge but the panel never let an avenue / boulevard do it | `No se puede: fila 2, celda 130,40 (regla de la calle)` under a one-piece statues avenue bridge |
| 5 | the deck cells of the stock arch (18059..18070) and long suspension (11301..11304) are different pieces per cell: AVL's band row and BV's crossing column asked one base | arch, avenue at x 55 / 56: crossings 35320 / 35288 (bases 18065 / 18063) |
| 6 | BV read a crossing column whose deck goes on beside it as a junction column (road arms both sides) and wrote its junction pieces 20710 / 20711 over the crossing cells, removing those deck cells; then its "touches road" rule refused the run | arch, Bulevar at x 125..127 (found while fixing 5) |

Fix (switch `SC3NETMOD_AVUNDER=0`, read once at start; panel part `SC3RESIZE_AVUNDER=0`):

| part | what |
|---|---|
| package `avenue_underpass` (ids 38000..39839, grant 38000..39999) | per road-under crossing C of bridge_underpass (every look, drop, form) five one-way twins: t 0 / 1 the avenue halves (low / high cell across the band), t 2 / 3 the boulevard outer rows, t 4 the boulevard middle. Base = C's base (a game without the mod loads the stock deck / 69, as for C). Art = C's deck frames over a painted surface (bvxing_paint.Section: the avenue's 2 + 2 or the boulevard's 3 + 3 lanes, white dashes, a painted median, no median trees under a deck). Lanes = the deck's own straight lanes plus the row's one-way lanes 80 / 175 (boulevard middle 14 / 241), straight only, `uk_keep`; road under a rail deck: AVL's 21710 / 21711 and BV's 20769..20771 lanes. Curves 39840..39843 (W@80, W@175, E@14, W@14 and their rotations) |
| table lines | `avlx <twin> <base> <side> <C>` (an avlc line with a family, AVL), `bvu <twin> <base> <side 0..3 / 4> <C>` (a bvr line with a family, BV), `ubv <twin> <C> <t>` (UNDER: a twin is a crossing like C; SPB counts it as C's deck look and state), `spb` for the twins' one-piece forms |
| AVL | table to 2048 entries with per-id indexes; a family crossing row may hold two different bases when both are bridge crossings (arch, long); a T 39 whose side arm points at its mirrored partner, next to a bridge crossing row, reads as the straight half (`avu_t_half`); AVP leaves a bridge crossing row alone |
| BV | `bvu` families, each cell of a crossing column with its own family and base; a column of bridge crossings is kind 8, never a junction (`bv_xbridge`), and the deck beside it does not count as touching road; a family twin no run keeps goes back to C (not to the deck base) |
| UNDER | after the crossings of a drag are written: the cells on both sides of the run (2 across) are retiled with the crossings in place, then the road blocks run over the box (`fbx_avu_pass` -> `rb_road_blocks`, the body of rb_pass) |
| rows | `sc3_force_span_rows` in mode 0 (a plain Avenue / Boulevard drag): every row's UNDER checks (`fbx_check`, the checks of fbx_drag, now one function) run dry before row 1, later rows on the ground the earlier rows' cut / fill leave; one refusal = nothing built, the reason shown. The row count picks the crossing drop whose twins are installed (`avu_rows_want`: avenue t 0 / 1, boulevard t 2..4), else any drop (logged: the row crosses two-way) |
| panel | `sc3_under_row_ok(mgr, net, pts, n, deckmask)` (dry, quiet `fbx_check` of one row): sc3resize accepts a red row when it crosses a deck and passes, and every other cell passes the panel's own cell tests (slope, water, 0x10731) |
| packages | `avenue_underpass` = tier A drops 2 and 3 with forms + tier B (920 pieces, 72.2 MB of sprite records, measured in the overlay); `avenue_underpass_more` (optional) = tier A drops 0 and 1 (720 pieces). Without the optional one a valley under a deck is filled to drop 2 for an avenue / boulevard drag (UBADJ) |

Limits by layout (refused with the reason, not missing pieces): a boulevard needs three deck cells in a row (stock arch, long suspension; the decorated, lamp, plain and rail viaducts alternate columns, at most 2 in a row); the stock rail viaduct has single decks between piers and one pair beside its end ramp, where a cut would move the ramp's vertex (`r_udig`).

Multiplayer: the AVL / BV pass after the crossings and the T reading decide from cells only, so every PC writes the same. The drop preference is off in a session (other PCs replay the rows without the panel). The panel's red-row check answers 0 in a session outside sc3mp's apply, so a session keeps the old panel refusal for rows under a bridge; single roads under a bridge cross as before.

### 4j. Round 10 (stream matunder, round 2026-12-11): the material looks and the arch / long one-piece forms

Owner item 8 (the post's known issues). Evidence, lab data and pictures: `verify/matunder/RESULTS.md`.

| issue | cause | change |
|---|---|---|
| the six `bridge_mat_*` looks refuse a road / avenue under them | data only: `fbx_build` already takes a material deck (a variant of a stock deck, look = itself), but no `ubx` line names that look, so `fbx_cross_id` finds nothing and `fbx_check` refuses `r_ulook` | one package per look, `bridge_mat_<look>_under` (`mu_art.py`, ids 40000..42371): road / rail under every deck piece at the family's tier B drops (suspension / arch 2, 3; long 1, 2) with the look's one-piece forms, the 5 avenue / boulevard twins at drop 2 with forms, the look's columns trimmed (`ubp`, cut 1..3, no forms). Installed into that look's extras tree after its bridge_mat_* package |
| a one-piece arch / long avenue bridge shows the plain deck over a crossing | tier B of bridge_underpass 0.5.0 has no `spb` forms | package `bridge_underpass_forms` (42380..42973): the tier B crossings' forms (both drops) and their twins at drop 2; its `spb` lines name bridge_underpass / avenue_underpass crossings as their looks (netpack accepts another package's look since this round; the game's `spb_line` only asks for the same base) |
| found: a boulevard under ANY one-piece avenue bridge stays two-way | `bvx_spans` (sc3netmod_bvx.c) read the two deck rows beside the boulevard's two crossing columns as a 2-wide avenue arm and refused the run before avunder's crossing-column rule (`bv_xbridge`, kind 8); a single-row bridge is a 1-wide span, skipped there | MUBVX (`SC3NETMOD_MUBVX=0` off): a crossing column under a bridge is never an arm column in `bvx_spans` |
| found: a one-piece road bridge with RAIL under it reverts to plain pieces on every reload | SPB's load pass (and any edit pass before the first drag of a session) ran before `fbx_build` filled `g_spb_xdeck` / `g_spb_xst`, so a rail-under crossing (variant of 69) read as no bridge piece, the run ended there with no ramp and the whole bridge was put back (`spb: load pass ... 36 put back`); road-under crossings have the deck as base and hid it | SPBXB (`SC3NETMOD_SPBXB=0` off, sc3netmod_spbridge.c): every SPB pass builds the crossing table first (once, tables only) |

No UNDER rule changed. Multiplayer: the new pieces are decided from cells as before (the tables are data); MUBVX and
SPBXB decide from cells and the tables only, so every PC of a session writes the same.

## 5. Multiplayer

Since stream mpforce (2026-12-09, MP_COMMANDS.md section 8): the `net` record carries the recording PC's mode, the bridge
type it picked and its bridgeprice factor; sc3mp sets them around the apply on every PC (`sc3_force_span_mp_begin` /
`_end`, sc3netmod_forcespan.c). fb_prepare, forcerows, FBWATER and UNDER run there as in single player (the band,
heights and refusals come from the cells and the terrain). The drag-shaping hooks (slot +0x158, the Rail predicate, the
FBWATER compute) stay on in a session: on the recording PC they shape the cells and codes the record carries.
`sc3_force_bridge_blocked` gives the `.mp` reason only when the session cannot replay (`SC3NETMOD_MPFORCE=0` or an
sc3mp.dll without `sc3mp_net_group`).
FBPIPEMOVE (stream eu1024) has no session check of its own: it runs inside any forced run, so after mpforce it runs on every PC of a session. It decides from cells, terrain and funds only, which a session keeps identical, so every PC makes the same choice. Not run in a session yet.

## 6. Panel export

`const char *__cdecl sc3_force_bridge_blocked(int net)`: NULL when the button is usable (road 1, rail 2, block armed,
no session), else the reason in the game's text language (sc3lang keys `forcebridge.off`, `.net`, `.mp`).
