# STATUS mptrees (2026-12-22)

## goal
Two-game loopback session testing TREEMIX and forced bridges over water pipes (FBPIPEMOVE). Fix what fails.

## verdict
- **Pipe fix: ready, 230 of 230 checks in one run (p1) on the pipe-only build.** One DLL ships: `dev/mptrees_pipe/inst/sc3netmod.dll`,
  SHA-256 8eb9f4f7a0d8e8984c61b84fd106caa79fc133e571e09ffc91e5159f5f618705 (main 963bbd68 + sc3netmod_forcebridge.c).
- **Slow start fix: separate, later release** (Mariano, 2026-12-22). Every slow start case passed, but no run of that build is all
  green yet (r19 256/258, r22 253/254, r23 255/258: test faults and an overloaded PC).
Detail: `verify/mptrees/RESULTS.md`.

## open
- Slow start release: put the closing and held-file cases on the progress wait, then one all-green run. Fix ROADOVER with it
  (`ro_install` must chain slot +0xf0 as ROADMENU does; today it never installs with the full mod set).
- SIMSPR 0x1001CB5C loading crash: seen once (r18), trigger unknown.
- Main menu start of r14 (city not up after 300 s): log not kept. May have been a slow start. Not seen again.
- sc3perf.c waits 60 s for SIMNTWRK / SIMGEOM: not changed.

## files owned
- `dev/mptrees_pipe/{wt,tree,inst}` (branch child/mptrees_pipe, uncommitted): the pipe-only build.
- `dev/mptrees/{wt,tree,inst}` (branch child/mptrees, uncommitted): both fixes, driver, fb_probe.py.
- `dev/mptrees/work`: `pipefix.patch`, `treedump_test_only.patch`, `slowstart/slowstart.patch` (each applies to main 963bbd68).
- MAIN: `verify/mptrees/RESULTS.md`, this file, `verify/mptrees/owner_shots/` (local only).
Nothing committed, pushed or released. No game or driver running.
