# bptotal: the Puente window shows what is charged (round 2026-12-09 part 3)

Owner-facing problem (pendtests finding 6): the "Puente" window showed only the bridge price, and the money taken also held
the drag's own cost. Boulevard: shown $11,220, taken $11,970 (the extra $750 = 75 cells x $10). Branch child/bptotal from main
e6fed48e, workspace `dev\bptotal`.

## Verdict

Fixed and checked in game. The window now shows, for the selected type, the bridge price, the rest of the drag and the total,
and the question asks for the total. The stock Engineer's Report (rail, a span with one type, the chooser off) shows the same
parts. In every case run (single road, rail, avenue, forced boulevard across water, forced span over land; Spanish and English)
the total shown equals the money taken, read three ways: the log, the budget's WithdrawFunds calls (Frida), and the funds
before and after.

## Where the money comes from (SIMNTWRK 2.0.949, disassembly + Frida on the running game)

| step | where | what |
|---|---|---|
| drag cost | manager vt+0xec FUN_10014807, 0x10014820..0x100148b1 | first calls the network's own cost function into `*cost`: road vt+0x78 = FUN_10013e24 (rail vt+0x80, one slot per net). FUN_10013e24 counts the drag's points with no road occupant (occupant test mgr+0x3c vt+0x78, predicate DAT_100323c0 vt+0xc) and multiplies by GetCost(0x3e80) (budget vt+0x54, $10) |
| same number as the label | road tool vt+0x4c 0x1000e6f9 | the tool calls the same manager vt+0x78 for the cost label (tool+0x34) |
| commit | 0x10014910 | `*cost` passed by value to vt+0xf0 FUN_10014a23, kept at `[ebp+0x14]` |
| bridge price | 0x10014d78..0x10014d9e | vt+0x144 FUN_1000122a writes the price (BRIDGEPRICE: the picked type's) into `[ebp+0x20]` |
| sum | 0x10014dce..0x10014dda | `[ebp-0x5c] = [ebp+0x20] + [ebp+0x14]` |
| one withdrawal | 0x100151bc | budget (mgr+0x38) vt+0x14 WithdrawFunds(`[ebp-0x5c]`) |

Frida, before any change (Roadless Paradise, 18-cell road, 10 water cells): `vt94 *cost=0`, `+0xec *cost=0` at entry,
`slot +0xf0 cost=180` (after +0xec's vt+0x78), label $180, window $1,300, one `WITHDRAW 1480 from SIMNTWRK+0x151bf`,
funds 24,649 -> 23,169.

**U-090 resolved:** the drag cost label does not include the bridge price (FUN_10013e24 has no bridge term; measured label
$180 with a $1,300 bridge). Adding the two counts nothing twice.

Multi-row drags (roadmenu Avenue / Boulevard): each row is its own commit with its own cost and its own withdrawal (two
withdrawals of $1,250 for the avenue, three of $1,390 for the boulevard below).

## What the window gets and how

- **This row's drag cost** is read from the commit itself: FUN_1000122a is called with FUN_10014a23's `&[ebp+0x20]` as its
  6th argument (`[ebp+0x1c]` in FUN_1000122a's frame), so FUN_10014a23's frame is that pointer minus 0x20; the read checks
  that frame's `[ebp-0x2c]` holds the manager (FUN_10014a23 stores `this` there at 0x10014a35) and takes `[ebp+0x14]`.
  forcebridge's +0x144 wrapper passes the six arguments on unchanged. Measured: `frame not found = 0` in every run.
- **Other rows' drag cost** (avenue / boulevard): roadmenu, before row 1, narrows the path to each row as its row loop does
  and calls the same manager vt+0x78 (read only), then hands the rows to sc3netmod (`sc3_bptotal_rows`). Each later row's
  real cost is logged against it: equal in every run.
- **Other rows' bridge price:** the span the walk will find (FUN_1000122a 0x100012eb: first run of water among the lit
  points, closed by a dry cell; a forced row: fb_prepare's band) and the price the batch path charges for it (same look if it
  fits, else the row's stock pick, with its BRIDGEPRICE factor). Logged against the real price as each row builds: equal in
  every run, `later rows off the prediction = 0`.

## Layout (Spanish / English)

```
Puente                                                    Bridge
Este tramo cruza 10 celdas. Tipos de puente que caben:    This span crosses 10 cells. Bridge types that fit:
[x] Puente de piedra con torres  $1,300   [picture]       [x] Stone bridge with gate towers  $1,300
[ ] Colgante (original)  $2,750                           ...
...
Marcado: el que el juego elige solo. Mas estructura...    Ticked: the one the game picks by itself. ...
Puente $1,300 + calle $180 = $1,480                       Bridge $1,300 + road $180 = $1,480
Construir por $1,480?            [Si] [No]                Build it for $1,480?            [Yes] [No]
```

- Each row shows its type's bridge price **for the whole drag** (every row of an avenue / boulevard, summed with each row's
  own span), so the list stays bridge-only and the total line is the one sum.
- The part name follows the drag: calle / avenida / bulevar / via (road / avenue / boulevard / track). An avenue or boulevard
  question adds the rows: "Construir por $2,500 (2 filas)?".
- The total line and the question are redrawn on a selection change only (BPFPS: text drawn into the window raster, nothing
  per frame). The window is 20 px taller.
- The stock question (Engineer's Report: rail, one type, chooser off, forced over another network) reads
  "Puente $1,000 + via $180. Construir por $1,180?" / "Bridge $1,000 + track $180. Build it for $1,180?" with the total as
  its money. roadmenu does not multiply that total by the rows (`sc3resize_rdm_ask_whole`).

## Shown vs charged (dev\bptotal\tree, Roadless Paradise copy, windowed, posted input + Frida, no cursor)

Charged = the commit's WithdrawFunds calls (probe) = funds before - funds after (bp_drive funds, read right before the release
and after the answer; no monthly step in between, the probe saw no other withdrawal).

| # | case | language | answer | shown (bridge + drag = total) | WithdrawFunds | funds before -> after | result |
|---|---|---|---|---|---|---|---|
| 1 | single road, x 79..96 z 12, 10 water cells, 6 types | es | Arco (picked) | $2,200 + calle $180 = **$2,380** | 2,380 | 24,285 -> 21,905 | equal |
| 2 | rail, x 79..96 z 18, 10 water cells, one type (stock question) | es | Si | $1,000 + via $180 = **$1,180** | 1,180 | 21,729 -> 20,549 | equal |
| 3 | avenue (2 rows), x 78..94 z 4/5, 9 water cells, 4 types | es | statues (stock pick) | $2,160 + avenida $340 = **$2,500** (2 filas) | 1,250 + 1,250 | 20,509 -> 18,009 | equal; row 2 bridge $1,080 = predicted, drag $170 = computed |
| 4 | boulevard (3 rows), Force bridge, x 78..97 z 29..31, 12 water cells, 6 types | es | Vigas (picked) | $3,600 + bulevar $570 = **$4,170** (3 filas) | 1,390 x 3 | 17,979 -> 13,809 | equal; rows 2, 3 = predicted |
| 5 | forced span over flat land, x 102..121 z 39, band 12 cells, 6 types | es | towers (stock pick) | $1,560 + calle $200 = **$1,760** | 1,760 | 13,799 -> 12,039 | equal |

| 6 | single road, x 79..96 z 12 (fresh game) | en | Suspension (picked) | $2,750 + road $180 = **$2,930** | 2,930 | 24,835 -> 21,905 | equal |
| 7 | rail, x 79..96 z 18 (stock question) | en | Yes | $1,000 + track $180 = **$1,180** | 1,180 | 21,905 -> 20,725 | equal |
| 8 | avenue (2 rows), x 78..94 z 4/5 | en | Arch (picked) | $3,960 + avenue $340 = **$4,300** (2 rows) | 2,150 + 2,150 | 20,725 -> 16,425 | equal; row 2 = predicted |
| 9 | single road, x 78..95 z 7 | en | No | $1,300 + road $180 = $1,480 | none | 16,425 -> 16,425 | nothing built, nothing taken |
| 10 | off: `SC3NETMOD_BPTOTAL=0`, single road z 12 | es | No | old window: rows at the bridge price, "Construir el puente por $1,300?", no total line | none | 24,835 -> 24,835 | as before |
| 11 | avenue again with the final DLL (after the fallback guard below) | es | stock pick | **$2,500** (2 filas) | 1,250 + 1,250 | 24,835 -> 22,335 | equal |

Stats lines of the runs: `stats(bptotal): totals shown=N frame not found=0 later rows off the prediction=0`.

## Files (worktree dev\bptotal\wt; no git add / commit)

| file | change |
|---|---|
| `re/harness/src/sc3netmod_bridgepick.c` | BPTOTAL block (off `SC3NETMOD_BPTOTAL=0`): `bpt_frame_cost` (drag cost from the commit's frame), exports `sc3_bptotal_rows` / `sc3_bptotal_row` (roadmenu's rows), later-row span / price prediction, `bpt_totals`, the stock question text (`bpt_stock_question`, force_span_dialog), per-row check and drag-end log, stats line. Hooks in `bp_question` (window path, later rows, priced path) and `bp_batch` (end of drag) |
| `re/harness/src/sc3resize_bridgepick.c` | export `sc3resize_bridgepick_total`; rows show the whole drag's bridge price; total line under the note; question with the total; window 20 px taller; both redrawn on selection only (baked text, BPFPS kept); labels path too (`SC3RESIZE_BPFPS=0`). Without the export call: the window as before |
| `re/harness/src/sc3resize_roadmenu.c` | `rdm_bptotal_rows` (each row's cost by manager vt+0x78 before row 1, rows to sc3netmod), `bpt(k)` before each row's commit, clear after the loop; `rdm_ask` does not multiply when `sc3resize_rdm_ask_whole(1)` (new export) |
| `re/harness/lang/{es,en,de,fr,it,nl,sv}.txt` | 13 keys: `bptotal.ask`, `bptotal.ask_rows`, `bptotal.part_{road,avenue,blvd,rail}`, `bridgepick.part_{road,avenue,blvd,rail}`, `bridgepick.total_line`, `bridgepick.ask_total`, `bridgepick.ask_total_rows` (de / fr / it / nl / sv machine-written, marked for review by the merge header) |
| `UNCERTAINTIES.md` | U-090 -> resolved |

MAIN: `verify/bptotal/RESULTS.md` (NEW), `re/sessions/STATUS_bptotal.md` (NEW). Local only: `verify/bptotal/owner_shots/`
(14 JPEGs, 1400 px), `verify/bptotal/work/` (drivers `bt_drive.py`, `bt_probe.py` (Frida, read-only hooks), `launch.sh`, run logs).

Tool checks: `sc3dev build bptotal -Mods sc3netmod` / `sc3resize`: 0 errors, 0 warnings (697,856 / 1,072,128 bytes).
`sc3lang.py check`: 881 keys in all 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252.

## Pictures (`verify/bptotal/owner_shots/`, local only)

01 single road window (es, default) / 02 Arco picked, total redrawn / 03 rail Engineer's Report with the parts / 04 avenue
window "(2 filas)" / 05 boulevard window / 06 Vigas picked / 07 forced land span window / 08 forced span built / 09-13 the
same in English (road, Suspension picked, rail, avenue, Arch picked) / 14 off switch: the old window.

## Not covered / limits

- Ground levelling that SIMDIRT charges inside a build (measured once: `WITHDRAW 6 from SIMDIRT+0xccf3` on a rail stub that
  built no bridge) is not in the total: it is charged inside the tiles' insertion, after the question. No bridge drag in this
  stream had one.
- forcebridge's FBPIPEMOVE (eu1024: pipes moved under the approaches, charged per cell) is charged by forcebridge itself and
  is not in the total. Not run here (no pipes under these sites).
- Avenue / boulevard rows where a later row's predicted span differs from the real one would make the total off; every such
  row logs `### differs` and the stats line counts them. None in these runs, including the forced boulevard. A stock (not
  forced) boulevard across this river was refused by roadmenu on the side rows ("agua", bank cells), as in pendtests, so the
  boulevard case ran with Force bridge.
- Multiplayer: unchanged. In a session sc3netmod skips BPTOTAL (`sc3mp_running`): the stock question and numbers, so every
  PC sees the same thing (the chooser is not shown in a session anyway). Static only.
- A multi-row drag that reaches the question without roadmenu's rows (an older sc3resize.dll with this sc3netmod.dll) shows
  the old text rather than a one-row total (guard added after the main runs; run 11 rechecked the avenue with it). Static only.
- Old saves, 1024 maps: nothing is saved; the numbers come from the game's own functions on any map size. Not run on a 1024
  map in this stream (bridgeprice ran the window on Big One).
- The stock (unforced) boulevard and avenue questions with one type fitting (Engineer's Report path in a batch) were not
  run; the batch's priced path uses the same totals and `sc3resize_rdm_ask_whole` (static).
