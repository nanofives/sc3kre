NEW IN 2026-12-10
Replaces sc3mods-2026-12-09. Changed: Apps\sc3resize.dll, Apps\sc3netmod.dll, Apps\sc3undo.dll and road data in
mods\netmod (165 files). Added: 100 files of road data in mods\netmod and the optional folder
extras\avenue_underpass_more. The optional looks in extras\bridge_looks were rebuilt. Nothing was removed, so unzipping
over 2026-12-09 is fine. The other ten mod DLLs are the 2026-12-09 files.

Avenue and Boulevard on bent drags
- An Avenue or Boulevard drag that runs straight and then turns 45 degrees left plain road behind (yellow lines, grey
  joints, stubs past the corner) when one of its two parts was short. The avenue pieces need 4 straight cells for an
  avenue, 6 for a boulevard, and 4 diagonal cells. A drag with a shorter part is now laid as the nearest pure shape, all
  straight or all 45 degrees, and the preview shows it while you drag. The end moves at most 2 cells from the cursor
  (avenue) or 3 (boulevard).
- A bent avenue puts its second row on the inner side of the turn. The outer side never converted. Straight and 45
  degree avenues keep the side of the point where you pressed.
- Off: SC3RESIZE_DIAGSNAP=0 in sc3mods.ini [env].

Avenue junctions
- Building a road across an avenue could turn a diagonal avenue far from that road back into a two-way road, and the
  straight avenue it meets too. Fixed: a road across the avenue now changes only the cells next to it (in the test, 145
  cells away from the road changed before, 0 now), also after a save and reload and after bulldozing that road. Off:
  SC3NETMOD_DAVKEEP=0, SC3NETMOD_DAVDEFER=0.
- An avenue that crosses another avenue and a road in one drag gets its avenue crossing box at once, not only after a
  reload. Off: SC3NETMOD_AVXTWICE=0.
- The paved box where a diagonal avenue crosses a straight avenue no longer shows a grid of grey squares: it matches the
  asphalt of the roads entering it. Package diagonal_avenue 0.9.1 (art only).

Avenue and boulevard bridge ends
- An avenue or boulevard dragged with Force bridge from open ground to open ground now converts at both ends: one-way
  lanes on the slopes, the avenue's U-turn end, the boulevard's end cap. Before, its ends stayed a two-way road with
  yellow lines. Off: SC3NETMOD_AVBSHORT=0, SC3NETMOD_BVBSHORT=0, SC3NETMOD_ABTSHORT=0.
- On a one-piece boulevard deck the two median lines sat almost together in the middle, so each direction's third lane
  was about twice as wide as on land. They now sit where the land boulevard has them. Packages bridge_onepiece 0.4.0 and
  avenue_bridge 0.4.1, and the middle-row art of the decorated bridges and of the optional looks.
- A city saved before keeps its short bridge ends as they were until a road next to them is edited.

Undo
- Undo of a forced bridge left thin slivers of the ramps and railings on the ground until a zoom or a rotation. They
  were trees that kept a picture of the raised ground. Undo now redraws them once the ground is back. Off:
  SC3UNDO_TERRAINBATCH=0.

