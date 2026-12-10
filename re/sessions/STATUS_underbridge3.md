# STATUS underbridge3 (round 2026-12-10, items 9, 10, 11)

Workspace `dev\underbridge3\{wt,tree,inst}`, branch child/underbridge3 from main 4539d678 (+ `src`: hard-linked copy of
stage\src with bridge_underpass 0.5.0 build 3 installed by `netpack.py remanifest`; the tree's `mods\netmod\{overlay,
tables,overlay_base.txt}` are hard links to it). Results: `verify/underbridge3/RESULTS.md`.

## goal

- 9: rail (and road) under a rail bridge deck ("can't place underneath tunnel rail", owner_09).
- 10: road / rail under the stock arch and long suspension looks (owner_10); material looks if they fit the grant.
- 11: pier art next to a road under the deck (owner_11, statues bridge).

## verdict + deciding RVA

DONE, all three, checked in game.

- 9: `fbx_cross` had no same-network case for rail; the rail stopped at the deck with dead ends 18000 (owner_09's
  "portals"). Fixed: UBRSAME, RAIL variants of 16002 / 16003 with straight train lanes on both axes; rail across a rail
  pier refused. Rail tool path: predicate vtable 0x1002c57c +0xc only inside FUN_10010731.
- 10: no tier B art in 0.4.0 (r_ulook). Fixed: tier B shipped (98 pieces, two drops per look, no forms).
- 11: column frames rest at the deck surface, 2+ units below a forced bridge's ground; their lower part overlapped the road
  (first pass, draw flag 0x80) and the crossing (sorted). Fixed: UBTRIM trimmed columns beside every crossing.
- Found: SLE slope ends beside a crossing were chosen before the crossing existed (fixed, sle_run after the write).
- Material looks: do not fit the grant (about 1,976 ids needed, 464 left). Owner call.

## built

`sc3netmod.dll` from the worktree (dev\underbridge3\inst). bridge_underpass 0.5.0: 884 variants (340 new), final art built
from MAIN's examples at 9f40919e (after bridgeends2's middle-row art), in the worktree's `examples/bridge_underpass/art`.

## proven game-side vs static only

Game: every row of RESULTS sections 3 and 4 (ub_lab before / after, stock looks, avenue with the real Road tool, Big One,
real Rail tool, save / reload, stock-game load, undo / redo). Static only: multiplayer (not run in a session), rail trip
routing at a rail-under-rail crossing (RESULTS 5.3).

## blocked on

Nothing.

## files owned (worktree `dev\underbridge3\wt`; nothing added or committed)

- changed: `re/harness/src/sc3netmod_forcebridge.c` (UNDER block: UBRSAME, UBTRIM, SLE pass, stats line),
  `re/harness/src/sc3netmod.c` (one line: table_read skips `ubp ` lines),
  `re/tools/netmod/ub_art.py` (rail-same kind, tier B sizing, trimmed columns, `--piers-sheet`),
  `re/tools/netmod/ub_lab.py` (`--rail-bridges` keeps `--nets`; `swap` job),
  `re/tools/netmod/netpack.py` + `netpack.schema.json` (underpass_lines: RAIL variants, `ubp` lines),
  `re/tools/netmod/examples/bridge_underpass/manifest.json` (0.5.0),
  `re/analysis/FORCE_BRIDGE.md` (section 4h), `re/analysis/NETPACK.md` (grant line).
- NEW (tracked, commit them): 72 lane specs `re/tools/netmod/examples/bridge_underpass/under_<id>.lanes.json`
  (34512..34527, 34544..34559, and the tier B road-under-road ids).
- ART (gitignored, the only copy is in the worktree): `re/tools/netmod/examples/bridge_underpass/art/` (884 dirs,
  154 MB). Rebuild: `py -3.12 ub_art.py examples/bridge_underpass --game <tree> --tiers A,B --examples <MAIN examples>`
  (about 1.5 min; needs the bridge packages' art). Also kept: `dev/underbridge3/pack_build4/` (the same build).
- MAIN, new: `verify/underbridge3/RESULTS.md`, `re/sessions/STATUS_underbridge3.md`.
- MAIN, local only (do not commit): `verify/underbridge3/work/` (lab plans / results, scripts with absolute paths,
  saves), `verify/underbridge3/owner_shots/`.

## release notes for the orchestrator

- Stage: copy the worktree's `examples/bridge_underpass` folder WITH art into `stage\src\mods\netmod\packs\
  bridge_underpass`, then `netpack.py remanifest <that folder> --tree stage\src` (about 20 min). The 170 middle-row
  (mask 3) crossing and column forms were rebuilt from bridgeends2's new middle-row art; 0.4.0 ids 34003.. among them
  change art on purpose.
- The extras/bridge_looks builds carry their own bridge_underpass table: rebuild them with 0.5.0 too.

## game-harness need

One game at a time in my tree; MAIN's harness claim was held by diagpanel for its own tree, I built and ran only in
dev\underbridge3 (no shared files). All my games are closed.

## asks of other sessions

- bridgeends2 (done): told about my files; used its real Road tool driver for the avenue case.
- undotrace (done): the rail undo leftovers I reported were ft_r2 aim-miss stubs, nothing to change.
