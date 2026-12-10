**Optional folders in extras**
- `extras\bridge_looks`: the seven optional bridge looks, rebuilt with this release's road data. Their README now deletes `4E3D*_netpack.DAT` (was `4E3D00*`): the release's own sprite files reach `4E3D00F1`, and the add-on below adds `4E3D0100` and up.
- `extras\avenue_underpass_more` (new, not installed): the avenue and boulevard pieces for 0 and 1 level under the decorated bridges, so the ground there is not cut or filled. One optional folder at a time: this one or a bridge look. Remove it before an update (its README says why).

**Checks on the shipped files**
- A Berlin saved with 2026-12-09 (with a forced tunnel) loads: 4,640 of 4,640 road pieces restored. A forced avenue tunnel built in it shows the wide portal at both ends, 4 views. 5 minutes at the fastest speed, saved, loaded again with the game's own Load: the wide portals are still there.
- Roadless Paradise: an avenue dragged under a statues bridge keeps its one-way lanes through the crossing, and the column beside the crossing is cut at the ground. A rail line under a rail bridge passes, with the rail columns cut. A bent avenue converts (5 straight cells, 16 diagonal), and the shorter drags on the way were laid as 45 degree ones. Saved and loaded again: every crossing and avenue piece back.
- Undo of an avenue drag from the Roads panel (paused, Force bridge ticked): the save after Undo is byte-identical to the save before it, and the save after Redo to the save after the drag.
- The two saves made with this release load in the game without the mods.
- `extras\avenue_underpass_more` applied by its README steps: an avenue under the lamp-lined viaduct over ground at deck level gets the add-on's pieces and the ground stays as it was.
- Jotti: the three changed DLLs 0 of 13.

**Known issues**
- The six optional material looks still refuse a road, rail line, avenue or boulevard under them, with the reason.
- A one-piece avenue bridge in the game's arch or long suspension look shows the plain deck on a cell where a road passes under it.
- A boulevard passes only under bridges with three deck cells in a row between columns (the game's arch and long suspension). Under the others the drag is refused at the column.
- In a multiplayer session an avenue or boulevard drag under a bridge is refused, as before. A single road passes.
- At a rail line under a rail bridge, a rail trip may switch between the two lines at the crossing cell, as at a rail junction. Trains are drawn on their own line.
- A city saved before this release keeps the old look at the ends of its forced avenue and boulevard bridges until a road next to them is edited.
- On a one-piece avenue bridge cars use one of the two painted lanes of their direction, the one on the curb side.
- A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing. On level ground it passes.
- A single road whose preview is partly red is charged for the whole drag, not only the cells built. The cost label shows that same amount.
- When a road drag cannot be paid, the game refuses it with no message. This is the game's own behaviour.
- While the Bridge window is open in a multiplayer session, the other players' games wait for the answer. The pipe cost of a forced bridge over pipes is not in the Bridge window's total.
- The new text in German, French, Italian, Dutch and Swedish is a machine translation. Corrections are welcome.
- The mods' graph checkboxes (Graphs, Environment and the others) come back unticked each time the window opens.

The 2026-12-09 notes follow.

---

