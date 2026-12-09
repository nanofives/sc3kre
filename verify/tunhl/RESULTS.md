# tunhl results (round 2026-12-09 part 2)

Bug: after a forced Avenue or Boulevard tunnel the tunnel cells of every row keep the Road highlight colour until the
city is reloaded. Zoom does not clear it, the drag highlighter grid reads 0 on those cells, a one-row forced tunnel is
clean.

Verdict: fixed in roadmenu's road build loop (`rdm_build94`, `re/harness/src/sc3resize_roadmenu.c`), block TUNHL, off
`SC3RESIZE_TUNHL=0`. 1 call site + 1 helper, 41 lines, no change to the loop, the batch / forced-rows calls, cost or
return value.

Tree: `dev\tunhl` from main 743a9fba, sc3resize rebuilt. Berlin (stock city, 256 x 256), windowed, posted window
messages and Frida only. Drags: `ft_r2.py drag ... --real` (the real question, answered with a posted click on Sí).
Grid reads: `re/tools/netmod/tunhl_drive.py hlraw` (NEW). Pictures: `owner_shots/` (JPEG, not committed).

## Cause

SIMSPR's drag highlighter keeps one byte per cell [CONFIRMED @ SIMSPR]:

| part | function | what it does to the byte |
|---|---|---|
| set, vt+0x2c | 0x1004b534 | low nibble = 1 (code = +0x2c), 0xf (0x24) or 0. High nibble untouched. Clears +0x25 |
| push, vt+0x58 | 0x1004b779 | for every cell of the rect (union with +0x50 while +0x25 == 0) where high != low: high = low and the cell is redrawn. Then +0x50 = the rect |
| clear | 0x1004b653 | low nibble = 0 inside +0x50. Nothing redrawn |
| query, vt+0x30 | 0x1004adcd | answers from the low nibble: a cell redrawn for any reason is drawn in the highlight colour while its low nibble is 1 |

The sequence of a forced Avenue (measured, log lines from `sc3netmod.log` / `sc3resize.log`):

1. The drag paints both rows and pushes them (byte 0x11 on every cell).
2. Apply: roadmenu's `rdm_build94` calls `sc3_force_span_rows`, which asks the ONE modal question. While it is open the
   highlighter is cleared and pushed (`forcetunnel: the question changed the drag highlighter (8 value(s)), put back`).
   forcetunnel puts back only the 4 cells per row it hands to the stock drag (FUN_10014a23 filter). The other cells are
   0x00, drawn plain.
3. The row loop paints each row back with vt+0x2c before its build (to give FUN_10014a23 its valid cells) and pushes
   nothing. Logged by the new block before the build of each row, fix off:
   `TUNHL> row 1: 10 cells, 10 live, 6 not drawn as painted: left (SC3RESIZE_TUNHL=0)`, same for row 2. Those 6 are
   the tunnel interior (byte 0x01: live, drawn plain).
4. The row's tunnel build moves the vertices over those cells; the redraw asks the live state and draws them in the
   highlight colour.
5. The tool's clear after the Apply turns 0x01 into 0x00. High = low = 0: no later push redraws them. The colour stays
   until a reload. Grid read after the build: 84 cells of the box, all 0 (`a_off_after`, `a_off_after_z3r1`).

Why one row is clean: the single-drag path (`ft_drag`) paints nothing back. Its interior stays 0x00, so the tunnel
redraw is plain. Why a zoom or rotation does not clear it: [UNCERTAIN: the view keeps the drawn terrain tiles across
zoom / rotation; not traced]. Measured only that it stays at zoom 3, rotation 1.

## Fix

`rdm_row_push` right after the row's repaint: counts the row's cells whose high nibble differs from the low one and,
when there are any, pushes the row's rect through GHOSTFIX `hl_push(hl, rect, 0)` (union with +0x50, so +0x50 never
shrinks and the tool's clear after the Apply covers every row; memory project-ghosttiles-highlighter-push). The cells
are then drawn highlighted during the build (as the player saw them before the question) and the clear + push after the
Apply redraws them plain.

## Checks (fix on, same city, same game)

| case | log | grid after (box) | picture |
|---|---|---|---|
| Avenue, forced tunnel (51..60, 55), rows 55 / 56, real question, Sí | rows 1 and 2: 6 not drawn as painted: pushed. 2 tunnels built, 14,565 | 84 cells, 0 non-zero | b_on_avenue_before / question / after |
| Boulevard, forced tunnel (41..50, 47), rows 46 / 47 / 48 | rows 1-3: 6 pushed each. "3 rows accepted, 21760 (one question)", 3 tunnels | 98 cells, 0 non-zero | c_on_boulevard_before / question / after |
| a Boulevard refused (mound reaches a building at 59,63 / 61,62) | "fila 1 de 3: hay un edificio ...", nothing built | | (dialog closed) |
| 4 views at zoom 2, zoom 1 / 3 / 4 | | | d_views_4rot, d_views_zoom (last panel = the unfixed game at zoom 3 rotation 1 for comparison) |
| Avenue, forced bridge (41..53, 39), bridge chooser, Sí | row 1: 0 stale (its question comes inside row 1's build); row 2: 13 of 13 stale after the chooser: pushed. Both rows bridged, deck 30 | 102 cells, 0 non-zero | e_bridge_before / question / chooser / after |
| next drag (plain Avenue (41..50, 33), mode 0): preview mid-drag, then built | rows 1-2: 0 stale (no question) | only the 2 cells under the cursor (0x11, the live hover) | f_next_drag_pair |
| undo, paused: forced Avenue (41..50, 27) real question, then one Undo | 6 pushed per row; sc3undo "entry 1 (road): 62 op(s), 0 failed, $14565 refunded" | after build and after undo: 0 non-zero; heights back = identical to before | g_undo_pair (built / undone) |
| one-row forced tunnel (41..50, 21) (code path not changed) | built 8 cells, 7,350 | tunnel clean; the 4 end cells 0x11 under the road pieces until the next mouse move (stock behaviour, not visible) | h_single_question / after |
| Roads panel untick | "Forzar túnel" / "Forzar puente" unticked after each forced build in every picture above | | |
| fix off (`SC3RESIZE_TUNHL=0`), same Avenue in a fresh game | the bug | 84 cells, all 0 | a_off_before / question / after / after_z3r1 |

## Not covered / notes

- Mod off: roadmenu off = no multi-row build, nothing changes. `SC3RESIZE_TUNHL=0` = the old behaviour (log line kept).
- Old saves, 1024 maps: the block touches only the drag highlighter of the cells being built, no save data, no map-size
  code. Not run on a 1024 map.
- Multiplayer: forced spans are ignored in a session (sc3netmod `sc3mp_running`). A session's multi-row builds go
  through the same loop; the push only redraws cells on that PC, nothing in the sim or the session record changes.
- No new text (`sc3lang.py check`: 0 missing).
- The bridge row 2 case (13 stale cells after the chooser) was not run with the fix off, so whether it was ever visible
  on bridges is not measured. The push covers it either way.
