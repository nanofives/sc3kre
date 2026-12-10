# eu1024: forced bridges refused on Europolis 1024 (round 2026-12-09 part 2)

Release known issue (verify/mods_release_1208/NOTES.md): "On Europolis 1024 most forced bridges are refused: the map has
a water pipe line every 10 to 12 cells, and the game does not reshape the ground over a pipe at a bridge approach".
Workspace `dev\eu1024` (branch child/eu1024 from main 743a9fba). Windowed game, posted input and Frida game-thread jobs
only, one game at a time, every PID mine. Analysis: `re/analysis/FORCE_BRIDGE.md` 4f.

## 1. Rule

**The pipes stay where they are and keep working; the ground of the approach may move over them.**

- During a forced run of the stock builder, the five stock lookups that refuse an approach vertex move over a pipe or
  subway piece (validate 0x1000986f at 0x100099ce / 0x10009a58, place 0x10009613 at 0x1000970e, approach road
  FUN_100077e7 at 0x100079b3 / 0x10007a12) answer "none" for a pipe or subway piece that is not Protected for its own
  network, and the cell is recorded. Buildings and other occupants keep the stock rule.
- Bridge refused or declined: the ground goes back (round 2 snapshot), nothing else changed.
- Bridge built: each recorded piece stays (same id, same joins). A piece whose ground moved is re-seated at the new height
  as a new occupant of the same piece, and the pipe tool's own commit then swaps in the stock slope pieces where the new
  ground is a plane. The move costs the pipe tool's price: $5 per pipe cell, $150 per subway cell whose ground moved.
- Refused before anything is done: not enough money for that (`forcebridge.r_pipefunds`, new key, 7 tables),
  a Protected pipe / subway piece or more than 128 such cells (`r_pipes`), any other occupant beside an approach (`r_beside`
  or the stock refusal, as before).
- Off: `SC3NETMOD_FBPIPEMOVE=0` (round 3: refused). Slope pieces off: `SC3NETMOD_FBPIPESLOPE=0` (flat pieces re-seated).

Tried and dropped, measured:

