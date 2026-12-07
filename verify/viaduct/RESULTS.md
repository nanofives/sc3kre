# viaduct: long low road viaduct (round 2026-12-06 part 4)

Owner 2026-12-07: special bridges made by reusing and adapting game art; this one is "viaducto largo", a long low
bridge with repeated piers and no towers, arch or cables. Branch child/viaduct (from main 1cdf04f6). Tool:
`re/tools/netmod/viaduct_art.py`. Package: `re/tools/netmod/examples/bridge_viaduct/`. Ids 31800..31999.

## Verdict

Built and checked in game. Every new road bridge, whatever its span, is a viaduct: the plain bridge's deck on concrete
piers every third cell, concrete abutments, no towers / arch / cables. Same deck height as every stock road bridge.
All 4 views and 5 zooms come from the game's own frames. Avenue (2 rows) and boulevard (3 rows) draw as one wide deck
on twin / triple piers (SPB). Checked: water builds in all four length bands, Force bridge on land at spans 6, 12, 20,
40 and across a river valley, a forced boulevard, an avenue pair over water, save / reload with 0 differences, load
with the package uninstalled, load in the stock game, sc3undo, a road under the deck, a road against a pier (refused),
demolish one deck cell, a 1024 map. Not run: traffic direction per row on a pair (below).

## Design (what the art is)

| part | piece | from |
|---|---|---|
| deck | STOCK 88 (along x) / 11271 (along z) | the plain girder bridge's deck: asphalt, yellow line, steel railings. Kept stock on purpose: FORCEBRIDGE UNDER (`g_fbx`) and bridge_onepiece's one-piece forms of 88 / 11271 work on it unchanged |
| pier | 31800 (base 87) / 31801 (base 11265) | the plain bridge's pier cell (deck + pier) with its tan brick recoloured to concrete (bridgemat's `brick` region of the suspension family, tone (214, 210, 196), smooth 0.65). Nothing moves: frame sizes and anchors are the stock ones |
| ramp | 31802 (base 18051) / 31803 (base 18050) | the plain bridge's end ramps, brick abutment recoloured the same way |
| rhythm | Bridges record C = [deck, pier, deck], minLen 1, both axes | FUN_1000122a's layout (BRIDGE_TYPES.md 2): k = n // 3 whole C lists, (n - 3k) >> 1 B cells first, the rest D. A pier every third cell, two deck cells between piers. Spans 1 and 2 have no pier. Measured in game: span 8 = 88 88 P 88 88 P 88 88, span 12 = (88 P 88) x 4, span 47 = 88 (88 P 88) x 15 88 |
| height | the game's own | the deck sits where every road bridge deck sits (the lowest vertex of the span, the water surface over water, `FUN_1001a5b5`; Force bridge: lower end - 2, FORCE_BRIDGE.md). The game gives no other deck height, so one height per bridge. The pier art reaches 11 zoom-3 px below the cell's registration point, as the stock piers do |

Tried first and dropped: the highway viaduct's concrete hammerhead pier (16043 / 16042) under the road deck
(`viaduct_art.py --pier hammer`, preview only). Right in views 0 and 3; in views 1 and 2 the hammerhead meets the deck
at its near edge and the pier reads as standing apart from the deck. The recast plain pier is right in all 4 views.

