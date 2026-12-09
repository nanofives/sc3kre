# mpforce: Force tunnel / Force bridge and avenue undo in multiplayer (round 2026-12-09 part 2)

Child stream "mpforce", branch child/mpforce (from main 743a9fba, main b7e685d1 with tunhl merged in before the last
run). Workspace `dev/mpforce/{wt,tree,inst}`. Two games on this PC in one loopback session (mplan.LoopbackGame), windowed,
posted input and Frida reads only, test slot, my PIDs only. Driver: `re/tools/sc3mp/mpforce_test.py` (new). Pictures:
`owner_shots/` (JPEG, local, not committed).

## Verdict

Both gaps are closed. In a session, Force tunnel, Force bridge on land and Force bridge across water (FBWATER) replay on
every PC from the drag's record. The bridge type window opens on the recording PC, and the pick and its bridgeprice factor
replay everywhere. An Avenue / Boulevard drag is one session record, so one Ctrl+Z undoes every row (forced or not) on
every PC. Final run on the merged build: **83 of 83 checks pass**: every case equal on both games (APPLY lines, every
cell of the box, every vertex height), host `hash_bad 0` over 97 boundaries, saves at day 96 equal.

## Record format change (protocol 1 -> 2)

| record | v1 | v2 |
|---|---|---|
| `net` 3 | body + optional u8 build-over byte (only with sc3resize) | body + u8 build-over byte (always) + force tail `u8 0x46, u8 mode (0 / 1 tunnel / 2 bridge), u32 bridge look key (0 = the game's own pick), u16 price factor (hundredths)` |
| `netrows` 32 (new) | one `net` record per avenue row | `u8 nrows, u32 cell cost (path +0x94), nrows x {u16 len, net body}`: one record per Avenue / Boulevard drag |

`MP_PROTO_VERSION` is now 2. A v1 build would apply these records stock or not at all, so HELLO refuses the mix. The
manifest also carries `env SC3NETMOD_FORCESPAN_ARMED=<mask>` (which forced blocks installed on that PC), so a PC whose
block failed to install is refused by name. Detail: `re/analysis/MP_COMMANDS.md` section 8.

## How it replays

- The forced plans (tunnel portals and earthworks, bridge band, deck, FBWATER levelling, forced rows) are computed from
  the drag's cells and the terrain, and a session keeps both identical. sc3mp sets the recorded mode around the apply
  on every PC (`sc3_force_span_mp_begin` / `_end`, sc3netmod_forcespan.c) and restores the local mode after it.
- Questions at apply are answered yes (owner decision). Refusals show only on the recording PC.
- Bridge type window: on the recording PC, before the record is sent (`sc3_bridgepick_mp_ask` predicts the span). It is
  never shown at apply. At apply every PC lays the recorded look if it fits the real span, otherwise the game's own pick
  at the stock price. A wrong prediction costs the pick, never the lockstep.
- Price: each record carries the recording PC's bridgeprice factor, so bridgeprice.ini may differ between PCs.
- Avenue / Boulevard: roadmenu brackets its row loop with `sc3mp_net_group`. Apply = what rdm_build94 does (batches,
  forced rows planned before row 1, each row). One record = one sc3undo journal entry.
- Road panel boxes and F9 / F10 work in a session. After a build, the boxes untick only on the PC whose record it was.

## Game checks (two games, Roadless Paradise, Avenida mode on both, funds raised on the host before the start)

