# avtunnel results (round 2026-12-10, item 8)

Owner: "two tunnels together have a dedicated texture, avenue tunnels included" (picture `verify/round1210/owner_08.png`).

Verdict: the stock game has NO twin portal. owner_08 is two stock single portals side by side, each one's side wing
drawn over the next arch. This stream adds the dedicated look: package `tunnel_twin` (6 ROAD variants of the two
portal pieces, ids 33900..33905) and sc3netmod block TWT, which writes them on side-by-side portals of the same axis,
direction and height. Avenue (2 rows) and Boulevard (3 rows) tunnels, forced and stock-built, both axes, now read as
one double / triple portal with shared piers in all 4 views. Bulldozing, undo, save / reload, the stock game and
traffic checked in game.

Test tree `dev\avtunnel` (main 4539d678 + this branch). Windowed, posted window messages and Frida only, never the
real mouse, keyboard or foreground; one game at a time. Pictures: `owner_shots/` (JPEG, local, not committed).

## 1. How the stock game draws two tunnels side by side

| what | evidence |
|---|---|
| Road tunnel portals are piece 64 (road along x) and 63 (road along z), both "Road Tunnel Entrance"; no other road portal exists | `netcat.py list`: 63, 64 road; 18019 / 18024 rail; 18027..18030, 18088..18091 highway |
| The tunnel builder `FUN_1001c102` takes the portal from the 4-entry table `DAT_10031fd8[dir]` (road; `DAT_10031fe8` rail): d0 = 64.0, d1 = 63.0, d2 = 64.2, d3 = 63.2 (`id << 8 \| state`), entry `[dir]`, exit `[(dir + 2) & 3]` | [CONFIRMED @ 0x1001c102, export lines 383-411; netcat "ramp table ROAD @ 0x10031FD8..E4"] |
| The piece writer `FUN_10008919` creates the occupant with that id / state and stores the tunnel's direction and length in it (QI 0x41658d28, vt+0x44 = `FUN_1000ccd3`: piece +0x18 bit 17 flag, bits 18-19 direction, 20-27 length); it reads no neighbour | [CONFIRMED @ 0x10008919, 0x1000ccd3, 0x1000cd01] |
| Tiling never changes a portal: 63 / 64 are in `ROAD_GRND_Protected.txt`; `ROAD_GRND_Convert.txt` 158-165 make neighbours read them as road 29 | rule files |
| Shipped cities: 10 portals (Mount Herrang 4, Seoul 6), none with a portal beside it | `network_layer.py` over the 16 cities |
| The art: 40 frames = 2 layers (CSATTRIB layer flags 0x80810002). In the two FRONT-view rotation slots (64: 0, 1; 63: 0, 3) layer 1 is the side face that faces the camera (smaller frame, other anchor); in the two back slots layer 1 is a second full copy of layer 0. Layer 1 is drawn in a later pass than the neighbours' layer 0 (NET_ART.md 8.2), so a portal's side face lands on top of the next arch | frame sizes / anchors per slot; offline composite of two 64s reproduces owner_08 (`owner_shots/01_owner08_two_stock_portals.jpg`) |
| Three side by side (Boulevard): three single portals, the wedge twice | tunhl's `c_on_boulevard_after`, our `03_avenue_stock_game_same_save.jpg` |

Why our forced / roadmenu rows look the same: they place the same stock portals row by row through the same writer
(`ft_tun` calls `FUN_10008919` with the table entry), so nothing differs from stock. Nothing in the forced planner or
the row loop writes a wrong id; there was just no twin piece to write.

## 2. The fix

**Art** (`re/tools/netmod/twintun_paint.py build <package>`): no new pixels. Each variant is the stock portal with
layer 1 left blank in one or both front slots (a fully transparent PNG of the stock frame's size, so the stock anchor
stays); every other frame is the stock frame. Measured in game: the camera sees the +x / +z faces in view 0,
+x / -z in 1, -x / -z in 2, -x / +z in 3, so the face lies on opposite world sides in the two front slots and a pair
needs one portal with the face off in one slot and the other portal in the other slot. The first build (one variant,
face off in both slots, on one portal of the pair) left the wedge in views 1 and 3: `work/b_av_portal_z4r3.jpg`.

