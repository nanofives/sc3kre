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

## Round 2 (2026-12-06, worktree fast-forwarded to main af6a1d00: + placehints5, forcebridge, menubtn)

### 1. "Activar mods" page re-flowed (MTPAGES, sc3resize.c, off: SC3RESIZE_MTPAGES=0 = the old one-page layout)

- Two pages of one page C, a page button between Volver and the tick (where the mods page has its language button):
  **1/2** "Mods" (left) + "Simulación y edificios" (right) + "Menú principal" (menubtn's box, see below);
  **2/2** "Funciones" in two columns. Rows 15 px again (they had been squeezed to 13 / 14), headings at 64, rows from 84,
  every column ends by 356; the notes and "Recalcular agua salada" sit at fixed places on both pages, clear of Volver.
- Room: page 1 left ~5 more rows, page 1 right 8, page 2 16 (20 used of 36). Log line `MTPAGES> page C built ...`
  warns when a column would run past its end.
- menubtn's box ("Botones Multijugador y Estilos en el menú") sat on the Interfaz section's Normal / 150% radio row of
  the "Opciones de mods" page in every language. With MTPAGES it is built on page 1 under "Menú principal" (same id
  0x02F95D40, its live-on-OK close unchanged); with SC3RESIZE_MTPAGES=0 it stays where menubtn put it.
- Right column widened to 252..474 (German "Zonen: nicht quadratische Gebäude" was cut at 262 + 208).
- Checked at 800x600 in es, de and fr, all three pages: every row, heading and button clear (owner_shots 12, 13, 16).
  Still visible, not this stream's: "Kein Limit" / "Illimité" of the FPS-limit row touches the frame on the mods page.

### 2. Force bridge with Avenue / Boulevard (forcebridge's built DLL with its batch, copied into my inst for one run)

- Bridge questions: ONEASK, roadmenu wraps network manager vt+0x140 (stock 0x10006018, chained) only during a multi-row
  build: the first question of each message id is asked with its price times the rows still to build, later rows get
  the same answer without a dialog. Measured: avenue `question 0x28B asked once for 2 row(s): price 500 shown as 1000`,
  then `for a later row: answered 1, as the first`; boulevard $1,500 (3 x 500); water $1,200 (2 x 600).
- Rows: before forcebridge's batch, row 2 was refused ("ground under the span (83) is higher than both ends (82)": row
  1's approach terraform moved the shared vertex line). forcebridge added `sc3_force_bridge_batch(int)` (its worktree,
  not yet committed); roadmenu calls it next to `sc3_force_span_batch`. With it: flat land avenue 2 of 2 rows, boulevard
  3 of 3, water (x 33..38, z 41..42) 2 of 2, each row its own stock bridge (`batch row, deck surface 80 from the first
  row`). Rail tool: panel "Vías" with the box, a forced rail bridge built.
- **Not reached: the rows do not convert into the avenue / boulevard on either side of the bridges.** sc3netmod AVL
  refuses each approach band: `band along x at (46,23): forward end (48,23) 18051.2 + (48,24) 18051.2 is not a U-turn
  pair, corner or avlj join` (water: 18052). The approaches stay two-way roads with yellow lines. Making an avenue run
  across bridges needs an sc3netmod lane rule for the stock ramp / deck pieces (18051 / 18052 as avlj joins or one-way
  bridge variants): an avenue-lanes job, not this stream's. A hand-drawn pair of bridges ends the same way.
- Without forcebridge's batch (main as committed today) a multi-row forced bridge builds row 1 and refuses the rest
  (one notice): the merge of forcebridge's round 2 fixes it.

### 3. Multiplayer: one two-game loopback session (re/tools/sc3mp/roadmenu_mp_test.py, Frankfurt, all mods)

Host drags an Avenue and a Boulevard with the real road tool (posted input + the panel radio), guest plays along.
`[run2]`: host commands recorded 1 -> 3 after the avenue -> 6 after the boulevard (**one net command per row**), both
applied 6 / 6, 31 boundaries hash-equal (hash_bad 0, last hash 086940468E2A9337 on both), saves at boundary 30 differ
only in the camera record 620edfce (4 bytes) = sim-equal. Log `verify/roadmenu/mp/roadmenu_mp.log`, `run2.log`.
(run 1 missed the avenue: its press point landed on the panel; boulevard alone also passed, `roadmenu_mp_run1.log`.)
Trap found: the session's mod-set check compares `SC3RESIZE_*` env switches, so the test env SC3RESIZE_ROADMENU_MODE
must be set on both games (players never set it).

