# Bridge types: how the game picks one, where a player choice could enter, and one-piece parallel bridges

Stream spbridge (round 2026-12-06 part 3). Owner 2026-12-07: "special bridges reusing and adapting game art, first one
= avenue bridge in one piece". SIMNTWRK.DLL, image base 0x10000000, Ghidra VAs. Builds on `NETBRIDGE.md` 2 (record
format, limits) and `FORCE_BRIDGE.md` 1 (the build steps). Results and pictures: `verify/spbridge/RESULTS.md`.

## 1. The 8 ROAD records (ROAD_GRND_Bridges.txt, decoded by `netcat.py tables`)

Each record is `[len, axis, minLen, A, B, C, D, E]` (`NETBRIDGE.md` 2): A / E the two ramp cells, B / D the deck cells
before and after the repeating span list C. Order in the file:

| # | line | axis | minLen | family | A / E (ramps) | B / D | C (span list, repeats) |
|---:|---:|---|---:|---|---|---|---|
| 0 | 2 | x | 18 | long suspension (red towers) | 16067.2 / 16067.0 | 11266 | 11304.2 11303.2 11302.2 11301.2 11300.2 11301 11302 11303 11304 |
| 1 | 23 | z | 18 | long suspension | 16070.2 / 16070.0 | 16048 / 16048.2 | 16053 16052 16051 16050 16049 16050.2 16051.2 16052.2 16053.2 |
| 2 | 44 | x | 10 | suspension (stone towers) | 18051.2 / 18051.0 | 88 | 11268 11269 83 82 81 |
| 3 | 61 | z | 10 | suspension | 18050.2 / 18050.0 | 11271 | 11270 11272 11275 11274 11273 |
| 4 | 78 | x | 6 | arch (steel truss canopy) | 18052.2 / 18052.0 | 18069 | 18067 18065 18063 18061 18059 18057 |
| 5 | 96 | z | 6 | arch | 18053.2 / 18053.0 | 18070 | 18058 18060 18062 18064 18066 18068 |
| 6 | 114 | x | 1 | plain girder | 18051.2 / 18051.0 | 88 | 87 88 |
| 7 | 128 | z | 1 | plain girder | 18050.2 / 18050.0 | 11271 | 11271 11265 |

Pieces are `id.state`; along x every deck piece is written at state 0 or 2, along z the z pieces at 0 or 2. RAIL has one
record per axis (59 / 16002 / 90, 60 / 16003 / 91), POWR one per axis, HWAY one per lane axis (`netcat.py tables`).

## 2. The pick (stock rule)

| step | where | what |
|---|---|---|
| which file | `FUN_10014a23` (manager vt+0xf0, the drag commit) | netType 1 ROAD reads the vector at `DAT_100323b0`, 2 RAIL `DAT_100323b8`, 3 POWR `DAT_100323bc`, 4 HWAY `DAT_100323b4`; it calls manager vt+0x144 = `FUN_1000122a` (vt+0x148 = `FUN_10002693` for highways) only when that vector is not empty and the drag holds more than 3 cells `[CONFIRMED @ 0x10014a23]` |
| span | `FUN_1000122a`, walk from 0x100012eb | the first run of drag cells where `sc3_ntwrk_test_cell_water` (terrain vt+0x54) holds, with a dry cell after it; any surface occupant on a run cell (manager +0x3c vt+0x78) cancels the bridge `[CONFIRMED @ 0x1000122a]` |
| axis | same, after the walk | the run's x extent `< 2` with a z extent: axis 1 (along z), length = z extent; else axis 0, length = x extent. `local_28` = length + 1 = the number of water cells `[CONFIRMED @ 0x1000122a]` |
| record | same, the loop at the `LAB_100014b8` jump | records in file order, each `[len, axis, minLen, ...]`: the FIRST with `axis == the run's axis` and `minLen <= local_28` `[CONFIRMED @ 0x1000122a]` |
| height | `FUN_1001a5b5` at 0x10001368 / 0x100013b9 | the lowest vertex over the run (the water surface on water) is the deck surface. It sets where the deck sits, not which record |
| price | `budget vt+0x54(0x3e82)` x `local_28` | the same price per water cell for every type; question `vt+0x140(0x28b)` (0x2d2 for power), no funds `0x2e0` `[CONFIRMED @ 0x1000122a]` |
| layout | after the question | `k` = how many whole C lists fit in `local_28` (at most 0x100), `ac = (local_28 - k * |C|) >> 1` B cells first, then C x k, then the rest as D; A and E on the ramp cells `[CONFIRMED @ 0x1000122a]` (`fbx_layout` in `sc3netmod_forcebridge.c` is the same rule) |

