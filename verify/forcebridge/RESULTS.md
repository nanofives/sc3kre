# forcebridge results (round 2026-12-06)

Owner request: "a button to force bridge, be able to build bridges on land". Branch `child/forcebridge`, block
FORCEBRIDGE in `sc3netmod.dll` (`re/harness/src/sc3netmod_forcebridge.c`), notes `re/analysis/FORCE_BRIDGE.md`.
Tree `dev\forcebridge\tree` (LAN base + loader + all mods built from the branch), windowed, one game at a time. Drags go
through the game's own drag commit (manager vt+0xf0, `re/tools/netmod/nb_drive.py build`, which answers the cost
question Yes), cells and heights read with `re/tools/netmod/fb_probe.py`, pictures are in-process frame dumps
(`nramp_cam.py`), never a cursor. Test city `fb_terrain.sc3` = Roadless Paradise with a dry valley (plateau 88, floor
82, centre 134,30) and a ridge (82 to 88, centre 134,80) written into the terrain grid by `fb_terrain.py`; land 82,
water 80.

## Verdict

Forced bridges over land work for road and rail, with the stock bridge families chosen by length, the stock cost
question and the stock pieces: on flat land, over a dry valley, over a span that is part land part water, and as a
link in a populated city, where trips use it (traffic below). Save / load with and without the mods keeps every
piece. Removing one tile removes the whole bridge, as in stock. Ridges and spans over an occupied cell are refused
before anything changes. Networks under the deck are not possible yet: the measured blocker and the options are in
`FORCE_BRIDGE.md` section 4.

## Arms (final build unless noted)

| arm | setup | result |
|---|---|---|
| A1 flat road | mode 2, road (8,58)-(26,58), 19 cells | suspension bridge 11225 11202 32 18051 / 11268 11269 83 82 81 11268 11269 83 82 81 88 / 18051 32 11202 11225, one question 0x28b $1,100, ground under the deck unchanged (82). Shots 01, 02 |
| A1 earlier build, deck surface = ground | same drag | question 0x28b then refusal 0x285 with the near approach already terraformed (vertices 87 / 85): the approach road `FUN_100077e7` fails its first test (terrain vt+0x104). This set the rule "deck surface = lower end - 2" |
| A2 dry valley | road (121,30)-(147,30), 27 cells | long layered bridge 16067 / 11304..11300..11304 / 11266 16067 at the plateau, ends 88 / 88, surface 86, valley floor unchanged, $1,900. Shots 03, 04 |
| A3 ridge | road (122,80)-(146,80) | refused before the stock builder: "ground under the span (88) higher than both ends (82)". Earlier build (no pre-check): the stock builder refused only after terraforming the near approach (125: 91, 126: 89). One vertex at the drag's first cell still changes: manager vt+0x118 levels the drag ends inside `FUN_10014a23` before the bridge call, the same for a refused water bridge |
| A4 rail flat | rail (8,64)-(26,64) | stock rail viaduct 18002 16008 46 59 / 90 16002 x5 16002 / 59 46 16008 18002, $1,100. Shot 06 |
| A5 mixed | road (24,56)-(50,56): x 24..33 land, 34..45 water | long layered bridge, surface 80 = the water level. Shot 05 |
| A6 forced span over a network | mode 2, road z-runs at x=17 and x=19 across the A1 bridge and the A4 rail bridge | refused before the builder (span cell holds a surface occupant), the stock 0x285 dialog, nothing built |
| A7 network under a land bridge | mode 0, stock road (19,50)-(19,66) and (17,50)-(17,66) | road built on both sides; the bridge cells keep 83 / 11268 and the rail bridge cell 16002 (every bridge piece is Protected); no crossing piece: two disconnected road halves. Same as a road dragged across a stock water bridge. Shot 06 shows the two roads passing under the decks with the gap |
| S1 save, reload with mods | A1..A5 saved (menu save), game restarted | 94 cells on 4 lines read before and after: 0 differences (piece, state, height) |
| S2 reload with mods off | `sc3dev run -Stock` on the same save | 94 cells: 0 differences. The stock game keeps a bridge piece whatever is under it |
| T1 traffic, Berlin | copy of Berlin (pop 801,727): road x=63, z 16..47 straight; z 24..34 demolished with the bulldozer's own call (`fb_drive.py demolish`, $55), then mode 2, road (63,20)-(63,38) | suspension bridge 18050 / 11270 11272 11275 11274 11273 x2 11271 / 18050 joins both halves, $1,100. Shot 07. Sim at speed 3 then 4 for about 26 game months (TRIPMODES month 24834 -> 24860), saved: `surf_live` = `surf_snap` = 62 on every cell z 15..44 of the line, the 11 bridge cells included, after 26 monthly decrements (original save: 117 on the same cells). Pieces unchanged afterwards. Shot 08 |
| R1 removal | A1 rebuilt in a fresh copy, remove one span tile (15,58) | cells 11..23 removed (ramps and span), slope pieces 32 / 11202 / 11225 stay: the stock Collapse walk |
| E1 panel export | `sc3_force_bridge_blocked(n)` read in game (text language Spanish) | road NULL, rail NULL, highway "Puente forzado: solo carreteras y v\xedas de tren" |

Grid orientation for `transit_layer.py --grid`: cell (x, z) is CSV (z, N-1-x), the zone-raster convention (memory
project-zone-raster-orientation); confirmed here by the straight road line.

## Not done / limits

- Highway bridges (manager vt+0x148 `FUN_10002693`) and power lines: not forced, the panel gets a reason.
- Networks under the deck: blocker measured (A7), options costed in `FORCE_BRIDGE.md` 4, nothing built.
- Multiplayer: a session replays drags from their Apply arguments on every PC, each with its own local mode, so a
  session ignores the force mode (stock drags) and the panel export says so. Forced bridges are not replayed.
- Undo (sc3undo) of a forced bridge: not run.
- 1024 maps: not run (nothing in the block depends on map size; the band is read per drag).
- The reason for a refusal shows only in `sc3netmod.log`; the player sees the stock bridge refusal dialog.

## Needs owner check

- A Windows Firewall prompt for `dev\forcebridge\tree\Apps\SC3U.exe` ("permitir redes públicas y privadas") opened at
  the first launch and stays on top of the game window. It can only be answered with the real mouse.
