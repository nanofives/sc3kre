# STATUS garbgraph (round 2026-12-09 part 2)

## goal
Garbage graph (Graficas > Ambiente > Basura): "Recycled" must show garbage recycled; garbage burnt for power its own line.

## verdict + deciding RVA
FIXED, merge-ready. Line 26 "Recycled" read SIMECO ring base+0x388 = converted to energy; recycled is base+0x2c8.
[CONFIRMED @ SIMECO 0x10007b5d (rings + totals), 0x1000927a / 0x10009308 (last-month getters), 0x10008249 (recycled
writer, ratio base+0x164 from 0x10007fd4), 0x100094a2 (router: first reserve = waste-to-energy +0x470)]. Detail:
verify/garbgraph/RESULTS.md.

## built
sc3resize.dll (dev/garbgraph/inst): line 26 -> ring +0x2c8, new line 31 "A energia" / "Burnt for power" -> ring +0x388,
seeding of 6 garbage lines, old .graphs files (no record 31) remap record 26 -> 31 and seed Recycled,
SC3RESIZE_GRAPHNEW_LOG=1 logs the game's 7 last-month getters per month.

## proven game-side vs static only
Game-side: Berlin (recycling only), Sacramento (WTE only), Madrid (both), plus Frankfurt, London, Moscow, Seoul, Europolis:
graph = game getter for every value, every month (2-7 months each). Before/after on Sacramento with the 12-08b DLL.
Old-history remap checked with a crafted 31-record file. ES + EN pictures. Static only: the ordinances' effect (they
reduce "produced", no ring of their own).

## blocked on
nothing

## files owned (dev/garbgraph/wt)
- re/harness/src/sc3resize_graphs.c
- re/harness/src/sc3resize_caphint.c (comment only)
- re/harness/lang/{es,en,de,fr,it,nl,sv}.txt (key graphs.burnt_for_power; de..sv appended at the end by sc3lang merge)
- re/analysis/LANDFILL.md, re/analysis/SIMECO.md, re/analysis/GRAPH_SERIES.md (router reserve names corrected)
- NEW re/tools/garbgraph_lab.py
MAIN (not in the worktree): verify/garbgraph/RESULTS.md (new), verify/garbgraph/owner_shots/ (never commit),
verify/garbgraph/runs/ (logs with local paths, do not commit).

## game-harness need
none left (harness claim released)

## asks of other sessions
none. Note for the orchestrator: graph group checkboxes reset to unticked on every Ver datos reopen (pre-existing,
gn_pre_render vs gn_layout order), not fixed here. sc3landfill.c comments still say "recycling reserve, ledger +0x470"
(line 8, 451): comment only, left alone because it is another stream's file.
