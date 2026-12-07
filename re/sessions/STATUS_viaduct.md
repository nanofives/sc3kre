# STATUS viaduct (round 2026-12-06 part 4)

Workspace `dev\viaduct\{wt,tree,inst}` (+ `src`: hard-linked copy of stage\src with bridge_onepiece 0.2.0 and
bridge_viaduct 0.1.0 installed; `src_base`: the same with bridge_viaduct uninstalled; `use_src.sh [src|src_base]`
links one of them into `tree\mods\netmod`; `gzb.sh`: camera + Road tool + GZ drag at any zoom), branch child/viaduct
from main 1cdf04f6. Results: `verify/viaduct/RESULTS.md`. Pictures: `verify/viaduct/owner_shots/` (13 JPEGs, local).

## goal

Long low viaduct road bridge from the game's own art (deck + repeated piers, no towers / arch / cables), any span,
4 views, 5 zooms, with one-piece avenue / boulevard forms. Ids 31800..31999.

## verdict + deciding RVA

DONE. Package `bridge_viaduct`: every new road bridge, any span, is a viaduct. Stock deck 88 / 11271, a concrete pier
every third cell (31800 / 31801 = the plain pier 87 / 11265 recast in concrete), concrete abutment ramps (31802 /
31803). It deletes the eight stock ROAD Bridges records and inserts one record per axis, minLen 1, C = [deck, pier,
deck]; `FUN_1000122a` (first record with the axis and minLen <= span, BRIDGE_TYPES.md 2) then picks it for every span.
One-piece forms 31810..31821 through SPB; the deck cells use bridge_onepiece's forms. Excludes every bridge_mat_*
package (netpack: "stock record 0 deleted twice", measured).

Game-checked: water builds at spans 5, 6, 8, 12, 20, 47 (both axes, force off), Force bridge on land at 6, 12, 20, 40
and across a river valley, forced boulevard, avenue pair over water, save / reload 0 differences (two labs), package
uninstalled, stock game, sc3undo, a road under the deck, a road against a pier (refused), demolish, Big One 1024.

## built

- New `re/tools/netmod/viaduct_art.py` (art, manifest, offline sheets; `--pier hammer` keeps the dropped hammerhead
  try as a preview).
- New `re/tools/netmod/examples/bridge_viaduct/manifest.json` (16 variants, 10 bridge edits, 12 spb lines). Art in
  `art/` is gitignored: 2.5 MB, rebuilt by `viaduct_art.py build` in 8 s.
- `re/harness/src/sc3netmod_forcebridge.c`: VARCOL block in `fb_col_net` (a variant of a column counts as the column
  through `g_base`, so the viaduct piers and bridgemat's material towers refuse a drag across them and a forced span
  over a network like the stock piece). Off: `SC3NETMOD_FBVARCOL=0`. Measured: drag across pier 31800 refused with
  the existing `forcebridge.r_pier` text. No new text.
- New `verify/viaduct/RESULTS.md`, this file.

## proven game-side vs static only

Game: every row of the RESULTS table. Static: traffic direction per row on a viaduct pair (not run: the lab town's
approach cells are blocked by grown lots, RESULTS "Not run"; pieces copy the stock lanes), multiplayer (both PCs need
the package; PACKCHECK covers it at the join).

## blocked on

nothing

## files owned

- `re/tools/netmod/viaduct_art.py` (new)
- `re/tools/netmod/examples/bridge_viaduct/manifest.json` (new; art gitignored at
  `dev/viaduct/wt/re/tools/netmod/examples/bridge_viaduct/art/`, installed copy in `dev/viaduct/src/mods/netmod/packs/`)
- `re/harness/src/sc3netmod_forcebridge.c` (modified, VARCOL)
- `verify/viaduct/RESULTS.md` (new)
- `re/sessions/STATUS_viaduct.md` (new, hidden by .gitignore: `git add -f`)

## game-harness need

none left (claim released, no game running).

## owner calls

1. What the package replaces (built: every span, all four families, excludes bridge_mat_*). Alternatives: (a) spans
   6+ only, keep the plain girder for 1..5; (b) one family only (for example long suspension 18+), coexisting with the
   material packages of the other families; (c) per drag once a bridge type selector exists (BRIDGE_TYPES.md 3.1).
2. Pier look: concrete recast of the plain pier (built). The highway hammerhead pier was tried and dropped (views 1
   and 2 read detached); a hand-drawn hammerhead would be new art.
3. Pier rhythm: every third cell (built). Every second cell is the stock plain bridge's rhythm.
4. bridge_onepiece is required for parallel viaducts to draw as one (the decks are stock 88 / 11271). Ship them
   together.

## asks of other sessions

- orchestrator: record the grant use in NETPACK.md 11 (bridge_viaduct: 31800..31803 pieces, 31804..31809 reserved,
  31810..31821 one-piece forms, 31822..31999 free).
- forcebridge owner: VARCOL changes `fb_col_net` for every variant of a column (also bridgemat's towers); merge note.
