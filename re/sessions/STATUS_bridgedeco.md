# STATUS bridgedeco (round 2026-12-06 part 4): decorated bridges

Workspace `dev\bridgedeco\{wt,tree,inst}` (+ `src`: hard-linked copy of stage\src with bridge_onepiece 0.2.0 and the
4 bridge_deco packages installed; `tree\mods\netmod_release`: the tree base's own tables; `use.sh deco|release` picks
which one the tree loads; `shot4.sh`, `cells.sh`, `dump.sh`: picture / cell helpers), branch child/bridgedeco from main
30294329. Results: `verify/bridgedeco/RESULTS.md`. Pictures: `verify/bridgedeco/owner_shots/` (14 JPEGs, local).

## goal

Road bridges decorated with the game's own building and prop art, 3 to 4 looks, one netpack package per look, each
with its one-piece avenue / boulevard forms. Ids 32000..32799.

## verdict + deciding RVA

DONE. Four packages, all kept (each holds in 4 views and 5 zooms, offline and in game):
`bridge_deco_lamps` (lamp-lined viaduct, long band 18+), `bridge_deco_towers` (stone bridge with clock-tower pairs at
both ends, suspension band 10..17), `bridge_deco_statues` (stone bridge with statues on the piers, arch band 6..9),
`bridge_deco_obelisks` (stone bridge with obelisk pairs at both ends, plain band 1..5). Each replaces its family's two
ROAD Bridges records with same-axis / same-minLen records on its own pieces, so `FUN_1000122a` (first record with the
axis and minLen <= span, BRIDGE_TYPES.md 2) picks it by span as before. One family each: the four coexist; each
excludes the bridge_mat_* of its family and bridge_viaduct. Decorations are cut from stock frames: light pole of 4037,
street lamp of 8086, Big Ben 9543 (1/4), Historic Statue 219 (1/4), Washington Monument 9620 (1/2).

Game-checked: water builds in all 4 bands (both axes), Force bridge on land in all 4 bands, a real posted Road drag,
avenue pair over water as one bridge (SPB 20 cells), save / reload 0 differences over 213 cells, load without the
packages and in the stock game (plain girder bridges, no id >= 31000), sc3undo (byte-identical saves), road under the
lamp viaduct's deck, Europolis 1024 load, a forced tower bridge on Big One.

## built

- New `re/tools/netmod/occart.py`: frames of any stock occupant (building / landmark exemplar 0x207EDC0E -> prop 0x67
  -> CSATTRIB -> any Sprites DAT), `info` / `sheet`.
- New `re/tools/netmod/deco_art.py`: decoration cut-outs (cylinder masks in the game projection), placing them on
  bridge piece frames per layer and slot, the 4 packages (art, manifest, one-piece forms), offline sheets, candidates.
- New `re/tools/netmod/examples/bridge_deco_{lamps,towers,statues,obelisks}/manifest.json` (art gitignored).
- New `verify/bridgedeco/RESULTS.md`, this file. No C source changed.

## proven game-side vs static only

Game: every row of the RESULTS game table. Static / not run: forced avenue pair on land (row 2 refused by the ridge rule
after row 1's terraform, the per-row path; the planned-rows path was not exercised), cars passing in front of near
items (layer 1 by construction), multiplayer, demolish (stock collapse behaviour on these base pieces, measured by
viaduct / bridgemat).

## blocked on

nothing

## files owned

- `re/tools/netmod/occart.py` (new)
- `re/tools/netmod/deco_art.py` (new)
- `re/tools/netmod/examples/bridge_deco_lamps/manifest.json` (new)
- `re/tools/netmod/examples/bridge_deco_towers/manifest.json` (new)
- `re/tools/netmod/examples/bridge_deco_statues/manifest.json` (new)
- `re/tools/netmod/examples/bridge_deco_obelisks/manifest.json` (new)
- art (gitignored, rebuilt by `py -3.12 re/tools/netmod/deco_art.py build all`, about 1 min):
  `dev/bridgedeco/wt/re/tools/netmod/examples/bridge_deco_*/art/`; installed copies in `dev/bridgedeco/src/mods/netmod/packs/`
- `verify/bridgedeco/RESULTS.md` (new)
- `re/sessions/STATUS_bridgedeco.md` (new, hidden by .gitignore: `git add -f`)

## game-harness need

none left (claim released, no game running).

## owner calls

1. Band per look (built): lamps = long 18+, towers = suspension 10..17, statues = arch 6..9, obelisks = plain 1..5, so
   all four can be installed together. Any look can move to another band by changing one field (`family`) and
   rebuilding; it then excludes that band's packages instead.
2. Road under a STONE deck (towers / statues / obelisks): the road stops on both sides, because forcebridge UNDER
   (`g_fbx`, sc3netmod_forcebridge.c) knows the stock deck ids only. A fix maps variants to their base there and needs
   stone-coloured crossing art per look (else that one cell shows steel railings). The lamp viaduct (stock deck) works.
3. Decoration scale: clock towers and statues at 1/4, obelisks at 1/2, lamps at full size (the game's own sizes for
   lamps). Bigger towers would cover the lanes (a 1/2 Big Ben is half a cell wide).
4. A gate ACROSS the road (Brandenburg Gate, Arc de Triomphe) was not built: their lot ground cannot be separated from
   the structure. It would need hand-cut art per slot.
5. A centre line of lamps on the one-piece avenue deck: not built (owner kept the middle plain asphalt).

## asks of other sessions

- orchestrator: record the grant use in NETPACK.md 11 (bridge_deco_*: package k at 32000 + 200 k, pieces from slot 0,
  one-piece forms from slot 40; used 32000..32051, 32200..32257, 32400..32457, 32600..32657).
- forcebridge owner: owner call 2 (UNDER for deck variants), and the Europolis 1024 forced-span refusal seen again here
  (0x285 after the question at x 590..605 z 505).
