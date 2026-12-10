# diagpanel: Avenue / Boulevard panel drags that bend or go diagonal (round 2026-12-10, items 1 and 2)

Owner, verbatim: "try to create roads with avenues with diagonals, i ended up with this" / "or this"
(`verify/round1210/owner_01.png`, `owner_02.png`, local only).

Branch child/diagpanel from main 4539d678. Code: `re/harness/src/sc3resize_roadmenu.c` only, block **DIAGSNAP**
(off: `SC3RESIZE_DIAGSNAP=0`). No sc3netmod edit, no new text (no language keys added).
Game: `dev\diagpanel\tree`, Roadless Paradise copy (`dp_lab.sc3`), windowed 800x600, posted messages and Frida reads
only, one game at a time, every PID mine, harness claimed and released, BMP dumps deleted.

## Verdict

The panel's rows were never wrong in shape. Each row is the stock drag one cell over, so the rows equal what a player
draws by hand. One crossing case was drawn both ways and gave the same pieces, cell for cell.

The stock drag lays a drag that is not along an axis in two parts:
- a straight part from the start (|major| - |minor| cells),
- then a 45 degree staircase.

sc3netmod converts the straight part, the bend and the diagonal part only when each part is long enough. When a
part is short, the leftovers stay stock: two-way yellow lines, grey 43 / 39 joints and stubs past the corner. Those are
the owner's two pictures.

There was a second cause: on a bent Avenue drag the second row on the outer side of the turn never converts, at any
straight length.

Fixed in the panel:
- a drag with a too-short part is laid as the nearer pure shape (45 degree or straight),
- a bent Avenue puts its second row on the inner side of the turn.

## 1. Cause (measured)

**The stock drag.** `SIMNTWRK FUN_1000488d` (path vtable 0x1002c3e8 +0xc) steps along the larger remaining
difference. Once both differences are equal it alternates x and z steps. Every point list measured shows the
straight part first. Example, drag (178,51)->(187,46): straight (178..182, 51), then (182,50) (183,50) (183,49) ...

**The rows.** `rdm_compute` computes each extra row as that same stock compute with the start and the end moved one cell
across the major axis. Each row is then built by the stock +0x94 inside one Apply.

**Hand-drawn twin.** Layout: a plain road along z, plus avenue rows z 121/122 from x 100 to (120,125).
- Drawn with the panel at x 100.., then drawn again as two plain Road drags at x 93...
- Both give the same piece grid: AVX box, two-way straight, DAVTWO diagonal, 1999 end cells.
- Logs: `work/fix*.log`, grids: `grid.py` output in the logs.

**Lengths that convert** (built in game, one drag each, flat ground, x-major +x+z unless named):

| width | straight part | diagonal part | result (sc3netmod log) |
|---|---|---|---|
| avenue | 2 | 8 | DAV junction stub at the start (22910..), 11225 stub |
| avenue | 3 | 8 | `DAV ... written with the two-way look (DAVTWO): the straight avenue it bends into stays two-way`; AVL `forward end ... [claimed] is not a U-turn pair, corner or avlj join`. Straight stays 11203 / 11204 |
| avenue | 4, 5, 6 | 8 / 5 | converts (21700 straight + bend + 20500 / 20505 diagonal + cap). z-major 4, 5 too |
| avenue | 10 | 2, 3 | diagonal stays the stock 43 / 11203 ladder beside an AVX box |
| avenue | 10 | 4 | converts |
| boulevard | 2 | 8 | `dbv: ... 8 row(s) left to the stock tiler: junctions or ends too close together` (whole band stock) |
| boulevard | 3, 4 | 8 | `dbv: ... top end: the roads past the band are not an end this package knows`, straight masked to stock (DBVTOUCH): 39 / 29 / 11203 / 11204 |
| boulevard | 5 | 8 | BV converts 9 cells, stock 29 / 39 / 11204 left at the joint |
| boulevard | 6, 8 | 8 | converts (BV + bend box 22388.. + DBV + cap) |
| boulevard | 10 | 2, 3 | stock ladder, a hole and stray 39 / 32 cells at the joint (picture 01, left) |
| boulevard | 10 | 4, 5, 6 | converts |

**Avenue side on a bend.** Tested at straight 4 / diagonal 5 in all 8 drag directions.
- The second row on the inner side of the turn: 4 of 4 directions convert.
- The second row on the outer side: 0 of 4 convert, also at straight 5, 6 and 8 (`work/out_av.log`).
- The outer-side failure:
  - DAV finds the bend at the band's far end: `bends 0/1`.
  - AVL refuses the straight band: `band along x from (179,51) rows 0..1 stays two-way: forward end (181,51) 39.1 + (181,52) 11204.0 is not a U-turn pair ...`.
  - DAV then puts the ladder back: `the straight avenue it bends into at (179,52) stays two-way (post-AVL)`.
