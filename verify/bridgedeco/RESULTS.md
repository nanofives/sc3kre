# bridgedeco: decorated road bridges from game art (round 2026-12-06 part 4)

Owner 2026-12-07: special bridges made by reusing and adapting game art; this kind = "puentes decorados": bridges
with lamps, statues, obelisks and towers taken from the game's building and prop art. Branch child/bridgedeco (from
main 30294329). Tools: `re/tools/netmod/occart.py` (frames of any stock occupant), `re/tools/netmod/deco_art.py`
(cut-outs, composition, packages, sheets). Packages: `re/tools/netmod/examples/bridge_deco_{lamps,towers,statues,obelisks}/`.
Ids 32000..32799.

## Verdict

Four decorated bridges built, all four kept: every one holds up in the 4 views and 5 zooms offline and in game.
One netpack package per look, each replacing ONE stock family (span band), so the four coexist and a player can have
all of them at once. Every decoration pixel is a pixel of a stock building or landmark frame, every deck, railing and
pier pixel a stock bridge pixel (railings recoloured to stone where stated). Each has its one-piece avenue / boulevard
forms (SPB).

| package | look (EN / ES) | replaces (water span) | pieces | decoration source |
|---|---|---|---|---|
| `bridge_deco_lamps` | Lamp-lined viaduct / Viaducto con farolas | long suspension, 18+ (records 0 / 1) | plain deck 88 / 11271 stock; concrete pier (87 / 11265 recast, viaduct's rule) with a light pole on both railings every third cell; concrete ramps | tall light pole: "This One Has Lights" (4037), slot 0, its pole at lot (0.98, 0.24), full scale |
| `bridge_deco_towers` | Stone bridge with gate towers / Puente de piedra con torres | suspension, 10..17 (records 2 / 3) | plain deck and brick piers with stone balustrades; a street lamp on both railings over every pier; a pair of clock towers on both ramps (both bridge ends) | street lamp: Bus Stop (8086), slot 1, lamp at lot (0.09, 0.09), full scale; clock tower: Big Ben (9543), 1/4 scale |
| `bridge_deco_statues` | Memorial bridge with statues / Puente monumental con estatuas | arch, 6..9 (records 4 / 5) | stone balustrades; a bronze statue on its white plinth on both railings over every pier (facing each other across the road), street lamps on the deck cells between | statue: Historic Statue (219), 1/4 scale, turns with the view (source slot = view); lamp as above |
| `bridge_deco_obelisks` | Stone bridge with obelisks / Puente de piedra con obeliscos | plain girder, 1..5 (records 6 / 7) | stone balustrades; street lamps over every pier; a pair of obelisks on both ramps | obelisk: Washington Monument (9620), 1/2 scale; lamp as above |

Pictures (JPEG, 1400 px wide, `verify/bridgedeco/owner_shots/`, local only, never committed):
`00_candidates.jpg` every candidate with its source frame, the cut outlined, the cut, the cut at the scale used and on
a stock deck cell, plus the landmarks looked at and not used (with the reason); `01..04_<name>_offline.jpg` each bridge
next to the stock bridge of that span, 4 views (offline composite of the package art); `01..04_<name>_game.jpg` the
same bridge in game, 4 views, over water and forced on land; `05_avenue_game.jpg` an avenue pair over water drawn as
one bridge; `05_avenue_boulevard_offline.jpg` the avenue and boulevard forms of all four; `06_overview_offline.jpg`
all four next to the stock bridge each one replaces (for picking); `07_bigone_1024.jpg` a forced tower bridge on Big
One; `08_uninstalled.jpg` the save loaded without the packages.

## How a decoration is cut out of building art (deco_art.py)

- `occart.frames(id)`: the building / landmark exemplar `{0x207EDC0E, group, id}` in `Apps\Res\Occupant\*.IXF`, its
  prop 0x67 `{0x6300, 0x6400, n}` -> the `BIN\r` frame table in `Sprites\CSATTRIB*.IXF` -> pixel / anchor records in
  any `Sprites\*.DAT` (SPRITE_MODDING.md, BUILDING_ART.md 1). Building frames 16..19 re-use zoom 3 with scale byte 2,
  returned doubled as the engine draws them (BUILDING_ART.md 2).
- An item is a stack of vertical cylinders on a point of its source lot. A pixel shows the line `u + v = 2x / W`,
  `e = 16 (v - u) - 64 y / W` (NET_ART.md 2); it is cut when that line passes through a cylinder at a height inside
  the cylinder and the pixel passes the colour filter (grass refused). Items come from a slot where they stand at a
  back corner of their lot, so what is behind them on screen is outside the lot (transparent), not ground.
- Scale: 1/2 takes the source frame one zoom down (native Maxis art at half size; the zoom-4 target gets the native
  zoom-3 frame), 1/4 two zooms down; zoom 0 and 1 targets below source zoom 0 are box-filtered with the 128 alpha cut.
- Placement: on the railing line of a deck cell edge (0.06 in from the edge, the railing plane is at 0.08), at the
  middle of the cell edge, so the item stays inside the cell's horizontal clip (SIMSPR 0x1000be25). Height = the
  piece's fitted deck height (`spbridge_art.fit_deck`: 55 zoom-3 px on flat decks; the ramps' slope fit on ramps).