So for a road the type is a function of the WATER SPAN LENGTH and the axis only: 1..5 water cells plain, 6..9 arch,
10..17 suspension, 18 and more long suspension. Not the terrain height, not the city, not money. Highways ignore minLen
(`FUN_10002693` matches the axis key only, `NETBRIDGE.md` 2). Measured in this round: the avenue drags of
`verify/spbridge/RESULTS.md` built the family the table predicts for their span length in every case.

Forced bridges over land (`FORCE_BRIDGE.md` 2) call the same `FUN_1000122a` with the span answered as water, so the
same length rule picks the family (19 cells: suspension, 27: long suspension, measured by forcebridge).

## 3. Where a player choice could enter (not built: owner calls)

1. **Per drag, at manager slot +0x144** (manager vtable 0x1002c7bc). `FUN_1000122a(this, path, ..., netType, vector,
   ...)` reads the record list only through its `vector` argument (`*param_4` begin, `param_4[1]` end). A wrapper can
   pass a temporary vector holding one copied record (the chosen family for this axis) and fall back to the stock vector
   when that record's minLen is above the span. forcebridge already wraps this slot, so a selector belongs in the same
   file (`sc3netmod_forcebridge.c`) and its mode switch (`sc3_force_span_*`) gets a sibling `sc3_bridge_type_set(int)`.
   Constraint: with a span shorter than a record's minLen, `k = 0`: the bridge is B / D only, no towers or arch (the
   suspension look needs at least 5 cells of C). The selector should offer only families whose minLen fits, or a
   package adds shorter records for that family (NETBRIDGE.md 4, `bridges` insert).
2. **Data, per install**: a netpack `bridges` edit reorders or deletes records (`NETBRIDGE.md` 4). Global, not per drag.
3. **The question dialog** (manager vt+0x140, id 0x28b): the stock Yes / No could become a chooser (Engineer's Report
   with buttons per family). roadmenu's ONEASK already wraps vt+0x140 for multi-row drags.
4. **UI**: the road tool panel (sc3resize_roadmenu.c) has room for a radio row "Puente: Auto / Viga / Arco / Colgante /
   Colgante largo" next to Forzar puente.
5. **Multiplayer**: a session replays a drag from its Apply arguments on every PC (`MP_COMMANDS.md`), so a chosen type
   must travel in the `net` record (as the force mode would), else the other PC builds the stock pick.

## 4. Why parallel bridges look like two bridges

An avenue or boulevard drag (roadmenu: one stock drag per row, `sc3_force_bridge_batch` for forced rows) builds one
stock bridge per row. Same span length, so the same record and the same layout: at every step along the span both rows
hold the same piece at the same state (measured). Each piece's art carries its full cross-section: a railing (or truss,
cable, tower leg) on both of its edges. Side by side that is railing, railing, gap at the shared edge, and a tower /
arch per row.

The frames say which part is which. Every bridge piece with railings has 40 frames (2 layers, `NET_ART.md` 8.2): layer
0 is the whole piece, layer 1 is the part in FRONT in that slot (the near railing, the near tower leg, the near cables),
drawn again over the cars. Layer 1 of slot r + 2 (the piece turned half a circle) is therefore the BACK side of slot r
seen from outside. Six pieces have no layer 1 and only a low curb on each edge: the ramps 18052 / 18053 / 16067 /
16070 and the arch approach decks 18069 / 18070.

## 5. One-piece parallel bridges (SPB block, package `bridge_onepiece`)

### 5.1 Art (`re/tools/netmod/spbridge_art.py`)

Per deck piece with a layer 1, three variants: side A open, side B open, both open (the middle row of a boulevard). A
side's structure is found geometrically, per frame, from the stock frames only:

- The side's PLANE: the railings / legs / trusses stand a little inside the edge. Fit per piece: layer 1 of slot r + 2
  (that side from the front) put on a candidate plane and projected into slot r (the same side from behind) must land
  on pixels of the same colour. Measured: 0.08 of a cell in from the edge (plain, suspension), 0.14..0.16 (long
  suspension), 0.18 (arch).
- The side's STRUCTURE in slot r where it is in front: the layer-1 pixels that pass that projection test (cross beams
  and lateral bracing in layer 1 fail it: they are not on the plane), plus the railing volume (the plane from the deck
  to 12 zoom-3 px above it). Where it is at the back: the same pixels of slot r + 2 projected into slot r.
- Deck height: 55 zoom-3 px above the cell's registration point on every deck piece (yellow line fit on zooms 3 / 4;
  the car lanes run at 1806 / 32 = 56.4). Ramps: their lanes' slope.
- Removing a FRONT side: its pixels take what was behind them. At deck level: the same deck point as slot r + 2 shows
  it (there that strip is at the back, in view), else the deck shifted along its axis (it repeats), held inside the
  railing plane. Above 20 zoom-3 px (tower beams): the frame's own pixel shifted across the deck. Layer 1 becomes empty.
