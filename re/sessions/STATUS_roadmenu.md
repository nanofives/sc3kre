# STATUS roadmenu (round 2026-12-06)

Stream: road width pick (Road / Avenue / Boulevard 3-wide) on the Road tool, one drag lays 2 or 3 rows.
Workspace: dev\roadmenu\{wt,tree,inst}, branch child/roadmenu (from main 9ec361aa). Results: verify/roadmenu/RESULTS.md.

## goal
Road tool gets a picker Road / Avenue / Boulevard. With Avenue or Boulevard, one drag lays 2 or 3 parallel rows so the
avenue forms as if drawn by hand. Plus "Force tunnel" / "Force bridge" toggles calling `sc3_force_span_set/get` from
sc3netmod.dll (greyed when missing).

## verdict + deciding RVA
DONE, built and checked in game (RESULTS.md has the table).
- `sc3resize_roadmenu.c`, two SIMNTWRK vtable slots, chained (owner module logged if not stock):
  1. path vtable 0x1002c3e8 +0xc (stock 0x1000488d), road tool's path only (predicate vtable 0x1002c590): stock compute
     per extra row, rows merged into the vector path+8..+0xc and the highlighter; any red cell / row off the map = all red,
     return 0 (stock refusal) + reason line in the cost label.
  2. network manager vtable 0x1002c7bc +0x94 (stock 0x100146aa): stock +0x94 per row with the vector narrowed to the row
     (the iface reads path+8 / +0xc, 0x10020ed0): one vt+0xf0 commit per row, all inside one Apply.
- Panel: exe cGZWinGenDlg (vtable 0x004d40b0), SIMUI radio group + check boxes. GZOnCommand 0x00445022 calls the command
  callback without a NULL test (a check box click crashed until the callback was set).
- Side rule: Avenue = dragged row + the row on the drag's screen-right; Boulevard = dragged row in the middle.

## built
- Avenue / Boulevard straight, 45 degree (DAV / DBV), across a road (AVX box), on a slope, on a 1024 map: built and
  converted by sc3netmod. Refusals with reason (park, pond, off map in code). Undo = one entry for all rows.
- Panel on Road (radio + boxes) and Rail (boxes only, "Vias"); none on Highway. Force boxes tested with a copy of
  forcetunnel's built sc3netmod.dll: set(1) / set(2) exclusive, F9 followed, avenue + tunnel = one question (batch).
- Mods page row "Calles: avenida de un trazo" (Funciones column, 20th row), switched off from the page -> [env]
  SC3RESIZE_ROADMENU=0 -> next start `ROADMENU> off`, stock road tool (checked).
- Text in 7 tables, `sc3lang.py check` = 0 missing.

## proven game-side vs static only
- Game-side: every row of the RESULTS table.
- Static only: multiplayer replay (one `net` record per row, sc3mp_cmd.c h_net 663-686), bridges over water (no
  flat-banked river in the test city), SC3KU EstateRoads coexistence (his DLL not run), save / no-mod load (no new data).

## owner calls
1. Dropdown vs panel: panel built; the stock sub-menu route (SIMUI menu record callbacks + new LTEXT strings) estimated
   over a day. Picture verify/roadmenu/owner_shots/01_dropdown_vs_panel.jpg.
2. Side rule: screen-right, boulevard centred. Picture owner_shots/02_side_rule.jpg.
3. The pick is per session (Calle at every start).

## blocked on
(nothing)

## files owned (no git add done; re/ is gitignored: `git add -f`)
- re/harness/src/sc3resize_roadmenu.c (new)
- re/harness/src/sc3resize.c (include, config + env, install thread, HUD tick, mods page row)
- re/harness/src/sc3resize_placehints.c (one label line next to ROTPLACE's)
- re/harness/lang/{es,en,de,fr,it,nl,sv}.txt (18 keys)
- re/tools/roadmenu_drive.py (new, posted-input cases)
- verify/roadmenu/RESULTS.md (owner_shots/ and work/ stay local)

## game-harness need
- dev\roadmenu\tree only, `sc3dev run`; no sc3probe. A Windows Firewall prompt for the tree's SC3U.exe (sc3mp network)
  sits on the desktop, not clicked. perf.ini copied from stage/release into dev\roadmenu\inst (sysmem=1 as shipped).

## asks of other sessions / merge notes
- forcetunnel owns `sc3netmod_forcespan.c` (`sc3_force_span_set/get`, `_batch`, `sc3_force_tunnel_blocked`); forcebridge
  exports `sc3_force_bridge_blocked`. All optional for roadmenu (GetProcAddress).
- Mods page: the Funciones column is now full (84 + 20 x 14 = 364 of 366). Another stream adding a row there must widen
  or re-flow the page.

## round 2 (2026-12-06, on main af6a1d00) - DONE, see RESULTS.md "Round 2"
- 1 Activar mods: two pages (MTPAGES), menubtn box moved to page 1, checked es / de / fr at 800x600.
- 2 Force bridge: one question per drag (ONEASK on manager vt+0x140), rows built with forcebridge's batch (its worktree,
  `sc3_force_bridge_batch`); avenue / boulevard do NOT convert across the bridge ramps (sc3netmod AVL refuses 18051 /
  18052 ends): needs an avenue-lanes rule, reported.
