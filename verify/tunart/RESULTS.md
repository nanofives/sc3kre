# tunart results (round 2026-12-11, item 5)

Owner: "tunnel texture looks good but i feel it has lost a little bit of the feel of the original sc3 textures" (the
wide Avenue / Boulevard tunnel portal, tunnel_twin 2.0).

Verdict: done, art only. tunnel_twin 2.1.0 keeps the 2.0 model (one wide opening, same ids, same TWT rules, same
footprint and box height) and redraws its surfaces from the stock portal's own frames. No DLL change. Checked offline
at all 5 zooms and in game (Berlin, forced Avenue along x and z, forced Boulevard along x), 4 views, zooms 1 to 4.

Pictures (JPEG, local, not committed): `owner_shots/`.

| picture | what |
|---|---|
| `01_compare_64_z3.jpg`, `01_compare_64_z4.jpg` | road along x: stock single portal, 2.0 avenue, 2.1 avenue, 2.0 boulevard, 2.1 boulevard; views 0 and 1 (the two views that show the face); zoom 3 (x3) and zoom 4 (x2) |
| `02_compare_63_z3.jpg`, `02_compare_63_z4.jpg` | the same for the road along z, views 0 and 3 |
| `03`..`05_game_*_4views_z4.jpg` | in game, zoom 4, each view centred on the end whose face it sees: Avenue x, Boulevard x, Avenue z |
| `06`..`08_game_*_zooms_v0.jpg` | in game, view 0, zooms 1..4 |

## 1. What changed (widetun_paint.py `--look stock`, the new default)

| 2.0 (owner: lost the SC3 feel) | 2.1 | read from |
|---|---|---|
| flat sandstone fill with drawn ashlar courses and joints | smooth sandstone with the stock grain: the stock side face at that zoom divided by its 5 x 5 blur, tiled mirrored at one stock texel per screen pixel; no drawn courses (the stock wall has none) | stock 64 slot 0, side wedge per screen column |
| the same colour on every wall, shaded 1.04 / 0.9 by screen side | lit by face as stock (64 slot 0 and slot 1 are mirror images): faces across the road take the lit sandstone, faces along the road the stock side face's dark mauve with its own vertical gradient | front face right of the ring (u 0.5, v 0.80..0.97, e 24..30); side wedge profile over its height |
| parapet 7.5 units above the box top | headwall top at 33 (box top 31.5 + a 1.5 ledge), as the stock box | stock box top e 31.5 (2.0 measurement) |
| thin flat ring painted on the wall, crown 27 + 4 | a thick ring standing 0.035 in front of the wall (ring band 0.16 wide, 7.5 high at the crown, outer crown 31.5 = the box top), crown of the mouth 24 = about 2/3 of the box, springing 8, light inner rim, darker outer edge, blue-grey voussoirs with every fourth block warmer, dark feet, a keystone | ring greys of stock 64 (pixels above the e 6 line, low saturation): body 10..60 % of their luminance order (115,123,132), light the top quarter (170,176,176) |
| no surround | the bright curved rim of the stock's recessed surround just outside the ring | stock 64 front |
| grey interior walls with a warm glow, 3-px bright lamps every 0.1 | the stock navy mouth (51,56,70) with grain, darker with depth; lamps 0.035 long every 0.25, 42 % mixed into the wall, no glow | stock 64 pixels with blue > red + 12 and luminance < 100 |
| lane lines: own white, dashes 50 % on from u 0 | the avenue program's rule (lanelines.py): white solid edges and dashes of period 0.25 cell, 37.5 % on, centred, in highway 73's dash whites, none below zoom 2. Yellow stays on single roads only (owner 2026-10-17 rule in lanelines.py), so the tunnel floor matches the approach pieces | lanelines.py, stock 73 |
| 24-bit smooth gradients | every finished frame mapped to the nearest colour of the stock palette of its zoom (all colours of 64 / 63 both layers 4 slots, road 29, avenue 11204, highway 73; 245 colours at zoom 0 .. 1,360 at zoom 4), so the stock banding and grain come back at every zoom | stock frames at build time |

No game pixels in the repo: all of the above is sampled at build time. `--look clean` reproduces the released 2.0 art
pixel for pixel (built and compared: 400 of 400 frames identical to `stage\src\mods\netmod\packs\tunnel_twin\art`).

Frame sizes: `netpack.py validate`: OK; 12 to 17 frames per variant are taller than the stock frame with the
first-pass bit kept, against 22 to 27 for 2.0 (the lower headwall). Same warning class as 2.0 (the back-slot ones are
covered by their full layer-1 copy, as stock).

## 2. In game

Test tree `dev\tunart\tree` (main cb040560, no DLL change), package installed in `dev\tunart\src` (hard-linked copy
of stage\src; stage\src untouched, its ledger hash checked after), overlay + tables copied into the tree. Windowed,
posted key (P, unpause) and Frida only; one game at a time, harness claimed and released; only my PIDs stopped.

| case | where | ids written by TWT | result |
|---|---|---|---|
| forced Avenue along x | Berlin 51..60, rows 55 / 56 | (52,55) 33901, (52,56) 33900, (59,55) 33900, (59,56) 33901 | one wide portal each end, 4 views, zooms 1..4 |
| forced Boulevard along x | Berlin 50..59, rows 44..46 | ends 33907 / 33906, middles 33902 | same |
| forced Avenue along z | Berlin x 44 / 45, z 32..41 | 33904 / 33903 at z 33, 33903 / 33904 at z 40 | same |

Same ids per cell as the avtunnel2 run (TWT untouched). Each end shows its face in 2 views and its back (top, ledge,
wing) in the other 2, as 2.0. No missing pixels or seams between cells seen in the 96 end-centred frames.

## 3. Not covered, notes

- The art change does not touch saves, TWT, undo, bulldoze or multiplayer (same ids, same tables, same rules as 2.0;
  saves still carry only 63 / 64). Not re-run.
- First game stopped responding after I stopped a capture script mid-Frida-job (the view lookup's full memory scan
  ran past its timeouts); the log shows no fault. Relaunched and used `bp_drive.py isofind` (window walk, 5 s) to fill
  the view cache, after which every camera step took about 2 s.
- Owner calls: (1) the light grey ledge along the headwall top is kept from 2.0 (the stock has a light strip on its top
  surface instead); (2) lane lines inside stay white per the avenue program rule, not yellow.

## 4. Files

| file | change |
|---|---|
| `re/tools/netmod/widetun_paint.py` | `--look stock` (default) / `clean`; class `Look` (stock samples, grain, palette, quantise); ring prim in front of the headwall; `_stock_mat`, `_ring_colour`, `_floor_stock`; interior walls start at the headwall |
| `re/tools/netmod/examples/tunnel_twin/manifest.json` | 2.1.0, author, description |

Release step (as 2.0):

```
py -3.12 re/tools/netmod/widetun_paint.py build re/tools/netmod/examples/tunnel_twin            # about 1 min
py -3.12 re/tools/netmod/netpack.py uninstall tunnel_twin --tree stage/src
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/tunnel_twin --tree stage/src  # about 40 min with 38 packages
```
