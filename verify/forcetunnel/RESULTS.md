# forcetunnel results (round 2026-12-06)

Verdict: road and rail drags in "Force tunnel" mode build a tunnel between the drag's ends, moving the terrain the
stock tunnel test needs and refusing with a reason in the game's own Engineer's Report where it cannot. Highway is not
forced. Built and checked in game on Mount Herrang (128 x 128, populated). Rule and RVAs: `re/analysis/FORCE_TUNNEL.md`.

Test tree `dev\forcetunnel` (main 9ec361aa + this branch), windowed, posted input and Frida only. Driver:
`re/tools/netmod/ft_drive.py` (drag build through manager vt+0xf0, so the slot wrappers run), `ft_case.py` (centre,
before / after pictures, heights), `ft_shot.py` (frame dump with the window briefly on top of the normal z-order, no
focus). Pictures: `owner_shots/` (PNG + 1400 px JPEG, not committed).

## Cases

| case | run (x, z) | stock | forced result | terrain moved | cost charged | pictures |
|---|---|---|---|---|---|---|
| a hill | 43..52, 39 | refused (entry rise 2 < 4) | portals 44 and 51, h = 100, 8-cell tunnel | 5 vertices, +2 / -8 levels | 7,062 + road 20 | a_hill_before / after, a_hill_regress_* |
| b gentle slope | 67..76, 97 | refused (entry rise 0) | h = 90 (the low end) | 16 vertices, +22 / -20 | 7,262 + 20 | b_slope_before / after |
| c flat, cut (first build) | 22..31, 17 | refused | h = 80: both portal pits flooded (water table 82) | 8 vertices, -32 | 7,200 + 20 | c_flat_cut_before / after (the defect, fixed) |
| f flat, mound (after the water fix) | 22..31, 17 | refused | h = 84, cover raised to 88 | 14 vertices, +56 | 7,350 + 20 | f_flat_mound_before / after |
| d under buildings + road end | 72..83, 20 | - | portals 73 and 82; buildings 75, 77 and the road end at 74 above it kept | 5 vertices | 9,062 + 20 | d_under_before / after |
| j under a rail and a road | 70..83, 26 | - | portals 71 and 82; rail 18080 at 76 and road 29 at 80 kept | 6 vertices | 11,100 + 20 | j_crossings_before / after |
| e refused: roads where the mound must rise | 48..57, 6 | - | refused: "hay un edificio u otra red donde habria que mover el terreno" (first wording, with a cell) | none | none | e_refused_before, e_refused_dialog_es |
| i refused: existing stock tunnel 56..79, 87 | 57..78, 87 | - | refused: "Cannot force a tunnel: there is already a tunnel on that line" | none | none | i_existing_tunnel_refused_en |
| question | 57..78, 87 (before the fix above) | - | "¿Construir un túnel de 20 celdas por §19,157? ..." (Spanish, text since shortened to fit; English version seen in the same dialog) | | | g_link_question_es |

