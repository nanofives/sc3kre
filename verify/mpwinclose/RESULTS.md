# mpwinclose: the Multiplayer window left on the main menu (round 2026-12-03 multiplayer)

Owner report 2026-12-05 (LAN build 2026-12-04-mp, `owner_report_mainmenu_ghost.png`): the Multiplayer window was opened
at the main menu (Preferencias > Opciones de mods > Multijugador...) and "closed". Its picture stayed under the menu's map
buttons. Workspace dev\mpwinclose (branch child/mpwinclose from main 8cd38cc5). One game at a time, windowed, all mods,
posted input only (sc3io posted clicks and keys, sc3mp control lines). No real mouse or keyboard.

## Verdict

Fixed. The cause is not a missing repaint. **The main menu is modal and the window was never in it**:

- `cWinSC3::ActivateMainMenu` 0x0043e9d8 runs the window manager's modal loop (vt+0xa0) on `pMainMenuWin`
  (cSC3MainMenu, .data 0x004faa3c, CodeView `cv_data.tsv`) until a menu choice ends it. A modal loop gives mouse and keys
  only to the modal window and its children.
- sc3mp_ui added the window to the GZ root. At the menu it was drawn on top, but **no click or key reached it**: the
  "Cerrar" click went through to the menu under it (picture 01), typing went nowhere, and a click on the window over a map
  button opened that button (Preferencias opened from a click on the window, measured). The window cannot be closed there.
  It stays on screen while the menu keeps drawing around it, which is what the owner saw.
- Measured with posted clicks: with the old parenting no Close click at the menu was taken (old build in 2 runs, and the
  `hover_before` run). With the fix every one was taken (3 per run, in 3 runs).

The fix puts the window inside the main menu window while the menu runs. If the menu starts or ends while the window is
open, the window moves. A city load from the menu deletes the menu, and the window reopens in the city.

Two more things found and fixed on the way:

1. **The first click after Close was lost.** Hiding a window does not end a mouse capture inside it.
   `cGZWin::SetFlag` 0x004405b4 releases the capture only for flag 2. The Close button kept the capture, so the next
   click anywhere went to the hidden button again: "window closed" was logged twice, in the city too. A player's first
   click on a menu button after closing was lost. Now the capture is released on hide: window manager GetCapture vt+0x70,
   ReleaseCapture vt+0x78, as `GZAmCapturing` 0x00442169 / `GZReleaseCapture` 0x0044217d use them. Log line
   `UI> window hidden: mouse capture held by 0x... inside it, released`.
2. **At the main menu the window now says why it cannot do anything there.** Join and Start refuse without a loaded city
   (MP_E_NOCITY). New status line: "Sin ciudad cargada. Abra o empiece una ciudad primero." /
   "No city loaded. Open or start a city first." (key `mp.st_nocity`, 7 tables). Host still works at the menu, and Start
   then says no city is loaded (unchanged).

The repaint the brief asked for is in too. On hide, move or resize, every visible window under the uncovered rect is
invalidated with its children (`InvalidateSelf` vt+0x150 down, `InvalidateSelfAndParents` vt+0x154 up). Stock hiding
marks nothing dirty, and `InvalidateSelfAndParents` never goes down (0x0044227e, `Plot` 0x1006d2d0 visits children only
of a dirty window). **Measured, it was not needed in any case here.** With `SC3MP_REPAINT=0` all 6 checks still pass,
and even with the old parenting and no repaint (`SC3MP_MENUWIN=0 SC3MP_REPAINT=0`) a hidden window left no picture at the
menu. Kept as a guard (one invalidation per hide or move, logged as `UI> repaint under [...]`). The orchestrator may drop
it: the switch already shows it is unused.

## Checks (`re/tools/mplan/mpwinclose_test.py`, log `after/mpwinclose_after.log`)

Ghost measure: the share of the window body's lavender in the window's old rect, against the picture taken before it
opened. PASS under +0.05. Every PASS below measured +0.000.

