# STATUS tunart (round 2026-12-11, item 5)

## goal
Owner: "tunnel texture looks good but i feel it has lost a little bit of the feel of the original sc3 textures" (the
wide avenue / boulevard portal, tunnel_twin 2.0). Make the wide portal read as SC3 art: stock textures, proportions,
road markings, softer lamps, stock palette and pixel grain at every zoom. Keep ids, TWT rules, single opening.

## verdict + deciding RVA
DONE. Art only (no DLL change, no hook): tunnel_twin 2.1.0, widetun_paint.py `--look stock` (default). Every surface
sampled at build time from the stock frames of the same zoom (portal 64 side wedge grain + gradient, lit front
sandstone, ring greys, navy mouth), stock proportions (headwall at the box top, thick ring in front of the wall, mouth
about 2/3 of the box), small dim lamps, lanelines.py markings, frames mapped to the stock palette per zoom.
Results: `verify/tunart/RESULTS.md`.

## built
- art: `dev\tunart\wt\re\tools\netmod\examples\tunnel_twin\art` (400 frames, gitignored, real files)
- test install: `dev\tunart\src` (hard-linked copy of stage\src; stage\src untouched, ledger hash checked), overlay +
  tables copied into `dev\tunart\tree`

## proven game-side vs static only
- game (Berlin): forced Avenue along x and z, forced Boulevard along x; TWT ids as in avtunnel2; 4 views x zooms 1..4
  on each end, no seams or holes (`owner_shots/03`..`08`)
- offline: side-by-side stock single / 2.0 / 2.1, zooms 3 and 4, both axes, 2 front views each (`owner_shots/01`,
  `02`); zoom 0 offline only; `--look clean` = released 2.0 pixel for pixel (400 / 400)
- not re-run (unchanged by an art-only change): saves, undo, bulldoze, stock-game load, multiplayer

## blocked on
- nothing

## files owned
- M `re/tools/netmod/widetun_paint.py`
- M `re/tools/netmod/examples/tunnel_twin/manifest.json` (2.1.0)
- local only, not committed: `verify/tunart/owner_shots/*.jpg`

## game-harness need
- none now (game stopped, claim released)

## asks of other sessions
- none. Release: rebuild the art and reinstall tunnel_twin into stage\src (commands in RESULTS section 4).