| portal | face off in slot 0 (a) | other front slot (b) | both (ab, middle of a triple) |
|---|---|---|---|
| 64 (road along x) | 33900 | 33901 (slot 1) | 33902 |
| 63 (road along z) | 33903 | 33904 (slot 3) | 33905 |

(Grant 33900..33919: 33906..33919 stay free. The orchestrator's note had 33901 as the 63 variant; the 3-per-portal
design moved 63 to 33903..33905.)

**Package** `re/tools/netmod/examples/tunnel_twin` (manifest; art built by the script, gitignored): variants inherit
the portal's Set, Protected and Convert rows (netpack inherit), `trblkatt` copy_base, names in the manifest,
`tunnel_twin_lines` `twt 64 33900 33901 33902` / `twt 63 33903 33904 33905`. netpack.py: new raw-line key (check,
table write, "placed" set), schema entry.

**Block TWT** (`re/harness/src/sc3netmod_twt.c`, off `SC3NETMOD_TWT=0`): on RBT's ROAD retile pass (work box + 1) and
the load pass (whole map). For every portal (stock or ours) at state 0 / 2: bit 0 = the cell on the first front
slot's face side holds a portal of the same piece, state and altitude (word0 bits 22-29), bit 1 = the same on the
other side; 0 = stock, 1 = a, 2 = b, 3 = ab. Face sides: 64.0 +z / -z, 64.2 -z / +z, 63.0 +x / -x, 63.2 -x / +x.
Written with `FUN_10008919` at the cell's own altitude, same state, and the tunnel direction and length read from
the piece, exactly as the stock builder passes them. With `SC3NETMOD_TWT=0` the passes write the stock portal back.

**TWTRM** (same file, off `SC3NETMOD_TWTRM=0`): bulldozing a portal runs manager vt+0x100 = `FUN_1001d761` (only
pointer: slot 0x1002c8bc). It looks `id * 256 + state` up in the tunnel tables 0x10031fd8..0x10032028 and only on a
hit walks to the other portal (id via `FUN_1001a93d` at 0x1001d96d) and removes it [CONFIRMED @ 0x1001d761].
Measured before the fix (Seoul): bulldozing a stock portal (82,91) took its partner (100,91); bulldozing a twin look
(80,115) removed nothing at either end. Fix: the slot gets a wrapper that maps a TWT id in the id argument to its
portal, and the call at 0x1001d96d a thunk that maps the partner's id. Only TWT ids are mapped (INHERIT leaves that
site alone for ramps). After: bulldozing 80,115 (33901) removed 97,115; bulldozing 52,55 (33901) removed 59,55
(33900): both ends twin looks.

Files: `sc3netmod.c` (+2 lines: include, table skip), `sc3netmod_rbt.c` (+14 -1: declarations, line reader, install,
two pass calls, stats), new `sc3netmod_twt.c`, `netpack.py` (+12 -1), `netpack.schema.json` (+5), new package manifest,
new `twintun_paint.py` (art + offline sheet), new `twt_drive.py` (test driver: forced rows with the mode re-armed per
row, portal list).

## 3. Checks in game

