# undotrace: Undo leaves traces of bridges on the ground (round 2026-12-10, owner items 6 and 7 "trace")

Owner 2026-12-10, verbatim: item 6 "undo leave traces of bridges on the ground" (owner_06), item 7 "same with 3 road"
(owner_07). Branch child/undotrace, fast-forwarded to main 9f40919e during the stream (bridgeends2, diagpanel, avjunc,
avtunnel in). Workspace `dev/undotrace/{wt,tree,inst}`. One game at a time, windowed 800x600 (one run at 1600x900),
posted window messages and Frida game calls only, my PIDs only, test slot. Pictures: `owner_shots/` (JPEG, local, not
committed).

## Verdict

Fixed. The city data was never wrong: in every run the save after Undo is byte-identical to the save before the drag
(or differs only in the known-benign flammability section) and Redo equals the build. The traces are TREES drawn with
the image of the ground as it was while the bridge stood.

- Trees are sprites that draw the ground under them into their own image when they are inserted (sprite flag 0x40,
  SIMSPR 0x10019899 `sc3_spr_draw_terrain_under`). The view's cell map keeps that image's offset and height in the cell
  record (+4 / +6, written by the cell map Insert SIMSPR 0x10007b4d from sprite vt+0x14).
- A forced bridge raises the corners at both ends (ramps) and then clears the trees there. The journal replays that
  backwards: the trees go back first, onto the still-raised ground, and the corners come down after them. Those trees,
  and trees the build never touched that stand on a changed corner, keep the raised-ground image. What shows is thin
  slivers of the old ramp / railing area at both ends (grey road, tan stone), exactly the owner's half-cell triangles.
- They stay until a zoom or a rotation (a full sprite rebuild). The cell map's InvalidateEntireScreen (vt+0x144) and
  UpdateCitySurfaceAll (vt+0x14c) do not clear them, so it is not a dirty rectangle.
- Measured: 11 of 11 cell records that differed from a rebuild after Undo held trees (SIMGEOM occupant 0x10029bcc).
  After the fix: 0 of 275 records differ from a rebuild.

Fix, `re/harness/src/sc3undo.c`, block "TERRAINBATCH + RESEAT" in `j_apply` (off: `SC3UNDO_TERRAINBATCH=0`):