| # | case | result on both games |
|---|---|---|
| 1 | A: forced tunnel avenue through the hill, (96..114, 24) | netrows, 2 of 2 rows, portals (97,24)/(113,24) and (97,25)/(113,25) at h 82, 12 + 5 vertices moved, $16,150 + $16,062; 8 pieces and 22 vertex values equal |
| 2 | B: forced tunnel avenue on flat land, (110..124, 6) | 2 of 2 rows, portals at x 111 / 123, 24 + 12 vertices moved, $12,600 + $12,300; 44 vertex values equal |
| 3 | A: forced bridge across water, (78..99, 27) (stock compute refuses: lowbank A7) | 2 of 2 rows, span 82..95, row 2 reuses row 1's deck, type picked at record time (statues 0x202); 48 pieces, 31 vertex values equal |
| 4 | B: forced bridge across water, (60..90, 95) | 2 of 2 rows, span 64..86, stock suspension 0x101; 62 pieces, 28 vertex values equal |
| 5 | A: forced land bridge, (100..118, 42), test answer row 3 (not the game's pick) | statues look 0x202 laid on both, $1,100 each row; 38 pieces, 44 vertex values equal |
| 6 | B: forced land bridge, (100..118, 55), test answer row 4 | stock arch 0x102 laid on both; 38 pieces, 46 vertex values equal |
| 7 | real window, no test answer (A, (100..118, 42)) | window opens on A in the session: 6 types, "$2,200 (2 filas)". The ticker shows the hold line. "Vigas (original)" clicked, then Sí: key 0x103 laid on both, 38 pieces equal. Pictures `mp_window_open_A`, `mp_window_built` |
| 8 | price: B runs from a second tree with another bridgeprice.ini (A statues 3.0 / arch 2.0, B statues 1.5 / arch 0.5) | A's drag charged x 3.00 ($3,300) on both, B's drag x 0.50 ($550) on both; saves at day 29 equal (funds included) |
| 9 | session paused, B: plain avenue (110..122, 14), then Ctrl+Z (sc3undo through the session) | built: 26 pieces equal; ONE undo: `undid entry 1 of 1 (player 1 network rows, 109 op(s), 26 cells, $260)`, 0 pieces left on both |
| 10 | session paused, A: forced tunnel avenue (114..126, 33), then Ctrl+Z | built with terrain moved, equal; ONE undo: `undid entry 2 of 2 (player 0 network rows, 45 op(s), 48 cells, $20790)`, pieces and every vertex height as before on both |
| 11 | run on 30 days after the last action | last boundary hash equal, host hash_bad 0 (hash_ok 97), 13 / 13 commands applied, saves at day 96 equal (cmpsec) |
| 12 | protocol 1 peer (fakepeer --proto 1) | refused: "protocol version 1, the host runs version 2: use the same sc3mp.dll" |
| 13 | peer with the forced blocks not armed (manifest mask 0) | refused: "switch SC3NETMOD_FORCESPAN_ARMED differs (host 000000DF, yours 00000000)"; protocol 2 with the same manifest: welcomed |

Runs: r3 (cases 1-6, 9-11), r4 (8), r5 (7, interactive clicks), r6 (12-13), r7 (all of them again on the build merged with
main / tunhl: 83 of 83). `sc3lang.py check`: 866 keys, 0 missing (no new text).

## Not covered / limits

- While the bridge type window is open on one PC, its turn engine does not pump (`cmd_busy`). The other PCs run on up to
  the turn delay, then wait (measured: B went from day 2 to day 5 in about 30 s, then held).
- The span prediction for the window uses the drag's lit cells and IsWater only. A stock span the walk would refuse
  for an occupant can still open the window. At apply the builder decides, the same on every PC.
- A forced bridge over another network (UNDER, `g_fb_nunder > 0`) always lays the game's own pick, as in single player.
- Highway forced tunnels: never forced (unchanged).
- Rail, boulevards (3 rows) and 1024 maps in a session: not run. Same code path (net 2, nrows 3, no size limits added).
- With the chooser off on every PC, bridgeprice.ini on one PC only: the question site is patched there only, so the join
  is refused (mask bit 0x40). With the chooser on (default) the ini files may differ.
- Test tools: the cell compare reads network pieces only (fb_probe line). Trees under the undone avenue are not compared.
  Terrain is compared vertex by vertex.
