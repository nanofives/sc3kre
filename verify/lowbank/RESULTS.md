# lowbank results: Force bridge across water where the stock game offers no bridge (2026-12-08)

Child stream "lowbank", blocks release sc3mods-2026-12-08 (known issue 4 of `verify/mods_release_1208/RESULTS.md`).
Branch child/lowbank from main 863b205d, workspace `dev/lowbank/{wt,tree,inst}`. Tree = `stage/release` (12-06) with
`tree/mods/netmod` replaced by a hard-linked copy of `stage/src/mods/netmod` (overlay, tables, overlay_base.txt: the
12-08 packages, decorated and one-piece looks). DLLs built from the worktree. Windowed 800x600, posted input and Frida
only, harness claimed and released, one game at a time, every PID mine. Probe: `re/tools/netmod/lb_probe.py` (new).
Drivers: `verify/lowbank/work/case.sh` (one real tool drag + state before / after), `undo.sh` (sc3undo test saves).
Pictures: `owner_shots/` (local, JPEG 1400 px).

## Verdict

Fixed in sc3netmod FORCEBRIDGE, new block FBWATER (`SC3NETMOD_FBWATER=0` turns all of it off). With Force bridge on, a
straight road or rail drag across water that the stock game refuses now builds a forced bridge wherever the forced land
plan accepts it: 3 low-bank sites plus a bank-to-bank site, x and z axis, plain, arch, suspension and long bands, rail,
an avenue (2 of 2 rows) and a boulevard (3 of 3 rows), and a 1024 map. Stock bridges, forced land bridges, forced
tunnels, undo, save / reload and the stock game load are unchanged or pass. "Low banks" was half of it: the main stock
rule is about the land cells inside the drag, see the cause.

## 1. Cause (NO-GUESSING, measured in game unless marked static)

### 1.1 The drag compute refuses before any builder runs (both modes)

The road / rail tool's drag compute (path vtable 0x1002c3e8 +0xc = SIMNTWRK `FUN_1000488d`) paints every drag cell
0x23 (valid) or 0x24 (red) on every mouse move. `FUN_10014a23` (manager vt+0xf0) builds only the 0x23 cells
`[CONFIRMED @ 0x10014a23: local_8c == 0x23 filter]`. The bridge builder `FUN_1000122a` (manager vt+0x144, the slot
FORCEBRIDGE wraps) only ever sees what the compute accepted. Force bridge never touched the compute, so over water it
had no say. Its land path worked only because the compute accepts flat land.

Measured with `lb_probe.py compute` (the stock compute called with chosen start / end cells, the codes read back from
the highlighter vt+0x30) on Roadless Paradise (a 128 map; water level 80, land 82, shore cells have corners at 81):

| rule | evidence |
|---|---|
| (a) at least 4 land cells inside the drag before AND after the water | row 71, water x 74..91: drags 69..95 and 70..96 all valid; 71..95 (3 land cells before) and 70..94 (3 after) red from the first water cell on. Column x=32, water 47..54: 43..58 valid, 44..57 red (14 of 14). Rail the same: (19..29, 29) 8 red, (18..30, 29) 0 red |
| (b) a sloped shore cell whose fall line is not along the drag | (39..43, 68), no water at all: 4 of 5 red. Trace of the game's own compute (`lb_probe.py watch`, Interceptor on the cell tests): the first cell (39,68), corners 81/81/82/82, passes the slope branch, which then sets the step direction along z and tests water at (39,67) (0x10005757 = `FUN_100109ce`); every later cell is pushed with the refused flag (`FUN_100047dd(x, z, 1)`) |
| (c) only one water run per drag | `local_78 < 2` in the cell loop of `FUN_1000488d` (static, not run) |

Scan of the whole map (`lb_probe.py grid` + `batch`): 230 straight crossings with 5 dry cells each side, 222 valid,
8 refused. All 8 are rule (b): the first or last 5 cells of each, dragged alone on dry land, are red too (4 or 5 of 5).
Those are the low-bank sites. The 12-08 smoke repro (rows 70 / 71, "fila 2, celda 74,71 (agua)", and the single road
that "stopped at the bank") is rule (a): every drag there started at x 71 (3 land cells) or ended at 94 (3 land
cells). With 4 land cells each side the stock game builds a bridge there (control C1 below).

