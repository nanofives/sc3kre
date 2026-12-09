Replaces sc3mods-2026-12-08. Changed: `Apps\sc3resize.dll`. Nothing was added or removed, so unzipping over 2026-12-08 is fine. Every other file is the 2026-12-08 file.

**Main menu labels over other windows**
- With the main menu scaled (a window bigger than 800x600), the sharp menu labels were drawn on top of New City Options and of the other windows the main menu opens (Load City, Starter Town, Play Scenario, Real City Terrain, the Exit box). The labels now follow the game's own window order: a label is drawn sharp only while no window covers it, and a window that covers part of the menu (Multiplayer) leaves the labels outside it sharp.
- If you turned off "Sharp menu text" ("Textos del menú nítidos") on the "Activar mods" page because of this, you can turn it back on.

**Checks on the shipped files**
- Main menu at x1.5 (Spanish) and at 1829x1141 (English, interface scale Auto): New City Options, Load City, Preferences, Styles, Multiplayer and the Exit box open and close with no label drawn over them, the labels are sharp again at the menu, and the hover highlight works.
- New City at Huge 512 starts a 512 city, which ran 2 game years at the fastest speed. A city saved with 2026-12-08 loads and runs.
- Jotti: the new sc3resize.dll 0 of 13.

The 2026-12-08 notes follow.

---

Replaces 2026-12-06 (a 2026-12-06b build was prepared but never published, everything in it is here). Changed: `Apps\sc3resize.dll`, `Apps\sc3bigcity.dll`, `Apps\sc3netmod.dll`, `Apps\sc3mp.dll`, `Apps\sc3mods.dll`, the seven `Apps\sc3lang` text files, `sc3mods_patch.ps1` and road data in `mods\netmod` (114 files). Added: `Apps\menubtn_mp.bmp`, `Apps\menubtn_styles.bmp`, `mods\styles\brick_lane.ini`, `mods\styles\brick_lane.bmp` and 32 files in `mods\netmod`. Nothing was removed, so unzipping over 2026-12-06 is fine. The other eight mod DLLs are the 2026-12-06 files.

**Road panel**
- Picking the Road tool opens a small "Roads" panel: Road, Avenue or Boulevard (3 wide), and two boxes, Force tunnel and Force bridge. TAB switches Road, Avenue and Boulevard while the Road tool is picked (Shift+TAB goes back), and the panel follows. TAB while you place a building still turns the building.
- With Avenue or Boulevard one drag lays 2 or 3 rows, centred on the drag. The cost label covers every row. A boulevard keeps the dragged row in the middle. An avenue's middle line is the cell edge nearest to where you pressed.
- The Rail tool shows the same panel with only the two boxes.
- Off: "Activar mods" page, or `sc3resize.ini [roads] widthmenu=0`.

**Force tunnel**
- With Force tunnel ticked (or F9), a road or rail drag builds a tunnel between its two ends where the game would not, and moves the ground the tunnel needs. It picks the portal height that moves the fewest terrain points: on flat land that is a ridge over the tunnel or a cut at the portals. The game asks once, with the price, and charges it.
- Where it cannot, the Engineer's Report says why (a building or another network where the ground would have to move, a tunnel already on that line, a drag shorter than 5 cells) and nothing is built.
- An avenue or boulevard plans every row first. If one row cannot be built, no row is built and nothing is charged.
- Highways are not forced.

**Force bridge**
- With Force bridge ticked, a road or rail drag builds a bridge over land, with the game's own bridges, cost question and pieces. The deck sits 2 levels below the lower end.
- Refused before anything changes: ground under the span higher than both ends, a building or network under the span, a bridge column that would stand on a network, water pipes or a subway under one of the approaches (the game would have to dig them up). The Engineer's Report gives the reason.
- Across water too, where the game itself offers no bridge (a sloped bank, or fewer than 4 land cells before or after the water): a straight road or rail drag that starts and ends on land becomes a bridge with its deck at the water surface. An avenue or boulevard first levels the ground at its approach ends so every row builds. Off: `SC3NETMOD_FBWATER=0` in `sc3mods.ini [env]`.
- Still refused over water: a drag that starts or ends on a water cell, a building or network on the water cells, ground in the span more than 2 levels above the deck. The Engineer's Report gives the reason.
- An avenue or boulevard asks once for all its rows.
- Force bridge does nothing in a multiplayer session (the box is greyed there): forced bridges, on land or across water, are not sent to the other players.

