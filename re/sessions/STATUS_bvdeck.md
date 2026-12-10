# STATUS bvdeck (round 2026-12-11, items 3, 4 and the one-piece lanes known issue) - DONE, merge-ready

Workspace `dev\bvdeck\{wt,tree,inst}` plus `treeN` (second linked tree: this build's tables) and `src` (hard-linked
copy of stage\src with the 6 packages installed; its 6 manifests are its own files). Branch child/bvdeck from main
cb040560. Results: `verify/bvdeck/RESULTS.md`; pictures `verify/bvdeck/owner_shots/` (local).

## Goal

- Item 3: trees on the boulevard slope / transition cells before a bridge. Item 4: boulevard decks with 3 lanes per
  direction, the flat boulevard's dashed markings, edge lines and median. Known issue: 2 lanes each way on one-piece
  avenue decks, 3 on boulevard decks.

## Verdict

Causes: masks 1 / 2 shared by avenue rows (solid median-side line 0.16) and boulevard outer rows (land: dashed divider
0.12); middle row asphalt; forms copy the stock lanes (one lane per direction per row) and AVB / BVB merge into them.
Fix: new one-way form set (grant 43000..44499) picked by AVB / BVB "one-way mode" (both ends convert, every cell has a
form) and SPB; existing ids, art and the fallback unchanged. SC3NETMOD_OWDECK=0 off.

## Built

- sc3netmod.dll 726,016 bytes (`build_mod.ps1 -Mod sc3netmod`, 0 errors).
- bridge_onepiece 0.5.0 (230 one-way forms), avenue_bridge 0.5.0 (33612..33615), bridge_mat_* / bridge_viaduct /
  bridge_deco_* 0.2.0 (one-way forms in their blocks). Lane tooling owlanes.py (+ seams, tracks).

## Proven game-side vs static only

Game: old save loads byte-identical (1,211 cells); 4 bridges convert on an edit (avenue over water, avenue forced on
land, long suspension boulevard forced on land, plain avenue in the traffic town); fallback cells byte-identical
(refused far end, untouched bridges); save / reload 0 differences; stock load 0 ids >= 20000; OWDECK=0 load; cars in
both eastbound lanes (59 / 41% vs 100% one lane before). Two in-game bugs found and fixed (heal guard, SPB box).
Static: crossing under a deck, boulevard over water, boulevard traffic, sc3undo, 1024 map, multiplayer.

## Blocked on

nothing

## Files owned (worktree dev\bvdeck\wt, uncommitted)

- re/harness/src/sc3netmod.c, sc3netmod_rbt.c, sc3netmod_avl.c, sc3netmod_bv.c, sc3netmod_spbridge.c
- re/tools/netmod/bvdeck_art.py, owlanes.py, owlanes_seams.py, owlanes_tracks.py (new); spbridge_art.py,
  approach_art.py, bridgemat.py, viaduct_art.py, deco_art.py, netpack.py (spb masks 4..8, bvbw, link-safe remanifest),
  netpack.schema.json
- re/analysis/BRIDGE_TYPES.md (5.1e)
- re/tools/netmod/examples/: manifests of bridge_onepiece, avenue_bridge, the 6 bridge_mat_*, bridge_viaduct, the 4
  bridge_deco_*; new ow_*.lanes.json (20 per package) and avenue_bridge/bvbw_3361[2-5].lanes.json
- gitignored art (only copies): examples/<those packages>/art/43xxx..44xxx, avenue_bridge/art/33612..33615 and the
  source copies art/20701, art/27108..27111

## Game-harness need

None left. All my games are closed. The harness claim was held by mpunder (scoped to its own tree) all along; my runs
used only dev\bvdeck and its own inst.

## Asks of other sessions

- matunder: given the final one-way id list; told that crossings keep merge mode (one-way crossing forms would need
  new ids). Told about and fixed the stage\src manifest incident (RESULTS "Incident").
