# bvdeck: boulevard bridge decks with 3 lanes, trees on the slopes, 2 / 3 lanes of traffic on one-piece decks

Round 2026-12-11, owner items 3 and 4 and the known issue "On a one-piece avenue bridge cars use one of the two painted
lanes of their direction". Branch child/bvdeck from main cb040560. Pictures `verify/bvdeck/owner_shots/` (local, never
committed). Lab: `bvd_lab.sc3` = bridgelanes' `bl_lab_after.sc3` (Roadless Paradise, 29 parallel bridge runs of every
family, saved 2026-12-08 by the merge-mode build).

## Causes

1. **Item 4, deck markings.** The one-piece deck forms of masks 1 / 2 are shared by avenue rows and boulevard OUTER
   rows. On land they differ: the avenue half 21700 has a solid median-side line at 0.16 of the cell, the boulevard
   outer row 20700 a DASHED third-lane divider at 0.12 (measured on 20700's frames, 4 views, zoom 4: divider 0.10..0.14,
   centre dashes 0.48, curb line 0.82). The deck drew the avenue's solid line on every row, and the middle row (mask 3)
   as asphalt between two lines at 0.2 / 0.8. Per direction that reads: lane, dashes, lane, solid line, then about one
   cell of unmarked asphalt: "2 lanes and lanes without markings".
2. **Item 3, no trees on the slopes.** ABT's middle-row slope twins (33602 / 33605 / 33608 / 33611) and BVB's 21747 draw
   asphalt and two lines. Their lanes are the stock slope's (z 80 / 175 = 0.31 / 0.68 of the cell, because BVB's 21747
   squeezes the middle's third lanes from z 14 / 241 into the stock ramp slots), which is where the land median's grass
   and trees stand (0.27..0.73). Trees there would sit on the cars' path, so the trees need the lanes moved too.
3. **Known issue.** Every one-piece form copies its stock base's lanes (`trblkatt: copy_base`): one lane each way per
   row (x decks: +x z 80, -x z 175). AVB's 21743 and BVB's 21745 / 21746 merge the two land lanes into the one slot of
   their direction before the ramp. A form's lanes are fixed per id, and the same forms also serve parallel bridges
   whose land bands AVL / BV refuse (two-way rows), so one-way decks need their own ids and a rule that picks them.

## Fix (orchestrator approved 2026-12-10; grant 43000..44499, NETPACK.md 11)

### New one-way form set (existing ids untouched)

Per one-piece piece, 5 new ids `43000 + 5 * slot + kind` (kind: avenue row side A open, side B, boulevard outer row A,
B, boulevard middle); the derived packages in their own blocks.

| kind | art | lanes (owlanes.py) |
|---|---|---|
| avenue row A / B | today's mask 1 / 2 art (same png folder) | both lanes one way, median on the open side: the curb slot keeps the stock lane, the median slot gets it reversed |
| boulevard outer row A / B | mask 1 / 2 with the open side's solid line replaced by 20700's dashed divider, taken pixel by pixel at the same deck point (bvdeck_art.outer) | as the avenue row |
| boulevard middle | mask 3 with 20701's median lines and grass laid on the deck at the same deck point, 20701's two trees in layer 1 raised by the deck height under each tree's foot (bvdeck_art.middle / trees); grass without trees on the tower cells and arch spans / pylons (the trees grew into the legs and trusses) | the stock lanes moved to the third-lane slots z 14 / 241 (20701's), same directions |

New curves: 13 straight shapes 44400..44412 (deck height 1806, ramps 0 -> -512, gentle slopes 0 -> -256); their 4
library rotations cover the x and z pieces, and the reverses give English-UK (which holds every curve reversed) its
forward copies. No path keys, `mirror_uk: false`, turn matrices one way (high = transpose of low) or two-way (middle).

### Who picks them (sc3netmod.dll, one switch SC3NETMOD_OWDECK=0)

