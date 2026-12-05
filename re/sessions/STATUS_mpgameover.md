# STATUS mpgameover (game over in sessions: host decides for all, owner 2026-12-05)

## goal
Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpgameover. Guests cannot pick in the fired window and wait.
The host's pick (Cargar / Nueva / Salir) applies to the whole session.

## verdict
DONE 2026-12-05. 5 of 5 session tests pass (load, new, quit, guestdrop, hostdrop), saves equal 20 days after the
reload for load and new, guest pick refused in every run. Detail and RVAs: verify/mpgameover/RESULTS.md.

## built
dev\mpgameover\inst\sc3mp.dll (sc3dev build -Mods sc3mp), clean. Harness claim released.

## proven game-side vs static only
Game-side: guest refusal (end message and posted click), host Cargar with cancel (stock re-post) and Berlin load,
host Nueva through the full New City flow, host Salir, guest drop, host drop, RESYNC transfer with equal hashes and
saves. Static only: the firing itself is injected (`fireat` + `fundsat`), because Europolis 1024 no longer goes broke
on this base. mpmodal already showed the real firing lands on the same day on both PCs.

## blocked on
nothing

## files owned (paths in dev\mpgameover\wt, branch fast-forwarded to main f941e665, nothing committed)
- re/harness/src/sc3mp_hold.c, sc3mp_session.c, sc3mp_turn.c, sc3mp_ui.c, sc3mp_int.h
- re/harness/lang/{es,en,de,fr,it,nl,sv}.txt (641 keys, 0 missing)
- re/tools/sc3mp/mpgameover_test.py (new, ignored by /re/tools/*: needs `git add -f`)
- re/analysis/MP_DESIGN.md (section "Game over in sessions", the "everyone waits" row points to it)
- MAIN: verify/mpgameover/ (RESULTS.md, logs, owner_shots, explore/shots), verify/mpmodal/RESULTS.md (superseded note)

## game-harness need
none now (2 games, Frankfurt, about 14 min for the five tests)

## asks of other sessions
none
