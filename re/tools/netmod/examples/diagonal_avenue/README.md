# diagonal_avenue (task diagave)

Draw two diagonal roads JOINED side by side and they become one diagonal avenue, four lanes wide, with the tree
median of the stock two-road avenue.

- **How to draw one:** drag a diagonal road, then a second diagonal one cell over (one cell along x, or one cell up).
  The pair must run side by side for at least 3 rows. Each row of the avenue is three cells: an outer piece, a middle
  piece, an outer piece.
- **Why it works:** stock diagonal 35 draws only the road half of its cell (the other half shows terrain). Two
  diagonals one cell apart share their middle cells, and each middle cell holds the inner half of both roads. The
  stock tiler draws that as a ladder of curve / 4-way / curve; sc3netmod's DAV block
  (`re/harness/src/sc3netmod_dav.c`) checks the band after every road edit and after a city load and puts back the
  pieces two lone diagonals would have, with the shared cells as this package's middle pieces (two stock halves on
  one tile, and both halves' lanes, so cars on each carriageway keep to it).
- **Pieces:**
  - 20500 = 35 + 35 with the median (grass and 11204's trees); 20501..20504 = a diagonal plus the other road's start
    (18004) or end (1999) cap; 20505 = an outer cell, stock 35 with the median-side tip as grass.
  - 20510..20519 = junctions: a straight road crossing the avenue, meeting it from one side, or the avenue ending on
    it. Road 29 with the avenue's halves as asphalt, crosswalks across the road at the avenue's edge and across the
    avenue at the road's edges.
  - 20520..20524 (B ends) and 20530..20534 (A ends) = merges: one drag shorter than the other, so one carriageway
    ends and the other goes on as a single road. The ending carriageway's outer curb tapers into the other over three
    rows, the median stops with a concrete nose, and the single road's yellow centre line jogs straight to the
    nose.
- **Bends:** when both drags go on as two parallel straight roads (the stock avenue 11204), the diagonal avenue turns
  into the straight one. No extra pieces: the carriageways' edges meet the straight avenue's on one cell line, so the
  diagonal cells keep their middle-of-band pieces and the straight cells stay stock.
- **Crossings (task diagx):** a diagonal avenue crossing another diagonal avenue or the straight avenue (11204), or
  ending on one (a T). The crossing is paved with stock 43's asphalt, crosswalks (two white lines) on every arm, each
  median ends in a concrete nose, a T keeps the through road's far curb. Pieces 20540..20594 (`xing_*.lanes.json`:
  the lanes of every road part in the cell, straight through on both avenues). `recipe_crossings.json` holds the 32
  templates (`diagave.py xbuild .` writes it and the manifest entries, `diagave.py xcheck` runs every kind through the
  rule). A crossing of two diagonal avenues converts only when both avenues do.
- **Limits:** other roads may touch the band only as straight arms (junctions) or as one of the crossings above;
  anything else leaves it to the stock tiler (e.g. the existing double diagonals in Berlin and Moscow). Bulldozing a
  cell breaks a carriageway: the avenue goes back to the stock ladder until the cell is rebuilt.
- **Saves:** the pieces that hold both roads save as 4-way 43, the others as their stock base, so a game without the
  mod still loads and keeps the roads joined (the stock ladder look).

Build and install (the art is made from the game's own frames, so it is not shipped):

```
cd re/tools/netmod/examples/diagonal_avenue
py -3 ../../diagave.py build .                       # art/<id>/ and the *.lanes.json specs
py -3 ../../diagave.py xbuild .                      # crossing art (art/<id>/), reuses recipe_crossings.json
cd ../../../../..
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/diagonal_avenue --tree <game tree>
```

81 variants with lanes add 324 TrBlkAtt records per language (the crossings 220 of them); the stock index has room for
161, so ixf_insert grows it by one 0x5000-byte block (first payload 0x5004 -> 0xA004), as the game's own writer does.

The art is painted per world scene by `diagave_paint.py` (straight avenue, junction, merge): every pixel samples the
stock pieces' own frames at the same screen position, so neighbouring pieces meet exactly.

The game needs an sc3netmod.dll built from a tree that has `sc3netmod_dav.c` (`pwsh re/scripts/build_mod.ps1 -Mod
sc3netmod -Src re/harness/src -Out <instance folder>`). Off switch: `SC3NETMOD_DAV=0`.

Offline: `diagave.py combos` (the pieces every drag footprint needs), `scan` (bands per save and why each converts or
not), `plan SAVE`, `preview`.

Two-way look (task avrbtchain, 0.7.0). A diagonal that bends into a straight avenue converts to the one-way pieces
only when the AVL block converts that straight avenue too. Before 0.7.0 a refused band stayed the stock 43/11203
ladder, which draws as a chain of circles (owner report 2026-10-31). Now the variants 21830..21835 are two-way twins
of the middle pieces 20500..20505: the same base and art, with the two-way lanes these pieces had before avdiag
(two_218xx.lanes.json, the union of the two stock roads' lanes; 21835, the outer piece's twin, keeps stock 35's).
The `davw <twin> <piece>` lines in avenue_lines declare them. DAV writes them on a band with no junction, arm, merge,
crossing or touching road when the only refusal is a straight avenue that stays two-way. A straight avenue ending on
the twins also stays two-way, so the whole group is two-way. Twins save like their pieces (43 / 35). Off switch:
`SC3NETMOD_DAVTWO=0`.

Box asphalt (task avjunc, 0.9.1, owner 2026-12-10 "this intersection"). The paved box of a diagonal avenue crossing or
ending on a straight avenue (kinds XSX, XSZ, TSX, TSZ: pieces 20553..20588) used stock 43's interior folded every 160
lane units; its blotches, a third of a cell wide, repeated over the 2 x 4 cell box as a grid of grey squares. The box
now samples `SmoothStock` (`diagave_paint.py`): 43's frames high-passed (radius 1.2 px at zoom 4, grain clamped to
+-8 levels) around road 29's mean lane asphalt, so it matches the roads that enter it. Crosswalks, lanes, ids and
templates are unchanged. Repaint the art in place (ids kept) after `build` / `xbuild`:

```
py -3 ../../diagave.py xrepaint . --kinds XSX,XSZ,TSX,TSZ     # --check with DIAGAVE_PAVE_SMOOTH=0: byte-identical to xbuild
```

The diagonal x diagonal boxes (XX0, XX1, TX0, TX1) keep the old asphalt (not reported); the same command with those
kinds repaints them.
