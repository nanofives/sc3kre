# STATUS spbridge (round 2026-12-06 part 3)

Workspace `dev\spbridge\{wt,tree,inst}` (+ `src`, `rel`: a linked copy of stage\src with the package installed and its
staged test build), branch child/spbridge from main 5e586860. Results: `verify/spbridge/RESULTS.md`.

## goal

1. How the game picks the bridge type, RVAs, where a player choice could enter -> `re/analysis/BRIDGE_TYPES.md`.
2. One-piece avenue bridge from stock art, 4 rotations x 5 zooms, every stock road family, netpack package, off switch.
3. Boulevard (3 rows) if it falls out of the same code.

## verdict + deciding RVA

- Type pick: `FUN_1000122a` (manager vt+0x144, called from `FUN_10014a23` with the ROAD vector `DAT_100323b0`): the
  first Bridges record whose axis matches and whose minLen <= the number of water cells. Length and axis only: 1..5
  plain, 6..9 arch, 10..17 suspension, 18+ long suspension. Price per water cell is the same for every type.
- One-piece bridges WORK in game for all 4 families, both axes, avenues (2 rows) and boulevards (3 rows), forced and
  over water, on a 1024 map. Block SPB (`sc3netmod_spbridge.c`) writes variants with the open side towards the twin;
  art from the stock frames (layer 1 = the side in front, the turned slot = the side at the back).
- Ramps 18051 / 18050 keep stock art (short median at each end): follow-up.

## built

- New: `re/harness/src/sc3netmod_spbridge.c` (SPB block; hidden by .gitignore: `git add -f`).
- `re/harness/src/sc3netmod_rbt.c` (table line, edit pass, load pass, stats, install gate), `sc3netmod.c` (skip `spb`
  lines in the variant table reader, include).
- `re/harness/src/sc3resize.c`: one `k_mt_rows` line (mods page row "Puentes paralelos en uno", [env] SC3NETMOD_SPB).
- `re/harness/lang/{es,en,de,fr,it,nl,sv}.txt`: `resize.mt_spbridge` (`sc3lang.py check`: 822 keys, 0 missing).
- `re/tools/netmod/netpack.py` (CRLF kept), `netpack.schema.json` (CRLF kept): manifest key `onepiece_lines`.
- New: `re/tools/netmod/spbridge_art.py` (art + package build), `spb_shots.py` (4-view sheets), `spb_build.py` (avenue
  drags), `spb_cells.py` (cell reads).
- New: `re/tools/netmod/examples/bridge_onepiece/manifest.json` (114 variants, 114 `spb` lines). `art/` gitignored.
- New: `re/analysis/BRIDGE_TYPES.md`, `verify/spbridge/RESULTS.md`, this file.

## proven game-side vs static only

Game: load of older saves, builds (edit pass), save / reload (0 differences), stock-game load (stock pieces), off
switch (equal to stock), demolish (stock Collapse takes both rows, control with SPB off), sc3undo (byte-identical undo
and redo), traffic (each row one direction, 0 side steps, arrival 83.5% as before), Big One 1024, mods page row.
Static: a fresh stock (non-forced) water build (same retile pass, converted at load in roadmenu's save), multiplayer.

Tools: netpack validate exit 0 (expected warnings); netpack selftest 38 ok / 0 failed, stopped at the 1-hour limit in
the U1/U2/U4 install round trips (not rerun); sc3lang check 0 missing.

## blocked on

nothing

## files owned

as "built" above. Package art to copy before any merge / release: `dev/spbridge/wt/re/tools/netmod/examples/
bridge_onepiece/art/` (or rebuild with `py -3.12 re/tools/netmod/spbridge_art.py build <package dir>`, 45 s).
Release needs `netpack.py install re/tools/netmod/examples/bridge_onepiece --tree stage/src` (about 5 min).

## game-harness need

none left (claim released, no game running).

## owner calls

1. **Bridge type selector** (not built): per drag, wrap manager slot +0x144 and pass a one-record vector
   (`BRIDGE_TYPES.md` 3); UI = a "Puente: Auto / Viga / Arco / Colgante / Colgante largo" row on the road panel. A family
   whose minLen is above the span would build without towers (k = 0), so either offer only fitting families or add
   short records. Picture: owner_shots/10 shows the four families.
2. **Suspension towers**: built as Brooklyn layout (inner legs kept as a central pier, two arches). Alternative: one wide
   arch (not possible from stock art). Picture: owner_shots/03.
3. **Arch**: inner trusses cut up to the deck + 20 px, the tops kept as one canopy, inner stone pylons kept. Picture:
   owner_shots/02.
4. **Middle of the deck**: today plain asphalt between the two yellow centre lines (one per direction, stock paint).
   Could be a painted median line or a narrow median (needs new art). Pictures 01..04.
5. **Ramps** 18051 / 18050: short median of inner railings stays at both ends; a ramp variant is a follow-up.
6. More bridge kinds / material variants (e.g. a concrete viaduct): not built.

## asks of other sessions

- Orchestrator: grant 31000..31199 for `bridge_onepiece` in NETPACK.md 11 (uses 31003..31119).
- langrev: the 5 new `resize.mt_spbridge` lines in de / fr / it / nl / sv are mine (one line each after mt_roadmenu).