Every number above is from `sc3netmod.log` ("plan" / "built" lines) and the piece / height reads of the same run
(`*_heights.txt` in MAIN `verify\forcetunnel\`, not committed). The simulator `ftsim` (scratch, same algorithm) predicted every vertex count
before the build.

Measured counts for the mound / cut call, same runs, all portal levels tried:

| run | stock level (mound / cover) | 4 below (cut) | chosen |
|---|---|---|---|
| hill 50..65, 56 | 3 vertices | 35 | stock level |
| slope 67..76, 97 | 27 | 40 | stock level |
| flat 22..31, 17 (ground 84, water 82) | 14 (mound, +56) | 8 (cut, -32) but floods | mound: every flat cell on this map is at 84, two above the water table, so a cut is never possible here |

## Checks

- **Save / load (mods on):** saved with a forced tunnel (session 3), reloaded: the tunnel's cells and the terrain heights
  of the box around it are identical (`diff` of the piece list and the 16 x 7 height grid: no difference).
- **Load with mods off** (`sc3dev run -Stock`, same save): loads, the forced tunnel's pieces are there unchanged
  (portals piece 64, road ends 11225: all stock ids; nothing of ours is saved).
- **Population drop seen once** (23,670 -> 9,675 after reloading that save and leaving it running): the same save with
  mods OFF dropped the same way (traffic density total 26,848 -> 15,980 within a minute at top speed; the ticker reported a
  power plant exploding). Not caused by this mod.
- **Existing tunnels:** the first build of the 57..78, 87 link went INSIDE a stock tunnel (56..79): its interior cells
  hold no occupant. Fixed: portals on the line are counted (live tunnel tables, `id << 8 | state`); measured refused (i).
- **Things above:** stock tests nothing above a tunnel. A forced tunnel keeps buildings, a rail and a road above it
  (d, j). Moving the terrain under a building or another network is refused (e).
- **Cells above the run:** given the whole drag, the stock drag consumed a road dead end on the run line (74, 20, piece
  11225 gone). Fixed by handing it the 4 end cells only; measured kept (d, re-tiled as 11203, still joined to 74, 21).
- **Language:** 18 keys in all 7 tables (`sc3lang.py check`: 673 keys, 0 missing, 0 format mismatches). Spanish and
  English dialogs pictured. fr / de / it / nl / sv written by me, marked for native review by `sc3lang merge`.
- **Multiplayer:** not replayed. A session replays the road Apply on every PC with each PC's own local mode, and the
  terrain is not in the record, so the mode is ignored in a session (`sc3mp_running()`), F9 is refused there, and
  `sc3_force_tunnel_blocked(net)` gives the reason for the road panel. Static only (no two-game run).
- **SC3KU MoonRail:** his DLL detours SIMNTWRK+0x1c102 (returns "no tunnel" for network 2 while Lay Moonrail is on) and
  +0x14a23 / +0x8919. Our slots +0xf0 / +0x13c call through whatever is in the slot (his function-entry detours run
  inside it). Rail stays stock while +0x1c102 is not the shipped prologue (logged once with the owning module); roads are
  still forced. Static only (his package not installed in the test tree).

## Not done / needs the owner

- **Undo:** not measured. Posted left drags select cells but do not build with the Road tool (it reads the real button
  state), and sc3undo's journal entry points (`sc3undo_mp_begin/end`) recorded nothing for a build made outside a tool.
  Static: terrain goes through DirtBag vt+0x84 and pieces through occupant Insert, both journaled by sc3undo during a
  tool Apply. Owner check: force a tunnel with the real mouse while paused, press Undo, the hill and the pieces should
  come back.
- **Traffic through it:** not measured. The density grid of the test city was zero around both test links. The pieces,
  their length field and the writer are the stock tunnel's own, so pathing is the stock tunnel's.
- **Highway** forced tunnels.
- A real drag in the game window (the drag tests went through vt+0xf0 with Frida, the way nb_drive builds).

# Round 2 (2026-12-06)

Tree: `dev\forcetunnel` fast-forwarded to main 901cd741, then 638ce767 (roadmenu round 3), all 12 mods rebuilt.
Driver: `re/tools/netmod/ft_r2.py` (real tool drags with posted window messages, aimed from the cells the tool lights,
sc3undo test saves / undo / redo, zoom, avenue rows through `sc3_force_span_batch`). Pictures:
`owner_shots/r2/` (PNG + JPEG, `*_pair.jpg` = before | after side by side).

## R2-0 "Sí, nothing built" (round smoke): found and fixed

| step | result |
|---|---|
| repro, Mount Herrang, real Road tool drag (22,17)-(31,17), real question, posted click on Sí | `### forcetunnel: the drag build returned 0 without reaching the tunnel call`, funds unchanged (same as the smoke run) |
| cause | our question is modal and comes BEFORE the stock drag build; FUN_10014a23 keeps only the points the drag highlighter still marks valid (FUN_10021b37()->vt+0x8c vt+0x30 == 0x23). Moving the mouse to answer redraws the highlighter, no point is valid, the build returns before its tunnel call. The stock tunnel question comes after that filter. Not roadmenu / forcebridge |
| fix | the 4 cells we pass and the highlighter code are saved before the question and put back after it |
| same drag after the fix | `the question changed the drag highlighter (4 value(s)), put back` -> built, charged 7,350 |
| rule added | a Yes that still does not reach the tunnel call shows "No se puede forzar el túnel: el juego no aceptó el arrastre, no se construyó nada" and logs funds before / after. Treasury in the failed case: unchanged (our charge is in the +0x13c hook; the stock drag returns before its road charge) |

## R2-1 Undo (sc3undo), real Road tool, paused, test saves, `cmp_saves.py` (before the R2-0 / crash fixes; neither touches what is journaled)

| case | journal entry | undo (S0 vs S2) | redo (S1 vs S3) |
|---|---|---|---|
| flat land 22..31,17 (ridge) | road: 4 inserted, 0 removed, 14 terrain ops, $7,370 | byte-identical | byte-identical |
| hill 43..52,39 | road: 4 inserted, 5 terrain ops, $7,084 | exact except the known benign section (flammability) | byte-identical |

One step undoes terrain, pieces and money. Found on the way: over relief the mouse-up adds one cell beside the run's end
(43..52,39 then 52,38); a single off-axis last cell is now dropped (logged) instead of refusing the drag as bent.

## R2-2 Traffic (Berlin copy, road x=63, z 15..44)

Bulldozer's own call on (63,21)-(63,37), then a forced tunnel (63,20)-(63,38): portals 21 and 37, ridge +4 over 15 cells
(32 points, $16,800; flat at 32, water 30, so a cut was not possible). Top speed 29 game months. `surf_live` on the line
(grid cell (x, z) = CSV (z, N-1-x)):

| run | z 15..20 | portals + tunnel 21..37 | z 38..45 |
|---|---|---|---|
| original road | 71, 104 x5 | 104 | 104 |
| forced tunnel, 4/2068 -> 9/2070 | 36, 56 x4, 57 | 0 (not a surface cell) | 56 |
| control: same cut, no tunnel, 4/2067 -> 9/2069 | 0 | 0 | 0 |

With the gap the whole line goes to 0; with the tunnel both halves carry 56: trips run through it.

## R2-3 Pictures the owner can read (Seoul, green, zoom 3)

| case | run | stock | plan | pictures |
|---|---|---|---|---|
| hill | 217..226,153 | refused (entry rise -1) | h=73, 10 points | s1_hill_pair |
| gentle slope | 239..248,147 | - | h=78, 18 points | s2_slope_pair |
| flat, ridge (ground 73, water 69) | 231..240,41 | - | h=73, ridge to 77, 14 points | s3_flat_ridge_pair |
| plateau, CUT (ground 75, water 69) | 219..228,69 | - | rule picks portals at 71: 8 points (a ridge would be 14) | s4_plateau_cut_pair |
| avenue | 217..226, rows 153 / 154 | - | row 2 at row 1's level, 5 points | s5_avenue_pair |

Zoom 4 is the closest stock zoom but a 10-cell run does not fit; `SetZoomAndRotation(5)` killed the game (do not).

## R2-4 Road panel and Avenue

- Panel box -> `sc3_force_span_set(1)` (roadmenu log), F9 flips the box back: `p_panel_states.jpg` (off / on / off).
- Avenue + forced tunnel through the real Road tool (Mount Herrang, rows 20 / 19): ONE question (roadmenu: "0x253 asked
  once for 2 row(s): price 7370 shown as 14740, answer 1"), both rows at h=84, row 2 moved 7 points; heights after: both
  rows' portal points 84 and cover 88 on rows 19-21 intact.
- Batch rule: later rows reuse row 1's level, never move an earlier row's portal or cover points (they may reshape its
  slope spread), and may sit next to its road / portal cells.
- CRASH found and fixed: Avenue where row 2 is refused (rows 17 / 16, its ridge reaches an occupant at 23,15). The refusal
  dialog opened inside the Road tool's mouse-up Apply (inside roadmenu's row loop); OK -> fault at SIMNTWRK+0x2597F in the
  line-selection mouse-up handler on a freed object, game closed. Refusals are now posted to the game window and shown
  after the Apply returns (shared `force_span_dialog_later` in sc3netmod_forcespan.c); the Yes / No question stays
  synchronous. After the fix: dialog after "Avenida built: 1 of 2 rows", OK, game keeps running.
- Limit: we plan row by row, so when a later row is refused the earlier rows stay built (the player gets the reason).
  Planning all rows first needs roadmenu to pass rows and side before row 1 (e.g. `sc3_force_span_rows(n, ox, oz)`).

## R2-5 Forced-bridge refusals (forcebridge child closed)

`fb_refuse` opened its Engineer's Report synchronously inside the same Apply: same risk. Routed through the shared
deferral (`force_span_dialog_later`, 1 line in sc3netmod_forcebridge.c, plus `force_span_dialog_msg` in fb_wndproc).
Checked: Berlin, mode 2, a span over buildings -> the build call returned first, then "No se puede forzar el puente: hay
un edificio u otra red bajo el tramo" (`b1_bridge_refusal_after_drag`). Not checked: a bridge Avenue with row 2 refused.

## Test-tool notes

- Engine GZ events (window manager SC3U 0x004703a7 vt+0x64) stop reaching the view while the Road panel is shown;
  posted window messages work (roadmenu confirms). `ft_r2.py` uses posted messages.
- A modal dialog left open blocks every later drag (it looked like "drags do nothing" on Seoul for a while).

# Round 3 (2026-12-06): every forced row planned before row 1

Owner ask: when a later forced Avenue row is refused, the earlier rows stayed built (round 2 limit R2-4). Now nothing
is built, nothing is charged and one reason is shown. Tree `dev\forcetunnel` from main 560e084e, all 12 mods + loader
rebuilt. City: Mount Herrang (dev tree), Road tool held, width Avenida from the panel (`SC3RESIZE_ROADMENU_MODE=1`),
drags with posted window messages (`ft_r2.py drag`, aimed from the lit cells), the game paused for each case so the
treasury is compared with no monthly change between. Driver `re/tools/netmod/ft_r3.py case` (state of a box before /
after / after one Undo: funds, every occupant, every vertex height, sc3undo journal count). Pictures
`owner_shots/r3/` (JPEG, not committed).

## The call (agreed with roadmenu, export of sc3netmod.dll, new file `sc3netmod_forcerows.c`)

`int sc3_force_span_rows(void *mgr, int net, int nrows, const DWORD *pts, const int *rb, const int *re, LONG cell_cost)`:
roadmenu's road build wrapper (manager vt+0x94) calls it after `sc3_force_span_batch(1)` / `sc3_force_bridge_batch(1)`
and before row 1, with the path's own 12-byte points (row k = `pts[rb[k] .. re[k]-1]`, build order) and the per-cell
road price (path +0x94). 1 = build the rows; 0 = build nothing (roadmenu skips the loop, cost 0). Rows come from the
points, not an offset, so roadmenu's centred layout and boulevard rows need nothing more (up to 8 rows).

- Force tunnel: every row is planned with the single-drag rule; a later row sees the terrain the earlier PLANNED rows
  will leave (overlay of their moved vertices) and their level, as round 2's row-by-row build saw the BUILT rows. One
  question with the total of all rows, then each row's vt+0xf0 builds its stored plan (no second plan, no second
  question).
