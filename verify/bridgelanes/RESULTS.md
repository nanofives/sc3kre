# bridgelanes: avenue / boulevard markings on one-piece bridges (round 2026-12-06 part 5)

Owner 2026-12-08: "veo que las líneas blancas que indican 2 carriles en una avenida no se están pasando al puente, no
parece algo continuo, y tampoco con 3 caminos". Branch child/bridgelanes (from main 97fcc688). Packages
`bridge_onepiece` 0.3.0 and `avenue_bridge` 0.4.0, new block ABT (`sc3netmod_abt.c`), derived packages rebuilt.

## Verdict

An avenue or a boulevard now reads as one road from the land, over the slope cells, the ramp and every deck cell, and
off the other end: white dashed lane lines with the land's phase, the inner solid lines run on, no yellow line and no
sidewalk anywhere between the land road and the deck. Two causes, both fixed:

1. **Deck art.** Every one-piece form kept each row's stock yellow centre line. Now the land avenue's white dashes
   (masks 1 / 2) or a two-line median (mask 3, boulevard middle row). Ramps, curb pieces and long decks also get back
   the inner solid line the earlier cut had removed. All 4 families, both axes, 4 views, 5 zooms.
2. **Land cells between the road and the ramp** (orchestrator: take it on in this stream). AVB leaves the plain road
   slope next to the ramp stock: 1 cell per row with a yellow line and sidewalks. BVB leaves the transition middle
   cell drawn as a plain road and 1 to 3 slope columns stock: 3 plain roads with sidewalks between them before every
   boulevard bridge. New block ABT writes look-only twins there. They keep the stock lanes, so traffic on those cells
   is unchanged.

Not done: cars still drive one lane per row on the deck (point 5 below, owner call). An avenue along z was checked
static only (a boulevard along z was checked in game).

## 1. Measured before changing (top-down unwraps of the frames, zoom 4, all 4 views)

`owner_shots/00_cross_sections_zoom4.jpg`: land avenue half 21700, boulevard outer 20700 / middle 20701, stock slope
32, the ramp and deck forms of 0.2.0 and 0.3.0. Cell fraction across the row (128 columns):

| piece | solid edge lines | centre line | other |
|---|---|---|---|
| land avenue half 21700 (avenue_lanes' 11204 art) | 0.16..0.18 (median side), 0.83..0.85 (curb side) | white dashes 0.47..0.52, 4 per cell, dash 0.375 of the 0.25 period, centred (`lanelines.py`) | grass + curb 0..0.14 on the median side, sidewalk 0.88..1 |
| stock deck 88 / 11271 | 0.15..0.17, 0.81..0.84 | yellow 0.46..0.51 (7 columns) | railings 0..0.1 and 0.9..1 |
| 0.2.0 deck forms 31003 / 31005 | both kept (open side too) | yellow | open side asphalt to the edge |
| 0.2.0 ramp forms 31000.. | open side: none (the cut fills 0..0.24 with asphalt) | yellow | |
| boulevard outer 20700 | outer 0.84 | dashes 0.5 and the extra lane's divider at 0.12 | |
| boulevard middle 20701 | 0.2, 0.8 | none | grass median 0.27..0.73 |
| stock slope 32 (next to the ramp) | 0.16, 0.84 | yellow 0.5 | sidewalk on both sides |

So the deck and the land avenue have the same line positions within 0.01 to 0.03 of a cell. Only the centre line
differs (yellow vs dashes). The land joint showed, in order: land avenue (dashes, median trees), AVL's slope half,
one stock 32 (yellow, sidewalk triangles), the ramp (yellow), the deck (yellow per row). Before pictures:
`owner_shots/01..08` top row, raw frames `work/before/`.

## 2. What changed

### Deck art (`spbridge_art.lane_paint`, `bridge_onepiece` 0.3.0, ids unchanged 31000..31137)

- masks 1 / 2 (avenue rows, boulevard outer rows): the yellow footprint (its own pixels plus their anti-aliased edge,
  fitted per frame on the deck plane) becomes `lanelines.white` dashes where `lanelines.dash_on(along)` holds (zoom 2
  and up), else lane asphalt reflected from beside the line. `dash_on` is symmetric inside a cell, so any state and
  direction meets the land road's dashes (same phase as 21700 across the land-to-bridge joint, checked in the joint
  pictures). Zoom 0 / 1: asphalt (the land has no line there).
