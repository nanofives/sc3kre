# roadmenu: Road / Avenue / Boulevard width pick (round 2026-12-06)

Owner request: "add dropdown to select multiple roads, create avenues or 3 wide avenues".
Branch child/roadmenu (from main 9ec361aa). Code: `re/harness/src/sc3resize_roadmenu.c` (header has the full mechanism).

## What the player gets

- Picking the Road tool opens a small panel left of the side panel, at the Transporte button's height, in the game's
  own window style: title "Calles" / "Roads", a radio row **Calle / Avenida / Bulevar (3 filas)**, and two check boxes
  **Forzar tunel / Forzar puente**. It closes when another tool is picked. The width pick lives for the session.
- With Avenida or Bulevar, one drag lays 2 or 3 parallel rows. Preview, cost label and funds test cover every row. The
  cost label gets one more line with the width name, or with the reason when the drag is refused.
- The Rail tool shows the same panel titled "Vias" / "Rail" with only the two force boxes (forcebridge honours road +
  rail, forcetunnel road + rail). Highway and every other tool: no panel.
- Off switch: mods page "Activar mods" row "Calles: avenida de un trazo" ([env] SC3RESIZE_ROADMENU=0), or
  sc3resize.ini `[roads] widthmenu=0`. Then the road tool is stock (nothing hooked). `SC3RESIZE_ROADMENU_PANEL=0`: hooks
  without the panel (tests, with `SC3RESIZE_ROADMENU_MODE=0|1|2`). `SC3RESIZE_ROADMENU_LOG=1`: one line per compute.

## How (deciding addresses, all SIMNTWRK unless named)

| step | stock | what ROADMENU does |
|---|---|---|
| drag preview | road tool vt+0x54 0x1000e845 -> path vtable 0x1002c3e8 +0xc = 0x1000488d(start, end, &iface, bounds): clears the highlighter, walks cells, tests each (0x10010731), pushes 12-byte points to the vector path+8..+0xc, paints 0x23 / 0x24 (0x100047dd) | for the road tool's path only (predicate path+0x40 has the road predicate vtable 0x1002c590): stock compute once per extra row (start / end shifted one cell), rows kept, stock compute for the dragged row, kept rows appended and painted with their own codes. Any 0x24 cell or a row off the map: all 0x24, return 0 (the stock refusal), reason saved |
| cost | tool vt+0x50 0x1000e6f9 -> manager vt+0x78(iface) sums the vector, CheckBudget 0x100259b8 | unchanged: it sums every row |
| build | Apply 0x1000e72a -> manager vt+0x94 0x100146aa -> vt+0xec reads the vector through the iface (0x10020ed0: begin path+8, end path+0xc) -> vt+0xf0 0x10014a23 commits the 0x23 points | manager vtable 0x1002c7bc +0x94 wrapped: stock +0x94 once per row with the vector narrowed to that row and the row's codes put back first. One vt+0xf0 commit per row, all inside one Apply |
| panel | | the exe's cGZWinGenDlg (vtable 0x004d40b0, ctor 0x00444c61), SIMUI factory radio group (vt+0x48) and check boxes (vt+0x3c), command callback set (GZOnCommand 0x00445022 calls it with no NULL test) |

Side rule: extra rows go across the drag's major axis, Avenue = dragged row + the row on the drag's **screen-right**
(x-major dx >= 0 -> -z, dx < 0 -> +z, z-major dz > 0 -> +x, dz < 0 -> -x). On a 45 degree drag both readings give the
same parallel diagonal, so the side never jumps while the cursor sweeps around the start. Boulevard = dragged row in
the middle. Measured at view rotation 0; views are rotations, not mirrors.

## Game checks (dev\roadmenu\tree, Roadless Paradise unless named, posted input only, frames from SC3RESIZE_FRAMEDUMP)

