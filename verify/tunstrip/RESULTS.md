# tunstrip: wide tunnel portal, light strip on top (tunnel_twin 2.2.0), 2026-12-11

Owner call: on the wide tunnel portal, replace the light grey ledge along the top of the headwall with the game's light
strip on the top surface, as the stock single portal draws it. Everything else stays as 2.1.0.

## 1. What changed (art only, no DLL, no table, no ids)

- `re/tools/netmod/widetun_paint.py`: look `stock` is now 2.2 (headwall ends at the box top, no cope, no ledge). The 2.1
  geometry stays reachable as `--look stock21` (used for the comparison pictures). New `_strip_top`, `Tex.top_profile`.
- The top is one surface from the headwall front edge back: the stock top's colour profile along u (median over v, the
  stock strip rows bridged), then the strip along the whole run, 0.06 .. 0.11 behind the front edge (stock 64: 0.56 .. 0.61
  over 0.5), stopping 0.075 short of each run end (stock: v 0.075 .. 0.925). Strip colour and the top profile are sampled
  from the stock portal frames at build time, so no game pixels are stored.
- `re/tools/netmod/examples/tunnel_twin/manifest.json`: 2.2.0.
- `widetun_paint.py build` rebuilt 400 frames (45 s). `netpack.py validate`: exit 0 (same "taller than source frames"
  warnings as 2.1).

## 2. Offline pictures (stock single portal | 2.1.0 | 2.2.0), 2 face views each
`owner_shots/01` Avenue zoom 4, `02` Avenue zoom 3, `03` Boulevard zoom 4, `04` Boulevard zoom 3. At zoom 3 the strip is
about one pixel thick, as in the stock portal.

## 3. In game
Test tree `dev\tunstrip\tree` (main build, no DLL change), tunnel_twin 2.2.0 installed in `dev\tunstrip\src` (hard-linked
copy of stage\src, stage\src ledger hash unchanged), the 14 changed overlay files copied into the tree (deleted first).
Windowed, one game, posted key (P) and Frida only, my PID only, frame dumps deleted. Harness: owload's claim was live;
owload agreed to one parallel game (no build, no sc3probe).

| case | cells | TWT ids | result |
|---|---|---|---|
| forced Avenue along x, Berlin | rows 55 / 56, x 51..60 | 33901.2 / 33900.2 at x 52, 33900.0 / 33901.0 at x 59 | strip on the top, no ledge, 4 views, zoom 4 (`05`, `06`) |
| forced Boulevard along x | rows 44..46, x 50..59 | 33907 / 33902 / 33906 | same (`07`, `08`) |

Same ids as 2.1.0. Zoom 4 only (as asked). First launch of the session crashed on my first camera call (view job before
`bp_drive.py isofind` had filled the view cache); relaunched, ran isofind first, no further fault.

## 4. Not covered
Saves, TWT rules, undo and multiplayer are untouched by an art change. Zooms 0..2 in game not looked at (offline sheet
only for 3 and 4).

## 5. Release step
```
py -3.12 re/tools/netmod/widetun_paint.py build re/tools/netmod/examples/tunnel_twin
py -3.12 re/tools/netmod/netpack.py uninstall tunnel_twin --tree stage/src
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/tunnel_twin --tree stage/src
```
Install takes about 1 h with 38 packages and must run with a long timeout.
