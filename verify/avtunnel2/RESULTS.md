# avtunnel2 results (round 2026-12-10 follow-up)

Owner: "you need to work on avenue tunnels, they should be wider and have a dedicated texture".

Verdict: done. An Avenue (2 rows) or Boulevard (3 rows) tunnel now shows ONE wide portal across all rows: a sandstone
headwall with a single wide stone arch, a lit tunnel mouth, the lane lines and the median running into it, and stepped
retaining walls on the outer sides. Checked in game in all 4 views at zoom 4 (all 5 zooms offline), both axes, both
ends, forced on flat ground (Berlin) and forced through a hill next to a stock-built tunnel (Seoul, height 71). Single
tunnels stay stock. Undo / redo byte-identical, saves carry only the stock ids, the stock game loads them, bulldozing
takes the partner, and the off switches work.

Test tree `dev\avtunnel2` (main 112bf8b8 + this branch). Windowed, posted window messages and Frida only, never the
real mouse, keyboard or foreground. One game at a time. Pictures: `owner_shots/` (JPEG, local, not committed).

## 1. Design

| choice | why |
|---|---|
| Same variants, same block | TWT (stream avtunnel) already writes a per-cell variant from the neighbour mask with the stock piece writer FUN_10008919 and maps removal at FUN_1001d761 / 0x1001d96d. Repainting its variants keeps every TWT rule (saved as stock ids, stock game loads single portals, off switch, bulldoze both ends, undo). |
| One wide opening (picture A), not a central divider (picture B) | The owner asked for wider. B puts a pier under the crown and reads as two openings again. Both rendered: `08_design_single_opening_vs_divider.jpg`. B stays available offline (`--style divider`). |
| Rendered, not pasted | `widetun_paint.py` ray-casts a model of the whole run (2 or 3 cells) in the engine's own projection (NET_ART.md section 2) and keeps in each cell's frame only the surfaces that lie in that cell. Every screen pixel belongs to exactly one cell, so the cells join with no seam in any draw order. |
| Stock mass and colours | Box top height 31.5 and the arch line at u 0.5 measured on stock 64 slot 0 (four top corners unprojected). Top and road textures sampled from stock 64 and road 29 frames of the same zoom at build time. Sandstone and stone colours from the stock portal (red 164..180 round the arch). No game pixels in the repo. |
| Floors per run length | An Avenue pair has the median on the shared edge (concrete kerb continuing the approach's grass median). A Boulevard's outer cells carry lanes into the middle cell, which holds the wide median and a low barrier. Positions measured on the approach pieces (avenue_lanes 11204, boulevard 20700 / 20701, zoom 4): sidewalk 0..0.13, edge line 0.16, avenue dashes 0.5, avenue median from 0.87; boulevard dashes 0.52 / 0.89, line 1.24, median 1.28..1.72. |
| Layers as stock | Layer 0 = the cell. Front slots: layer 1 = only the walls near an outer end (the stock side wing's role). Back slots: layer 1 = a full copy (as stock). The buried back face is left transparent in back slots (stock shows the hill there). |

## 2. Ids and the TWT change

| portal | pair a | pair b | middle | wide a | wide b |
|---|---|---|---|---|---|
| 64 (road along x) | 33900 | 33901 | 33902 | 33906 | 33907 |
| 63 (road along z) | 33903 | 33904 | 33905 | 33908 | 33909 |

Grant 33906..33919 used: 33906..33909. 33910..33919 stay free. Same ids as tunnel_twin 1.0 for a / b / ab, so saves
and the netvariant section are unchanged in kind.

`twt` lines take 3 or 5 ids. An end cell (mask 1 or 2) whose neighbour has a matching portal (same family, state,
height) beyond it too takes wide a / b: so the end cells of a pair and of a run of 3 or more get different floors.
The edit pass now runs over the work box + 2 (a third row turns the far row's pair look into the wide look). Off:
`SC3NETMOD_TWTWIDE=0` (1.0 rule: a / b on every end cell), `SC3NETMOD_TWT=0` (all stock), `SC3NETMOD_TWTRM=0`.
A 3-id line still works (wide = a / b).

## 3. Checks in game

| case | where | result | pictures |
|---|---|---|---|
| forced Avenue along x | Berlin 51..60, rows 55 / 56 | (52,55) 33901, (52,56) 33900, (59,55) 33900, (59,56) 33901; one wide portal both ends, 4 views | `01` |
| forced Boulevard along x | Berlin 50..59, rows 44..46 | ends 33907 / 33906, middles 33902; rows built one by one, each row's pass rewrote the earlier rows (pair -> middle / wide) | `02` |
| forced Avenue along z (63) | Berlin x 44 / 45, z 32..41 | 33904 / 33903 at z 33, 33903 / 33904 at z 40; 4 views | `03` |
| avenue continuing into the portal | Berlin, rows 55 / 56 extended east onto the city's avenue | the approach's tree median lines up with the portal's concrete median, sidewalks line up | `04`, `05` |
| through a hill, next to a stock-built tunnel | Seoul x 79..101, forced rows 115 / 114 beside Seoul's own tunnel at 116 (height 71, lengths 21 / 21 / 20) | the stock tunnel joined the run: ends 33907 / 33906, middles 33902 at both ends; one triple-wide portal in a built-up block | `10`, `11` |
| zooms | zoom 4 in game; zoom 0..4 offline | | `07` |
| undo (sc3undo, paused) | Berlin forced Avenue 41..50, rows 27 / 28, real Road tool drag (posted), Avenida in the panel | UNDO 70 ops, 0 failed, $14,565 refunded; REDO 70 ops; save 0 == save 2 and save 1 == save 3 byte-identical (`cmp_saves.py`) | |
| saves carry the base | Berlin test save | all 18 portal cells saved as 63 / 64 (`network_layer.py --tiles`), 0 variant ids | |
| save / reload, mods on | same save | "all 4639 variant tiles restored", TWT load pass wrote 0, all 18 looks back | |
| stock game load (`sc3dev run -Stock`) | same save | loads, stock single portals | `09` |
| off switch `SC3NETMOD_TWT=0` | Berlin traffic save | load pass put all 18 looks back to 63 / 64 | |
| bulldoze | Berlin, probe remove (manager vt+0x100) | 33901 at (52,55) took (59,55); 33902 at (51,45) took (58,45); 33907 at (51,44) took (58,44); stats "removal ids mapped=5, partners mapped=2"; after a retile the singles left went back to 64 | |
| traffic, A/B on one Seoul save, 4 min at top speed each | rows 114..116 | TWT on: Seoul's row 116 33 on (79,116), its west portal cell (80,116) and (101,116), 44 on (102,116); row 115 33 / 37 at its east end. TWT off: 37..40 at x 79 on all three rows, 24..54 at the east ends. City totals 561,861 / 572,239 (one sample each). Trips use the tunnels in both arms | |

`netpack.py validate examples/tunnel_twin`: OK, 10 variants, 40 frames each (warnings: some frames are taller than the
stock frame with the first-pass bit kept: the front-slot frames by 1 px; the back-slot ones are covered by their
full layer-1 copy, as stock does). `netpack.py selftest`: 0 failures. `sc3lang.py check`: 894 keys, 0 missing (no
new game text; the piece names are in the manifest).

## 4. Not covered, notes, owner calls

- **Stock tunnel question not driven by me.** The real Road tool drag (ft_r2 drag) could not aim on Seoul's hill
  ("error start", the cell search timed out) and direct commits build surface road. The hill case was run with Force
  tunnel instead, next to Seoul's stock-built tunnel, which joined the wide portal. TWT does not look at how a portal
  was built (any 63 / 64 with tunnel data at the same height); stream avtunnel showed a stock-rule pair in Seoul.
- **Forced tunnels hold no traffic density on their portal cells**, with TWT on and off alike (Berlin A/B: 0 on all
  four portal cells, identical approach pattern); a stock-built portal holds it (Seoul 80,116: 33). Not caused by the
  art. Whether trips cross a forced tunnel is not shown by the density grid; worth a look in forcetunnel.
- Rows at different heights, or with portals not side by side, stay single stock portals (as 1.0).
- Two avenues side by side (run of 4) get wide ends and two middles: two medians, one continuous arch.
- An avenue next to a plain road tunnel at the same height reads as a 3-run (Boulevard floor).
- The approach in the Berlin test kept the stock yellow-line 11204 (AVL did not convert that band): the portal floor
  has the white dashes of avenue_markings.
- Tunnel interiors (forced) still look empty, unchanged.
- Old saves: nothing changes until a retile or the load pass meets side-by-side portals.
- 1024 maps: not run (the pass reads the map size from the manager, as 1.0).
- Multiplayer: not run. Same as 1.0: passes run on each PC's own retile / load from the same map state and write
  art variants saved as the base.
- Owner calls: (1) single wide opening (A) or divider (B), picture 08; (2) the median inside the tunnel is a concrete
  kerb (avenue) / kerb + low barrier (boulevard), not grass.

## 5. Files

| file | change |
|---|---|
| `re/harness/src/sc3netmod_twt.c` | 5-id lines, wide-run ends, `SC3NETMOD_TWTWIDE`, stats |
| `re/harness/src/sc3netmod_rbt.c` | 1 line: TWT edit pass box + 2 |
| `re/tools/netmod/netpack.py`, `netpack.schema.json` | tunnel_twin_lines: 3 or 5 ids |
| `re/tools/netmod/examples/tunnel_twin/manifest.json` | 2.0.0, ids 33900..33909, names, description |
| `re/tools/netmod/twt_drive.py` | portal id set to 33909 |
| NEW `re/tools/netmod/widetun_paint.py` | the art (build / sheet / `--style divider`) |

Art: built by the script into `re/tools/netmod/examples/tunnel_twin/art/` (gitignored, 400 frames, real files, not
hard links) and installed in `dev\avtunnel2\src\mods\netmod\packs\tunnel_twin`. Release step:

```
py -3.12 re/tools/netmod/widetun_paint.py build re/tools/netmod/examples/tunnel_twin      # 15 s
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/tunnel_twin --tree stage/src   # ~7 min
pwsh re/scripts/sc3dev.ps1 build <name> -Mods sc3netmod
py -3.12 re/tools/netmod/widetun_paint.py sheet out.png --zoom 4 [--style divider]        # offline check
```

stage\src does not hold tunnel_twin yet (1.0 was never staged), so the release needs the install above.