- Removing a BACK side: its pixels become transparent (the twin row behind shows through), the strip between the
  railing plane and the edge is painted with the deck (the long suspension bridge's red girder stands there: without
  this the two decks had a 0.3-cell hole between them), beams above 20 zoom-3 px are refilled by the shift.
- Per family (owner request "towers / arches / cables spanning the full width"):
  - plain: one deck, railings on the outer edges only;
  - suspension (stone towers 83 / 11275): the inner legs STAY as a central pier, the tower stands across both decks
    with two arches (Brooklyn layout); inner cables and railings go;
  - arch: the inner trusses go up to 20 zoom-3 px above the deck (hangers, lower chord); above that the arch tops and
    their lateral bracing stay, so the two canopies read as one canopy over the wide deck. The stone pylons at the
    arch ends (18057 / 18058) keep their inner pylon;
  - long suspension (red towers): inner legs, cables, girders and railings go; the cross beams continue (one wide
    portal tower).
  - ramps and curb pieces (0.2.0, stream spbridge2): the ramps 18051 / 18050 (plain, suspension), 18052 / 18053 (arch),
  16067 / 16070 (long suspension) and the arch approach decks 18069 / 18070 carry a railing or a low curb / girder on
  each edge and nothing that spans the cell; side by side they made a short median at each bridge end. Their deck
  climbs along the axis (fit on the yellow paint per slot: 0 + 16 u along x, 0 - 16 v along z; the slots where the
  deck climbs towards the viewer show it at a grazing angle, their fit has 18 hits of 60). Measured on the stock
  frames (zoom 4, all 4 slots): edge structure at c 0..0.12 of the width, white edge line at 0.16, lane asphalt
  0.20..0.44, yellow centre line 0.44..0.56. An open side (`ramp_open_frames`): the structure on that edge goes (layer
  1 in front, the turned slot's layer 1 at the back, or the curb volume up to 10 zoom-3 px when there is no layer 1;
  everything past an open back edge), and every pixel whose line meets the deck plane between that edge and c 0.24
  takes the frame's own lane asphalt at the same point along the deck, mirrored about c 0.24 (so the texture
  continues), the other lane mirrored where the near one is hidden, never a reddish pixel. Past an open back edge the
  deck is carried 0.12 of a cell over the sprite's transparent pixels, so it covers the twin's edge (without it the
  grazing slots showed a slit). Removed pixels that would show the deck behind a CLOSED railing take the kept pixels
  next to them; a removed front structure in front of a closed back side gets that side's structure back from the
  turned slot's layer 1 (`back_image`). The middle of the deck stays plain asphalt (owner 2026-12-07).
- long suspension decks (0.2.0): the light / dark blocks at zoom 4 came from `open_piece_frames`' deck fill, which takes
  each removed pixel from one of three sources (the frame, the turned frame with a lighting gain, a shift along the
  deck), a different one per patch; the red specks were hanger feet and cable pixels the turned slot's layer 1 does
  not project onto exactly, and lane pixels with red in them copied by the fill. The ten decks 11266, 11301..11304,
  16048, 16050..16053 now take the ramp path (one source); every long-family frame gets `despeckle` (reddish blobs of
  6 px or fewer ringed by asphalt take the asphalt); the towers 11300 / 16049 get their stock lane pixels back where
  the cut left red over the lanes (`tower_deck_restore`). A few 1-2 px red dots remain on the tower cells (owner
  picture 02).
- Ids: `bridge_onepiece` 0.2.0 uses 31000..31137: the 40 slots of 0.1.0 (3 per piece, piece order of
  `spbridge_art.art_pieces`, the ramps 18051 / 18050 now built in their reserved slots 31000..31002 / 31009..31011)
  and 6 slots appended for the curb pieces (31120..31137). A slot never moves: a save holds the variant ids, and the
  save's variant section restores an id whatever its base is now (measured: a renumbered dev build restored 92 tiles
  onto the wrong pieces and SPB then wrote those wrong bases).
- Lighting: the slots are lit differently, so deck pixels taken from the turned frame get a per-channel gain (median
  ratio over deck points both frames show) before use; the frame's own deck is tried first.

### 5.1b Lane markings (stream bridgelanes, round 2026-12-06 part 5, `bridge_onepiece` 0.3.0)

Owner 2026-12-08: the avenue's white lane lines did not carry onto the bridge. Measured on top-down unwraps of the
frames (zoom 4, all 4 slots; `verify/bridgelanes/owner_shots/00_cross_sections_zoom4.jpg`): the land avenue half
21700 and every stock road deck share one cross-section, solid white edge lines at 0.16 / 0.84 of the cell (deck
0.15..0.17 / 0.81..0.84, land 0.16..0.18 / 0.83..0.85) and the centre line at 0.46..0.52 (7 of 128 columns on both).
The land half paints the centre as white dashes (`lanelines.py`: 4 per cell, dash 0.375 of the 0.25 period, centred,
zoom 2 and up), the deck kept its yellow line. `spbridge_art.lane_paint` runs after the cut on every one-piece form
(so `bridgemat.py`, `viaduct_art.py` and `deco_art.py` get it too):
- mask 1 / 2: the yellow footprint becomes the land dashes (same phase: `dash_on` is symmetric inside a cell, so any
  state and direction meets the land road), the rest of the footprint lane asphalt reflected from beside the line;
  the open side's solid line is repainted at 0.16 where the cut removed it (ramps, curb pieces, long decks).
