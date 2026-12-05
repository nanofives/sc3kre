# avsweep results (2026-12-05): the four avjunc2 sweep leftovers

All four fixed and checked in game on the dev/avsweep tree (sandbox `xsect_sandbox_clear.sc3`, windowed, posted input
only). Light testing as the owner asked: sandbox layouts, before/after pictures, save + reload, one nearby edit.
Detail per item: `re/sessions/STATUS_avsweep.md`. Owner sheets (PNG + 1400 px JPEG): `owner_shots/`.

| Item | Cases | Cause | Fix | Switch | Pictures |
|---|---|---|---|---|---|
| 1 | 66 67 70 71 | bvxing_paint.py painted the crossing column's median as two solid yellow lines, and the underpass twins kept a few px of stock centre line | median gap = plain asphalt, stock line px repainted as the row's ground (boulevard 0.6.0) | art: `BVX_MEDLINE=yellow` rebuilds 0.5.0 | `owner_shots/item1_crossings_before_after` |
| 2 | 51 | no DBVX template for a diagonal avenue T into a diagonal boulevard | templates 31 / 32, pieces 22900..22906 (diagonal_boulevard 0.4.0, `dbvx51.py`) | `SC3NETMOD_DBVX=0` | `owner_shots/item2_51_59_before_after` |
| 2 | 59 | both drags stop on one row, a row is a slant across the band, stock caps end the halves half a cell apart | DAVSQEND, squared-end twins 22910..22913 (diagonal_avenue 0.9.0, `davsq_paint.py`) | `SC3NETMOD_DAVSQEND=0` | same sheet |
| 3 | 62 | AVL's "U-turn with a road" end is the T box 22400 beside the U-turn quarter 21701: a box and a curb bulb | AVMERGE, merge-look twins 22920..22923 (taper, median nose, yellow line from the nose; avenue_ends 0.2.0, `avmerge_paint.py`) | `SC3NETMOD_AVMERGE=0` | `owner_shots/item3_62_15_41_45_before_after` |
| 3 | 15 41 45 | the bend painters fill the box from a band of stock 35 that holds a dark tyre track, folded: dark and light stripes | `bendfill.py` repaints only the box fill (a flat band of 35 at the lane tone + 6), art only | art: `BENDFILL=old` rebuilds the old art | same sheet |
| 4 | 15 | DAVBENDSTUB's stub 22435 was skipped by its own keep check once it held the piece, so the revert retiled it and the next pass wrote it again (AVL re-runs) | DAVSTUBKEEP: a lone stub holding its piece is kept | `SC3NETMOD_DAVSTUBKEEP=0` | none (no look change), logs `item4/sc3netmod_{off,on}.log` |

Checks, every item: save + reload 0 cells differ, nearby edit changes only the edited cells (item 1: T 4 cells from the
crossing, item 2: T into 59 mid-length and into 51's stem, item 3: T past the 62 merge and into 41's avenue, item 4:
T into 15's road before the box). Switch-off runs: 59 (stock caps), 62 (22400 / 21701), 15 (the flip comes back).

What is left:
- 41 / 45 boxes: a faint along-band texture of stock 35 remains (much weaker than the stripes).
- Release: art dirs are not in git. Regenerate before install: boulevard twins (`boulevard.py build . --only ...`),
  `dbvx51.py build`, `davsq_paint.py build`, `avmerge_paint.py build <avenue_ends>`, `bendfill.py 41|15 <diagonal_avenue>`
  and `bendfill.py 45 <diagonal_boulevard>`. Packages: boulevard 0.6.0, diagonal_boulevard 0.4.0, diagonal_avenue 0.9.0,
  avenue_ends 0.2.0, plus sc3netmod.dll from the branch.

Piece ids: claimed 22900..22949, used 22900..22906, 22910..22913, 22920..22923.
