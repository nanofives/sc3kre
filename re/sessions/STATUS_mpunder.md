# STATUS mpunder: avenue / boulevard under a bridge in a multiplayer session (round 2026-12-11, item 8)

## goal
Known issue: "In a multiplayer session an avenue or boulevard drag under a bridge is refused as before. A single road
passes." Make it work in sessions exactly like single player, deterministic on every PC, one session undo entry.

## verdict + deciding code
DONE. Results: `verify/mpunder/RESULTS.md`.
Cause (sc3netmod): AVUNDER's three entry points were off in a session outside sc3mp's apply. `sc3_under_row_ok` (the
Road panel's red-row question, asked at record time) answered 0 via `force_span_mp_off()`. `avu_plan_rows` ran only at
apply. `avu_rows_want` (the twin drop) was off via `sc3mp_running()`. The netrows record (class 32) and `netrows_apply`
(which calls `sc3_force_span_rows(nrows)` on every PC) already carried what is needed, so the record and the protocol (2)
are unchanged.
Also fixed, single player too (sc3resize_roadmenu.c rdm_compute): an Avenida whose dragged row is red on every cell
under a deck showed ok and built nothing. The stock compute's low byte [SIMNTWRK 0x1000488d tail] stayed 0 after
AVUNDER's repaint.

## built
dev/mpunder/inst: sc3netmod.dll, sc3resize.dll, built on main 17a6d581 (panelcost merged; branch fast-forwarded, no commit) + this diff. Final run 66 of 66 + SP 6 of 6 on that build.

## proven game-side vs static only
Game-side, two games in one loopback session plus a single-player reference of the same drags:
- Avenida under statues, Bulevar under arch, Avenida under arch (row-1 red case): one netrows record. Every cell and
  vertex height is equal on both games and equal to single player. hash_bad 0.
- Bulevar under statues: refused on the recording PC (column), nothing sent, as single player.
- Paused drag, then one undo and one redo: cells and heights equal to before / after on both games.
- 20 days of play: saves byte-identical. Each game reloads its own save: `load: all 112 variant tiles restored`, cells as
  saved, the session goes on with equal hashes.
- Older sc3netmod.dll on a peer: refused, the reason names SC3NETMOD.DLL. `SC3NETMOD_MPUNDER=0`: the old refusal.
Static only: other looks (one-piece, decorated other than statues, long suspension, rail decks), 1024 map in a session.

## blocked on
nothing

## files owned (worktree dev/mpunder/wt)
- re/harness/src/sc3netmod_forcebridge.c (MPUNDER block: avu_mp_on / avu_mp_ok, avu_rows_want, sc3_under_row_ok guard)
- re/harness/src/sc3netmod_forcerows.c (avu_plan_rows guard)
- re/harness/src/sc3resize_roadmenu.c (rdm_compute AVUNDER row-1 block: 1 line + comment; file is latin-1)
- re/analysis/MP_COMMANDS.md (8.1)
- re/tools/netmod/avu_probe.py (new; re/tools is deny-by-default: needs `git add -f`)
- re/tools/sc3mp/mpunder_test.py (new; needs `git add -f`)
In MAIN: re/sessions/STATUS_mpunder.md, verify/mpunder/RESULTS.md. Not to commit: verify/mpunder/owner_shots/,
verify/mpunder/work/.

## game-harness need
None left. Games stopped, harness claim released.

## asks of other sessions
panelcost: told and agreed (it does not touch rdm_compute). Merge both. My change is the 4 lines inside the AVUNDER row-1
block of rdm_compute.
