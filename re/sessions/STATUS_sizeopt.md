# STATUS sizeopt (2026-12-06)

## goal
Steam player Blitzprog (English, sc3mods-2026-12-06): New City shows only the 4 stock sizes. His sc3bigcity.log ends at
`UI: first heartbeat tick`. Find why, make the New City option independent of that poll, make it explain itself.

## verdict + deciding code
Cause reproduced by mechanism, the player's uptime is not confirmed. sc3bigcity `ui_tick` (old line ~826):
`if ((int)(now - g_next_poll) < 0) return; g_next_poll = now + 100;` with `g_next_poll = 0` at start and
`now = GetTickCount()`. On a PC up 24.9 to 49.7 days `(int)now < 0`, the poll returns before it ever sets
`g_next_poll`, every time: first tick logged, then nothing. Same bug class as sc3simrun LGTICK (mpmods 2026-12-03).
Reproduced here with `SC3BIGCITY_TEST_TICKADD=0x80000000` (old code: no radio, log identical to the player's).
Every other cause tried (English text, his compat layers, his stretched window, in-city path) works with the old code.

## built
`dev\sizeopt\inst` (all 12 mods built once, bigcity rebuilt after). SIZEOPT block in sc3bigcity.c, switch
`SC3BIGCITY_SIZEOPT=0` = shipped behaviour.

## proven game-side vs static only
Game-side: verify/sizeopt/RESULTS.md table (Spanish + English, main menu + in-city, start of a 512 city, reopen, off
switch, simulated uptime A/B, player's layers + stretched window, the 2 s diagnostic line).
Static: SIMUI vtable slot 0x100aa884 = 0x1005bb2e; size group created in code by 0x1005bbd5 and read with vt+0x78 by
0x1005eb40 (language independent).

## blocked on
nothing

## files owned
- dev\sizeopt\wt: `re/harness/src/sc3bigcity.c`, `re/scripts/sc3mods_patch.ps1` (-Check greps the new UI lines)
- MAIN: `verify/sizeopt/RESULTS.md`, `verify/sizeopt/exp.sh`, `verify/sizeopt/final.sh`, `verify/sizeopt/drive.py`,
  `verify/sizeopt/layers.ps1`, `re/sessions/STATUS_sizeopt.md`
- local only (not to commit): `verify/sizeopt/logs/`, `verify/sizeopt/owner_shots/`

## game-harness need
none (dev tree only, posted input only)

## asks of other sessions
none
