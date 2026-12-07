# bridgemat: material variants of the stock road bridges (round 2026-12-06 part 4)

Owner 2026-12-07: special bridges made by reusing and adapting game art; first kind after the one-piece avenue bridge =
material variants. Branch child/bridgemat (from main 4823484c). Tool: `re/tools/netmod/bridgemat.py`. Packages:
`re/tools/netmod/examples/bridge_mat_<name>/`. Ids 31200..31999.

## Verdict

Six material variants work in game, made only from the game's own frames, recoloured by material region (all 4 views,
5 zooms, both frame layers). One netpack package per variant. Each includes its one-piece forms, so an avenue pair of
that look draws as one bridge (SPB). Checked in game: forced builds, a build over water with Force bridge off, both
axes, save and reload, load with the packages uninstalled, load in the stock game, SPB off, demolish, a 1024 map.

| package | family (water span) | what changes | ids used |
|---|---|---|---|
| `bridge_mat_long_grey` | long suspension (18+) | red steel (towers, cables, railings, girders) -> grey steel | 31200..31213, 31240..31281 |
| `bridge_mat_long_green` | long suspension (18+) | red steel -> green painted steel | 31300..31313, 31340..31381 |
| `bridge_mat_susp_concrete` | suspension (10..17) | tan brick towers and abutments -> concrete | 31400..31413, 31440..31481 |
| `bridge_mat_susp_redbrick` | suspension (10..17) | tan brick -> red brick | 31500..31513, 31540..31581 |
| `bridge_mat_arch_steel` | arch (6..9) | rust-brown iron truss -> grey painted steel | 31600..31615, 31640..31687 |
| `bridge_mat_arch_green` | arch (6..9) | rust-brown iron truss -> green painted iron | 31700..31715, 31740..31787 |

The plain girder bridge (1..5) has no variant: it is asphalt and grey steel only, so a recolour changes only the
railings (owner call 3). 31800..31999 stay free in the grant.

Pictures (JPEG, 1400 px, `verify/bridgemat/owner_shots/`, local only): `00_overview.jpg` all six next to their stock
bridge in one sheet, `01..06` one per variant (4 views, zoom 3, stock pair in the same frame), `07` grey long suspension
over the river built with Force bridge off, `08` grey long suspension on Big One (1024).

## How a player gets a variant (what exists today)

The game picks the family by span only (`FUN_1000122a`: the first ROAD Bridges record with the drag's axis and
minLen <= water cells, BRIDGE_TYPES.md 2). A variant package deletes the family's two stock records (long 0/1,
suspension 2/3, arch 4/5) and inserts the same two records on its own piece ids at the same index. Same axis, same
minLen, same layout, so the pick rule and the price are unchanged and only the look differs. Measured in the merged
`ROAD_GRND_Bridges.txt` of the test install: records 0..5 hold 31200.., 31400.., 31600.. in the stock layout, 6 / 7
(plain) stay stock.

So the player installs (or ticks) one package per family, like any netpack package. From then on every new bridge of
that family has that look, in every city of the install. Bridges built before keep their look (their cells hold the
stock ids). Two variants of one family cannot be installed together: netpack refuses it ("ROAD bridges
(bridge_mat_long_grey): stock record 0 deleted twice", measured with long_green against an install holding long_grey).

Option (a) of the brief, built. Alternatives listed as owner calls below.

## Method (bridgemat.py)

- Regions per pixel, from its own 5/6/5 colour (hue / saturation / value), set on false-colour region maps of every
  piece (`bridgemat.py regions <family> <png>`): `red` (long suspension steel), `brick` (suspension masonry: warm
  pixels, their mortar and the mauve shaded faces, kept only where the neighbourhood is masonry too, so railing and
  cable specks never take it), `rust` (arch iron), `stone` (arch pylons and abutments), `steel` (blue-grey cables,
  railings), `paint` (yellow lane lines), `grey` (asphalt and the rest).
- A variant changes only the regions it names. `tone` keeps each pixel's brightness (the game's shading and the per-view
  lighting) and sets the colour, with `smooth` lowering the masonry texture for concrete. `hue` sets the hue and scales
  saturation and value. Nothing moves, so frame sizes and anchors stay stock.
- One-piece forms: `spbridge_art.build_piece` runs on the STOCK frames and the result is recoloured with the same rule.
  The cut works on the colours it was tuned for. The final art was built against spbridge2's `spbridge_art.py`
  (dev\spbridge2 worktree, bridge_onepiece 0.2.0 with the ramp and curb forms):
  `py -3.12 bridgemat.py build all --spb-art <dev\spbridge2\wt\re\tools\netmod>`, 2 min.
- Ids: variant k owns 31200 + 100 k. Slot 0..39 = the family's pieces in `FAMILY_PIECES` order (both axes). Slot
  40 + 3 i + (mask - 1) = the one-piece form of the i-th family entry of `spbridge_art.art_pieces()`. Slots never move:
  a save restores an id whatever its base is now.

### SPB change (`sc3netmod_spbridge.c`, LOOKS)