| check | old build / fix off | new build |
|---|---|---|
| menu_normal 800x600: open, Close click, no ghost | Close click not taken (old build, 2 runs) | PASS, window in the main menu |
| menu_drag: title drag 140/60, strip uncovered clean, Close, second click on the spot not taken by the hidden window | second click closed it AGAIN (capture) | PASS |
| menu_auto 1584x900 (MENUSCALE x1.5): Close click mapped through the menu scale | not taken | PASS |
| chat_panel: hosted session, Enter opens the chat panel, Esc closes, no ghost | | PASS |
| city_auto 1584x900 (DLGSCALE x1.49): Close click, no ghost | | PASS |
| city_normal 800x600 | | PASS |
| same 6 with `SC3MP_REPAINT=0` | | 6/6 PASS (repaint not needed) |
| menu, `SC3MP_MENUWIN=0 SC3MP_REPAINT=0`, closed by the control line | `before_owner_state/`: no picture left after hiding (drag check failed: no drag reaches the window there) | |

`sc3lang.py check`: 7 tables, 599 keys, 0 missing, 0 format mismatches, 0 outside cp1252. Build clean (no warnings).

## Pictures (`owner_shots/`, PNG + JPEG 1400 px wide)

| file | what it shows |
|---|---|
| `01_antes_menu_cerrar_no_responde` | old parenting: window open at the menu / after a click on "Cerrar": still there, the click went to the menu |
| `02_despues_menu_cerrar` | fix: the same two steps, the window closes, the menu is clean |
| `03_despues_menu_arrastrar_y_cerrar` | fix: dragged at the menu (old place clean) / closed |
| `04_despues_menu_auto_1584x900` | fix, Auto scale at the menu: open / closed. PrintWindow copies: FRAMEDUMP is not written under MENUSCALE, and PrintWindow catches only part of the client (black strip right), so the right half of each copy is missing |
| `05_despues_ciudad_auto_1584x900` | fix, city at Auto: open (enlarged by DLGSCALE) / closed |
| `06_despues_ciudad_normal` | fix, city 800x600: open / closed |
| `07_despues_panel_chat` | the chat panel open / closed in a session |

## Not reproduced

- The exact overlap in the owner's picture, with map buttons painted over the window. Posted mouse moves over the buttons
  did not trigger their hover redraw (`hover_before/`). It probably needs the real cursor, which tests may not use.
  The state behind it is reproduced: the window cannot be closed at the menu and stays there.
- How the owner "closed" it: no click or key reaches that window at the menu. Their click on "Cerrar" most likely went
  to the menu under it.

## Test-harness notes

- The control line `load <city>` runs the game's Load inside the main menu's modal loop, which then stays active. No
  window outside the menu takes input afterwards: the Multiplayer window, and the chat panel, which refuses while a modal
  window runs. Tests that need a city start the game with the city on the command line.
- The title picture waits for a key. Posting Esc reaches the menu without the click that could land on a map button.
- The main menu presents only when something changes. `SC3PERF_OVERLAY=1` (as in the owner's picture) keeps presents
  going, so FRAMEDUMP works at the menu at 800x600.
- sc3resize re-places the dialog after it is shown (DLGSCALE, remembered spot). The window now logs
  `UI> window now at [...] close [...]` on every move, and the test reads that line.

## Switches (tests only)

`SC3MP_MENUWIN=0` puts the window in the root at the menu (old behaviour). `SC3MP_REPAINT=0` turns the repaint off.
Control line `uiclose` acts as the Close button.

## Reproduce

```
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mpwinclose/wt/re/tools/mplan/mpwinclose_test.py --tree dev/mpwinclose/tree --inst dev/mpwinclose/inst --out verify/mpwinclose/after --tag after'
# fix off: add --env SC3MP_REPAINT=0, or --menu-only --close ctl --env SC3MP_MENUWIN=0 --env SC3MP_REPAINT=0
```
The inst needs `perf.ini` from `stage/release/Apps` and the current language tables in `sc3lang\`.
