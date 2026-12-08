# hwrail1: one-piece highway and rail bridges (round 2026-12-06 part 4)

Owner 2026-12-07: the last kind of the special bridges, "autopista y riel". Branch child/hwrail1 (from main e5f5671f).
Study: `re/analysis/BRIDGE_TYPES.md` 6. Code: SPB block (`sc3netmod_spbridge.c`, hooks in `sc3netmod_rbt.c`). Art:
`spbridge_art.py build <dir> --net rail`. Package: `bridge_onepiece_rail` 0.1.0.

## Verdict

- **Highway: nothing to build.** The stock highway bridge is already one structure. `FUN_10002693` writes both
  carriageways as cell pairs from two records, and each cell draws one half: lanes off-centre, shoulder and edge line
  outside, half of the median barrier inside, half of one hammerhead pier. Two cells read as one deck with one
  median and one pier row (pictures 07, 08). The stock highway tool also refuses a highway directly beside another
  (measured 4 times, nothing built, no dialog). One free row between two highways is the closest it builds, so two
  highway bridges never touch.
- **Rail: built.** Two or three parallel rail bridges with the same ends, the same pieces and the same altitude now
  draw as one deck. The girders stay on the outer edges only, the ballast runs across, and the abutments join. Both
  axes, 4 views, 5 zooms. The piers stay: two pier rows under one deck.
- **Mixed neighbours (road beside rail):** not built. They do not fall out of this code: the twin test needs the
  same piece in both rows, the decks stand at different heights (road 55, rail 58 zoom-3 px), and a road and a rail
  bridge of one length have different piece layouts. Owner call.
- **Subway, power lines:** no subway bridge exists (`SUBW_GRND_Bridges.txt` holds 0 records). Power line spans are
  wires on towers with no deck to join. Not treated.

## Package choice: a second package, `bridge_onepiece_rail` 0.1.0, not `bridge_onepiece` 0.3.0

- `bridge_onepiece` stays 0.2.0, byte for byte (its art rebuilt with this branch's tool is identical: Tool checks).
  Its saves and the session's PACKCHECK key do not change.
- Other network, other id grant (32800..33599), and its own uninstall.
- A player who wants one-piece road bridges without rail can leave it out, or set `SC3NETMOD_SPB_RAIL=0`.
- Ids 32800..32817: 3 per piece (side A, side B, both), pieces in the order 59, 16002, 90, 60, 16003, 91. 32818..33599
  are free.

## Game checks (dev\hwrail1\tree; netmod tables from `dev\hwrail1\src`, a hard-linked copy of stage\src with bridge_onepiece 0.2.0 + bridge_onepiece_rail installed; posted input and game calls only)

| check | result | evidence |
|---|---|---|
| stock rail pairs built by drag over water, force off (cleared session city `spbmp_start.sc3`) | x axis 6 water cells, z axis 5, x axis 18: each pair holds the same pieces in both rows (59.2 / 90 16002 ... / 59.0, 60.2 / 16003 91 ... / 60.0) | cells_loaded.json |
| load pass on those pairs | 6 runs, 6 with a twin, 70 cells written (16 + 14 + 40), 5.7 ms | sc3netmod.log |
| fresh pair built by drag in the running game (edit pass) | the rail retile pass converted it: 2 runs, 2 with a twin, 16 cells, 0.2 ms | `spb: rail edit pass` lines |
| save, reload | 469 variant tiles saved as base (399 road + 70 rail), 469 restored; 118 cells read: **0 differences** | cells_loaded / cells_reload.json |
| `SC3NETMOD_SPB_RAIL=0` | 70 rail cells put back, road one-piece kept (load pass 0 written, 0 put back); 118 cells == the saved ones mapped to their stock pieces (0 differences) | cells_railoff.json |
| package not installed (its table taken out of the tree) | variant section "469 entries, 399 to restore, 70 not installed (stay base)"; cells == rail-off (0 differences); two separate decks on screen | cells_uninst.json, owner_shots/01 (left) |
| stock game (`sc3dev run -Stock`) | 118 cells == rail-off (0 differences) | cells_stockgame.json |
| sc3undo (single player, paused, real Rail tool GZ drags) | entry 2 (rail): 84 ops (SPB's 16 cells inside the second drag's Apply), entry 1: 52 ops, 0 failed; undone == before (0 differences), redone == after (0 differences) | undo_*.json, sc3undo.log |
| demolish one span cell of a pair | both rail bridges go whole, ramps included, land approaches stay. **Stock behaviour:** the same with stock pieces (SPB off), same cells, x and z pairs | cells_demolish.json, cells_demolish_control.json |
| 1024 map | Europolis 1024 and Big One load (rail pass over 1024 x 1024: 75 ms / 26 ms). Big One: a forced rail bridge (row 699, deck 88) plus a copy of it planted in row 700, loaded: 2 runs, 2 with a twin, 26 cells; one deck in 4 views, the game's animated trains run across it | owner_shots/05, 06 |
| road cases | spbridge's `bvb_grown.sc3`: 7 runs, all paired, **242** cells written, as spbridge2 measured | sc3netmod.log |
| altitude guard | twins must stand at the same altitude (new for rail, not for road): untested by a real mismatch (no two rail bridges of different heights could be built side by side, see below) | static |

### Trains (Sacramento copy, the busy z 141 rail bridge plus a copy of it planted in row 140, 240 s at speed 4 per game)

The rail drag beside the z 141 bridge is refused (below), so row 140 was planted offline (`network_layer` editor: same
pieces, states, altitudes). Its ends do not join the line, so trips enter it only from row 141. Trips that touch the
two rows, from the SimTransit route hook (`avbridge_trips.py`, deposit path per arrived trip):

| game | rail one-piece | trips touching | steps along row 141 (+x / -x) | along row 140 | steps between the rows |
|---|---|---:|---|---|---:|
| 1 | off (stock pieces) | 430 | 2208 / 603 | 1059 / 0 | 326 |
| 2 | off | 297 | 1564 / 981 | 128 / 0 | 32 |
| 3 | on (variants, 20 cells) | 260 | 942 / 1183 | 210 / 5 | 94 |
| 4 | on | 182 | 1214 / 396 | 28 / 0 | 24 |
| 5 (wide box, control = the z 111 bridge) | off | 412 over the pair, 63 over z 111 (ratio 6.5) | | 416 | 71 |
| 6 (wide box) | on | 725 over the pair, 48 over z 111 (ratio 15.1) | | 1563 | 315 |

- Trips cross both rows in every game, and they step sideways between the two parallel rail rows with stock pieces
  too (326, 32, 71). Rail trips are routed by cell, not by "own track": that is stock SimTransit, not SPB.
- No consistent effect of the variants: over three games per arm the counts overlap (stock 430 / 297 / 412, one-piece
  260 / 182 / 725), and the in-game control ratio went the other way in games 5 and 6.
- Static: SimTransit's export holds none of the rail bridge ids (59, 60, 90, 91, 16002, 16003), and the variants carry
  `trblkatt: copy_base` and the base's network class (netvariant). The animated trains run on the variant deck (picture
  05).

