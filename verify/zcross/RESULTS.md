# zcross: crossings under decorated bridges along z on a 1024 map (round 2026-12-09, part 3)

Branch child/zcross, workspace `dev\zcross`. Input: pendtests case 4 and finding 3 (`verify/pendtests/RESULTS.md`): on Big One,
road / rail under the gate-tower and lamp-viaduct decks along z, 7 of 8 bridges not built and 1 built without a crossing,
while the x axis, the obelisks along z and the same z cases on the small map passed.

## Verdict

Not a 1024 bug, not a z-axis bug, not the UNDER block. **The lab city ran out of money.** Big One starts at $43,615. The
pendtests plan ran the 12 x cases and the 4 obelisk z cases first, and every case paid its bridge plus a $1,000 cross
drag. The towers / lamps z cases (17..24) ran with $2,435, then $875:

| case | funds before | what refused, and where (SIMNTWRK, image base 0x10000000) |
|---|---|---|
| 17 `towers-level-z-road`: bridge built, no crossing | $2,435; $875 left for the cross drag | the cross drag (cost 1000) is refused by the drag commit FUN_10014a23 before anything is built, no message in the stock game either: GetTotalFunds `call [eax+0x10]` at 0x10014b50, `cmp [ebp+0x14],eax / ja 0x10014b41` at 0x10014b5b, return 0. The UNDER block then logs "deck crossed but the network is not on both sides after the drag" |
| 18..24: bridge not built | $875 | stock price GetCost(0x3e82) x L = $1,100 for the 11-cell span, more than the funds: FUN_1000122a `cmp edi,eax / ja 0x1000150a` at 0x100014e1, the no-funds message vt+0x140(0x2e0, 0) at 0x10001515, return "not built". Frida probe during case 18's repro: 0x1000150a hit with edx:eax = 0:875, edi = 1100; the question call 0x100014fc not reached |

Why the lab showed "no message": nb_drive's build job answers manager vt+0x140 itself while the build runs and returns
its own `asked` list; ub_lab kept only `ret`. The lab's per-case `asked` list only saw messages posted after the build:
the single 0x285 (645) per case was the previous case's column refusal. The "one site answered 0x285" of pendtests was
that carry-over.

Why obelisks passed and towers / lamps failed: order and price only. The obelisk z cases ran 13th to 16th at $1,305
each (funds $11,655 down to $3,435); towers cost $1,560 plus the cross drags, lamps $2,125.

## Before / after

