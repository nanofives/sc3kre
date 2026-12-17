# STATUS treemix (round 2026-12-17, Simtropolis NicoMT 12-12: "mix tree styles like building styles")

Workspace `dev/treemix/{wt,tree,inst}`, branch `child/treemix` from main ebffd4e9.

## goal

Let a city tick any set of tree styles (the 5 icons of the "Arboles" row in New City / City Properties), new trees
pick among the ticked styles at random, saved with the city, multiplayer-safe, old cities load unchanged, existing
trees keep their look.

## verdict (milestone 1, cause/mechanism) + deciding RVAs

Tree look is its OWN scheme axis, not the building style and not terrain: the city scheme is (landscape, flora set,
building set), one flora set per city, picked with the stock "Arboles" icon row.

- Flora sets: `Apps\Res\Sprites\FloraSets\<id>\*.dat`: `39edf62b` Flora_North West, `79ef435a` Flora_Jungle,
  `c55a6d62` Flora_Desert, `c55a6d84` BlackForest, plus set 0 = base trees (`00000009_Landscape.DAT`, sprite group 9).
- Every tree is a flora occupant `{type 0xffd30c03, group 0x80f48961, id}`, 29 ids in `Occupant\OccupantAttribs.IXF`
  (6..12, 7000..7006, 7040..7046, 7052..7057, 9200, 9201). Each set DAT carries 27 of those attribs (not 7054/7055)
  with prop 0x67 pointing at the set's own frame tables (group `set+1`) and pixels (own group, no key shared with the
  base or another set). Same pattern as building sets. [CONFIRMED, offline read of the 5 containers]
- SetCityScheme SIMINIT `0x10006589`: a changed flora id unregisters the old set (`0x10006b7d`), registers the new
  set DATs FRONT (`0x100068a7`, `Res\Sprites\FloraSets\%08lX\`, type 0x55a65b5) and re-Inits every live occupant of
  those keys (`0x10006f69`), so all trees of the city re-skin at once. [CONFIRMED @ 0x10006589, 0x100068a7]
- Tree creation: SIMGEOM `cSC3FloraLayer::CreateOccupant(type, density)` `0x1000c882` (Linux name) picks
  `id = table 0x100303c8 [type 0..4][density 0..9][RandomUint32Uniform(2)]` (ushort, .data) and creates via
  `vt+0x50(key)`. Only caller in SIMGEOM: `SetFloraDensity` `0x1000c250` (tree tool: PlaceFlora `vt+0x58`
  `0x1000c4a7` -> IncreaseFlora `0x1000c181` -> SetFloraDensity), and the loader. [CONFIRMED]
- `cSC3Flora::Init(key)` `0x1000c93e` decodes type and density back FROM THE ID through the same table (first match),
  so an id outside the table gets no type/density. [CONFIRMED]
- Save `0x1000beec` writes one byte per cell (type<<4 | density, occupant `vt+0x58`) into section
  `{0x406b1196, 0x80ab8ab0}`; load `0x1000bc49` re-creates every tree through `CreateOccupant(type, density)`.
  No tree id is saved. [CONFIRMED]

So the stock game can only show one tree style per city, and any mix must (1) give each style's trees their own ids,
(2) teach Init those ids, (3) save which style each tree has in a record of our own.

## built (milestone 2, done; detail re/analysis/TREEMIX.md, verify/treemix/RESULTS.md)

- netpack `flora_sets` + package `re/tools/netmod/examples/tree_mix` (`treemix_build.py`): every style's 29 trees at
  id + 100000 x (style + 1), copied from the install at install time (5 styles, 145 exemplars, 105 frame tables, 4 pixel DATs).
- sc3netmod TREEMIX (`sc3netmod_treemix.c`, included by `sc3netmod_stylepick.c`, needs STYLEPICK, `SC3NETMOD_TREEMIX=0`
  = stock): flora layer vt+0x1c / 0x28 / 0x48 / 0x50 / 0x6c, cSC3Flora Init (both interfaces), scheme vt+0x48. New tree =
  ticked style picked by cell hash (no RNG draw), re-created tree keeps its style, City Properties keeps the tree skin,
  record `{0x0525A6B9, 0x4525A6E2, 0x54524545}` with the ticked styles and each tree's style.
- sc3resize TREEBOX (`sc3resize_stylepick.c` block + one env line in `sc3resize.c`, `SC3RESIZE_TREEBOX=0`): a box under
  each Trees icon in New City / City Properties.
- sc3mp: City Properties record 'T' block (tree keys, applied on every PC), join manifest `env SC3NETMOD_TREEMIX_ACTIVE`,
  test lines `trees`, `plant`, `treecount`, `savecity`.

## proven game-side vs static only

Game-side (dev/treemix tree, Roadless Paradise, 13 of 13 checks): Jungle only -> 42 Jungle trees; Jungle + Desert -> 27 +
16; the real dialog (posted click on a box + OK) -> Jungle / Desert / Black Forest 20 / 13 / 15; standing trees unchanged
after each pick; save + reload keeps all 3,139 trees' styles; the old city loads stock (3,054 stock ids); the stock game
(mods off) loads the mixed save. Static only: multiplayer session (builds, not run), New City with boxes ticked.

## blocked on

-

## files owned

Worktree `dev/treemix/wt` (orchestrator commits by path):
- `re/harness/src/sc3netmod_treemix.c` (NEW; ignored by `.gitignore` `/re/*` like every harness source: `git add -f`)
- `re/harness/src/sc3netmod_stylepick.c`, `re/harness/src/sc3resize_stylepick.c`, `re/harness/src/sc3resize.c` (1 line)
- `re/harness/src/sc3mp_cmd.c`, `re/harness/src/sc3mp_session.c`
- `re/tools/netmod/netpack_florasets.py` (NEW), `re/tools/netmod/treemix_build.py` (NEW),
  `re/tools/netmod/examples/tree_mix/manifest.json` (NEW), `re/tools/netmod/netpack.py`, `re/tools/netmod/netpack.schema.json`
- `re/analysis/TREEMIX.md` (NEW)

MAIN:
- `re/sessions/STATUS_treemix.md`
- `verify/treemix/RESULTS.md`, `verify/treemix/run_check.py`, `verify/treemix/install_overlay.py`
- `verify/treemix/owner_shots/*.jpg` (7, keep local), `verify/treemix/work/` (pngs + run logs, keep local)

## release note for the orchestrator

The dev tree got the copies through `verify/treemix/install_overlay.py` (appends to its overlay). For the LAN / release
build install the package into the stage source: `py -3.12 re/tools/netmod/netpack.py install
re/tools/netmod/examples/tree_mix stage/src`, then re-stage. Without the package the boxes do not show and trees stay stock.
`netpack.py validate --tree stage/src examples/tree_mix` merged with every installed stage package without an error
(about 30 min).

## game-harness need

None left (all games I started are stopped: PIDs 25424, 23576, 29368, 2856, 30792).

## asks of other sessions

-
