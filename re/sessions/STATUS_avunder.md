# STATUS avunder (round 2026-12-10 follow-up): avenue / boulevard textures under bridges

Workspace: `dev\avunder\{wt,tree,inst}`, branch child/avunder (from main 112bf8b8 + the round doc 7f62323d), plus
`dev\avunder\src` (a hard-linked copy of stage\src with bridge_underpass 0.5.0 and avenue_underpass installed; the tree's
`mods\netmod\{overlay,tables,overlay_base.txt}` are hard links to it). Results: `verify/avunder/RESULTS.md`.

## goal
Owner: "did you fix underneath bridges avenues textures?". An avenue (2 rows) and a boulevard (3 rows) passing under any
bridge look draw their markings / median / one-way lanes on the crossing cells, continuing the band on both sides. Road
panel rows: every row crosses, or the whole drag is refused with the reason.

## verdict + deciding RVA
DONE, checked in game.
Causes: (1) AVL `avl_free` read the bridge_underpass crossing as a foreign id and refused the band on both sides
(`... (47,11) 34392.0 [claimed] ... is not a U-turn pair, corner or avlj join`); BV's crossing columns took stock bases only.
(2) the crossings are written after the drag's retile pass, nothing re-ran BV / AVL, and the cells beside were tiled as
T 39 / U-turns. (3) no avenue / boulevard crossing art. (4) the Road panel refuses a band on any red cell and the stock
drag compute SIMNTWRK FUN_1000488d marks a row through a road deck red, so the panel never let an avenue under a bridge
(`No se puede: fila 2, celda 130,40 (regla de la calle)`; slot +0x158 traced: 0 on every cell). (5) arch / long decks
differ per cell. (6) BV took a bridge crossing column for a junction and wrote over the deck (found and fixed here).
Fix: package avenue_underpass (one-way twins per crossing, `avlx` / `bvu` / `ubv` lines), AVL / BV crossing families, a
retile + road pass after the crossings, all-rows planning in mode 0, the panel accepting a red row that sc3netmod's dry
check passes. Off: `SC3NETMOD_AVUNDER=0`, `SC3RESIZE_AVUNDER=0`.

## built
sc3netmod.dll and sc3resize.dll from the worktree (dev\avunder\inst). avenue_underpass 0.1.0 (920 pieces, 38000..39839,
71.7 MB of sprite records) installed in dev\avunder\src; avenue_underpass_more 0.1.0 (720 pieces) validated, not installed.

## proven game-side vs static only
Game: statues x / z, lamp viaduct (deck 88) with a valley fill, two separate roads joining, one-piece statues avenue bridge
(real panel), stock arch (avenue real panel, boulevard real panel z, boulevard x), long suspension (avenue, boulevard), pier
refusal (all rows or nothing), rail viaduct refusal (layout), undo / redo byte-identical, save / reload, stock-game load,
off switch. Static: lane edges (avlanes.check 28 / 28, English + English-UK), multiplayer, 1024 map, trips (not measured).

## blocked on
Nothing.

## files owned (worktree `dev\avunder\wt`; nothing added or committed)
- changed: `re/harness/src/sc3netmod.c` (table_read skips `bvu` / `ubv`), `sc3netmod_avl.c` (AVL table + indexes, `avlx`,
  mixed bases, `avu_t_half`), `sc3netmod_avp.c` (one line), `sc3netmod_bv.c` (AVUNDER block: `avund_on`, `bvu`, families,
  `bv_xbridge`, touches-road exemption, revert to the crossing), `sc3netmod_forcebridge.c` (`ubv` lines, `fbx_check` split
  out of fbx_drag with a dry mode, `fbx_avu_pass`, `sc3_under_row_ok` export, drop preference, stats), `sc3netmod_forcerows.c`
  (`avu_plan_rows`, mode 0 in `sc3_force_span_rows`), `sc3netmod_rbt.c` (`rb_road_blocks`: the body of rb_pass, same
  order), `sc3resize_roadmenu.c` (AVUNDER block), `re/tools/netmod/netpack.py` + `netpack.schema.json` (`avlx`, `bvu`,
  `ubv`), `re/analysis/FORCE_BRIDGE.md` (4i), `re/analysis/AVENUE_LANES.md` (section 4 item).
- NEW (tracked, commit them): `re/tools/netmod/ubav_art.py`, `re/tools/netmod/av_lab.py`,
  `re/tools/netmod/examples/avenue_underpass/{manifest.json, 20 ubav_*.lanes.json}`,
  `re/tools/netmod/examples/avenue_underpass_more/{manifest.json, 20 ubav_*.lanes.json}`.
- ART (gitignored, the only copy is in the worktree): `examples/avenue_underpass/art/` (920 dirs + `_surfaces`, 140 MB),
  `examples/avenue_underpass_more/art/` (720 dirs, 102 MB). Rebuild: `py -3.12 ubav_art.py examples --game <tree>` (50 s).
- MAIN, new: `verify/avunder/RESULTS.md`, `re/sessions/STATUS_avunder.md`.
- MAIN, local only (do not commit): `verify/avunder/owner_shots/`, `verify/avunder/work/` (scripts with absolute paths,
  logs, test saves).
- NETPACK.md grant row: recorded by the orchestrator in main (ab5466d1); not edited here.

## release notes for the orchestrator
- Stage: bridge_underpass 0.5.0 first (underbridge3's note), then copy `examples/avenue_underpass` WITH art into
  `stage\src\mods\netmod\packs\avenue_underpass` and `netpack.py install` it (about 20 min). Optional package likewise.
- Both sc3netmod.dll and sc3resize.dll changed.

## game-harness need
dev\avunder only; harness claimed and released; all my games are closed.

## asks of other sessions
- avtunnel2: told my shared files; it edits only twt / netpack's tunnel_twin check. No overlap.
- Owner calls in RESULTS section 6 (boulevards under alternating-column looks, the optional package, material looks).
