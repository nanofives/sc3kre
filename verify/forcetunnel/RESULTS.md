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
