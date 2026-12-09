# STATUS roadpanel2 (round 2026-12-09, items 2, 3, 4)

## goal
Roads panel (Road + Rail tools): same HUD / dialog scale for both tools; docked left of the bottom bar when it fits,
else floating with a close X and a taller drag bar; Force tunnel / Force bridge untick after a successful forced build
(F9 too), kept after a refusal.

## verdict
Done, merge-ready. Details and pictures: `verify/roadpanel2/RESULTS.md`.
- Item 2 cause: DLGSCALE takes dialogs from 120 x 80 native px (sc3resize.c rz_hs_pre DLGCLASS test); the Rail layout
  was 300 x 70. All layouts now >= 82 tall.
- Item 3: docked when 236 x f + 6 x f <= cw - (cw - A) x f (A = bar art rect +0x120 left), else floating (32 px title,
  X, title drag, spot in sc3resize.ini [roads] panelx / panely). X closes; TAB or a tool pick reopens.
- Item 4: wrap of network manager vtable 0x1002c7bc +0xf0 (chained); build returning 1 with force on -> untick after
  any multi-row build; 0 -> kept.

## built
sc3resize.dll and all 13 mods build (dev\roadpanel2\inst, 0 errors).

## proven game-side vs static only
Game: es Auto / 150%, en x1, 800x600 .. 1920x1080, Road + Rail, dock / float, drag, X, TAB, re-pick, ini position
after restart, road bridge + road tunnel + rail tunnel unticked, road short tunnel + rail bridge refusals kept ticked.
Static: avenue / boulevard with a force box, multiplayer, mod off, de / fr label widths.

## blocked on
Nothing.

## files owned (worktree dev\roadpanel2\wt, not committed)
- re/harness/src/sc3resize_roadmenu.c
- re/harness/src/sc3resize.c (one line in rz_wndproc after rdm_key)
- NEW re/tools/roadpanel2_drive.py
- MAIN verify/roadpanel2/RESULTS.md, this file

## game-harness need
dev\roadpanel2\tree only. Game closed.

## asks of other sessions
- bridgepick: agreed. Its chooser is its own modal window (new sc3resize_bridgepick.c), it reads g_rdm_inb and
  g_rdm_ask_rows_left (names kept).
- underbridge2: keeps the +0xf0 contract (stock result when calling through, 0 on its own refusals).