**Roads under bridges**
- A road dragged across a rail bridge deck, a rail line across a road bridge, and a road across a road bridge now pass under the deck as one continuous network. Drags across a bridge column are refused.
- Trips on a road under a road bridge stay on their level (no turn between the deck and the road under it).
- Bulldozing the bridge removes the crossing too: the road under it is cut there.

**One-piece bridges**
- Two or three road bridges side by side (an avenue or a boulevard across water, or with Force bridge) are now drawn as one bridge: one deck with no railings or gap in the middle, towers, arch and cables across the full width, ramps included. All four bridge kinds, both directions, every view and zoom.
- The lane lines run on from the land: an avenue keeps its white dashed lines from the road over the slope, the ramp and the deck, with no yellow line and no sidewalk at the joint. A boulevard's middle row shows its two-line median on the deck.
- Two or three rail bridges side by side with the same ends are drawn as one deck too (rails and ballast across, girders on the outer edges only).
- Highway bridges already draw as one structure in the game, so nothing changed there.
- Older cities: pairs already built convert when the city loads. Saves keep the game's own pieces, so a city still opens without the mods.
- Off: "Parallel bridges as one" ("Puentes paralelos en uno") on the "Activar mods" page: the bridges go back to separate decks.

**Decorated bridges (installed)**
- The game picks a bridge by the length of water it crosses. Each length now has its own look, made from the game's own art:
  - 1 to 5 cells: stone bridge with obelisks (stone railings, street lamps, a pair of obelisks at both ends)
  - 6 to 9 cells: memorial bridge with statues (bronze statues on white plinths over every pier, street lamps between)
  - 10 to 17 cells: stone bridge with gate towers (brick piers, stone railings, street lamps, clock towers at both ends)
  - 18 cells and more: lamp-lined viaduct (concrete piers, a light pole on both railings every third cell)
- Price, pick rule and traffic are the game's own. Bridges built before keep their look.

**Optional bridge looks (in the zip, not active)**
- Seven more looks in `extras\bridge_looks`: long suspension bridge in grey steel or green painted steel, suspension bridge with concrete or red brick towers, arch bridge in grey painted steel or green painted iron, and a low viaduct on concrete piers for every bridge length. Each one replaces the decorated look of its length (the viaduct replaces all four). One optional look at a time.
- To use one: close the game, delete `mods\netmod\overlay\Apps\Res\Sprites\4E3D00*_netpack.DAT`, `mods\netmod\tables\bridge_*.txt` and `mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt`, then copy the mods folder from `extras\bridge_looks\<look>` into the game folder. `extras\bridge_looks\README.txt` has the steps. To go back to the decorated bridges, delete the same files and unzip the mods folder of this release again.
- Back to the game's own bridge looks: delete `mods\netmod\tables\bridge_deco_lamps.txt`, `bridge_deco_towers.txt`, `bridge_deco_statues.txt`, `bridge_deco_obelisks.txt` and `mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt`. Bridges side by side still draw as one deck unless "Parallel bridges as one" is off.
- A bridge built with a look that is no longer installed shows the game's own look the next time its city loads. In a multiplayer session every player needs the same look.
- Unzipping a newer release, or the LAN updater, puts the release's own bridge files back: apply the look again after every update, before you start the game. There is no in-game switch for the bridge looks yet.

**Building styles**
- New City and City Properties have one box per style, any combination, saved per city.
- New "Styles" window, from the main menu or in a city: lists the styles, which ones new cities start with, and an editor to make your own style from any buildings (filters by zone, origin, class and size). Your styles are files in `mods\styles`. A multiplayer guest needs the host's styles.
- New style: Brick Lane, 9 brick buildings (6 homes, 3 shops), ticked by default. The style and its buildings have names in all 7 languages.

**Main menu**
- Two new buttons in the empty top corners: Styles and Multiplayer, animated like the game's own, with a MAXIS stamp in the stock style. Off: the box "Botones Multijugador y Estilos en el menu" on the "Activar mods" page, or `sc3resize.ini [interface] menu_buttons=0`.
- When the menu is scaled (a window bigger than 800x600), the button labels are drawn sharp with the game's own font at the final size, instead of a stretched 800x600 picture. Off: "Sharp menu text" ("Textos del menú nítidos") on the "Activar mods" page.
- The "Activar mods" page now has two pages.

