# STATUS forcebridge (round 2026-12-06) - DONE, merge-ready

Orchestrator: "SC3 round 12-06: build tools, styles, main menu". Workspace dev\forcebridge\{wt,tree,inst}, branch
child/forcebridge. Results: verify/forcebridge/RESULTS.md (pictures in verify/forcebridge/owner_shots/, 8 JPEG, not
committed). Notes: re/analysis/FORCE_BRIDGE.md.

## goal
Force-bridge mode (`sc3_force_span_get() == 2`, env `SC3NETMOD_FORCESPAN=2`, temporary key F10): the dragged span
becomes a bridge over land as well as water. Own file `sc3netmod_forcebridge.c`.

## verdict + deciding RVA
Works for road and rail: flat land, dry valley, land + water span, a gap in a populated city (trips use it: 26 game
months, bridge cells hold the same traffic density as the road either side). Save / load with and without mods: 0
differences. Removal collapses the whole bridge as stock.

Stock rule (SIMNTWRK): drag commit FUN_10014a23 -> manager vt+0x144 = FUN_1000122a; span = first IsWater run (call
0x100012eb), occupant check 0x10001302, deck surface = lowest vertex (0x10001368 / 0x100013b9), record by axis + minLen,
cost 0x3e82 x (run+1), question 0x28b, approach road vt+0x150 = FUN_100077e7 (first test terrain vt+0x104), refusal
0x285, lowering loop 0x10001dbb / 0x10001df4. Force mode answers those reads for the span (drag minus 4 cells per end)
with deck surface = lower end - 2 (measured: surface = ground fails in FUN_100077e7).

## built
`sc3netmod_forcebridge.c`: slot +0x144 wrap with pre-checks (straight, >= 9 cells, span free of non-tree occupants,
not a ridge; every refusal before any terraform or charge, stock dialog 0x285, reason in the log), water test, occupant
check, four altitude reads. F10 toggles 0/2. Multiplayer session: ignored (stock drags). Export
`sc3_force_bridge_blocked(int net)` for the road panel (texts in all 7 tables, `sc3lang.py check` 0 missing).
Off: `SC3NETMOD_FORCEBRIDGE=0` (env or sc3mods.ini [env]); `SC3NETMOD_FORCEBRIDGE_KEYS=0` drops F10;
`SC3NETMOD_FBRAISE=n` deck offset (default -2).

## proven game-side vs static only
Game: everything in RESULTS.md (A1..A7, S1, S2, T1, R1, E1). Static only: why the stock approach needs the 2-unit step
(measured outcome, terrain vt+0x104 body not read); column positions per bridge family (section 4 of the notes).

## owner calls
- ANSWERED 2026-12-06: under a forced land bridge only networks may sit, never on a column cell; zones and buildings
  no. Built: the span must be free of buildings and networks (trees are cleared as a road clears them). Networks under
  the deck are NOT built: blocker measured (one surface occupant per cell, every bridge piece Protected, no crossing
  entry; a road dragged under stops on both sides), options A..D costed in FORCE_BRIDGE.md section 4.
- Open (default built): a drag shorter than 9 cells or not straight in force mode builds the stock road.
- Open (default built): the drag is the whole bridge, ramps included (4 approach cells each end inside the drag).
- Open (default built): the player sees the stock bridge refusal dialog; the specific reason is only in sc3netmod.log
  (custom dialog text = the forcetunnel dialog-text override could be shared).
- Open (default built): a ridge is refused (tunnel territory), not cut.

## blocked on
(nothing)

## files owned (worktree dev\forcebridge\wt; new harness sources are ignored by `/re/*`: `git add -f` as the others)
- re/harness/src/sc3netmod_forcebridge.c (new)
- re/harness/src/sc3netmod_forcespan.c (new, byte-identical to forcetunnel's copy, owner forcetunnel)
- re/harness/src/sc3netmod.c (3 lines: include, install call, stats call)
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (3 keys forcebridge.*)
- re/analysis/FORCE_BRIDGE.md (new)
- re/tools/netmod/fb_probe.py, fb_drive.py, fb_terrain.py (new test tools)
In MAIN: verify/forcebridge/RESULTS.md, re/sessions/STATUS_forcebridge.md. Not to commit: verify/forcebridge/*.png,
*.jsonl, owner_shots/.

## game-harness need
None left running. Harness claim released. Test cities in dev\forcebridge\tree\Cities (fb_*.sc3).

## asks of other sessions
- roadmenu: `sc3_force_bridge_blocked(int net)` exported; enable "Force bridge" on road + rail, highway gets a reason.
- Needs owner: a Windows Firewall prompt for dev\forcebridge\tree\Apps\SC3U.exe is open over the game window (real
  mouse only).
