# STATUS ftberlin (round 2026-12-09, item 1)

## goal
Owner: "intenté forzar tunel en berlin en una zona plana donde hay arboles y siempre tira error". Force tunnel on flat
ground with trees in Berlin (sc3mods-2026-12-08b) always refused. Find the cause, fix it, keep real blockers refusing.

## verdict + deciding RVA
DONE. Not the trees: a start-up race turns Force tunnel off for the session. `forcetunnel_install` took manager vtable
0x1002c7bc slot +0x140 only at its stock value SIMNTWRK 0x10006018. sc3resize's roadmenu wraps it (`rdm_ask`,
sc3resize.dll+0x82e0) from its own thread, and when it got there first: `### forcetunnel: ... FORCETUNNEL OFF`, box
greyed "Túnel forzado desactivado". 2 of 6 starts lost it on 2026-12-09. Fix FTSLOTWRAP (`ft_slot_ok`): stock value or a
wrapper in another module passes, off `SC3NETMOD_FTSLOTWRAP=0`. Trees are occupant type 5, which `ft_cell_free` and
`FUN_10009613` (0x10009613) let through and clear.

## built
`dev/ftberlin/inst/sc3netmod.dll` (650,240 bytes) with FTSLOTWRAP.

## proven game-side vs static only
Game-side (Berlin, posted input / Frida): losing-order start now logs "slot +0x140 already wrapped ... calling through
it" + "forcetunnel: on"; road, rail, Avenue (real dialog, one question), 40-cell and 7-cell forced tunnels over trees
built; undo byte-identical; save / reload identical; stock load identical.
Static only: Big One 1024 (install-only change), round 1-3 cases (paths unchanged), rubble / pipes (not measured).

## blocked on
nothing

## files owned
- re/harness/src/sc3netmod_forcetunnel.c (worktree dev/ftberlin/wt): `ft_slot_ok` + install guard (FTSLOTWRAP)
- re/analysis/FORCE_TUNNEL.md: section 4 (round 12-09)
- re/tools/netmod/ftb_scan.py (NEW): per-cell occupant / height scan, flat-tree site finder
- MAIN verify/ftberlin/RESULTS.md (NEW), MAIN verify/ftberlin/owner_shots/*.jpg (not committed)
- MAIN re/sessions/STATUS_ftberlin.md (this file)

## game-harness need
none left (claim released, games closed).

## asks of other sessions
roadpanel2 / orchestrator: after a forced Avenue the tunnel cells keep the Road highlight colour until reload (pictures
e_avenue_after vs g_avenue_reloaded, also round 3 r3/t_pass_after). Only on multi-row drags (roadmenu row loop,
sc3resize_roadmenu.c), writer not found, not fixed here.
