# mpchat: chat panel on Enter, plurals, translations, the missed Close click (round 2026-12-03 multiplayer)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpchat. Owner decisions: MP_DESIGN.md "Chat hotkey" and
"Where chat lives" (2026-12-04). Workspace dev\mpchat (branch child/mpchat from main f89823c7). Two games on LIVING-PC,
loopback, all mods, windowed, posted input only (sc3io: posted keys, WM_CHAR, one posted click). No real mouse or keyboard.

## Verdict

Done. In a session, Enter in the city opens the game's own cheat-code panel grown downwards: the cheat field on top, the
last 6 chat lines, a chat line with the keyboard focus. Enter sends and closes, Esc closes, Enter on an empty chat line
closes. A stock cheat code typed in the cheat field still works. The city keeps running while the panel is open. Outside
a session Enter is untouched. All 10 checks pass in Spanish and in English. `sc3lang.py check`: 7 tables, 598 keys,
0 missing. The Close click that missed on MARIANO-PA is explained: it landed inside the city load.

## How the panel works (sc3mp_ui.c, "chat panel")

- The panel is a real `cSC3CheatCodeEntryDialog` (ctor 0x00428338 on the exe's operator new, as
  `CreatecSC3CheatCodeEntryDialog` 0x00411db3 does), so its Init 0x004283e4 makes the stock cheat field and its
  GZOnCommand 0x00428576 runs the stock cheat check. Stock opens it from the city view's hotkey command 0x28
  (Ctrl+Alt+Shift+C, SIMSPR DefOnHotKey 0x10049a80) as a MODAL window (cIGZWinMgr::DoModalWin vt+0x9c). Here it is a
  child of the GZ root like the Multiplayer window, NOT modal, so the city keeps running and keeps its clicks.
- The object gets a copy of its vtable (0x004d12d0, 0x1e8 bytes) with two slots replaced: GZOnCommand +0x1e0 (Enter =
  command 9: in the chat line it sends, anywhere else it calls the stock cheat check) and GZOnKeyDown +0x1ac (Esc closes).
- The stock code closes the box with GZWinMsgPost(0xd, box, result) = PostMessage 0x700 to the game window (GZWIND
  0x10020f08, FUN_10020b59 maps 0xd to 0x700), which only a modal loop consumes. sc3mp_ui's own subclass takes 0x700
  for the panel and closes it ("the game took a cheat code" when result 1).
- Enter opens the panel only when the engine's keyboard focus window (manager +0x2c) is the city view (SIMSPR vtable
  +0x676ac) and no modal window runs (manager IsModal vt+0xa4). The Enter's WM_CHAR and key-up are dropped so they do
  not reach the chat line. The city hotkey tables bind nothing to Enter: no VK 13 row in any `Apps\Res\Hotkeys\*.IXF`.
- Look: the stock box is drawn from a 72x72 tile with a 4 px red bevel (measured in the stock frame dump
  verify/newcitydlg/fd/k5_typed.png). The panel draws the same bevel around all of it and under the cheat field, the
  window body tile inside, "Esc: cerrar / Esc: close" to the right of the cheat field. Place: the stock one, the top-left
  corner. It is draggable like the Multiplayer window. It stays native size under a HUD scale, as the stock box does.
- Chat lines are the same ring as the Multiplayer window's (6 lines, wrapped at 52 characters) and still scroll in the
  news ticker.
- Switch: `SC3MP_CHATKEY=0` turns the Enter key off (no panel). Test line `uiopen` (sc3mp control file) opens the
  Multiplayer window as the globe button does.

## What Enter does

| where | Enter |
|---|---|
| outside a session | untouched (the game binds nothing to it in the city) |
| session (lobby, running), city view focused | opens the chat panel, focus on the chat line |
| chat line of the panel | sends the text and closes; empty line: closes |
| cheat field of the panel | the stock cheat check: a known code closes the panel, an unknown one leaves it open (stock) |
| a modal dialog (Budget, Preferences, ...) | the dialog's own Enter (the panel never opens while a modal window runs) |
| the Multiplayer window's chat line / address field | the window's own Enter (send / join), as before |
| any other focused window or text field | that window's Enter |

## Measured (re/tools/mplan/mpchat_test.py, logs in logs/)