One-piece forms (SPB): 31810..31821, 3 per piece (mask 1 side A open, 2 side B, 3 both), built by
`spbridge_art.build_piece` on the stock frames and recoloured with the same rule (bridgemat's method). Tied by
`spb <form> <look> <mask> <axis>` lines (LOOKS, keyed by the look the cell holds). The deck cells use bridge_onepiece's
own forms of 88 / 11271 (31003..31005, 31012..31014), so **bridge_onepiece must be installed for parallel viaducts to
draw as one** (without it every row keeps its railings, as stock pairs do).

## How a player gets it

There is no bridge type selector (owner: not now) and the game picks the record by span only. `bridge_viaduct` deletes
the eight stock ROAD Bridges records (long, suspension, arch, plain, both axes) and inserts one viaduct record per axis
with minLen 1, so every new road bridge of the install is a viaduct, every span, water or forced. Price is the stock
one (budget 0x3e82 x water cells: the question showed $100 per cell, $4,700 for 47). Bridges built before the install
keep their look (the red long suspension next to the 47-cell viaduct in owner picture 10).

With the bridge_mat_* packages: they exclude each other. Each material package deletes one family's two stock
records, the viaduct deletes all eight, so netpack refuses the second one. Measured:
`netpack.py validate examples/bridge_mat_long_grey --tree <install with bridge_viaduct>` ->
`netpack: ROAD bridges (bridge_viaduct): stock record 0 deleted twice`, exit 2. The same message appears the other way
round (viaduct onto an install with a material package).

Alternatives (owner calls): (a) viaduct only for spans 6+ (keep the plain girder for 1..5): delete records 0..5, insert
the viaduct at minLen 6; still excludes every bridge_mat_* package. (b) viaduct replaces one family only (for example
long suspension, 18+), coexisting with material packages of the other families. (c) per drag, with the selector at
manager slot +0x144 (BRIDGE_TYPES.md 3.1): then the package inserts its records instead of deleting.

## Game checks (dev\viaduct\tree; overlay from `dev\viaduct\src`, a hard-linked copy of stage\src with bridge_onepiece 0.2.0 + bridge_viaduct 0.1.0; posted input / game calls)

| check | result | evidence |
|---|---|---|
| tables load | 150 spb lines (138 bridge_onepiece + 12 viaduct); merged ROAD_GRND_Bridges.txt holds 2 records | sc3netmod.log |
| over water, Force bridge off, by drag | spans 5 (x), 6 (z), 8 (x), 12 (z), 20 (x), 47 (x): all built as viaducts with the layout above; the stock bridge question asked each time | work/a_before.json, owner_shots 08..10 |
| avenue pair over water (Avenida, TAB), span 18 | 2 rows, SPB edit pass: 2 runs, 2 with a twin, 40 cells written: decks 31003 / 31004, piers 31810 / 31811, ramps 31816 / 31817 | owner_shots/07 |
| Force bridge on land | spans 6, 12, 20, 40 (flat, deck surface 80 on ground 82), 27 cells across a river valley (land, water, land) | owner_shots 01..05 |
| forced boulevard (3 rows, 28 cells across a stream) | 3 runs, 3 with a twin, 60 cells; middle row mask 3 (31005, 31812, 31818) | owner_shots/06 |
| save / reload, water lab | 494 variant tiles saved as base; reload 494 restored; 214 bridge cells read, 0 differences | a_before / a_reload.json |
| save / reload, land lab | 144 saved / 144 restored; 279 cells, 0 differences | b_before / b_reload.json |
| package uninstalled (bridge_onepiece kept) | 144 entries: 59 restored, 85 not installed (stay base). Piers load as 87 (brick), ramps as 18051; SPB then writes stock one-piece forms of 87 (31006..31008). No id >= 31800 left. The viaducts become plain girder bridges with a brick pier every third cell | b_uninst.json, owner_shots/11 |
| stock game (`-Stock`) | 279 cells, 0 ids >= 20000: 88, 87, 18051, slopes | b_stock.json |
| sc3undo (paused, forced 12-cell viaduct, GZ drag) | `APPLY> road: 22 inserted, 13 removed, 6 terrain op(s), $1200 -> entry 1 of 1`; undo 41 ops, 0 failed, $1200 refunded, cells == before (0 cells); redo 41 ops, cells == after (18 cells) | u_*.json, sc3undo.log |
| road under the deck (FBUNDER) | road along x = 22 across two viaducts: both deck cells became the under-deck crossing 30112.0 (bridge_underpass) | sc3netmod.log `forcebridge under: (22,23) 88 -> crossing 30112.0 written` |
| road against a pier (VARCOL) | drag across pier 31800 at (23,26) refused before anything was built, Engineer's Report "No se puede cruzar aquí: una columna del puente está en el camino" | owner_shots/12, `forcebridge: REFUSED, drag across a bridge column at (23,26)` |
| demolish one deck cell | single viaduct: the two deck cells between two piers go, the piers and the rest stay; boulevard: the same two cells in all 3 rows. Stock Collapse walk (the plain bridge shows the same walk: a clicked deck cell between two piers goes alone). Known stock behaviour, not changed | fb_drive demolish |
| 1024 map (Big One, Force bridge, x 787..805 z 701) | loads with both packages (SPB load pass over 1024 x 1024); forced 11-cell viaduct built, deck surface 88, layout 88 88 P 88 88 P 88 88 P 88 88 | owner_shots/13 |

Not run:
- **Traffic direction per row on a pair.** The lab town of spbridge (`avb_town_final.sc3`) was the place: after
  demolishing its stock pair the forced avenue was refused twice, first by the old bridge's approach earthworks (a
  ridge of 85 between ends of 82, levelled with DirtBag vt+0x84), then by grown lots beside the approach
  (`forcebridge: REFUSED, approach vertex (44,23) must move and an occupant on one of its 4 cells stops it`, the stock
  rule at 0x1000986f). Static: every viaduct piece copies its base's TrBlkAtt and lanes (`trblkatt: copy_base`, base =
  the stock plain piece), the deck cells are the stock 88 / 11271, and the one-piece forms are the same kind that
  spbridge measured (row z 23: 145 crossings +x, 0 -x; row z 24: 58 -x, 0 +x on the stock plain pair).