- the open side's solid line at 0.16 is painted where the strip has none (sampled along the cell: under 30% white).
  That is the ramps 18051 / 18050 / 18052 / 18053 / 16067 / 16070, the arch approach decks and the long deck pieces.
- mask 3: two solid white lines at c0 -+ 0.045 (width 0.024) and the row's own edge lines at both open edges replaced
  by the asphalt 0.14 further in.
- Middle of an avenue deck: plain asphalt between the two inner solid lines (0.32 of a cell, the land median is 0.28
  wide between its lines). Kept from 0.2.0 (owner call below).

### Land cells (`sc3netmod_abt.c`, `avenue_bridge` 0.4.0, `approach_art.py`)

- ABT runs in `avl_pass` after AVL / BV and AVP. It keeps its cells out of AVP's give-back loop (one added check in
  `avp_run`), and writes a twin on a stock road slope cell (31 / 32 / 11201 / 11202) when, along one axis, past
  slopes only, there is a road bridge ramp, and the other way the first other cell is an AVB / BVB transition piece
  (an accepted bridge end).
- Avenue: the twin of the one-way slope half AVL would write for the transition cell's travel side (`avl_dir`,
  `avl_cross_want`): avenue_lanes' existing look twins 21728..21731. No new ids.
- Boulevard: new twins 33600..33611 (grant 33600..33799; slot = 3 i + mask - 1, i = 31, 32, 11201, 11202), line
  `avla <twin> <base> <mask>`. Mask 3 on the middle row, else the local side facing the middle row open. Art: the
  stock slope frames with the ramp cut on the open sides (sidewalk and curb become lane asphalt) and `lane_paint`.
- 21747 (BVB middle transition, base 29) gets art: 29 with both sides open and the two-line median, instead of the plain
  road with sidewalks.
- Every twin keeps the stock base and lanes (`trblkatt: copy_base`), saves as the base, and every reader sees the base
  (AVP_IX). Off: `SC3NETMOD_ABT=0` (env, or `[env]` in sc3mods.ini; no mods page row was free).

### Derived packages (rebuilt; only their one-piece forms changed)

| package | form files changed | single road files changed | manifest |
|---|---|---|---|
| bridge_mat_long_grey / long_green | 507 each | 0 | byte-identical |
| bridge_mat_susp_concrete / susp_redbrick | 579 each | 0 | byte-identical |
| bridge_mat_arch_steel / arch_green | 588 each | 0 | byte-identical |
| bridge_viaduct | 165 | 0 | byte-identical |
| bridge_deco_lamps | 165 | 0 | byte-identical |
| bridge_deco_towers / statues / obelisks | 248 each | 0 | byte-identical |

Compared file by file (sha256) with copies taken before the rebuild. Their versions were not bumped: the tools write
the same manifests (owner call below).

## 3. Game checks (dev\bridgelanes\tree; tables from `dev\bridgelanes\src`, a hard-linked copy of stage\src; posted input / game calls only)

