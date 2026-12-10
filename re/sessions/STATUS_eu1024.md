# STATUS eu1024 (round 2026-12-09 part 2): DONE, merge-ready

## goal
Europolis 1024: most forced bridges were refused because the approaches need ground moved over water pipes. Make them
build where a player expects, keep the water network working (coverage before / after), refuse only when nothing works,
with a clear reason. Own block with an off switch.

## verdict + deciding RVA
Cause: three stock tests refuse an approach vertex move over a pipe or subway piece (only when the height changes):
validate 0x1000986f (lookups 0x100099ce / 0x10009a58), place 0x10009613 (0x1000970e) and the approach road FUN_100077e7
(0x100079b3 / 0x10007a12, which also grades the vertex line beside the road). Europolis 1024 has 96 pipe lines along z and
diagonal subways; a drag along z on or beside a pipe line has it under the whole approach.
Rule (FBPIPEMOVE, `SC3NETMOD_FBPIPEMOVE=0` off): the pipes stay. During a forced run those 5 lookups read an unprotected
pipe / subway piece as absent and record it. Built: every recorded piece whose ground moved is re-seated at the new height
(a new occupant of the same piece; every cell and join kept), the pipe tool's commit swaps in slope pieces where the ground
is planar (FBPIPESLOPE, `SC3NETMOD_FBPIPESLOPE=0` off), $5 per pipe cell / $150 per subway cell is charged. Refused builds
put the ground back, the pipes never moved. New refusal `forcebridge.r_pipefunds` (no money for the move).

## built
`dev\eu1024\inst\sc3netmod.dll` from the worktree (final source built clean, no warnings).

## proven game-side vs static only
Game-side (verify/eu1024/RESULTS.md):
- 6 drags refused with the block off build with it on (road and rail, both axes, 2 with the pipe under the whole
  approach), plus 2 real Road tool drags (pipes; a subway); pipe / subway cells identical at every site.
- Water: pipe mask (water layer +0x70, 110,112 cells) identical before / after and against the control after 13 months;
  watered buildings (+0x6c) unchanged within 12 cells of the sites, changes elsewhere at the no-build drift level.
- Undo / redo byte-identical for a pipe site and a subway site (real Road tool, sc3undo test saves).
- 256 Europolis save with two such bridges loads in the stock game with the same pipe pieces.
- Regression (Roadless, A/B block off): FBWATER, forced bridge on land, road under a deck, road across a pier: identical.
Static only: the multiplayer claim (decisions use cells, terrain and funds only).

## blocked on
nothing

## files owned
Worktree `dev\eu1024\wt` (branch child/eu1024, not committed):
- `re/harness/src/sc3netmod_forcebridge.c`: FBPIPEMOVE / FBPIPESLOPE block (fbpm_*), 5 lookup patches in
  forcebridge_install, calls in fb_approach_check / fb_prepare, fb_forced wrapper around fb_forced_core, FB_R_PIPEFUNDS
- `re/harness/lang/{de,en,es,fr,it,nl,sv}.txt`: `forcebridge.r_pipefunds` (sc3lang check 0 missing)
- `re/analysis/FORCE_BRIDGE.md`: section 4f, multiplayer line
MAIN (new files): `verify/eu1024/RESULTS.md`, `re/sessions/STATUS_eu1024.md`, `verify/eu1024/owner_shots/*.jpg` (local only)

## game-harness need
none left (all my games closed; test city copies deleted from dev\eu1024\tree\Cities).

## asks of other sessions
mpforce: agreed, no collision. They change only the sc3mp_running() gates in forcebridge.c; this block is inside
fb_prepare / fb_forced and decides from cells, terrain and funds, so their replay carries it. A merge of both touches
nearby lines in fb_prepare (their gate at the top, my call after the FBPIPES check).
