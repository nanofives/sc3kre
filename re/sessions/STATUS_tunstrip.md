# STATUS tunstrip (round 2026-12-11)

## goal
Wide tunnel portal: the game's light strip on the top surface instead of the light grey ledge (owner call). tunnel_twin 2.2.0.

## verdict + deciding RVA
DONE. Art only (no DLL, no RVA). Results: `verify/tunstrip/RESULTS.md`, pictures `verify/tunstrip/owner_shots/` (01..04 offline, 05..08 game).

## built
- art: `dev\tunstrip\wt\re\tools\netmod\examples\tunnel_twin\art` (400 frames, gitignored, real files)
- test install: `dev\tunstrip\src` (hard-linked stage\src copy), 14 overlay files copied into `dev\tunstrip\tree`

## proven game-side vs static only
- game (Berlin, zoom 4, 4 views, both ends): forced Avenue along x, forced Boulevard along x; ids as 2.1.0
- offline: zooms 3 and 4, stock single | 2.1.0 | 2.2.0
- not run: zooms 0..2 in game, saves, undo, multiplayer (art change only)

## blocked on
- nothing

## files owned (in `dev\tunstrip\wt`)
- M `re/tools/netmod/widetun_paint.py`
- M `re/tools/netmod/examples/tunnel_twin/manifest.json` (2.2.0)
- NOT to commit: the modified `__pycache__/*.pyc` files show in `git status` (tracked by mistake upstream)
- MAIN: `verify/tunstrip/RESULTS.md`, `re/sessions/STATUS_tunstrip.md`, `verify/tunstrip/owner_shots/*.jpg` (local)

## game-harness need
- none now (my game stopped, no claim held)

## asks of other sessions
- Release: rebuild art and reinstall tunnel_twin into stage\src (commands in RESULTS section 5; run with a long timeout).