Lab: Roadless Paradise (`work/bl_lab.sc3`, from roadmenu's `bvb_grown.sc3`). Avenues and boulevards for all 4
families were built in this run: Force bridge on land or across the river, then approaches extended with Force bridge
off so AVL / BV convert them. One arch avenue was built over water with force off, by drag.

| check | result | evidence |
|---|---|---|
| load of the lab with 0.3.0 + 0.4.0 | `variant section 844 entries, 844 to restore`; ABT load pass 38 approach cells written; SPB 29 runs, 29 with a twin | sc3netmod.log |
| joints, zoom 4, 4 views: avenue plain / arch / arch over water / suspension / long, boulevard long / suspension / arch | dashes continuous from land over slope, ramp and deck; no yellow, no sidewalk at the joint | owner_shots/01..08 (before top, after bottom) |
| boulevard along z (plain), both ends | BVB at both ends; ABT twins on 31 (33600..33602) and 11201 (33606..33608) | owner_shots/09, 17 |
| full bridges, zoom 3, 4 views | 7 bridges | owner_shots/10..16 |
| save / reload | 1,211 network cells read before the save and after the reload: **0 differences**; save wrote 856 variant tiles as base; reload restored 856, ABT wrote 0 | work/cells_presave.txt, cells_reload.txt |
| ABT off (`SC3NETMOD_ABT=0`) | AVP's load pass gave back 35 cells: exactly the 35 twins, each to its base at the same state, nothing else changed | work/cells_abtoff.txt |
| SPB off (`SC3NETMOD_SPB=0`) | SPB put back 517 deck forms; ABT has its own switch, so the approach cells keep their look | sc3netmod.log |
| stock game (`-Stock`) | 1,211 cells, 0 ids >= 20000; the 35 approach cells load as their stock slope at the same state | work/cells_stock.txt |
| 1024 map (Big One) | loads; AVL / ABT / SPB load passes over 1024 x 1024 (AVL to SPB about 0.2 s, ABT and AVP between them; no approach cells there) | sc3netmod.log |
| sc3undo (paused, Road tool GZ drag that converts a boulevard end, so ABT writes in it) | `APPLY> road ... entry 1 of 1`; undo `185 op(s), 0 failed, $210 refunded`: 59 cells == before (0 differences); redo: 80 cells == after (0 differences), twins included | work/undo_*.txt |
| demolish one avenue approach twin (bulldozer call, (47,23)) | that band refused and went back to stock two-way (AVL `12 reverted`), its other approach twin back to 32; the bridge's far end kept its twins | work/demol_*.txt |
| material variant (bridge_mat_long_grey), forced over the river, approaches extended | 44 one-piece cells, approach twins at both ends, markings continuous | owner_shots/20, 21 |
| decorated bridge (bridge_deco_statues, arch band), forced on land | 18 one-piece cells, approach twins at the converted end | owner_shots/22, 23 |
| viaduct (bridge_viaduct), forced across the river, span 20 | 44 one-piece cells, approach twins at both ends | owner_shots/24, 25 |

Seen on the way (not caused by this stream as far as measured, U-089): the suspension boulevard's east end in the lab
went back to stock roads between the first load and the save, about 12 minutes, nothing edited there; that session's
log was overwritten. ABT gave its 3 twins back in the same pass. A drag that rebuilt the end converted it again.

Static only:
- **Avenue along z.** The forced avenue pair along z built (x 38 / 39), but the posted approach drags there built
  nothing, so its ends stayed stock and ABT had nothing to do. The avenue path in ABT is axis-independent code
  (`abt_trans` walks both axes; the twin comes from AVL's own `avl_cross_want`), and the boulevard path was proven
  along z.
- **Bridge ends at different ground heights.** Not measured. Every lab end had its two or three rows at the same
  height.
- **Multiplayer.** ABT writes derived state in the retile pass from the cells, like SPB and AVL. Each PC's own pass
  writes the same twins. Both PCs need the same `avenue_bridge` (PACKCHECK compares the netpack tables at the join)
  and the same `SC3NETMOD_ABT` (the env check compares SC3* switches). Not run.

## 4. Traffic (point 5 of the brief)

The deck forms keep their base lanes (`trblkatt: copy_base`). A stock deck has its +x lane at z 80 and its -x lane at
z 175 (AVENUE_LANES.md, AVB). AVB's merge piece 21743 moves the median lane into the curb slot before the ramp, and
spbridge measured one direction per row on the pair. So on each avenue row the cars drive in ONE of the two painted
lanes: the curb-side one of their direction. The median-side painted lane stays empty. On a boulevard the outer rows
do the same, and the middle row carries both directions' third lanes in its two stock slots, one each side of the
painted median (BVB). Picture: `owner_shots/18_traffic_boulevard_long_ramp_zoom4_2x.jpg`.

Not fixed, because it is not a lanes-table entry in the package: two lanes per direction on the deck would need
one-way two-lane lane specs on the 92 mask 1 / 2 deck and ramp forms (per family package too), the AVB / BVB merge and split
pieces taken out or changed (`avenue_bridge`), and LANEDENSITY / AVB HOP re-measured. Owner call 1.

## 5. Tool checks

- `netpack.py validate`: bridge_onepiece, avenue_bridge, bridge_viaduct, bridge_mat_long_grey, bridge_deco_statues: exit
  0 (warnings only: "no rule RESULT places ...", the expected ones; ABT / SPB / the Bridges records place them).
- Installs into `dev\bridgelanes\src` (0.3.0 + 0.4.0), `src2` (+ bridge_mat_long_grey + bridge_deco_statues), `src3`
  (+ bridge_viaduct). stage\src untouched.
- `sc3lang.py check`: 823 keys, 0 missing (no text added: ABT has log lines only).
- sc3netmod.dll built with `sc3dev build bridgelanes -Mods sc3netmod`: 645,120 bytes, 0 errors.
- netpack.py: `avla` accepted in `avenue_lines` (CRLF kept). `re/tools/netmod/__pycache__` unchanged.
- Not run: `netpack.py selftest` (a separate stream ran it in part 4).

## 6. Owner calls

1. Cars use one of the two painted lanes per row on the deck (section 4). Leave it, or a later stream builds
   two-lane one-way decks (avenue_bridge merge / split change + lane specs on every form).
2. Middle of an avenue deck: plain asphalt between the two inner solid lines (built, as the owner picked in part 4), or
   a hatched painted median. Hatching would also show between the 2nd and 3rd lane of a boulevard (the outer rows
   share the avenue forms).
3. Boulevard on the bridge: the divider between the 2nd and 3rd lane of a direction is the outer row's solid line plus
   0.32 of asphalt (the land boulevard has a dashed divider). An exact match needs separate outer-row forms: about 92
   ids for bridge_onepiece alone plus as many per derived package, and an SPB rule for "outer row of three". Not
   built.
4. Derived package versions (bridge_mat_*, bridge_viaduct, bridge_deco_*) stay 0.1.0 although their one-piece art
   changed. Bump them for the next release so a player's update reinstalls them?

## Rebuild and install

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece      # ~60 s
py -3.12 re/tools/netmod/approach_art.py build re/tools/netmod/examples/avenue_bridge        # 33600..33611 + 21747, manifest 0.4.0
py -3.12 re/tools/netmod/bridgemat.py build all ; py -3.12 re/tools/netmod/viaduct_art.py build ; py -3.12 re/tools/netmod/deco_art.py build all
py -3.12 re/tools/netmod/netpack.py uninstall bridge_onepiece --tree <game> ; ... install re/tools/netmod/examples/bridge_onepiece --tree <game>
py -3.12 re/tools/netmod/netpack.py uninstall avenue_bridge --tree <game> ; ... install re/tools/netmod/examples/avenue_bridge --tree <game>
```

`avenue_bridge` needs its old art too: `art/11204` and `art/20700` (copied into the worktree from
stage\src's `packs/avenue_bridge/art`, gitignored as before).

Art (gitignored, the only built copies): `dev/bridgelanes/wt/re/tools/netmod/examples/bridge_onepiece/art/` (0.3.0),
`.../avenue_bridge/art/` (33600..33611, 21747, 11204, 20700), `.../bridge_mat_*/art/`, `.../bridge_viaduct/art/`,
`.../bridge_deco_*/art/`. Installed copies: `dev/bridgelanes/src/mods/netmod/packs/`, `src2`, `src3`. The 0.2.0 art
and the pre-rebuild derived art: `dev/bridgelanes/art_020_onepiece/`, `dev/bridgelanes/art_orig/`.
