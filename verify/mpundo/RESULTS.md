# mpundo: undo / redo of a mayor's own actions in a session (round 2026-12-03 multiplayer, phase 3)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpundo. MP_DESIGN "Undo in sessions" (owner: own actions only;
orchestrator default: refused with a message when a later action by another mayor touched the same cells). Base main
55466ade. Code: sc3undo.c (section "multiplayer session"), sc3mp_cmd.c (undo record, journal scope around every applied
record), 2 lines in sc3mp_turn.c, 1 line in sc3mp_session.c. Spec: re/analysis/MP_COMMANDS.md section 5.4. Harness:
re/tools/sc3mp/mpundo_test.py. Every run: two real games on LIVING-PC, host A (player 0, "Ana") + guest B (player 1,
"Beto") through the real session (127.0.0.1), Frankfurt, windowed, one test slot, only our PIDs stopped, posted input only.
Saves compared with re/tools/mpe1/cmpsec.py, then deleted.

## Verdict

**Undo and redo work in a session as session commands, own actions only, while the session is paused. Both setups PASS:
every step applied the same on both games, 41 of 41 boundary hashes equal, saves at day 40 byte-identical, the APPLY lines
of both games equal entry for entry (15 / 15). A refused undo leaves the city unchanged on both games and shows the
message on the refused mayor's screen only.**

| step (paused at the same boundary on both) | all 12 mods, LOCKSTEP=1 (final_allmods.txt) | stock + sc3mp + sc3undo (final_stock.txt) |
|---|---|---|
| 1 A builds a park at (140,30) | applied on both, park 14311 | same |
| 2 B builds a park at (214,66) | applied on both | same |
| 3 A undoes | `undo by player 0: undid entry 1 of 2 (building, 4 ops, $112)`: A's park gone, B's stays, on both | same |
| 4 A redoes | `redid entry 1 of 2`: park back on both | same |
| 5 A builds a road (166..171, 10) | `net 1, 6 cells, ret 1` on both | same |
| 6 B builds a road across it (169, 6..14) | `net 1, 9 cells, ret 1` on both (ROADOVER cleared trees + an industrial building) | same (stock keeps the trees, stops at the building) |
| 7 A undoes | **refused**: `entry 3 (player 0 network, 39 cells) shares cell (161,17) with entry 4 (player 1 network, applied)`; cells unchanged on both; A's chat: "No se puede deshacer: Beto construyó encima", nothing on B | refused, shared cell (164,13), 30 cells |
| 8 B undoes | `undid entry 4 of 4 (206 ops, $115)`: cells exactly as after step 5, the trees and the industrial building (8300) B's road cleared are back | same (118 ops, $90) |
| 9 A undoes | allowed now: `undid entry 3 of 4 (124 ops, $60)`: cells exactly as after step 4 | same (60 ops) |
| 10 B redoes | **refused**: entry 4 shares a cell with entry 3 (A's, undone: B built on it); B's chat: "No se puede rehacer: Ana cambió las mismas celdas" | same |
| 11 A redoes | cells exactly as after step 5 | same |
| 12 B redoes | cells exactly as after step 6 | same |
| resume, then A presses undo at day 30 | refused before sending: "Pausa la partida para deshacer o rehacer" on A | same |
| day 40 | hashes 41 / 41 equal, saves byte-identical, cells as after step 12 | same |

Regression, all mods: mpmodcmd_test.py modcmd **PASS** (regress_modcmd/), every mod action as before; its undo / redo lines
are now applied as commands on both games (`undo by player 0: nothing of player 0 to undo`, `redo by player 1: nothing`).

Pictures (owner_shots/, PNG + 1400 px JPEG): A_step7_undo_refused (A's chat shows the refusal), B_step7_no_message (B's
screen at the same moment: no line), B_step10_redo_refused.

## How it works

1. **Which mayor.** The host stamps the sender's player id into the top byte of each record's `seq` when it takes the
   record (sc3mp_turn.c host_take_cmd, host = 0). Every PC applies the same bytes, so every PC knows the mayor.
2. **Journal at the apply.** sc3mp's cmd_apply calls `sc3undo_mp_begin(player, class, press, paused)` before every record
   and `sc3undo_mp_end()` after it. City edits (zone, demolish, net, building, terrain, trees, water margin, netmod
   template) open a journal scope that records the same primitives as a tool scope in single player (occupant Insert /
   Remove, zone cells, altitude / water vertices, blocked cells, retiles, traffic bytes, funds). Same records, same order:
   every PC holds the same journal (its own occupant pointers). The local tool scope stays off in a session (the commit
   is swallowed there).
3. **Undo is a record.** Ctrl+Z / Ctrl+Y / the minimap buttons go to sc3mp (class 26, body u8 redo). Sent only while the
   session is paused; it comes back as a sub-turn and every PC runs `sc3undo_mp_undo(player, redo)`: the mayor's latest
   applied entry (redo: earliest undone one), unless refused. The refusal message goes to that mayor's chat (and ticker)
   only; the APPLY line is the same on every PC.
4. **Refused when** another entry made after it and still applied shares a cell (undo), or for redo also an earlier entry
   it was built on that is undone now; nothing of that mayor to undo / redo; the session is not paused; not enough funds
   to redo. A new entry by a mayor drops that mayor's undone entries (ends the redo branch), as in single player.
5. **Paused only, and why.** The journal replays raw writes (Remove / Insert of the same occupant objects, old zone and
   altitude bytes, traffic grid bytes) that are right only against the city the action left. While the session runs the
   sim grows buildings on new zones, rewrites the traffic grids and can remove the occupants an entry holds, so a replay
   would write stale bytes or remove what is not there (single-player sc3undo clears its journal on unpause for the same
   reason). The session's own pause is used (sc3mp_turn.c turn_paused, applied at the same boundary on every PC), not the
   city's pause counter city+0x140, which a modal window raises on one PC only. The first record applied while the
   session runs clears the journal on every PC.

## What "the same cells" means, measured

An entry's cells are the zone / blocked cells it wrote, the 4 cells around each altitude / water vertex, and the cell rect
(occupant vt+0xd0, inclusive) of every occupant it inserted or removed, deferred retile swaps included. A road re-pieces
the existing road network around it, so A's 6-cell road counted 30 cells in stock (the parallel road at z = 11, the road
along x = 165 and (161..164, 13) were re-pieced) and 39 cells with sc3netmod, whose passes also re-piece pieces up to
7 cells from the drag ((178,3), (161,17); SC3UNDO_OPLOG=1 lists every op). The first shared cell reported in step 7 is
(164,13) stock and (161,17) with netmod, neither on A's drag, though the roads also cross at (169,10).

