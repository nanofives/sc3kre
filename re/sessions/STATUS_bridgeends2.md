# STATUS bridgeends2 (round 2026-12-10, items 5 and 7): avenue / boulevard bridge ends and deck lanes

Owner 2026-12-10: item 5 "entrance of 2 road bridge is not following avenue style" (owner_05), item 7 "also the third
lane and the median is not well-positioned" (owner_07). Workspace `dev\bridgeends2\{wt,tree,inst}`, branch
child/bridgeends2 from main 4539d678. Extra: `dev\bridgeends2\src` = hard-linked copy of stage\src with the rebuilt
packages installed; `tree\mods\netmod` = hard-linked copy of `src\mods\netmod` (the tree's own kept as
`tree\mods\netmod_release`). Results: `verify/bridgeends2/RESULTS.md`. Pictures: `verify/bridgeends2/owner_shots/`
(local, never committed).

## goal
A short avenue / boulevard dragged straight onto a bridge from open ground (dead ends on both sides): the land cells
draw as avenue / boulevard with their end caps, and the deck / ramps carry the lanes and median in the right rows.

## verdict
Done. Causes (measured in game, cells read with nb_drive):
- such a drag's land part is FORCEBRIDGE's 4 approach cells: U-turn / cap, slope, slope, ramp, with no flat row;
- avenue: AVB refused both ends ("the row 3 in (11203 / 11203) is not a straight half"), so ABT had no transition piece;
- boulevard: BVB trimmed the slope columns, the run kept 1 column < BV_MIN_COLS, BV dropped it silently;
- deck: spbridge_art MEDIAN_D 0.045 put the median lines at 0.455 / 0.545, third lane 0.615 wide (land 0.32).
Fixes: AVBSHORT (avl.c), BVBSHORT (bv.c, 1..3 columns), ABT short ends + ABT plans over AVL's re-run boxes (abt.c /
avl.c), MEDIAN_D 0.30 (bridge_onepiece 0.4.0, avenue_bridge 0.4.1, every derived package's mask-3 forms rebuilt).
Real one-way conversion, not a look-only twin (AVP's look over two-way lanes was turned off by the owner on 11-09).

## built
- sc3netmod.dll 701,952 bytes (`sc3dev build bridgeends2 -Mods sc3netmod`, 0 errors).
- Art: bridge_onepiece 515 files (46 mask-3 folders), avenue_bridge 56 files (5 folders), 4 bridge_deco_* (4..6 folders
  each), 6 bridge_mat_*, bridge_viaduct: only mask-3 folders changed, everything else byte-identical (sha256). List and
  locations: RESULTS "Rebuilt art".

## proven game-side vs static only
Game-side: owner_05 / owner_07 cases rebuilt before / after along x (statues bridge), the same along z (avenue and
boulevard), an avenue on a towers bridge (span 14), 4 views, zoom 3 / 4; save / reload of the full map 0 differences
(1,433 cells); stock game load (no variant ids, bridges stock); off switches give back exactly the 78 short-end cells;
regular lab load counters identical to main; a 12-08 save with 121 old mask-3 cells loads (856 restored) and draws the
new median; land avenues of 17 / 3 / 2 cells unchanged.
Static only: sc3undo of a short end (undotrace's area), 1024 map, multiplayer, plain / arch / long / suspension families
in game (offline sheet + cross-sections only).

## blocked on
none

## files owned (worktree dev\bridgeends2\wt)
- `re/harness/src/sc3netmod_avl.c` (AVBSHORT: avbs_uturn + block above avl_end, one block in avl_end's AVB branch, one
  line in avb_mark, one stats line; avl_pass: ABT box = edit box + re-run boxes)
- `re/harness/src/sc3netmod_bv.c` (BVBSHORT: bvbs_enabled / bvbs_capped before bvb_end, a load-rule clause in bvb_end,
  bvbs_case before bv_run1, 4 hooks in bv_run1, one log string in bv_decide_part)
- `re/harness/src/sc3netmod_abt.c` (abt_short_on / abt_short_end / abt_udir, abt_trans and abt_plan)
- `re/tools/netmod/spbridge_art.py` (MEDIAN_D 0.30, VERSION 0.4.0, description)
- `re/tools/netmod/approach_art.py` (VERSION 0.4.1, description note)
- `re/tools/netmod/examples/bridge_onepiece/manifest.json` (0.4.0, author, description)
- `re/tools/netmod/examples/avenue_bridge/manifest.json` (0.4.1, author, description)
- `re/analysis/BRIDGE_TYPES.md` (5.1b mask 3 text, new 5.1d)
- MAIN: `re/sessions/STATUS_bridgeends2.md`, `verify/bridgeends2/RESULTS.md`
- Art (gitignored, only copies): `dev/bridgeends2/wt/re/tools/netmod/examples/{bridge_onepiece,avenue_bridge,
  bridge_deco_*,bridge_mat_*,bridge_viaduct}/art/`; installed in `dev/bridgeends2/src/mods/netmod/packs/`.
No new files to commit (sc3netmod_abt.c already exists on main).

## game-harness need
none (claim released, no game of mine running)

## asks of other sessions
- undotrace: told which files I edit; no overlap reported (they edit sc3undo.c).
- avjunc / diagpanel: told the functions I edit in avl.c / bv.c; neither edits them.
- underbridge3: not touching forcebridge.c or SPB's run walk / g_spb_xdeck.

## owner calls
RESULTS "Owner calls" 1..5: deck median plain asphalt vs hatched; 2nd / 3rd lane divider solid 0.16 vs land dashed 0.12;
old saves convert their short ends only after a nearby road edit; bump derived package versions; no merge / split on
short ends (car sprites change lane at the ramp).
