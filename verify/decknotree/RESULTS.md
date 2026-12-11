# decknotree: no trees on boulevard bridge decks

Round 2026-12-11, owner: "don't put trees on avenues on bridges". Branch child/decknotree from main cf1d6aa8. Art
only: ids, lanes and code unchanged. Pictures `owner_shots/` (local, never commit). Work files `work/`.

## Verdict

The boulevard middle-row one-way deck forms (bvdeck's OWDECK set, kind `bvm`) now draw the median kerbs, lines and
grass exactly as before, with no trees, in every look, 4 views and 5 zooms. The slope cells on land before the bridge
(avenue_bridge 33612..33615) keep their trees (that package was not rebuilt).

## Change

- `re/tools/netmod/bvdeck_art.py`: `TREES = [False]`. bvdeck already had this switch. With it off, `bv_forms` gives the
  middle form the plain deck's own layer 1 (the same path bvdeck used for the tower / arch pieces in `NO_TREES`). Layer 0
  (grass, kerbs, lines) is untouched.
- Build scripts write the new versions and a `0.5.1` / `0.2.1` decknotree note in each manifest description, so a
  rebuild gives the same manifests: `spbridge_art.py` (VERSION 0.5.1, `DNT_NOTE`, road package only, not
  bridge_onepiece_rail), `bridgemat.py` (OW_VERSION 0.2.1), `viaduct_art.py` (VERSION 0.2.1), `deco_art.py` (0.2.1).
- `re/analysis/BRIDGE_TYPES.md` 5.1e and the `bvdeck_art.py` header say so.

## Rebuilt package art folders (gitignored, the only copies: `dev/decknotree/wt/re/tools/netmod/examples/<package>/art/`)

Every one-way form folder (43xxx / 44xxx) of each package was rewritten by the build. Only the `bvm` (middle) folders
change in content. The others rebuild to the same art.

| package | version | one-way art folders rebuilt | pngs |
|---|---|---|---|
| bridge_onepiece | 0.5.0 -> 0.5.1 | 138 (bvoA / bvoB / bvm of 46 pieces, 43002..43229) | 5,160 |
| bridge_mat_long_grey | 0.2.0 -> 0.2.1 | 42 (43300..) | 1,560 |
| bridge_mat_long_green | 0.2.0 -> 0.2.1 | 42 (43400..) | 1,560 |
| bridge_mat_susp_concrete | 0.2.0 -> 0.2.1 | 42 (43500..) | 1,680 |
| bridge_mat_susp_redbrick | 0.2.0 -> 0.2.1 | 42 (43600..) | 1,680 |
| bridge_mat_arch_steel | 0.2.0 -> 0.2.1 | 48 (43700..) | 1,680 |
| bridge_mat_arch_green | 0.2.0 -> 0.2.1 | 48 (43800..) | 1,680 |
| bridge_viaduct | 0.2.0 -> 0.2.1 | 12 (43900..43919) | 480 |
| bridge_deco_lamps | 0.2.0 -> 0.2.1 | 12 (43920..) | 480 |
| bridge_deco_towers | 0.2.0 -> 0.2.1 | 18 (43950..) | 720 |
| bridge_deco_statues | 0.2.0 -> 0.2.1 | 18 (43980..) | 720 |
| bridge_deco_obelisks | 0.2.0 -> 0.2.1 | 18 (44010..) | 720 |

Not changed: avenue_bridge (33612..33615 slope twins with trees), boulevard_slopes. The bridge_onepiece build also
rewrote its two-way forms 31000.. (same input, same art).

Build commands (worktree, about 20 minutes in all):

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece
py -3.12 re/tools/netmod/bridgemat.py build all
py -3.12 re/tools/netmod/viaduct_art.py build
py -3.12 re/tools/netmod/deco_art.py build all
```

Into MAIN: copy the art folders above into MAIN's examples, then for stage\src the 4 bridge_deco_* and bridge_onepiece
the usual way (stage\src still holds bridge_onepiece 0.4.0 and avenue_bridge 0.4.1, the pre-bvdeck ones).

## Checks

| check | result | evidence |
|---|---|---|
| `netpack.py validate`, all 12 packages | exit 0 each, only the known warnings (Collapse.txt group 1 full, as before) | work/validate_*.log |
| no tree in any middle form, every zoom and view | bridge_onepiece: the layer 1 of each of the 46 `bvm` forms equals the layer 1 of the same piece's two-way middle form (31000 + 3 k + 2) on all 800 present frames (5 zooms x 4 views; 120 absent in both, the pieces with no layer 1). The two-way middle forms never had trees | script output in the session |
| offline deck sheets | plain, arch, suspension, long: 3-row boulevard bridge, 4 views, zoom 3, before (top) / after (bottom). Trees gone, grass, kerbs and lines unchanged | owner_shots/deck_*_before_after.jpg |
| in game, zoom 4 | tree `dev\decknotree\src` (hard-linked copy of stage\src, bridge_onepiece 0.5.1 and avenue_bridge 0.5.0 installed by netpack, link-safe; stage\src checked after: ledger and both manifests unchanged), sc3netmod.dll built from MAIN's source (owload merged: convert at load) into my inst. bvdeck's lab (`bl_lab_after.sc3`) loaded: the long suspension boulevard x 102..171 z 133..135 converted at load (4 OWLOAD lines). Deck: grass median, no trees. Same camera as bvdeck's picture with trees | owner_shots/ingame_long_boulevard_deck_zoom4_before_left_after_right.jpg (left = bvdeck's shot) |
| slope cells keep trees, in game | same bridge, west end: cells 99..101 z 134 hold 33613 / 33615 (trees on the slope), the ramp 43224 and the deck from there are grass only | owner_shots/ingame_long_boulevard_west_end_slope_trees_kept_zoom4.jpg, cell read in the session |

Game run: windowed, camera by Frida game calls (`nb_drive.py center`, `bp_drive.py isofind`), zoom by posted clicks on
the minimap buttons, one game, PID started by `work/dnt.py` and killed by it after checking its path. Harness claimed and
released. No BMP dumps left. `nb_drive center` moves the main view only at zoom 3 or below (as owload found): zoom out,
center, zoom in works.

## Not run

Other looks in game (bridge_mat_*, viaduct, deco are not installed in any stage tree). Their middle form goes through the
same `bv_forms` call, and their art was rebuilt from it.
