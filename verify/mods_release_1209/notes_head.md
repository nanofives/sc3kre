Replaces sc3mods-2026-12-08b. Changed: `Apps\sc3resize.dll`, `Apps\sc3netmod.dll`, `Apps\sc3mp.dll`, `Apps\sc3undo.dll`, the seven `Apps\sc3lang` text files and road data in `mods\netmod` (95 files). Added: `mods\netmod\bridgeprice.ini`, 16 pictures in `mods\netmod\bridgepick` and 43 files of road data in `mods\netmod`. The optional looks in `extras\bridge_looks` were rebuilt. Nothing was removed, so unzipping over 2026-12-08b is fine. The other nine mod DLLs are the 2026-12-08b files.

**Roads panel in the bottom bar**
- The Roads panel now sits inside the bottom bar, left of the news ticker, at the bar's own height and scale: no title, no X, it does not move. It fits there at interface scale Auto on any 16:9 window (English and Spanish) and on wider windows at x1, 125% or 150%. In German it is 8 pixels too wide at Auto 16:9 and floats.
- When the window is too narrow it is a floating window with a taller title bar to drag it by and an X to close it. Where you drag it is kept, also after a restart. TAB, or picking a tool again, shows it again after the X.
- The Rail tool's panel now has the same scale as the Road tool's (it stayed small before).
- Force tunnel and Force bridge untick after each build that went through, so the next drag is a normal one. A refused or declined build keeps them ticked. An avenue or boulevard unticks once, after its last row.
- Off: `SC3RESIZE_ROADPANEL_EMBED=0` (the panel docked at the bottom left as a small window), `SC3RESIZE_ROADPANEL_DOCK=0` (always floating), `SC3RESIZE_ROADPANEL_UNTICK=0` (the boxes stay ticked), all in `sc3mods.ini [env]`. The whole panel: "Activar mods" page, or `sc3resize.ini [roads] widthmenu=0`.

**Building panel**
- The same spot in the bar now shows options for the building you are placing, so nothing needs a key any more: "Rotate N°" (the rotation the next placement gets, same as TAB), one box per look of a civic or reward building (or "<" and ">" with the look's name when there are more than 4), "Looks" (the look list window, same as Shift + the civic button) and "Details" (the placement hint and the land value halo, same as holding Shift, and it stays on until you untick it).
- Landmarks and other single-look buildings get Rotate and Details. The Mover gets Rotate. Airport and seaport zones get Details.
- Off: "Building panel in the bar" ("Panel de edificio en la barra") on the "Activar mods" page, or `sc3resize.ini [toolpanel] on=0`.

**Force tunnel**
- Fixed: in 2026-12-08b Force tunnel could switch itself off for the whole session at start-up (the box greyed with the "turned off" reason), on any map. It depended on which of two mods started first, so it happened on some starts and not others. This was the "always an error" in Berlin, the trees were never the cause. Forced tunnels now build over ground covered in trees too, and the trees on the moved ground are cleared, as the game's own tunnels do.
- Fixed: after a forced avenue or boulevard tunnel, the tunnel cells kept the drag's highlight colour until the city was loaded again. Off: `SC3RESIZE_TUNHL=0`.

**Bridge type window**
- When a road bridge span fits two or more bridge types, the game's question is replaced by a "Bridge" window: every type that fits with its price, a picture of the selected one, Yes and No. The type the game would pick is ticked when the window opens, so Yes with no change builds what the game builds today. An avenue or boulevard asks once for every row. One type only (rail, or a short span with nothing else installed): the game's own question.
- Bridges with more structure cost more. Each type costs the game's price per water cell times a factor measured from its art: 1.00 for the girder bridge and the low viaduct, up to 2.75 for the suspension bridges. The factors are in `mods\netmod\bridgeprice.ini`.
- The window shows what is taken from the treasury: the bridge, the rest of the drag and the total ("Bridge $2,750 + road $180 = $2,930"). The game's own question shows the same parts.
- The window no longer slows the city behind it (it redrew at 2 to 6 frames per second on some PCs).
- Off: "Bridges: choose the type" and "Bridges: price by structure" on the "Activar mods" page (`SC3NETMOD_BRIDGEPICK=0`, `SC3NETMOD_BRIDGEPRICE=0`). The total line: `SC3NETMOD_BPTOTAL=0`. The faster drawing: `SC3RESIZE_BPFPS=0`.

**Roads and rail under bridges**
- A road or rail line now passes under every bridge look the release builds: the stone bridges with obelisks, statues and gate towers, the lamp-lined viaduct, the game's plain and suspension decks, the low viaduct, rail viaducts, and the one-piece avenue and boulevard decks, along both directions.
- Ends of the bridge 2 or 3 levels apart, or a valley under it, now work: the ground at the crossing is cut or filled to the right height and the cells beside the bridge become slopes.
- The Rail tool can drag a line under a road bridge.
- What still cannot pass is refused before anything is built, with the reason in the Engineer's Report: a bridge column on the drag, ground more than 2 levels away from what the art covers, and a look with no crossing art (the game's own arch and long suspension when the decorated looks are removed, and the six optional material looks).
- Package `bridge_underpass` 0.4.0 (544 crossing pieces, was 44).
- Off: `SC3NETMOD_FBUNDER2=0` (back to the 2026-12-08b rules), `SC3NETMOD_UBRAIL=0` (the Rail tool part).

