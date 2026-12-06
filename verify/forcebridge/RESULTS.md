# forcebridge results (round 2026-12-06)

Owner request: "a button to force bridge, be able to build bridges on land". Branch `child/forcebridge`, block
FORCEBRIDGE in `sc3netmod.dll` (`re/harness/src/sc3netmod_forcebridge.c`), notes `re/analysis/FORCE_BRIDGE.md`.
Tree `dev\forcebridge\tree` (LAN base + loader + all mods built from the branch), windowed, one game at a time. Drags go
through the game's own drag commit (manager vt+0xf0, `re/tools/netmod/nb_drive.py build`, which answers the cost
question Yes), cells and heights read with `re/tools/netmod/fb_probe.py`, pictures are in-process frame dumps
(`nramp_cam.py`), never a cursor. Test city `fb_terrain.sc3` = Roadless Paradise with a dry valley (plateau 88, floor
82, centre 134,30) and a ridge (82 to 88, centre 134,80) written into the terrain grid by `fb_terrain.py`; land 82,
water 80.

## Verdict

Forced bridges over land work for road and rail, with the stock bridge families chosen by length, the stock cost
question and the stock pieces: on flat land, over a dry valley, over a span that is part land part water, and as a
link in a populated city, where trips use it (traffic below). Save / load with and without the mods keeps every
piece. Removing one tile removes the whole bridge, as in stock. Ridges and spans over an occupied cell are refused
before anything changes. Networks under the deck are not possible yet: the measured blocker and the options are in
`FORCE_BRIDGE.md` section 4.

## Arms (final build unless noted)

| arm | setup | result |
|---|---|---|
| A1 flat road | mode 2, road (8,58)-(26,58), 19 cells | suspension bridge 11225 11202 32 18051 / 11268 11269 83 82 81 11268 11269 83 82 81 88 / 18051 32 11202 11225, one question 0x28b $1,100, ground under the deck unchanged (82). Shots 01, 02 |
| A1 earlier build, deck surface = ground | same drag | question 0x28b then refusal 0x285 with the near approach already terraformed (vertices 87 / 85): the approach road `FUN_100077e7` fails its first test (terrain vt+0x104). This set the rule "deck surface = lower end - 2" |
| A2 dry valley | road (121,30)-(147,30), 27 cells | long layered bridge 16067 / 11304..11300..11304 / 11266 16067 at the plateau, ends 88 / 88, surface 86, valley floor unchanged, $1,900. Shots 03, 04 |
| A3 ridge | road (122,80)-(146,80) | refused before the stock builder: "ground under the span (88) higher than both ends (82)". Earlier build (no pre-check): the stock builder refused only after terraforming the near approach (125: 91, 126: 89). One vertex at the drag's first cell still changes: manager vt+0x118 levels the drag ends inside `FUN_10014a23` before the bridge call, the same for a refused water bridge |
| A4 rail flat | rail (8,64)-(26,64) | stock rail viaduct 18002 16008 46 59 / 90 16002 x5 16002 / 59 46 16008 18002, $1,100. Shot 06 |
| A5 mixed | road (24,56)-(50,56): x 24..33 land, 34..45 water | long layered bridge, surface 80 = the water level. Shot 05 |
| A6 forced span over a network | mode 2, road z-runs at x=17 and x=19 across the A1 bridge and the A4 rail bridge | refused before the builder (span cell holds a surface occupant), the stock 0x285 dialog, nothing built |
| A7 network under a land bridge | mode 0, stock road (19,50)-(19,66) and (17,50)-(17,66) | road built on both sides; the bridge cells keep 83 / 11268 and the rail bridge cell 16002 (every bridge piece is Protected); no crossing piece: two disconnected road halves. Same as a road dragged across a stock water bridge. Shot 06 shows the two roads passing under the decks with the gap |
| S1 save, reload with mods | A1..A5 saved (menu save), game restarted | 94 cells on 4 lines read before and after: 0 differences (piece, state, height) |
| S2 reload with mods off | `sc3dev run -Stock` on the same save | 94 cells: 0 differences. The stock game keeps a bridge piece whatever is under it |
| T1 traffic, Berlin | copy of Berlin (pop 801,727): road x=63, z 16..47 straight; z 24..34 demolished with the bulldozer's own call (`fb_drive.py demolish`, $55), then mode 2, road (63,20)-(63,38) | suspension bridge 18050 / 11270 11272 11275 11274 11273 x2 11271 / 18050 joins both halves, $1,100. Shot 07. Sim at speed 3 then 4 for about 26 game months (TRIPMODES month 24834 -> 24860), saved: `surf_live` = `surf_snap` = 62 on every cell z 15..44 of the line, the 11 bridge cells included, after 26 monthly decrements (original save: 117 on the same cells). Pieces unchanged afterwards. Shot 08 |
| R1 removal | A1 rebuilt in a fresh copy, remove one span tile (15,58) | cells 11..23 removed (ramps and span), slope pieces 32 / 11202 / 11225 stay: the stock Collapse walk |
| E1 panel export | `sc3_force_bridge_blocked(n)` read in game (text language Spanish) | road NULL, rail NULL, highway "Puente forzado: solo carreteras y v\xedas de tren" |

