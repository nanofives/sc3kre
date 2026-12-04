# mpfeedback: smooth tool feedback in sessions (round 2026-12-03 multiplayer, phase 4, owner order item 3)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpfeedback. Base main 55145ab1. Code: re/harness/src/sc3mp_fb.c
(new), re/harness/src/sc3mp_cmd.c. Harness: re/tools/sc3mp/mpfeedback_test.py (new). Every run: real games on LIVING-PC,
host + guest through the real session (127.0.0.1), all 12 mods, SC3MODS_LOCKSTEP=1, SC3RESIZE_CIVDLG=0, windowed, one test
slot, at most 2 games, only our PIDs stopped. Input is posted only: the terrain drags are WM_LBUTTONDOWN / WM_MOUSEMOVE /
WM_LBUTTONUP posted to the game window (test line `tdrag`), the real cursor is never moved.

## Verdict

**(1) The acting mayor sees the action at once, nothing in the city changes until the turn applies it.** Every record a PC
sends becomes a pending entry: its cells are drawn in the game's own cell highlighter (the tools' preview grid, tool colour)
and its cost is taken off the funds the HUD shows and the tools' budget check. When the record comes back and applies, the
marks go and the funds are real again. The other mayors see nothing until the apply (their funds field is untouched).
Hashes equal at every boundary, saves byte-identical.

**(2) Terrain drags: one raise / lower press is recorded as stroke commands (the cells the cursor stepped on), and every PC
runs the tool's own step logic for each cell against the LIVE ground at the boundary.** Same posted drags (Frankfurt, 12
moves on one spot then 10 along a line), height added over the area:

| run | raised (units) | vertices | peak | ground equals stock |
|---|---|---|---|---|
| stock game, no session | 71 | 21 | 68 | - |
| session, strokes, paused (ground shown at once) | 71 | 21 | 68 | **yes, vertex for vertex** (fnv B893360B) |
| session, strokes, running (speed 4) | 76 | 23 | 68 | no: the cells under the cursor differ (below) |
| session, one record per commit (before this stream, `SC3MP_STROKE=0`) | **97 (+37 %)** | 21 | **69** | no |

Picture: owner_shots/terrain_raised.png.

## (2) Terrain: what was wrong, with evidence

A raise / lower drag is one step per mouse move while the button is held (cSLCityViewPointSelectionHandler::CVOnMouseMove
SIMDIRT 0x1001c514 -> tool vt+0x4c) and one at the release (CVOnMouseUpL 0x1001c40e -> vt+0x48). Each step, on the 1-cell
bounds under the cursor [CONFIRMED @ SIMDIRT 0x10001cec (raise move), 0x10001a5d (raise release), 0x1000248f / 0x10002200
(lower)]:
1. CanRaiseTerrain / CanLowerTerrain (DirtBag vt+0xf4 / +0xf8) -> the region it will move ("out") and its cost; false = refused;
2. the demolition check (demolition layer vt+0x4c(idx = tool+0x124, out, 1, &cost)); false = refused;
3. CheckBudget (cost against GetTotalFunds, SIMDIRT 0x1001c243);
4. demolish_t (vt+0x5c(idx, out, 1, 0, &cost)) then RaiseTerrain / LowerTerrain (DirtBag vt+0x118 / +0x11c(bounds, out, &cost, 0)).

RaiseTerrain re-reads the live altitudes (SIMDIRT 0x1000bc90 through vt+0x4c), so a replayed Raise raises from the ground it
finds. But in a session every step ran its checks 1-3 and computed "out" on the ground BEFORE the drag (the commits are
swallowed until the boundary). Stock stops raising a cell when CanRaise refuses it (contour / slope rule, SIMDIRT 0x10009cd0);
against unchanged ground it never refuses, so every move became a Raise, and at the boundary all of them applied: +26 units
(+37 %) and a peak one step higher than the same drag without a session. The demolition before each Raise also covered the
stale "out" region, not the one the raise actually moves, and the funds check never saw the earlier steps' cost.

