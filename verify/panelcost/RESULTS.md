# panelcost: Roads panel X button + partly red drag cost (round 2026-12-11, owner items 2 and 8)

Branch child/panelcost. Code: `re/harness/src/sc3resize_roadmenu.c` only (two changes). No new text keys
(`sc3lang.py check`: 894 keys, 0 missing in all 7 tables). Pictures (local, never committed): `verify/panelcost/owner_shots/`.

## 1. X button on the floating "Calles (TAB)" panel

Cause: the close button's art is not drawn inside its rect. Measured at HUD 1.5 (x01_before): the pill sits about 3 native px
right and 6 px below its rect, and its drop shadow runs 4 px further down, so with the rect centred in the 32 px title plate
the pill hung over the plate's lower edge and its right end. Fix: the rect moves by (-4, -4) native (`RDM_XDX`, `RDM_XDY`) in
the build, in the layout move and in the title-drag exclusion zone. Result (x02_after): the pill is centred on the plate, 5 px
under its top, with a right margin of about 3 px, the same as the game's own dialogs (UI_STYLE.md: close box 6 px under the plate
top, shadow ends 3 px from its right edge).

| language / HUD scale | client | mode | picture |
|---|---|---|---|
| es, Auto 1.5 | 1200x900 | floating, X aligned | x01_before (old), x02_after |
| es, x1 | 1000x750 | floating, X aligned | panel_es_x1 |
| es, 150 % | 1400x900 | floating, X aligned | panel_es_x150 |
| es, 200 % (fit 1.67) | 1600x1000 | floating, X aligned | panel_es_x200 |
| de, x1 / 150 % / 200 % | same | floating, X aligned, title "Straßen (TAB)" fits | panel_de_x1, _x150, _x200 |
| es, de, en x1 at 1200x900 | embedded in the bar | unchanged (no title, no X) | panel_es_auto, panel_de_auto, panel_en_auto |

The English title and a 4th scale in English were not run floating (only embedded). German floats at every size.

Observed, not changed: in German the floating window is 236 px wide and "Tunnel erzwingen" / "Brücke erzwingen" run past its right
edge (panel_de_x1 and x150). The embedded layout widens to 270 for German, the floating one does not. Owner call.

## 2. A partly red drag is charged for the whole drag

Verdict: the STOCK game charges the red cells and builds only the lit ones. SIMNTWRK network manager (vtable 0x1002c7bc) slots
+0x78 (road, FUN_10013e24, x GetCost 0x3e80) and +0x80 (rail, FUN_100140a6, x 0x4268) walk every point of the path and ask the
highlighter for its code (vt+0x30, 0x10013ec7), then never test the answer: a point counts when it has no occupant of the net
(0x10013f05) or one that is not it. The same value is the cost label (tool vt+0x4c 0x1000e6f9 -> tool+0x34), and FUN_10014807
(0x10014820..0x10014910) hands it to the commit FUN_10014a23, which builds only the 0x23 points and withdraws the cost whole.

Fix (PARTCOST block, off switch `SC3RESIZE_PARTCOST=0` = the stock sum): both slots run the stock function on the path narrowed to
its 0x23 points (path+8 / +0xc swapped for a compacted copy, restored after, cursor path+0x14 too). So the label, the funds
test and the withdrawal are the built cells' price, all from one function. Because rows are narrowed the same way, Avenue and
Boulevard rows use it too (a row with any red cell is refused whole by ROADMENU, so the label shows $0 and nothing is built).
Deterministic: a pure function of the highlighter codes, and a multiplayer replay hands the recorded cost to FUN_10014a23 without
calling it, so every PC withdraws the recorded figure. Static only: no session was run.

