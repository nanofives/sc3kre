# mpcmds: player actions as replayable commands (round 2026-12-03)

Table and record format: `re/analysis/MP_COMMANDS.md`. Tools: `re/tools/mpcmds/mpcmd.js`, `re/tools/mpcmds/mpcmds.py`.
Every run: stock (`SC3MODS_LIST=sc3winonly.dll`), windowed, `Frankfurt, Germany.sc3`, every `cRZRandom::Seed` pinned,
disasters pref off, SIMDSTR obj+0xb8 zeroed (E1), speed 3, games spawned by Frida, under the test slot, only spawned
PIDs killed. Commands applied inside the clock hold at the end of day +k after the sim queue drained (E1/E3 rule).
"sim-equal" = the saves are byte-identical once the camera record 0x620EDFCE is zeroed (`sim_hash` in mpcmds.py).
Journal = every occupant insert / remove, zone cell / rect write, budget withdraw / deposit, network retile and terrain
altitude / water-table write from the first command until the end of that game day (mpcmd.js).

## Verdict

A player command is fully described by the arguments of the innermost commit call its tool makes after its own checks.
Recorded there in game A and replayed by calling the same function in game B, every class below gave the same city as
A. With a fire on top, the same record file gives two outcomes on different runs: disaster nondeterminism, not the
command path (p5, p7, p8).

## Runs

| run | what A does at day +10 (+12) | B gets | +stop 1 | +stop 2 | journal |
|---|---|---|---|---|---|
| p0 | E3 action: zone R low (UI tool), road net 1 (call), bulldoze (UI tool) | A's 3 records | +11 sim-equal | +60 sim-equal | equal, 136 |
| p1 | police + small park (UI plop tool), C low, I low, DeZone (UI zone tool), power line, rail, pipe, highway (net 3, 2, 5, 4) | 9 records | +11 sim-equal | +30 sim-equal | equal, 275 |
| p2 | raise, lower, level, water, trees x3 (UI terrain tools), ordinance, funding, bond, tax, autobudget; fire at +12 | 25 + 1 records | +13 identical | +40 **2 bytes differ** (SIMRCI section 0xc0ab8a88 +0x3a99) | equal, 41 |
| p3 | p2 without the fire | 24 records | +13 sim-equal | +40 sim-equal | equal, 40 |
| p4 | fire only | 1 record | +13 identical | +40 identical | equal |
| p5 | p2 script in BOTH games (no replay) | - | +13 identical | +40 identical, `2af7a89e` = p2 A | equal, 41 |
| p6 | a refused bulldoze (UI path, no commit) then fire | 1 + 1 | identical | identical | equal |
| p7 | both games replay p2's record file | file | +13 identical | +40 identical, `2af7a89e` = p2 A | equal, 41 |
| p8 | 4 games replay p2's record file | file | +13 identical (4) | +40 **A = D `2af7a89e`, B = C `7b919e9b`** | 41 / 41 / 97 / 47 |
| p10 | petition queue probe (38 queued), Marina via the shoreline tool, a road drag over the first river crossing with the dialog answered yes, petition id 1 answered no | 2 records (net with 2 asks, petition) | +11 sim-equal | +30 sim-equal | game thread equal (0 writes); 7 sim-thread swaps on one side only, see below |
| p9 | subway net 6, water pump (plumbing kind 2, placed, $300), subway station (kind 3: Place returned 0, refused inside Place, recorded and replayed as such), disasters_on, withdraw 500, deposit 200 | 6 records | +11 identical | +30 identical | equal, 17 |

p0's +11 A save before masking is `93cb0ac3...`, the same file E3 produced (verify/mpe2): the recorder changes nothing.

### The p2 difference is the fire, not the commands