Grid orientation for `transit_layer.py --grid`: cell (x, z) is CSV (z, N-1-x), the zone-raster convention (memory
project-zone-raster-orientation); confirmed here by the straight road line.

## Not done / limits

- Highway bridges (manager vt+0x148 `FUN_10002693`) and power lines: not forced, the panel gets a reason.
- Networks under the deck: blocker measured (A7), options costed in `FORCE_BRIDGE.md` 4, nothing built.
- Multiplayer: a session replays drags from their Apply arguments on every PC, each with its own local mode, so a
  session ignores the force mode (stock drags) and the panel export says so. Forced bridges are not replayed.
- Undo (sc3undo) of a forced bridge: not run.
- 1024 maps: not run (nothing in the block depends on map size; the band is read per drag).
- The reason for a refusal shows only in `sc3netmod.log`; the player sees the stock bridge refusal dialog.

## Needs owner check

- A Windows Firewall prompt for `dev\forcebridge\tree\Apps\SC3U.exe` ("permitir redes públicas y privadas") opened at
  the first launch and stays on top of the game window. It can only be answered with the real mouse.

# Round 2 (2026-12-06)

## R2-1 Undo (sc3undo) of a forced bridge

Method (verify/undo_mod): paused game, `SC3UNDO_TEST=1`, Road tool picked with the GZ command 0x10004001, saves
through sc3undo's test save; the drag is the engine's own GZ events (`fb_drive.py gzdrag`, the cost question answered
Yes for the mouse-up only), so the Road tool's Apply runs and sc3undo journals it as a player drag. Before / after-undo
and after / after-redo saves compared with `re/tools/undo/cmp_saves.py`. A paused city saves byte-identically.

| case | journal entry | undo (before vs after undo) | redo (after vs after redo) |
|---|---|---|---|
| flat land, road x=17, z 49..68 (forced, span 53..64) | 24 inserted, 8 removed, 13 terrain ops, $1,400 | exact except flammability 4 B (the known benign section, the sim recomputes it) | byte-identical |
| dry valley, road x=136, z 19..44 (forced, ends 87 / 88, deck surface 85, span 23..40) | 30 inserted, 12 removed, 8 terrain ops, $2,060 | exact except flammability 1 B | byte-identical |
| three bent stock drags made while aiming (control) | | exact except flammability | byte-identical |

One step undoes the whole forced bridge (terrain, pieces, money: $21,375 -> $23,435 refunded). No change needed.
Shot 09 (bridge, then the same view after undo). Aiming note: over relief a straight pixel line does not pick a
straight cell row (screen y follows terrain height); +1 x on screen = (-16, +8) px at zoom 2, rotation 0.

## R2-2 The refusal reason reaches the player