| attempt | result |
|---|---|
| lift the pipe (the bulldozer's own call, free) and lay it again with the pipe commit | the commit lays nothing on a cell with one raised corner (the pipe tool refuses those): (493,460) and (493,462) were left empty, the water line cut |
| move the old pipe object to the new height | undo then kept the new height: 2 records 75 -> 76 in the save after undo |
| the pipe commit over cells with one raised corner | it removes the piece: (493,460) / (493,462) gone. Now only planar cells are committed, and every held piece the commit removes anyway is put back (10 such pieces at sites A, E, F) |

Why not "move the ramp instead": on Europolis 1024 the pipe lines run along z (96 lines across z 600..603, a whole-map
scan of the pipe layer), so a drag along z on or beside one has the pipe under its whole approach (sites C, D). No ramp
position or deck height leaves those vertices where they are.

## 2. Sites, before / after

Europolis 1024, fresh copy of the release save, drags through manager slot +0xf0 (every mod wrapper runs) with Force
bridge on. Before = the same save and drags with `SC3NETMOD_FBPIPEMOVE=0`.

| site | net, axis | drag | what is under the approach | block off (before) | block on (after) | paid | pipe cells kept |
|---|---|---|---|---|---|---|---|
| A | road, x | (492..504, z 461) | pipe lines across at x 493 and 503 | refused, vertex (494,461) `r_pipes` | built, obelisk stone bridge | $610 (bridge $450, road $130, pipes $30) | yes |
| B | rail, z | (x 461, 492..504) | none under a moving vertex | built | built | $580 | yes |
| C | road, z | (x 306, 492..504) | pipe under the whole road | refused, vertex (306,494) | built | $620 (pipes $40) | yes, 6 re-seated, 8 slope pieces |
| D | rail, z | (x 562, 492..504) | pipe under the whole line | refused, vertex (562,494) | built, rail viaduct | $620 (pipes $40) | yes |
| E | road, x | (371..383, z 263) | pipe across at x 374 | refused, vertex (374,263) | built | $595 (pipes $15) | yes |
| F | rail, x | (492..504, z 717) | pipes across at x 493, 503 | refused, vertex (494,717) | built | $610 (pipes $30) | yes |
| G | road, z | (x 504, 370..382) | pipe beside the road (x 505) | refused, vertex (504,372) | built | $625 (pipes $45) | yes |
| I2 | road, z, **real Road tool** | (x 717, 748..760) | a subway laid across the approach (715..719, z 750) | not run | built, 3 subway cells $450 | | subway cells kept |
| L2 | road, x, **real Road tool** | (236..248, z 205) | pipes across at x 237, 247 | not run | built, 6 pipe cells $30 | | yes |

"Pipe cells kept": the set of pipe and subway cells in the box around the drag is the same before and after (Frida read
of the pipe / subway layers, `sites_*.json`). B never met a pipe and is the control for the price. 6 of the 7 refused
sites now build.

## 3. Water coverage

Two water layer rasters, read live in the game (SIMUTIL water layer, city vt+0x154): +0x70 has exactly 110,112 cells set,
the pipe cell count of the layer scan: the pipe mask the water fill grows through. +0x6c marks the watered buildings
(356,385 of its 358,242 cells are building cells, 1,811 are empty cells). The saved water section 0x02bf0033 is all ones
on this map and does not show coverage.

| comparison | pipe mask +0x70 | watered buildings +0x6c |
|---|---|---|
| same game, before vs after L2 and I2 (about 5 min) | identical (110,112) | 0 cells changed within 12 cells of either site; within 40 cells 3 / 12 changed, against 0 / 14 in 25 s with nothing built; whole map 459 against a drift of 364 |
| after A..G + 13 game months vs control (same save, block off, same 13 months) | identical, 0 cells differ | 27,831 cells differ over the whole map, B (built the same in both) as much as the others: the two cities diverged, not the pipes |

So the water network is cell for cell the same, and the buildings around the sites keep their water. Picture 02: the
underground view of site C before and after, the pipe and the watered strip along it continue over both ramps.

## 4. Undo, save / reload, stock game

| case | result |
|---|---|
| undo / redo, L2 (pipes: 2 re-seated, slope pieces, 4 pieces put back), real Road tool drag, sc3undo test saves | before == after undo byte-identical; after drag == after redo byte-identical |
| undo / redo, I2 (subway) | same: both byte-identical |
| undo / redo, K (x 717, 492..504, no pipe met) | both byte-identical |
| first version (old object moved) | after undo 2 pipe (L) / 2 subway (I) records kept the new height: fixed by the new-occupant re-seat above |
| save after A..G, reload with the mods | loads, pipe mask 110,112 cells; more forced bridges built on it (J, I, K, L2, I2). The A..G pieces were not re-read after the reload |
| Europolis 256 (the same pipe grid, the 1024 map is a 4 x 4 copy): P (236..248, z 205) and Q (x 50, 236..248), saved, then loaded in the stock game (`sc3dev run -Stock`) | loads; every pipe cell has the same piece, state and height as with the mods (10 / 10 at P, 15 / 15 at Q, slope pieces included); the decks show the stock pieces (18051 / 87 / 88, 18050 / 11265 / 11271) |
| Europolis 1024 save in the stock game | the stock game process ended within 150 s of loading it. The stock game has no map size above 256 (sc3bigcity adds them), so the stock check was done on the 256 map above. Not run on an untouched 1024 copy |

## 5. Still holds (Roadless Paradise, fresh copy, A/B with the block off)

| case | block on | block off |
|---|---|---|
| FBWATER, road (39..58, z 68) across a low bank | built, deck at the water surface 80, $1,200 | the same pieces |
| forced bridge on land (8..26, z 58) | built, lamp-lined viaduct, $1,100 | the same pieces |
| road dragged under that deck at x 21 | road on both sides, the deck cell keeps 32200 | the same |
| road dragged across its pier at x 20 | refused `r_pier` | the same |

The deck at x 21 gets no crossing because this tree's bridge_underpass is the staged 0.3.0 (sc3netmod.log: "no ubx lines:
stock decks only"), which has no crossing for the decorated looks. Not changed by this stream (same result with the block
off).

## 6. Multiplayer

In a session fb_prepare still builds stock (the block is not reached). Stream mpforce replays forced spans through
fb_prepare on every PC; this block decides from the cells, the terrain and the funds only, so every PC makes the same
choice and the same re-seats (game calls, no clock or random).

## 7. Not covered

- FBWATER's multi-row levelling (`fb_level_batch`, avenue / boulevard over a low bank) and UNDER2's cut / fill under a deck
  (`r_udig`) still refuse over pipes.
- A pipe cell with one raised corner keeps a flat pipe piece on the new ground: the underground view shows a step there,
  the piece and its joins are the same.
- The refusal dialog of the "before" runs was not pictured (the log line per site is in section 2).

## 8. Pictures (owner_shots, local only)

- `01_siteC_surface_before_after.jpg`: site C before (open land over the pipe line x 306) and after (the forced bridge).
- `02_siteC_water_view_before_after.jpg`: the underground view, before and after: the same pipe, slope pieces on both
  ramps, the watered strip continues.
- `03_sitesA_C_bridges.jpg`: site A after (road across two pipe lines) and site C in use (a bus on the deck).

## 9. Files

Worktree `dev\eu1024\wt`:
- `re/harness/src/sc3netmod_forcebridge.c`: block FBPIPEMOVE / FBPIPESLOPE (fbpm_* functions, the 5 lookup patches in
  forcebridge_install, calls in fb_approach_check, fb_prepare and the fb_forced wrapper around fb_forced_core), reason
  FB_R_PIPEFUNDS.
- `re/harness/lang/{de,en,es,fr,it,nl,sv}.txt`: `forcebridge.r_pipefunds` (sc3lang check: 867 keys, 0 missing).
- `re/analysis/FORCE_BRIDGE.md`: section 4f, multiplayer line.

MAIN: this file (new), `re/sessions/STATUS_eu1024.md` (new), `verify/eu1024/owner_shots/` (new, not for the repo).
