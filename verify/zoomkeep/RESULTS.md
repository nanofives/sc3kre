# zoomkeep: zooming "drops" the selected tool (owner report 2026-12-05)

Owner: "when zooming in/out the selected piece gets deselected and goes back to the default cursor".

## Verdict

The tool is never dropped. After a zoom the game shows the plain arrow cursor and hides the tool's footprint and cost
label until the mouse moves. With the mouse still (zooming by keyboard) the tool looks deselected. Stock does the same.
Fixed in sc3resize ZOOMKEEP: after a zoom with a tool armed, one WM_MOUSEMOVE is posted at the mouse point, so the
tool's cursor, footprint and label come back at once.

## Evidence

Lab: `work/lab.py` (rotplace lab + game-thread `GetCursor`), `work/seq.py` (arm a tool, zoom by posted input, read the
view before / after), `work/steps.py` (step through zoom levels). Read per row: view +0x228 (tool object, vtable, key),
+0x220 (handler id), +0x108 (cursor id), and the game thread's OS cursor (`GetCursor`, ARROW = `LoadCursor(IDC_ARROW)`).

- **Stock** (`sc3dev run -Stock`, sc3winonly only), `work/stock_seq.log`: 8 tool kinds (bulldoze, zone light res,
  zone dense com, zoning hotkey Z, network, terrain, hotkey Q, plop 0x57E/0x13) x numpad + / - x minimap + / -: tool
  object, key and handler identical before and after in 32 of 32 rows. OS cursor after the zoom = ARROW in every row.
  Main-keyboard + / - does nothing in stock (ZOOMKEYS is a mod).
- **Mods before the fix**: same result on numpad, main keyboard, minimap and the CITYZOOM x2 step (zoom 4 -> x2 -> x1, at a
  1600x1200 client): tool kept, OS cursor ARROW after each zoom. A posted move at the SAME point (0 px) brings back the
  tool cursor (0x37704cf) and the cost label. Picture `owner_shots/1_mods_before_fix_label_gone_after_zoom.jpg`
  (before the zoom / after the zoom / after a 2 px move).
- **Why** [CONFIRMED @ SIMSPR 0x10042d8a ZoomIn, 0x10042f27 ZoomOut, cISC3WinCityView vt+0x24 / +0x28]: both open a
  `cRZAutoCursor(0xe)` and set view +0x108 = 0xe, call the tool's vt+0x38 and vt+0x34, then the view's vt+0x5c with the
  tool's cursor id. Measured: after the call the game thread's cursor is ARROW, the id at +0x108 is the tool's again, and
  only the next WM_MOUSEMOVE puts the tool cursor and preview back.
- **Mouse wheel**: does not zoom, stock or mods. Posted WM_MOUSEWHEEL (in the client, both directions) left the zoom at 3.
  GZGraphicD turns it into event 0xc (`sc3_gonzo_translate_input` 0x100178a6), but no exe class overrides
  `cGZWin::GZOnMouseWheel` (CodeView `cv_vtables.tsv`, every row is the INTRODUCING one), and no mod handles it (sc3resize
  only remaps its point at x2 / x3). If the owner's wheel zooms, it goes through mouse software that sends keys.

## Fix (sc3resize ZOOMKEEP, `re/harness/src/sc3resize_zoomkeep.c`)

- Wraps city view vtable slots SIMSPR+0x678b8 (vt+0x24 ZoomIn) and +0x678bc (vt+0x28 ZoomOut), expect-or-refuse on the
  stock targets. After the original, when view +0x228 holds a tool: post WM_MOUSEMOVE (button / Shift / Ctrl bits from
  GetKeyState) at the last raw client point a WM_MOUSEMOVE brought (HUDSCALE's REPOST point is not recorded).
- CITYZOOM steps resize the view later, from the poll (WM_RZ_DORESIZE): a second move is posted when that pass changed the
  factor, so the preview lands on the cell under the cursor at the new factor.
- Posts only while the real cursor is over the game window (WindowFromPoint). Nothing touches the tool: TAB rotation
  (ROTPLACE keys it on the tool object) and the look stay as they were.
- Switch: `SC3RESIZE_ZOOMKEEP=0` or sc3resize.ini `[view] zoomkeep=0` = stock. `=2` = test mode, no cursor-over-window check
  (posted-input tests, the real cursor is elsewhere).
- Not changed: camera rotation (vt+0x2c / +0x30) has the same stock cursor reset. Not reported, left stock.

## Tests (mods, `SC3RESIZE_ZOOMKEEP=2` unless noted, posted input only)

| case | result |
|---|---|
| 8 tool kinds x numpad + / - (zoom 3 <-> 2) | tool kept, OS cursor = the tool's own cursor after the zoom (was ARROW), 16/16 (`work/fix_seq.log`) |
| 8 tool kinds x main keyboard + / - (ZOOMKEYS) | same, 16/16 |
| 8 tool kinds x minimap + / - | tool kept 16/16, move posted at the button point, cursor ARROW there (over the HUD, as before) |
| road and plop, zoom 3 -> 4 -> x2 -> x1 -> 3 (1600x1200 client) | tool kept every step, cursor the tool's, `ZOOMKEEP> zoom step` logged for x1 -> x2 and x2 -> x1 |
| plop, TAB 90, numpad - | label "Giro 90 grados (TAB)" and footprint stay without a mouse move (`owner_shots/2_...`) |
| plop, zoom 4 -> x2 | label stays at the cursor after the step (`owner_shots/3_...`) |
| plop, TAB 180, three zooms | rotation 180 kept, label shown after each (`owner_shots/4_...`) |
| `SC3RESIZE_ZOOMKEEP=0` | log "ZOOMKEEP: off", cursor ARROW after zoom (stock), no post |
| default (1), real cursor not over the game | log "on", no post (real cursor elsewhere), as designed |
| hook_audit.py --pid | 488 install points, new slots +0x678b8 / +0x678bc ret 4 = ret 4 ok (`work/hook_audit.txt`) |
| stock control | `work/stock_seq.log` (above) |

Needs owner check (real mouse): default mode with the mouse over the city, zoom by keyboard: the tool's cursor and
footprint should stay. Ghostplace's plop tool was not landed yet; the fix does not depend on the tool kind.