**Force bridge over water pipes**
- A forced bridge whose approach ramps sit on water pipes or subway lines now builds. The pipes stay where they are and keep supplying water: each one is laid again at the new ground height. It costs the pipe tool's price for those cells ($5 per pipe cell, $150 per subway cell). On Europolis 1024, 6 of the 7 sites that were refused build now.
- Still refused: a protected pipe, more than 128 such cells, or not enough money for them.
- Off: `SC3NETMOD_FBPIPEMOVE=0`.

**Road drag preview**
- When a drag over water is red, the line under the cost label now names the rule: an end on water ("a bridge needs land at both ends"), fewer than 4 land cells before or after the water (with the counts, and "(Force bridge can build it)" when it can), a cell sloped across the drag, or a building in the way. A single road whose drag is partly red says "The red cells are not built" and why. Before, it named the terrain of the first red cell ("water", "road rule"), which read like a different problem.
- Off: `SC3RESIZE_WPREVIEW=0`.

**Highway fork junctions**
- The small highway T junctions that the shipped Berlin, Frankfurt and Moscow cities hold as "Highway Construction" hazard cells (10 of them, among them the one in Berlin at cells 215,89 and 215,90) are now drawn complete and carry traffic: in one year of Berlin, 0 trips used those cells before and 257 after. The save keeps the game's own cells, so the city opens without the mods as before.
- Package `highway_fork` 1.0.0. Off: `SC3NETMOD_HWFORK=0`.

**Multiplayer**
- Force tunnel and Force bridge (on land and across water) now work in a session: the drag is replayed on every PC. The Bridge window opens on the PC of the player who dragged, and the pick and its price are the same for everybody.
- Ctrl+Z on an avenue or boulevard undoes the whole drag, every row, on every PC.
- The session protocol changed: every player needs this release. A player on 2026-12-08b is told so at the join.

**Garbage graph**
- Fixed: the "Recycled" line showed the garbage that waste-to-energy plants burnt. It now shows the recycled garbage. The burnt garbage has its own new line, "Burnt for power". A saved graph history from before moves its old "Recycled" history to the new line.
- Off: `SC3RESIZE_GRAPHNEW=0` (all the mods' graph lines).

**Checks on the shipped files**
- Main menu: both added buttons animate, labels sharp at x1.5.
- Berlin, saved with 2026-12-08b: loads, and the highway junction at cells 215,89 and 215,90 is drawn complete. Roads panel in the bar at 1600x900 (interface scale Auto), floating at 1200x900, TAB switches the width. A forced tunnel through the trees: asked $7,370, charged $7,370, and Force tunnel unticked after it. Building panel on a police station: a look picked, Rotate, the Looks window.
- Berlin again (a second start): another forced tunnel through trees, then 10 minutes at the fastest speed (2067 to 2077), saved, loaded again with the game's own Load. No crash.
- Roadless Paradise: an avenue across 9 water cells opened the Bridge window with 4 types, and the total it showed ($2,500) is what was taken. A forced bridge over land: $1,760 shown and taken. A road dragged under its gate-tower deck passes as one road.
- Europolis 1024: a forced bridge over two water pipe lines built, $1,188 shown plus $30 for the 6 pipe cells taken, and the pipes laid again.
- Madrid: in the garbage graph, "Recycled" and "Burnt for power" equal the game's own figures for 4 months.
- An optional look (green arch) applied from the zip by the steps in its README: the Bridge window offers it with its picture, and it builds. The way back by the same steps brings the statues bridge back.
- Saves made with this release (the soaked Berlin, the town with the new bridges) load in the game without the mods.
- Jotti: the four changed DLLs 0 of 13 (sc3resize.dll 0 of 12).

**Known issues**
- A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing. On level ground it passes.
- A single road whose preview is partly red is charged for the whole drag, not only the cells built. The cost label shows that same amount.
- When a road drag cannot be paid, the game refuses it with no message. This is the game's own behaviour.
- Forced bridges over water pipes were not tried in a multiplayer session. An avenue or boulevard across a low bank, and a road cut under a bridge, are still refused over pipes.
- While the Bridge window is open in a multiplayer session, the other players' games wait for the answer.
- The pipe cost of a forced bridge over pipes is not in the Bridge window's total.
- The new text in German, French, Italian, Dutch and Swedish is a machine translation. Corrections are welcome.
- The mods' graph checkboxes (Graphs, Environment and the others) come back unticked each time the window opens.

The 2026-12-08b notes follow.

---

