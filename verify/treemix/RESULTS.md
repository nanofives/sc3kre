# treemix: mix tree styles like building styles (round 2026-12-17)

Simtropolis NicoMT 12-12: "the ability to mix tree styles, much like you can already do with building styles".
Workspace `dev/treemix` (branch `child/treemix` from main ebffd4e9). Mechanism and RVAs: `re/analysis/TREEMIX.md`.

## What the game did

Tree look is its own scheme axis (landscape, flora set, building set), one flora set per city, picked with the stock
"Trees" icons (base trees + 4 FloraSets folders). A set re-points the same 29 tree ids at its own art, so a city shows
one tree style, and changing the icon in City Properties re-skins every tree. Saves keep only type and density per
cell; trees are re-drawn from those on load.

## What is built

| Piece | What it does |
|---|---|
| netpack `flora_sets` + package `tree_mix` (`netpack_florasets.py`, `treemix_build.py`) | each of the 5 styles gets its own 29 tree ids (id + 100000 x (style + 1)), art copied from the install at install time, nothing stock replaced |
| sc3netmod TREEMIX (`sc3netmod_treemix.c`, `SC3NETMOD_TREEMIX=0` = stock) | a new tree takes one of the ticked styles, picked by a hash of its cell (no RNG draw, same on every PC); a re-planted tree keeps its style; City Properties no longer re-skins trees; the city saves its ticked styles and each tree's style (record `0x54524545`) |
| sc3resize TREEBOX (`sc3resize_stylepick.c`, `SC3RESIZE_TREEBOX=0` = no boxes) | one checkbox under each Trees icon in New City and City Properties, as the building boxes. None ticked = the picked icon's style |
| sc3mp | City Properties record carries the tree boxes ('T' block after the style keys), applied on every PC; join manifest line `env SC3NETMOD_TREEMIX_ACTIVE` refuses a guest that would plant other ids |

No box shows when the tree_mix package is not installed (log `tree_mix copies ### NOT installed`).

## In-game check (dev/treemix tree, Roadless Paradise, windowed, posted input and sc3mp test lines only)

Driver `verify/treemix/run_check.py` (phases mix / reload / old), test-tree install `verify/treemix/install_overlay.py`.
Patches: P1 cells x 19..24, z 97..104; P2 x 25..30; P3 x 31..36; tree tool three times per cell.

| Check | Result | Picture |
|---|---|---|
| Old city loads | `treemix: load: no tree styles (stock trees, the city's own style)`; 3,054 trees, all stock ids | `t0_old_city_loaded_stock_trees.jpg` |
| Set A only (Jungle; the skin is the base trees) | P1: 42 Jungle, 6 stock (cells that already had a tree keep it), nothing else. PASS | `t2_jungle_only_then_jungle_desert.jpg` (upper patch) |
| A + B (Jungle + Desert) | P2: 27 Jungle + 16 Desert + 5 stock, nothing else; P1 unchanged. PASS | `t2_...` (lower patch) |
| The real dialog | City Properties opened with 5 tree boxes, Desert + Jungle ticked; a posted click on the Black Forest box + OK: `TREEBOX> OK: tree boxes 0E`, `styles 1C`; P3: 20 Jungle + 13 Desert + 15 Black Forest | `t1_city_properties_tree_boxes.jpg`, `t3_...` |
| Save + reload | save `3139 tree(s), 85 of them in a mixed style: written`; reload `3139 tree(s) planted from the loader, 3139 saved style(s)`; P1 and P2 counts equal before / after. PASS | `t4_reloaded_styles_kept.jpg` |
| Old city again | no tree styles, 3,054 stock ids, same view as before. PASS | `t5_old_city_same_view_unchanged.jpg` |
| Mods off (`sc3dev run -Stock`) loads the mixed save | loads and runs (75 s watched); the mixed trees show in the city's own style, as the stock save only holds type and density | `t6_mods_off_loads_mixed_save.jpg` |

Logs: `verify/treemix/work/run_mix.log`, `run_reload.log`, `run_old.log` (13 of 13 checks pass).

## Not checked (light testing)

- Multiplayer session (the record / apply / manifest code builds; no two-game run).
- New City with boxes ticked (same code path as City Properties: `SetCityScheme from New City`; terrain-generated trees
  go through SetFloraDensity and so follow the mix).
- The release install itself (`netpack.py install examples/tree_mix <stage\src>`) was not run here. `netpack.py validate
  --tree stage/src examples/tree_mix` merged tree_mix with every package installed in the stage source without an error
  (about 30 min, the report printed after the merge; the OK line itself was cut by my `tail`).