- Multiplayer: not run. A session replays the drag; each PC's own Bridges file picks the pieces, so both PCs need the
  package (spbridge2's PACKCHECK compares netpack packages at the join).

Game exits seen on the way, not caused by the package: one game exited without a fault line right after a posted
click closed a forcebridge refusal dialog (spbridge2 recorded a fault in `UpdateStatusDisplay` on closing such a
dialog); the autosave from 30 s earlier held every build and the tests continued from it. The first lab town
(`bvb_grown.sc3`) burned during the run and its fire kept pulling the camera, so the land tests moved to a copy of
Roadless Paradise.

## Pictures (local, `verify/viaduct/owner_shots/`, never committed)

01..05 stock bridge (left, built with the package uninstalled on the same drag) vs viaduct (right), views 0 and 1:
span 6, 12, 20, 40 on land, 27 cells across a river valley. 06 forced boulevard, 4 views. 07 avenue pair over water
(views 0, 1 at the map edge; 2, 3 land elsewhere). 08 water span 20, 4 views. 09 water span 6 along z, 4 views. 10
water span 47 (zoom 1). 11 the boulevard with the package uninstalled. 12 the pier refusal. 13 Big One (1024). Raw frames:
`verify/viaduct/work/shots/`. Offline sheets (`viaduct_art.py sheet / pair`): `verify/viaduct/work/`.

## Tool checks

- `netpack.py validate examples/bridge_viaduct`: exit 0; "axis 0: L 1..30: record 0", "axis 1: L 1..30: record 1".
  Warnings only, the expected ones ("no rule RESULT places 318xx": the Bridges records and SPB place them).
- `netpack.py install` twice (bridge_onepiece then bridge_viaduct) into `dev\viaduct\src`, `uninstall bridge_viaduct`
  into `dev\viaduct\src_base`. stage\src untouched.
- sc3netmod.dll 640,512 bytes, 0 errors (`sc3dev build viaduct -Mods sc3netmod`).
- `sc3lang.py check`: no text added (the refusal reason is forcebridge's existing `r_pier`).

## Rebuild and install

```
py -3.12 re/tools/netmod/viaduct_art.py build                        # 8 s, art/ 2.5 MB, manifest
py -3.12 re/tools/netmod/viaduct_art.py sheet out.png --zoom 3 --spans 6,12,20,40   # stock vs viaduct, offline
py -3.12 re/tools/netmod/viaduct_art.py pair out.png --zoom 3 --span 12 --rows 2     # one-piece pair, offline
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_onepiece --tree <game>
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_viaduct --tree <game>
```

Art (gitignored): `dev/viaduct/wt/re/tools/netmod/examples/bridge_viaduct/art/` (16 folders, 2.5 MB), rebuilt from
the game by the script. Installed copy: `dev/viaduct/src/mods/netmod/packs/bridge_viaduct/`.
