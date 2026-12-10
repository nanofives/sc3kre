# bridgeends2: avenue / boulevard bridge ends and deck lanes (round 2026-12-10, owner items 5 and 7)

Owner 2026-12-10, verbatim: item 5 "entrance of 2 road bridge is not following avenue style" (owner_05), item 7 "also the
third lane and the median is not well-positioned" (owner_07). Branch child/bridgeends2 from main 4539d678. Pictures:
`verify/bridgeends2/owner_shots/` (local, never committed).

## Verdict

Fixed, three causes:

1. **Avenue ends (item 5).** A drag from open ground onto a forced bridge has exactly FORCEBRIDGE's 4 approach cells
   per end, all inside the drag: U-turn row, 11201 / 11202 slope row, 31 / 32 slope row, ramp. There is no flat row.
   AVB wants its merge / split pair on the first flat straight row in from the ramps and found the U-turn row there.
   It refused both ends. Log: `forward end bridge ramps (99,90) 32404 / (99,91) 32404: the row 3 in (11203 / 11203) is
   not a straight half`. So the band stayed stock two-way, and ABT had no transition piece to dress the slopes either.
   **Fix AVBSHORT** (`sc3netmod_avl.c`): when the slope rows reach the band's other end and that end is the stock U-turn
   pair, the bridge end is accepted with no transition row. The cells then get what any AVB end gets: the U-turn
   converts (21701), avenue slope rows get their one-way halves, plain road slope rows stay stock with AVB HOP.
2. **Boulevard ends (item 7, land).** Same geometry, 3 rows: cap column 11203 / 39 / 11203, then the slope columns,
   then the ramps. BVB takes the slope columns off the run, which left the run with 1 column. That is under
   BV_MIN_COLS, so BV dropped it silently (no `bv:` line for the edit at all). **Fix BVBSHORT** (`sc3netmod_bv.c`): a
   run BVB cut down to 1..3 columns converts when nothing lies past its other end and nothing lies beside it up to
   the ramps. 1 column gets BV's cap pieces; 2 or 3 columns get the cap, (a middle column,) and BVB's transition
   column.
   **ABT** takes AVL's U-turn or BV's cap as the end piece past the slopes. It also now plans over AVL's re-run boxes
   (see "Seen on the way").
3. **Deck markings (item 7, "third lane and median").** `spbridge_art.MEDIAN_D` 0.045 put the middle row's two median
   lines at 0.455 / 0.545 of the cell. So each direction's third lane (outer row 0..0.16 plus middle row 0..0.455) was
   0.615 of a cell wide against the land boulevard's 0.32, and the median was a thin double line in the centre. The
   land middle row 20701 has its median edge lines at 0.2 / 0.8 (bridgelanes RESULTS 1). MEDIAN_D is now 0.30.
   Measured on the rebuilt deck 88 mask 3: lines at 0.19 / 0.79. The third lane is now 0.36 wide. Only middle-row
   (mask 3) art changed, in every package.

I made the fix a real one-way conversion, not a look-only twin, because the owner turned off AVP's look over two-way
lanes on 2026-11-09 ("cars drive opposite to the lane").

## Before / after (dev\bridgeends2\tree, Roadless Paradise lab = bridgelanes' bl_lab.sc3, posted input / game calls)

