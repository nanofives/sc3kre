# highway_fork (task berlint, round 2026-12-09 item 7)

Highway fork T. A highway stem that forks into two diagonal legs landing side by side on a straight highway. The
shipped cities keep two "Highway Construction" tiles (15149, yellow / black edges and grating) where the legs land:
Berlin 5 junctions (the owner's picture is Berlin (215,89)), Frankfurt 2, Moscow 3. Stock routes only 3 of the 6 T
movements there. With this package the junction draws complete and routes every movement the far row allows.
Detail: `verify/berlint/RESULTS.md`.

- **Pieces** 33800..33809 (grant 33800..33899, NETPACK.md section 11; slots never move), one per footprint role:
  P0 / P1 (the two 15149 cells), Lm / Rm (the legs' full cells on the near row), Cl / Cr (the legs' full cells at the
  crotch), F0 / F1 (the far row), P0b / P1b (P0 / P1 without their crossing lanes, same art). Lit twins 33850..33859
  (+50), written at odd turns so the walls get the stock shading. Frame table from 15127 with ground under.
- **Art:** `hwfork_build.py art` (hwpaint scene: stem, both legs as stock diagonal bands, the through highway on top
  with the near parapet open where the legs join). Not shipped (game art, gitignored).
- **Lanes:** `hwfork_build.py lanes` (curve shapes 33860..33877), hand-authored on the stock node positions: through
  both ways, the legs' stock outer lanes (W -> stem, stem -> E), stem -> W (Cr -> Cl -> P0 -> F0) and E -> stem
  (F1 -> P1 -> Cr -> Cl). Turn matrices: auto from the lanes.
- **Table lines** (manifest `highway_lines`): `hwyp` + `hwys` + `hwyl` per piece, `hwfk <role> <piece>` (the rule,
  `re/harness/src/sc3netmod_hwfork.c`).
- **Rule:** load pass and every highway retile. Stem -> W is built only when F0 is the plain far straight, E -> stem only
  when F1 is (an on-ramp joining the far row there has no piece of ours): Berlin (215,89) gets E -> stem only, Berlin
  (144,50) and Moscow (176,150), (188,245) through traffic only.
- **Saves:** every cell saves as what the shipped city holds there (15149.0, 15106.0 / 11224.0, 15051 / 73): without
  the mod the city loads as shipped; with it the variant section restores the pieces.
- **Not built:** sloped ground, a footprint cell another block holds, any other 15149 shape (straight T side hits,
  diagonal crossings: other streams' blocks).
- **Off:** `SC3NETMOD_HWFORK=0` (not `SC3NETMOD_HWYT`, which is hwcore's proof rule).

Build and install:

```
py -3.12 re/tools/netmod/hwfork_build.py lanes re/tools/netmod/examples/highway_fork
py -3.12 re/tools/netmod/hwfork_build.py art re/tools/netmod/examples/highway_fork --jobs 8
py -3.12 re/tools/netmod/hwfork_build.py manifest re/tools/netmod/examples/highway_fork
py -3.12 re/tools/netmod/hwfork_build.py check re/tools/netmod/examples/highway_fork
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/highway_fork --tree <game tree>
```