Fix (class 27 `stroke`, sc3mp_cmd.c): the raise and lower tools' step slots (+0x4c, +0x48) and press slots (+0x20, +0x28) are
wrapped. A step still runs the tool's own code (cost label, sound); its demolish_t and Raise calls are taken by the stroke
instead of becoming records; a step the tool itself accepted adds its cell. The record is `u8 cls (6 raise / 7 lower), u32
idx, u32 press, u16 n, n x {i16 x, i16 z}`. At the boundary every PC runs steps 1-4 for each cell in order on the live ground
(stroke_apply), as the stock tool does while the ground changes under the cursor. A long press is cut into several stroke
commands every 250 ms (SC3MP_STROKE_MS; 0 = one command at the release) so the hill follows the drag about two turns behind;
the press id keeps them one undo entry (sc3undo merges records of one press).

Why the running session still differs from stock (76 vs 71, same peak): the cell under a fixed cursor depends on the ground
drawn there. In stock the hill rises at once and the pick moves to a neighbouring cell after a few steps; in a session the
hill shows about two turns later, so the cursor stays over the first cell for more steps (strokes log: (94,140) x6, then
(94,141), (95,141)). The paused session, where each stroke applies at once, gives exactly the stock ground, which shows the
step logic itself matches stock.

## (1) What the player sees now (pictures, Farmsville, speed 1 so the wait is long enough to photograph)

| picture | what it shows |
|---|---|
| owner_shots/AB_1_pending.png | A (who acts) and B 0.3 s after A zones R (4x3), drags a 7-cell road and plops a park: on A the 20 cells are blue (the tools' preview colour) and the funds read 45,434 = 45,724 - 290 pending; on B nothing and 45,724 |
| owner_shots/AB_2_raise_pending.png | after A's raise drag: its cell marked too, $415 pending; B unchanged |
| owner_shots/AB_3_applied.png | two turns later: the zone, road, park and hill on both, A's marks gone, funds equal |
| owner_shots/zoom_action_area.png | the same four moments enlarged on the action area |
| owner_shots/zoom_funds_pending.png | the funds field of A and B at the pending moment |
| owner_shots/AB_0_before.png, feedback_*.png | the single frames (PNG + 1400 px JPEG) |

Read-back at picture time (test line `pend`): `zone cells [123,158..126,160]: 12 of 12 marked now`, `net [137,157..137,163]:
7 of 7`, `building [138,159]: 1 of 1`. After the apply: `0 pending, $0 pending, 0 cell(s) drawn`.
The wait between the click and the apply is two turns: 330-500 ms at speed 4 (mpturn), about 20 s at speed 1 (8.6 s per day).

## How the feedback stays out of the sim

- **Placeholder:** cISC3WinCityView::GetCellCursorMap (city view vt+0x8c, SIMSPR 0x1004abc0), vtable SIMSPR 0x10067a5c, one
  byte per cell in the grid +0x6c (vt+0x34 get, vt+0x3c set), low nibble 1 = the tool colour [CONFIRMED @ SIMSPR 0x1004adcd].
  View state: not saved, read only by tools and their commits. Rules: a cell is marked only where its nibble is 0 (never over a
  tool's own preview cell); marks are redrawn every 250 ms where something wiped them (a tool's clear, a tool change: this was
  found in run 2, the zone marks had vanished after the next tool was installed); a mark is taken back only where the nibble is
  still 1 and outside the tools' live rect +0x50; the repaint pushes the rect and puts +0x50 back (GHOSTFIX keep=1, memory
  project-ghosttiles-highlighter-push). An own record's marks are taken back BEFORE its commit runs at the boundary: net_apply
  saves and restores the path cells' nibbles, so a mark still there was put back over the new road (run 3: 7 cells left).