- mask 3 (boulevard middle row): the yellow footprint becomes a two-line median (white, c0 +- 0.045 in 0.3.0, c0 +-
  0.30 since 0.4.0 (stream bridgeends2, owner 2026-12-10 "the third lane and the median is not well-positioned": at
  0.045 each direction's third lane, outer row 0..0.16 + middle row 0..0.455, was 0.615 of a cell wide against the
  land boulevard's 0.32, and the median a thin double line; 0.30 puts the lines at 0.2 / 0.8, where the land middle
  row 20701 has its median edge lines), line width
  0.024) and the row's own edge lines at both open edges are replaced by asphalt from 0.14 further in.
- Zoom 0 / 1: the yellow line becomes asphalt (the land has no lines there either).

### 5.1c The land cells next to the bridges (ABT block, `sc3netmod_abt.c`, `avenue_bridge` 0.4.0)

AVB leaves the plain road slope rows (31 / 32) between the transition row and the ramps stock and BVB leaves every
slope column there stock (3 plain roads with sidewalks for 1 to 3 cells on every bridge built in the lab). ABT writes
look-only twins on them (stock base, stock lanes, saved as the base) after AVL / BV, before AVP's give-back loop
(which skips ABT's cells and returns the rest): the avenue's own one-way slope look (avenue_lanes' `avlp` twins
21728..21731, chosen with `avl_cross_want` for the travel side of the transition cell) and, on a boulevard,
`avla <twin> <base> <mask>` twins 33600..33611 (`approach_art.py`: 31 / 32 / 11201 / 11202, side A / B / both open:
the ramp cut + `lane_paint`). 21747 (BVB middle transition) draws a boulevard middle. Only ends whose transition piece
is in place (an accepted AVB / BVB end). Off: `SC3NETMOD_ABT=0`. Slot-0 road axis of the slopes, measured from the
yellow line: 31 / 11201 along v, 32 / 11202 along u; a local side's world side is (side at state 0 + state) & 3
(`avl_row`'s rule), checked in game on both axes (boulevard along x and along z).

### 5.1d Bridge ends with no flat row (stream bridgeends2, round 2026-12-10, owner items 5 / 7)

A forced bridge drag (FORCEBRIDGE keeps FB_APPROACH = 4 cells at each end inside the drag) started on open ground has no
flat row between its dead end and the ramps: U-turn pair / cap column, 11201 or 11202 slope row, 31 or 32 slope row,
ramp (measured 2026-12-10, Roadless Paradise, statues bridge along x). AVB wanted its merge / split pair on a flat row
and refused the band ("the row 3 in (11203 / 11203) is not a straight half"); BVB trimmed the slopes and the boulevard
run kept 1 column, below BV_MIN_COLS, and was dropped. So the land drew stock roads and ABT had no transition piece.
- AVBSHORT (`sc3netmod_avl.c`, avl_end's AVB branch): when the slope rows reach the band's other end and it is the stock
  U-turn pair, the bridge end is accepted with no transition row. The U-turn converts, avenue slope rows get their
  one-way halves, plain road slope rows stay stock and get AVB HOP. Load rule: only when the pair already holds AVL's
  U-turn. Off `SC3NETMOD_AVBSHORT=0`.
- BVBSHORT (`sc3netmod_bv.c`, bvbs_case): a run BVB cut to 1..3 columns, nothing past its other end and nothing beside
  it up to the ramps, converts: 1 column = BV's cap pieces only; 2 or 3 = cap, (middle column,) BVB transition column.
  Load rule for 1 column: only when the column already holds the cap. Off `SC3NETMOD_BVBSHORT=0`.
- ABT takes AVL's U-turn piece or a BV cap piece as the end piece past the slopes (the avenue's travel side from the
  U-turn pair's geometry). Off `SC3NETMOD_ABTSHORT=0`.

### 5.1e One-way decks: 2 lanes each way on avenue bridges, 3 on boulevard bridges (stream bvdeck, round 2026-12-11)

Owner 2026-12-11, items 3 / 4 and the known issue of sc3mods-2026-12-10 (verify/bvdeck/RESULTS.md). Causes: masks 1 / 2
serve both avenue rows (solid median-side line at 0.16) and boulevard outer rows (land 20700: dashed third-lane divider
at 0.12); the middle row was asphalt between two lines; every form copied its stock base's lanes (one lane each way per
row) and AVB / BVB merged the land lanes into those slots.
- ONE-WAY forms, 5 per one-piece piece (grant 43000..44499; bridge_onepiece 43000 + 5 slot + kind, derived packages in
  their own blocks): avenue row A / B (masks 4 / 5, art of masks 1 / 2), boulevard outer row A / B (6 / 7:
  `bvdeck_art.outer`, 20700's divider sampled at the same deck point), boulevard middle (8: `bvdeck_art.middle` /
  `trees`, 20701's lines and grass at deck height; since decknotree (2026-12-11, owner "don't put trees on avenues on
  bridges") grass only on every piece, `bvdeck_art.TREES = [False]`; bvdeck's raised trees stay available behind that
  switch). The land slope twins 33612..33615 keep their trees. Lanes `owlanes.py`: masks 4..7 both lanes one way (curb slot = the stock lane, median slot =
  it reversed), mask 8 the third lanes at z 14 / 241; curve shapes 44400..44412. Offline: 1,638 compiles in 7
  languages, 60 + 32 seam checks (`owlanes_seams.py`) with 0 problems.
- AVB end kind 12 / BVB `bvow`: chosen on an edit when `owb_capable` (2 / 3 twin runs, every cell with its one-way
  form, so never with a crossing under the deck) and the far side converts (`avl_band_ok` / `bv_takes`); at a load
  only when the ramps already hold one-way forms. No merge / split; avenue slope rows convert one-way; boulevard slope
  columns get BVS's sloped outer and the twins 33612..33615 (`bvbw`, art of 27108..27111, lanes 14 / 241). SPB writes
  the one-way forms only when every ramp of the group is marked and the land past each ramp is one-way; a half-marked
  group re-decides its marked ends once (heal); a ramp whose mark changes widens SPB's pass box. Off:
  SC3NETMOD_OWDECK=0.

### 5.2 The rule (`re/harness/src/sc3netmod_spbridge.c`)

See the file header. In short: after every ROAD retile pass and once after a city load (RBT's hooks, after AVL), every
road bridge RUN (ramp to ramp along one axis) whose neighbour row holds a run with the same ends and the same piece and
state at every step is a pair; each deck cell gets the variant open towards each side that has a twin, or goes back
to its base. Written with the game's piece writer `FUN_10008919` at the cell's own altitude (occupant vt+0xc0), so a
forced land bridge keeps its deck height. Saves as the stock piece. Off: `SC3NETMOD_SPB=0`.

## 6. Rail and highway bridges (stream hwrail1, round 2026-12-06 part 4)

Owner 2026-12-07: the last kind of the special bridges, "autopista y riel". Results and pictures: `verify/hwrail1/RESULTS.md`.

### 6.1 The records (`RAIL_GRND_Bridges.txt`, `HWAY_GRND_Bridges.txt`, raw values `id << 8 | state`)

| net | record | axis key | minLen | A | B | C (repeats) | D | E |
|---|---:|---|---:|---|---|---|---|---|
| RAIL | 0 | 0 (x) | 1 | 59.2 | 16002.0 | 90.0 16002.0 | 16002.0 | 59.0 |
| RAIL | 1 | 1 (z) | 1 | 60.2 | 16003.0 | 16003.0 91.0 | 16003.0 | 60.0 |
| HWAY | 0 | 0 | 1 | 16055.0 | 16045.0 | 16045.0 16043.2 16045.0 | 16045.0 | 16054.2 |
| HWAY | 1 | 1 | 1 | 16047.2 | 16044.0 | 16044.0 16042.0 16044.0 | 16044.0 | 16046.0 |
| HWAY | 2 | 2 | 1 | 16054.0 | 16045.2 | 16045.2 16043.0 16045.2 | 16045.2 | 16055.2 |
| HWAY | 3 | 3 | 1 | 16046.2 | 16044.2 | 16044.2 16042.2 16044.2 | 16044.2 | 16047.0 |

`SUBW_GRND_Bridges.txt` holds no record (its first value, the count, is 0) and the subway is underground: no subway
bridge exists. `POWR_GRND_Bridges.txt` has one record per axis (power line spans on towers, no deck): nothing to join,
not treated.

- **Rail**: the same builder as road (`FUN_10014a23` -> manager vt+0x144 = `FUN_1000122a` for netType 2, section 2),
  the first record of the run's axis with minLen <= the water cell count. minLen is 1, one record per axis: every rail
  bridge is one family, a ballast deck on two red truss girders (16002 / 16003), a trestle pier on a stone base every
  second cell (90 / 91), masonry abutments (59 / 60). Measured in game (two lab cities, five sites): 4, 5, 6, 12 and 18
  water cells built A / C x k / B, D / E exactly as the layout rule of section 2 predicts (`verify/hwrail1/RESULTS.md`).
- **Highway**: `FUN_10014a23` -> manager vt+0x148 = `FUN_10002693` (`sc3_ntwrk_build_median_run`). Its loop runs twice
  (`param_2._3_1_` 0 and 1, the second at `code_r0x10002c0f`), takes one record per carriageway (lane key 0 / 2 for an x
  run, 1 / 3 along z; minLen is never read, NETBRIDGE.md 2), and writes every step as a PAIR of cells: the first
  record's piece at (`local_68`, `local_6c`) and the second's at (+`local_48`, +`local_58`), the cell across
  [CONFIRMED @ 0x10002693, the `sc3_ntwrk_write_piece` pairs after `local_11 != 0`]. The layout is road's: k whole C
  lists, (rest >> 1) B cells, the rest D (`local_90`, `local_98`, `local_a4`). So a highway bridge is always ONE
  structure of two cells. Measured: x 81..92, z 0 = 16055.0 16045.0 16043.2 16045.0 ... 16054.2, z 1 = 16054.0 16045.2
  16043.0 16045.2 ... 16055.2.

### 6.2 What the stock game draws (pictures `verify/hwrail1/owner_shots/07`, `08`, offline `spb_preview.py`)

- **Highway: already one piece.** Each carriageway cell is half of the bridge: its lanes sit off-centre (lanekit:
  16045 lanes at z 110 / 194 of 256, 16043 at 61 / 145), a wide shoulder and a white edge line on the outer edge, half
  of the median barrier on the inner edge, and the pier 16043 draws half of one hammerhead pier, so the two cells read
  as one deck with one median and one pier row. Nothing to change.
- **Two highway bridges never touch.** The stock highway tool refuses a highway band directly beside another (nothing
  built, no dialog), on land and on water; one free row between them is the closest it builds (U-087). So the "highway
  next to a parallel highway" case does not exist in the stock game.
- **Rail: two separate bridges.** The ballast deck stops 0.18 of a cell short of each edge (2 / 98 percentiles of the
  ballast pixels, all 4 slots agree), the girders stand there, and the cell edge is empty: a pair shows girder, gap,
  girder and two pier rows.
- **Building a rail pair** (stock behaviour, U-088): a rail drag directly beside an existing rail bridge is refused
  (nothing built, no dialog) wherever the first rail's approach terraform left the next row twisted; it builds where
  both rows run over terrain already shaped alike (in the lab: old avenue sites). Demolishing one span cell of a rail
  pair removes BOTH rail bridges whole, ramps included (stock pieces, SPB off, same cells: the same).

### 6.3 One-piece rail bridges (package `bridge_onepiece_rail`, SPB block)

- Art (`spbridge_art.py build <dir> --net rail`, `rail_open_frames`): deck surface fitted on the stock frames: e = 58
  zoom-3 px on 16002 / 90 / 16003 / 91 (the only height where the ballast spans the same cross band in all 4 slots),
  0.5 + 16 u (59) and 0.5 - 16 v (60) on the abutments (their lanes equal the road ramps' 18051 / 18050, fit spread
  0.005). An open side: every pixel whose line meets the deck between that edge and 0.17 of the width takes the
  ballast of the middle band between the two tracks (0.43..0.57, mirrored back and forth) at the same point along the
  deck, so the deck reaches the edge and the girder top goes; at the back the deck runs on 0.03 past the edge and what
  this cell draws further back is cleared; at the front what hangs below the deck (the girder truss, the pier) stays,
  the twin in front covers it. The frames get a canvas holding the whole cell diamond (the stock frames are up to 8 px
  narrower than the cell at zoom 4: without it every cell joint of the seam showed a hole) and an `anchors.json`. The
  abutments carry the open band 0.08 further at their high end (the stock abutment meets the deck 1.5 px low).
  Piers stay: two pier rows under one deck.
- Rule (`sc3netmod_spbridge.c`): the road rule with the rail pieces (twins: same ends, same piece and state at every
  step) plus one more test: the two runs stand at the same altitude (occupant vt+0xc0 of the middle cell). The run walk
  reads RAIL occupants (manager vt+0x14c with netType 2), on the rail retile pass (`FUN_1001547b` with net 2, rb_pass)
  and once after a load. Off: `SC3NETMOD_SPB=0` (all) or `SC3NETMOD_SPB_RAIL=0` (rail only).
- Ids 32800..32817 (3 per piece: 59, 16002, 90, 60, 16003, 91), saved as the stock piece.
- Mixed neighbours (road beside rail): not built. They do not fall out of this code: the twin test needs the same piece
  in both rows, the decks stand at different heights (road 55, rail 58), and road and rail bridges of one length belong
  to different families with different piece layouts. Owner call.

## 7. The player picks the type (stream bridgepick, round 2026-12-09, BRIDGEPICK)

Owner 2026-12-09: "si al construir un puente la longitud permite varios tipos que al elegir si o no el panel muestre que
tipo de puentes hay disponibles". Built as option 3 of section 3 (the question becomes the chooser), with the record
swapped at the question itself. Results and pictures: `verify/bridgepick/RESULTS.md`.

### 7.1 Where (disassembly of FUN_1000122a, SIMNTWRK 2.0.949)

| what | where |
|---|---|
| L (water cells, `local_28`) | `[ebp-0x24]`, set at 0x10001449 (`inc eax`, the extent + 1) |
| axis | byte `[ebp+0xf]` (`param_2._3_1_`), 1 = along z, set at 0x10001445 / 0x1000148e |
| netType | `[ebp+0x10]`; the vector end `[ebp+0x14]` (param_4 reused) |
| record walk | 0x10001468..0x100014b6: ESI steps through the vector; it stops at the first record with `[esi+4] == axis` and `[esi+8] <= L`, ESI = record + 0xc, byte `[ebp-0xe]` = 1 [CONFIRMED @ 0x10001483..0x10001488] |
| price | 0x100014b8: budget vt+0x54(0x3e82) x L (EDI), the same for every record |
| question | 0x100014fc `call dword ptr [eax+0x140]` (push price, push 0x28b / 0x2d2), `sete [ebp-0x5d]` = declined |
| decode | 0x1000153c..0x10001620: the five lists are copied from ESI into locals; the layout (k, ac) at 0x10001621 reads only the copies |

So the record the builder lays is the one ESI points at when the question returns. sc3netmod BRIDGEPICK patches the 6-byte
call at 0x100014fc to its own thunk (`sc3netmod_bridgepick.c`), which keeps ESI on the stack, answers, and pops it back.
Nothing else in the function changes. Off: `SC3NETMOD_BRIDGEPICK=0` (the call is not patched).

### 7.2 Which types are offered

For one drag: every record of the game's own Bridges vector (`DAT_100323b0` road, `DAT_100323b8` rail: the stock file
or the installed packages' merged one) plus every SHIPPED record (`k_bp_road` / `k_bp_rail`, generated from
ROAD / RAIL_GRND_Bridges.txt of the GOG install), with the span's axis and minLen <= L, the same content listed once,
longest band first. The game's own pick is selected when the window opens. With the release's installed packages
(the four decorated looks) a road span lists:

| L | types | stock pick |
|---|---:|---|
| 1..5 | 2 (obelisks, girder) | obelisks |
| 6..9 | 4 (+ statues, arch) | statues |
| 10..17 | 6 (+ gate towers, suspension) | gate towers |
| 18+ | 8 (+ lamp viaduct, long suspension) | lamp viaduct |

An optional look from `extras\bridge_looks` (a material variant or the viaduct) replaces the decorated record of its
band in the vector, so the list then shows it instead (the chooser lists what the vector holds: files, not a menu). Rail
has one record per axis: no window (the stock question). A picked stock family whose record a package deleted builds
stock pieces (saved as themselves).

Types above the span's band are not offered (the game's own minLen rule). Measured with the test switch
`SC3NETMOD_BRIDGEPICK_ALL=1`: the long suspension record on a 6-cell span laid `16067.2, 11266 x 6, 16067.0`, k = 0, only
the B / D deck piece, no towers and no cables (picture `verify/bridgepick/owner_shots/08`). The suspension family on a
short span gets B / D = 88 (a plain deck), the arch family B / D = 18069 (the approach deck, no arch).

### 7.3 Rows, forced bridges, multiplayer

- Avenue / boulevard (roadmenu): `sc3_force_bridge_batch(1) .. (0)` brackets the rows; forcebridge.c calls `bp_batch`.
  The first row's window shows the price times the rows (sc3resize ROADMENU `g_rdm_inb` / `g_rdm_ask_rows_left`), its
  answer and look go to every later row (the same family or package on that row's own axis record, if it fits its span,
  else that row's stock pick). One look on every row keeps SPB's one-piece rule (same piece at every step). When the first
  row went through the stock question (one type), every row does (ONEASK as before).
- Force bridge: the forced span reaches the same question, so the window opens on land too. Not when forcebridge planned
  a crossing over a network under the span (`g_fb_nunder`): that plan was made for the stock pick, so the stock pick is
  built.
- Multiplayer: never in a session (`sc3mp_running`). A session records the drag and answers its questions Yes at apply on
  every PC (`sc3mp_cmd.c` ask_answer), so a pick made on one PC could not replay: the session builds the stock pick.
  Replaying a pick would need a byte in the `net` record (the drag's record) and the apply to set it before the commit.

## 8. Price by structure (stream bridgeprice, round 2026-12-09, BRIDGEPRICE)

Owner 2026-12-09: "los puentes con mayor cantidad de estructura deberían ser más caros". Results and pictures:
`verify/bridgeprice/RESULTS.md`.

### 8.1 Where the price is made, shown and charged (SIMNTWRK 2.0.949, disassembly)

| what | where |
|---|---|
| price | FUN_1000122a 0x100014b8..0x100014d0: `budget(manager +0x38) vt+0x54 GetCost(0x3e82)` x L (`[ebp-0x24]`) -> EDI -> `[ebp-0x94]` (local_98). The same for every record |
| funds test | 0x100014d6 `vt+0x10 GetTotalFunds` (int64) against EDI; short: `vt+0x140(0x2e0, 0)`, declined |
| question | 0x100014fc `vt+0x140(0x28b, price)` (0x2d2 for power): the Engineer's Report shows the price it is passed |
| price out | LAB_10002656 0x1000266a: `*param_6 = [ebp-0x94]` when the span was laid |
| charge | caller FUN_10014a23 (manager vt+0xf0): 0x10014dce..0x10014dda `[ebp-0x5c] = [ebp+0x20]` (the bridge price, param_6 of vt+0x144) `+ [ebp+0x14]` (the drag's own cost); 0x100151b4..0x100151bc `budget vt+0x14 WithdrawFunds([ebp-0x5c])`. When vt+0x144 returns non-zero, 0x10014ddd jumps past the withdraw (measured: two stock refusals 0x285 after Yes left the funds unchanged) |
| maintenance | none per bridge. SimTransit 0x10008e63 (Linux demo `cSTTrafficLayer::RecalculateBudgetRoad`): `mgr vt+0xc4` (NumRoadOccs = manager +0x10, +1 per occupant with type bit 0x8000 in SIMNTWRK FUN_10013a2a) x `OptimalMonthlyFundingCostPerRoad` (DAT_1001f0fc, tunable read in 0x100015b1) + `vt+0xc8` x the highway rate. A bridge cell is one road occupant, whatever its family |

`[ebp-0x94]` is also the walk's vector end before 0x100014d0 (0x10001462, 0x1000147b); after 0x100014d0 only 0x1000266a reads
it. So a value written there while the question runs is exactly what is charged.

### 8.2 The measure and the factors (`re/tools/netmod/bridgeprice_measure.py`)

Per look (every record along x: the stock families, rail, every `bridges` insert under examples/), the span laid with the
layout rule of section 2 for the band's picture length; for every span cell the frame (layer 0, view 0, zoom 3) is counted:
opaque pixels above the top outline of the cell's diamond at the deck height (S.DECK_E = 55 zoom-3 px; frame pixel
(px, py) with anchor (L, T) is at (px - L, py - T) from the cell's registration point). Plus, for each ramp that is a
variant, what it adds over its stock base (the decorated looks put towers, obelisks, statues on the ramps): pixels above
the ground line, variant minus base. measure = (span pixels + ramp pixels) / span cells. The deck, its girders and piers
under the deck are left out (every look has a deck).

`factor = 1 + (TOP - 1) x (measure - floor) / (measure_long - floor)`, floor = the smallest road measure (122, the plain
girder and the viaduct), measure_long = the stock long suspension (956), TOP = 2.75, clamped 1..3, rounded to 0.05. Rail
has one family: 1. Linear, so equal art gives an equal price and the ordering is the art's.

| look | band | px / span cell | factor |
|---|---:|---:|---:|
| long suspension (stock, grey, green) | 18 | 956 | 2.75 |
| suspension (stock, concrete, red brick) | 10 | 954 | 2.75 |
| obelisks (decorated) | 1 | 762 (2,435 on the ramps over 4 cells) | 2.35 |
| arch (stock, steel, green) | 6 | 687 | 2.20 |
| gate towers (decorated) | 10 | 267 (1,372 on the ramps over 12 cells) | 1.30 |
| statues (decorated) | 6 | 219 | 1.20 |
| lamp viaduct (decorated) | 18 | 141 | 1.05 |
| plain girder (stock), low viaduct | 1 | 122 | 1.00 |
| rail bridge (stock) | 1 | 91 | 1.00 |

Shipped as data: `re/harness/data/bridgeprice.ini` -> `<game>\mods\netmod\bridgeprice.ini` (stage_lan_release.py),
`[factors] <look>=<factor>`, look = the chooser's picture name. A look not listed takes its band's stock family factor.

### 8.3 The block (`sc3netmod_bridgeprice.c`, applied in `bp_question`)

The question thunk of section 7.1 stays patched while BRIDGEPRICE or BRIDGEPICK is on. Every candidate gets
`stock price x factor` (integer hundredths); the laid record's price goes into `[ebp-0x94]` and into the question; the
stock funds test is run again for that price (short: the stock 0x2e0 message, nothing built). Rows of an avenue /
boulevard: each row its own record's price. Forced spans reach the same question. Multiplayer session: factor 1 (the
stock price on every PC). Off: `SC3NETMOD_BRIDGEPRICE=0`.