Refusals now open the game's own Engineer's Report (manager vt+0x140 = FUN_10006018, OK-only) with the reason as its
text: the text hook at 0x100060dc (the basic_string copy of the looked-up string) moved into the shared
`sc3netmod_forcespan.c` as `force_span_dialog_install` / `force_span_dialog` (idempotent, forcetunnel adopted the same
file byte-identical and dropped its own copy of the hook). Reasons (sc3lang keys, 7 tables, `sc3lang.py check` 0
missing): `forcebridge.r_occupied` (building or another network under the span), `r_ridge` (ground higher than both
ends, points to Force tunnel), `r_edge` (the drag leaves the map), `r_column` (for R2-4). Short drags are not refused
(the stock road), as the brief says.

| case | in game | shot |
|---|---|---|
| a stock road at x=17 z 55..61, then a forced drag along z=58 over it (real Road tool drag, real dialog) | "No se puede forzar el puente: hay un edificio u otra red bajo el tramo" | 10 |
| ridge (x=134, z 67..93) | "No se puede forzar el puente: el suelo supera a ambos extremos (Forzar túnel)" (first wording was 5 lines and clipped: shortened in all tables) | 11 |
| ridge, `SC3MODS_LANG=en` | "Cannot force the bridge: the ground is higher than both ends (Force tunnel)" | 12 |
| r_edge | static only (a drag off the map was not made) | |

Test tool: `fb_drive.py gzdrag ... --real-ask` leaves the dialog to the game, `FB_SHOT` dumps it, a posted click on
its OK closes it (a posted Enter does not).

## R2-3 1024 maps

| case | result |
|---|---|
| Big One (1024, a real map), road (787..805, 701), mode 2 | built: suspension bridge 18051 / 11268 11269 83 82 81 x2 88 / 18051, ends 90 / 90, deck surface 88 (= its water level), $1,100. Shot 13 (the pond right of the far tower was in the save before the build) |
| Big One, stock water bridge (control), x=750 z 758..777, mode 0 | built (18053 / 18058..18070 / 18053), $800: stock bridges work at high coordinates on 1024 maps |
| Europolis 1024 (a flat cloned map: land 75 on every vertex, water level 71), road at (771..789, 962), (778..796, 975) and (86..104, 247) | the stock builder refuses at the approach road (trace: every validate and the near-side places pass, manager vt+0x150 `FUN_100077e7` returns 0, its first test is SIMDIRT `CanPrepareForRoad` vt+0x104 0x1000add0; no terraform veto callback is registered). Same at low and high coordinates, so not a coordinate limit |
| Europolis, `SC3NETMOD_FBRAISE=-4` (deck surface 71 = the water level) | built. The deck rule (lower end - 2) holds on Roadless (80 = water), Berlin (30 = water), Big One (88 = water) and the dry valley (86, water 80); on Europolis it fails. The exact rule inside `CanPrepareForRoad` was not read further |

Fix made for this case: the stock builder leaves what it already terraformed when its approach fails (also over water,
stock behaviour). A forced run now saves the drag's vertex heights first and puts them back when the builder returns
"not built": Europolis log "the stock builder refused after terraforming: 4 vertices put back", terrain read before /
after identical. The player sees the stock refusal 0x285.

Diagnostic switch added: `SC3NETMOD_FBTRACE=1` logs every validate / place / approach call of a forced run.
Probe note: reading a whole 1024 map through `fb_probe.py` in one call killed the game (a million cells in Frida);
read 256 x 64 boxes.

## R2-4 Networks under the deck

Owner call: networks only, never on a cell where a column reaches the ground. Built for different networks: a road
under a rail viaduct and a rail line under a road bridge (suspension and plain families), both orders. Package
`bridge_underpass` (ids 30100..30111 of the granted 30100..30149, NETPACK.md 11): variants of the level crossing 69,
art composed from the game's frames by `fb_underart.py` (the under network's straight at ground, the deck frame 2
altitude units lower; art not shipped, rebuilt from the game). sc3netmod FORCEBRIDGE UNDER writes them.