- **AVB** (sc3netmod_avl.c): an accepted avenue bridge end becomes end kind 12, ONE-WAY, when `owb_capable` (the two
  bridges are twin runs, every cell has its one-way form: a crossing under the deck has none) and the band past the far
  ramps converts too (`avl_band_ok`, the bridge end taken as a join). Kind 12 writes no merge / split: the transition row
  stays a plain one-way half and the plain slope rows (31 / 32) convert to avcore's one-way slope pieces like any band
  row. At a city load only when both ramps already hold one-way forms (a city saved in this mode).
- **BVB** (sc3netmod_bv.c): the same for a boulevard end (`bv_takes` on the far side's transition column). One-way mode
  writes the normal boulevard pieces on the transition column (no merge / split / squeeze, the median does not end in
  a nose), the sloped outer (boulevard_slopes 27100..27107) on the outer rows of the slope columns and new twins
  33612..33615 on the middle row (art = boulevard_slopes' sloped middle 27108..27111: grass median and trees on the
  slope; lanes = third lanes kept at 14 / 241; `bvbw` lines, avenue_bridge 0.5.0).
- **SPB** (sc3netmod_spbridge.c, OWB): writes the one-way forms on a bridge group only when every row is marked
  one-way at both ramps (AVB / BVB set the marks) and the land cell past each ramp holds a one-way piece. Anything else
  gets the masks 1..3 forms exactly as before. A group with one-way marks on one side only (an edit changed one side)
  re-decides its marked ends once in the same pass (heal).

## Game checks (posted input / game calls only, windowed, my own trees, PIDs I started)

Two games side by side: BEFORE = the release build (stage\release's sc3netmod.dll + release tables, `dev\bvdeck\tree`),
AFTER = this build (`dev\bvdeck\inst\sc3netmod.dll` 726,016 bytes + `dev\bvdeck\src`'s tables in `dev\bvdeck\treeN`).
Same city files, same edits (road re-drags over existing cells, `nb_drive.py build 1 ... --slot`). Dumps in `work/`.

| check | result | evidence |
|---|---|---|
| old save loads unchanged (condition 2) | lab (saved by the merge-mode build): 1,211 road cells, **0 differences** BEFORE vs AFTER; SPB load pass 29 runs, 0 written | work/base_load.jsonl, new_load.jsonl |
| edits, avenue arch over water (z 43 / 44) | AVB end kind 12 at both ends ("bridge, one-way deck"); transition rows 21700 (no merge / split), slope rows avcore's one-way 21724 / 21725 and 21720 / 21721, ramps and decks one-way forms 43080..43211 with each row's median on its open side | sc3netmod.log, owner_shots/03 |
| edits, long suspension boulevard forced on land (z 133..135) | BVB one-way at both ends: transition column 20700 / 20701, slope columns BVS sloped outer + 33613 / 33615 (trees), ramps and decks 43142..43224 | owner_shots/01, 02 |
| fallback stays as today (condition 1) | after the 3 edits: 313 cells differ from BEFORE, **all inside the 4 bridges that converted**. The arch boulevard whose far end is not a boulevard: **0 differences** (merge mode, old forms). Bridges no edit reached keep merge mode. A new avenue pair over the river whose east end AVL refuses: west end in merge mode, old forms (log `ends: U-turn / bridge`) | work/base_edit.jsonl, new3_edit.jsonl |
| crossing under a deck (condition 1) | static: `owb_group_forms` refuses a group with any crossing look (`g_spb_xst`), so the whole bridge keeps merge mode and the old forms. No lab with a crossing under an avenue bridge was run | sc3netmod_spbridge.c |
| save / reload | save: 856 variant tiles written as base; reload: 856 restored, **0 differences** in 1,212 road cells | new_presave.jsonl, new_reload.jsonl |
| stock game on that save (sc3winonly only) | 1,212 cells, 0 ids >= 20000; the 294 one-way form cells load as their stock bridge pieces | new_stock.jsonl |
| SC3NETMOD_OWDECK=0 on that save | one-way ends refused at load (stock two-way, as AVB's own off switch does), 0 one-way forms left, decks back to masks 1..3 | new_owoff.jsonl |
| cars in both lanes | roadmenu's traffic town (`avb_town_final.sc3`), forced avenue pair x 48..54, re-drag of its west end, camera on the bridge, 240 s at speed 4, car positions (`hwcars_tracks.py`, `owlanes_tracks.py`). BEFORE: eastbound 34 cars, **100%** of samples in one lane (row z 23, slot 0.31). AFTER: eastbound 17 cars, **59% / 41%** in the row's two lanes (0.31 / 0.65). Westbound: 2 cars BEFORE, 1 car AFTER (too few to show its second lane) | work/tracks_town_*.json, owner_shots/04 |
| boulevard traffic | not measured: no lab city has street cars on a boulevard bridge (the lab's long boulevard had 0 cars in 3 minutes with the camera on it). Static: lane specs + seams below | |

The two bugs found in game and fixed: (1) the heal re-decide ran under the predicates' recursion guard, so it always
chose merge mode; (2) an AVL / BV re-run box can reach a bridge end whose deck lies outside SPB's pass box (the
arch-boulevard edit turned the east ends of two avenue bridges one-way and SPB never saw them): a ramp whose mark
changes now widens SPB's box, so the heal converts the other end in the same pass (log `OWB edit: ... re-deciding`).

## Offline checks

- Lane specs: `py -3.12 -m netmod.owlanes check`: 1,638 compiles (46 pieces x 5 kinds + 4 slope twins, 7 languages),
  0 failures. Curve directions and heights listed per lane for 88 / 11271 / 18051 / 18050 in English and English-UK.
- Seams: `py -3.12 -m netmod.owlanes_seams`: land half - ramp - deck - deck - ramp - land half, both axes, both median
  sides, avenue and boulevard middle, English and English-UK: 60 seams, 0 problems (the same chains with A / B swapped:
  64 problems, so the check discriminates); boulevard slope twins between 20701 and the middle ramp: 32 seams, 0 problems.
- Art: every existing art file byte-identical (bridge_onepiece 5,160, derived packages 17,384, avenue_bridge 308).
- `netpack.py validate` bridge_mat_long_grey, bridge_viaduct: exit 0, only the known warnings (no rule RESULT places
  ..., Collapse group full). Install (remanifest of 6 packages into `dev\bvdeck\src`): exit 0, same warning kinds.
- `sc3lang.py check`: 894 keys, 0 missing (no text added; names are package variant names).

## Rebuilt package art folders (gitignored, the only copies: `dev/bvdeck/wt/re/tools/netmod/examples/<package>/art/`)

| package | version | new art folders | new ids | lanes files |
|---|---|---|---|---|
| bridge_onepiece | 0.4.0 -> 0.5.0 | 138 (bvoA / bvoB / bvm of 46 pieces) | 43000..43229 (230; avenue rows reuse art/310xx) | 20 ow_*.lanes.json |
| avenue_bridge | 0.4.1 -> 0.5.0 | 4 (33612..33615) + copies 20701, 27108..27111 | 33612..33615 | 4 bvbw_*.lanes.json |
| bridge_mat_long_grey / long_green | 0.1.0 -> 0.2.0 | 42 each | 43300.. / 43400.. (70 each) | 20 each |
| bridge_mat_susp_concrete / susp_redbrick | 0.1.0 -> 0.2.0 | 42 each | 43500.. / 43600.. (70 each) | 20 each |
| bridge_mat_arch_steel / arch_green | 0.1.0 -> 0.2.0 | 48 each | 43700.. / 43800.. (80 each) | 20 each |
| bridge_viaduct | 0.1.0 -> 0.2.0 | 12 | 43900..43919 | 20 |
| bridge_deco_lamps / towers / statues / obelisks | 0.1.0 -> 0.2.0 | 12 / 18 / 18 / 18 | 43920.. / 43950.. / 43980.. / 44010.. | 20 each |

Installed and tested: `dev/bvdeck/src` (hard-linked copy of stage\src; bridge_onepiece, avenue_bridge and the 4
decorated packages by copying their new files and one `netpack.py remanifest` of the 6, 18 minutes). stage\src
untouched. Overlay size added by the 6 installed packages: **+28.9 MB** (356.7 -> 385.6 MB, mostly 4E3D00xx_netpack.DAT
sprite records); installed packs folder +19 MB. The bridge_mat_* / viaduct packages are not in stage\src (not measured).
Into MAIN: copy the art folders above into the examples, then for stage\src the same: copy new files into the 6
installed packs and one remanifest (or uninstall + install).

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece      # 2 min 15 s
py -3.12 re/tools/netmod/approach_art.py build re/tools/netmod/examples/avenue_bridge        # 9 s (needs art/20700, 20701, 27108..27111 copies)
py -3.12 re/tools/netmod/bridgemat.py build all ; py -3.12 re/tools/netmod/viaduct_art.py build ; py -3.12 re/tools/netmod/deco_art.py build all
```

## Seen on the way (not changed)

- **BV's own sloped middle has the wrong lanes.** boulevard_slopes 27108..27111 copy the stock slope's lanes (z 80 / 175)
  while the flat middle 20701 runs its third lanes at z 14 / 241: `avlanes.check(20701, 32)` finds 3 unmatched lanes.
  So on every boulevard slope (not only at bridges) the middle row's lanes break. My twins 33612..33615 carry the right
  lanes; giving 27108..27111 the same lane specs (`owlanes.slope_mid_spec`) would fix it everywhere (owner call 4).
- The lab's long boulevard has such a slope column at x 97, just before the bridge's transition column.

## Owner calls

1. Trees on the bridge decks: the middle row of a boulevard bridge now carries the land median (grass + trees). Trees
   are left out on tower cells and arch spans; the arch and long-suspension ramps have no layer 1, so grass only there.
   Keep, or grass only everywhere (`bvdeck_art.TREES`)?
2. A bridge converts to the one-way forms on the next road edit near either end (old cities load unchanged). The edit
   also re-decides the far end in the same pass. OK as the rollout?
3. With a crossing under the deck the whole bridge stays in merge mode (old forms, one lane per direction). One-way
   crossing forms would need ids outside 43000..44499 (matunder / avunder area).
4. Fix BV's sloped middle lanes (27108..27111, above) in boulevard_slopes?
5. Derived package versions are bumped to 0.2.0 (they gained ids and lines), which also settles bridgelanes owner call 4.

## Multiplayer

The one-way decision is derived state, computed in the retile pass from the cells (marks, predicates, heal), like
AVB / BVB / SPB, so each PC writes the same pieces. Both PCs need the same packages (PACKCHECK compares the tables) and
the same SC3NETMOD_OWDECK (the env check compares SC3* switches). Not run.

## Not run (static only)

sc3undo of an edit that converts a bridge; a 1024 map (the mark bitmap is 1024 x 1024 like AVB HOP's); a boulevard
over water (the art and lanes are the same pieces as on land; the lab's river bank was not flat enough for three
twin rows); boulevard traffic.

## Incident (fixed in this stream)

`netpack.py remanifest` copied each new manifest INTO the installed file (`shutil.copyfile`). `dev\bvdeck\src` is a
link_tree copy of stage\src, so the 6 remanifested packages' manifests were rewritten through the hard links in
stage\src and every tree linked to it (2026-12-10 19:31, reported by matunder ~20:10: its install failed the schema
check on `bvbw`). Restored ~20:15: my copies unlinked, the original bytes (git HEAD, sha256 equal to the ledger's) written
back into the shared files; all 38 stage\src manifests match their ledger again. Overlay, tables and ledger were not
written through links (netpack replaces those files). `remanifest` now unlinks before copying (netpack.py).
Pre-existing, not from this stream: 11 stage\src overlay files differ from its ledger (BUILDFAM.IXF,
OccupantAttribs_Korea.IXF, CSAttrib_Korea.IXF, SC3StringsNetpack.IXF x 8, mtime 2026-12-10 15:45).
