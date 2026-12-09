# berlint: the incomplete small highway T in Berlin (round 2026-12-09, item 7)

Owner, 2026-12-09: "en berlin está esta intersección T pequeña incompleta [verify/round1209/owner_berlin_T.png]
podemos arreglarla?"

Verdict: fixed. The two hazard cells are stock piece 15149 "Highway Construction" that Maxis shipped inside the
Berlin save. A new sc3netmod block (HWFORK) plus a netpack package (`highway_fork`) rebuild that junction shape on
city load and on every highway retile. The junction now draws complete and routes up to all 6 T movements. The same
shape exists 10 times in the shipped cities (Berlin 5, Frankfurt 2, Moscow 3), and all 10 are rebuilt in game.

## 1. The place

The owner's picture is **Berlin, the junction whose 15149 cells are (215,89) and (215,90)**. View 1 at zoom 4
(`rb_lab cam 215,89 4 0`) matches the picture building for building: the red house, the glass tower, the blue
highway sign 15146 at (214,87), the rail cut behind it. A save loaded with mods off even comes back at the owner's
camera (`owner_shots/05`).

Cells (x,z = id.state), read from `Cities\Berlin, Germany.sc3` (network section 0x2147c2dd instance 1,
`network_layer.py`) and the same live in game (`np_drive.py cells`):

```
        x 213     214      215      216      217
z 87      .    15146.0    73.0      .        .
z 88      .    15118.0  11224.0  11223.0     .
z 89  15133.2  15122.2  15149.0  11224.0  15051.2
z 90  15137.2    73.2   15149.0  15106.0  15051.0
z 91  15141.2    73.2   15106.0  15052.0     .
```

The through highway runs along z on columns 214 / 215. The stem comes from +x on rows 89 / 90 (15051). Each stem row
bends into a diagonal leg (11224 / 11223 toward -z, 15106 / 15052 toward +z) that lands on column 215. The far column
214 has an on-ramp join (15118 / 15122, ramp 15133..15141 at x 213).

## 2. Cause (NO-GUESSING)

- **Saved data, not a mod leftover.** The shipped `Berlin, Germany.sc3` holds 15149.0 at both cells. The game draws the
  saved piece id, and the stock game (mods off) draws the same hazard (`owner_shots/05`).
- **Why the tiler writes it.** Offline retiler, `netrules explain <Berlin> 215 89 --net HWAY` and `215 90`: all 8
  neighbours are highway (Simple mask 0xff), no HWAY Simple rule matches in passes 1..4 and no Complex rule matches. In
  the final pass the first match is **`HWAY_GRND_final.txt` #15 (line 62): selector 0xf, `then [self:15149/0]`**.
  Verdict "agrees with the save" for both cells. No stock piece draws two legs' inner halves plus the through
  carriageway in one cell.
- **Routing.** 15149 has no exemplar prop 310 (turn matrix): `lanekit show 15149` prints no connects line. The legs'
  full cells only carry their own band: 15106 prop 310 = 0x40100802 (x- -> z-, x+ -> z+), 11224 = 0x02081040
  (z- -> x+, z+ -> x-). Reachability over the stock matrices in the canonical layout
  (`data/forkt_route_check.py`): **W->E NO, W->N yes, E->W yes, E->N NO, N->W NO, N->E yes**. So the near carriageway
  of the through highway is cut at the junction and the stem reaches only one side. Router probe (`hwtraffic_probe.py`,
  12 game months, released behaviour `SC3NETMOD_HWFORK=0`): **0 trips** used any of the 10 hazard cells in Berlin.

## 3. Same pattern in the shipped cities

Scratch matcher `data/forkt_match.py` over every `Cities\**\*.sc3` (4 turns, both halves of the pattern):
**10 junctions, 20 of the 46 stock 15149 cells** in the shipped cities.

| city | 15149 cells (P0, P1) | turn | built in game | movements |
|---|---|---|---|---|
| Berlin | (215,89) (215,90) owner's | 1 | yes | 5 of 6 (no stem -> W: on-ramp join on the far cell) |
| Berlin | (171,69) (172,69) | 0 | yes | 6 of 6 |
| Berlin | (215,143) (215,144) | 1 | yes | 6 of 6 |
| Berlin | (230,143) (231,143) | 0 | yes | 6 of 6 |
| Berlin | (144,50) (144,49) | 3 | yes | 4 of 6 (on-ramp joins on both far cells) |
| Frankfurt | (87,67) (87,68) | 1 | yes | 6 of 6 |
| Frankfurt | (214,179) (213,179) | 2 | yes | 6 of 6 |
| Moscow | (153,149) (154,149) | 0 | yes | 6 of 6 |
| Moscow | (176,150) (175,150) | 2 | yes | 4 of 6 |
| Moscow | (188,245) (187,245) | 2 | yes | 4 of 6 |

The other 26 stock 15149 cells (Frankfurt 4, London 2, Madison 6, Moscow 10, Sacramento 4) are other shapes. The
three I dumped (London (11,83), Frankfurt (168,95) and (209,219)) are a straight highway ending against another's side,
the stock T case of `verify/highways/STOCK.md`; the rest were not examined. Not in this task.

## 4. Fix