### 4. Panel at HUD scale and in the long languages

- At 1584x900 with HUD Auto (factor 1.5) the dialog poll had centred the panel ([520 340]). Now rz_dialogs_poll skips
  it (rdm_is_panel) and it places itself: DLGSCALE enlarges a dialog about its own centre, so the native rect is
  chosen so the ENLARGED panel ends 44 x f left of the drawn side panel, top at (side top + 60) x f. Measured: `panel
  placed at [999 114 1299 210] (client 1584x900, HUD factor 1.50, drawn x 924..1374)`; re-placed when the client size
  or factor changes. Clicks on the enlarged radio / box land (`width picked: Avenida`, `force bridge on`).
- No empty reason row: four heights (road / rail x with / without the reason line), the raster swapped at +0xb4.
- Labels: es, en, de ("Straße / Allee / Boulevard (3 Spuren)", "Tunnel erzwingen / Brücke erzwingen"), fr ("Route /
  Avenue / Boulevard (3 voies)", "Forcer un tunnel / Forcer un pont", rail title "Voies ferrées"): none clipped
  (owner_shots 14, 17).

### Files changed since af6a1d00

- `re/harness/src/sc3resize.c` (MTPAGES page C split + page button + click, menubtn box moved, rdm_is_panel skip in
  rz_dialogs_poll, forward decl, env SC3RESIZE_MTPAGES)
- `re/harness/src/sc3resize_roadmenu.c` (ONEASK question slot, sc3_force_bridge_batch call, HUD-factor placement,
  four layouts)
- `re/harness/lang/{es,en,de,fr,it,nl,sv}.txt` (resize.mt_page_next / mt_page_back / mt_mainmenu; `sc3lang.py check` 0 missing)
- new (gitignored `re/tools/*`, `git add -f`): `re/tools/mtpages_shots.py`, `re/tools/sc3mp/roadmenu_mp_test.py`
- `verify/roadmenu/RESULTS.md` (this section)

## Round 3 (2026-12-06, worktree fast-forwarded to main 85aaad47): avenues up to and across parallel bridges

Verdict: an avenue now stays one-way up to two parallel road bridges on both banks, and each bridge carries one
direction. This works for forced bridges and for stock bridges over water (no force mode). The bridges stay stock
two-way pieces: no new art. Trips across: both directions arrive at the control rate. Old cities do not change on
load.

### What was built (AVB block in `sc3netmod_avl.c`, off: `SC3NETMOD_AVBRIDGE=0`)

- **Band end at bridge ramps.** A band may end on a row of two road bridge ramps along it. The ramps come from the 8
  ROAD_GRND_Bridges.txt records, A / E lists: 16067 / 18051 / 18052 along x, 16070 / 18050 / 18053 along z. Each bank
  is a band of its own.
- **Merge / split pieces.** On the first flat straight row in from the ramps (past up to 4 slope rows), each half gets:
  - 21743 MERGE: the median lane merges into the curb slot, the only slot where the two-way ramp carries that
    direction, and
  - 21744 SPLIT: from the curb slot over both lanes.
  - Package `re/tools/netmod/examples/avenue_bridge` (0.2.0), variants of 11204 with 21700's art, lane specs from
    `re/tools/netmod/avbridge.py`. `netpack validate` passes. `avbridge.py check` finds 0 problems on our lanes (48
    expected notes: the ramp's opposite lane meeting a one-way cell).
- **Slope rows.** Avenue slopes 11201 / 11202 between that row and the ramps get the band's one-way slope halves. Plain
  road slopes 31 / 32 stay stock.
- **AVB HOP** (`SC3NETMOD_AVBHOP=0` off). This is the part the lanes alone did not solve:
  - The trip router steps to any road cell beside a road node (LANE_DENSITY.md), so two stock one-cell roads side by
    side are one road to it.
  - AVB marks the stock cells of an accepted bridge end: plain slope rows, ramps, and every deck row to the far ramps.
  - LANEDENSITY (`sc3netmod_lanes.c` `ld_eval`, a small hook behind the switch) obeys the stock matrix on those cells when it
    is a straight two-way one. Measured on every piece met here: 18051 / 18052 / 16067 / 87 / 88 / 18057..18069 / 31 /
    32, all with no side arm.
- **Decks.** Lanes one-way per bridge without new art: not needed. The merge / split cells let traffic onto each bridge
  in one direction only, and HOP stops the side steps. So the stock two-way decks carry one direction each (measured
  below). One-way deck variants would need deck-height curves for every bridge family plus English-UK twins. Not built.

### Game checks (dev\roadmenu\tree, Roadless Paradise, posted input only)

| check | result |
|---|---|
| forced pair (Avenida drag x 45..57 rows 23 / 24, Forzar puente on, forcebridge batch build) | 1 question, 2 of 2 rows. Approaches x 37..44 and 58..65 with force off: both bands one-way (`ends: U-turn / bridge`, `bridge / U-turn`) |
| stock pair over water (Avenida drag x 28..44 rows 43 / 44, force off) | 1 stock question, `Avenida built: 2 of 2 rows`, ramps 18052, decks 18057..18069, both bands one-way |
| hand-drawn one road at a time (z 41 / 42, earlier) | stock builds the first bridge, the second row turns red next to it (the first bridge's terraform), only a stub. The two-row drag above is the way to get a stock pair |
| save + reload | 36 variant tiles saved, reload: both bands one-way, `0 cell(s) written`. Final city 52 tiles, reload `0 cell(s) written`, HOP spans rebuilt (4) |
| old city rule | loaded with AVB off: 72 cells reverted, saved with no variant tiles. Reloaded with AVB on: both bands `not converted before this save`, 0 written. Re-drag of the east approach: east converts, west stays two-way until it is re-dragged |

**Rule for old cities:** on load, a bridge end is accepted only when its merge / split pair is already in the save.
An old city with two parallel bridges keeps its two-way approaches until the player re-drags a road there. Then that
bank converts.

### Traffic (lab town on the forced pair: homes west, jobs east, the bridges the only link, pop about 4,700, speed 4)

Probe: `re/tools/netmod/avbridge_trips.py --box 48,23,54,24`. It reads the whole deposit path of every arrived trip that
touches the bridges (SimTransit FUN_100070d0 / FUN_10006edd), in travel order. Trips per bridge = deck steps / 6.

| build | secs | trips | arrived | bridge z 23 (eastbound half) | bridge z 24 (westbound half) | wrong-way steps | side steps |
|---|---|---|---|---|---|---|---|
| control, AVB off | 240 | 7,147 | 83.5% | 232 E + 53 W | 0 | stock two-way | 628 |
| AVB, all slope rows stock | 90 | 2,672 | 83.1% | 90 E + 19 W | 0 | 152 | 19 at the 11202 pair |
| AVB, 11202 converted | 180 | 4,289 | 83.4% | 138 E + 41 W | 0 | 287 | 41 at the 32 pair |
| AVB, twins of 31 / 32 (dropped) | 240 | 7,596 | 83.6% | 203 E + 65 W | 0 | 390 | 65 at the ramp pair |
| **AVB + HOP (final)** | 240 | 6,473 | **83.5%** | **195 E, 0 W** | **58 W, 0 E** | **0** | **0** |

No trip lost at the ramp cells: the arrival rate equals the control's. LANEDENSITY in the final run counted 0
wrong-way fails and 0 arrivals refused. Trips end on the first cells past the far ramps, the road cells nearest their
destination lots. The probe outputs are `verify/roadmenu/work/avb_paths_*.json` (local).

### Limits

- Boulevards (BV's three-row bands) at parallel bridges: not covered.
- HOP marks a span of up to 64 deck rows. A longer bridge still converts its approaches but is not marked.
- AVB_MAXSLOPE 4: an approach climbing over more slope rows is refused, with the reason logged.

### Pictures (local, never committed)

- `verify/roadmenu/owner_shots/r3_stock_bridges_over_water.jpg`: the stock pair from one Avenida drag, and its west
  end up close.
- `verify/roadmenu/owner_shots/r3_forced_pair_town_traffic.jpg`: the lab town with cars on both bridges.

### Files changed since 85aaad47

- `re/harness/src/sc3netmod_avl.c` (AVB block: `avlb` line, band end kind 11, transition row, merge / split writes,
  load rule, AVB HOP marks)
- `re/harness/src/sc3netmod_lanes.c` (`ld_eval`: AVB HOP hook, off with `SC3NETMOD_AVBHOP=0`)
- `re/tools/netmod/netpack.py` (`avlb` avenue line kind)
- new: `re/tools/netmod/examples/avenue_bridge/` (manifest.json, avb_21743.lanes.json, avb_21744.lanes.json. `art/11204`
  is gitignored, a copy of avenue_lanes' art/11204), `re/tools/netmod/avbridge.py`, `re/tools/netmod/avbridge_trips.py`,
  `re/tools/avbridge_drive.py`
- `re/analysis/AVENUE_LANES.md` (section 4, bridge ends), this section, `re/sessions/STATUS_roadmenu.md`
- Merge: the forced-pair runs used a scratch build with forcebridge's round-2 batch (uncommitted in its worktree). The
  worktree build without it compiles (592,896 bytes) and the stock pair needs nothing from it. The release needs
  `netpack install avenue_bridge` in the stage tree.

## Round 4 (2026-12-06, worktree from main 560e084e): TAB widths, avenue side, forced rows, boulevards at bridges

Verdict: all five items are built and checked in game, except one part of item 2: the four view rotations were not
tested (see item 2). All mods build (13 DLLs, 0 errors).

| # | item | result |
|---|---|---|
| 1 | TAB switches road / avenue / boulevard | Road tool selected: TAB = Calle -> Avenida -> Bulevar -> Calle, Shift+TAB back, posted keys only. The panel stays as the visible state: its radio row follows TAB, title "Calles (TAB)", cost label "Avenida (TAB)". No dropdown |
| 2 | Avenue rows centred | rule below, checked at rotation 0 |
| 3 | sc3_force_span_rows | forcetunnel's signature (`mgr, net, nrows, pts, rb, re, cell_cost`), called in rdm_build94 after the batch calls and before row 1. 0 = nothing built. The hunk is byte-identical to the one in forcetunnel's worktree |
| 4 | Boulevards at three parallel bridges | BVB block: both banks convert, each outer bridge carries one direction, the middle bridge two-way (traffic below) |
| 5 | AVB HOP past 64 deck rows | span search 1024 rows. Lab bridge: 68 deck rows, marked at both ends, 0 side steps |

### 1. TAB and ROTPLACE

`rdm_key` runs in rz_wndproc right after ROTPLACE's `rp_key`. ROTPLACE takes TAB only when the current tool is a
building tool (SIMGEOM vtables). rdm_key takes it only for the Road tool (SIMNTWRK vtable 0x1002bef8). A press is
swallowed by the first block that matches, so the two can never both fire. A focused text field (`rz_text_focus`),
Ctrl / Alt, and every other tool leave TAB to the game as before. Auto-repeat gives one step per press.
Off: `SC3RESIZE_ROADMENU_TAB=0`.

### 2. Avenue side rule ("always centred")

Two rows have no middle row, so the rule is: **the avenue's middle line is the cell edge nearest to where you pressed,
across the drag**. Press in the lower half of a cell and row 2 goes on that side. Press in the upper half and it goes
on the other side.
- The road tool snaps its drag start to the cell (handler +0x40, low byte 0 on every press measured). So a new wrap of
  the Road tool's CVOnMouseDownL (vtable 0x1002bef8 +0x20) asks the view's own pick (handler +0xc vt+0x8c, SIMSPR
  0x1001d698) a few pixels out along the four screen diagonals. Each diagonal crosses one edge of the cell's diamond.
  The edge reached in fewer pixels is the nearer one.
- The cursor's cell is always one of the two rows. The press does not move, so the side cannot flip while dragging.
- The result is a world cell edge, so the rule does not depend on zoom, rotation or height. Rotations 1..3 were not
  run in game. That they give the same avenue for the same press follows from the code only.
- A press that cannot be measured falls back to +z / +x.
- Checked: press 10,5 px below-right of the cell centre gives side +z, press -10,-5 gives -z
  (`owner_shots/r4_avenue_side_press_point.jpg`). Boulevard keeps the dragged row in the middle.
- Round 1 rule (screen-right): `SC3RESIZE_ROADMENU_SIDE=0`.

### 4. BVB (sc3netmod_bv.c, off `SC3NETMOD_BVBRIDGE=0`, package avenue_bridge 0.3.0)

- New BV end kind 9: the column past the run holds three road bridge ramps (AVB's list).
- The transition column is the last flat column. Up to 4 slope columns between it and the ramps go back to stock and
  are marked for HOP.
- Pieces on the transition column:
  - 21745 MERGE / 21746 SPLIT on the outer rows: the lanes of 21743 / 21744 under BV's own ids, because AVL reverts its
    own pieces when they are in no avenue band. Art of the boulevard outer row.
  - 21747 on the middle row: the middle's third lanes, +x at z 14 and -x at z 241, move to the ramp's slots, +x z 80 and
    -x z 175. Same directions, so no crossing lanes. The middle bridge stays two-way.
- The -s end is the +s end turned half a circle.
- Load rule as AVB: a bridge end is accepted on load only when its transition column already holds the three pieces.
  Measured on reload of the lab town: the unconverted west end logged "not converted before this save", the converted
  east end kept its pieces.
- `netpack validate`: OK, 29 files.
- Stock pair over water from one Bulevar drag: both banks convert (`owner_shots/r4_boulevard_three_bridges_water.jpg`).
  An approach of 6 columns is too short for BV, as before. With 16 columns per bank it converts.

### 4 + 5. Traffic (one lab town, both items)

Setup:
- New lab town in the round 3 save (Roadless Paradise): homes x 83..97, jobs x 175..189, rows 129..139.
- One forced Bulevar bridge, rows 133..135, x 99..174. Decks 103..170 = 68 rows. Family 16067 / 11300..11304 / 11266.
- Boulevard approaches on both banks. The bridge is the only link.
- Grown about 5 game years, then saved (`work/r4/bvb_grown.sc3`).
- Two runs from that save at speed 4, 240 s each. Probe: `avbridge_trips.py --box 103,133,170,135`.
  Analysis: new `netmod/bvbridge_paths.py`.

| run | trips | arrived | row 0 (z 133) | middle (z 134) | row 2 (z 135) | side steps between deck rows |
|---|---|---|---|---|---|---|
| control, `SC3NETMOD_BVBRIDGE=0` | 3,597 | 80.8% | 0 | 127 E + 48 W | 0 | 0 |
| BVB | 2,336 | 84.5% | **29 E, 0 W** | 43 E + 1 W | **0 E, 38 W** | **0** |

(crossings counted per trip path, E = +x)

- In the control, the stock router sent every crossing over the middle bridge, and the two outer bridges carried
  nothing.
- With BVB, each direction uses its own outer bridge. The middle bridge carries both directions. No trip steps
  between bridges over the 68 deck rows, so the HOP span past 64 rows holds.
- Monthly trip bursts landed 3 times in the control window and 2 times in the BVB window, so the trip totals differ.
  The arrival rate did not drop.

### Pictures (local, never committed)

- `owner_shots/r4_tab_panel.jpg`
- `owner_shots/r4_avenue_side_press_point.jpg`
- `owner_shots/r4_boulevard_three_bridges_water.jpg`
- `owner_shots/r4_boulevard_long_bridge_town.jpg`

### Files changed since 560e084e

- `re/harness/src/sc3resize_roadmenu.c`: TAB, the side probe and its CVOnMouseDownL wrap, label / title, forcetunnel's
  rows call.
- `re/harness/src/sc3resize.c`: rdm_key in rz_wndproc.
- `re/harness/src/sc3netmod_bv.c`: BVB.
- `re/harness/src/sc3netmod_avl.c`: AVB_MAXSPAN, guarded macros.
- `re/harness/src/sc3netmod.c`: bvb line filter.
- `re/tools/netmod/avbridge.py`: 3 new specs.
- `re/tools/netmod/netpack.py`, `netpack.schema.json`: the bvb line.
- `re/tools/netmod/examples/avenue_bridge/`: manifest 0.3.0, avb_21745..21747.lanes.json. `art/20700` is gitignored, a
  copy of boulevard's art/20700.
- New (gitignored re/tools, `git add -f`): `re/tools/netmod/bvbridge_paths.py`. Changed: `re/tools/roadmenu_drive.py`
  (press, tab).
- `re/analysis/AVENUE_LANES.md` (section 4), this section, `re/sessions/STATUS_roadmenu.md`.
- Release: `netpack install` avenue_bridge 0.3.0 into stage\src. Copy art/20700 next to art/11204 first.
