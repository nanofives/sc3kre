# STATUS wpreview (round 2026-12-09 part 3)

## goal
Avenue / Boulevard / Road drag preview across water shows what the commit builds: bridge cells valid, refused cells red
with the reason (pendtests finding 7).

## verdict + deciding RVA
DONE, merge-ready. The preview already used the commit's rule: each row is the stock compute FUN_1000488d (path vtable
0x1002c3e8 +0xc), lifted by FBWATER in Force bridge mode; rdm_compute refuses the band on any 0x24 cell and the commit then
builds nothing (FUN_10014a23 builds 0x23 cells only). The red mid-drag is the end over water / fewer than 4 land cells past it
/ a side row ending on water. The fault was the REASON text (rdm_reason names the first red cell's terrain: "agua",
"regla de la calle"), and a single road had none. Fixed: WPREVIEW block names the rule per row. Detail: verify/wpreview/RESULTS.md.

## built
dev\wpreview\inst sc3resize.dll + sc3netmod.dll from the worktree (2026-12-09 evening), lang tables copied into inst\sc3lang.

## proven game-side vs static only
Game-side: 14 cases (road / avenue / boulevard, Force off and on, x and z, water-edge end, slope end), preview picture next to
the built result for each (verify/wpreview/owner_shots/*_pair.jpg); off switch SC3RESIZE_WPREVIEW=0; rail unchanged; FBWATER
decisions unchanged after the split. Static only: multiplayer (label local, export says -2 in a session); 1024 map not run.

## blocked on
none

## files owned
Worktree dev\wpreview\wt (uncommitted):
- re/harness/src/sc3resize_roadmenu.c (WPREVIEW block, SC3RESIZE_WPREVIEW=0 off)
- re/harness/src/sc3netmod_forcebridge.c (FBWATER only: fbw_check split + export sc3_force_bridge_water_why)
- re/harness/lang/es.txt en.txt (extract), de.txt fr.txt it.txt nl.txt sv.txt (merge, 13 keys resize.wpreview_*)
MAIN (all new):
- re/sessions/STATUS_wpreview.md
- verify/wpreview/RESULTS.md
- verify/wpreview/work/wp_probe.py, setup.sh, case.sh, runall.sh, tab.py, runall.log, grid1.json
Local only, never committed: verify/wpreview/owner_shots/

## game-harness need
none left (harness claim released, game stopped, no BMP dumps left)

## asks of other sessions
- zcross: split of sc3netmod_forcebridge.c agreed (zcross: fbx_* UNDER / FBUNDER2 / UBADJ, fb_prepare / fb_col*, FBPIPEMOVE;
  wpreview: FBWATER fbw_* only). My change sits inside FBWATER (fbw_compute split, new export right after it).
- orchestrator: forced-planner refusals (ridge, pipes, occupant under the span) are still dialogs after a valid preview; a
  read-only fb_prepare pass would be needed to show them in the preview (zcross's part). Observed, not changed: a partly red
  single road charges the whole drag (c02 $260 for 7 built cells), the label shows the same figure.