- **Block HWFORK** (`re/harness/src/sc3netmod_hwfork.c`, NEW, on hwcore's HWY base like HWSC; off
  `SC3NETMOD_HWFORK=0`). Runs in `rb_hwy` after HWSC on every highway retile and on the city-load pass. It matches the
  shape around a 15149 seed in 4 turns: the two 15149 cells (or its own P pieces), the 4 legs' full cells of the right
  family for the turn, the 2 legs' half cells at their exact stock id.state, highway on the stem, near row and far
  row, flat and unclaimed footprint. Then it writes the pieces at state = turn (lit twins at odd turns, hwyl).
  Stem -> W is built only when the far cell F0 is the plain far straight, E -> stem only when F1 is (an on-ramp join
  there has no piece of ours). A junction whose shape no longer holds is not kept and hwy_end re-tiles it as stock.
- **Package `highway_fork`** (`re/tools/netmod/examples/highway_fork`, builder `re/tools/netmod/hwfork_build.py`,
  both NEW). Pieces 33800..33809, lit twins 33850..33859, lane curve shapes 33860..33877 (grant 33800..33899). Art
  painted with hwpaint from one scene (stem, both legs as stock diagonal bands, the through highway on top, its near
  parapet open where the legs join). Lanes hand-authored on the stock node positions: through both ways, the legs'
  outer lanes, stem -> W (Cr -> Cl -> P0 -> F0) and E -> stem (F1 -> P1 -> Cr -> Cl). Turn matrices auto from the
  lanes, `hwfork_build.py check`: 0 warnings, twin check 0.0 .. 0.0013 per frame.
- **Saves**: every piece saves as the stock cell it replaced (hwys lines: 15149.0, 15106.0 / 11224.0, 15051 / 73).
- **Names** "Highway interchange (fork T ...)" with ENGLISH "Nudo de autopista": the netnames family row gives all
  7 language folders their stock interchange word (`netnames.py check`: 0 problems). No new UI text.
- No new art beyond the package's own pieces. No change to any other block.

Offline routing with the package (`data/forkt_route_check.txt`): both crossings 6 of 6, one crossing 5 of 6, through
only 4 of 6 (W->E, W->N, E->W, N->E).

## 5. Checks in game (windowed, posted keys and Frida only, my tree `dev\berlint\tree`)

| check | result |
|---|---|
| Berlin load, mods on | log `hwfork: load: fork T at ...` for all 5 junctions (3 with both crossings, (215,89) E -> stem only, (144,50) through only); live cells = the pieces / twins (`33852.1 33858.1 33854.1 33857.1 33851.1 33853.1` at the owner's junction) |
| Look, owner's zoom, 4 views | `owner_shots/01` (before / after, view 1), `02` before (released behaviour, `SC3NETMOD_HWFORK=0`) = the owner's picture, `03` after |
| Traffic, router | 12 game months each arm, same city: trips using the 10 former 15149 cells **0 (off) -> 257 (on)**: owner's 5, (171,69) 77 + 82, (230,143) 53, (215,143) 40, (144,50) 0. City totals 39,227 / 38,096 trips, highway arrivals 674 / 681 (one game per arm). `data/trips_hwfork_*.json` |
| Traffic, animated cars | 12 frames at view 1: cars and buses drive over the junction cells (`owner_shots/06`) |
| Save + reload, mods on | the save holds 0 variant ids in its tiles (10 x 15149.0); reload: "all 4617 variant tiles restored", `hwfork ... kept=5`, live cells = the pieces again (`owner_shots/04`) |
| Mod save loaded without mods (`-Stock`) | loads, both cells 15149.0, draws the stock hazard (`owner_shots/05`) |
| Frankfurt, Moscow loads, mods on | log: Frankfurt (87,67) and (214,179) both crossings; Moscow (153,149) both, (176,150) and (188,245) through only; pictures `owner_shots/08`, `09` |
| Mod saves vs shipped files | Berlin, Frankfurt, Moscow saved with the mod: **0 cells differ from the shipped file in the 7x7 window of each of the 10 junctions**, 0 variant ids in the tiles. Elsewhere the saves differ from the shipped files in 1547 / 663 / 693 tiles: not attributed (other blocks and the sim ran for game years) |

Not checked in game: an edit next to a built junction (a highway retile keeps or reverts it; same HWY helpers as HWSC,
static only), a 1024 map (no fork T in Europolis 1024; the block has no map-size code), a multiplayer session.

## 6. Notes

- Mod off / old saves: without sc3netmod the city is exactly as shipped. Old saves made with earlier releases hold
  15149 there, and the load pass rebuilds the junction.
- Multiplayer: the rule is a pure function of the map cells and runs in the load pass and the retile passes that every
  peer runs, so lockstep peers build the same pieces. Not tested in a session.
- Avenue / boulevard junctions: the block only reads highway cells and only seeds on 15149 or its own pieces; claimed
  cells refuse it. No other block's code changed. Not re-run in game this round.
- Seen once, not mine: one Frankfurt launch logged `### forcetunnel: manager vtable 0x1002c7bc does not hold the shipped
  +0x138 / +0x140 - FORCETUNNEL OFF` (the Berlin launch before it did not). Relayed to the orchestrator.

Pictures (local, never commit): `verify/berlint/owner_shots/01..09`.
