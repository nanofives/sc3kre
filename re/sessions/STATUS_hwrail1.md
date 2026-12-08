# STATUS hwrail1 (round 2026-12-06 part 4): one-piece highway and rail bridges

Workspace `dev\hwrail1\{wt,tree,inst}`, branch child/hwrail1 from main e5f5671f. Extra: `dev\hwrail1\src`, a
hard-linked copy of stage\src with `bridge_onepiece` 0.2.0 and `bridge_onepiece_rail` 0.1.0 installed. Its
`mods\netmod` is hard-linked into `tree\mods\netmod`, and the tree's own tables are kept as `tree\mods\netmod_release`.
stage\src is untouched. Results: `verify/hwrail1/RESULTS.md`. Pictures: `verify/hwrail1/owner_shots/` (9 JPEGs,
local).

## goal

Owner 2026-12-07, "autopista y riel": the one-piece treatment for highway and rail bridges. Study first (RVAs).

## verdict + deciding evidence

- **Highway: no change needed.** `FUN_10002693` (manager vt+0x148) builds both carriageways of a highway bridge as
  cell pairs from two records [CONFIRMED @ 0x10002693], and the pieces draw one deck, one median and one pier row
  (pictures 07, 08). The stock highway tool also refuses a highway band directly beside another (measured 4 times,
  U-087), so two highway bridges never touch.
- **Rail: built.** Same builder as road (`FUN_1000122a`, one record per axis, minLen 1, one family). New SPB rail mode
  plus package `bridge_onepiece_rail` 0.1.0 (ids 32800..32817). In game: load and edit passes, save / reload 0
  differences, rail-off / uninstalled / stock game equal to stock pieces, sc3undo, the 1024 map, road unchanged (242
  cells on `bvb_grown`). Trains: trips cross both rows with and without the variants, with no consistent difference
  over 3 games per arm. Sideways steps between parallel rail rows happen with stock pieces too.
- Also found (stock, U-088): a rail row directly beside a rail bridge is refused unless both rows cross terrain shaped
  alike, and a span-cell demolish removes both rail bridges whole (control with stock pieces: the same).

## built

- `re/harness/src/sc3netmod_spbridge.c`: rail mode. `SpbPass.net`, rail reader (manager vt+0x14c with netType 2,
  id pre-filter), `spb_rail_axis` / `spb_ramp_n` / `spb_axis_n`, `spb_run_net`, the rail twin altitude test
  (`spb_alt`), the `SC3NETMOD_SPB_RAIL` switch, the pass time in the rail log line, header. `spb_run` (road) keeps its
  signature and behaviour.
- `re/harness/src/sc3netmod_rbt.c`: SPB on the rail retile pass (net 2) in `rb_pass`, and in `rb_load_pass`.
- `re/tools/netmod/spbridge_art.py`: rail section (`rail_open_frames`, `_rail_pad`, `rail_hfn`, `build_rail`,
  `RAIL_*`), CLI `build <dir> --net rail`. Road functions, CLI and output unchanged (byte compare in RESULTS).
- `re/tools/netmod/netpack.py`: `onepiece_lines` accepts RAIL variants (CRLF kept).
- `re/tools/netmod/spb_preview.py`: `--family rail`. `spb_build.py`: `--tool road|rail|hway`. `spb_water.py`:
  `--width N`.
- New: `re/tools/netmod/examples/bridge_onepiece_rail/manifest.json` (18 variants, 18 `spb` lines).
- Docs: `re/analysis/BRIDGE_TYPES.md` 6, `re/analysis/NETPACK.md` 11 (grant row), `UNCERTAINTIES.md` U-087, U-088.

## proven game-side vs static only

Game-side: everything in the RESULTS table. That covers stock pairs over water by drag (x 6 / 18 cells, z 5 cells),
the load pass, the edit pass on a fresh drag, save / reload, rail off, uninstalled, the stock game, sc3undo, the
demolish control, the 1024 map (planted twin), road unchanged, the trains A/B, and the highway stock pictures.

Static only: zooms 0..2 of the rail art (built, checked offline at 3 / 4, in game at 2 / 3 / 4), the 3-row (mask 3)
middle variant (built, not seen in game), the altitude guard (no mismatched pair could be built), multiplayer.

## blocked on

nothing

## files owned

Modified: `re/harness/src/sc3netmod_spbridge.c`, `re/harness/src/sc3netmod_rbt.c`, `re/tools/netmod/spbridge_art.py`,
`re/tools/netmod/netpack.py`, `re/tools/netmod/spb_preview.py`, `re/tools/netmod/spb_build.py`,
`re/tools/netmod/spb_water.py`, `re/analysis/BRIDGE_TYPES.md`, `re/analysis/NETPACK.md`, `UNCERTAINTIES.md`.
New: `re/tools/netmod/examples/bridge_onepiece_rail/manifest.json`, this file and `verify/hwrail1/RESULTS.md` (MAIN).
**Art (gitignored, the only built copy):** `dev/hwrail1/wt/re/tools/netmod/examples/bridge_onepiece_rail/art/` (18
folders, each with 20 PNGs and an `anchors.json`). Rebuild in about 2 s with
`py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece_rail --net rail`. Installed
copy: `dev/hwrail1/src/mods/netmod/packs/bridge_onepiece_rail/`. A release needs `netpack.py install ... --tree
stage/src`.
Test cities: `dev/hwrail1/cities_keep/` (`hwr_stock_pairs.sc3` = three stock rail pairs + two highway bridges,
`hwr_onepiece_saved.sc3` = the same saved with the package). `tree/Cities/hwr_sac_plant.sc3` (Sacramento + planted
twin), `hwr_bigone_pair.sc3` (1024).

## game-harness need

none (claim released, no game of mine running).

## owner calls

1. **Package**: a second package `bridge_onepiece_rail` (not `bridge_onepiece` 0.3.0). The road package stays
   byte-identical, and rail can be left out on its own.
2. **No new mods-page row**: the existing "Puentes paralelos en uno" row (`SC3NETMOD_SPB`) covers road and rail. Rail
   alone goes off with `SC3NETMOD_SPB_RAIL=0` in sc3mods.ini [env]. The roadmenu comment puts the feature list at its
   last free line. Add a row if wanted (7 language keys).
3. **Piers**: both pier rows stay under the one deck (no new art drawn). A shared wide pier would be new art.
4. **Rail pairs are hard to build in stock** (U-088): a "double track" option in the rail tool (two rows in one drag,
   as roadmenu does for avenues) would make them easy.
5. **Mixed road + rail neighbours**: not built, and they do not fall out of this code (BRIDGE_TYPES.md 6.3).
6. **Highways**: nothing to do unless the owner wants highways allowed side by side (a change to the stock tool rule,
   U-087), which would then need the one-piece art for the outer edges.

## asks of other sessions

- Orchestrator: `sc3netmod_spbridge.c` and `sc3netmod_rbt.c` are shared with bridgemat / viaduct / bridgedeco edits.
  My hunks are additive except the `spb_run` -> `spb_run_net` split, the `spb_read` body and the `spb_cell` /
  `spb_run_of` network calls.