| case (Roadless Paradise copy, windowed, 800x600, posted input, sim paused) | label | charged | picture |
|---|---|---|---|
| road, short bank (66,75)->(91,75): 26 cells, 7 lit. STOCK (`PARTCOST=0`) | $260 | **$260** (log `APPLY> road ... $260`) | s02_road_shortbank_STOCK_* |
| same, fixed | **$70** | funds 24,815 -> 24,745 = **$70**, `APPLY> road: 8 inserted, 1 removed ... $70` | c02_road_shortbank_preview, _built |
| undo of that entry | | `UNDO> entry 1 (road): 9 op(s), 0 failed, $70 refunded` | c02_undo |
| road slope (39,68)->(43,68): 5 cells, 1 lit | $10 | $10 (`APPLY> road ... $10`); stock measured $50 in verify/wpreview | c14_road_slope_preview |
| same with Forzar puente ticked | $10 | $10 | p07_road_force_slope_preview |
| rail slope (39,68)->(43,68): 5 cells, 1 lit | $10 | $10 (`APPLY> rail: 1 inserted ... $10`) | p03_rail_slope_* |
| avenue, same slope: 10 points, 0 lit | $0, nothing built | nothing charged | p04_avenue_slope_preview |
| forced bridge, valid drag (66,77)->(91,77), 26 cells all lit | window "Puente $1,800 + calle $260 = $2,060" | `APPLY> road: 30 inserted ... $2060`, unchanged from stock | p06_now, p06_built2 |

For a fully valid drag the wrapper changes nothing (every point is 0x23), so the bridge total, the Puente window and BPTOTAL are
as before. A drag that crosses water and is valid has its water cells lit, so they stay in the cost as the stock has them.

Not run in game: forced tunnel with red cells, a Boulevard drag with a forced span, a highway / power / pipe drag (the other nets'
cost slots +0x7c, +0x84..+0x8c have the same shape and are NOT wrapped), multiplayer.

Test driver notes: the camera call of rb_lab clicks the 800x600 zoom buttons, so the camera is set at 800x600 with the sim
running and the game paused afterwards (posted P) so the funds do not move. A posted "yes" click on a map with no dialog builds
one extra cell: the first run charged $20 for that reason (measured, not a bug).

## Files

`re/harness/src/sc3resize_roadmenu.c` (PARTCOST block before `rdm_install`, install lines in `rdm_install`, RDM_XDX / RDM_XDY).
Local only: `dev/panelcost/*.sh` drivers.

## Follow-up (orchestrator, same round)

**Floating width per language.** The floating Road / Rail window now takes its width from its labels (`rdm_flt_w`, `rdm_flt_xr`): the
force boxes start right of the longest width option, and the window ends right of the widest box (never under 236). Pictures at x1
(floating, nothing past the edge): de, fr, nl, sv, it (`panel_*_x1w.jpg`), fr also at 150 % (`panel_fr_x150w`). Spanish and English keep 236.
Floating widths measured: de 307, fr 299, nl 293, sv 279, it 244 (native px).

**Other cost slots.** PARTCOST now wraps all six manager cost slots, named from the manager vtable and from their GetCost ids:
+0x78 road (0x3e80), +0x7c highway (0x3e81), +0x80 rail (0x4268), +0x84 subway (0x43f8), +0x88 pipe (0x4394), +0x8c power line (0x42cc).
The same switch `SC3RESIZE_PARTCOST=0`. The path check is now "path vtable inside SIMNTWRK" (all of them logged +0x2c3e8).

| case | label | charged | picture |
|---|---|---|---|
| highway (66,75)->(91,75): 54 path points, 16 lit | $2,400 (16 x $150) | `APPLY> highway: 16 inserted ... $2400` (stock would be 54 x $150 = $8,100) | h02_highway_bank_* |
| pipe (66,75)->(91,75): 26 cells, all lit (pipes cross water) | $130 (26 x $5) | not released | pipe_preview |

Not done: a partly red PIPE drag. No pipe drag I could aim turned red (pipes cross water, ignore slope) and the map edge is out of reach of the
driver's camera, so the pipe, subway and power slots are wrapped but only the unchanged all-lit pipe path was seen. Pipe tool is picked from the
HUD flyout (click the services button, then the third icon): the posted tool command ids 0x10004401..0x10004b01 and 0x10005001..0x10005401 did not pick it.
Also edited: `re/tools/roadover_drive.py` `tool` accepts a 0x hex command id.
