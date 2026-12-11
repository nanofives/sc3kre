# STATUS owload (round 2026-12-11, owner call "Convert at load") - DONE, merge-ready

Workspace `dev\owload\{wt,tree,inst}` plus `src` (hard-linked copy of stage\src with bridge_onepiece 0.5.0,
avenue_bridge 0.5.0 and the 4 bridge_deco_* 0.2.0 swapped in by one merge, `verify/owload/work/swap_packs.py`; its Apps
holds the patched exe + loader as own files) and `work` (scripts, logs, shots). Branch child/owload from main b05b14f8.
Results: `verify/owload/RESULTS.md`; pictures `verify/owload/owner_shots/` (local).

## Goal

Existing cities' bridges that qualify for the one-way forms (OWDECK) switch when the city loads. `SC3NETMOD_OWLOAD=0`
= today's rule (convert on the next nearby edit).

## Verdict

At load, AVB (`avb_ow`) and BVB (`bvb_ow`) ask OWDECK's edit rule for a bridge end the load rule accepted in merge mode;
SPB then writes the one-way forms as on an edit. Marks are cleared at each city load (`owload_begin` in `rb_load_pass`).
Bands the load rule refuses stay refused.

## Built

- sc3netmod.dll 728,576 bytes (`sc3dev build owload -Mods sc3netmod`, 0 errors).

## Proven game-side vs static only

Game (bvdeck's lab + roadmenu's town): old save ON vs OFF 381 cells differ, all in the 8 qualifying bridges; OFF load =
bvdeck's load (0 differ); the load gives the same pieces as bvdeck's edits on all 313 cells they converted; reload of the
one-way save 0 differ; old save loaded twice 0 differ; OFF game on the one-way save 0 differ; stock game 0 ids >= 20000;
crossing under a deck: bridge identical ON / OFF; two processes with different history 0 differ; town cars 78% / 22% in
the two eastbound lanes without any edit.
Static: real multiplayer session (same load pass on every PC, argued in RESULTS), 1024 map, sc3undo, boulevard traffic.
No lab pictures (camera call did not move the main view in this tree), town pictures only.

## Blocked on

nothing

## Files owned (worktree dev\owload\wt, uncommitted)

- re/harness/src/sc3netmod_avl.c, sc3netmod_bv.c, sc3netmod_rbt.c, sc3netmod_spbridge.c

In MAIN (new): `verify/owload/RESULTS.md`, `verify/owload/work/*` (dumps, diffs, tracks, scripts),
`re/sessions/STATUS_owload.md`. `verify/owload/owner_shots/` stays local.

## Game-harness need

None left (claim released).

## Asks of other sessions

- Orchestrator: the release needs bridge_onepiece 0.5.0 / avenue_bridge 0.5.0 installed in stage\src (bvdeck's art),
  or OWB and so OWLOAD stay off (no one-way forms in the tables). `dev\owload\src` holds a working install made by one
  merge if useful as a reference; delete it with the workspace.
