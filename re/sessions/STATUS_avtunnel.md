# STATUS avtunnel (round 2026-12-10, item 8) - DONE, merge-ready

## Goal
Owner: "two tunnels together have a dedicated texture, avenue tunnels included" (picture `verify/round1210/owner_08.png`).
Avenue (2 rows) and Boulevard (3 rows) tunnels, forced and stock, drawn as one double / triple portal, 4 views, 5 zooms,
both axes.

## Verdict + deciding RVA
- Stock has NO twin portal: road portals are 64 (x) and 63 (z) only, written by `FUN_1001c102` from `DAT_10031fd8[dir]`
  through `FUN_10008919` with no neighbour test [CONFIRMED @ 0x1001c102, 0x10008919]; Protected keeps the tiler off.
  owner_08 = two stock portals; each one's layer-1 frame (the camera-facing side face, front slots 64: 0/1, 63: 0/3) is
  drawn in a later pass over the next arch.
- Fix: package `tunnel_twin` (ids 33900..33905, 3 looks per portal: face off in front slot a, b, or both) + sc3netmod
  block TWT (retile / load passes) + TWTRM (bulldozing a twin look removes the other portal: `FUN_1001d761` = manager
  vt+0x100 only knows table ids; wrapper + thunk at 0x1001d96d).
- Details and measurements: `verify/avtunnel/RESULTS.md`; notes `re/analysis/FORCE_TUNNEL.md` section 5.

## Built
`dev\avtunnel\inst\sc3netmod.dll` (701,952 bytes), package installed in `dev\avtunnel\src` (hard-linked copy of
stage\src, stage\src untouched), overlay + tables copied into `dev\avtunnel\tree`.

## Proven game-side vs static only
Game-side: forced Avenue x (real Road tool drag), forced Avenue z, forced Boulevard, stock-rule tunnel beside Seoul's
own tunnel, 4 views each, zoom 1-4; undo / redo byte-identical saves; save / reload; stock game load; off switch;
traffic A/B (8 months each); bulldoze removes the partner (TWTRM, before / after).
Static only: multiplayer, 1024 map, traffic through BOTH rows of one avenue tunnel (no test avenue joined the network
at both ends), rail tunnels (not covered by the package).

## Blocked on
Nothing.

## Files owned (in `dev\avtunnel\wt`, branch child/avtunnel)
- M `re/harness/src/sc3netmod.c` (+2: include, table-line skip)
- M `re/harness/src/sc3netmod_rbt.c` (+14 -1: TWT declarations, line reader, install, edit / load pass calls, stats)
- NEW `re/harness/src/sc3netmod_twt.c` (hidden by .gitignore `/re/*`: needs `git add -f`)
- M `re/tools/netmod/netpack.py` (+12 -1: `tunnel_twin_lines` key)
- M `re/tools/netmod/netpack.schema.json` (+5)
- NEW `re/tools/netmod/examples/tunnel_twin/manifest.json` (art is built by the script, gitignored, no game pixels added)
- NEW `re/tools/netmod/twintun_paint.py` (art build + offline sheet)
- NEW `re/tools/netmod/twt_drive.py` (test driver)
- M `re/analysis/FORCE_TUNNEL.md` (section 5)
In MAIN (not in the worktree): `verify/avtunnel/RESULTS.md`, this file. Local only: `verify/avtunnel/owner_shots/`,
`verify/avtunnel/work/` (test saves, raw shots; 39 MB, delete after review).

Release step: `netpack.py install re/tools/netmod/examples/tunnel_twin --tree stage/src` after `twintun_paint.py build`.

## Game-harness need
None now. My games are closed (last PID 25252 ended).

## Asks of other sessions
None. underbridge3 and bridgeends2 told of the shared-file edits (no overlapping hunks: underbridge3 edits only the
`underpass_lines` loop in netpack.py and the `ubx` skip line in sc3netmod.c).
