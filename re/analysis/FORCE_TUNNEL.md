# Force tunnel (round 2026-12-06, stream forcetunnel)

Owner request: "a button to force tunnel (which also terraforms around it on the parts where a tunnel won't fit".
Code: `re/harness/src/sc3netmod_forcetunnel.c` (block FORCETUNNEL, off switch `SC3NETMOD_FORCETUNNEL=0`) and the shared
mode switch `re/harness/src/sc3netmod_forcespan.c` (with stream forcebridge). Results and pictures:
`verify/forcetunnel/RESULTS.md`. SIMNTWRK.DLL, image base 0x10000000, Ghidra VAs.

## 1. The stock tunnel rule

| step | where | what |
|---|---|---|
| drag build | manager vtable 0x1002c7bc slot +0xf0 = `FUN_10014a23` | path = the drag's highlighted cells; funds check `cost <= GetTotalFunds` (`0x10014b48..0x10014b5e`); bridge try (+0x144 / +0x148) when the network has bridges and the path has > 3 cells |
| tunnel try | `0x10014fa3` call slot +0x13c = `FUN_1001c102` (road 1 / rail 2); `0x10014f1a` slot +0x138 = `FUN_1001ca1a` (highway 4) | args: occupant manager, count, netType, FIRST, LAST, SECOND-TO-LAST cell (12 bytes each: x << 8, z << 8, 0), out cell, two shorts `[CONFIRMED @ 0x10014f44..0x10014fa9]` |
| entry test | `FUN_1001c102` | the LAST cell of the drag: its corner heights (DirtBag vt+0x48) must rise >= 4 along the drag (sum of the two edge rises); h = its lowest corner |
| walk | same | forward while every corner of the next cell is >= h + 4; the first cell below that is the exit; a map edge refuses; entry..exit >= 3 cells |
| cost | same | BudgetLayer (manager +0x38) GetCost(0x3e86) x (cells - 1), question `vt+0x140(0x253 "Do you want to construct a tunnel for %s?", cost)`, refusal `vt+0x140(0x284, 0)`, WithdrawFunds vt+0x14 |
| terrain | `FUN_10009613(x, z, h, net)` | 10 vertices: portal edges h / h + 4 and the two vertices past the exit at h. The 4 cells around the vertex must hold nothing, flora (occupant type 5), or a piece this network may replace (manager vt+0x14c) that is not Protected (`FUN_1001a7f7`); then `FUN_1001a581` -> DirtBag vt+0x84 SetVertexAltitude, flora removed `[CONFIRMED @ 0x10009613]` |
| pieces | `FUN_10008919(occ, cell, idstate, h, dir, length)` | entry `DAT_10031fd8[dir]` (road) / `DAT_10031fe8[dir]` (rail), exit `[(dir + 2) & 3]`; dir -x 0, -z 1, +x 2, +z 3. Table entries are `id << 8 | state` (live: 0x4000 = piece 64 state 0) |
| path after | `0x10014fb0..0x10014fc2` | on success the caller pops the last cell and pushes the cell past the exit, so the road resumes beyond the hill |
| things above | `FUN_1001c102` reads heights only | nothing on the cells above a stock tunnel is tested: buildings, zones and networks may sit on top (measured: rail 18080 at 76,26 and road 29 at 80,26 above a forced tunnel kept) |

DirtBag (manager +0x30, CodeView `cISC3DirtBag`): vt+0x48 GetVertexAltitude (the higher of dirt and water), +0x4c
GetVertexAltitudeDirt, +0x50 GetVertexAltitudeWater, +0x54 IsWater, +0xa8 / +0xac CellCountX / Z, +0xd0 / +0xd8
InCellBounds / InVertexBounds, +0xec MaxAltitudeDelta (= +0xc0 MaxAltitudeDeltaAllowed = 4, SIMDIRT 0x10006eb0).
Terraform prices: Raise / LowerTerrain add `units x BudgetLayer GetCost(9) / 4` and `GetCost(10) / 4` (SIMDIRT
0x1000bc90 / 0x1000c130).

## 2. Forced mode

`sc3_force_span_get() == 1`, road or rail drag (net 1 / 2):

- A straight drag of n >= 5 cells P0..Pn-1: road at P0, entry portal at P1, tunnel under P2..Pn-3, exit portal at Pn-2,
  road at Pn-1 (the stock tunnel shape, both ends inside the drag).
