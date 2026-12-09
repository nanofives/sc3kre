# STATUS toolpanel (round 2026-12-09, owner: tool options in the bottom bar panel)

## goal
Owner 2026-12-09: "quiero que agreguemos más cosas al panel de abajo, como edificios de diferentes estilos, botón para
girar el edificio, así evitamos cosas que estén solo con hotkeys". The embedded Roads panel (roadpanel3) becomes a
context panel for the tool in hand.

## verdict
Done, merge-ready. Details, inventory and pictures: `verify/toolpanel/RESULTS.md`.
- Building tool: Girar (square lots, same call as TAB), the looks as tick boxes (or "<" label ">" past 4 looks / 300 px,
  same call as the style key), Aspectos (the Shift + civic button list window), Detalles (the Shift hint without Shift).
- Airport / seaport zone: Detalles. Road / Rail: unchanged. Any other tool: hidden.
- Embedded at HUD Auto 16:9 in es (249 px), en (234), de (258); floating window otherwise.
- Block TOOLPANEL, `SC3RESIZE_TOOLPANEL=0` / `[toolpanel] on=0`, mods page row "Panel de edificio en la barra".

## built
sc3resize.dll (dev\toolpanel\inst), 0 errors, 0 warnings. Only sc3resize rebuilt.

## proven game-side vs static only
Game: Comisaría 3 looks (each picked from the panel: box, box, look window), Girar vs TAB vs style key in sync, placed with
rotation 2 and the picked look; Mayor's House reward (looks + window); Eiffel Tower landmark (Girar); imported look name
(test ini in the dev tree, removed after); airport zone; Road / Rail unchanged; bulldozer hidden; es Auto 1800x900 /
1920x1080, en x1, de 150 %, floating 1200x900 / 1400x900 with X; off switch.
Static: multiplayer (same state as the keys, recorded at Apply), ROADMENU off, Mover, non-square plops, mods page row.

## blocked on
Nothing.

## files owned (worktree dev\toolpanel\wt, not committed)
- re/harness/src/sc3resize_toolpanel.c (new, ignored by .gitignore `/re/*`: needs `git add -f`)
- re/harness/src/sc3resize_roadmenu.c, sc3resize_rotplace.c, sc3resize_ghostplace.c, sc3resize_civic.c,
  sc3resize_placehints.c, sc3resize.c
- re/harness/lang/de.txt en.txt es.txt fr.txt it.txt nl.txt sv.txt
- re/tools/toolpanel_drive.py (new)
- MAIN verify/toolpanel/RESULTS.md (new), verify/toolpanel/work/lab.py (new), this file (new)

## game-harness need
dev\toolpanel\tree only. Game closed, harness claim released, BMP dumps deleted, the test bldimport ini removed.

## asks of other sessions
None. Owner calls listed in RESULTS section 5.
