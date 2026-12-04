# bigtax: taxes do not scale on 1024 maps (2026-12-04)

Stream bigtax, round `re/sessions/ROUND_2026-12-03_multiplayer.md` Phase 5, from main 30375527.

## Verdict

**Not a big-map bug. The tax path scales. The test city is broken: `city_clone.py` built Europolis 1024 without the
land value grid, the water coverage and the R/C/I valve states, so the game abandons a third of the city right after
load, and abandoned buildings pay no property tax and never come back.** Re-seeding those layers (now part of
`city_clone.py`) makes the city solvent: year end +1,503,593 instead of -3,667,825.

**Who is affected:**
- **A player's own 512 / 1024 city: no.** The game saves all these layers itself. The owner's own 1024 save
  (`verify/memleak/evidence_mariano_1029/Big One latest.sc3`) has a land value grid with every cell set, R valve supply
  115,007 and a water bitmap. A game-written 1024 save also reloads without the tax ramp (mpstall "reload" run).
- **Our lab: every run on `Europolis 1024.sc3`** (timing, lockstep, mphash1024, mpstall) and any other `city_clone.py`
  output ran a city that lost 41% of its R and 32% of its C buildings in the first game month. The 512 copy fails the
  same way (control below).
- No sc3bigcity change: nothing in the tax path depends on the map size (below), so there is no switch to add.

## The tax path, checked for big-map limits

`tax = ftol((rate * n / 100) * max(avg LV, 35) * factor)` (SIMMISC `0x100090a7`, `re/analysis/LAND_VALUE.md` 9).

1. **n** = valve layer `+0x40/+0x44/+0x48`, last month's sum of footprint x supply of every building whose valve rows
   include 3000 / 5000 / 8000 **and whose state is 1** (`QI 0xe0faadc7, vt+0x4c == 1`, else `jne 0x1002f874`)
   `[CONFIRMED @ SIMRCI 0x1002f5af, 0x1002f65b]`, rotated at month end `[CONFIRMED @ SIMRCI 0x1002efe8]`.
   No sampling: the pass runs from the agent loop for every building every month. Measured with
   `re/tools/bigtax/valve_census.py` (CModule counters on `0x1002f5af` / `0x1002f65b` / `0x1002f6ba`): Europolis 1024
   gets **167,232 R / 86,864 C calls a month = exactly 16 x 10,452 / 5,429** of Europolis 256. No cap, no 8-bit
   coordinate: the accumulators equal the census sums.
2. **avg LV** = the land value layer's average byte (255 wrap fixed by LVWRAP). Its base is a city-centre curve that
   falls linearly to a floor at a radius that is a **percentage of the map width**:
   `radius = pct * (CellCountX + CellCountZ) / 2 / 100` (`local_4c`, city `vt+0xcc` / `vt+0xd0`)
   `[CONFIRMED @ SIMRCI 0x1001deca]`, `pct` and floor parsed from `ResCityCenterEffect=45+80` (and Com / Ind) by
   `sc3_rci_load_demand_curve` `0x1001c204` into `0x100579a8..aa` / `0x10058694..96`. Read live: floor 45 / 45 / 10,
   radius 80 / 60 / 100 % for R / C / I. So the centre effect scales with the map by design.
3. **rate, factor, floor**: per city constants (`LAND_VALUE.md` 9).

So the only way taxes fall short of the building count is fewer buildings in state 1, which is what the census found.

## The cause, measured (Europolis 1024, all mods, speed 4)

States per class from the census (state 1 = standing and counted, 2 = abandoned, 4 = under construction):

| month after load | R standing / buildings | C standing / buildings | I standing / buildings | n R / C / I |
|---|---|---|---|---|
| 256, every month | 10,450 / 10,452 | 5,190 / 5,429 | 3,690 / 4,257 | 2,069,432 / 1,043,162 / 243,531 |
| 1024 original, month 1 | 98,817 / 167,232 | 58,947 / 86,864 | 53,640 / 68,336 | 29,235,724 / 13,531,854 / 3,488,189 |
| 1024 original, month 2 | 59,990 / 164,749 | 25,377 / 86,864 | 44,566 / 70,045 | 17,129,584 / 5,584,578 / 2,931,629 |
| 1024 original, month 8 | 101,474 / 164,749 | 23,539 / 87,572 | 47,576 / 71,286 | 28,176,644 / 4,790,328 / 2,710,488 |

Which branch abandons them (`re/tools/abandon_probe.py`, first 80 days, `verify/bigtax/ab1024/abandon.json`):

| branch | residential | commercial | industrial |
|---|---:|---:|---:|
| (d) land value under the class minimum / 2, no roll | **73,432** | **37,845** | |
| (b) no service (water status 5, transport / trip status 6) | 7,987 | 17,361 | 11,314 |
| (c) negative demand | 2 | | 9 |

Why the land value is low and the water missing: the clone copies buildings, networks, terrain, zones, budget,
ordinances and deals, and leaves every other layer as the EMPTY target city's:

| section | layer | Europolis 256 | Europolis 1024 (clone) |
|---|---|---|---|
| `0xc0ab8a88` | land value grid, one byte per 2x2 cells (load `0x1001ce51`, save `0x1001cfb8`) | 99.3% of bytes set | 4 of 262,144 bytes set |
| `0x02bf0033` | water coverage bitmap (SIMUTIL save `0x1000d9ec`: first dword, count, dwords) | 2,048 dwords | count 0 |
| `0xc106c4f5` / `0x20ec9849` / `0xa106cf3d` | R / C / I valve state (3000 / 5000 / 8000 supply, demand, history) | R supply 2,069,432 | supply 0 |

