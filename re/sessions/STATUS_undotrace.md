# STATUS undotrace (round 2026-12-10, items 6 and 7 trace)

## goal
Owner: "undo leave traces of bridges on the ground" / "same with 3 road". Undo (Ctrl+Z / undo button) of an Avenue or
Boulevard bridge (over water, forced on land, Puente chooser, decorated looks) must restore every cell exactly: save before
the drag == save after undo, redo == build. Single player and session undo.

## verdict + deciding RVA
CAUSE FOUND (2026-12-10, reproduced in Berlin, forced Avenue bridge on wooded flat ground, statues look): the city data is
exact after Undo (saves byte-identical), the leftovers are TREES drawn with the image of the raised ground. Trees are sprites
with flag 0x40 (they draw the ground under them into their own image at insert, SIMSPR 0x10019899
sc3_spr_draw_terrain_under); the cell map keeps that image's offset / height in the cell record (+4 / +6, SIMSPR Insert
0x10007b4d from sprite vt+0x14). The bridge build raised or lowered the corners at both ends and then cleared the trees there;
the reversed replay puts the trees back first, on the still-changed ground, and restores the corners after them. Those trees
(and trees the build never touched that stand on a changed corner) keep the old ground's image: thin slivers at the bridge
ends, gone after a zoom or rotation (a full rebuild), not after InvalidateEntireScreen / UpdateCitySurfaceAll. Measured: 11 of 11
stale cell records held trees (SIMGEOM 0x10029bcc); after the fix 0 of 275 records differ from a rebuild.
Also: the replay wrote vertices one by one with the DirtBag notifier on, the stock edit (SIMDIRT LevelTerrain 0x1000c5d0)
writes them with it off and refreshes once (0x10007010 hillshade, FUN_10006370 cell pass). Mirrored too (TERRAINBATCH), but
the re-seat is what clears the slivers.
FIX (sc3undo.c, block TERRAINBATCH / RESEAT in j_apply, off SC3UNDO_TERRAINBATCH=0): terrain ops of an Undo / Redo inside the
LevelTerrain bracket, then every surface occupant on a cell around a restored vertex whose sprite bakes the ground in (flag
0x40: trees, ground-under pieces) re-seated once through the view's own RemoveAndInsertCellAlignedSprites (sprite manager vt+0x54, SIMSPR 0x10019830). Nothing in the city changes.
Not the cause (tested): stale back buffer, missed dirty rect, orphan cell / dynamic sprites, retiles or mod passes writing during
the replay (side-write log: none), pieces left in the data (byte-identical saves in every run). underbridge3's rail leftovers
were ft_r2 aim-miss stubs (entries 1-3) before the undone entry 4, not an undo bug.

## built
`dev/undotrace/inst/sc3undo.dll` from `dev/undotrace/wt` (main 9f40919e, fast-forwarded, no commit) + the sc3undo.c change; all
other mods rebuilt from the same main.

## proven game-side vs static only
Game-side (verify/undotrace/RESULTS.md, 13 cases): Berlin forced Avenue and Boulevard bridges through forest, original
replay = slivers at both ends, fixed = clean (19 / 29 trees re-seated), saves byte-identical before / after Undo and build /
Redo in every run; stock bulldozer on the same bridge = no slivers; raise / lower / level terrain and a road over the slope
through the forest, undo of 1..4 entries = every step byte-identical, pictures clean; Roadless Paradise regression (palm
forest, flat land, real Puente window, minimap Undo button, fast Undo) clean.
Static: session undo (sc3undo_mp_undo line 1727 replays through the same j_apply line 1763); not run in a two-game session.
The re-seat writes no city data (byte-identical saves), so lockstep state is not touched.
Open, not reported by the owner: Redo of a decorated bridge differs from the build picture by 10..140 px of railing / lamp
bits at the ramps, the same with the fix off (r_av_off 112 px); a zoom or rotation clears it.

## blocked on
nothing

## files owned
- re/harness/src/sc3undo.c (changed, tracked; LF kept; 186 added / 3 changed lines)
- verify/undotrace/RESULTS.md (new)
- re/sessions/STATUS_undotrace.md (new)
Local only, not for the repo: verify/undotrace/work/ (saves, raw dumps, about 200 MB), verify/undotrace/owner_shots/ (JPEG).

## game-harness need
None left. My game is closed. I never took the harness claim (diagpanel held it; I worked only in dev/undotrace).

## asks of other sessions
None. bridgeends2 and underbridge3 informed; no shared file touched (spbridge / abt / forcebridge unchanged).
