# underbridge3: rail under rail bridges, road under the stock arch / long suspension, pier art (round 2026-12-10)

Owner, 2026-12-10: item 9 "can't place underneath tunnel rail" (owner_09), item 10 "this bridge doesn't let me place road
underneath" (owner_10, the stock arch bridge on land), item 11 "bridge pillar texture glitches when there's a road going
underneath" (owner_11, statues bridge).

Verdict: all three fixed and checked in game, 4 views, both axes. Code in the UNDER block of
`re/harness/src/sc3netmod_forcebridge.c` (switches `SC3NETMOD_UBRSAME`, `SC3NETMOD_UBTRIM`), package `bridge_underpass`
0.5.0 (340 new pieces in its grant), art kit `re/tools/netmod/ub_art.py`. Analysis: `re/analysis/FORCE_BRIDGE.md` 4h.

## 1. Causes

| item | cause | how it was found |
|---|---|---|
| 9 | `fbx_cross` (UNDER block) answered 0 for a rail drag on a RAIL deck: the same-network crossing existed for road only (FBSAME, round 3), there was no rail-under-rail art, and the rail predicate / column test covered road pieces only. The rail was laid on both sides of the deck with the stock dead ends 18000, and the deck 16002 / 16003 stayed: the "tunnel portals" of owner_09 are those dead-end sheds. A rail drag across a rail pier 90 / 91 also stopped instead of the column refusal | ub_lab before (`work/r_base.json`, main's build): rail under the rail viaduct "stops" on x and z, level and ends 1 apart; rail across pier 91 "stops". Picture 01 is owner_09 reproduced |
| 10 | the stock arch (18059..18070) and long suspension (11266, 11301..11304, 16048, 16050..16053) looks, reachable through the bridge chooser, had no crossing art: 0.4.0 shipped tier A only, so the drag was refused `r_ulook` | underbridge2 RESULTS section 6, confirmed by the code path |
| 11 | every column frame (piers 87 / 11265, towers 83 / 11275, rail piers 90 / 91, the decorated and viaduct columns, long towers 11300 / 16049, arch piers 18057 / 18067 / 18058 / 18068) rests at the occupant's height = the deck surface (its lowest pixel sits on the alt-0 footprint). A forced land bridge puts the deck surface 2 below the ground (`fb_deck_rule`), so a column reaches 2 or more units into the ground and its lower part lands on the cells in front of it. A road there is drawn in the first pass (draw flag 0x80), so the column paints over its kerb; the crossing cell is a sorted record, so it paints its road over the column. Result: the cut and the strip of owner_11 | frames measured (`ub_art.py`, every column at zoom 3: bottom 0.6..2.0 units below the cell's left vertex, the ground of a forced bridge 2 units above it); reproduced in game on the statues deck (picture 07, "before") |

## 2. Fixes

| part | what |
|---|---|
| rail under rail (UBRSAME) | a rail drag ACROSS a rail deck crosses it like a road under a road deck: before the drag the same checks (art for the look, one deck height, a drop within UBADJ, cut / fill), after it the crossing on the deck cell. The crossing is a RAIL variant of the deck piece (34512..34527 under 16002, 34544..34559 under 16003, drops 0..3, with the one-piece rail forms) at the deck's state, with train lanes straight on both axes: the deck's own line at its real height (1885 - 256 x drop; new VPATHATT curves, shapes 35990..35995, for drops 1..3) and the under line at the rail height (stock 44 curves). A rail drag across a rail pier is refused (`r_pier`); the Rail tool's cell test (predicate wrap, only inside FUN_10010731) reaches a rail deck / pier so the commit decides; a forced rail bridge over an existing rail straight 44 keeps it (order b). Without the mod the save shows the stock deck there |
| stock arch / long looks | tier B of `ub_art.py` in the slots LOOKS fixed: every arch and long deck (state 0, and state 2 for the long decks), road and rail under, the two deepest drops (arch 2 and 3, long 1 and 2: the UBADJ cut / fill reaches the rest, a valley under an arch is filled 2 units), no one-piece forms (98 pieces) |
| trimmed columns (UBTRIM) | after each crossing is written (both orders), each column beside it along the deck is swapped for the trimmed column of its look, cut = the lowest of its 4 vertices minus its height (1..3), at its own state and height, with the stock occupant calls. The trimmed frames are the column's own frames without the pixels under the ground at that cut. 22 columns x 3 cuts, one-piece forms for the 16 tier A columns (210 pieces, ids 35536..35880). SPB counts a trimmed column as its column look, so a one-piece avenue bridge keeps its merged twin columns (picture 08: SPB wrote 34394 / 34393 and 35702 / 35701) |
| slope ends beside a crossing (found) | SLE chose the slope pieces beside a crossing during the stock drag, while the deck cell was still a deck: 27007 / 27010 ("road ends here") at build, 11201 after a reload (measured: 4 cells differed after save / reload). `sle_run` now runs over the cross line right after the crossing is written; log `sle: under: (141,54) 27007/0 -> 11201` |

