# mpgameover: game over in sessions, the host decides for all (owner 2026-12-05)

**Verdict: done.** Every mayor is fired on the same game day. The guests cannot pick (their pick is swallowed and they
are told to wait for the host), and the host's pick applies to the whole session. Cargar and Nueva move everyone to the
host's next city through the resync transfer, with saves equal 20 days later. Salir ends the session, and each guest's
own fired window works again. A drop during the wait never hangs. All 5 session tests pass, 2 games at once, windowed,
posted input only.

## What each mayor sees

| Moment | Host (Ana) | Guest (Beto) |
|---|---|---|
| Both fired (same day, both lists show both fired) | stock fired window. Multiplayer window: "Despedidos: eliges por todos". Chat/ticker: "Te despidieron por las deudas: lo que elijas (Cargar, Nueva o Salir) vale para toda la partida" | the same window. Multiplayer window: "Despedidos: Ana elige por todos". Chat/ticker: "Te despidieron por las deudas: el anfitrión elige por todos. Esperando al anfitrión" |
| Guest clicks a button | nothing changes | the click is swallowed, the window stays. "Solo el anfitrión elige: esperando a Ana" (at most once per 3 s) |
| Host picks **Cargar** | the stock Load window. "Elegiste Cargar ciudad: la ciudad que cargues será la de todos". Multiplayer window: "Eliges la ciudad de todos" | "Ana eligió Cargar ciudad: la ciudad que cargue será la de todos". Multiplayer window: "Ana elige qué ciudad cargar". Its fired window stays open |
| Host cancels the Load window | its fired window is back (stock re-post) | "Ana volvió a la ventana de despido: sigue eligiendo" |
| Host's loaded city runs | "Tu nueva ciudad pasa a ser la de la partida: enviándola a todos", then the stock transfer lines | "Llega la nueva ciudad del anfitrión: la partida sigue en ella". Its fired window closes by itself (nothing posted), "Recibiendo la ciudad ...", "La partida empezó". Same city, next epoch |
| Host picks **Nueva** | the stock New City flow (save prompt, options, terrain editor). "Elegiste Nueva ciudad: cuando empiece, será la de todos" | "Ana eligió Nueva ciudad: cuando empiece, será la de todos". Multiplayer window: "Ana empieza una ciudad nueva". Then as for Cargar once the new city runs |
| Host picks **Salir** | "Elegiste Salir: la partida terminó para todos", then the stock quit | "El anfitrión eligió Salir de SimCity 3000: la partida terminó", then "Tu ventana de despido vuelve a funcionar: elige tú". Its own pick then runs as stock |
| Guest drops while fired | the session goes on alone, its fired window still open, its pick works | (gone) |
| Host drops while fired | (gone) | the session ends (lost connection), "Tu ventana de despido vuelve a funcionar: elige tú", its pick works |

Pictures (PNG + 1400 px JPEG): `owner_shots/` (test runs), `explore/shots/` (the New City flow measured by hand:
`A_explore_n1..n4`, the Load window `A_explore_loadwin`, the refused guest `B_explore_refused`).

## Tests (`re/tools/sc3mp/mpgameover_test.py`, 2026-12-05)

| Test | Result | Hashes / saves |
|---|---|---|
| load | **PASS** (run 2). Guest pick refused 2 ways, host Cargar, cancel brings the window back, Cargar again, Berlin loaded through the Load window, guest gets it | epoch 2 both, last boundary hash 5B3E9CBD801FDF85 = 5B3E9CBD801FDF85, hash_bad 0 (21 ok), commands 2 / 2, saves 20 days after the reload equal (806,563 bytes each) |
| new | **PASS** (run 2). Host Nueva, New City flow by posted clicks (No, Pequeña, OK, Aceptar este Terreno), guest gets the new city | epoch 2 both, AA974457850016A0 = AA974457850016A0, hash_bad 0 (21 ok), commands 1 / 1, saves equal (86,999 bytes each) |
| quit | **PASS** (run 1) | guest error "The host picked Quit SimCity 3000: the session is over", guest window unlocked, host game exited, guest's own Cargar then runs with nothing refused |
| guestdrop | **PASS** (run 1) | host stays RUNNING alone with its fired window, its Salir runs |
| hostdrop | **PASS** (run 2) | guest ERROR "Lost the connection to the host" within 1 s, window unlocked, its own Cargar runs |

