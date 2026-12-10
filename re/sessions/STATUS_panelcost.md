# STATUS panelcost (round 2026-12-11, owner items 2 and 8)

Child of the 2026-12-11 orchestrator. Worktree `dev\panelcost\wt` (branch child/panelcost). Never committed.

## goal

1. The X button of the floating "Calles (TAB)" panel must sit inside the light-blue title bar, at every HUD scale and language.
2. A road / rail drag whose preview is partly red is charged, and labelled, for the cells that are built only.

## verdict + deciding RVA

- X: the pill art is drawn about 3 px right and 6 px below its rect (plus a drop shadow), so with the rect centred in the
  32 px plate the pill hung over the plate's bottom edge. Rect moved by (-4, -4) native (RDM_XDX / RDM_XDY).
- Cost: the STOCK game charges the red cells. SIMNTWRK network manager (vtable 0x1002c7bc) cost slots +0x78 (road,
  FUN_10013e24, GetCost 0x3e80) and +0x80 (rail, FUN_100140a6, 0x4268) read every path point, ask the highlighter's code
  (vt+0x30, 0x10013ec7) and never test it. Same value = the label (tool vt+0x4c 0x1000e6f9 -> tool+0x34) and the cost handed
  by FUN_10014807 (0x10014820..0x10014910) to the commit FUN_10014a23, which builds only 0x23 cells and withdraws the cost whole.
  Fixed behind `SC3RESIZE_PARTCOST=0` (off switch): the slot runs the stock function on the path narrowed to its 0x23 points.

## built

Both changes built into `dev\panelcost\inst\sc3resize.dll`.

## proven game-side vs static only

Game-side: X aligned at x1 / 1.5 / 1.67 in es and de, embedded mode unchanged; partly red road, rail, forced slope and valid forced bridge, undo refund, stock control $260 vs fixed $70. Static only: forced tunnel with red cells, boulevard + forced span, other nets, multiplayer. Full table: `verify/panelcost/RESULTS.md`.

## blocked on

nothing

## files owned

- `re/harness/src/sc3resize_roadmenu.c` (PARTCOST block, RDM_XDX / RDM_XDY)
- `verify/panelcost/RESULTS.md`, `verify/panelcost/owner_shots/` (local, JPEG)
- not mine: the 3 tracked `__pycache__/*.pyc` under `re/tools/netmod` show modified in the worktree, do not commit them

## game-harness need

none

## asks of other sessions

none