A `spb` line's second field may name a VARIANT of the stock piece (the look), `spb 31443 31401 1 x` with
g_base[31443] == g_base[31401] == 88. The table is keyed by look. Axis and ramp tests use the look's stock piece
(`spb_root`). Twins compare looks, so a grey pair pairs only with grey. A variant with no line of its own (another
package's piece) still counts as its stock piece for the run walk and is never written, as before. Stock lines behave
as before: on spb_lab.sc3 with only bridge_onepiece the load pass gave 8 runs, 8 twins, 0 written, 84 restored /
8 not installed, the same numbers as verify/spbridge. netpack.py `onepiece_lines` accepts the same form (one condition).

## Game checks (dev\bridgemat\tree, overlay from a linked copy of stage\src + bridge_onepiece + 3 variants; posted input / game calls)

| check | result | evidence |
|---|---|---|
| tables load | 246 spb lines (114 stock + 132 material), no bad lines; 2114 variants | sc3netmod.log |
| forced avenue pairs, Roadless Paradise lab, set A | long grey x (26 cells): 36 one-piece cells written; concrete x: 28; concrete z: 24; arch steel x: 12 (first art build) | `spb: edit pass` lines, a_before.json |
| same, set B (final art) | long green x: 40 cells; red brick x: 32; red brick z: 28; arch green x: 18 (ramps and curb pieces now included) | b_before.json |
| family picked | spans of 21 (long), 14 / 16 (suspension), 7 (arch) built the family the rule predicts, in the material ids | cells |
| over water, Force bridge off | concrete suspension avenue across 10 water cells: 24 cells written; grey long suspension avenue across a 26-cell river: 56 cells written, one bridge in 4 views | w_susp.json, w_long.json, owner_shots/07 |
| save, reload | set A: 202 variant tiles saved as base + variant section; reload 202 restored, 0 differences over 256 lab cells; set B: the same, 0 differences | a_reload.json, b_reload.json |
| final art over an older save | the set-A save reloaded on the final build: 202 restored; the load pass wrote 18 cells (ramp / curb forms that did not exist before) | sc3netmod.log |
| packages uninstalled (bridge_onepiece only) | 202 entries: 84 restored, 118 not installed (stay base); SPB then turned those pairs into STOCK one-piece bridges (100 cells); no id >= 31200 left | a_uninst.json |
| stock game (`-Stock`) | 256 lab cells, 0 ids >= 20000, stock bridges drawn | a_stockgame.json, work/stockgame.png |
| SPB off (`SC3NETMOD_SPB=0`) | load pass put 202 back; one-piece forms go back to the MATERIAL piece (118 material pieces, 0 forms), not to stock | b_spboff.json |
| demolish one deck cell | grey long pair: row 76 removed whole, row 77 left 4 cells (a ramp, 3 deck pieces). Control in the same game on the STOCK long pair: row 86 removed, row 87 left 6 cells. Same behaviour with stock pieces, so not caused by the variants. spbridge2 confirmed with SPB off on stock pieces: the stock collapse walk depends on the family (long: twin row keeps ramp + 3 pieces; plain z: only the clicked cell in both rows; arch: whole pair). Their owner call: SPB could clear the remnants of a broken run | a_demol.json, a_demol_stock.json |
| 1024 map (Big One) | loads with the packages (SPB pass over 1024 x 1024); a forced grey long suspension (27 cells) built and drawn. A second row next to it was refused by forcebridge ("el suelo supera a ambos extremos"): built row by row with `nb_drive build`, the first deck raised the shared vertices. A real avenue drag uses roadmenu's batch call; posted drags did not register on this map at 18 fps. So no pair on the 1024 map | big_cells.json, owner_shots/08 |
| refusal of two variants of one family | `validate bridge_mat_long_green --tree <install with long_grey>`: "stock record 0 deleted twice" | log above |

Static only:
- Multiplayer: a session replays the drag; each PC's own Bridges file picks the ids. Both PCs need the same material
  packages (else the cells differ between PCs). Not run. spbridge2 checks whether the session's mod check covers
  netpack packages.
- Traffic: the variants copy the base's TrBlkAtt and lanes (`trblkatt: copy_base`, base = stock piece); spbridge
  measured traffic on the stock pieces' one-piece forms. Not re-run.

## Dropped and why

- Plain girder bridge recolour: only railings change (no structure of its own), so it does not read as another bridge.
- Towers of one family on the deck of another: not built. Each tower frame includes its own deck cell, and the frames
  differ in height (zoom 3 frame top above the registration point: suspension tower 83 = 132 px, long suspension tower
  11300 = 215 px), so a swap is a cut-and-paste of geometry, not a recolour. Left for the "decorated bridges" stream.
- First arch green try with the stone pylons turned to brick: the brick hue spread onto the warm-grey deck edge. Kept
  the stone, changed the iron only.

## Tool checks

- `netpack.py validate` on each package: exit 0. Warnings only, expected: "no rule RESULT places 31xxx" (bridge records
  and SPB place them) and "Collapse.txt group 0 is full" (sc3netmod INHERIT maps them at removal).
- `sc3lang.py check`: 823 keys, 0 missing (no new text).
- sc3netmod.dll 640,512 bytes, 0 errors.

## Rebuild and install

```
py -3.12 re/tools/netmod/bridgemat.py build all [--spb-art <dir holding spbridge2's spbridge_art.py>]   # 2 min
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_mat_long_grey --tree <game>   # ~6 min each
```

Art (gitignored): `dev/bridgemat/wt/re/tools/netmod/examples/bridge_mat_*/art/` (51 MB for the six). Installed copies:
`dev/bridgemat/src_a2` (long_grey, susp_concrete, arch_steel) and `dev/bridgemat/src_b2` (long_green, susp_redbrick,
arch_green), both linked copies of stage\src with bridge_onepiece installed (`src_base`). Nothing written to stage\src.
