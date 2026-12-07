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

### 5.2 The rule (`re/harness/src/sc3netmod_spbridge.c`)

See the file header. In short: after every ROAD retile pass and once after a city load (RBT's hooks, after AVL), every
road bridge RUN (ramp to ramp along one axis) whose neighbour row holds a run with the same ends and the same piece and
state at every step is a pair; each deck cell gets the variant open towards each side that has a twin, or goes back
to its base. Written with the game's piece writer `FUN_10008919` at the cell's own altitude (occupant vt+0xc0), so a
forced land bridge keeps its deck height. Saves as the stock piece. Off: `SC3NETMOD_SPB=0`.
