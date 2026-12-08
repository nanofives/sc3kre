# STATUS bridgelanes (round 2026-12-06 part 5): avenue lane markings on one-piece bridges

Owner 2026-12-08: "veo que las líneas blancas que indican 2 carriles en una avenida no se están pasando al puente, no
parece algo continuo, y tampoco con 3 caminos". Workspace `dev\bridgelanes\{wt,tree,inst}`, branch child/bridgelanes
from main 97fcc688. Extra: `dev\bridgelanes\src` = hard-linked copy of stage\src with bridge_onepiece 0.3.0 and
avenue_bridge 0.4.0 installed; `src2` = src + bridge_mat_long_grey + bridge_deco_statues; `src3` = src +
bridge_viaduct. `tree\mods\netmod` = hard-linked copy of `src\mods\netmod`; the tree's own tables kept as
`tree\mods\netmod_release`. stage\src untouched. Results: `verify/bridgelanes/RESULTS.md`. Pictures:
`verify/bridgelanes/owner_shots/` (local, never committed).

## goal
One-piece bridge decks (bridge_onepiece and the derived bridge_mat_*, bridge_viaduct, bridge_deco_*) carry the
avenue / boulevard markings continuously from the land road. Part 2 (orchestrator 2026-12-08): also the stock land
cells AVB / BVB leave between the road and the ramp (look-only twins, ids 33600..33799 granted).

## verdict
Done. The road reads as continuous from land over the slopes, ramp and deck (pictures 01..09). Deck forms: land
dashes / two-line median / inner line on ramps (`spbridge_art.lane_paint`). Land cells: ABT writes look-only twins
(avenue_lanes' 21728..21731 on avenues, new 33600..33611 on boulevards), stock lanes, saved as base.
Deciding facts: cross-sections measured equal (edge lines 0.16 / 0.84, centre 0.46..0.52), AVB keeps 31 / 32 stock
(`sc3netmod_avl.c` avl_band, `avb_road_slope` branch), BVB gives its slope columns back to stock (`sc3netmod_bv.c`
header of BVB).

## built
- `re/tools/netmod/spbridge_art.py`: `lane_paint` + helpers, `LANE_PAINT`, called at the end of `build_piece`
  (so bridgemat / viaduct / deco get it); VERSION 0.3.0, description.
- `re/tools/netmod/approach_art.py` (NEW): art + manifest for avenue_bridge 0.4.0 (33600..33611, 21747 art).
- `re/harness/src/sc3netmod_abt.c` (NEW, hidden by the deny-by-default .gitignore: needs `git add -f`): ABT block.
- `re/harness/src/sc3netmod.c` (include), `sc3netmod_avl.c` (forward decls, `avla` dispatch, abt_plan / abt_write in
  avl_pass), `sc3netmod_avp.c` (give-back loop skips abt_keep cells).
- `re/tools/netmod/netpack.py`: `avla` accepted in avenue_lines (CRLF kept).
- Manifests: `examples/bridge_onepiece/manifest.json` 0.3.0 (ids unchanged), `examples/avenue_bridge/manifest.json`
  0.4.0 (12 variants, 12 avla lines, 21747 art).
- Derived art rebuilt (gitignored): bridge_mat_* x6, bridge_viaduct, bridge_deco_* x4: only one-piece form files
  changed (165..588 per package), single road files and manifests byte-identical.
- Docs: `re/analysis/BRIDGE_TYPES.md` 5.1b / 5.1c, `UNCERTAINTIES.md` U-089.

## proven game-side vs static only
Game-side: joints of avenue x 4 families (+ arch over water, force off, by drag) and boulevard long / suspension / arch
(axis x) and plain (axis z), zoom 3 and 4, 4 views; save / reload 0 differences over 1,211 cells; ABT off gives exactly
the 35 twins back; SPB off; stock game loads them as stock slopes; Big One 1024 loads; sc3undo undo / redo exact
(twins included); demolish of an approach cell; one material, one decorated, one viaduct bridge.
Static only: an avenue along z (its approach drags did not register), ends at different ground heights, multiplayer.

## blocked on
none

## files owned
`re/tools/netmod/spbridge_art.py`, `re/tools/netmod/approach_art.py` (new), `re/harness/src/sc3netmod_abt.c` (new,
`git add -f`), `re/harness/src/sc3netmod.c`, `re/harness/src/sc3netmod_avl.c`, `re/harness/src/sc3netmod_avp.c`,
`re/tools/netmod/netpack.py`, `re/tools/netmod/examples/bridge_onepiece/manifest.json`,
`re/tools/netmod/examples/avenue_bridge/manifest.json`, `re/analysis/BRIDGE_TYPES.md`, `UNCERTAINTIES.md`,
`verify/bridgelanes/RESULTS.md` (MAIN), `re/sessions/STATUS_bridgelanes.md` (MAIN).
Art (gitignored, only copies): `dev/bridgelanes/wt/re/tools/netmod/examples/{bridge_onepiece,avenue_bridge,
bridge_mat_*,bridge_viaduct,bridge_deco_*}/art/`; installed in `dev/bridgelanes/src{,2,3}/mods/netmod/packs/`.
A release needs `netpack.py uninstall` + `install` of bridge_onepiece and avenue_bridge (and the derived packages)
into stage\src.

## game-harness need
none now (claim released; no game of mine running)

## owner calls
1. Cars drive one of the two painted lanes per row on the deck (curb side; AVB merges before the ramp). Two lanes per
   direction needs avenue_bridge merge / split changes + one-way two-lane specs on 92 forms. Leave or later stream.
2. Avenue deck middle: plain asphalt between the inner solid lines (built) vs hatched.
3. Boulevard on the bridge: 2nd / 3rd lane divider is a solid line + strip (land: dashed); exact needs ~92 more ids per
   package + an SPB rule. Not built.
4. Bump derived package versions (still 0.1.0) for the next release?

## asks of other sessions
none