### Stock behaviour found on the way (not changed)

- A rail row directly beside a rail bridge is refused by the stock rail tool: nothing built, no dialog. Seen at 4 sites:
  lab rows 31 / 32 and 53 / 54; Sacramento row 140 beside 141, also with Force bridge; Big One 700 beside 699 with
  Force bridge. It works where both rows cross terrain already shaped alike (the old avenue sites of
  `spbmp_start.sc3`). First suspect: the first row's approach terraform (slope pieces 46 / 16008 / 54) twists the
  next row's cells. U-088.
- A highway band directly beside another highway is refused the same way (U-087).
- So a player gets a rail pair by building both rows over level ground, or by drawing them before anything else
  terraforms the banks. Owner call: a "double track" drag (two rail rows in one drag, as roadmenu's avenue) would avoid
  it.

## Multiplayer

Not run. Statically: a rail drag replays in a session as a `net` record with netType 2 (`MP_COMMANDS.md`), so each PC
runs the stock drag and its own rail retile pass, and SPB writes the same variants from the same cells, as for road.
PACKCHECK hashes every `mods\netmod\tables\*.txt`, so `bridge_onepiece_rail.txt` is compared at the join. The env
check compares `SC3NETMOD_SPB_RAIL`.

## Tool checks

- `netpack.py validate examples/bridge_onepiece_rail`: exit 0. The only warnings are "no rule RESULT places 328xx"
  (SPB writes the pieces). netpack's `onepiece_lines` check now accepts RAIL variants.
- `netpack.py install ... --tree dev/hwrail1/src`: 180 files in the overlay, `bridge_onepiece_rail.txt` with 18 `spb`
  lines. stage\src untouched.
- `sc3lang.py check`: 7 tables, 823 keys, 0 missing (no text added).
- sc3netmod.dll 642,048 bytes, built with `sc3dev build -Mods sc3netmod`, 0 errors.
- Road art regression: main e5f5671f's `re/tools` and this branch's, each exported to a scratch folder, each ran
  `spbridge_art.py build`, `bridgemat.py build all`, `viaduct_art.py build` and `deco_art.py build all` (test slot).
  Outputs compared byte for byte: **identical**. That is 18,944 files (bridge_onepiece, six bridge_mat packages,
  bridge_viaduct) plus 3,612 files of the four bridge_deco packages, and every manifest equals the committed one.

## Pictures (local, never committed): `verify/hwrail1/owner_shots/`

01 stock rail pair (left) and one-piece (right), same camera, 4 views, zoom 3 · 02 one-piece zoom 4 · 03 the z-axis
pair · 04a offline sheet, both axes, stock above one-piece below · 04b offline bridge ends, zoom 4 · 05 the 1024 map,
bridge end at zoom 4 with a train on the deck · 06 the 1024 pair, 4 views · 07 two stock highway bridges (one free row
apart is the closest the tool builds) · 08 a stock highway bridge at zoom 4 (one deck, one median, one pier row). Raw
frames and cell reads: `verify/hwrail1/work/`.

## Rebuilding

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece_rail --net rail   # 2 s, art/ 18 folders
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_onepiece_rail --tree stage/src
py -3.12 re/tools/netmod/spb_preview.py re/tools/netmod/examples/bridge_onepiece_rail out.png --family rail --zoom 4
```
