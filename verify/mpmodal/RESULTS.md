# mpmodal: everyone waits for a holding dialog (2026-12-04)

Stream mpmodal, round `re/sessions/ROUND_2026-12-03_multiplayer.md` Phase 5, from main 30375527. Owner decision in
`re/analysis/MP_DESIGN.md`: a dialog that holds the sim on one PC keeps lockstep, all mayors wait, and every peer shows
who is holding and which dialog.

## Verdict

- **The waiting itself was already there.** A modal window takes `cISC3City::SimHiddenPause` (city vt+0x21c, SIMCITY
  0x100058ac), so that PC's clock stops before its next turn boundary, and the turn engine (`sc3mp_turn.c` can_go) holds
  every other peer at the boundary after: the host waits for the holder's HASH, a guest waits for the host's TURN. The
  waiter can run up to the input delay (2 turns) past the holder first. Measured: B stopped at boundary 18 while A sat at
  day 15 with Budget open, and the reverse (A at 31, B at 28).
- **New: it is visible.** `sc3mp_hold.c` wraps city vt+0x21c / +0x220 (chained to what the slots hold), counts a hold
  only when city+0x144 really moved (so sc3simrun NOPAUSE, which skips the hold, shows nothing: nobody waits), and names
  it by return address. A new frame `MPF_HOLD` (18) carries it: guest -> host its kind, host -> all the list of every
  holding mayor.
- **Game over is lockstep.** On Europolis 1024 (verify/mpstall: the first year end takes the treasury from 364,671 to
  about -3.3M) the stock finance advisor fired BOTH mayors at the same game day (city day 2488437, session day +367),
  with 367 of 367 boundary hashes equal before it, in all 3 runs.

## What each mayor sees

| moment | the holder | every other mayor |
|---|---|---|
| a holding dialog opens | ticker + chat: "Los demás esperan mientras tienes Presupuesto abierto" | ticker + chat: "Ana: Presupuesto (todos esperan)"; Multiplayer window status line "En partida: 2 jugadores. Esperando a Ana (Presupuesto)"; Ana's player row ends with "Presupuesto". Their date stops at the next boundary |
| it closes (held 2 s or more) | nothing | "Ana cerró Presupuesto: la partida sigue"; the status line and the row clear; the date goes on |
| game over | the stock "¡Quedas despedido!" window (Cargar Ciudad / Nueva Ciudad / Salir de SimCity 3000), and "Te despidieron por las deudas: al elegir una opción dejas la partida" | the same window on their own PC (same day), plus "Ana: ¡Quedas despedido! (la ciudad está en deuda)" |
| a guest picks any option | "Te despidieron: dejaste la partida", then the stock action (load / new / quit) | "Beto fue despedido y dejó la partida"; the session goes on for the others (their own fired window is still open) |
| the host picks any option | "Te despidieron: la partida terminó para todos", then the stock action | "El anfitrión fue despedido: la partida terminó" (no "keep playing on your own" line: they are fired too); their own window stays open and they pick on their own |

Dialog names: Presupuesto, Preferencias (the mods pages too), Consulta, Edificios destacados / Recompensas, ¡Quedas
despedido!, and "una ventana" for any other modal window (the city view's hold that every modal loop takes, SIMSPR
0x100490ac). English games get the English names. Holds outside a window (camera, saves, sc3mp's own zone apply) are
short and not shown.

## Game-over behaviour chosen (for the owner)

> **Superseded 2026-12-05 (owner: "host decides for all").** The rows "a guest picks any option" / "the host picks
> any option" above and this section describe mpmodal's build. Now guests cannot pick, the host's pick (load / new /
> quit) applies to the whole session: verify/mpgameover/RESULTS.md, MP_DESIGN.md "Game over in sessions".

**Every option leaves the session for the mayor who picks it. A guest leaves it, the host ends it for everyone.** All three
stock options leave the current city anyway (load another, start a new one, quit), so keeping that mayor in a session
on this city cannot work. Since the firing is sim state, every mayor is fired on the same day, so in practice the
session ends at game over. Done in the fired window's release (SIMUI FUN_10004077 posts the choice, then calls vt+0x220
at return 0x100041c3), right after the choice is posted and before it runs. The stock choice then runs on a city that is
no longer in a session. Not offered: keep playing in debt together. The stock game has no such option, and adding one
would change the game rules.

## How (code)

| piece | where |
|---|---|
| hold sites, return addresses (each checked to follow `call [reg+0x21c]` / `[reg+0x220]`) | Budget SIMMISC 0x1000c294 / 0x1000c301, Preferencias SIMUI 0x10010a84 / 0x10010b85, Consulta SIMUI 0x10010c97 / 0x1001148f, landmark / Rewards list SIMUI 0x100119c2 / 0x10011ac9 (popslow trace), game over SIMUI 0x10004098 / 0x100041c3 (the only such calls in FUN_10004077, read from the DLL bytes here), any modal SIMSPR 0x100490ac / 0x10049074 |
| wrapper of city vtable SIMCITY 0x10013260 +0x21c / +0x220 (slots at SIMCITY+0x1347c), installed at the first session tick, chained | `sc3mp_hold.c` hold_install |
| MPF_HOLD, player_t.hold, notices, status file `holds=` / `hold_local=` / `gameover_day=` | `sc3mp_session.c` |
| status line + player row | `sc3mp_ui.c` hold_line / refresh |
| game-over leave | `sc3mp_session.c` mp_gameover_leave, called from `sc3mp_hold.c` w_rel |
| switch | `SC3MP_HOLD=0` or sc3mp.ini `[mp] hold=0`: slots never wrapped (peers still wait, nothing shown, no game-over leave) |