| check | es | en |
|---|---|---|
| enter_no_session: Enter in A's city before hosting, no panel | PASS | PASS |
| open_send_B: B Enter opens, typed text + Enter sends and closes, A gets `CHAT> 1 "Beto"` | PASS | PASS |
| open_send_A: the same from the host, B gets it | PASS | PASS |
| no_pause: panel open 8 s, city date 2471566 -> 2471570 (es), 2471568 -> 2471572 (en) at speed 2 | PASS | PASS |
| esc: text typed then Esc, panel closed, nothing sent | PASS | PASS |
| cheat_ok: posted click on the cheat field, "Internet chat" (a stock code with no sim effect, HUD_SCALE.md), Enter: the game took it, panel closed | PASS | PASS |
| cheat_bad: an unknown code goes through the stock check, panel stays open, Esc closes | PASS | PASS |
| dialog_enter: Budget open (modal), Enter goes to Budget, no panel. Budget did not react to the Enter it got (it stayed open, closed with endmodal); not compared with SC3MP_CHATKEY=0 | PASS | PASS |
| window_enter: Multiplayer window, posted click on its chat line, text + Enter: the window sent it, B got it, no panel | PASS | PASS |
| lockstep: both RUNNING at the end, 0 resync lines | PASS | PASS |

Seen once, not explained: in the Spanish run A's camera moved between the cheat steps and the Budget picture (05, 06).
The English run, same steps, has no move (04b brackets it), and no log line in either run names a camera change. Edge
scrolling from a posted mouse position was ruled out (one game, mouse posted at (60,14), (60,40), (60,60), (100,100):
no view change).

## Plurals ("a 1 jugadores")

Every count text in mp.* now has a singular twin chosen when the count is 1: `mp.st_lobby1`, `mp.st_guest1`,
`mp.st_running1`, `mp.started_1`, `mp.sending_1`, `mp.rj_full1` ("1 jugador" / "1 player"). The English plural lines
lost their "player(s)" (they only show 2 or more now), the same in fr / it / nl. Seen in the game: "Enviando la ciudad
"Frankfurt, Germany" (692 KB) a 1 jugador" (picture 02_es).

## Translations

de / fr / it / nl / sv: the 16 mp.* keys that were still missing there (mp.hold_*, mp.left_fired,
mp.host_fired, mp.fired_host, mp.fired_guest, mp.st_wait) plus the 7 new ones, merged with `sc3lang.py merge`.
Machine translations, under the tables' existing "needs native review" header. `sc3lang.py check`: 7 tables, 598 keys,
0 missing, 0 format mismatches, 0 outside cp1252.

## The Close click that missed on MARIANO-PA (verify/mplan2 open item 1)

Cause: the click landed inside the guest's city load. From the PA guest log of LAN test 6: Join at 4.2 s, city
transfer at 8.8 s, LOAD at 9.2 s, prestart done at 11.8 s, the first Close click about 10.1 s (4 s before the second,
which registered at 14.1 s). Reproduced on one PC (re/tools/mplan/mpchat_closeload.py, logs/closeload.log): a Close
click posted 0.2 s after B's `LOAD> loading` line was lost (no `UI> window closed` in 3 s, load 7.9 s -> prestart
11.7 s), the same click after the load registered at once. Not PA-specific and not a window bug: the harness clicked
"in the lobby" while the host had already pressed Start. A real player clicking during "Enviando y cargando la ciudad"
loses that click the same way. No code change. mplan.py's comment now says so.

## Pictures (owner_shots/, PNG 800x600 + JPEG 1400 px, es and en)

| file | what it shows |
|---|---|
| `01_<L>_panel_escribiendo` | Beto (guest) typing in the panel: cheat field on top, session lines, his text in the chat line |
| `02_<L>_panel_lineas` | Ana (host) with the panel open: both chat lines, "a 1 jugador", ticker with the chat |
| `03_<L>_teletipo_invitado` | Beto's screen at that moment: the chat in the news ticker |
| `04_<L>_panel_truco` | Ana typed "Internet chat" in the cheat field (posted click on it) |
| `04b_en_despues_truco` | (en only) the city after the cheat steps, before Budget |
| `05_<L>_presupuesto_antes_enter` | Budget open when Enter is posted: Budget keeps it, no panel |
| `06_<L>_ventana_enter` | Multiplayer window: Ana's line sent from its own chat line with Enter |

## Not tested

- A real keyboard (all keys posted). Holding Enter: auto-repeat is ignored by design (`lp` bit 30), not measured.
- HUD scale above 1 (the panel stays native size, as the stock box).
- Ctrl+Alt+Shift+C in a session: it still opens the stock modal box (unchanged); not run, posted modifiers do not
  reach GetKeyState (memory reference-posted-modifier-keys).
- A cheat code that changes the sim during a session: it runs on one PC only, so the next hash differs and the host
  resyncs (the RESYNC path). Not run.

## Reproduce

```
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mpchat/wt/re/tools/mplan/mpchat_test.py --tree dev/mpchat/tree --inst dev/mpchat/inst --out verify/mpchat/<dir> --lang es|en'
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mpchat/wt/re/tools/mplan/mpchat_closeload.py --tree dev/mpchat/tree --inst dev/mpchat/inst --out verify/mpchat/<dir>'
```
The inst needs the current language tables in `sc3lang\` (copy `re/harness/lang/*.txt`) and `perf.ini` from
`stage/release/Apps`.