Rail drags along rows 29 / 30 (rel1208 "the rail tool stopped at the water's edge"): rule (a), same as road.

### 1.2 fb_prepare refused the low-bank span as a ridge, and the deck would sit under water

`nb_drive.py build --slot` (manager slot +0xf0 with every cell marked, so the forced plan is reached) on (39..58, 68):
`REFUSED, the ground under the span (82) is higher than both ends (81): a ridge`. The round-1 rule compared the band's
ground with the ENDS (lowest vertex of each end's 4 approach cells, 81 at a low bank) and set the deck at lower end - 2
= 79, below the water surface 80.

### 1.3 A boulevard built 2 of 3 rows on uneven banks (found while testing the fix)

Boulevard (60..90, rows 94..96): row 1 (z 95) built, row 2 (z 94) refused by the stock builder after its near side,
row 3 built: `ROADMENU> Bulevar built: 2 of 3 rows`. Diagnostic trace (FBTRACE, new detail of the approach road
refusal): `approach refused: rect (87,93)..(90,95), terrain vt+0x104 -> 1`, `vertex (88,95) moves: cell (87,95) id
32002`. The approach road `FUN_100077e7` of row 2 graded a vertex on the line it shares with row 1, and that vertex's
cell holds row 1's ramp, a Protected piece: refused `[CONFIRMED @ 0x100077e7: occupant test with
sc3_ntwrk_is_protected_piece]`. It moves the shared vertex because row 2's two vertex lines differ at the approach end
(x 89: 82 on line 94, 84 on line 95). Forcerows' planner does not predict the stock builder's own refusals (its
header said so), so this is a forcerows limit that low banks hit.

## 2. The fix (FBWATER, `re/harness/src/sc3netmod_forcebridge.c`, plus 2 calls in `sc3netmod_forcerows.c`)

Mode 2 (Force bridge), road and rail only, never in a multiplayer session:

a. **Compute.** `FUN_1000488d` is detoured at its entry (the 5-byte `mov eax, imm32` before its EH_prolog call, which
   stays in place; a trampoline replays the mov), so the tool's calls and roadmenu's per-row calls both reach it. After
   the stock compute, a drag is lifted (every cell painted 0x23, highlighter vt+0x2c, rect pushed vt+0x58) only when all
   hold: start and end share a row, at least 9 cells, the point vector is exactly that line, the line crosses water,
   both end cells are dry, no cell is blocked by the stock occupant rule of 0x10010731 (drag predicate path+0x40 vt+0xc,
   and no occupant on a water cell), and cells x path+0x94 <= budget vt+0x10. Otherwise the stock answer stands.
b. **Deck rule** (`fb_deck_rule`, used by fb_prepare and the forcerows planner): deck = lower end - 2 as before, raised to
   the water surface when the span holds water (lowest `FUN_1001a5b5` vertex of the band's water cells, the stock deck
   rule); the band may hold ground up to deck + 2 (the land rule's own clearance, lower end = deck + 2) before it is a
   ridge. A band with no water keeps the round-1 rule exactly.
c. **Rows** (`fb_level_batch`, forcerows, before row 1, rows sharing axis and span): the terrain rule. The end vertices of
   the drag (positions lo, lo+1, lo+2 and hi-1, hi, hi+1) on every vertex line of the rows get one height per position:
   the height most of those lines already have (fewest points moved; a tie takes the higher), through the stock vertex
   calls validate 0x1000986f / place 0x10009613. A vertex validate refuses puts the moved ones back and refuses the drag
   with the FBPIPES reason (pipes / subway, or another occupant beside an approach). The approach terraform itself is
   the stock builder's, as on land: lo+3 / hi-2 to deck + 5, lo+4 / hi-3 to deck + 3, lo+2 / hi-1 graded.

No new texts: the refusals reuse forcebridge.r_ridge / r_pipes / r_beside / r_occupied / r_pier. `sc3lang.py check`:
823 keys, 0 missing in all 7 tables. Diagnostics (FBTRACE only): an approach-road refusal now logs its rect, terrain
vt+0x104 and the occupants around each vertex it moves; the round-2 trace line that read the wrong argument as a point
list (handled faults at sc3netmod.dll+0x37809, FBTRACE sessions only) is replaced by a plain result line.

## 3. Checks (all in game; every BEFORE = the same tree with `SC3NETMOD_FBWATER=0`, which is the 12-08 code path)

| # | case | before | after |
|---|---|---|---|
| A1 | road (39..58, 68), x, low bank (ends 81), water 44..53 | 19 of 20 cells red, 1 road cell built at (39,68), no builder call in the log | `water under the span (surface 80): deck surface 79 -> 80`, span 43..54 (12 cells), suspension band, decorated towers 32200 / 32202 / 32204, 20 cells, $1,400; approach vertices 85 / 83, ground under the deck kept. Picture 01 |
| A2 | road (82, 15..26), z, low bank, 2 water cells | 1 cell built | span 19..22 (4), plain band (obelisks 32601 / 32603 / 32605), 12 cells, $520. Picture 02 |
| A5 | road (32, 44..57), z, bank to bank (3 land cells each side, rule a) | 14 of 14 red, nothing built | ends 81 / 80, deck 80, span 48..53 (6), arch band (statues 32401..32405); the ramps stand on raised ground in the first and last water cells; $740. Picture 03 |
| A3 | road (60..90, 92), x, 23-cell span (land rule b at the ends) | stock compute: 30 of 31 red | long band, lamps 32000 / 32002 with deck 88, 31 cells, $2,610. Picture 07 |
| A6 | rail (19..29, 29), along the shore (rule a) | stock compute: 8 of 11 red | span 23..25, rail viaduct 18002 16008 46 59 / 90 16002 16002 / 59 46 16008 18002, $410. Picture 06 |
| A7 | Avenida (78..99, rows 27 / 28) | `REFUSED No se puede: fila 1, celda 78,27 (regla de la calle)` | `rows' approach ends levelled before row 1: 2 vertex(es) on lines 27..29`, `Avenida built: 2 of 2 rows`, `spb: 2 bridge run(s), 2 with a twin, 32 cell(s) written` (one-piece towers 32240 / 32241 / 32246 / 32247, avenue lane looks 217xx on the land cells), $3,240. Picture 04 |
| A8 | Bulevar (60..90, rows 94..96), long band | (with parts a and b only) 2 of 3 rows built, cause 1.3 | `levelled ... 3 vertex(es) on lines 94..97`, `Bulevar built: 3 of 3 rows`, `spb: 3 bridge run(s), 3 with a twin`, $7,830. Picture 05 |
| G1 | Big One (1024), road (750, 761..774), bank to bank | stock compute 11 of 14 red | water surface 88, ends 89 / 88, span 765..770, built, $740. Picture 10 |