- Draw order: an item on the side whose edge is in front in that slot (`spbridge_art.edge_is_front`) goes into both
  frame layers (layer 1 is drawn over the cars, NET_ART.md 8.2), an item on the back side into layer 0 only; within a
  frame, back to front. All 4 slots are built per piece, so what is in front of the deck in one view is behind it in
  the next.
- Stone balustrade: bridgemat's `steel` region (the railings) toned to (222, 206, 172), brightness kept.
- Frames are taller than the stock ones: every frame has its registration point in `anchors.json` (both layers).

Dropped or not used, and why (all on `00_candidates.jpg`):
- Brandenburg Gate (9558), Arc de Triomphe (9528): a gate ACROSS the road needs the road to run through the gate's own
  lot art; the lot ground (it has its own road) is inside the arch mass and cannot be told from the columns by
  geometry. A gate tower PAIR beside the road (built: clock towers) is the form that holds in all 4 views.
- Trafalgar Square (9538): Nelson's column reads as a pole at bridge scale, the lamp posts are 2..3 px.
- Place de la Concorde (9526): its balustrades lie on the ground plane (a lot fence), not a railing; its obelisk is the
  same look as the Washington Monument's.
- Tower of London (9537), Holsten Tor (9584), Coit Tower (9507): no slot where the tower stands clear of walls / trees.
- Obelisk at 1/4 scale (first try): reads as a thin white pole; 1/2 scale kept. An obelisk on the statue's plinth at
  1/4: the plinth is 5 px, not worth it.

## How a player gets one