At load every cell reads land value 0 and no water until those layers recompute, and every building the evaluators
reach first is abandoned (d) or rolled (b). The valve states matter too: the land value centre curve reads valve 3000
(SIMRCI `0x1001d2fa`), so with supply 0 the first land value cycle runs with the curve's 0-population value 45 = the
floor. That flat cycle is what took commercial down in the land-value-only run below (average byte 93 -> 51).

## The fix (lab tool, no game change)

`re/tools/city_clone.py` `tile_derived_layers`, called by `build` for every new clone:
- land value grid: k x k repeat of the source grid, source trailer kept (city-wide state, like the budget);
- water: the source bitmap expanded from its trimmed (first, count) form and repeated k x k, written untrimmed;
- R / C / I valve state sections: copied verbatim (they recompute at the first month end).

`--patch-layers` re-seeds an existing clone without rebuilding it (only those 5 sections change, checked by diff;
a second run gives byte-identical output):
```
py -3.12 re/tools/city_clone.py --patch-layers "<tree>/Cities/Europolis.sc3" "<tree>/Cities/Europolis 1024.sc3" "<tree>/Cities/Europolis 1024 lv2.sc3"
```
The rebalanced city is that output (`dev\bigtax\tree\Cities\Europolis 1024 lv2.sc3`, 6,981,989 bytes, not
committed: saves are not tracked). Staging it (or replacing `Europolis 1024.sc3` in `stage\src`) is the
orchestrator's call: it changes every 1024 baseline (hashes, timing).

## Before / after

Steady monthly rates (budget layer year-to-date deltas, `stall_run.py` log) and the year-end settlement
(funds before -> after). Europolis 256 x16 is the target; costs are 16.0x in every 1024 run (departments 647,879 a
month = 16 x 40,490).

| city | R tax / month | C tax / month | I tax / month | year-end settlement | then |
|---|---:|---:|---:|---:|---|
| Europolis 256 | 38,532 | 24,910 | 6,650 | +198,894 | runs on |
| 256 x 16 (target) | 616,512 | 398,560 | 106,400 | +3,182,304 | |
| 1024 original (rates: mpstall funded run, settlement: mods2) | 489,710 | 106,356 | 64,943 | -3,667,825 | FIRED +367 |
| 1024 land value only (`lv1024`) | 493,688 | 128,716 | 79,794 | -2,418,053 | FIRED +369 |
| **1024 re-seeded (`lv2_1024`)** | **536,828** | **299,344** | **78,877** | **+1,503,593** | runs on |
| 256 x 4 (target) | 154,128 | 99,640 | 26,600 | +795,576 | |
| 512 control, no layers (`e512ctl`) | 125,241 | 28,758 | 18,731 | -851,183 | FIRED +367 |
| **512 re-seeded (`e512`)** | **133,892** | **85,423** | **21,291** | **+478,734** | runs on |

Standing after 15 months: 1024 re-seeded R 166,819 / 167,232, C 71,735 / 86,864, I 48,401 / 67,969 (n R 33,055,934 =
16.0x of 256); 512 re-seeded R 41,647 / 41,808, C 20,488 / 21,716, I 13,882 / 17,110 (n R = 3.98x).
The year-end figures include the two months of 256-scale taxes that the clone copies with the budget section.

## What is left (geometry of a tiled city, not a bug)

Re-seeded, R tax is 0.87x of 16x although n R is 16.0x, and C / I stand at 83% / 71% (256: 95% / 87%). That is
the land value average (1024: 108-121, 512: 109-116, 256: 133). A 4x4 copy has 16 downtowns but one land value
centre, and the centre effect is a fixed share of the map width. Land value per copy in the re-seeded 1024 after a
year (mean of cells over 1, game autosave `Europolis 1024 lv2 (auto 10 min).sc3`; 256: 134.5 everywhere):

```
 80.9 112.3 112.0  79.8
112.3 163.6 162.9 111.8
112.0 162.6 162.7 111.4
 80.1 111.4 112.0  79.6
```

The corner copies fall under the commercial classes' minimum and lose commercial buildings by branch (d). A city a
player grows on a 1024 map has one downtown around its centre, and the effect radius grows with the map, so the same
profile applies to it as to a 256 city. Not changed.

## Tools

| file | what |
|---|---|
| `re/tools/city_clone.py` | `tile_derived_layers` + `--patch-layers` (this fix) |
| `re/tools/bigtax/valve_census.py` | per month: buildings per class and state at the valve pass, n accumulators, land value average (Frida CModule, read-only) |
| `re/tools/bigtax/valve_peek.py` | every valve's supply / demand / value / cap from outside (ReadProcessMemory) |
| `re/tools/bigtax/run_census.sh` | `run_census.sh <name> <label> <city> <months>`: sc3dev run + stall_run + census (or `$PROBE`), kills its own PID |
| `re/tools/mpstall/stall_run.py` | now re-posts P and the speed key every 20 s while they have not taken (both were dropped in 2 of 10 launches) |

Run folders (logs, gitignored): `verify/bigtax/{c256, c1024, ab1024, lv1024, lv2_1024, e512, e512ctl}`.
Reproduce from MAIN, one game per run, max 2 at a time:
```
PROYECTOS_TEST_MEM_GB=6 test-slot bash dev/<name>/wt/re/tools/bigtax/run_census.sh <name> c1024 "Europolis 1024.sc3" 8
PROYECTOS_TEST_MEM_GB=6 test-slot bash dev/<name>/wt/re/tools/bigtax/run_census.sh <name> lv2_1024 "Europolis 1024 lv2.sc3" 14
```