Avenue and boulevard tunnels
- Two or three road tunnels side by side at the same height (an Avenue or Boulevard tunnel, forced or the game's own)
  now show one wide portal across all rows: a stone headwall with one wide arch, the lane lines and the median running
  in, stepped walls on the outer sides. Both axes, all 4 views. A single tunnel keeps the game's portal.
- Saves keep the game's portal pieces, so a city still opens without the mods. Bulldozing a portal of the new look
  removes the tunnel's other end, as for the game's portal (off: SC3NETMOD_TWTRM=0).
- Package tunnel_twin 2.0.0 (new in the release). Off: SC3NETMOD_TWT=0 (all of it), SC3NETMOD_TWTWIDE=0 (separate
  portals with shared piers instead of the wide one).

Roads and rail under bridges
- A rail line now passes under a rail bridge, along both axes, with trains on both levels. Before, it stopped at the
  deck with a dead-end shed on each side. A rail drag across a rail bridge column is refused with the reason. Off:
  SC3NETMOD_UBRSAME=0.
- Roads and rail pass under the game's arch and long suspension bridges, which the Bridge window offers since
  2026-12-09. A valley under an arch is filled 2 levels.
- The bridge columns next to a road crossing are cut at the ground. Before, a forced land bridge's columns reached into
  the ground and were drawn over the road in front of them. Off: SC3NETMOD_UBTRIM=0.
- Package bridge_underpass 0.5.0.

Avenues and boulevards under bridges
- An avenue or boulevard dragged under a bridge keeps its one-way lanes and its markings through the crossing and on
  both sides. Before, it became a two-way road there. Under the decorated bridges, the lamp-lined viaduct, the one-piece
  avenue bridges and the game's arch and long suspension bridges. Two separate roads side by side under a bridge join
  into an avenue the same way.
- The Roads panel checks every row before it builds: if one row cannot pass (a bridge column on it, for example),
  nothing is built and the Engineer's Report gives the reason. A boulevard needs three deck cells in a row between
  columns, which the game's arch and long suspension bridges have.
- Under the decorated looks and the lamp-lined viaduct the ground is cut or filled so an avenue or boulevard passes 2 or
  3 levels below the deck. The optional add-on extras\avenue_underpass_more adds the pieces for 0 and 1 level (358 MB
  unpacked). Its README has the steps.
- Package avenue_underpass (new). Off: SC3NETMOD_AVUNDER=0 and SC3RESIZE_AVUNDER=0.

Optional folders in extras
- extras\bridge_looks: the seven optional bridge looks, rebuilt with this release's road data. Their README now deletes
  4E3D*_netpack.DAT (was 4E3D00*): the release's own sprite files reach 4E3D00F1, and the add-on below adds 4E3D0100 and
  up.
- extras\avenue_underpass_more (new, not installed): the avenue and boulevard pieces for 0 and 1 level under the
  decorated bridges, so the ground there is not cut or filled. One optional folder at a time: this one or a bridge look.
  Remove it before an update (its README says why).

Checks on the shipped files
- A Berlin saved with 2026-12-09 (with a forced tunnel) loads: 4,640 of 4,640 road pieces restored. A forced avenue
  tunnel built in it shows the wide portal at both ends, 4 views. 5 minutes at the fastest speed, saved, loaded again
  with the game's own Load: the wide portals are still there.
- Roadless Paradise: an avenue dragged under a statues bridge keeps its one-way lanes through the crossing, and the
  column beside the crossing is cut at the ground. A rail line under a rail bridge passes, with the rail columns cut. A
  bent avenue converts (5 straight cells, 16 diagonal), and the shorter drags on the way were laid as 45 degree ones.
  Saved and loaded again: every crossing and avenue piece back.
- Undo of an avenue drag from the Roads panel (paused, Force bridge ticked): the save after Undo is byte-identical to
  the save before it, and the save after Redo to the save after the drag.
- The two saves made with this release load in the game without the mods.
- extras\avenue_underpass_more applied by its README steps: an avenue under the lamp-lined viaduct over ground at deck
  level gets the add-on's pieces and the ground stays as it was.
- Jotti: the three changed DLLs 0 of 13.

Known issues
- The six optional material looks still refuse a road, rail line, avenue or boulevard under them, with the reason.
- A one-piece avenue bridge in the game's arch or long suspension look shows the plain deck on a cell where a road
  passes under it.
- A boulevard passes only under bridges with three deck cells in a row between columns (the game's arch and long
  suspension). Under the others the drag is refused at the column.
- In a multiplayer session an avenue or boulevard drag under a bridge is refused, as before. A single road passes.
- At a rail line under a rail bridge, a rail trip may switch between the two lines at the crossing cell, as at a rail
  junction. Trains are drawn on their own line.
- A city saved before this release keeps the old look at the ends of its forced avenue and boulevard bridges until a
  road next to them is edited.
- On a one-piece avenue bridge cars use one of the two painted lanes of their direction, the one on the curb side.
- A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing. On
  level ground it passes.
- A single road whose preview is partly red is charged for the whole drag, not only the cells built. The cost label
  shows that same amount.
- When a road drag cannot be paid, the game refuses it with no message. This is the game's own behaviour.
- While the Bridge window is open in a multiplayer session, the other players' games wait for the answer. The pipe cost
  of a forced bridge over pipes is not in the Bridge window's total.
- The new text in German, French, Italian, Dutch and Swedish is a machine translation. Corrections are welcome.
- The mods' graph checkboxes (Graphs, Environment and the others) come back unticked each time the window opens.