Controls and other paths (same build, FBWATER on):

| check | result |
|---|---|
| C1 stock bridge, Force bridge off, (68..96, 70) | stock compute 0 red, stock bridge built, 29 cells, $2,090; no FBWATER log line in mode 0 (the detour returns the stock answer). Picture 11 |
| C2 Force bridge on over that stock site, (68..96, 72) | forced plan as in the 12-08 build: ends 82 / 82, deck 80, span 72..92, built ($2,390) |
| L1 forced land bridge, flat land (100..118, 45) | span 104..114, deck 80 (lower end - 2, unchanged), built ($1,290). Picture 11 |
| T1 forced tunnel, Big One (788..804, 692) | `plan ... tunnel 15 cells, 28 vertices move`, `built: portals (789,692) and (803,692) at h=90, charged 14700`. Picture 10 |
| undo (sc3undo, paused, test saves), forced bank-to-bank bridge (33, 59..69) | `UNDO> entry 1 (road): 38 op(s), 0 failed, $410 refunded`; before == after undo **byte-identical**, after == after redo **byte-identical** (one step) |
| save, reload with mods (8 boxes: A1, A2, A5, A6, A7, A8, C1, L1) | 289 occupant records read before the save and after the reload: **0 differences**, 0 vertex changes; `variant section 172 entries, 172 to restore` |
| the same save in the stock game (`sc3dev run -Stock`) | loads and draws (picture 09). Same cells and heights in all 8 boxes; every variant reads as its stock base (32200 -> 88, 32202 -> 87, 32204 -> 18051, 31003 -> 88, 21701 -> 11203, ...: A1 14, A2 15, A5 8, A7 39, A8 75, C1 17, L1 13 cells); the rail bridge 0 |
| one-piece and decorated looks on the new bridges | SPB on A7 (2 runs) and A8 (3 runs); ABT avenue looks on A7's land cells; decorated ids by band on A1 (towers), A2 (obelisks), A5 (statues), A3 / A8 (lamps) |
| refusals keep a reason | crossing an existing bridge: `r_occupied` dialog (picture 08); a 31-cell drag whose far bank rises to 84: `r_ridge` dialog ("the ground under the span (84) is higher than both ends (82)", deck 80, clearance 82; picture 08); a drag across my own bridge's tower: `r_pier` |
| handled faults | last session (Big One, FBTRACE off): the 5 start-up faults every run has (4 x KERNEL32+0x1CA9E, 1 x SC3U+0x84122), nothing else |