Ids (grant 34000..35999): 34512..34527, 34544..34559 rail under rail; 34576..35535 tier B slots (98 used); 35536..35887
trimmed columns (210 used); lane curve shapes 35990..35995. Free: the unused tier B slots, 35888..35989, 35996..35999.
Size: overlay 219 -> 256 MB (sprites +35 MB, art containers 147 -> 172); package art 90 -> 154 MB (not shipped).

The six material looks (bridge_mat_*, extras) still refuse with `r_ulook`: with their one-piece forms they need about 1,976
ids, the grant has 464 left. Owner call below.

## 3. Before / after (ub_lab.py on Roadless Paradise, funds topped up per case; data in `work/`, local)

| run | cases | result |
|---|---|---|
| before, main's build (`r_base.json`) | rail bridge x / z, level / ends 1 apart, rail and road under; statues and towers x / z | rail under rail deck: **stops** (8 of 8); rail across pier 91: **stops**; road under rail deck and road / rail under statues / towers: pass |
| after, release looks (`aA.json`) | 55: rail bridges (level, 1 apart, 2 apart, valley, x / z, rail and road under), statues / towers / obelisks / lamps (level, 1 apart, x / z, road and rail), statues 2 apart / valley | **50 pass**, every column beside a crossing trimmed (cut 2 level, 3 for ends 1 or 2 apart, none in a valley), rail pier refused. 2 not built: base-map occupant at (33,130) (the lab artefact underbridge2 noted). 3 multi-row cases not built: the lab's direct multi-row call path builds row 1 only on current main (below) |
| after, stock looks (`aS.json`, `aS2.json` with the final package size) | 50: arch / long / plain / suspension x / z, level / 1 apart / valley, road and rail; road under rail with a cut (SLE) | **48 pass** both times, columns refused; the 2 others are the same base-map occupant. Valleys under arch / long: filled to deck + 2 / + 1, crossing written |
| arch pier / long tower beside a crossing | 2 extra cross drags | 18057 -> trimmed 35828, 11300.2 -> trimmed 35796 (state kept) |
| regression on the final build (`aR.json`) | 14 (rail and decorated, x / z) | 14 pass |
| one-piece avenue bridge (real Road tool, Avenida + Forzar puente, posted messages), road under | statues avenue bridge, 2 rows | crossings on both rows, 4 columns trimmed, SPB forms on all 6 cells (picture 08) |
| 1024 map, Big One (`aBig92.json`) | rail bridge z with rail / road under, statues z with road / rail under | **4 pass**, columns trimmed, rail pier refused (picture 09) |
| real Rail tool drag across a rail deck (posted messages, `ft_r2.py`) | Roadless Paradise (11,11) | crossing 34520, column (10,11) trimmed; trains run on the viaduct over the crossing cells (no dip) and on the under line (picture 02) |

## 4. Other checks

