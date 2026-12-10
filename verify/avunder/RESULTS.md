# avunder: avenue / boulevard rows under bridge decks (round 2026-12-10 follow-up)

Owner, 2026-12-10: "did you fix underneath bridges avenues textures?" It was not fixed. It is now: an avenue (2 rows) and a
boulevard (3 rows) dragged under a bridge get one-way crossing pieces with the avenue / boulevard markings on the deck
cells, and the band converts one-way on both sides and through the crossing. Checked in game with the real Road panel
(posted messages) and with the panel's own call sequence from the lab, both axes, 4 views.

Code: sc3netmod (`sc3netmod_avl.c`, `_bv.c`, `_forcebridge.c`, `_forcerows.c`, `_rbt.c`, `_avp.c`, `sc3netmod.c`),
sc3resize (`sc3resize_roadmenu.c`), netpack (`netpack.py`, schema). Packages `avenue_underpass` (new) and
`avenue_underpass_more` (new, optional). Art kit `re/tools/netmod/ubav_art.py`, lab `re/tools/netmod/av_lab.py`.
Analysis: `re/analysis/FORCE_BRIDGE.md` 4i, `re/analysis/AVENUE_LANES.md` section 4. Switches: `SC3NETMOD_AVUNDER=0`,
`SC3RESIZE_AVUNDER=0`.

## 1. Cause (measured in dev\avunder, Roadless Paradise)

| # | cause | evidence |
|---|---|---|
| 1 | AVL (`avl_free`) treated the bridge_underpass crossing (an id >= 20000 that is not its own) as a foreign piece: the band ended there with no acceptable end, so it stayed two-way on BOTH sides. BV's crossing columns took only the stock bases 69 / 67 / 11258 / 15098 | `avl: edit: band along z from (47,9) rows 0..1 stays two-way: ... forward end (47,11) 34392.0 [claimed] + (48,11) 32400.0 [claimed] is not a U-turn pair, corner or avlj join` |
| 2 | the crossings are written after the stock drag's retile pass; nothing ran BV / AVL after that, and the cells beside the crossing had been tiled while the deck was still a deck (T 39 / U-turn pieces) | lamp viaduct: `(12,36) 39.2 + (13,36) 39.0` beside crossings 30112 |
| 3 | the crossing art is road 29 with a yellow centre line; no avenue / boulevard / one-way crossing existed | ub_art.py |
| 4 | the Road panel refuses an Avenue / Boulevard band on any red cell, and the stock drag compute marks a row through a road deck red. A single road crossed (its commit ignores the colour) but the panel never let an avenue or boulevard pass under a bridge | `No se puede: fila 2, celda 130,40 (regla de la calle)` on flat empty ground under a one-piece statues avenue bridge; Frida trace: deck pass slot +0x158 answered 0 on every row-2 cell |
| 5 | stock arch and long suspension decks are different pieces per cell; AVL's band row and BV's crossing column wanted one base | arch: crossings 35320 / 35288 side by side |
| 6 | BV took a crossing column whose deck goes on beside it for a junction and wrote its junction pieces over the crossing cells (deck removed there), then refused the run for "touches road" | arch, Bulevar at x 125..127 (found while fixing 5, fixed before any release) |

## 2. Fix

