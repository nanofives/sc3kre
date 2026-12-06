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
