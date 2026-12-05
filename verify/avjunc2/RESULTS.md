# avjunc2: avenue x road junctions drawn as stock crossings (owner report 2026-12-05)

Owner: "we need to fix avenues in these junctions, investigate if similar things happen in other places"
(`owner_report_avenue_junctions.png`, Europolis 1024 repaired, MARIANO-PA). Workspace `dev/avjunc2` (branch
`child/avjunc2`, uncommitted). Testing on the flat xsect sandbox, posted input only, windowed.

## Verdict

**Fixed game-side.** Both owner junctions are shapes no existing block handled, not a broken rule:

| Owner junction | What it is | What happened | Deciding log line (owner) |
|---|---|---|---|
| top | avenue crossing a road with its two arms **one row apart** (left z 83/84, right z 82/83 at x 768) | an AVX box spans both halves of ONE band, so none fits. Column stays stock 39/43/39, avcore refuses both bands (no join piece at their ends): both two-way, yellow centre line onto the crossing, median stopping a cell early | `avl: back end (768,82) 39.2 + (768,83) 43.0 is not a U-turn pair, corner or avlj join` |
| bottom | **avenue on one side of the road, boulevard (3 rows) on the other** | BV cuts the crossing column off its run and leaves it to the stock tiler (ragged end 7). AVX finds no box (it needs the avenue on both sides). The avenue band ends on stock 43/43 and stays two-way; the box that was there before the 3rd road was drawn is retiled to stock | `bv: run axis 0 from (768,89): ragged end(s) ... 1 at -s left to the stock tiler: a junction inside an end region` |

Aligned avenue X road and boulevard X road already work on main (controls `ctl_ax`, `ctl_bx`).

## Fix: AVXCOL (column boxes), `sc3netmod_avx.c`, off with `SC3NETMOD_AVXCOL=0`

A column box is the 3 road cells of the crossing road's column. Its two faces are an avenue (a straight pair beside
two of the rows, the third row not connected) or a boulevard (BV's dry run takes it, or its 3 cells are already BV
pieces). Taken: avenue + avenue on different rows (jog), avenue + boulevard. Ends: a plain road (T) or closed. Modes
per cell follow the avenue halves' directions (one-way), boulevard rows 0 / 2 like an avenue's halves, its middle row
`M` (BV's two lanes, one each way), internal edges two-way. Every demotion combination must have a piece, else the
column stays stock. Pieces: 8 new cells **21779..21786** in `avenue_junctions` (`avcol.py pieces`), the other 14 cells
reuse existing box cells. avcore ends the avenue band on the column's join letters (`avlj`); `avx_post` demotes a face
whose band stays two-way. BV keeps its own end (it still cuts the column as before and draws its nose at the next
column).

Traps found while testing (all handled in the block):
1. A nose on the avenue face of a mixed column made BV refuse the whole boulevard: BV's narrowing check
   (`BV_BAND_OK` -> `avl_band_ok` -> `avl_row`) reads only straight cells as the band (`the avenue it narrows into
   would stay two-way`). Mixed columns put no noses on the avenue face.
2. A T where the road stops at the column: the end row is an 11203, and `avx_endcaps` re-reads it as a box row. The
   column reads connections from the pieces themselves and accepts 11203.
3. After BV has converted the boulevard (load, or a later edit nearby) its pieces have no readable arms, so the face
   looked unconnected and the column was dropped on reload (4 cases, 17 cells each). A face of 3 BV pieces now counts,
   and a face that an edit's stock retile left half stock goes back to BV's dry run.

## Pictures (owner's layout, rebuilt on the sandbox; PNG + JPEG)

- `owner_shots/jog_before_after.{png,jpg}`: top junction. Before: both avenues yellow-lined (two-way), stock crossing
  boxes. After: one crossing box with crosswalks, white one-way dashes on both arms, medians end at the column.
- `owner_shots/avbv_before_after.{png,jpg}`: bottom junction (avenue + boulevard). Same change.
- `owner_shots/bvadd_before_after.{png,jpg}`: the bottom junction drawn in the owner's order (road, avenue X, third road
  on one side, then over the whole run). The whole-run drag makes a boulevard on both sides (BVX box), same before
  and after.
- Every case, zoom 4: `before/<case>_z4.png`, `after/<case>_z4.png`; overview `after/contact_after.jpg`.

## Cases (sandbox, `repro.py` + `variants.json`)

Before = same build with `SC3NETMOD_AVXCOL=0`. "Refused" = avcore `stays two-way` lines at the last step; 11204 =
stock avenue half cells left in the case.

| Case | Shape | Before | After |
|---|---|---|---|
| jog | owner top: arms one row apart, X | 2 refused, 20 x 11204 | column 21779, both bands one-way |
| jog_m | mirrored | 2 refused, 20 | column 21784, one-way |
| jog_z | along z | 2 refused, 20 | column 21784, one-way |
| jog_t | T (road stops at the column) | 2 refused, 20 | column 21779, one-way |
| avbv | owner bottom: avenue W, boulevard E | 2 refused, 12 | column 21782, one-way, BV kept |
| bvav | boulevard W, avenue E | 2 refused, 12 | column 21780, one-way |
| avbv_j1 | avenue on the boulevard's rows 1-2 | 4 refused, 12 | column 21780, one-way |
| avbv_z | along z | 2 refused, 12 | column 21780, one-way |
| avbv_t | T | 2 refused, 12 | column 21782, one-way |
| bvadd | owner order, whole-run third road | BVX box | same |
| ctl_ax / ctl_bx | aligned avenue X road / boulevard X road | works | same |
| ax_short | aligned, east arm 2 cells | works | same |
| ax_t | aligned avenue T | works | same |
| jog_short | jog, east arm 2 cells | east stub stock two-way (39 / 11203 U-turn), west side a T box | same (not covered, see below) |