| check | result |
|---|---|
| save, reload with the mods (3,964 lab cells) | 4 differences, all slope ends beside road-under-rail crossings with a cut (27xxx -> 11201 / 11202): the SLE cause above, fixed after this run (the build-time pass now lays the pieces the load pass lays) |
| the same save in the stock game (`-Stock`) | loads; every variant comes back as its base: rail-under-rail crossings as 16002 / 16003 (the rail under stops there, as a road under a road deck does), trimmed columns as 90 / 91 / 87 / 11265, tier B crossings as the stock decks |
| undo / redo of a rail-under-rail drag (`ft_r2.py undo`, sc3undo test saves) | redo byte-identical to the drag; after undo the crossing (11,11) and the trimmed column are back to 16002 / 90. One rail piece stayed: an aim-miss stub of ft_r2's aimed drag, laid before the drag in its own sc3undo entry (undotrace read the journal; the same happens on a plain rail drag) |
| multiplayer | the UNDER block runs in a session as before (mpforce); the rail-under-rail and trim decisions come from cells and terrain only, so every PC makes the same writes. Not run in a session |
| texts | no new strings (refusals reuse `forcebridge.r_pier`, `r_ulook`, `r_uhigh`, `r_ulow`, `r_udig`) |

## 5. Found on the way, not changed

1. **Lab multi-row path out of date.** On main, `ub_lab.py`'s multi-row cases (`sc3_force_bridge_batch(1)`,
   `sc3_force_span_rows`, slot +0xf0 per row) and `ft_r2.py rows` build row 1 only: row 2's commit returns 1 and never
   reaches fb_prepare. The real Road panel builds both rows (bridgeends2's driver, used here). Not a game bug as far as
   measured; the lab sequence misses a call the panel makes.
2. **Long-deck fragments on tree cells after a long lab session.** After about 50 forced bridges over trees and 60 view
   rotations in one game, some tree cells (SIMGEOM occupants) drew pieces of a long suspension deck over their palm, the
   same pixels after any camera path. Not this package: swapping my three pieces next to the site back to stock pieces
   left them, and the same city saved and reloaded with the same overlay showed none. [UNCERTAIN: mechanism; a freed
   sprite image reused by a later decode (the SPR_IMGREF refcount area) fits, not traced.] An earlier reading of mine
   (a 256 sprite-file limit) was wrong and is withdrawn.
3. **Rail trips at a rail-under-rail crossing.** SimTransit routes rail nodes with the ring scan, not the turn matrix, so a
   rail trip may step between the deck line and the under line at the crossing, as at a stock rail junction (LANEDENSITY
   honours road nodes only). The animated trains follow the straight lanes. Closing it would need LANEDENSITY for type-4
   nodes.

## 6. Owner calls

- Material looks (bridge_mat_*): keep refusing a road under them, or grant about 2,000 more ids for their crossings?
- Tier B ships without one-piece forms: a crossing inside a one-piece arch / long avenue bridge shows the plain deck on
  that cell. Adding the forms is about 500 pieces (+40 MB of sprites).

## 7. Pictures (`owner_shots/`, JPEG 1400 px, 4 views each)

| file | what |
|---|---|
| 01_item9_before_rail_stops_at_rail_deck | main's build: rail lines under the rail viaduct end in dead-end sheds at the deck (owner_09) |
| 02_item9_after_rail_under_rail_deck_x | rail and road lines pass under the viaduct, trains on both levels (the Rail panel of the test tool is open) |
| 03_item9_after_rail_under_rail_deck_z | the same along z |
| 04_item10_road_under_stock_arch | stock arch bridge with roads under it (two parallel roads became an avenue) |
| 05_item10_rail_under_stock_arch_z | rail under the stock arch along z |
| 06_item10_road_under_long_suspension_z | road under the stock long suspension bridge along z |
| 07_item11_statues_column_before_after | per view, before / after: the column beside the crossing now ends at the ground |
| 08_item11_road_under_statues_avenue_one_piece | road under a one-piece statues avenue bridge, trimmed twin columns stay merged |
| 09_1024_bigone_road_and_rail_under_rail_z | Big One: road and rail under rail viaducts along z |
