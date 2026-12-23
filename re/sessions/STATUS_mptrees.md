# STATUS mptrees (2026-12-22)

## goal
Next release in one build: slow start fix, water colours, ROADOVER fix. (The pipe fix shipped as sc3mods-2026-12-22.)

## state
Workspace `dev/mpnext/{wt,tree,inst}`, branch child/mpnext from main dfa3f132, uncommitted. Built and in the full run
`dev/mpnext/work/f1.log` (script `work/full.sh`, hashes `work/f1.before` / `.after`).
- slowstart.patch and the watersel diff applied. New files hidden by .gitignore, need `git add -f`:
  `re/harness/src/sc3resize_watersel.c`, `re/harness/src/sc3resize_armwait.c`, `re/tools/sc3mp/mpwater_test.py`. Also new: `re/tools/ws_lab.py`.
- Changed DLLs: sc3resize.dll, sc3mp.dll. Changed text: the 7 files of `sc3lang`. sc3netmod.dll = the released bytes.
- ROADOVER: hook under every wrapper, buildings go when the build is certain (`re/analysis/ROADOVER.md` 2b in the worktree).
- Language button: no "Idioma: " while a pick is pending, French suffix "(redemarrage)". Fits in all 7 (`work/langs/sheet.png`).
- Driver: waits follow the files the game opens, tests `ro` and `romp`.

## results
- f1 (one run, final DLLs, hashes same before and after): 346 of 349 in the main driver, water back-to-Original check failed too.
  Three test faults, fixed and rechecked (water mask 0 of 154433 on f1's pictures, tunnel Yes button s9 21 of 21; tree check
  not rerun yet). Start W: the test city was missing. No all-green run yet.
- DLLs tested: sc3resize 0200ee7f42237aa5e7f056a247c6bc81df0be4dd4a007ed923c6915d65571ead, sc3mp
  ea55882beb076d719eca6a777ad5974373cc3c31c22a6fb74835485c189b3467, sc3netmod 8eb9f4f7... (released).

## open
- **Start freeze: closed**, a test city missing from the workspace (`verify/mptrees/RESULTS.md`, last section). r14 stays unexplained.
- **Run f2: all checks passed**, `water` in a rerun (f2w). Ready for review and release by the parent.
- ROADOVER: the three cautious behaviours stay as built unless the owner says otherwise. New files too: `re/tools/minidump.py`.
- SIMSPR 0x1001CB5C loading crash: seen once (r18). sc3perf.c 60 s waits: not changed.

## older workspaces (keep until released)
`dev/mptrees_pipe` (released pipe build), `dev/mptrees` (slow start work, patches in `work/`).
Nothing committed, pushed or released.
