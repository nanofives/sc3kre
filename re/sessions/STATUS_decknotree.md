# STATUS decknotree (round 2026-12-11, owner: "don't put trees on avenues on bridges") - DONE, merge-ready

Workspace `dev\decknotree\{wt,tree,inst}` plus `src` (hard-linked copy of stage\src with bridge_onepiece 0.5.1 and
avenue_bridge 0.5.0 installed, link-safe). Branch child/decknotree from main cf1d6aa8. Results:
`verify/decknotree/RESULTS.md`, pictures `verify/decknotree/owner_shots/` (local).

## Verdict

Boulevard middle-row one-way deck forms are grass only, no trees, every look, 4 views, 5 zooms (`bvdeck_art.TREES =
[False]`). Land slope twins 33612..33615 keep their trees. Art only: ids, lanes, code unchanged.

## Proven

- `netpack.py validate` exit 0 for all 12 changed packages.
- bridge_onepiece: 800 of 800 middle-form layer-1 frames equal the tree-free two-way middle form.
- In game, zoom 4: the long suspension boulevard in bvdeck's lab, converted at load, shows a grass median and no trees.
  Its land slope cells keep theirs.
- Offline sheets of the four families, before / after.

## Static only

bridge_mat_* / viaduct / deco looks in game (no stage tree holds them). Same `bv_forms` path, art rebuilt.

## Files owned (worktree dev\decknotree\wt, uncommitted)

- re/tools/netmod/bvdeck_art.py, spbridge_art.py, bridgemat.py, viaduct_art.py, deco_art.py
- re/analysis/BRIDGE_TYPES.md (5.1e)
- re/tools/netmod/examples/<12 packages>/manifest.json (version + decknotree note): bridge_onepiece 0.5.1,
  bridge_viaduct, bridge_mat_{long_grey,long_green,susp_concrete,susp_redbrick,arch_steel,arch_green},
  bridge_deco_{lamps,towers,statues,obelisks} 0.2.1
- gitignored art (only copies): examples/<those 12>/art/43xxx..44xxx (list in RESULTS)
- MAIN: verify/decknotree/RESULTS.md, verify/decknotree/work/ (dnt.py driver, logs), this file

## Game-harness need

None left. Game closed, claim released.

## Notes for the orchestrator

- My inst's sc3netmod.dll was built from MAIN's source (owload) for the test. The worktree branch does not hold owload
  and I changed no C code.
- stage\src still holds bridge_onepiece 0.4.0 / avenue_bridge 0.4.1 (pre-bvdeck), checked unchanged after my install.
