# STATUS bpfps (round 2026-12-09 part 2)

## goal
The "Puente" bridge type window: the city redraws at 2-6 fps while it is open (stock question about 10). Find where the
frame time goes, fix it so the window costs no more than the stock question, keep every bridgepick / bridgeprice behaviour.

## verdict + deciding RVA
DONE, fixed and checked in game. Cause: per-glyph text repaint every frame. 99.6% of the frame's Locks =
GZServiceD 0x10006ea2 (inside sc3_gzsvc_draw_font_glyph 0x10006e54) -> GZGraphicD 0x100148f8: 826 glyph Locks per frame
for the window, 204 for the stock question. Fix: the text drawn once into the window's background raster (cIGZFont
DrawTextA vt+0x8c = GZServiceD 0x1000736f), changed boxes redrawn only on a selection change. sysmem=0: 4.0 -> 57.3 fps
at x1 (closed 58.1, stock question 7.9), 4.0 -> 86.8 fps at 150 % (stock question 13.9). Detail: verify/bpfps/RESULTS.md.

## built
sc3resize.dll (dev\bpfps\inst), 0 errors, 0 warnings. Off switch SC3RESIZE_BPFPS=0 (old labels).

## proven game-side vs static only
Game: fps / ms per frame / Locks old vs new vs stock question at x1 and 150 %, sysmem 0 and 1, Spanish and English; pick by
box and by row text, picture / caption / price follow, Sí builds the picked girder and charges its price (Roadless
Paradise), No builds nothing, off switch, rail = stock question, 150 % pixel-identical to the old window.
Static only: avenue / boulevard drag (one window, price x rows): rows logic unchanged (sc3netmod + ROADMENU), the posted
Avenue drag did not aim (ft_r2.py). Multiplayer: window never shown in a session (bridgepick).

## blocked on
nothing

## files owned (worktree dev\bpfps\wt, no git add / commit)
- re/harness/src/sc3resize_bridgepick.c (changed)
- MAIN verify/bpfps/RESULTS.md (new), verify/bpfps/owner_shots/*.jpg (local only, never committed), this file

## game-harness need
Done. Harness claim released. Test tree extras (not repo): dev\bpfps\inst\perf.ini, dev\bpfps\tree\mods\netmod\bridgepick\
(16 pictures), dev\bpfps\tree\mods\netmod\bridgeprice.ini.

## asks of other sessions
pendtests: the boulevard-with-the-chooser test also covers this window's rows text.