Why the stock game cannot (measured, round 1 A7 and this round): the run split `FUN_1000938b` cuts at any cell where
manager vt+0x158 `FUN_10014939` sees another network or a Protected piece; the tool marks its drag path in SIMSPR's
highlight grid only up to the bridge and `FUN_10014a23` keeps only marked cells, so the far side is dropped; and the
tiler's crossing pre-pass (`FUN_1001547b`, predicate `DAT_100323d8`) only sends plain straights to the crossing switch
`FUN_100167d4`. The block: wraps manager slots +0xf0 (drag) and +0x158 (the tool's path passes a deck cell of the
other network; the run split keeps the stock answer, measured: passing it there makes the straight-run builder drop
the far side), marks the rest of the path in the highlight grid for the commit (bytes put back after), and writes the
crossing with the stock switch's own calls after the drag. Order b (forced bridge over an existing network) predicts
the stock layout from the Bridges record and writes the crossing after the build.

| case | result |
|---|---|
| a: Road tool drag (engine GZ events) across the rail viaduct at (15,64), Roadless | road 29.1 on z 59..70 both sides, (15,64) = 30100.1 (road under deck 16002). Shots 15, 17 |
| a: Rail tool drag across the suspension bridge at (20,58) | rail 44.1 both sides, (20,58) = 30105.0 (rail under deck 82). The same drag stops at the next rail pier as stock would. Shots 16, 17 |
| a: Road tool drag across a rail pier (90) | refused before anything is built: "No se puede cruzar aquí: una columna del puente está en el camino". Shot 19 |
| b: stock road x=15 z 46..56, then forced rail bridge z=52 x 8..26 | built, (15,52) = 30100.1 (layout put deck 16002 there) |
| b: forced rail bridge z=45 over a road at x=16 (layout puts pier 90 there) | refused before the build: "the column 90 would stand on the network at cell 4 of the span" (dialog r_column) |
| draw order, 4 rotations, zoom 3 and 4 | road / rail drawn under the deck, deck continuous with its neighbours, piers on both sides. Shots 15, 16, 17 |
| router (Berlin copy): forced rail viaduct x 3..21 z=129 over the road x=14 (density 127 in the shipped save); pipes under the approach cells removed first (the stock approach check refuses terraform over pipes, measured) | crossing 30100.1 at (14,129), road continuous. `fb_trips.py 14,129`, 240 s at speed 4: 166,316 trips routed, 12 through the crossing cell, **12 along z (the road under), 0 along x, 0 turns**; deposit mask 21 on all 12. Shot 18 (a train on the viaduct, a car under it) |
| save, reload with mods | (14,129) = 30100.1 again (SAVEBASE section) |
| save, load with mods off | (14,129) = **69.1**, a stock level crossing: road and rail both keep running through the cell, the viaduct pieces either side intact (the stock 69 art is what a game without the mod draws there; not pictured: the firewall prompt covers the window) |

Road under a road bridge: not built (brief: only if the router can be shown to respect "no turn between levels").
Blocker, measured: both are ROAD, so a crossing cell is one ROAD piece; the crossing switch has no road x road entry
(the tiler makes it an intersection that joins both axes), and the trip router does not follow lane joins: it hops
between road cells the lanes never join (CAR_TRIPS.md verdicts 4 and 6: in Berlin 88.7% of in-view routes could be
turned into drivable lane paths, the rest are such hops). A
road under a road deck would be a junction to the router. What it would take: a router-side rule (SimTransit path
expansion) that refuses the step between the deck and the road under it, per crossing piece id.

Not done: the long layered families (16067 / 11300..11304 / 16048..16053, two-layer art at states 0 / 2) and the
18052 / 18053 family: their deck cells are not in the table, a drag across them behaves as stock.

# Round 3 (2026-12-06)

## R3-1 Europolis 1024: why the forced bridge was refused

Cause, measured: **water pipes under the approach**, the stock rule, not the map size. Round 2's reading
("SIMDIRT CanPrepareForRoad refuses") was wrong: with `SC3NETMOD_FBTRACE=1` on a fresh copy of `Europolis 1024.sc3`
the refusal comes earlier, in `validate_tile_placement` 0x1000986f, before the approach road is called.