- Before the fix, which side you got depended on the press point (round 4 rule) and on the drag direction.
- Boulevards have a row on each side, so they convert in all 8 directions (picture 05).

## 2. Fix (DIAGSNAP, sc3resize_roadmenu.c)

- `dps_snap`, called in `rdm_compute` before the side and the rows. It applies only with Avenue / Boulevard picked:
  - when the straight part is under 4 (avenue) / 6 (boulevard) cells, or the diagonal part under 4,
  - the end becomes the nearer pure shape.
  - **45 degree** when the straight part is not longer than the diagonal part: (|dx| + |dz| + 1) / 2 cells each way,
    clamped to the map (dirt vt+0xa8 / +0xac).
  - Otherwise **straight** along the major axis.
- `dps_inner`: on a bent Avenue drag the second row goes to the side the diagonal part goes to.
  - Straight drags and exact 45 degree drags keep the press-point rule.
- Unchanged: Road width, drags along an axis, exact 45 degree drags, and bends that are already long enough.
- Preview, cost label, funds test, build, undo, the force-tunnel / bridge row calls and the multiplayer record all
  read the computed rows, so they follow the snapped shape.
- Log with `SC3RESIZE_ROADMENU_LOG=1`: `DIAGSNAP> Bulevar (3 filas) drag (96,96)->(116,113): straight 3, diagonal 17
  (needs 6 / 4): laid as the 45 degree drag (96,96)->(115,115)` and `DIAGSNAP> Avenida drag ... bends: second row
  on the inner side (-1,0)`.

**How far the end moves (orchestrator condition 2):**
- 45 degree snap: the end moves (L / 2 rounded, L / 2 rounded) cells, L being the straight part.
  - At most 2 cells per axis for an avenue (L <= 3), 3 for a boulevard (L <= 5).
  - 3 straight + 20 diagonal: the end goes from (+23,+20) to (+22,+22), so 1 cell along x and 2 along z.
  - Measured 3 + 17: (+20,+17) -> (+19,+19).
- Straight snap: the end moves across by the diagonal part, at most 3 cells.

## 3. Game checks after the fix

| check | result | picture |
|---|---|---|
| boulevard straight 2 / 3 / 4 / 5 + diagonal 8 | laid as 45 degree, DBV 39..47 cells, caps at both ends | 04 |
| boulevard straight 10 + diagonal 2 / 3 | laid straight, BV 39 / 42 cells | 01 |
| avenue straight 2 / 3 + diagonal 8 | laid as 45 degree, DAV 29 / 32 cells with caps | 02 |
| avenue straight 10 + diagonal 2 / 3 | laid straight, AVL one-way, U-turn ends | 03 |
| boulevard bend (straight 6, diagonal 5), 7 other directions | all convert (DBV + BV), from main's code: no change needed | 05 |
| avenue bend (straight 4, diagonal 5), 7 other directions | all convert with the inner side (dir2/4/6/8 failed before) | 06 (before: 10) |
| mid-drag (condition 1): boulevard 3 + 17 held | preview shows the 45 degree band, label "$710 / Bulevar (3 filas) (TAB)"; release builds it (DBV 79 cells) | 07 |
| bent boulevard across a plain road | BV crossing pieces 20710 / 20711, bend box, DBV, cap | 08 left |
| bent avenue across a plain road (straight part) | AVX box written; the segment between the box and the bend stays two-way (section 4) | 08 middle |
| bent avenue across a straight avenue and a road | the edit leaves the avenue x avenue crossing stock 43 / 39. After reload the load pass writes the AVX box (section 4) | 08 right |
| undo (paused, sc3undo command, as its button posts it) | `UNDO> entry 1 (road): 304 op(s), 0 failed, $430 refunded`, all 3 rows gone | 09 |
| save + reload | `load: all 410 variant tiles restored`. 11 test boxes compared cell by cell: identical except the avenue x avenue box of section 4 (the load converted more) | |
| a snapped drag over an occupant / power line | refused with the reason, as before: "fila 1: algo construido en la celda 35,126" | |

## 4. Not the panel: band-code limits (sent to stream avjunc)

1. **Straight avenue between an AVX box and a DAV bend stays two-way** (edit and load).
   - AVL: `band along x from (108,121) rows 0..7 stays two-way: forward end (116,121) 21835.0 [claimed] + (116,122)
     21830.0 [claimed] is not a U-turn pair, corner or avlj join` (sc3netmod_avl.c, avl_end message).
   - Then DAV writes the two-way look (DAVTWO). The same bend with a U-turn at the other end converts.
