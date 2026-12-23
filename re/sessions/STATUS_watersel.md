# STATUS watersel (2026-12-22)

## goal
"Water colour" list on Opciones de mods: Original (default), Deep ocean, Clear blue, River teal. sc3resize, no game file,
saved in sc3resize.ini (not an env switch), works with Natural World on and off, Original = today's output.

## verdict + deciding RVA
Done. Built on NATWORLD's palette-load hook (SIMDIRT 0x10016cce): palWater (id 6) all 256 rows, palEdgeL/D (ids 7/8)
rows 0..255 (water wall, SIMDIRT 0x10015acf), written after the stock load and after Natural World's colours; live switch
= NATWORLD's reload + refresh (FUN_10016c45 sequence). Details and measurements: verify/watersel/RESULTS.md.
Deviation: no free row on the page, so the list is a cycling button "Agua: <look>" in the bottom row (Volver 74 px,
Idioma 194 px when the row shows). Trade: Idioma's "(al reiniciar)" caption clips for Nederlands.

## built
- `re/harness/src/sc3resize_watersel.c` (new block, SC3RESIZE_WATERSEL=0 off): colours computed from waterpal's stops
  (C vs waterpal.py: 0 differences in 9 x 256)
- `sc3resize_natworld.c`: hook installs without sc3natworld.bin, nw_reload() split from nw_set, water write after each load
- `sc3resize_terrpanel.c`: Natural World tick only with its data (1 line)
- `sc3resize.c`: include, env line, init line, page button + click + OK lines, Volver / Idioma widths when the row shows
- lang: 5 keys x 7 tables, sc3lang.py check clean

## proven game-side vs static only
Game-side (88/88 steps + mp 4/4): 4 looks on grass, snow, Natural World on; live switch in one city; back to Original
(equal except one 6..19 px ground strip at a lot edge after the first reload, see RESULTS); x2 / x3; second city; restart;
off switch; no Natural World data; ES + EN page; loopback session with different water, 43 boundaries equal.
Static only: Natural World tick hidden without data (terrain editor not opened).

## blocked on
Nothing.

## files owned (worktree dev/watersel/wt) - two are under the deny-by-default .gitignore: `git add -f`
- re/harness/src/sc3resize_watersel.c (new, needs -f), sc3resize_natworld.c, sc3resize.c, sc3resize_terrpanel.c
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt
- re/tools/ws_lab.py (new), re/tools/sc3mp/mpwater_test.py (new, needs -f)
- MAIN: verify/watersel/RESULTS.md, re/sessions/STATUS_watersel.md (never owner_shots/, runs/, mp/)

## game-harness need
None left. No game of mine running. The tree's land palette file is back to the stage bytes (cmp). inst/sc3resize.ini
look=stock; inst has sc3natworld.bin and overscroll.ini [edge] enabled=0 for the lab (dev only).

## asks of other sessions
dev/mptrees also edits sc3resize.c (rz_watcher / install lines): my lines there are one include, one env line and one
init line after tp_install, separate hunks from theirs as of 2026-12-22.