- **Pending money:** GetTotalFunds (budget vt+0x10, __int64) returns funds minus the pending costs only to the control bar's
  funds field (SIMUI 0x10026d43..0x10026e40) and the four CheckBudget copies (SIMDIRT 0x1001c243, SIMGEOM 0x100214b8, SIMNTWRK
  0x100259b8, SIMRCI 0x1003f621), found by return address, on the game thread, never while sc3mp applies. The sim thread, sc3mp's
  apply and every window get the real value. A change posts the funds message 0x229a8a90 (as WithdrawFunds does, SIMMISC
  0x10008946); its only listener is the SIMUI control bar (registered 0x10024a96), which redraws the field. Costs come from the
  tool (selection handler +0x34, what CheckBudget compares) for the stock tool classes, the drag's cost argument for networks,
  the stroke's step costs; budget, message and mod records carry no pending cost.
- **Queue:** FIFO per PC, an entry leaves when this PC applies a record whose seq top byte is its own player id (the host
  stamps it, sc3mp_turn.c host_take_cmd), when the session ends, or after 30 s.

## Tests

| test | result | log |
|---|---|---|
| feedback (Farmsville, all mods): placeholder + pending money at once, nothing on B, queue empties after the apply, hashes equal, saves at +10 days byte-identical (248,670 bytes) | **PASS** (final build; also runs 2-4) | feedback.log |
| terrain (Frankfurt, all mods): stock / strokes running / strokes paused / per-commit, A = B in every session, no hash mismatch, strokes-paused = stock vertex for vertex, strokes running within 10 % of stock volume with no higher peak | **PASS** | terrain.log |
| undo: paused session, one raise press = 9 stroke commands with one press id = one undo entry (`undid entry 1 of 1 ... 62 op(s), 23 cells, $383`), undo -> pre-drag ground on both, redo -> raised ground on both, no hash mismatch | **PASS** | undo.log |
| regression mpturn_test stock + sc3mp: two60, resync, pause | **PASS** (two60 again on the final build) | regress_stock/ |
| regression mpturn_test all mods: two60 | **PASS** | regress_allmods/ |
| regression mpundo_test undo | **PASS** | regress_undo/ |

Saves (.sc3) and frame dumps (.bmp) were deleted after the compare (not for git).

## Not covered / open

- **Water and level tools are not strokes.** Level is one commit at the release, from a height read at the press (stale if the
  player's own raise there is still pending). Water (SIMDIRT 0x10003220, also one commit per move) writes water and 9 margin
  zone cells per step; it stays one record per commit as before. Same kind of fix if the owner sees a problem.
- **Colour:** pending cells use the tools' own preview colour (light blue), so a pending area looks like a tool preview that
  stayed. A distinct colour needs a palette row (placehints' green nibble 2 shows how); not done without an owner call.
- **The pending money in the tools' budget check** (a tool refuses what the queued actions leave unpaid) is static only: no run
  had funds low enough to hit it.
- **Running-session strokes** follow the cells under the cursor as drawn about two turns late (76 vs 71 units in the test);
  the partial interval (SC3MP_STROKE_MS 250) is the knob.
- **Needs owner check (real mouse):** a real raise / lower drag in a session (feel of the hill following ~0.4 s behind at speed
  4), the look of the blue pending cells while another tool hovers over them (they are redrawn within 250 ms after a tool's
  preview wipes them).

## Reproduce

```
cd dev/mpfeedback/wt
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpfeedback_test.py --tree ../tree --inst ../inst --out ../../../verify/mpfeedback feedback terrain undo'
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst --out <out> --mods "sc3winonly.dll;sc3mp.dll" two60 resync pause'
```
New test lines (sc3mp_ctl_<pid>.txt, sc3mp_cmd.c cmd_test_ctl): `tdrag raise|lower moves [dx dy [offx offy [per]]]`,
`alt x0 z0 x1 z1`, `canraise x0 z0 x1 z1`, `pend`, `center [offx offy]`, `hover x y`. Switches: SC3MP_STROKE (1), SC3MP_STROKE_MS
(250), SC3MP_FB / SC3MP_FB_MARK / SC3MP_FB_FUNDS (1).