| case | result | evidence |
|---|---|---|
| straight avenue (46,24)->(56,24) | preview 22 cells, label "$220 / Avenida", one Apply built 2 rows, $220 charged, sc3netmod AVL converted the band (median, U-turn ends) | `ROADMENU> Avenue built: 2 of 2 rows, 22 points, cost 220`, `stats: avl bands converted=1 ... cells written=26`; av_straight_*, av_side_* |
| side rule | first build put the row at +z = the drag's screen-left, flipped; the second run draws it on the screen-right | av_side_hold (pixels of (46,24) (512,192), (46,25) (544,208)) |
| 45 degree avenue (44,27)->(52,35) | 26 cells, DAV wrote all 26 (diagonal avenue) | `dav: edit: band axis 0, 7 row(s) ... 26 written`; av_diag_* |
| straight boulevard (46,31)->(57,31) | 3 rows, 36 points, $360, BV boulevard with the wide median | bv_straight_* |
| diagonal boulevard (58,21)->(64,27) | 3 rows, 27 points, DBV wrote 27 | `dbv: edit: diagonal boulevard axis 0, 4 row(s) ... 27 written`; bv_diag_* |
| avenue across a plain road | AVX junction box (6 cells), only the 14 new cells charged ($140) | `avx: edit run: 1 junction box(es) ... 6 cell(s) written`; av_cross_* |
| avenue on a slope (94,18)->(103,18) | built, AVL converted 20 cells | av_slope_* |
| refused: a park under row 2 | every cell red, label "No se puede: fila 2, celda 60,39 (algo construido en el camino)", release builds nothing, funds unchanged ($23,665) | av_refused_hold, av_refused_after |
| refused: a pond under row 2 | red with "(agua)"; a plain Road drag on that same row is also red from the pond on (stock rule) | water_hold, water_stock_row2 |
| undo (paused, sc3undo minimap button) | one entry for both rows: `UNDO> entry 1 (road): 73 op(s), 0 failed, $180 refunded`, both rows gone | undo_pair |
| panel | Road tool: radio + boxes; Rail tool: boxes only, title "Vias"; Highway: none | p3_panel_avenue, rail_panel, hway_nopanel |
| force boxes with forcetunnel's built sc3netmod.dll (a copy in my inst for one run) | tunnel on -> `sc3_force_span_set(1)`; bridge on -> set(2), tunnel box clears; forcetunnel's F9 -> mode 1 and my boxes follow | f_seq |
| avenue + force tunnel | forcetunnel asked ONE question for the whole avenue (`sc3_force_span_batch` called by roadmenu), "No" built nothing: `Avenida built: 0 of 2 rows` | t1_avenue_tunnelmode |
| force boxes without the exports (this branch's sc3netmod) | greyed, line "Tunel y puente forzados: no instalados" | water_hold |
| 1024 map (Europolis 1024, English mod text) | refusal over buildings with the English reason, then on a bulldozed strip: built and converted | big_avenue_* |
| off switch | mods page "Activar mods" row in the Funciones column, unticked + OK -> `[env] SC3RESIZE_ROADMENU=0`; next start `ROADMENU> off`, road tool stock (one row, $110, no panel). The row first sat in the left column and pushed "Recalcular agua salada" under Volver; moved to Funciones (20th row, 84 + 20 x 14 = 364 of 366) | m5_toggles_fixed, off_hold |
| frame cost of the panel | shipped perf.ini (sysmem=1): 1.9 -> 2.3 ms per frame. With sysmem=0 (dev default): 16.8 -> 40 ms, the known text-dialog-over-city cost (memory project-dialog-overlay-scale) | p0_nopanel_hdr, p1_panel_sysmem_hdr |

## Static only (not run)

- **Multiplayer**: each row is its own vt+0xf0 call, so sc3mp_cmd.c `h_net` records one `net` record per row with its
  cells and highlighter codes, and the replay calls +0xf0 directly: the other PC needs no mode. forcetunnel /
  forcebridge ignore forced spans in a session (their `*_blocked` reason greys my boxes there).
- **Bridges over water**: no flat-banked river in Roadless Paradise. Each row is one hand drag to the stock code, so each
  row gets its own stock bridge question (forcetunnel's batch covers tunnels only).
- **Saves / mods off**: nothing new is saved. The rows are ordinary road pieces that sc3netmod converts as for
  hand-drawn rows, so a save loads the same with the feature off, and with sc3netmod off it loads as parallel roads.
- **SC3KU (thronekidd) SC3KUEstateRoads.dll**, read from verify/sc3kuint/v1203_features_map.md section 2 (his DLL is
  not run here): his Roads button posts PMSG 0x6E455005 (Win32 popup Standard / Estate / Farm), then selects the stock
  road command 0x10004013. ROADMENU does not touch the Roads button, the menu or its messages: the panel keys on the
  active tool object (vtable 0x1002bef8), so a player with both sees his popup first, then this panel with the road tool.
  His mechanism snapshots the grid on left button down and rewrites the changed cells through SIMNTWRK+0x8919 after the
  drag. All rows are built inside the one Apply between those two points, so his diff sees every row's cells and gives
  them his style, as for a hand drag. Neither of my two slots (path +0xc, manager +0x94) is in his hook list; if any
  module holds them first, roadmenu chains and logs the owner module.

## Owner calls (defaults built)

1. **Dropdown vs panel.** The game's own drop-down is the [SC3MenuDescs] sub-menu (Highway: Autopista / Accesos).
   Measured with posted input: a click on the Highway flyout button picks its first entry at once, hover shows only the
   tooltip, press-and-hold shows nothing. Giving Road such a sub-menu means synthetic registry records through SIMUI's
   menu callbacks (FUN_100152cf items, FUN_10015341 descs, FUN_10015434 button defs, registered in 0x10014db6), new LTEXT
   strings, and no checked state for the force toggles. Estimated over a day: the panel is built. Picture: owner_shots/01.
2. **Side rule**: extra row on the drag's screen-right; boulevard centred. Picture: owner_shots/02.
3. Plain "Calle" stays the default at every start (the pick is per session, not saved).

## Pictures (local, never committed)

`verify/roadmenu/owner_shots/`: 01 drop-down vs panel, 02 side rule, 03 avenue, 04 boulevard, 05 diagonals,
06 crossing + slope, 07 refusals, 08 undo, 09 rail panel + 1024 map, 10 force boxes, 11 off switch. Raw frames in
`verify/roadmenu/work/`.

## Merge notes

- `sc3resize.c`: 4 small blocks (include after GHOSTPLACE, config / env after `[buildings]`, install thread after
  PLACEHINTS, `rdm_tick()` after `ft_tick()`) and one `k_mt_rows` line. `sc3resize_placehints.c`: one label line.
- The Funciones column of the "Activar mods" page is now full: a further row needs a re-flow.
- The force boxes need streams forcetunnel / forcebridge merged (their exports); without them the boxes stay greyed.
