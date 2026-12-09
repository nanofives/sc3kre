# STATUS roadpanel3 (round 2026-12-09, owner follow-up on the docked Roads panel)

## goal
Docked Roads panel embedded in the bottom bar, immediately left of the news ticker: fits the bar height, no title,
no X, not draggable, styled like the bar, compact row layout, clicks / TAB / untick / hide-with-tool kept. Floating
case unchanged.

## verdict
Done, merge-ready. Details and pictures: `verify/roadpanel3/RESULTS.md`.
- 56 native px tall (console art +0x120), right edge 4 px left of the art, two rows (radios / boxes; Rail one row).
- Background = bar filler strip (bar +0xac, src +0xd0) + info-field well. Under 80 px, so HUDSCALE scales it with the bar
  (edge-anchored), not DLGSCALE.
- Embedded when the client is at least s x (804 + W) wide (W 242 es / 256 en / 270 de); else the roadpanel2 floating window.
- Decision waits until bar rect, art and HUD factor held still 200 ms after a resize (no transient spots).

## built
sc3resize.dll (dev\roadpanel3\inst), 0 errors. Only sc3resize rebuilt this round.

## proven game-side vs static only
Game: es Auto 1800x900 / 1584x900 / 1920x1080, en x1 1584x900, de 125 % 1600x900, en 150 % 1920x1080 embedded; 1200x900,
1024x768, 1400x900 floating; every control clicked (es, de, en), TAB, rail forced tunnel unticked, hidden with the bulldozer.
Static: reason line in the embedded panel, multiplayer, mod off, BARSPAN off.

## blocked on
Nothing.

## files owned (worktree dev\roadpanel3\wt, not committed)
- re/harness/src/sc3resize_roadmenu.c
- re/tools/roadpanel2_drive.py (embedded placement line)
- MAIN verify/roadpanel3/RESULTS.md (new), this file (new)

## game-harness need
dev\roadpanel3\tree only. Game closed, harness claim released.

## asks of other sessions
None.