Cases: an avenue (x 96..112, z 99/100) and a boulevard (x 96..112, z 94..96), each dragged with Force bridge on from
open ground to open ground with dead ends. The family is decorated statues, span 9 (the bridgepick default). The same
drags ran in both games. Before = the same DLL with `SC3NETMOD_AVBSHORT=0 SC3NETMOD_BVBSHORT=0 SC3NETMOD_ABTSHORT=0`
and the released tables / art (= main's behaviour).

| cells (west end, x 96 / 97 / 98) | before | after |
|---|---|---|
| avenue z 99 | 11203.3 / 11202.2 / 32.2 | 21701.3 (AVL U-turn) / 21725.2 (one-way slope half) / 21731.2 (ABT twin) |
| avenue z 100 | 11203.2 / 11202.2 / 32.2 | 21701.2 / 21724.2 / 21730.2 |
| boulevard z 94 / 95 / 96, x 96 | 11203.3 / 39.2 / 11203.2 | 20706.2 / 20705.2 / 20704.2 (BV cap) |
| boulevard x 97 / 98 | 11202.2 / 32.2 on all 3 rows | 33609 / 33611 / 33610 and 33603 / 33605 / 33604 (ABT, middle row mask 3) |

The east ends mirror this (x 110..112). Pictures (4 views each): `01_owner05_07_both_bridges_z3_BEFORE/AFTER.jpg`,
`02_west_ends_z4_BEFORE/AFTER.jpg`, `04_east_ends_z4_BEFORE/AFTER.jpg`. Offline sheet of the 3-row deck
(plain and long, 4 views, zoom 4, 0.3.0 vs 0.4.0): `03_deck_median_offline_before_after.jpg`.

## Checks

| check | result | evidence (dev\bridgeends2\work) |
|---|---|---|
| avenue along z (x 114/115, z 76..92) | U-turns 21701, one-way 11201 halves 21722 / 21723, 31 twins 21728 / 21729, one-piece deck, both ends | s2_z.jsonl, `05_*` |
| boulevard along z (x 109..111, z 108..124) | caps 20704..20706 at both ends, slope twins 33600..33608 (middle row 33602 / 33608 = mask 3), deck middle row on mask 3 forms 32445 / 32451 / 32457 | s2_zb.jsonl, `06_*` |
| another family: avenue span 14 (x 103..124, z 125/126), towers bridge | both ends converted as above | susp.jsonl, `08_*` |
| save / reload (full map, 192 x 192) | 1,433 network cells, **0 differences**; load restored 1,110 variant tiles, ABT 76 wanted / 0 written, BVBSHORT logged its 4 capped ends | full_presave / full_reload2.jsonl |
| stock game (`-Stock`), same save | 1,433 cells, 0 ids >= 20000; bridges as stock pieces, avenue ends as 11203 / 11202 / 32, boulevard caps as 43 (BV saves all its caps as 43) | full_stock.jsonl |
| off switches (the 3 above = 0), same save | 78 cells given back to stock (29 / 31 / 32 / 39 / 11201 / 11202 / 11203 / 11204), every one inside the short-end areas, 0 elsewhere | diff_off.txt |
| regular lab load (bl_lab.sc3): before vs after | identical load counters: 844 variants restored, ABT 38 / 38, SPB 29 runs 29 paired, AVL 15 bands | before_game.log, after1_game.log |
| old save with old one-piece ids (bridgelanes' bl_lab_after.sc3, 2026-12-08, 121 mask-3 cells) | loads as bridgelanes recorded it: 856 restored, ABT 35 / 0, SPB 29 / 29; the boulevards draw the new median (the deck lines meet the land median's edge lines) | `07_regular_*` |
| land avenues without a bridge (condition 4) | 17-cell avenue z 90/91, 3-cell x 100..102 z 104/105 (21701 / 21700 / 21701), 2-cell x 106/107 (stays 11203 pair): same cells in the before and after games | land_before.jsonl, s2_x.jsonl |
| sc3netmod.dll | 701,952 bytes, `sc3dev build bridgeends2 -Mods sc3netmod`, 0 errors | |
| `netpack.py validate` | bridge_onepiece, avenue_bridge, bridge_deco_statues: exit 0, only the known warnings (no rule RESULT places ..., Collapse.txt group full) | validate_*.log |

Not run (static only):
- **sc3undo** of a short end. undotrace owns undo of avenue / boulevard bridges this round. My blocks write in the
  same retile pass as AVB / BVB / ABT, so an undo's replay runs them as it runs those.
- **1024 map.** The new code runs inside the existing per-band (AVL) and per-run (BV) decisions. ABT's box grows only to
  AVL's own re-run boxes.
- **Multiplayer.** The new code writes derived state from the cells in the retile pass, like AVB / BVB / ABT, so each
  PC writes the same pieces. The three switches are `SC3NETMOD_*` and the session's env check compares them.
- **Families on land in game:** statues (span 9) and towers (span 14) only. The rules are family-agnostic (avb_ramp:
  16067 / 18051 / 18052 along x, 16070 / 18050 / 18053 along z, and their variants). The art change covers every
  family (table below). Plain / arch / suspension / long forms were checked offline (sheet 03, deckx cross-sections).

## Seen on the way (fixed in this stream)

- **Reload dropped the 1-column caps.** In the first reload, 36 cells came back stock. BVB's own load rule (bvb_end)
  wants merge / split / middle pieces on the transition column, and in the 1-column case that column holds the cap.
  So the end was refused before BVBSHORT saw it, and BV gave the caps back to 11203 / 39. Fixed: bvb_end's load rule
  also accepts the three cap pieces there (`bvbs_capped`). After the fix: 0 differences (row above).
- **ABT missed cells that BV converted outside the edit box.** An edit's BV window growth converted the lab's older
  boulevard at row 65 (its land ends are cap + transition + slope: the new 2-column case). AVL re-ran there, but ABT
  planned only over the edit box, so slope column 72 stayed a plain 32 until the next load. Fixed: ABT plans over the
  union of the edit box and AVL's re-run boxes. After the fix, column 72 holds 33603 / 33605 / 33604.
- Row 65 (x 70..97) is a boulevard with short land ends. On main it stays stock even after an edit, because BV refuses
  the 2-column run. bridgelanes U-089 (a suspension boulevard end that went back to stock in that lab) may be this
  case. Not verified.
- Test artefacts, not code: an FB_OK posted click with no window up builds a 1-cell road stub. The stubs (109,105..106),
  (123,97..100) and (111,119..120) came from that and were bulldozed, except (109,105..106), which sits in both the
  before and after games. Also, an avenue drawn next to a boulevard's cap makes BV give that cap back to stock (its
  "touches road" rule, as for a land boulevard). That is what happened to the z boulevard's south cap when the towers
  avenue was drawn at z 125.