There is no bridge type selector (owner: not now). The game picks the Bridges record by axis and span only
(`FUN_1000122a`: the first ROAD record with the drag's axis and minLen <= water cells, BRIDGE_TYPES.md 2). Each package
deletes ONE family's two stock records and inserts the same axis / minLen records on its own pieces at the same index
(bridgemat's method), so the pick rule, the price (budget 0x3e82 x water cells) and the band are unchanged; only the
look changes. Measured in game: spans 20, 12, 8, 6, 5 over water and 20, 12, 6, 3 forced built the predicted package's
pieces in the predicted layout.

| band | stock family (records) | decorated package | excludes |
|---|---|---|---|
| 18+ | long suspension (0 / 1) | `bridge_deco_lamps` | `bridge_mat_long_grey`, `bridge_mat_long_green`, `bridge_viaduct` |
| 10..17 | suspension (2 / 3) | `bridge_deco_towers` | `bridge_mat_susp_concrete`, `bridge_mat_susp_redbrick`, `bridge_viaduct` |
| 6..9 | arch (4 / 5) | `bridge_deco_statues` | `bridge_mat_arch_steel`, `bridge_mat_arch_green`, `bridge_viaduct` |
| 1..5 | plain girder (6 / 7) | `bridge_deco_obelisks` | `bridge_viaduct` only (no bridge_mat package touches the plain family) |

Why these bands: one package per family is netpack's rule, so four looks over the four families give a player all
four at once, each on the span where it reads best: the lamp rhythm needs a long deck, the gate towers mark a
middle-sized river crossing, the statues stand on the piers of a short stone bridge, the obelisks frame a small one.
Mixing with bridgemat: per band, a player picks the stock look, a material variant or the decorated look (for example
`bridge_deco_towers` + `bridge_mat_long_grey` + `bridge_mat_arch_green` work together). `bridge_viaduct` deletes all
eight records, so it excludes every decorated package (netpack refuses "stock record N deleted twice", the check
bridgemat and viaduct measured; measured again against this install, see Tool checks).

Bridges built before the install keep their look (their cells hold the stock ids); every new one has the package look
in every city of the install.

## One-piece forms (avenue / boulevard)

Every decorated piece has three forms (mask 1 side A open, 2 side B, 3 both), built by `spbridge_art.build_piece` on
the STOCK frames (inner railings, legs and curbs removed, bridge_onepiece 0.2.0's rules), recoloured, then decorated on
the closed sides only: decoration stays on the outer sides, nothing on the centre line (a centre row of lamps was not
built: the middle of the one-piece deck is plain asphalt, owner 2026-12-07). Tied by `spb <form> <look> <mask> <axis>`
lines (SPB LOOKS). The lamp viaduct keeps the stock decks 88 / 11271, so its deck cells use bridge_onepiece's own forms
(as bridge_viaduct does): **bridge_onepiece must be installed for parallel decorated bridges to draw as one**. Measured
in game: the statues avenue over 8 water cells, SPB `edit pass: 2 bridge run(s), 2 with a twin, 20 cell(s) written`,
cells 32440 / 32441 (deck forms), 32446 / 32447 (pier forms), 32452 / 32453 (ramp forms); picture 05.

## Ids (grant 32000..32799; a slot never moves once assigned)

Package k (lamps 0, towers 1, statues 2, obelisks 3) owns 32000 + 200 k .. + 199. Slot 0..39: pieces in
`deco_art.PACKAGES[...]["pieces"]` order; slot 40 + 3 i + (mask - 1): the one-piece form of piece i.

| package | pieces | forms | used |
|---|---|---|---|
| lamps | 32000 pier x (87), 32001 pier z (11265), 32002 ramp x (18051), 32003 ramp z (18050) | 32040..32051 | 16 |
| towers | 32200 deck x (88), 32201 deck z (11271), 32202 pier x, 32203 pier z, 32204 ramp x, 32205 ramp z | 32240..32257 | 24 |
| statues | 32400..32405 (same order) | 32440..32457 | 24 |
| obelisks | 32600..32605 (same order) | 32640..32657 | 24 |

## Game checks (dev\bridgedeco\tree; netmod tables from `dev\bridgedeco\src`, a hard-linked copy of stage\src with bridge_onepiece 0.2.0 + the 4 packages; lab = a copy of Roadless Paradise; posted input / game calls only)

| check | result | evidence |
|---|---|---|
| tables load | 204 spb lines (138 bridge_onepiece + 66 decorated), 2074 variants | sc3netmod.log |
| over water, Force bridge off (manager vt+0xf0, the Road drag's commit; question answered Yes) | lamps x 20 cells ($2,000), towers z 12 ($1,200), statues z 6 ($600), obelisks x 5 ($500), statues avenue pair x 8 ($800 per row): each built the package of its band, layout = FUN_1000122a's (for example span 5: P D P D D; span 20: D, (D P D) x 6, D) | work/g1_before2.json, pictures 01..05 |
| Force bridge on land | lamps x 20 (deck 82 on ground 84), towers x 12, statues x 6, obelisks z 3, towers x 11 on Big One | sc3netmod.log `forcebridge: net 1 drag ...`, pictures 01..04, 07 |
| real Road tool drag (posted window messages, Force bridge on) | obelisks x 160..172 z 114: built, question $500 | ft_r2 undo output |
| sc3undo on that drag | `APPLY> road: 17 inserted, 4 removed, 12 terrain op(s), $630`; undo 33 ops 0 failed, $630 refunded; redo 33 ops 0 failed; save before == after undo and after == after redo, byte-identical (cmp_saves) | work/undo/, sc3undo.log |
| save / reload | 117 variant tiles saved as base; reload: `variant section 117 entries, 117 to restore`, all restored; 213 bridge cells, 0 differences | g1_before2.json / g2_reload.json |
| packages uninstalled (the tree base's own tables: no bridge_deco, no bridge_onepiece) | 107 entries not installed (stay base), 0 ids >= 31000 left; each decorated piece loads as its stock base (32000 -> 87, 32200 -> 88, 32204 -> 18051, forms -> their base): plain girder bridges | g3_uninst.json, picture 08 |
| stock game (`-Stock`) | 213 cells identical to the uninstalled load, highest id 18051 | g4_stock.json |
| road under the deck | lamp viaduct (stock deck 88): `forcebridge under: (153,111) 88 -> crossing 30112.0 written`. Stone deck 32200 (towers): the road stops on both sides of the deck, as on a stock deck without FBUNDER: `g_fbx` in sc3netmod_forcebridge.c lists the stock deck ids only (owner call 2) | cells (152,119..129), picture 02 |
| 1024 map | Europolis 1024 loads with the tables (`spb: load pass over (0,0)-(1023,1023)`); a forced span there was refused by the stock builder after the question (0x285, the open Europolis forcebridge item, not this package). Big One: forced 11-cell tower bridge built, deck surface 88 | picture 07 |
| demolish | not run (known stock collapse behaviour, viaduct / bridgemat measured it on these base pieces) | |

Not proven in game:
- **Forced avenue pair on land**: the second row is refused (`the ground under the span is higher than both ends`):
  the first row's terraform raised the shared vertices. Same as bridgemat's attempt; the planned-rows path of
  roadmenu / forcetunnel r3 (`sc3_force_span_rows`, ROADMENU_MODE) was not exercised here. Over water the pair works.
- Cars under the near-side items: the city had no traffic on the bridges when photographed; layer 1 carries the
  front items by construction (the same layer the stock front railings use).
- Multiplayer: a session replays the drag; each PC's own Bridges file picks the ids, so both PCs need the same
  packages (spbridge2's PACKCHECK compares netpack packages at the join). Not run.

Harness traps met (for the next child):
- `nb_drive center` moves the camera only on the next view change: `shot4.sh` clicks the rotate button once before
  grabbing; ft_r2's drag aim needs zoom 2, rotation 0 and that centre applied (4 rotate clicks), else "start" misses.
- A refused forced drag leaves its Engineer's Report up; several stack, and a modal blocks camera moves and grabs
  (closed with posted clicks on OK at 500,354).
- With the PC in use, desktop grabs refuse (a window on top); `np_drive.py shot` (in-process dump) works and deletes
  its BMP.

## Tool checks

- `netpack.py validate examples/bridge_deco_lamps --tree dev\bridgedeco\src`: exit 0; installs of all five packages:
  exit 0, only the pre-existing first-pass warnings of avenue_bridge / avenue_dbv_t.
- Exclusion, measured: `netpack.py validate examples/bridge_mat_susp_concrete --tree dev\bridgedeco\src` (an install
  holding bridge_deco_towers) -> `netpack: ROAD bridges (bridge_mat_susp_concrete): stock record 2 deleted twice`, exit 2.
- `sc3lang.py check`: 823 keys, 0 missing (no text added; piece names are manifest names with `lang_twin`).
- No C source changed: the packages are data only (SPB LOOKS and FBVARCOL already on main).

## Rebuild and install

```
py -3.12 re/tools/netmod/deco_art.py candidates <out.png>                 # contact sheet
py -3.12 re/tools/netmod/deco_art.py build [all|bridge_deco_<name>]       # art + manifest, ~1 min for all four
py -3.12 re/tools/netmod/deco_art.py sheet bridge_deco_towers <out.png> [--zoom 3] [--rows 2] [--axis z]
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_onepiece --tree <game>
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_deco_towers --tree <game>   # ~5.5 min each
```

Art (gitignored, rebuilt from the game by `deco_art.py build`): `dev/bridgedeco/wt/re/tools/netmod/examples/bridge_deco_*/art/`
(2.6 to 3.6 MB each). Installed copies: `dev/bridgedeco/src/mods/netmod/packs/`. Nothing written to stage\src.