2. **Edit vs load at avenue x avenue.** An avenue along z (x 128/129) is crossed near its end (3 rows on one side).
   - After the edit: stock 43 / 39 crossing, both avenues two-way (AVL "forward end (128,23) 39.2 + (129,23) 39.0 is
     not a U-turn pair").
   - After reload: AVX box 20807 / 21772 / 21773 / 20800 and both avenues one-way.

Both happen identically with hand-drawn rows.

## 5. Size of the alternative (orchestrator condition 2: make the blocks accept short parts; not built)

| short part | where it refuses | what accepting it needs |
|---|---|---|
| boulevard straight < 6 | DBV `dbv_end_kind` returns DK_NONE ("not an end this package knows", sc3netmod_dbv.c 846). Its bend kinds need the three straight rows to run on past the band (bend-x: cells dx 4, 5 of rows -2..0). Then BV needs a run of at least `BV_MIN_COLS` 3 columns plus its cap (BV columns 95..99 on straight 5 left stock at the joint). When the end stamps overlap: "junctions or ends too close together" (dbv.c 1121) | new DBV end kinds = a bend box joined to a short straight boulevard and its cap, with art for each length (1..5), each turn side (bendbv / bendbvm) and each rotation. New BV short-run pieces between the bend stamp and the U-turn cap. Painter + lanes per piece |
| avenue straight < 4 | AVL `avl_end` refuses the band end at DAV's claimed bend cells when the band is 1..2 rows long (avl.c 912 / 1032), so DAV goes DAVTWO / ladder | a new AVL end kind "short stub between a U-turn and a DAV bend", or DAV owning the whole stub. New U-turn-into-bend pieces (the U-turn cap 21701 and the bend share cells at length 1..3) |
| diagonal < 4 (both) | `DAV_MIN_ROWS` 3 (dav.c 33), `DBV_MIN_CLEAN` 3 (dbv.c 36). The bend set (3 rows) plus the end cap (2..3 rows) do not fit, so the band is never anchored | combined "bend + cap" stamps for diagonals of 1..3 rows, both widths, every rotation and mirror |
| avenue outer side | DAV finds the bend at the far end, then AVL refuses the straight (section 1) | a DAV bend case for the outer arrangement and an AVL join for it |

So the alternative means new end kinds in DAV, DBV, BV and AVL, plus painted art and lanes for every length, side and
rotation (dozens of pieces per width) in a module another stream is changing now. Estimate: several days. The snap
gives a shape that converts now.

## Owner calls

1. **Snap (built, default on).** A drag whose straight part is under 4 (avenue) / 6 (boulevard) cells, or whose
   diagonal part is under 4, is laid as a pure 45 degree or straight drag. The preview shows it while dragging. The end
   moves at most 2 (avenue) / 3 (boulevard) cells from the cursor. Alternative: refuse such drags with a reason, or the
   block work of section 5.
2. **Avenue side on a bend (built, default on).** On a bent drag the second row goes on the inner side of the turn,
   not on the press-point side (round 4 rule). The outer side never converts. Straight and 45 degree avenues keep the
   press-point rule.
3. The two band-code limits of section 4 (crossing a road near a bend, avenue x avenue edit vs load) belong to the
   avenue blocks. They were passed to avjunc.

## Mod off, old saves, 1024, multiplayer

- Nothing new is saved: the rows are ordinary road pieces converted by sc3netmod as before. Old saves load unchanged.
  `SC3RESIZE_DIAGSNAP=0` gives round 4 behaviour. With ROADMENU off the road tool is stock.
- 1024 maps: the 45 degree snap clamps to the map size read from the terrain (vt+0xa8 / +0xac). Not run on a 1024 map.
- Multiplayer (static only, not run): the snap runs in the recording PC's compute. The rows go out as one netrows record
  of cells (mpforce), and the other PC replays the cells, so it needs no mode.

## Pictures (local, `verify/diagpanel/owner_shots/`, never committed)

01 boulevard short diagonal before / after, 02 avenue short straight before / after, 03 avenue short diagonal before /
after, 04 boulevard short straight before / after, 05 boulevard bends in 7 directions, 06 avenue bends in 7 directions
(inner side), 07 the 3 + 17 drag held (preview + label) and built, 08 crossings, 09 undo (held, built, undone), 10
avenue bends before the side fix (4 of 7 broken). Raw frames: `verify/diagpanel/work/shots/`.

## Files

- `re/harness/src/sc3resize_roadmenu.c` (DIAGSNAP: comment + `dps_snap` + `dps_inner` before `rdm_compute`, two lines in
  `rdm_compute`, one env line and one log line in `rdm_install`). Builds clean: sc3resize.dll 1,079,296 bytes.
- New: `verify/diagpanel/RESULTS.md` (this file), `re/sessions/STATUS_diagpanel.md`.
- Local test tools, not for the repo (they hold local paths): `verify/diagpanel/work/` (env.sh, case.sh, lset.sh,
  width.sh, grid.py, flat.py, isflat.py, place.py, place2.py, sheet.py, logs, the reloaded save).