- p3 (same commands, no fire): sim-equal. p4 (fire, no commands): identical.
- p5 and p7 reach the same +40 file as p2's game A, by script and by record. So the records reproduce the UI-driven game.
- p8: four games, the same record file, two outcomes. First divergent journal entries (`p8/*/mc.json`): game C logs 28
  occupant remove / insert pairs of grown buildings (SIMGEOM vtable 0x2bbe8, keys 207edc0e/57e/...) on the sim command
  thread during day +12; game D logs 3 pairs during day +13; A and B none before the end of day +13. The disaster
  instance log (`DSTR change`, twin.js) is the same sequence in all four. Handed to mpquake.

### p10, the optional proofs: what they do and do not show

- **Bridge answers (`asks`):** the drag over the Main (row 58, cells 64..72, 5 water cells) asked manager vt+0x140
  twice: 0x28b with cost 500 (the bridge question, NETBRIDGE.md) and 0x285 with cost 0. Game A answered yes to both
  (the proof driver stands in for the click). The record carried both answers. Game B's replay was asked the same two
  questions in the same order and gave the recorded answers. The drag still built nothing (vt+0xf0 returned 0) in
  both games, so the answer path is proven but a built bridge is not. What 0x285 asks was not looked up `[UNCERTAIN]`.
- **Petition:** the queue held 38 petitions at day +10 (petitioner manager vt+0x14). `PetitionerButtonPressed(1, 2)`
  was recorded and replayed. It made no write the journal sees, and the saves are sim-equal. This only shows the call
  path. Answering a real pending petition needs its id from the queue (vt+0x18 GetPetitionerHeaders or vt+0x20
  GetPetitionerStructure, record layouts not known).
- **Marina:** no land cell next to water (DirtBag IsWater vt+0x54) in Frankfurt passed the shoreline CanPlace
  (building layer +0x28), out of every cell that has water beside it. Not proven. The water test or the city may be
  wrong for it.
- **Journal window:** game A logged 7 grown-building swaps on the sim command thread during day +11 before the journal
  closed at the day end, game B logged none, and the +30 saves are sim-equal. So sim-thread entries in the window depend
  on where that thread is when the clock thread ends the day. mpcmds.py now also compares the game-thread entries alone
  (the commands' own writes). They are equal in every run p0-p10, p8 included.

### Found on the way

- The camera is saved (SIMSPR record 0x620EDFCE, `sc3_cityviewiso_save` 0x1001c041) and the UI tool path can move it,
  a direct replay does not (p0: one float, 127 vs 130). A fire moves both cameras to the fire (p2/p4: 224, 40). Not
  sim state; masked in the compare. mphash must leave it out.
- Department funding: the 6 departments do not share one vt+0x20 body. A hook on SIMADV 0x1000c792 saw the load-time
  calls of two departments but not the player change of department 0xa2963983 (first p2 run, the change never reached
  B). The recorder now hooks every distinct vt+0x20 of the existing departments at run time.
- While a city loads the game calls SetAutoBudgetEnabled, SetDisastersEnabled and SetFundingPercentage itself on the
  game thread (p2: 4 records at day -1). Records with day < 0 are kept out of `record.json` (`outside_days`).
- Tree tool: one of four cells was refused (cost 3, refused 1 at (24,33)); a refused click makes no commit call and no
  record, as designed.

## Reproduce

```
test-slot bash -c 'py -3.12 re/tools/mpcmds/mpcmds.py --tree dev/<n>/tree --inst dev/<n>/inst \
   --city "Frankfurt, Germany.sc3" --out verify/mpcmds/p1 --script verify/mpcmds/p1_tools.json --replay --days 11,30'
test-slot bash -c 'py -3.12 re/tools/mpcmds/mpcmds.py ... --out verify/mpcmds/p7 --record verify/mpcmds/p2/record.json --days 13,40'
```
Scripts: `p0_e3.json`, `p1_tools.json`, `p2_terrain_budget.json`, `p3_nofire.json`, `p4_fireonly.json`,
`p6_camera_fire.json`, `p9_more.json`. Saves (`*.sc3`) stay out of git.