**Placement hints**
- Water pumps, desalination plants and water towers show before you click whether they will work there: next to fresh water, 2 cells away (20%), dry, salt water (needs a desalination plant), and how much pollution takes off.
- A Rail-to-Subway station shows whether it is an interchange: yes (train and subway lead to other stations), valid but unused, or no (it does not touch the track or the subway). The query window of a placed one has the same line.

**Avenues and boulevards at parallel bridges**
- An avenue that ends at two parallel road bridges stays one-way on both banks, and each bridge carries one direction. A boulevard at three parallel bridges does the same, the middle bridge stays two-way. This works for forced bridges and for the game's bridges over water.
- In an older city a bank converts when you drag a road there again.

**Other packages**
- Another package can add its own DLLs without replacing `sc3mods.dll`: a file `Apps\sc3mods.d\<package>.ini` with a [load] section, one DLL per line. They load after ours. Each package gets a box under "Otros paquetes" on the "Activar mods" page. Details for authors: `re/analysis/LOADER_CONTRACT.md` in the repository.

**Multiplayer**
- The session's mod check now compares the road packages too (every table in `mods\netmod\tables`). A player without the host's bridge packages is told which one at the join, instead of the cities drifting apart. Both players also need the same optional bridge look.

**Languages**
- The mods' German, French, Italian, Dutch and Swedish text was reviewed line by line against the game's own words in each language.

**Fixes**
- New City size option: on a PC that had been on for more than 24.9 days (Windows Fast Startup keeps that count over a shut down, only Restart resets it), the Huge 512 size and the size slider did not appear. Fixed.

**Checks on the shipped files**
- Main menu: both new buttons animate (an 8-step loop, like the stock ones) and open their windows. Labels sharp at x1.5. The Styles window lists Brick Lane. New City with Huge 512 and Brick Lane ticked starts a 512 city.
- Berlin and Europolis 1024: 10 minutes at the fastest speed each (Berlin 2067 to 2075, Europolis 1024 2100 to 2105), saved, loaded again with the game's own Load, still running. No crash.
- Road panel: TAB cycles Road, Avenue and Boulevard. Avenues dragged across water became one-piece bridges with the statues (arch) and obelisk (plain) looks, one question for both rows. Force bridge on land gave the gate tower and obelisk looks. Force tunnel on flat land: one question, built and charged.
- Force bridge across water where the game offers no bridge: an avenue (2 of 2 rows, one deck), a road and a rail line built. Undo and redo of one, then a save and a reload: the same 171 cells. The save loads in the game without the mods.
- An optional look copied from the zip's extras folder with the steps above: new bridges of its length use it, the game loads. The way back to the decorated bridges by the same steps. The way back to the stock looks: new bridges use the game's own pieces, decorated bridges load with the game's own look.
- The mods pages in Spanish and English. A city saved with 2026-12-06 loads. Berlin and a town with the new bridges and a forced tunnel, saved with this release, load in the game without the mods.
- Jotti: the five changed DLLs 0 of 13.

**Known issues**
- On a one-piece avenue bridge cars use one of the two painted lanes of their direction, the one on the curb side.
- A road under a stone deck (the gate tower bridge) stops at the deck on both sides. Under the other bridges it passes.
- A road under a bridge whose ends differ by 2 levels or more gets no crossing piece: the road stops at the deck on both sides.
- The game refuses a rail line right next to a rail bridge at most places, so rail pairs over water are hard to get. Two rows over level ground, built before anything reshapes the banks, work.
- A forced avenue or boulevard on land with the decorated or optional looks can be refused for its second row, because the first row's earthworks raise the ground the rows share. Over water, where the game itself offers a bridge, both rows build.
- On Europolis 1024 most forced bridges are refused: the map has a water pipe line every 10 to 12 cells, and the game does not reshape the ground over a pipe at a bridge approach.
- In a multiplayer session, Ctrl+Z on an avenue or boulevard drag undoes one row.
- In the mods' garbage graph (Graphs, the garbage page), the "Recycled" line shows the garbage that waste-to-energy plants turned into power, not the garbage that was recycled.