| run | game | result |
|---|---|---|
| pendtests' plan `p_big.json` (24 cases), pendtests' lab copy, funds logged (`work/r_big_repro.json`) | fresh Big One | **reproduced exactly**: 1..16 pass, 17 bridge without crossing ($875 left), 18..24 not built at $875 |
| the 8 failing z cases alone (`p_big2.json`, `work/r_fresh_z.json`) | fresh Big One, $43,615 | **8 of 8 pass**: crossing on the deck cell, column refused |
| full 24 cases with the fixed lab (funds topped up to 250000 per case, `work/a_big.json`) | fresh Big One | **24 of 24**: x and z, obelisks / towers / lamps, road and rail under: deck pass, column refused |
| fixed lab, top-up off, funds short (`work/a_nofunds.json`) | Roadless Paradise | the case reads "NOT built (no funds)" instead of a silent "NOT built" |
| z on a second 1024 map (`work/a_eu*.json`) | Europolis 1024 (fully built city, pipe lines under the strips) | towers along z, road under: crossing 34360 at (317,497), column refused, FBPIPEMOVE re-seated 6 pipe cells ($40). Towers along z, rail under: crossing 34376 at (572,497), column refused. Lamp viaduct along z (span 18): built over a pipe line (6 pipe cells re-seated), road under: crossing 30117 at (305,495) |
| small map sample, fixed lab (`work/a_small.json`) | Roadless Paradise | 9 of 9 as underbridge2 measured: towers / lamps z road and rail, obelisks / towers / lamps x, statues z with ends 2 apart, towers z rail with ends 3 apart |
| real Road tool drag (posted window messages, Road tool picked by sc3undo's test command) | Big One | forced towers bridge along z built with the tool (x 792, z 843..862, $1,560); a Road tool drag across a z deck at (717,925): crossing 34360, road on both sides (picture 03) |

Europolis 1024 sites that did not run, for the record: lamps at x 306 refused before the build (`r_occupied`, a
building at (306,485) I misread on the map); lamps at x 304 refused by the stock approach road (FUN_100077e7: vertex line
x 303 holds a road and buildings 9011 / 8086, major type 1). Both are site limits, not z or 1024.

## Found on the way (not changed, for the orchestrator)

1. **Road under a deck on uneven ground: the tool's preview goes red and nothing is committed.** Big One, towers bridge at
   x 792 on natural ground (94 west, 92 east, the low corner is a vertex of the deck cell (792,852)). A real Road tool drag
   along x across the deck previews red over the whole drag; releasing builds nothing and the commit (slot +0xf0, where
   the UNDER block's cut / fill runs) is never called. The same drag stopping one cell before the deck (x 784..790)
   previews blue; adding x 791 (three corners 94, one corner 92 shared with the deck cell) turns it red. The stock road
   preview cannot grade a vertex that touches the bridge occupant. On planar ground the real drag passes (case above).
   Not z- or 1024-specific. A fix would need the UBADJ grading in the tool's drag compute (the preview path, where
   FBWATER hooks), which wpreview is editing this round. Picture 04 (left: red over the deck, right: blue one cell short).
2. **Approach rect minimum reads 255 past cell 255** (Europolis 1024, x 304): the trace printed the approach rect as
   (255,255)..(305,480). [UNCERTAIN: the 255 comes from the rect terrain vt+0x104 (SIMDIRT CanPrepareForRoad 0x1000add0)
   fills; not traced further.] The rect only grows; FUN_100077e7 checks the vertices terrain vt+0x144 marks, and towers and
   lamps along z passed through it on the same map, so no refusal is traced to it. The approach call took about 67 ms per
   end on Big One (x 717, z 914).
3. **ft_r2.py aim on a 1024 map**: its z-axis start filter keeps only lit cells in the start column, so a first press one
   column off (relief) returns `{"error": "start"}` with nothing to correct from; and an aim miss in plain road mode builds
   a 1-cell stub. Worked around with the camera on the start cell and tunnel-mode aim (FT_AIM_MODE=1 FT_FINAL_MODE=2).

## Fix

`re/tools/netmod/ub_lab.py` (the lab, the only code changed):

- before each case the city's funds are topped up to `--funds-floor` (default 250000, 0 = off) with the budget's Deposit
  (city vt+0x15c, budget vt+0x18, the call sc3undo refunds with); funds before / after and the deposit go into the results
  and the progress line;
- the bridge build's own `asked` list (nb_drive) is kept as `bridge_asked`, each cross drag's as `asked`;
- a bridge that is not built for money reads "NOT built (no funds)" (the 0x2e0 message, or funds below the drag's own
  cost, which FUN_10014a23 refuses at 0x10014b5b before any builder runs); a cross drag made with less than its cost
  classifies as `nofunds`;
- the bridge / cross drag costs are named constants (BRIDGE_COST 100000, CROSS_COST 1000), values unchanged.

No change in `sc3netmod_forcebridge.c` or any other mod source: the DLLs are main's. So FBWATER, FBPIPEMOVE, undo, save /
reload and the stock-game load are as underbridge2 / eu1024 measured them; FBPIPEMOVE was exercised again on Europolis.

`re/analysis/FORCE_BRIDGE.md` gets section 4g (this cause, the RVAs, findings 1 and 2).

## Multiplayer

Nothing changes: the lab is a test tool. In a session the UNDER block stays off (as before).

## Pictures (`owner_shots/`, JPEG 1400 px, 4 rotations each unless noted, not committed)

| file | what |
|---|---|
| 01_bigone_towers_z_road | Big One, gate-tower bridge along z, road under the deck (lab case 17 of the 24, funds topped up) |
| 02_bigone_lamps_z_rail | Big One, lamp viaduct along z, rail under |
| 03_bigone_real_road_tool_under_towers_z | Big One, the real Road tool drag under the towers deck at (717,925) |
| 04_finding_red_preview_nonplanar_cell | one view each: left the red preview across the deck at x 792, right the blue preview one cell short |
| 05_europolis_towers_z_road_over_pipes | Europolis 1024, towers along z over a pipe line, road under |
| 06_europolis_lamps_z_road | Europolis 1024, lamp viaduct along z, roads under it |
| 07_europolis_towers_z_rail | Europolis 1024, towers along z, rail under |

## Files

- changed: `re/tools/netmod/ub_lab.py`, `re/analysis/FORCE_BRIDGE.md` (in `dev\zcross\wt`)
- new: `verify/zcross/RESULTS.md`, `re/sessions/STATUS_zcross.md`
- local only, do not commit: `verify/zcross/work/` (diagnosis scripts with absolute paths, plans, result JSON),
  `verify/zcross/owner_shots/`