- Portal level h: every level from (lower portal cell's lowest corner - 4) up to (higher portal cell's lowest corner) is
  tried; the one that moves the fewest terrain vertices wins (ties: fewer height units, then the higher level). Edge k
  (near edge of cell k): e0, e1 = h; e2 = h + 4; e3..en-3 >= h + 4 (raised where lower: the stock walk's own cover test);
  en-2 = h + 4; en-1, en = h.
- Spread: every vertex that changes pulls its 8 neighbours to within MaxAltitudeDelta (4); raises spread anywhere,
  lowers do not dig into the covered band; at most FT_R = 24 cells from the run, at most FT_MAXMOVE = 200 vertices.
- Refused (nothing built, nothing charged, reason in the game's Engineer's Report): water on the run or next to a moved
  vertex; a moved vertex dug to or below the water table (DirtBag vt+0x50; a cut to 80 under water level 82 flooded both
  pits); map edge; a moved vertex next to a building or another network (strict, except on the run's two road and two
  portal cells, where the stock portal rule applies); an existing tunnel on the same line (a portal on the run, or an odd
  number of portals before it: tunnel interiors hold no occupant, so the occupancy test alone saw them free); a bent or
  short drag; not enough money; too much spread.
- Cost: stock tunnel price + earthworks at the Raise / Lower prices + the road price of the 2 road cells (the stock drag
  is called with that cost, so its own funds check and charge use it). One question with the total.
- Hooks: slot +0xf0 (plan, ask or refuse, then call through with the 4 end cells only: given every cell, the stock drag
  consumed a road dead end on the run line) and slot +0x13c (place: terrain with `FUN_10009613`, pieces with
  `FUN_10008919` exactly as `FUN_1001c102` does, withdraw, path rewritten to [P0, Pn-1], out = Pn-1). Both chain to the
  value found in the slot.
- Highway (+0x138) is never forced. Multiplayer (stream mpforce, 2026-12-09): the `net` record carries the recording
  PC's mode and sc3mp sets it around the apply on every PC (MP_COMMANDS.md section 8); the plan is computed from the
  cells and the terrain, which a session keeps identical. Before that, a session ignored the mode. Rail stays stock while SIMNTWRK+0x1c102 is detoured by
  another DLL (thronekidd's MoonRailNative.dll returns "no tunnel" there for network 2 while Lay Moonrail is on).

## 2b. Round 2 rules (2026-12-06, verify/forcetunnel/RESULTS.md "Round 2")

- The question is modal and comes before FUN_10014a23's point filter (FUN_10021b37()->vt+0x8c vt+0x30 == 0x23, the drag
  highlighter grid at [[[obj+0x6c]+0xc]+0xc], code at obj+0x2c). The 4 cells passed and the code are saved before the
  question and put back after it; without that, answering it with the mouse left no valid cell and nothing was built.
  A Yes that still does not reach the tunnel call shows a reason; nothing of ours is charged then.
- Refusals are shown after the drag: `force_span_dialog_later` (sc3netmod_forcespan.c) posts WM_APP+0x5F8 to the game
  window; both window procedures show it with `force_span_dialog_msg`. A modal refusal inside the Road tool's Apply
  (Avenue row 2) faulted in the line-selection mouse-up handler (SIMNTWRK+0x2597F). Forcebridge refusals use the same path.
- A single off-axis last cell of the drag (the mouse-up over relief) is dropped.
- Batch (`sc3_force_span_batch`, roadmenu Avenue / Boulevard rows): later rows reuse row 1's level, keep earlier rows'
  portal and cover points fixed, may reshape their slope spread, may sit next to their road / portal cells.
- Measured: undo is one sc3undo step (terrain, pieces, money); trips use a forced tunnel (Berlin control: the same gap
  without it carries 0).

## 3. Open

- Highway forced tunnels (`FUN_1001ca1a`, 2 lanes, the 4 HWAY tables): not done.
- Avenue rows are planned one at a time: a refused later row leaves the earlier rows built. Planning all rows first
  needs the row count and side from roadmenu before row 1.

## 4. Round 2026-12-09 (stream ftberlin): "always an error" in Berlin

Owner: Force tunnel on flat ground with trees in Berlin always failed (sc3mods-2026-12-08b). Results:
`verify/ftberlin/RESULTS.md`.

- **Cause: start-up order race, not the trees.** `forcetunnel_install` accepted manager slots +0x138 / +0x140 only when
  they held the stock functions (SIMNTWRK 0x1001ca1a / 0x10006018). sc3resize's roadmenu wraps +0x140 (`rdm_ask`, one
  question per avenue) from its own thread, and both threads wait for SIMNTWRK. When roadmenu got there first the log
  said `### forcetunnel: ... does not hold the shipped +0x138 / +0x140 - FORCETUNNEL OFF` and Force tunnel was off for
  the whole session: the Road / Rail panel greyed the box with "Tunel forzado desactivado", F9 had no handler. Measured
  2 of 6 starts on 2026-12-09 (one of them the first, cold start; live +0x140 = sc3resize.dll+0x82e0).