| part | what |
|---|---|
| twins | every road-under crossing of bridge_underpass gets 5 one-way twins (avenue half low / high, boulevard outer low / high, boulevard middle): the same deck frames over a painted avenue / boulevard surface (white lane dashes, a painted median, no median trees under a deck), the deck's own straight lanes plus the row's one-way lanes, straight only. Saved as the crossing's base: a game without the mod loads the stock deck, as for the two-way crossing |
| AVL / BV | read the twins as crossing families (`avlx` / `bvu` lines, AVL table indexed, 2048 entries); a crossing row / column may mix bases under arch / long decks; a T 39 pair beside a bridge crossing row reads as the straight halves; a bridge crossing column is never a junction and its deck is not "touching road"; a twin no run keeps goes back to the two-way crossing |
| UNDER | once the crossings of a drag are written: both sides of the run are retiled with the crossings in place, then the road blocks run over the box |
| all rows or nothing | a plain Avenue / Boulevard drag (mode 0) plans every row's under-bridge checks before row 1 (columns, look, one deck height, cut / fill), later rows on the ground the earlier rows leave; one refusal = nothing built, the reason in the Engineer's Report. The row count picks a crossing drop whose twins are installed |
| panel | a red row that crosses a deck and passes those checks (sc3netmod export `sc3_under_row_ok`, dry and quiet), with every other cell passing the panel's own cell tests, counts as valid |

## 3. Ids and size

| package | pieces | ids | contents | measured |
|---|---|---|---|---|
| avenue_underpass | 920 | 38000..39839 (grant 38000..39999, 38000 + 5 slot + t) | release looks (tier A) drops 2 and 3 with one-piece forms, stock long / arch looks (tier B) both drops | 71.7 MB of unique sprite records; 20 shared lane spec files |
| avenue_underpass_more (optional) | 720 | same slot layout | tier A drops 0 and 1 | about 56 MB (720 x 78 KB, estimated; validated, not installed in game) |

