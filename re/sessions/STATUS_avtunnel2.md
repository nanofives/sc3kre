# STATUS avtunnel2 (round 2026-12-10 follow-up)

## goal
Owner: "you need to work on avenue tunnels, they should be wider and have a dedicated texture". Avenue (2 rows) and
Boulevard (3 rows) tunnel portals drawn as ONE wide portal across the rows with their own painted art, all views and
zooms, both axes and ends, stock-rule and forced tunnels. Single-row tunnels stay stock. Keep TWT's rules.

## verdict + deciding RVA
DONE. Results: verify/avtunnel2/RESULTS.md. Done in game (Berlin, forced, both axes, Avenue and Boulevard). No new hook: TWT (sc3netmod_twt.c) already writes a
per-cell variant from the neighbour mask with the stock piece writer FUN_10008919, and TWTRM maps the removal at
FUN_1001d761 / 0x1001d96d. tunnel_twin 2.0.0 repaints the variants as one wide portal (rendered art, new tool
widetun_paint.py) and TWT gets two more ids per portal (pair vs ends of a 3+ run).

## built
- `dev\avtunnel2\inst\sc3netmod.dll` (713,216 bytes); package installed in `dev\avtunnel2\src` (hard-linked copy of
  stage\src, stage\src untouched), overlay + tables copied into `dev\avtunnel2\tree`.

## proven game-side vs static only
- game: forced Avenue along x and z, forced Boulevard along x (Berlin), forced Avenue through Seoul's hill joined
  with Seoul's stock-built tunnel (triple, height 71): right variant per cell, one wide portal, 4 views at zoom 4;
  avenue median running into the portal; undo / redo byte-identical (70 ops); saves carry only 63 / 64; reload
  restores all looks; stock game loads the save; SC3NETMOD_TWT=0 reverts all; bulldoze takes the partner for pair,
  middle and wide-end ids; traffic A/B on one Seoul save: trips use the tunnels in both arms.
- static / offline only: zooms 0..3 (offline sheet), the stock tunnel QUESTION path (could not aim the real tool on
  the hill; TWT does not depend on how the portal was built), 1024 maps, multiplayer.
- Observation (not this stream): forced-tunnel portal cells hold 0 traffic density with TWT on and off alike.

## blocked on
- nothing

## files owned
- M `re/harness/src/sc3netmod_twt.c` (5-id lines, wide-run ends, SC3NETMOD_TWTWIDE)
- M `re/harness/src/sc3netmod_rbt.c` (1 line: TWT edit pass box + 2)
- M `re/tools/netmod/netpack.py` (tunnel_twin_lines check: 3 or 5 ids), M `re/tools/netmod/netpack.schema.json`
- M `re/tools/netmod/examples/tunnel_twin/manifest.json` (2.0.0, ids 33900..33909)
- M `re/tools/netmod/twt_drive.py` (portal id set)
- NEW `re/tools/netmod/widetun_paint.py` (art; gitignored output under examples/tunnel_twin/art)

## game-harness need
- one game at a time in dev\avtunnel2\tree

## asks of other sessions
- avunder: told (no overlap; I touch only the tunnel_twin_lines check in netpack.py)
