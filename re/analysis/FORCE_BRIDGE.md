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

## 4. Networks under the deck (owner call 2026-12-06: networks only, never on a column cell)

The blocker, measured: a cell has one surface occupant (layer manager +0x3c, read by vt+0x78), every bridge piece
is Protected, and the crossing matrix at 0x100318ac (`FUN_100167d4`) has no (bridge piece, network) crossing. A road
dragged under a land bridge stops on both sides of the deck. Options, cheapest first:

| option | what it takes | traffic | mods-off save |
|---|---|---|---|
| A. Rail under a road bridge, road under a rail bridge | new crossing pieces = variants of the level crossing 69 (road x rail) with two-layer art (ground network + deck: the bridge pieces already have two layers, `l1_zZ_rR.png`), one per span piece x axis, only for span pieces with no column (11268 / 11269 / 18051 have towers or ramps: excluded). A DLL predicate lets the drag replace a non-column span piece (Protected test `FUN_1001a7f7`), XCROSS maps (span piece, 69) to the art variant, Collapse.txt adds the variants to the bridge group | the level crossing's: cars and trains each keep their axis, no interchange is possible between road and rail anyway | SAVEBASE stores 69: a stock game shows a level crossing in the middle of the bridge (deck art lost) |
| B. Road under a road bridge | the same art, but both networks are ROAD: one ROAD piece per cell, so a crossing is an intersection and cars could turn between deck and ground. Needs a new piece class whose turn matrix allows straight-through only (re/analysis/NET_LANES.md: road density follows per-piece turn matrices; whether trip routing honours them too is not measured) | unproven: the router may still join the two levels | stores a stock 4-way piece: a stock game shows an intersection |
| C. Highway under a road / rail bridge | highway is netType 4 with its own crossing pieces (road x highway 11258); a third combination of art per span piece | as 11258 | as 11258 |
| D. Nothing under the deck, a gap the player can see | today's behaviour, no work | - | - |

Columns: in the suspension families the towers stand on fixed list positions (11268 / 11269 pairs), the plain and
layered families have pylons drawn on every span piece (90 / 16002 on rail, 11300..11304), so "between the columns"
depends on the family: per piece id, from the art (not measured this round).

Not done this round: highway bridges (vt+0x148 `FUN_10002693` not wrapped), power-line bridges, the multiplayer
replay (section 5).

## 5. Multiplayer

A session replays a network drag from its Apply arguments (manager vt+0xf0, MP_COMMANDS.md `net`) on every PC, each
with its own local mode, and the mode is not in the record. So in a session the block does nothing (stock drags, logged
once) and `sc3_force_bridge_blocked` gives the reason, as forcetunnel does. **Forced bridges are not replayed.** What a
replay would take: record the mode with the `net` command and set it around the apply on every PC (the band, heights
and refusals are computed from the cells and the terrain, which a session keeps identical).

## 6. Panel export

`const char *__cdecl sc3_force_bridge_blocked(int net)`: NULL when the button is usable (road 1, rail 2, block armed,
no session), else the reason in the game's text language (sc3lang keys `forcebridge.off`, `.net`, `.mp`).
