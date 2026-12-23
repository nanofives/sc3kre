# waterpal: water colour options (2026-12-22)

Four options, all seen in the game next to stock on grass, sand and snow. Nothing released, stock look unchanged.

| option | shallow (depth 0) | depth 15 | depth 40 | look |
|---|---|---|---|---|
| stock | 45,69,122 | 41,65,117 | 37,59,109 | one flat navy, depth hardly visible |
| clear_blue | 88,146,186 | 49,105,166 | 33,76,136 | light blue shallows, medium blue channel |
| deep_ocean | 48,96,142 | 26,65,117 | 16,44,90 | closest to stock, darker channel, visible depth |
| river_teal | 62,122,116 | 34,88,89 | 20,64,71 | green / teal river |
| lagoon (own pick) | 112,188,184 | 47,134,167 | 26,87,139 | turquoise shallows, tropical, strongest change |

**Recommendation:** clear_blue as the first choice in the list, deep_ocean for players who want stock but better. Lagoon
suits sand maps; on snow its shallows are the least natural of the four. None dropped. The first river_teal (96,138,120
shallow) was too close to the grass in brightness, it was darkened and shot again.

## Pictures (owner_shots/, local only)
1_shore, 2_wide, 3_close (Roadless Paradise), 4_liverpool (a real city), 5_sand, 6_snow (same shore, test land palette),
7_map_edge (why the edge files matter). Stock first in each. The Liverpool river_teal picture is a slightly different
camera offset (three tries on a loaded PC), every other picture is the same camera.

## Facts
- **Format:** 1078 bytes, 54-byte header, 1 x 256, 24-bit, 4 bytes per row, bottom-up: the last stored row is depth 0.
  The generator keeps the stock header byte for byte, re-encoding stock gives the identical file.
- **Depths in use:** the 48 maps in the test tree (cities, terrains, starter towns) go to depth 72 at most (Big One), the median
  depth is 1 to 15 in all but Big One (35). So each ramp is spent on 0..70. Stock spends its ramp on 0..255, which is why it looks flat.
- **Banding:** largest step between neighbouring depths is 3 to 6 (24-bit), never more than one or two 16-bit levels. The
  game's own +8/-9 dash pattern hides it. No bands seen in the pictures.
- **Minimap: does not use this palette.** Water there is pixel-identical in the wide shots (at most 0.01 % of its pixels
  differ). The Linux build's cSC3TerrainMapSprite::GetColor takes its colours from another palette `[LINUX-HINT]`.
- **Map-edge water wall** uses two other files, PALEDGEL.BMP (lit side) and PALEDGED.BMP (dark side): rows 0..255 = water by
  depth, 256..511 = ground (SIMDIRT 0x10015acf). With PALWATER alone the wall stays stock navy (7_map_edge.jpg). All
  sheets use matching walls, computed from each option. Those two test files hold the stock ground half, so they are NOT
  committed: ship only our 256 water colours.
- **Shore band** stays the stock grey: it is code (0x10020900), not this palette.
- **Zoom x2 grey water: not reproduced, not disproved.** The x2 step did not engage in my runs (the picture is the closest stock
  zoom), where stock water is the expected (40,68,120). Open point of WATER_LOOK.md stays open.

## How a player could switch it
- **File:** `Apps\Res\Dirt\palette\palWater.bmp`, opened through GZResourceD while the city loads (seen once per game start,
  sc3netmod file log). Loaded by the terrain singleton's constructor (0x1001665c -> 0x100170b1). Whether a second city in
  the same session reads it again was not tested.
- **The overlay does not serve it as is.** sc3netmod drops any overlay file that shadows a stock file and has no line in
  `mods\netmod\overlay_base.txt` (log: `ovstale: ... NOT served`). Measured: my first batch showed stock water in every arm.
- **A live switch already exists:** NATWORLD in sc3resize (`sc3resize_natworld.c`, Natural World tick in the terrain editor)
  hooks the palette load 0x10016cce, writes colours over palettes 4, 6, 7, 8 and repaints, without touching a file.

### Proposal (not built)
Extend NATWORLD, no overlay file:
1. A small data file beside the DLL (same container as sc3natworld.bin) with our colours per option: slot 6 (256 entries) and
   the water half of slots 7 and 8.
2. `sc3resize.ini [water] look=stock|clear_blue|deep_ocean|river_teal|lagoon`, default `stock` = nothing written.
   One list on "Opciones de mods". It applies at once through the existing reload + repaint code.
3. A chosen water look wins over Natural World's water, land stays Natural World's.
4. Code: the row check in `nw_after_load` must accept a 256-row write into the 512-row edge palettes, and the hook must
   install when sc3natworld.bin is absent.

**Multiplayer:** visual only from what was read: in SIMDIRT the palette is read by the water and shore drawing code
(0x10013fab, 0x1001461d) and nothing else. Each player can have his own. Keep the choice in sc3resize.ini: the session check
compares simrun, bigcity, landfill and perf.ini by default, not sc3resize.ini. Do NOT make it an SC3... environment switch, those
are compared and two players with different water would be refused. No multiplayer session was run.

## Repeat
```
py -3.12 re/tools/waterpal/waterpal.py build <stock PALWATER.BMP> re/tools/waterpal/options
py -3.12 re/tools/waterpal/waterpal.py edges <stock PALETTE dir> <dev>\inst\opts      (test files, not for commit)
py -3.12 re/tools/waterpal/waterpal_shots.py --tree .. --inst .. --base stage\release --options <dev>\inst\opts --out .. --arms stock,clear_blue --script ..
py -3.12 re/tools/waterpal/waterpal_sheets.py <work> <owner_shots>
```