- The stock builder `FUN_1000122a` moves these vertices of a drag lo..hi (span lo+4..hi-4), on both vertex lines across
  the road: lo+3 / hi-2 to deck + 5 and lo+4 / hi-3 to deck + 3 (validate, then place 0x10009613); the approach road
  (manager vt+0x150 `FUN_100077e7`, SIMDIRT `CanPrepareForRoad` 0x1000add0) grades lo+2 / hi-1 in steps of at most 2;
  lo, lo+1, hi, hi+1 stay at the end height. Same set on a stock water bridge (Big One x=750: z 762 graded to 91, 763
  at 93 = water 88 + 5, 764 at 91 = + 3).
- validate refuses to move a vertex when one of its 4 cells holds, on the surface (+0x3c), pipe (+0x40) or subway
  (+0x44) layer, an occupant that is neither major type 5 nor an unprotected piece of the dragged network
  [CONFIRMED @ 0x1000986f]; `FUN_100077e7` applies the same test to the cells around every vertex its grade moves
  [CONFIRMED @ 0x100077e7].
- Europolis 1024 has a water pipe line every 10 to 12 cells under the whole city (`fb_probe.py under`, new): drag
  (771..789, z 962): `validate(774,962) h=78 -> 0`, a Frida read of the 4 cells found pipe piece 334 on layer +0x40 at
  (774,961) and (774,962). Drag (770..788): `validate(774,962) h=76 -> 0`, same pipe (now the abutment vertex).
- A/B on the same map, default deck rule (lower end - 2 = 73): drag (776..789, z 962), whose 6 approach cells per side
  miss the pipe lines at x 774 / 783 / 794 and the subway at 791: every validate / place / approach call returned 1,
  built 11225 11202 32 18052 / 18067 18065 18063 18061 18059 18057 / 18052 32 11202 11225. Shot 20.
- Coordinates and 1024 are not involved: the same rule at (86..104, 247) (pipe columns there too), Big One (787..805,
  701) builds (no pipes). No 8-bit coordinate or 256-limit pattern on this path: the builder's coordinates are x << 8
  ints and its point table holds 16-bit shorts (`sc3_dirt_tessellate_edgespans` 0x10007dc0).
- Round 2's "builds with SC3NETMOD_FBRAISE=-4" is not explained by this and was not re-run; nothing in the round 3
  change depends on it.

Stock bridge over water on the same map: not possible, Europolis 1024 has no water body (every vertex 75, water level
71; the only IsWater cells are 3 x 3 features on land at the clone seams, e.g. (1..3, 129..131)). Done on Big One
instead, force mode off, the round 2 control drag x=750 z 758..777:

| case | result |
|---|---|
| fresh copy, no pipes | stock question $800, built 11225 29 29 11201 31 18053 / 18070 18058..18068 18070 / 18053 31 11201 29 29 11225 |
| fresh copy, water pipes laid along z 760 and 761 (x 744..756, manager drag net 5) | stock question $800, then the stock refusal 0x285, nothing built; the stock builder leaves its half-done earthworks (z 763: 89 -> 93, z 764: 88 -> 91), as round 2 noted for stock refusals |