These are real conflicts for the journal: both entries removed and re-inserted the same piece objects, so replaying A's
entry after B's would remove a piece that is no longer there and insert a second piece on the cell. So two road edits
near each other conflict even when the drags do not meet. A narrower rule would have to drop swaps that re-insert an
identical piece (needs the piece descriptor read from the occupant; not done).

## Not covered / open

- Terrain presses: records of classes 5..11 carry the press id (u32 tail, sc3undo_mp_press) so one press is one entry, as
  in single player. Static only: the test driver cannot press a terrain tool (no real mouse).
- Deferred writes: retiles and traffic bytes that land after an apply are added to that entry until the next record is
  applied (as in single player, until the next action). A record that reached one PC before that PC finished the deferred
  work would split the bytes differently: a hash mismatch, healed by RESYNC. Not seen (each step waited 1.5 s; human
  clicks are slower than the next frame).
- `undo.ini enabled=0` on one peer: that PC journals nothing, an undo would differ there (hash mismatch -> RESYNC). Not run.
  sc3undo.dll missing on one peer is already caught by HELLO's mod-set check.
- The SIMSERV / SIMECO lookup caches are not erased by an undo in a session (they live per process, peers with different
  histories hold different keys); single-player undo still erases them.
- Ring: 40 entries across all mayors (fixed: undo.ini `steps` may differ between PCs). A resync or rejoin reloads the
  city and clears the journal on every PC.
- Needs owner check (real keyboard / cursor): Ctrl+Z / Ctrl+Y in a session, the minimap undo / redo buttons (enabled only
  while the session is paused and this mayor has an entry to undo / redo).
- Seen, not this stream's: the Multiplayer window clips long chat rows at the box edge (the "Enviando la ciudad ... a 1"
  line in the pictures). The undo-conflict text was shortened to fit one row.

## Reproduce

```
cd dev/mpundo/wt
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpundo_test.py --tree ../tree --inst ../inst --out ../../../verify/mpundo --shots ../../../verify/mpundo/owner_shots undo'
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpundo_test.py --tree ../tree --inst ../inst --out ../../../verify/mpundo --mods "sc3winonly.dll;sc3mp.dll;sc3undo.dll" undo'
cp ../../../verify/mpmodcmd/zz_mpmodcmd_test.txt ../tree/mods/netmod/tables/
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpmodcmd_test.py --tree ../tree --inst ../inst --out ../../../verify/mpundo/regress_modcmd modcmd'
```
`--env SC3UNDO_OPLOG=1` logs every op with its cells (sc3undo.log `CELLS>`). sc3winonly.dll: `build_mod.ps1 -Mod sc3winonly`.