- **Fix FTSLOTWRAP** (`ft_slot_ok`, off `SC3NETMOD_FTSLOTWRAP=0`): a slot we only call through counts as shipped when it
  holds the stock function or a wrapper in another module (our calls go through the vtable, so the wrapper runs as it
  does for the stock builders). A slot pointing elsewhere inside SIMNTWRK (another build) still turns the block off.
- **Trees do not block.** Occupant scan of Berlin (`re/tools/netmod/ftb_scan.py`): 8,048 tree cells, all occupant type 5
  on manager layer +0x3c (SIMGEOM flora vtable +0x29bcc), ids 7..12 and 7001..7056 (no clash with the portal ids 63 / 64 /
  18019.. that `ft_tunnel_overlap` looks for). `ft_cell_free` and the stock `FUN_10009613` let type 5 through, and
  `FUN_10009613` removes the flora of the 4 cells around each moved vertex (layer +0x3c vt+0x48 when vt+0x74). Nothing is
  charged for the trees, as in the stock tunnel and road builders. Built over trees in Berlin: road, rail, Avenue,
  40 cells, 7 cells.
- Other occupants (static, from `ft_cell_free`): on the run's two road and two portal cells the stock portal rule applies
  (nothing, flora, or a non-Protected piece this network may replace). Everywhere else the ground moves only under
  nothing or flora: any other occupant type (buildings, other networks, power lines included) refuses with "hay un
  edificio u otra red". The Berlin scan found only types 1, 2 and 5 in the three layers, so zoned empty land does not
  refuse. Rubble and water pipes: not measured [UNCERTAIN: occupant type of rubble; whether pipes sit in these layers].
- Seen, not fixed (roadmenu row loop, `sc3resize_roadmenu.c`): after a forced Avenue the tunnel cells of both rows show
  the Road highlight colour until the city is reloaded (zoom does not clear it; the drag highlighter grid reads 0 there).
  Also in round 3's `r3/t_pass_after.jpg`. Single-row forced tunnels do not show it.

## 5. Round 2026-12-10 (stream avtunnel): twin / triple portals

Owner: "two tunnels together have a dedicated texture, avenue tunnels included". Results: `verify/avtunnel/RESULTS.md`.

- **Stock has no twin portal.** Road portals are only 64 (along x) and 63 (along z); `FUN_1001c102` writes them from
  `DAT_10031fd8[dir]` through `FUN_10008919`, which reads no neighbour; Protected keeps the tiler off them. Two side by
  side are two single portals. Each portal's layer 1 in the two front-view slots (64: 0, 1; 63: 0, 3) is the side face
  that faces the camera, drawn in a later pass over the neighbour's arch: the wedge in the owner's picture.
- **Fix (block TWT, `sc3netmod_twt.c`, package `tunnel_twin`, ids 33900..33905):** three looks per portal with that
  face left out in the first front slot, the other, or both. On every ROAD retile and city load, a portal whose
  neighbour on a face's side holds a portal of the same piece, state and altitude gets that face off. The camera sees
  +x / +z (view 0), +x / -z (1), -x / -z (2), -x / +z (3). Written with `FUN_10008919` keeping altitude, state and the
  tunnel direction / length (piece +0x18 bits 17-27). Off `SC3NETMOD_TWT=0` (puts stock back).
- **Removal (TWTRM):** manager vt+0x100 = `FUN_1001d761` finds the other portal only for ids in the tunnel tables; a
  wrapper on the slot and a thunk at 0x1001d96d map the TWT looks to their portal. Off `SC3NETMOD_TWTRM=0`.
