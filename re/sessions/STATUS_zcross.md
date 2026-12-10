# STATUS zcross (round 2026-12-09 part 3)

## goal
Road / rail under the gate-towers and lamp-viaduct decorated bridges along the z axis on a 1024 map (pendtests case 4,
finding 3): 7 of 8 bridges not built, one built without a crossing. Find the cause with RVAs, fix it in the owning block.

## verdict + deciding RVA
Cause found 2026-12-09: NOT a 1024 / z-axis bug. The lab city ran out of money. Big One starts at $43,615; pendtests' plan
(`p_big.json`, 24 cases, x first) spent it on 16 bridges plus their $1,000 cross drags, so the z towers / lamps cases (17..24)
ran with $2,435 then $875:
- case 17 (bridge built, no crossing): the cross drag's cost 1000 > funds 875, the drag commit FUN_10014a23 refuses with no
  message: GetTotalFunds `call [eax+0x10]` at 0x10014b50, `cmp [ebp+0x14],eax / ja 0x10014b41` at 0x10014b5b -> return 0.
- cases 18..24 (bridge not built): stock price 0x3e82 x L = 1100 > funds 875: FUN_1000122a `cmp edi,eax / ja 0x1000150a`
  at 0x100014e1, no-funds message vt+0x140(0x2e0) at 0x10001515, returns "not built" (Frida probe: 0x1000150a hit, edx:eax
  0:875, edi 1100; 0x100014fc question not reached).
- why nothing showed: nb_drive's build job answers vt+0x140 itself and returns its own `asked` list; ub_lab keeps only
  `ret`, so the 0x2e0 never reached the results. The one 0x285 (645) per case is the previous case's column refusal,
  posted after that case's `asked` read.
- obelisks z passed because they ran first (cases 13..16, $1,305 each). Same z towers / lamps cases on a fresh Big One:
  8 of 8 pass (deck crossing, column refused), `verify/zcross/work/r_fresh_z.json`.
Repro of pendtests order on a fresh Big One: identical (17 no crossing, 18..24 not built), funds per case in
`verify/zcross/work/r_big_repro.json`.

## built
- `re/tools/netmod/ub_lab.py`: funds top-up per case (`--funds-floor`, default 250000, Deposit = budget vt+0x18), funds
  before / after in results and progress, the build's own `asked` list kept, "NOT built (no funds)" / `nofunds` verdicts.
- `re/analysis/FORCE_BRIDGE.md` section 4g.
- No mod source changed: the DLLs are main's.

## proven game-side vs static only
Game (all in `verify/zcross/RESULTS.md`): repro of pendtests' 24-case order with funds logged (identical failure);
the 8 z cases on a fresh Big One 8/8; all 24 with the fixed lab 24/24; Europolis 1024 along z (towers road + rail under,
lamp viaduct road under, over pipe lines with FBPIPEMOVE): crossings written; small map 9/9; real Road tool: forced towers
bridge along z and a drag under it on Big One (crossing 34360); the lab's no-funds verdict. Frida probe on FUN_1000122a
0x1000150a. Static: the funds tests' RVAs (disassembly of the GOG 2.0.949 SIMNTWRK.DLL).
Not re-run (no mod change): the full underbridge2 lab, FBWATER, undo, save / reload, stock-game load.

## blocked on
nothing

## files owned
- `dev\zcross\wt`: `re/tools/netmod/ub_lab.py` (changed), `re/analysis/FORCE_BRIDGE.md` (changed)
- MAIN: `verify/zcross/RESULTS.md` (new), `re/sessions/STATUS_zcross.md` (new)
- local only, do not commit: `verify/zcross/work/` (scripts carry absolute paths), `verify/zcross/owner_shots/`

## game-harness need
none left: my games are stopped, no sc3probe build or injection, no BMP dumps left. My tree carries main's packs plus
underpass 0.4.0 and `bridgeprice.ini` installed by hand (netpack ledger copied from `stage\src`): not a release stage.

## asks of other sessions
- Orchestrator: pendtests case 4 can be closed as a lab artefact (money), see RESULTS. Two findings left open: the red
  Road tool preview across a deck on non-planar ground (needs grading in the drag compute, wpreview's area this round),
  and the approach rect minimum reading 255 on 1024 maps (uncertain, nothing refused by it).
