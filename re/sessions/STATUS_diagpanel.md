# STATUS diagpanel (round 2026-12-10, items 1 and 2)

Branch child/diagpanel (from main 4539d678), workspace dev\diagpanel\{wt,tree,inst}. Rules: re/sessions/CHILD_PROTOCOL.md.
Results: verify/diagpanel/RESULTS.md. State: DONE, merge-ready.

## goal
Roads panel Avenue / Boulevard drags that bend or go diagonal give the same result as hand-drawn rows: straight (both
axes), 45 degree, straight + diagonal (the stock drag's bend). Corners joined as the avenue blocks join them, cost
label and preview for every row, one undo step, refusals with a reason.

## verdict + deciding RVA
- The panel's rows equal hand-drawn rows: each is the stock drag SIMNTWRK FUN_1000488d one cell over.
  - Proven cell for cell on one crossing case drawn both ways.
- The stock drag lays a non-axis drag as a straight part from the start (|major| - |minor| cells), then a 45 degree
  staircase [CONFIRMED @ 0x1000488d, every point list measured].
- sc3netmod converts each part only when it is long enough. Measured:
  - avenue: straight >= 4, diagonal >= 4.
  - boulevard: straight >= 6, diagonal >= 4.
  - Shorter parts stay stock: DAVTWO two-way look, the 43 / 11203 ladder, DBV "top end: not an end this package
    knows", "junctions or ends too close together". These are the owner's yellow two-way lines and grey joints.
- Second cause: on a bent Avenue the second row on the outer side of the turn never converts. Measured at straight
  4 / 5 / 6 / 8 in all 4 outer directions: AVL avl_end refuses, and DAV puts the ladder back.
- Fix DIAGSNAP (sc3resize_roadmenu.c, SC3RESIZE_DIAGSNAP=0 off):
  - a drag with a short part is laid as the nearer 45 degree or straight drag (the end moves at most 2 / 3 cells),
  - a bent Avenue puts its second row on the inner side.

## built
sc3resize.dll with DIAGSNAP (dev\diagpanel\inst, 1,079,296 bytes), 0 errors. Only sc3resize changed.

## proven game-side vs static only
- Game-side, all converting after the fix:
  - boulevard straight 2..5 and diagonal 2..3 (snapped),
  - avenue straight 2..3 and diagonal 2..3 (snapped),
  - bends in all 8 directions for both widths (avenue with the inner side),
  - the mid-drag preview + cost label of a 3 + 17 boulevard (snapped shape shown while held),
  - a bent boulevard crossing a road,
  - undo of a snapped boulevard (one entry, $430 refunded),
  - save + reload (410 variant tiles restored; 11 boxes identical except a band-code case, see below).
- Static only: multiplayer (one netrows record of cells, as before), a 1024 map (the snap clamps to the terrain size).

## blocked on
none

## files owned
- re/harness/src/sc3resize_roadmenu.c: the DIAGSNAP block (comment, dps_snap and dps_inner before rdm_compute), two
  lines in rdm_compute, one env line and one log line in rdm_install.
- NEW: verify/diagpanel/RESULTS.md, re/sessions/STATUS_diagpanel.md
- Local only (never commit): verify/diagpanel/owner_shots/ (10 JPEGs), verify/diagpanel/work/ (drivers with local
  paths, logs, shots, a save).

## game-harness need
none left. Game closed, dumps deleted, harness claim released.

## asks of other sessions
avjunc (sent 2026-12-10), two band-code limits that hand-drawn rows hit the same way:
1. A straight avenue between an AVX box and a DAV bend stays two-way. AVL "forward end ... [claimed] is not a U-turn
   pair, corner or avlj join", then DAVTWO.
2. Avenue x avenue near an avenue's end: the edit leaves stock 43 / 39 and both avenues two-way. The load pass after
   save + reload writes the AVX box and makes them one-way.

## owner calls
1. Snap on (default) vs refusing short-part drags vs new avenue-block end kinds (sized in RESULTS section 5: several days).
2. A bent avenue's second row on the inner side, overriding the press-point side rule on bends only.