Fix (ours, FORCEBRIDGE FBPIPES, `SC3NETMOD_FBPIPES=0` off): the stock rule stays (a forced bridge does not dig up the
player's pipes). Before the stock builder runs, `fb_prepare` asks validate 0x1000986f itself for each vertex the
builder will move (targets deck + 5 / deck + 3, the graded vertex only when it is more than 2 from the end or from
deck + 5) and refuses with a reason in the game's Engineer's Report: `forcebridge.r_pipes` (a pipe or subway on one of
the 4 cells) or `forcebridge.r_beside` (another occupant there). Nothing is terraformed or charged.

| case (Europolis 1024 fresh copy, FBPIPES on) | result |
|---|---|
| drag (771..789, z 962) | refused before the builder: "approach vertex (774,962) must move and a pipe or subway lies on one of its 4 cells"; terrain over (768..792, 960..965) read before / after: identical. Dialog: "No se puede forzar el puente: hay tuberías o metro bajo un acceso". Shot 21 |
| drag (776..789, z 966), beside a row of buildings at z 967 | refused, r_beside, vertex (778,967) (buildings SIMECO major 1 on z 967: the stock validate refuses them too) |
| drag (776..789, z 962) | not refused, built (same pieces as the A/B above): no false refusal |

## R3-2 Road under a road bridge

Built on stream roadmenu's AVB HOP base (`AVENUE_LANES.md` 4): LANEDENSITY `ld_eval` evaluates every variant piece
with its own turn matrix, and the trip router's ring scan (0x10007a63, `LANE_DENSITY.md`: the rect grown by one,
corners excluded) only steps to 4-neighbours. So the crossing is one variant whose matrix is straight-only, and it is
the only cell the deck and the road under it share (the deck cells beside it touch the road's cells only diagonally).

- Pieces: `bridge_underpass` 0.3.0, 30112..30121 = a road under each road deck piece of the UNDER table (88, 11268,
  11269, 82, 81 along x; 11271, 11270, 11272, 11274, 11273 along z), base = that deck piece, state 0; lanes = the X 43's
  four straight lanes, turn matrix x- / x+ and z- / z+ in both halves (a first build with the list form had one
  direction per axis only in the low half: netpack warned, fixed before any game run). Art: road 29 at the ground, the
  deck frame 2 units up (`fb_underart.py`). Plus 30122..30143 = the same 22 crossings drawn for a drop of 3 (below).
- sc3netmod FORCEBRIDGE (`SC3NETMOD_FBSAME=0` off): a road drag passes a road deck only when it runs across the deck
  (a drag along a bridge keeps the stock stop); order b keeps a road straight 29 running across a forced road bridge's
  span; a road drag across a road tower (87 / 11265 / 83 / 11275) is refused (r_pier), the owner's column rule.

| case | result |
|---|---|
| a: Roadless test terrain, forced suspension bridge z=58 (8..26), then the real Road tool drag across deck 82 at (20,58) | road 29.1 on z 53..65 both sides, (20,58) = 30115.0, log "(20,58) 82 -> crossing 30115.0 written". Shots 22 (4 rotations, zoom 3), 23 (zoom 4): road drawn under the deck, deck continuous |
| a: same, Road tool drag across tower 83 at (19,58) | refused before anything is built: "drag across a bridge column", nothing on x=19 |
| save, reload with mods | (20,58) = 30115.0 again |
| same save, mods off (`sc3dev run -Stock`) | (20,58) = 82.0 (the stock deck), the road on both sides kept |
| b: Berlin copy, new roads x=45 (z 15..62) and z=22 (x 14..62), then a forced road bridge (38..56, z 22) over x=45 | built, (45,22) = 30115.0 (the layout put deck 82 there), road continuous under it. Trip sample 300 s at speed 4: 114 trips along the deck, 0 turns, 0 along x=45: but x=45 carried 0 trips anywhere (0 in 180 s at (45,30)), so no route used it; this case shows order b only |
| traffic: same city, the x=63 main street demolished z 18..34 and rebuilt as a forced road bridge (17..35); the z=22 road continued east under it to the x=71 avenue (manager drag through slot +0xf0, `nb_drive.py build --slot`) | (63,22) = 30119.0 under deck 11272. `fb_trips.py 63,22`, 360 s at speed 4, 237,896 trips routed: **147 along z (the bridge deck), 110 along x (the road under), 0 turns**, 8 "end" (the crossing is the first or last recorded node: one neighbour only, so no level change), deposit mask 21 on all 265. Shot 24: cars on the deck and on the road under it |

Test notes: `nb_drive.py build` calls `FUN_10014a23` directly, so wrappers on manager slot +0xf0 (UNDER order a) do
not run; new `--slot` option calls the slot. Zoned lots regrow on demolished cells at once: pause, demolish, de-zone,
then build. Joining a road to a street on a slope can remove the street's slope cells beside the junction (seen twice at
(14,21) / (14,23) in Berlin, stock tiler); a drag along the street repaired it.

## R3-3 forcerows (stream forcetunnel round 3, merged): FBPIPES on every planned row