Not as asked / incidents:
- One crash (SIMNTWRK+0x2597C, read 0x28000010, from a SIMSPR mouse path) in the session where the test script posted
  TAB to the main window while the stock refusal dialog of A8 (before part c) was still open inside the Apply: roadmenu
  then finished the rows as "Calle". A player cannot send TAB to the main window while that dialog has the focus. The
  same boulevard ran clean twice after part c. Not reproduced, not chased.
- The highlight left on the cells by posted drags shows cyan triangles under some decks (A7, A8 pictures), the lab
  artefact of memory `project-lab-build-highlight-artefact`.
- Europolis 1024 forced span refusal: not run. Unchanged by construction: that map has no water body (forcebridge
  R3-1), so a band there has no water cell, `fb_deck_rule` returns the round-3 rule, and the compute detour lifts only
  drags whose line holds water. Its FBPIPES refusal (water pipes under the approach) stands.
- Rule (c), two water runs in one drag: static only, not run. With FBWATER the drag is lifted like any other.
- Funds: the test city ran low after the cases (the tunnel was done on Big One for that reason).

## 4. Still refused, and why

| case | why |
|---|---|
| the drag starts or ends on a water cell | the stock compute's answer is kept: an approach needs land to start from (the stock rule is 4 land cells; FBWATER accepts 1 and raises the rest) |
| an occupant on a water cell, or one the drag predicate refuses | stock occupant rule of 0x10010731, kept |
| ground in the span more than 2 above the deck | `r_ridge` (Force tunnel); the deck would clip the ground |
| pipes / subway or another occupant beside an approach, a building or another network under the span, a column on a network | the round 2 / 3 refusals, unchanged |
| rows that do not share axis and span (a bent multi-row drag) | no levelling; such drags are not forced bridges anyway (not one straight row) |
| a later row refused by the stock builder for a reason part c does not remove | still stops the later rows only, as forcerows documents. Not seen after part c |

## 5. Multiplayer (from the code, not run)

In a session the block does nothing: `fbw_compute` returns the stock answer when `sc3mp_running()`, fb_prepare builds
stock (round 1), `fb_level_batch` is reached only through `sc3_force_span_rows`, which returns 1 in a session, and the
road panel greys Force bridge. A session records each net Apply with its cells and codes (roadmenu `h_net`), so what
the host's stock compute accepted replays as before. Forced bridges across water are not replayed, like forced land
bridges.

## 6. Files

Worktree `dev/lowbank/wt` (uncommitted): `re/harness/src/sc3netmod_forcebridge.c` (FBWATER: `fb_water_top`,
`fb_deck_rule`, `fbw_compute` / `fbw_thunk` / `fbw_install`, `fb_level_batch`, approach-refusal trace detail),
`re/harness/src/sc3netmod_forcerows.c` (deck rule through `fb_deck_rule`, `fb_level_batch` call),
`re/analysis/FORCE_BRIDGE.md` (4d), **new** `re/tools/netmod/lb_probe.py`.
MAIN: **new** `re/sessions/STATUS_lowbank.md`, **new** `verify/lowbank/RESULTS.md`, **new**
`verify/lowbank/work/{case.sh,undo.sh,boxes.txt}`. Local only: `verify/lowbank/owner_shots/`, `verify/lowbank/work/{shots,st,undo_*,lb_saved.sc3}`.