Curve shapes 39840..39843 (from the grant's spare). Overlay of my tree: 355.7 MB, stage\src 228.6 MB; the difference is
bridge_underpass 0.5.0 (not staged yet) plus avenue_underpass. Sharing frames between twins is not possible: every frame is
one composite record (deck + road), and the deck cannot move to layer 1 (layer 1 draws after vehicles, so cars on the
bridge would vanish under it). Without the optional package an avenue / boulevard in a valley under a deck is filled to
drop 2 (within UBADJ, as the cut / fill does today); a single road keeps any drop.

## 4. Before / after (game)

| case | before (switch off) | after |
|---|---|---|
| avenue under the stock arch, x (real panel) | crossings 35320 / 35288 two-way, T 39 beside, both sides 11204 two-way (picture 00); with the panel the drag is refused | twins 39730 / 39711, band one-way rows 0..8 (picture 07) |
| avenue under statues, along x and along z | two-way crossings 34392, bands refused | 39000 / 39001 and 39080 / 39081, one-way (pictures 01, 03) |
| avenue under the lamp viaduct (stock deck 88), valley 2 below the deck | (as above) | filled to drop 2, twins 38040 / 38041 (picture 02) |
| two separate single roads under the lamp viaduct (the owner_04 situation) | two-way | join into a one-way avenue through the crossing (picture 04) |
| avenue under a one-piece statues avenue bridge (real panel) | refused by the panel (cause 4) | crossings on both bridge rows with the twins' one-piece forms 39010 / 39011, 39005 / 39006 (picture 05) |
| boulevard under the stock arch, along z (real panel) and along x | two-way crossings, the boulevard split in two runs at the deck (the panel refused the drag) | outer 39732 / 39693, middle 39714, median noses beside, 3 + 3 lanes (pictures 08, 09) |
| avenue and boulevard under the stock long suspension (state-2 deck halves) | | 39531 / 39510 and 39472 / 39494 / 39513 (picture 10) |
| avenue whose second row meets a statues column | (before: the other row was built) | plan refused: `drag across a bridge column at (46,11)`, Engineer's Report 0x285, nothing built |
| avenue under the stock rail viaduct (deck pair only beside the end ramp) | | refused with the reason (`r_udig`: the cut would move the ramp's vertex). A layout limit |

## 5. Other checks

| check | result |
|---|---|
| undo / redo (sc3undo test saves, real panel drag while paused) | `UNDO> entry 1 (road): 338 op(s), 0 failed`; save after undo byte-identical to before the drag, after redo byte-identical to after it (picture 06) |
| save, reload with the mods | `load: all 86 variant tiles restored`, both avenues one-way on load, every twin back in place |
| the same save in the stock game (`-Stock`) | twins load as the stock deck 88, halves 11204, columns 87 (the road under stops at the deck there, as with the two-way crossing) |
| lane edges (offline, `avlanes.check`, English and English-UK) | every exit of the statues, rail-deck and arch twins meets an entry of the 21700 half / 20700 outer / 20702 nose beside it: 28 of 28 OK |
| traffic | static: the twins' lanes are one-way straight (`uk_keep`), turn matrices straight only on both axes, LANEDENSITY evaluates every variant. Trips not measured in game |
| off switch | `SC3NETMOD_AVUNDER=0`: `368 avlx / 552 bvu line(s) not read`, crossings stay two-way, avenues two-way (picture 00) |
| netpack validate | both packages exit 0 (only the known "no rule RESULT" and "Collapse.txt group full" warnings) |
| texts | no new strings (refusals reuse `forcebridge.r_pier`, `r_ulook`, `r_uhigh`, `r_ulow`, `r_udig`) |
| multiplayer (static) | the pass after the crossings and the T reading decide from cells only; the drop preference is off in a session; the panel's red-row acceptance answers 0 in a session, so a session keeps the old refusal for rows under a bridge. Not run in a session |
| 1024 map | not run (no coordinate limit in the changed code: cell ints, row boxes of a few cells) |

## 6. Owner calls

1. Boulevards fit only under looks with three deck cells in a row (stock arch, long suspension). Under the decorated looks,
   the lamp viaduct, the plain stock bridge and rail viaducts the columns alternate with one or two deck cells, so a
   boulevard is refused at the column (the rule of 2026-12-06: never on a column cell). Keep, or allow wider gaps in
   those layouts?
2. Ship `avenue_underpass_more` (+about 56 MB) in the release, or leave it optional (valleys get filled 2 units for an
   avenue / boulevard)?
3. The material looks (bridge_mat_*) still have no crossings at all (underbridge3's open call), so no twins either.

## 7. Pictures (`owner_shots/`, JPEG 1400 px, 4 views each; local, never commit)

| file | what |
|---|---|
| 00_BEFORE_avenue_under_stock_arch_switch_off | the arch case with the switch off: two-way crossing, two-way avenue |
| 01_avenue_under_statues_x | avenue along z under a statues bridge along x |
| 02_avenue_under_lamp_viaduct_valley_filled | avenue under the lamp viaduct where the ground was 2 below the deck (filled to drop 2) |
| 03_avenue_under_statues_z | avenue along x under a statues bridge along z |
| 04_two_single_roads_join_under_lamp_viaduct | two separate road drags that join into a one-way avenue through the crossing |
| 05_real_panel_avenue_under_onepiece_statues_avenue_bridge | real Road panel: avenue under a one-piece statues avenue bridge |
| 06_real_panel_avenue_under_statues_after_undo_redo | real panel avenue after undo and redo |
| 07_avenue_under_stock_arch | avenue under the stock arch |
| 08_boulevard_under_stock_arch_z | real panel boulevard under the stock arch |
| 09_boulevard_under_stock_arch_x | boulevard along x under an arch along z |
| 10_avenue_and_boulevard_under_long_suspension | avenue and boulevard under the stock long suspension bridge |

## 8. Install / stage

The tree tested: a hard-linked copy of stage\src (`dev\avunder\src`) with bridge_underpass 0.5.0 (worktree folder with art)
copied in and `netpack.py install examples/avenue_underpass` (one rebuild, about 20 min). For stage\src: bridge_underpass
0.5.0 as underbridge3 notes, then copy `examples/avenue_underpass` WITH its art into `packs` and install it; the optional
package the same way. Art rebuild: `py -3.12 re/tools/netmod/ubav_art.py re/tools/netmod/examples --game <tree>` (about 50 s,
needs the bridge packages' art in the examples). Both DLLs changed: sc3netmod.dll and sc3resize.dll.