1. RESEAT (the cure): after the replay, every surface occupant on a cell around a restored vertex whose sprite bakes the
   ground in (the 0x10019899 test: occupant vt+0xa4(view id), sprite vt+0x20 & 0x40) is re-seated once through the
   view's own RemoveAndInsertCellAlignedSprites (sprite manager vt+0x54, SIMSPR 0x10019830). Sprite manager = iso view
   +0x150, iso view = *(city view + 0xb8) (sc3overscroll's route), every vtable checked. View only: nothing in the city
   changes. Bridge pieces are not re-seated (doing that redrew their railing parts in another order on Redo).
2. TERRAINBATCH (fidelity): the replay's terrain ops run inside the same bracket as the stock edit SIMDIRT LevelTerrain
   0x1000c5d0 (ResetChanges, notifier off, write, hillshade 0x10007010, notifier on, one per-cell pass FUN_10006370).
   The replay used to write vertex by vertex with the notifier on (24 of 36 build writes ran with it off, all 36 replay
   writes with it on). This alone did not clear the slivers (`SC3UNDO_TERRAINBATCH=2` = bracket only, measured).

Session undo (mpundo / mpforce): sc3mp's `sc3undo_mp_undo` replays through the same `j_apply`, so every PC gets both
parts. The re-seat changes only that PC's view; the byte-identical saves after Undo in every single-player run show it
writes no city data, so the lockstep state is untouched. Not run in a two-game session (static).

## Game checks (Berlin copy, forest at x 32..48, z 40..70; Roadless Paradise copy)

Save checks: S0 before, S1 built, S2 after Undo, S3 after Redo, S4 after a second Undo (`re/tools/undo/cmp_saves.py`).
Pixel checks: raw frame dumps (no repaint forced), 16x16 blocks that differ from the before-picture, with the cost
tooltip, the tool's cursor highlight and the HUD corner masked; factory smoke and one animated spot (544,128) differ in
every run, clean ones included.

| # | case (forced bridge, statues look unless noted) | build | S0 vs S2 / S1 vs S3 / S0 vs S4 | picture after Undo |
|---|---|---|---|---|
| 1 | Berlin avenue (32..48, z 44), original replay (`be3`; same in `be1`, `be2`, `bd1`, `be4`) | built | byte-identical x3 | slivers at both ends: blocks (416..460, 208), (256..280, 288) |
| 2 | same, fixed (`final_av`, main 9f40919e + fix) | 187 ops (AVBSHORT ends) | byte-identical x3 | clean, 19 trees re-seated, 0 ms |
| 3 | Berlin boulevard (32..48, z 52..54), bracket only, no re-seat (`c_bv_noreseat`) | 344 ops | byte-identical x3 | slivers at both ends |
| 4 | same, fixed (`final_bv`) | 344 ops (BVBSHORT ends) | byte-identical x3 | clean, 29 trees re-seated |
| 5 | Roadless Paradise avenue, stock arch look, window 1600x900 during Undo, original replay (`a9bigarch`) | built | exact | clean (not reproduced there) |
| 6 | Berlin: stock bulldozer on the same kind of bridge instead of Undo (`bd2`) | built | n/a | no slivers (the ramp earth stays, stock) |
| 7 | Berlin raise terrain x1 through the forest + road over it, undo both (`t_raise`) | 61 + 23 ops | 5 of 5 steps byte-identical | clean, 33 trees re-seated |
| 8 | Berlin lower terrain (pit floods to the water table) (`t_lower`) | 56 ops | byte-identical x3 | clean, 28 trees re-seated |
| 9 | Berlin raise x2, level, road across the slope, undo all 4 (`t_level`) | 68 + 24 + 20 + 27 ops | 5 of 5 steps byte-identical | clean, 23 + 4 trees re-seated |
| 10 | Roadless Paradise avenue in palm forest (112..128, z 82) (`r_av`) | 177 ops | exact (flammability only) | clean, 15 re-seated |
| 11 | Roadless Paradise boulevard on flat land (100..118, z 42) (`r_bv`) | 309 ops | byte-identical x3 | clean |
| 12 | Roadless Paradise, real Puente window answered with a posted click, minimap Undo button (`a7real`) | 153 ops | exact | clean |
| 13 | fast Undo posted right behind the mouse-up (`f1`) | 136 ops | byte-identical | clean |

Earlier cycles before the cause was found (Roadless Paradise: towers, arch, statues looks, zoom 2 and 3, forest and
bare land, 800x600 and 1600x900) all undid clean: the stale tree image needs trees on the corners the bridge changes,
and Roadless Paradise's palms on 82 / 85 ground did not show it, Berlin's conifers did.

Redo: Redo equals the build in every save. In pictures Redo differs from the build by 10..140 px of railing / lamp
bits at the ramps on decorated bridges; with the fix off it is the same (`r_av_off`: 112 px at the same spots), so it is
not from this change and the owner did not report it. A zoom or rotation clears it. Left open.

## Ruled out on the way (each measured)

- Pieces left in the data: none in any run (saves above).
- Retiles or mod passes (SPB, ABT, AVL) writing during or after the replay: the new `SC3UNDO_OPLOG` side-write log
  (`SIDE>`) saw none in any replay.
- Insert-over-live order in the reversed journal: none in either direction (op-by-op occupancy check).
- Stale back buffer / dirty rectangle: InvalidateEntireScreen and UpdateCitySurfaceAll leave the slivers.
- Orphan cell-slot or dynamic sprites: none (cell map GetSprite / GetSpriteDrawGrid / dynamic lists read around the
  bridge).
- underbridge3's "rail pieces left after Undo": ft_r2's aim-miss releases built 3 stub entries before the measured
  drag, and one Undo took back only the drag. Not an undo bug (agreed with underbridge3).

## Files

- `re/harness/src/sc3undo.c` (changed, 186 lines added, 3 changed): TERRAINBATCH + RESEAT block and its calls in
  `j_apply`, header Env lines, diagnostics behind `SC3UNDO_OPLOG=1` (op cell / alt / id, `SIDE>`, `ALTDIAG>`).
- `verify/undotrace/RESULTS.md` (new), `re/sessions/STATUS_undotrace.md` (new).
- Not for the repo: `verify/undotrace/work/` (saves and raw dumps per run, about 200 MB), `owner_shots/`.

No new text in the game (log lines only): `sc3lang.py check` unaffected. Old saves: nothing saved changes. 1024 maps:
same code, the re-seat walks only the cells around restored vertices (bounded by the entry's terrain ops).