## Rebuilt art (gitignored; only these variant folders changed, every other file byte-identical by sha256)

| package | version | variant folders changed | files | ids |
|---|---|---|---|---|
| bridge_onepiece | 0.3.0 -> **0.4.0** | 46 (every mask 3) | 515 | 31002 31005 ... 31137 (id % 3 == 2) |
| avenue_bridge | 0.4.0 -> **0.4.1** | 5 | 56 | 21747 33602 33605 33608 33611 |
| bridge_deco_lamps | 0.1.0 (unchanged) | 4 | 48 | 32042 32045 32048 32051 |
| bridge_deco_obelisks | 0.1.0 | 6 | 72 | 32642 32645 32648 32651 32654 32657 |
| bridge_deco_statues | 0.1.0 | 6 | 72 | 32442 32445 32448 32451 32454 32457 |
| bridge_deco_towers | 0.1.0 | 6 | 72 | 32242 32245 32248 32251 32254 32257 |
| bridge_mat_arch_green | 0.1.0 | 16 | 165 | 31742 31745 ... 31787 (step 3) |
| bridge_mat_arch_steel | 0.1.0 | 16 | 165 | 31642 31645 ... 31687 |
| bridge_mat_long_green | 0.1.0 | 14 | 166 | 31342 31345 ... 31381 |
| bridge_mat_long_grey | 0.1.0 | 14 | 166 | 31242 31245 ... 31281 |
| bridge_mat_susp_concrete | 0.1.0 | 14 | 160 | 31442 31445 ... 31481 |
| bridge_mat_susp_redbrick | 0.1.0 | 14 | 160 | 31542 31545 ... 31581 |
| bridge_viaduct | 0.1.0 | 4 | 48 | 31812 31815 31818 31821 |

Every changed folder is a mask-3 (middle row) one-piece form; checked against each package's `spb` lines. The
derived manifests are byte-identical. No ids, tables or manifests' variant lists changed: the installed tables are
byte-identical to the release's.

- Built art (the only copies): `dev/bridgeends2/wt/re/tools/netmod/examples/<package>/art/`. Copies taken before the
  rebuild: `dev/bridgeends2/art_before/`.
- Installed and tested: `dev/bridgeends2/src` (a hard-linked copy of stage\src). bridge_onepiece and avenue_bridge went
  through netpack uninstall + install. The 4 decorated packages had their changed folders replaced link-safe (unlink,
  then copy) and one `netpack.py remanifest`. stage\src is untouched (checked: its 32442 frame still differs from
  src's). bridge_mat_* and bridge_viaduct are not in stage\src, so they were rebuilt only.
- Into MAIN after the merge: copy those `art/` folders into the worktree examples, then for stage\src:
  `netpack.py uninstall` + `install` of bridge_onepiece and avenue_bridge, and the 4 decorated packages (or replace
  their changed folders and remanifest once, as here: one rebuild of the outputs for all 4 packages, where uninstall
  + install is two rebuilds per package. Here uninstall took 13 min and install 11 min for bridge_onepiece).

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece      # 75 s
py -3.12 re/tools/netmod/approach_art.py build re/tools/netmod/examples/avenue_bridge        # 8 s (needs art/11204, art/20700)
py -3.12 re/tools/netmod/bridgemat.py build all ; py -3.12 re/tools/netmod/viaduct_art.py build ; py -3.12 re/tools/netmod/deco_art.py build all
```

## Owner calls

1. Boulevard deck median: plain asphalt between the two solid lines at 0.2 / 0.8 (built). The land has grass and trees
   there. A hatched median is the alternative.
2. The divider between a direction's 2nd and 3rd lane on the deck is still the outer row's solid line at 0.16. The
   land has a dashed line at 0.12 (bridgelanes owner call 3, unchanged).
3. A city saved before this build keeps its short ends stock on load (the AVB / BVB load rule). A road edit next to
   them converts them.
4. Derived package versions (bridge_mat_*, bridge_viaduct, bridge_deco_*) are still 0.1.0 although their mask-3 art
   changed again. Bump them so an update reinstalls them? (bridgelanes owner call 4.)
5. Short ends have no merge / split row, so on the slope half next to the ramp the median lane meets the ramp's other
   direction's slot. Routing is one-way per bridge row. Only the car sprites change lane there.