`fb_pipes_row` (sc3netmod_forcebridge.c) runs the FBPIPES test for one row with that row's deck surface (the first
row's when it reuses that deck); `fbr_check_rows` in `sc3netmod_forcerows.c` calls it after the ridge test, so a pipes
refusal on any row builds nothing.

| case (Mount Herrang, Avenue width from the panel, force bridge, real Road tool drag via `ft_r3.py drag --real`) | result |
|---|---|
| water pipe laid along z 15 (x 25..28), under row 2's approach only; drag (24..36, 17), rows z 17 / 16 | "bridge row 1 of 2 passes (z = 17, span 28..32)", "bridge row 2 of 2 refused before row 1: nothing built", "approach vertex (26,16) must move and a pipe or subway lies on one of its 4 cells", "BUILD NOTHING". 0 vertices changed. The 6 avenue pieces / $60 in the diff are the driver's one-cell aiming taps before the drag (forcetunnel round 3 noted the same artefact) |

`ft_r3.py case` hung on its camera-centre job in this tree (state and drag work); the steps were run by hand.

## R3-4 Drop 3 (found by the packs smoke)

The crossing art assumed ground = deck surface + 2. Roadless Paradise, forced rail bridge (26..38, z 26): ends 82 / 81,
deck 79, ground under the span 82, so the road drags at x 31 and 33 got no crossing ("not 2 above"). 0.3.0 adds the
same 22 crossings drawn for a drop of 3 (30122..30143 = drop-2 id + 22, art from `fb_underart.py`, the 462 old frames
byte-identical); `fbx_drop_ok` picks the set by the measured drop in order a and b.

| case | result |
|---|---|
| packs' case: forced rail bridge (26..38, z 26), road drags (31, 21..31) and (33, 21..31) through slot +0xf0 | "(31,26) 16002 -> crossing 30122.1 written", same at (33,26); roads 29.1 continuous on z 22..30. Shot 25 |

A drop of 4 or more (ends two or more units apart) still writes no crossing; logged.
netpack note at install: the bridge Collapse group is full (29 entries), so 30138..30143 stay out of it and rely on
sc3netmod INHERIT at removal, like several hundred variants of other packages already do. Removal of a bridge holding a
crossing was not run this round.

## Round 3 files (uncommitted in dev\forcebridge\wt, main merged in at 8ee97190)

- `re/harness/src/sc3netmod_forcebridge.c`: FBPIPES (`fb_approach_check`, `fb_pipes_row`), FBSAME (table `same`,
  `fbx_cross`, `fbx_across`, `fbx_col_across`), drop 3 (`fbx_drop_ok`), pier log text.
- `re/harness/src/sc3netmod_forcerows.c` (forcetunnel's file): one call to `fb_pipes_row` in the bridge row loop + the
  deck surface per row (`surf`, `f_surf`).
- `re/harness/lang/*.txt`: `forcebridge.r_pipes`, `forcebridge.r_beside` (7 tables, check 0 missing).
- `re/tools/netmod/examples/bridge_underpass/manifest.json` 0.3.0 + `under_30112..30121, 30134..30143.lanes.json`;
  `fb_underart.py` (same-network and drop-3 sets); `fb_probe.py under`; `nb_drive.py build --slot`.
- `re/analysis/FORCE_BRIDGE.md` (4c), `re/analysis/NETPACK.md` (grant line).
- MAIN: this file, owner_shots 20..25 (local only).

## What the release needs

- sc3netmod.dll from this branch (FBPIPES, FBSAME, drop 3, forcerows call). Switches: `SC3NETMOD_FBPIPES=0`,
  `SC3NETMOD_FBSAME=0`.
- **bridge_underpass 0.3.0, not 0.1.0**: build its art first (`py -3.12 fb_underart.py examples/bridge_underpass
  --game <tree>`), then in stage\src `netpack.py uninstall bridge_underpass` + `install` (or copy art + lane specs into
  the installed copy and `remanifest`, one rebuild, about 7 min). Without 0.3.0 the DLL keeps working: FBSAME switches
  itself off (no 30112) and drop 3 is skipped (no 30122), round 2 behaviour.
- sc3lang tables with the two new keys.
