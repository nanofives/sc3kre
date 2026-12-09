# STATUS underbridge2 (round 2026-12-09, item 5)

Workspace `dev\underbridge2\{wt,tree,inst}`, branch child/underbridge2 from main 92e108a3 (+ `src`: hard-linked copy of
stage\src with bridge_underpass 0.4.0 installed by `netpack.py remanifest`; `nm\release`: the tree's original netmod,
`nm\stock`, `nm\stock4`: the same without the overlay ROAD Bridges file, for the stock-look lab). The tree's
`mods\netmod` is a hard-linked copy of `src\mods\netmod`. Results: `verify/underbridge2/RESULTS.md` (MAIN). Pictures:
`verify/underbridge2/owner_shots/` (10 JPEGs, local only).

## goal

Owner: "corregir la lógica para pasar caminos debajo de un puente". Road and rail pass under every bridge deck look
where the geometry allows; anything that cannot is refused before building with a reason.

## verdict + deciding RVA

DONE for every look the release builds. 192 game cases (ub_lab.py) before / after; nothing stops silently any more.

Causes (game-measured): `g_fbx` matched 12 stock deck ids exactly (every decorated / one-piece / material look and the
stock long / arch decks stopped); crossing only at drop 2 / 3, checked after the stock drag FUN_10014a23 (silent stop for
ends 2+ apart and valleys); arch piers and long towers not columns; one deck cell checked (multi-row bridges never
crossed, SPB twin test broke on a crossing); the Rail tool's path cell test FUN_10010731 -> rail drag predicate
FUN_1001ade7 (vtable 0x1002c57c) refuses every road bridge piece [measured, Frida]; 0.3.0 art without layer 1.

Fix: deck table built at the first drag from the Bridges decks + every variant (g_base); crossings from `ubx` table lines
(bridge_underpass 0.4.0, 500 new pieces 34000..34575 + the 44 old ids redrawn); all checks before the drag with 4 new
reasons; cut / fill of the crossing cell by up to 2 units (`SC3NETMOD_UBADJ`) to an art drop (0..3); runs of deck cells
(avenue / boulevard bridges); arch / long columns; column test by the column's axis; rail path predicate wrap scoped to
FUN_10010731 (return 0x10010731..0x100107d1); SPB treats a crossing as its deck look (crossing one-piece forms).

## built

- `re/harness/src/sc3netmod_forcebridge.c`: UNDER block (fbx_build, fbx_cross_id, fbx_has_art, fbx_drop_fit,
  fbx_vtx_ok, fbx_make, fbx_drag, fbx_spb, fbx_layout2, fb_col_axis, ub_rail_pred, order-b check in fb_forced, reasons
  FB_R_ULOOK / UHIGH / ULOW / UDIG, xinstall). Off: `SC3NETMOD_FBUNDER2=0` (round 3 rules), `SC3NETMOD_UBRAIL=0`,
  `SC3NETMOD_UBADJ=0` (no cut / fill).
- `re/harness/src/sc3netmod_spbridge.c`: `g_spb_xdeck`, `g_spb_xst`, `spb_deckof` in the run walk / axis / twin / mask.
- `re/harness/src/sc3netmod.c`: one line, `ubx` table lines skipped by table_read.
- `re/harness/lang/{es,en,de,fr,it,nl,sv}.txt`: forcebridge.r_ulook / r_uhigh / r_ulow / r_udig (check: 0 missing).
- `re/tools/netmod/netpack.py` + `netpack.schema.json`: manifest key `underpass_lines` (validated, written to the table).
- NEW `re/tools/netmod/ub_art.py` (art kit + manifest, LOOKS with fixed slots, tiers A / B).
- NEW `re/tools/netmod/ub_lab.py` (inventory lab: plan / run / table / dump / cmp).
- `re/tools/netmod/examples/bridge_underpass/manifest.json` 0.4.0 (544 variants, 136 ubx, 408 spb lines) + 256
  `under_*.lanes.json` (236 NEW for 34xxx ids; the 20 old ones only change their _comment).
- `re/analysis/FORCE_BRIDGE.md` 4e.

## proven game-side vs static only

Game: every row of RESULTS 1, 4 and 5 (lab via slot +0xf0; real Road and Rail tool drags with posted messages; refusal
dialog; bulldozing; save / reload 0 differences; stock-game load). Static: traffic level rule (lane specs identical to
the round-3 trip-measured 30112), 1024 map, multiplayer (UNDER off in sessions, unchanged). Not run: sc3undo undo / redo
of a crossing drag (the paused ft_r2 undo flow could not aim its drag).

## blocked on

nothing

## files owned

The files under "built" (worktree `dev\underbridge2\wt`). MAIN: `verify/underbridge2/RESULTS.md`,
`verify/underbridge2/lab/*.json` (lab plans and results), this file; `verify/underbridge2/owner_shots/` local only.
Art (gitignored, NOT in git): `dev/underbridge2/wt/re/tools/netmod/examples/bridge_underpass/art/` (90 MB, 544 dirs),
rebuildable in ~1.5 min: `py -3.12 ub_art.py examples/bridge_underpass --game <tree> --tiers A` (needs the bridge
packages' art in examples/: deco, onepiece, onepiece_rail). Installed copy with art: `dev/underbridge2/src/mods/netmod/packs/bridge_underpass`.

## release notes for the orchestrator

- Stage: in stage\src `netpack.py remanifest examples/bridge_underpass --tree stage\src` after copying the package
  folder WITH art into `stage\src\mods\netmod\packs\bridge_underpass` (one rebuild, 19 min here). Sprites +41 MB.
- The extras/bridge_looks builds carry their own bridge_underpass table: rebuild them with 0.4.0 too, or a material look
  keeps the round-3 rules for the stock decks only.
- Release-note text: the known issues "a road under a stone deck stops" and "ends 2 levels apart get no crossing" are
  fixed; new: rail lines can be dragged under road bridges with the Rail tool; roads under avenue / boulevard bridges.

## game-harness need

none left (no game running).

## asks of other sessions

- bridgepick: reads only g_fb_on, g_fb_nunder, g_fb_batch (kept). No other overlap.
- orchestrator: tier B art (stock long / arch looks, +~670 pieces / +55 MB) and the material looks are your call.
