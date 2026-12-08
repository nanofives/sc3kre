# STATUS lowbank: Force bridge across water at low banks

Child stream "lowbank" (blocks release sc3mods-2026-12-08, owner: "fix before"). Workspace `dev\lowbank\{wt,tree,inst}`,
branch child/lowbank from main 863b205d. Results: `verify/lowbank/RESULTS.md` (local pictures in
`verify/lowbank/owner_shots/`, 11 JPEGs).

## goal
With Force bridge on, a drag across water where the stock game offers no bridge builds a bridge wherever a forced land
bridge of that length would build; avenue / boulevard rows together or not at all; refusals keep a reason.

## verdict
Done. Cause: the stock drag compute `FUN_1000488d` paints the cells red before any builder runs (4 land cells needed
inside the drag on each side of the water; sloped shore cells whose fall line crosses the drag; one water run), and
`FUN_10014a23` builds only valid cells, so FORCEBRIDGE (which wraps the builder, manager vt+0x144) never ran. Second,
fb_prepare called a low bank a ridge and put the deck under the water. Third (found while testing), a boulevard's later
row was refused by the approach road `FUN_100077e7` (shared vertex next to the earlier row's Protected ramp).
Fix = FBWATER block (`SC3NETMOD_FBWATER=0` off): compute detour, deck rule clears the water, rows' approach ends
levelled before row 1.

## built
`dev/lowbank/inst/sc3netmod.dll` from the worktree (649,728 bytes). Other DLLs: as `sc3dev new` built them (main).

## proven game-side vs static only
Game-side: 3 low-bank sites + 1 bank-to-bank (x and z, plain / arch / suspension / long bands), rail, avenue 2 of 2,
boulevard 3 of 3 (2 of 3 before part c), Big One 1024 bridge + forced tunnel, stock bridge force off, forced land
bridge, undo byte-identical, save / reload 0 differences (289 records), stock-game load, refusal dialogs.
Static only: two water runs in one drag; Europolis 1024 (no water there, so unchanged); multiplayer (from the code).

## blocked on
Nothing.

## files owned
Worktree (uncommitted):
- re/harness/src/sc3netmod_forcebridge.c
- re/harness/src/sc3netmod_forcerows.c
- re/analysis/FORCE_BRIDGE.md (section 4d)
- re/tools/netmod/lb_probe.py (NEW)
MAIN:
- re/sessions/STATUS_lowbank.md (NEW, this file)
- verify/lowbank/RESULTS.md (NEW)
- verify/lowbank/work/case.sh, undo.sh, boxes.txt (NEW)
- local only: verify/lowbank/owner_shots/, verify/lowbank/work/{shots,st,undo_U1,undo_U2,lb_saved.sc3}

## game-harness need
None left. Claim released, no game running.

## asks of other sessions
Release child: the release needs sc3netmod.dll rebuilt from this branch after the merge (no package or text change).