- Force bridge: fb_prepare's refusal tests (sc3netmod_forcebridge.c statics, file not edited) on every row's points:
  straight and >= 9 cells, span cells free (or kept for an under-crossing), edge / ridge heights for the first forced
  row and any row that will not reuse its deck. The stock question stays the stock one, asked once by roadmenu.
- Off: `SC3NETMOD_FORCEROWS=0` (round 2 behaviour).

## Cases (all with the real Road tool)

| case | drag (rows) | result | treasury | occupants / vertices | undo journal | pictures |
|---|---|---|---|---|---|---|
| tunnel, row 2 refused | (22..31, 17), rows z 17 / 16 | row 1 planned (h 84, 14 vertices), row 2 refused: its mound reaches the building at 23,15. One dialog "No se puede forzar el túnel: fila 2 de 2: hay un edificio u otra red donde habría que mover el terreno" | 68,347 -> 68,347 | 113 -> 113, 0 vertices | 0 of 0 -> 0 of 0 | t_row2_refused_dialog |
| tunnel, pass | (22..31, 20), rows 20 / 19 | ONE question "¿Construir 2 túneles de 8 celdas por §14,565? Incluye mover el terreno en 21 puntos.", Sí: both rows built, portals 23 / 30 on both rows at h 84 | 68,347 -> 53,782 (= 14,565 shown) | +8 pieces (4 portals 64, 4 road ends 11203), 21 vertices +4 | 0 of 0 -> 1 of 1 | t_pass_question, t_pass_after |
| tunnel, pass, one Undo | same | sc3undo "entry 1 (road): 33 op(s), 0 failed, $14565 refunded" | back to 68,367 (before of that run) | 0 pieces, 0 vertices differ from before | 1 of 1 -> 0 of 1 | |
| bridge, row 2 refused | (28..40, 13), rows z 13 / 12 | row 1 passes (span 32..36), row 2's span is on the road at z 12: one dialog "No se puede forzar el puente: hay un edificio u otra red bajo el tramo" | 68,347 -> 68,347 | 96 -> 96, 0 vertices | 0 of 0 -> 0 of 0 | b_row2_refused_dialog |
| bridge, pass | (24..36, 17), rows 17 / 16 | roadmenu "question 0x28B asked once for 2 row(s): price 500 shown as 1000, answer 1"; both rows bridged on deck 82 (row 2 reuses row 1's deck) | 68,347 -> 67,087 (1,000 bridges + 260 road: the stock question leaves the road price out, as stock) | +27 / -1 pieces, 18 vertices | 0 of 0 -> 1 of 1 | b_pass_question, b_pass_after |
| bridge, pass, one Undo | same | "entry 1 (road): 102 op(s), 0 failed, $1260 refunded" | back to 68,347 | 0 differ | 1 of 1 -> 0 of 1 | |
| short Avenue in force tunnel (an aim miss, 1 cell) | | refused before row 1 "fila 1 de 2: el arrastre debe tener al menos 5 celdas", nothing built | unchanged | unchanged | unchanged | |

Every number is from `sc3netmod.log` / `sc3resize.log` / `sc3undo.log` and the before / after states of the same run.

## Not covered

- Bridges: the stock builder's own refusals (approach builder, 0x285) and FB_R_COLUMN / FB_R_UNDER (they need the
  Bridges record) are not predicted before row 1: on row 2+ they still stop the later rows only (logged). Not seen in
  these runs. The bridge refusal text has no "fila N de M" (it is forcebridge's text).
- Tunnels: a vertex FUN_10009613 refuses at build time after the plan passed (logged `###`, round 1 rule), or the stock
  drag not reaching the tunnel call on row 2 (round 2 rule: says why) would still stop at that row. Not seen.
- Boulevard (3 rows): the code path is the same loop (nrows up to 8); not run in game this round.
- Test damage in the dev tree city only: aim misses in force-bridge mode before the driver fix built a 2-cell avenue
  stub at (21..22, 23..24); sc3undo clears its history on unpause, so it stayed. The driver now aims in mode 1 and
  switches to mode 2 for the last mouse-up (`FT_AIM_MODE=1 FT_FINAL_MODE=2`), and answers aim-miss refusals in-process.
- The in-process Yes hook of the driver replaces the question slot, so roadmenu's ask-once wrapper is bypassed there;
  the "one question" checks above are from the real-dialog runs.
