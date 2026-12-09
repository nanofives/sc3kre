# STATUS tunhl (round 2026-12-09 part 2)

## goal
After a forced Avenue / Boulevard tunnel (2 or 3 rows) the tunnel cells of every row keep the Road highlight colour
until reload. Single-row forced tunnels are clean. Find the writer (RVAs) and fix it in the owning block.

## verdict + deciding RVA
DONE. roadmenu's road build loop (`rdm_build94`) paints each row back with highlighter vt+0x2c (SIMSPR 0x1004b534, low
nibble only) after the forced-rows question has cleared and pushed the highlighter, and pushes nothing. The tunnel
interior is then live but drawn plain (byte 0x01, 6 of 10 cells per row, measured), the tunnel build redraws it
highlighted (query vt+0x30 0x1004adcd reads the low nibble), and the tool's clear 0x1004b653 zeroes the low nibble with
nothing left to redraw (push 0x1004b779 redraws only cells whose nibbles differ). Fix TUNHL: push the row's rect after
the repaint through GHOSTFIX `hl_push(.., 0)`, off `SC3RESIZE_TUNHL=0`. Detail: `verify/tunhl/RESULTS.md`.

## built
`dev/tunhl/inst/sc3resize.dll` (1,064,960 bytes) with TUNHL.

## proven game-side vs static only
Game-side (Berlin, posted input / Frida, real question): bug reproduced with the fix off (log + picture + grid 0);
with the fix on: forced Avenue and Boulevard tunnels clean, 4 rotations, zoom 1-4, forced bridge Avenue (chooser),
next drag preview, Undo (terrain / pieces / $14,565 back), one-row forced tunnel, panel untick.
Static only: why zoom / rotation keep the stuck colour [UNCERTAIN], 1024 map, multiplayer session.

## blocked on
nothing

## files owned
- re/harness/src/sc3resize_roadmenu.c (worktree dev/tunhl/wt): helper `rdm_row_push` above `rdm_build94` + one call
  in its row loop (block TUNHL). mpforce also edits `rdm_build94` (its edges and a helper above it, not the loop body):
  the two helpers sit next to each other above the function, so expect an adjacent-hunk merge there.
- re/tools/netmod/tunhl_drive.py (NEW, worktree): highlighter byte reads (`hlraw`) and SetZoomAndRotation (`view`)
- MAIN verify/tunhl/RESULTS.md (NEW), MAIN verify/tunhl/owner_shots/*.jpg (not committed)
- MAIN re/sessions/STATUS_tunhl.md (this file)

## game-harness need
none left (claim released, both games closed: PIDs 17628, 11292).

## asks of other sessions
none
