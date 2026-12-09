# STATUS berlint (round 2026-12-09, item 7: "intersección T pequeña incompleta" in Berlin)

Workspace `dev\berlint\{wt,tree,inst}` + `dev\berlint\src` (hard-linked copy of `stage\src` with `highway_fork`
installed; the tree's `mods\netmod` is a link copy of it, the base's own folder kept as `tree\mods\netmod_release`).
Branch child/berlint from main 92e108a3. Results: `verify/berlint/RESULTS.md`.

## goal
The owner's picture: two yellow / black hazard cells in a highway junction in Berlin. Find it, find why, fix it so it
draws and routes as a complete T, count the same pattern in the shipped cities.

## verdict: DONE (merge-ready)
- Place: Berlin, 15149 cells (215,89) / (215,90) (view 1, zoom 4 matches the owner's picture).
- Cause: stock piece 15149 "Highway Construction" saved in the shipped city. Offline retiler: no HWAY Simple /
  Complex rule matches (all 8 neighbours highway), `HWAY_GRND_final.txt` #15 (line 62, selector 0xf) writes 15149;
  agrees with the save. 15149 has no prop 310: stock routes 3 of 6 movements, 0 trips used the cells in 12 months.
- Same shape: 10 junctions (Berlin 5, Frankfurt 2, Moscow 3) = 20 of the 46 stock 15149 cells.
- Fix: block HWFORK (load pass + highway retiles, `SC3NETMOD_HWFORK=0`) + package `highway_fork` (ids 33800..33809,
  twins 33850..33859, curve shapes 33860..33877). Saved as the stock cells.

## built
`sc3netmod.dll` from the worktree (`sc3dev build berlint -Mods sc3netmod`), package installed into `dev\berlint\src`.

## proven game-side vs static only
- Game: all 10 junctions built on load (log lines in `verify/berlint/data/hwfork_log_lines.txt`), look in 4 views at
  the owner's zoom, router trips through the former 15149 cells 0 -> 257 in 12 months, cars on the cells, save +
  reload (kept=5), mod save loaded without mods = stock hazard, mod saves identical to the shipped files in all 10
  junction windows.
- Static only: an edit next to a built junction (keep / revert), 1024 map, multiplayer session.

## blocked on
nothing

## files owned (worktree `dev\berlint\wt`; NEW = new file, F = needs `git add -f` under the deny-by-default ignore)
- `re/harness/src/sc3netmod_hwfork.c` NEW, F
- `re/harness/src/sc3netmod.c` (1 add-only line after the hwsc include)
- `re/harness/src/sc3netmod_rbt.c` (6 add-only lines next to hwsc's: 3 prototypes, `hwfk ` parse, run, stats)
- `re/tools/netmod/hwfork_build.py` NEW
- `re/tools/netmod/examples/highway_fork/manifest.json` NEW
- `re/tools/netmod/examples/highway_fork/README.md` NEW, F
- `re/tools/netmod/examples/highway_fork/hwfk_33800.lanes.json` .. `hwfk_33809.lanes.json` NEW, F (10 files)
- art `re/tools/netmod/examples/highway_fork/art/` (gitignored, 1.7 MB, rebuilt by `hwfork_build.py art`; also in
  `dev\berlint\src\mods\netmod\packs\highway_fork`)
- MAIN: `re/sessions/STATUS_berlint.md` NEW, `verify/berlint/RESULTS.md` NEW, `verify/berlint/data/*` NEW
  (`forkt_match.py`, `forkt_route_check.py` + `.txt`, `trip_groups.json`, `trips_hwfork_on_12months.json`,
  `trips_hwfork_off_12months.json`, `hwfork_log_lines.txt`). `verify/berlint/owner_shots/` local only.

## for the orchestrator
- The grant record says `highway_yt`: the package is named `highway_fork`, the block HWFORK
  (`SC3NETMOD_HWFORK=0`), because `SC3NETMOD_HWYT` and the `hwyt` table line already belong to hwcore's proof rule.
- To ship: install `highway_fork` into `stage\src` (with its art) next to the other highway packages.
- Seen once in a Frankfurt launch: `### forcetunnel: manager vtable 0x1002c7bc does not hold the shipped +0x138 /
  +0x140 - FORCETUNNEL OFF` (not in the Berlin launch before it). ftberlin's area, not touched by this stream.

## game-harness need
None left. My games are stopped, harness claim released.

## asks of other sessions
none (siblings told about the add-only lines in sc3netmod.c / sc3netmod_rbt.c)