| case | where | result | pictures |
|---|---|---|---|
| forced Avenue along x, real Road tool drag (posted), one question 14,565 | Berlin 51..60, rows 55 / 56 | portals (52,55)(52,56)(59,55)(59,56); TWT: 33901, 33900, 33900, 33901; one double portal at each end, 4 views | `04_avenue_x_twin_4views_zoom4.jpg` |
| forced Avenue along z (63) | Berlin x 44 / 45, z 32..41 | 33904 / 33903 at z 33, 33903 / 33904 at z 40; double portal in all 4 views | `05_avenue_z_twin_4views.jpg` |
| forced Boulevard (3 rows) along x | Berlin 50..59, z 44..46 | middle rows 33902 (both faces off), outer a / b; triple portal, shared piers | `06`, `07` |
| stock tunnel rule (Force tunnel off), next to Seoul's own tunnel | Seoul z 115 beside z 116 | stock question 0x253 at 16,000; built 80..97 (length 17) as the stock walk predicts; (80,115) / (80,116) became 33901 / 33900, each keeping its own length (17 / 20); the other ends (97 / 100) are not side by side and stay stock | `08_stock_rule_tunnels_seoul_views_2_3.jpg` |
| zoom 1, 2, 3 in game; zoom 4 above; all 5 zooms offline | Berlin | same look at every zoom | `09`, `02` |
| single tunnels untouched | Seoul load pass: 6 stock single portals, 0 written; every single forced tunnel in the logs: 0 written | | |
| undo (sc3undo, paused) | Berlin forced Avenue 41..50, rows 27 / 28 | Undo: "70 op(s), 0 failed, $14565 refunded"; save before == save after undo byte-identical; Redo: 70 ops; save after build == save after redo byte-identical (`cmp_saves.py`) | |
| save / reload, mods on | that save | netvariant section restores 4,635 variants; all 18 twin looks back; TWT load pass writes 0 | |
| saves carry the base | that save | every portal cell saved as 64 / 63 (`network_layer.py`) | |
| stock game loads it (`sc3dev run -Stock`) | that save | loads; every portal reads 63 / 64; single-portal look | `03_avenue_stock_game_same_save.jpg` |
| off switch `SC3NETMOD_TWT=0` | Seoul twin save | load pass put the saved twins back to 64 | |
| traffic, A/B on one save, 8 game months at top speed each | Seoul z 116 tunnel line (79 T, portals 80 / 100, 101 T) | TWT on (80,116 = 33900): surf_live 48 / 27 / 19 / 48; off (stock 64): 30 / 13 / 16 / 31; city totals 730,751 / 713,722: trips go through the twin-look portal as through the stock one | |
| bulldoze | see TWTRM | partner removed, as for a stock portal | |

`sc3lang.py check`: 894 keys, 0 missing (no new game text; the piece names are in the manifest). `netpack.py
selftest`: 0 failures. `netpack.py validate examples/tunnel_twin`: OK, 6 variants, 40 frames each.

## 4. Not covered, notes, owner calls

- Traffic through BOTH rows of an Avenue tunnel was not measured: none of the test avenues joins the road network
  at both ends (Berlin's forest, and in Seoul the stock dead-end rule kept removing the new row's east end). The
  three looks share the portal's TrBlkAtt, Convert rows and tunnel data, and differ from it only in layer-1 art; the
  A/B above measures look a (33900).
- Highway tunnels: not touched (they already ship two-lane portals 18027..18030).
- Rail tunnels side by side keep the stock look (18019 / 18024 not in the package). Same method would work.
- A double portal needs the same direction and altitude. A forced Avenue always has both (row 2 reuses row 1's
  level); stock tunnels built next to each other at different levels stay single.
- Old saves: nothing changes until a road retile or the load pass meets two side-by-side portals (none in the 16
  shipped cities).
- 1024 maps: the pass reads the map size from the manager (up to 4096); not run on a 1024 map.
- Multiplayer: not run. The passes run on every PC's own retile / load from the same map state and write only art
  variants, saved as the base; the removal mapping returns the stock result. Static only.
- Test-tool incidents (not TWT code): (1) a refused forced row built through a Frida job opened its refusal dialog;
  closing it with the generic `dismiss_tips.py` ended that game without a crash record (the sim had stopped at the
  modal). (2) `SetZoomAndRotation` called from Frida (SIMSPR 0x1001d1d9) faulted at +0x1D1FC reading a NULL camera
  pointer (view +0x158); only Frida and SIMSPR on the stack.
- Owner call: the twin look keeps the stock pier and arches (no new art). A wider single facade, or a dedicated
  centre pier, would need painted frames (art kit route).

## 5. Reproduce

```
py -3.12 re/tools/netmod/twintun_paint.py build re/tools/netmod/examples/tunnel_twin     # 40 blank frames, 1 s
py -3.12 re/tools/netmod/twintun_paint.py sheet out.png --zoom 4                         # stock vs twin, offline
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/tunnel_twin --tree <stage src copy>
pwsh re/scripts/sc3dev.ps1 build <name> -Mods sc3netmod
py -3.12 re/tools/netmod/twt_drive.py rows X0,Z0 X1,Z1 N OX,OZ [MODE]                    # forced rows, per-row mode
py -3.12 re/tools/netmod/twt_drive.py portals X0,Z0 X1,Z1
```