Test lines (sc3mp_ctl_<pid>.txt): `dialog budget` (the budget command's own Execute, SIMMISC 0x1000c22f, from a one-shot
timer so it runs from the game's own message loop), `endmodal <n>` (ends the top modal loop the way its buttons do:
GZWIND sc3_gzwin_run_modal_loop 0x10020971 stops on message 0x700 with wParam = the window and lParam = the result; the
fired window maps 1 Cargar, 2 Nueva, 3 Salir), `fundsat <k> <n>` (treasury n at boundary k on that PC).

## Tests

`re/tools/sc3mp/mpmodal_test.py`: two real games on this PC, host A "Ana" + guest B "Beto", all mods, SC3MODS_LOCKSTEP=1,
Multiplayer window open, port 30330.

Final pass (12:19-12:36, sc3mp.dll with every change below; logs `budget.log`, `gameover.log`, `gameover_host.log`):

| test | city | result |
|---|---|---|
| budget | Frankfurt | **PASS**, 27 checks. A opens Budget: B stops at boundary 13 (A at day 10) and does not move for 6 s, B shows "Ana: Budget (everyone waits)", A "The others wait while you have Budget open"; A closes: B's list clears, B goes on, "Ana closed Budget: the session goes on". Then B holds and A waits (A stops at 26, B at 24), same lines. Run on to day 40: 41 of 41 boundary hashes equal, saves at 40 byte-identical |
| gameover | Europolis 1024 | **PASS**, fired on both at city day 2488437 (session day +367), 367 of 367 hashes equal before it, both lists show both mayors fired, each shows the other's "You're fired!" line; Beto picks Cargar: Beto leaves, Ana gets "Beto was fired and left the session" and no "closed" line, Ana's session goes on; Ana picks Cargar: session over |
| gameover_host | Europolis 1024 | **PASS**, same firing day; Ana (host) picks first: session over, Beto gets "The host was fired: the session is over" with his own fired window still open; his Cargar closes it and the stock Load window opens |

Earlier runs (same code before two fixes): gameover and gameover_host also fired both at city day 2488437 / +367 (5 runs
in all, every one on the same day on both PCs). Fixes after them: no "Beto closed You're fired!: the session goes on" line
when a fired guest leaves; test checks.

Found on the way:
- A modal opened INSIDE an sc3mp control-line handler blocks the session for its whole life: sc3mp.c drops nested
  WM_MP_* handlers on purpose (g_in_handler). Only a test artefact (a player's window opens from the game's own loop),
  fixed in the test line by a timer. Worth knowing for any future sc3mp code that opens a modal.
- `fundsat 5 -5000000` on Frankfurt did NOT fire the mayor in 5 game years (the treasury was back to +4.4M). The advisor's
  firing (SIMADV 0x10005052) reads more than the treasury, so the game-over tests use Europolis 1024 as it is.
- sc3perf's overlay on the waiting peer says "DATE STOPPED ... clock held (a dialog open?)" (picture 1). That peer has no
  dialog: it waits for the other mayor. Left as is, it is a dev overlay.

## Pictures (`owner_shots/`, PNG + 1400 px JPEG)

1. `B_beto_waits_for_ana_budget` - Beto's game while Ana has Budget open: status line "En partida: 2 jugadores.
   Esperando a Ana (Presupuesto)", Ana's row "listo  Presupuesto", chat / ticker "Ana: Presupuesto (todos esperan)".
2. `A_ana_has_budget_open` - Ana's game: the stock Budget window, ticker "Los demás esperan mientras tienes Presupuesto abierto".
3. `A_ana_waits_for_beto_budget`, `B_beto_has_budget_open` - the same the other way round.
4. `A_gameover_ana_fired`, `B_gameover_beto_fired` - Europolis 1024 at 1/3/2101, -§3.3M: the stock fired window on both,
   the chat line under it names the other mayor.
5. `A_gameover_ana_after_beto_left` - Ana's game after Beto picked Cargar: "Beto fue despedido y dejó la partida".
6. `B_gameover_beto_picked_cargar` - Beto's game after his pick: the stock Load City window, out of the session.
7. `B_gameover_host_first_beto_told`, `B_gameover_host_first_beto_picked_cargar` - host first: Beto's window says the
   host was fired, then his own pick opens the stock Load City window.

## Reproduce

```
cd dev/mpmodal/wt
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpmodal_test.py --tree ../tree --inst ../inst --out ../../../verify/mpmodal --shots ../../../verify/mpmodal/owner_shots --port 30330 budget'
PROYECTOS_TEST_MEM_GB=16 MPTURN_CITY="Europolis 1024.sc3" test-slot bash -c 'py -3.12 re/tools/sc3mp/mpmodal_test.py --tree ../tree --inst ../inst --out ../../../verify/mpmodal --shots ../../../verify/mpmodal/owner_shots --port 30330 gameover gameover_host'
```

## Open / not done

- Not checked with a real cursor (rule: posted input only): opening Budget from the sidebar button. The test opens it
  through the same command function the button runs.
- The load-time debt check (SIMCITY 0x10007a6d, funds under -100,000 at load) is not exercised in a session: a host
  cannot be in such a city without having been fired at its load already.
- Disaster slow motion and the user pause are separate mechanisms and unchanged.