Every test starts with both fired on city day 2471560 (session day +6) with no hash mismatch before it. Guest refusal
in every run: `endmodal 1` (the modal loop's own end message with result Cargar) refused, then a posted click on the
Cargar radio refused (refused counter 1 -> 2), the guest still fired and RUNNING, the host unaffected.

Run 1's load / new / hostdrop failures were test-side only (a city name read after the 20-day save had renamed it, a
wait that started after an 18 s transfer had already finished, a hash counter that trails the firing by one turn).
The checks were fixed and the three reran green on the same build.

How the firing is made: Europolis 1024 no longer goes broke on this base (main's bigtax fix: 3,748 days, no firing).
So the tests set real debt in lockstep (`fundsat 4 -5000000`) and post the finance advisor's own firing message
(`fireat 6`, new test line) at the same boundary on both games. The window and its results are the stock ones, but
its text is the advisor's "Disculpe usted. Las noticias ... ya están obsoletas" line, because no advisor record
matches. A real firing shows the firing speech (mpmodal pictures).

## Mechanism and RVAs

- Fired window: SIMUI FUN_10004077 on message 0x724a82e3. It holds the city (vt+0x21c, return 0x10004098), runs the
  modal through the window manager vt+0x9c, then posts result 1 -> 0x635d7e4a (Cargar), 2 -> 0xc35d7e35 (Nueva),
  3 -> 0x635d7e57 (Salir), anything else posts nothing. Then it releases (vt+0x220, return 0x100041c3).
- Modal end: GZWIND sc3_gzwin_run_modal_loop 0x10020971 ends on message 0x700 (FUN_10020b59(0xd)), wParam = window,
  lParam = result. The SIMUI window manager singleton (SIMUI+0x85091) has the top modal at +0x30, depth at +0x194.
- Guest lock: a WH_GETMESSAGE hook on the game thread (`sc3mp_hold.c` msg_hook). For 0x700 aimed at the top modal
  while the fired window is open, a guest in a RUNNING / RESYNC / TRANSFER session gets results 1-3 turned into
  WM_NULL. Result 0 always passes (the game closes the window itself with 0 when a load replaces the city).
- Session close of a guest's window: `hold_gameover_close` posts 0x700 with result 0 for the top modal, flagged so the
  hook lets it through. Result 0 posts nothing, so the guest's game does no stock action.
- Cancel: DoLoadCity SIMCITY 0x10007b28 (city vt+0xc0) and DoNewCity 0x10007a6d (vt+0xbc) re-post the firing message
  when the dialog did not finish and funds are under -100,000. So a cancel brings the host's window back with no code
  of ours. Observed in the load test.
- Host's next city: `gameover_tick` waits for a different city object (pointer, day or name), `city+0x12c` set, no
  modal and no hold, then 1.5 s. It sends MPF_RESYNC `"gameover <tab> <pick> <tab> <city>"` and runs the host
  transfer (save, send, everyone loads, START = next epoch). New frame MPF_GAMEOVER (19) tells guests the pick
  (0 = back at the fired window).
- Fix found on the way: a guest applied the host's holds list to its own row. A list sent before the host heard the
  guest's window close marked the guest fired again for the whole transfer. Now a guest's own row always comes from
  what is open on its PC (`holds_apply`).
- `SC3MP_HOLD=0`: no hook, no game-over handling (stock window on every PC), as before.

## Not changed

- The fired window's buttons are not drawn disabled. The click is swallowed, and the wait line is in the Multiplayer
  window, chat and ticker (brief point 1 allows either).
- Pre-existing mpmodal line "Los demás esperan mientras tienes %s abierto" reads "una ventana abierto" for the generic
  window (gender). Not touched here.

## Reproduce

```
pwsh re/scripts/sc3dev.ps1 build mpgameover -Mods sc3mp
cd dev/mpgameover/wt
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpgameover_test.py --tree ../tree --inst ../inst --out ../../../verify/mpgameover --shots ../../../verify/mpgameover/owner_shots load new quit guestdrop hostdrop'
```
About 14 minutes for the five, one pair of games at a time.