Checks: `after/readback.log` save + reload, 15/15 cases 0 cells differ. `after/edits.log`: a road stub joined to the
crossing road 6 cells from 7 of the junctions, 0 cells differ.

## Widened sweep

77 cases of `verify/xsect/sweep.py` (orthogonal + diagonal road / avenue / boulevard / highway / rail; X, T, L, ends,
merges, crossings) rebuilt on this build in one sandbox city (`sweep2.py`, shots `sweep/raw/<case>_z3|z4.png`, sheets
`sweep/contact_1..4.jpg`, grids + logs `sweep/cases/`). Counts per case: `sweep/table.txt` (`sweep_table.py`, same
measure as the 11-14 run). AVXCOL took **0** column boxes in the sweep (none of its cases is a jog or an avenue +
boulevard column), so every difference from 11-14 comes from what main gained since then, not from this change.
Short arms are covered by the `ax_short` / `jog_short` cases above.

### Still draws wrong (pictures: `sweep/issues/<case>_z4.{png,jpg}`, sheet `sweep/issues/issues_contact.{png,jpg}`)

| Case | 11-14 | Now | What is wrong | Evidence |
|---|---|---|---|---|
| 66 Axrail_cross, 70 Axhwy_cross | ok | **yellow line** | yellow centre line across the avenue on the level-crossing / underpass cells | cells are the orthfix art twins 30233/30234 (rail) and 30235/30236 (underpass), `boulevard` pack. Their own art carries the stock yellow: 61 yellow px in `art/30233/z4_r0.png`, 203 in `art/30235/z4_r0.png` (painted from stock 69 / 15098, which have the line). 11-14 drew 21710/21711 and 21716/21717 there |
| 67 Bxrail_cross, 71 Bxhwy_cross | refused (stock yellow) | **yellow line** (smaller) | boulevard now one-way through the crossing, but the twins 30200..30205 keep a yellow stroke | 77 / 357 yellow px in `art/30203`, `art/30205` z4_r0 |
| 51 DAxDB_T2 | ok | **no junction** | diagonal avenue stem ends in a pointed cap under the diagonal boulevard, no T box | cells at the join are the same on 11-14 (20950 band, 20500/20505 stem, no box); the 11-14 verdict missed it. `dav: ... 0 junction cell(s)` |
| 59 DA_end | ok | staggered end | the two halves of a diagonal avenue end one row apart | shot |
| 62 AtoR_merge | refused | box + bulb | avenue now one-way into the road (fixed since 11-14), drawn as a T box with a curb bulb on the side | shot |
| 41 BxDA_L, 45 BxDB_L, 15 RxDA_L | broken / ok / broken | minor | bend from a boulevard / road into a diagonal: a large plain dark asphalt corner | shot |
| 09, 23..26, 35..37 | ok | known | boulevard boxes use the darker speckled asphalt art (same on 11-14) | shot |
| jog_short (this round) | | not covered | jog with a 2-cell east arm: the stub stays stock two-way (39 / 11203 U-turn), the west side a T box | `before/`, `after/` |

### Fixed since 11-14 (main, not this change)

27/29 AxDA (connected now), 31..34 AxDB (stock cells 13..16 -> 0), 38..45 BxDA/BxDB (two-way 12..26 -> 0..4),
46..55 diagonal x diagonal (boxes now, two-way 10..20 -> 0), 63 AplusA (52 stock -> 0), 68/69/72/73 rail and highway
no longer cut the diagonal. 01..08, 10..14, 16..18, 20..22, 56..58, 60, 61, 64, 65, 74..77 draw right (no change).

### Side finding: a DAV re-run loop

Case 15 (RxDA_L) left a DAV loop at (87,34): DAVBENDSTUB writes 22435, the next pass retiles it ("no longer in a
band"), and from then on every edit near it ends with `### avl: edit: post hooks still asking after 4 re-runs -
stopped` (26 times, cases 16, 17, 24..27, 29, 30, 45, 56). Not in the 11-14 log. It is what inflates the "refused"
counts in `sweep/table.txt` from case 16 on (they count log lines from the whole map, not the case). The cases still
draw right. Not chased here (DAV, not AVX).

## Files

Worktree (uncommitted): `re/harness/src/sc3netmod_avx.c` (AVXCOL block + `M` mode letter), `re/tools/netmod/avcol.py`
(new: column cells, piece enumerator), `re/tools/netmod/avjunc.py` (lane mode M), `examples/avenue_junctions/`
(`avjunc_pieces.json`, `manifest.json`, `box_20805.lanes.json` curve shapes 23708..23723, `box_21779..21786.lanes.json`
new). `avjunc_build check` passes. Art is rebuilt from the game's frames by `avjunc_build build` (never in git).
MAIN: `verify/avjunc2/` (repro.py, variants.py/json, readback.py, edits.py, sweep2.py, sweep_table.py, results).