- 3 Multiplayer: two-game loopback session passed (one net command per row, 6/6 applied, saves sim-equal).
- 4 Panel: HUD-factor placement (exempt from the dialog poll), no empty reason row, de / fr labels fit.
- files changed since af6a1d00: sc3resize.c, sc3resize_roadmenu.c, lang x7, new re/tools/mtpages_shots.py,
  re/tools/sc3mp/roadmenu_mp_test.py (both gitignored: git add -f).
- merge order: forcebridge round 2 (its batch export) with or before this.

## round 3 (2026-12-06, on main 85aaad47) - DONE, see RESULTS.md "Round 3"
- AVB (sc3netmod_avl.c, off SC3NETMOD_AVBRIDGE=0): a band ends on two parallel road bridge ramps. Merge 21743 / split
  21744 go on the first flat row, avenue slope rows get one-way slopes, and plain road slopes stay stock. Package
  avenue_bridge 0.2.0.
- AVB HOP (off SC3NETMOD_AVBHOP=0): LANEDENSITY obeys the straight stock matrix on the marked slope / ramp / deck
  cells. Without it the router stepped across to the other approach and the second bridge carried nothing.
- Traffic (lab town, 240 s): bridge z 23 had 195 E, 0 W and bridge z 24 had 58 W, 0 E. Arrival 83.5% = control 83.5%.
  0 wrong-way fails, 0 arrivals refused.
- Stock pair over water from one Avenida drag (force off): 2 of 2 rows, both banks one-way. One road at a time: stock
  refuses the second row beside the first bridge.
- Load rule: accepted only when the merge / split pair is in the save. An old city does not change on load. A re-drag
  converts that bank.
- Not covered: boulevards at parallel bridges.
- Open test-tool note from forcetunnel: GZ-direct drags (window manager vt+0x64) do not reach the city view while the
  Road panel is shown. Posted window messages work. Not changed.
- files: sc3netmod_avl.c, sc3netmod_lanes.c, netpack.py, new examples/avenue_bridge/, netmod/avbridge.py,
  netmod/avbridge_trips.py, avbridge_drive.py, AVENUE_LANES.md, RESULTS.md.

## round 4 (2026-12-06, worktree from main 560e084e) - DONE, see RESULTS.md "Round 4"
- 1 TAB steps Calle / Avenida / Bulevar on the Road tool (disjoint from ROTPLACE by tool vtable); panel row follows.
- 2 Avenue side = cell edge nearest the press point (pick probe at CVOnMouseDown, road tool vt +0x20 wrap). Rotation 0
  checked, rotations 1..3 static only.
- 3 forcetunnel's sc3_force_span_rows call, byte-identical hunk.
- 4 BVB in sc3netmod_bv.c + avenue_bridge 0.3.0 (21745..21747). 5 AVB_MAXSPAN 1024.
- Traffic (lab town, 68 deck rows): control all on the middle bridge; BVB row 0 29 E / 0 W, row 2 0 E / 38 W, middle
  43 E / 1 W, 0 side steps, arrival 84.5% (control 80.8%).
- files owned: sc3resize_roadmenu.c, sc3resize.c, sc3netmod_bv.c, sc3netmod_avl.c, sc3netmod.c, avbridge.py, netpack.py,
  netpack.schema.json, examples/avenue_bridge/{manifest.json, avb_21745..21747.lanes.json}, roadmenu_drive.py,
  new netmod/bvbridge_paths.py (git add -f), AVENUE_LANES.md, MAIN verify/roadmenu/RESULTS.md.
- merge: with forcetunnel round 3 (sc3netmod_forcerows.c). The release needs avenue_bridge 0.3.0 installed in stage\src,
  with art/20700 copied in (local copy at devoadmenu\wte	ools
etmod\examplesvenue_bridgert).
- dev tree holds a netpack ledger (copied from stage\src) and the lab saves bvb_town*.sc3 / bvb_grown.sc3.
