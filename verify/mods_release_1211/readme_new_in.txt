NEW IN 2026-12-11
Replaces sc3mods-2026-12-10. Three downloads now: sc3mods_2026-12-11.zip (the release) and two optional ones,
sc3mods_2026-12-11_extras_1.zip and sc3mods_2026-12-11_extras_2.zip (the extras folder, which is no longer in the main
zip). Changed: Apps\sc3resize.dll, Apps\sc3netmod.dll and road data in mods\netmod (279 files). Added: 76 files of road
data in mods\netmod. Nothing was removed from Apps or mods, so unzipping over 2026-12-10 is fine. The other eleven mod
DLLs are the 2026-12-10 files.

Download: three zips
- sc3mods_2026-12-11.zip is the release. Unzip it over the game folder as before.
- The extras folder is now optional and separate, in two zips because GitHub limits the size of one file:
  sc3mods_2026-12-11_extras_1.zip holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick.
  sc3mods_2026-12-11_extras_2.zip holds arch_steel, arch_green, viaduct and the avenue add-on
  extras\avenue_underpass_more. Download the one with the folder you want, unzip it into the game folder (next to Apps
  and mods), then follow the README.txt of that folder. Nothing in them is active until you do its steps.

Roads panel
- The X of the floating Roads window now sits inside its title bar, with the margin of the game's own dialogs.
- The floating window takes its width from its labels, so in German, French, Dutch, Swedish and Italian the Force tunnel
  and Force bridge boxes no longer run past its edge.

Cost of a partly red drag
- A drag whose preview is partly red builds only the lit cells, and the game charged the whole drag. The cost label, the
  funds check and the charge now cover only the cells that get built (in the test: a road across a river with 7 lit
  cells of 26, $70 instead of $260). Undo refunds that amount. A fully lit drag, the Bridge window total and forced
  bridges are unchanged. Checked in game for road, highway and rail. Subway, pipe and power line go through the same
  code. An avenue or boulevard row with a red cell is refused whole, as before. Off: SC3RESIZE_PARTCOST=0.

Lanes on avenue and boulevard bridges
- On a one-piece avenue or boulevard bridge each row was a two-way road under one-way markings, so each direction used
  one lane. Such a bridge now gets one-way deck pieces when both ends join one-way avenue or boulevard rows: cars use
  every lane of their direction (on an avenue bridge in the test, eastbound cars split 59% / 41% over the two lanes,
  before 100% in one).
- A boulevard deck has three lanes each way with the land boulevard's markings (the dashed lane divider on the outer
  rows) and a grass median without trees. The sloped cells on land before the bridge keep the median and its trees.
- Bridges in existing cities switch when the city loads. A bridge whose far end does not qualify, or with a road or rail
  line under its deck, keeps the older pieces.
- Packages bridge_onepiece 0.5.1, avenue_bridge 0.5.0, the four bridge_deco_* 0.2.1, and the optional looks 0.2.1. Off:
  SC3NETMOD_OWDECK=0 (all of it), SC3NETMOD_OWLOAD=0 (switch on the next road edit near the bridge instead of at load).

Wide tunnel portal
- The wide avenue and boulevard portal is redrawn from the game's own portal: the same sandstone grain, the walls lit by
  face as the game lights them, a stone ring in front of the wall with darker blocks and a keystone, and the game's
  light strip along the top instead of a grey ledge. Same pieces and rules as before, art only. Package tunnel_twin
  2.2.0.

Roads, rail, avenues and boulevards under bridges
- They now pass under the six optional material looks, with crossing pieces in each look's colours. Each look folder in
  the extras zips carries its own crossing package (bridge_mat_<look>_under).
- A one-piece avenue bridge in the game's arch or long suspension look keeps its one-piece deck over a road, rail line,
  avenue or boulevard. Before, the crossing cell showed the plain deck. Package bridge_underpass_forms 0.1.0 (new in the
  release).
- A boulevard under a one-piece avenue bridge stayed a two-way road with T pieces before the deck. It now keeps its one-
  way lanes. Off: SC3NETMOD_MUBVX=0.
- A one-piece road bridge with a rail line under it went back to separate decks at every reload. Fixed. Off:
  SC3NETMOD_SPBXB=0.
- An avenue whose dragged row was red on every cell under the deck showed the panel as ready and built nothing. It
  builds now.

Multiplayer
- An Avenue or Boulevard dragged under a bridge in a session is built as in single player, with the same pieces on every
  PC. A drag single player refuses is refused on the player's own PC, and nothing is sent. One drag is one undo entry.
  The session protocol is unchanged (2), and a player with an older sc3netmod.dll is refused at the join, with the file
  named. Off: SC3NETMOD_MPUNDER=0.

Optional folders (extras zips)
- extras\bridge_looks: the seven optional bridge looks, rebuilt with this release's road data. The six material looks
  also carry their crossing package, so roads, rail, avenues and boulevards pass under them. Same steps as before
  (README).
- extras\avenue_underpass_more: rebuilt with this release's road data. Same steps as before (README).
- One optional folder at a time, as before. Remove the add-on before an update (its README says why).

Checks on the shipped files
- The bridge lab city saved by 2026-12-08 (29 parallel bridges of every family) loads with this release: 16 bridge ends
  switch to the one-way decks at load, and all 1,211 road cells equal the stream's tested result. Saved and loaded
  again: 856 of 856 road pieces restored, 0 cells differ.
- A city with roads, rail, avenues and boulevards under the game's arch and long one-piece bridges (saved by the
  stream's build) loads: the crossings keep their one-piece pieces (22 cells).
- A Berlin saved with 2026-12-10 loads: 4,712 of 4,712 road pieces restored, the wide portals at both ends of its forced
  avenue tunnel.
- Roadless Paradise: a road drag across the river with 2 lit cells of 26 cost $20 (the game alone: $260).
- The saves made with this release load in the game without the mods.
- extras\bridge_looks\arch_green applied by its README: roads, avenues and boulevards under the green arch keep their
  crossing pieces at load (27 and 31 cells in two saves). The add-on and the way back by their READMEs give exactly the
  intended files.
- extras: 58 of 58 switches by the README steps (release to each look and back, look to look, release to the add-on and
  back) give exactly the intended files.
- Jotti: the two changed DLLs 0 of 13.

Known issues
- A one-piece avenue or boulevard bridge with a road or rail line under it keeps the older deck pieces, with one lane
  per direction in use.
- Under the six material looks an avenue or boulevard passes 2 levels below the deck, and the ground is cut or filled to
  fit. The suspension looks have road crossings at 2 drops, not 4. Next to a crossing, the tower of a one-piece bridge
  in those looks draws as two cut towers.
- A boulevard passes only under bridges with three deck cells in a row between columns. Under the others the drag is
  refused at the column.
- On boulevard slopes away from bridges, the third lanes of the middle row do not line up with the flat boulevard's
  lanes.
- At a rail line under a rail bridge, a rail trip may switch between the two lines at the crossing cell, as at a rail
  junction. Trains are drawn on their own line.
- A city saved before 2026-12-10 keeps the old look at the ends of its forced avenue and boulevard bridges until a road
  next to them is edited.
- A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing. On
  level ground it passes.
- When a road drag cannot be paid, the game refuses it with no message. This is the game's own behaviour.
- While the Bridge window is open in a multiplayer session, the other players' games wait for the answer. The pipe cost
  of a forced bridge over pipes is not in the Bridge window's total.
- The new text in German, French, Italian, Dutch and Swedish is a machine translation. Corrections are welcome.
- The mods' graph checkboxes (Graphs, Environment and the others) come back unticked each time the window opens.
