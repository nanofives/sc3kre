Replaces sc3mods-2026-12-22. Changed: `Apps\sc3resize.dll`, `Apps\sc3mp.dll` and the seven text files in `Apps\sc3lang`. Nothing was added or removed, so unzipping over any 2026-12-18, 2026-12-18b or 2026-12-22 install is fine. There is one download, `sc3mods_2026-12-22b.zip`. The `sc3mods_2026-12-18_extras_1.zip` and `sc3mods_2026-12-18_extras_2.zip` still match it: keep the ones you have, or download them from the 2026-12-18 release.

**Roads over zoned buildings work again**
- A road, avenue, boulevard, rail, highway or power line dragged over zoned buildings demolishes them and charges for it. One undo brings back the buildings and the money.
- This was added in an earlier release, but it stayed off when `sc3netmod.dll` was installed too, which is the normal install.
- Forced tunnel: buildings above the tunnel stay.
- Forced bridge with a zoned building under the span: refused with the usual message, and the building stays.
- A normal bridge too close to buildings is refused, as in the original game.
- Off: `SC3RESIZE_ROADOVER=0`.

**Water colours**
- A new button on Preferences, Mod options: Original, Deep ocean, Clear blue and River teal. Each click shows the next one, and OK applies it to the open city.
- Original is the default and leaves the game's own water as it is. No game file is changed.
- In multiplayer each player can have their own water.
- Off: `SC3RESIZE_WATERSEL=0`.

**Slow starts**
- When the game took more than about 30 seconds to load, some features turned themselves off until the next start: landmark effects, the Rewards list and the building ghost among them. They now wait up to 10 minutes.
- In multiplayer this could put a session out of sync when the hosting PC was the slow one. That known issue of 2026-12-22 is fixed. If someone joins while a game is still starting, the message says to try again in a few seconds.

**Language button**
- A language waiting for a restart is shown without the word "Language", so the longest names fit in all seven languages.

**Multiplayer**
- Everyone in a session needs this version. The join check compares the mod files, so a PC with 2026-12-22 is refused.

**Checks on the shipped files**
- Every check passed on these files: 97 for closing, a 1024 city and forced bridges, 131 for roads over buildings and slow starts, 120 for single player and a long two-player session with trees and a rejoin, 11 for water pipes, plus the water colours with one player and with two players using different ones. The water pipes part ran separately, because its city file was missing the first time.
- The forced tunnel and some river banks were tested by giving the game the exact cells, not with a mouse drag.
- With the shipped files: two players stay in step for 40 game days, and a guest with the 2026-12-22 files is refused with the files named.
- Jotti: sc3resize.dll and sc3mp.dll, 0 of 13 each.

**Not explained yet**
- A crash while loading a city and a start that got stuck, each seen once in earlier test builds. Neither happened in the final tests.

The 2026-12-22 notes follow.

---

Replaces sc3mods-2026-12-18b. Changed: `Apps\sc3netmod.dll`. Nothing was added or removed, so unzipping over any 2026-12-18 or 2026-12-18b install is fine. The other twelve mod DLLs and every data file are the 2026-12-18b files. There is one download, `sc3mods_2026-12-22.zip`. The `sc3mods_2026-12-18_extras_1.zip` and `sc3mods_2026-12-18_extras_2.zip` still match it: keep the ones you have, or download them from the 2026-12-18 release.

**Forced bridges over water pipes and subways**
- A forced bridge across two pipe lines laid side by side deleted some of the pipes next to the road. In the test, a road bridge lost 4 pipe cells. The same could happen to subway tubes.
- The pipes and tubes now stay where they were, under road, avenue and boulevard bridges. One undo puts everything back.
- Pipes already lost in a saved city don't come back on their own. Lay them again.
- Off: `SC3NETMOD_FBPIPEHOLD2=0` (the old behaviour).

**Multiplayer**
- Everyone in a session needs this version. The join check compares the mod files, so a PC with 2026-12-18b is refused.
- Mixed tree styles were tested with two players, two games on one PC: joining, planting from both sides, changing the tree boxes from both sides and rejoining. Every tree was the same on both.

**Known issue**
- If the hosting PC takes more than about 30 seconds to load the game at the start, landmark effects can turn themselves off for that run and the session can go out of sync. Start the game again before hosting if it was slow. The fix is made and comes with a later release.

**Checks on the shipped files**
- 230 of 230 checks in one run: single player with the fix off and on, a 1024 city, and two-player sessions with road, avenue and boulevard bridges over pipes, a road bridge over subway tubes, water flow under the bridge, undo from both players, and 30 game days with equal saves.
- With the shipped files: a city saved with 2026-12-18 loads with its mixed trees, two players stay in step for 38 game days, and a guest with the 2026-12-18b file is refused with the file named.
- Jotti: sc3netmod.dll, 0 of 13.

The 2026-12-18b notes follow.

---

Replaces sc3mods-2026-12-18. Changed: `Apps\sc3mods.dll` and `Apps\sc3resize.dll`. Nothing was added or removed, so unzipping over 2026-12-18 is fine. The other eleven mod DLLs and every data file are the 2026-12-18 files. There is one download, `sc3mods_2026-12-18b.zip`. Keep using the `sc3mods_2026-12-18_extras_1.zip` and `sc3mods_2026-12-18_extras_2.zip` you already have, or download them from the 2026-12-18 release: this release changes no data file in `mods\netmod`, so those extras still match it.

**Building importer: settings files are now .txt (nanofives/sc3kre#4)**
- Chromium browsers on Windows (Chrome, Edge, Vivaldi and others) do not let a web page create a file ending in `.ini`, so "Install into the game" stopped at the civic buildings with "Name is not allowed.". The importer now names its four settings files `.txt`: `bldimport_types`, `bldimport_civic`, `bldimport_landmarks` and `bldimport_rewards`. The contents are the same.
- `sc3mods.dll` (reward types) and `sc3resize.dll` (civic looks, new rewards and landmark rules) read the `.txt` name first and then the old `.ini` name. Games installed with the old importer keep working with no step on your side.
- The online building importer page is updated alongside this release. It writes the `.txt` names, so a game that installs from the new page needs this release. SC3KU users need the updated mods too: the SC3KU package carries its own copies of the mods, and until it has these two DLLs, installs made from the new page will not apply civic looks, rewards or landmark rules there.
- The game itself ignores a `.txt` in a plugin folder, so the new names change nothing else.

**Checks on the shipped files**
- A civic building installed with the `.txt` names gets its imported looks. The same building installed with the old `.ini` names gets them too.
- A city saved with 2026-12-18 loads, with its mixed tree styles restored.
- Jotti: sc3mods.dll and sc3resize.dll, 0 of 12 each.

The 2026-12-18 notes follow.

---

Replaces sc3mods-2026-12-11. Three downloads, as in 2026-12-11: `sc3mods_2026-12-18.zip` (the release) and two optional ones, `sc3mods_2026-12-18_extras_1.zip` and `sc3mods_2026-12-18_extras_2.zip` (the `extras` folder). Changed: `Apps\sc3resize.dll`, `Apps\sc3netmod.dll`, `Apps\sc3mp.dll`, `Apps\sc3mods.dll` and 2 files of data in `mods\netmod`. Added: 4 files of tree art in `mods\netmod` (package `tree_mix`). Nothing was removed from `Apps` or `mods`, so unzipping over 2026-12-11 is fine. The other nine mod DLLs are the 2026-12-11 files.

**Download: three zips**
- `sc3mods_2026-12-18.zip` is the release. Unzip it over the game folder as before.
- `sc3mods_2026-12-18_extras_1.zip` holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick. `sc3mods_2026-12-18_extras_2.zip` holds arch_steel, arch_green, viaduct and the avenue add-on `extras\avenue_underpass_more`. Download the one with the folder you want, unzip it into the game folder (next to `Apps` and `mods`), then follow the `README.txt` of that folder. Nothing in them is active until you do its steps.
- Use the 2026-12-18 extras with this release, not the 2026-12-11 ones. The 2026-12-11 folders carry two data files from before the tree styles, and applying them would leave the tree copies without their data.

**Tree styles mix (asked for on Simtropolis)**
- New City Options and City Properties have a box under each Trees icon, as the building styles have. Tick two or more and every new tree takes one of the ticked styles. The pick follows the tree's cell, so it is the same on every PC. No box ticked = the game's behaviour: the picked icon's style.
- Trees that already stand keep their look. City Properties no longer re-skins every tree when you change the Trees icon.
- The city saves the ticked styles and the style of each tree. A city saved with mixed trees opens without the mods, with every tree in the city's own style. Cities saved before this release load with stock trees.
- Each style gets its own copy of the 29 tree pieces, copied from the game's own art and included in the zip (4 files). Nothing of the game is replaced. Package `tree_mix` 1.0.0 (new). Without the package the boxes do not show and trees stay stock.
- Multiplayer: City Properties sends the tree boxes to every PC, and a player whose game would plant other tree ids is refused at the join.
- Off: `SC3NETMOD_TREEMIX=0` (stock trees), `SC3RESIZE_TREEBOX=0` (no boxes).

**Language button: any language folder**
- The language button lists every folder under `Apps\Res\Text` that holds `SC3StringsApp.IXF`, whatever its name, and the game loads it on the next start. Japanese, Simplified and Traditional Chinese, Korean and Thai are recognised by the folder name or by the font files in the folder. The game draws them with its own double-byte fonts, so such a folder needs its `.fon` files.
- A folder with a name the game does not know is loaded too. Its label shows the folder name in brackets.
- The mods' own text falls back to English in a language they have no table for, converted to that language's code page.
- No EA language files ship with the mods. Off: `SC3RESIZE_LANGANY=0`.

**Optional folders (extras zips)**
- `extras\bridge_looks`: the seven optional bridge looks, rebuilt with this release's data (the tree copies' data is now in each look). Same steps as before (README).
- `extras\avenue_underpass_more`: rebuilt the same way. Same steps as before (README).
- One optional folder at a time, as before. Remove the add-on before an update (its README says why).

**Checks on the shipped files**
- New City with three tree boxes ticked (posted clicks on the real dialog): the generated terrain planted 209 trees, all in the three ticked styles (79 / 74 / 63), 0 failed. A patch planted with the tree tool mixes the same three. Saved: 329 trees written with their style.
- That save opens in the game without the mods, every tree in the city's own style.
- A city saved by 2026-12-11 (the bridge lab) loads: 856 of 856 road pieces restored, its 29 bridges unchanged, 2,829 trees with the game's own ids, no tree styles.
- The language button with a Japanese folder made here (not an EA pack) under a name the game does not know: listed as "Japanese (JapaneseTest)", loaded as language 15, the game's menu draws its Japanese strings, the mods' text falls back to English.
- `tree_mix` validated against every package installed in the release: OK, 0 errors.
- `extras`: 58 of 58 switches by the README steps (release to each look and back, look to look, release to the add-on and back) give exactly the intended files. Every look and the add-on carry the tree copies' data.
- Jotti: the four changed DLLs 0 of 12.

**Known issues**
- Tree style mixing was not tested in a multiplayer session with two players. The session code sends the tree boxes and checks them at the join, but no two-player game was run.
- The language button was tested only with a Japanese folder made here from the English one (a few strings and a font made from a Windows font), not with real Japanese or Chinese packs.
- Japanese and Chinese text stays the game's own bitmap text when the interface is scaled. The sharp text the mods draw covers single-byte languages only.
- On the Mod options page, the double-byte fonts are fixed width, so a few English labels sit wider and can touch.
- The known issues of 2026-12-11 below still apply.

The 2026-12-11 notes follow.

---

Replaces sc3mods-2026-12-10. Three downloads now: `sc3mods_2026-12-11.zip` (the release) and two optional ones, `sc3mods_2026-12-11_extras_1.zip` and `sc3mods_2026-12-11_extras_2.zip` (the `extras` folder, which is no longer in the main zip). Changed: `Apps\sc3resize.dll`, `Apps\sc3netmod.dll` and road data in `mods\netmod` (279 files). Added: 76 files of road data in `mods\netmod`. Nothing was removed from `Apps` or `mods`, so unzipping over 2026-12-10 is fine. The other eleven mod DLLs are the 2026-12-10 files.

**Download: three zips**
- `sc3mods_2026-12-11.zip` is the release. Unzip it over the game folder as before.
- The `extras` folder is now optional and separate, in two zips because GitHub limits the size of one file: `sc3mods_2026-12-11_extras_1.zip` holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick. `sc3mods_2026-12-11_extras_2.zip` holds arch_steel, arch_green, viaduct and the avenue add-on `extras\avenue_underpass_more`. Download the one with the folder you want, unzip it into the game folder (next to `Apps` and `mods`), then follow the `README.txt` of that folder. Nothing in them is active until you do its steps.

**Roads panel**
- The X of the floating Roads window now sits inside its title bar, with the margin of the game's own dialogs.
- The floating window takes its width from its labels, so in German, French, Dutch, Swedish and Italian the Force tunnel and Force bridge boxes no longer run past its edge.

**Cost of a partly red drag**
- A drag whose preview is partly red builds only the lit cells, and the game charged the whole drag. The cost label, the funds check and the charge now cover only the cells that get built (in the test: a road across a river with 7 lit cells of 26, $70 instead of $260). Undo refunds that amount. A fully lit drag, the Bridge window total and forced bridges are unchanged. Checked in game for road, highway and rail. Subway, pipe and power line go through the same code. An avenue or boulevard row with a red cell is refused whole, as before. Off: `SC3RESIZE_PARTCOST=0`.

**Lanes on avenue and boulevard bridges**
- On a one-piece avenue or boulevard bridge each row was a two-way road under one-way markings, so each direction used one lane. Such a bridge now gets one-way deck pieces when both ends join one-way avenue or boulevard rows: cars use every lane of their direction (on an avenue bridge in the test, eastbound cars split 59% / 41% over the two lanes, before 100% in one).
- A boulevard deck has three lanes each way with the land boulevard's markings (the dashed lane divider on the outer rows) and a grass median without trees. The sloped cells on land before the bridge keep the median and its trees.
- Bridges in existing cities switch when the city loads. A bridge whose far end does not qualify, or with a road or rail line under its deck, keeps the older pieces.
- Packages `bridge_onepiece` 0.5.1, `avenue_bridge` 0.5.0, the four `bridge_deco_*` 0.2.1, and the optional looks 0.2.1. Off: `SC3NETMOD_OWDECK=0` (all of it), `SC3NETMOD_OWLOAD=0` (switch on the next road edit near the bridge instead of at load).

**Wide tunnel portal**
- The wide avenue and boulevard portal is redrawn from the game's own portal: the same sandstone grain, the walls lit by face as the game lights them, a stone ring in front of the wall with darker blocks and a keystone, and the game's light strip along the top instead of a grey ledge. Same pieces and rules as before, art only. Package `tunnel_twin` 2.2.0.

**Roads, rail, avenues and boulevards under bridges**
- They now pass under the six optional material looks, with crossing pieces in each look's colours. Each look folder in the extras zips carries its own crossing package (`bridge_mat_<look>_under`).
- A one-piece avenue bridge in the game's arch or long suspension look keeps its one-piece deck over a road, rail line, avenue or boulevard. Before, the crossing cell showed the plain deck. Package `bridge_underpass_forms` 0.1.0 (new in the release).
- A boulevard under a one-piece avenue bridge stayed a two-way road with T pieces before the deck. It now keeps its one-way lanes. Off: `SC3NETMOD_MUBVX=0`.
- A one-piece road bridge with a rail line under it went back to separate decks at every reload. Fixed. Off: `SC3NETMOD_SPBXB=0`.
- An avenue whose dragged row was red on every cell under the deck showed the panel as ready and built nothing. It builds now.

**Multiplayer**
- An Avenue or Boulevard dragged under a bridge in a session is built as in single player, with the same pieces on every PC. A drag single player refuses is refused on the player's own PC, and nothing is sent. One drag is one undo entry. The session protocol is unchanged (2), and a player with an older `sc3netmod.dll` is refused at the join, with the file named. Off: `SC3NETMOD_MPUNDER=0`.

**Optional folders (extras zips)**
- `extras\bridge_looks`: the seven optional bridge looks, rebuilt with this release's road data. The six material looks also carry their crossing package, so roads, rail, avenues and boulevards pass under them. Same steps as before (README).
- `extras\avenue_underpass_more`: rebuilt with this release's road data. Same steps as before (README).
- One optional folder at a time, as before. Remove the add-on before an update (its README says why).

**Checks on the shipped files**
- The bridge lab city saved by 2026-12-08 (29 parallel bridges of every family) loads with this release: 16 bridge ends switch to the one-way decks at load, and all 1,211 road cells equal the stream's tested result. Saved and loaded again: 856 of 856 road pieces restored, 0 cells differ.
- A city with roads, rail, avenues and boulevards under the game's arch and long one-piece bridges (saved by the stream's build) loads: the crossings keep their one-piece pieces (22 cells).
- A Berlin saved with 2026-12-10 loads: 4,712 of 4,712 road pieces restored, the wide portals at both ends of its forced avenue tunnel.
- Roadless Paradise: a road drag across the river with 2 lit cells of 26 cost $20 (the game alone: $260).
- The saves made with this release load in the game without the mods.
- `extras\bridge_looks\arch_green` applied by its README: roads, avenues and boulevards under the green arch keep their crossing pieces at load (27 and 31 cells in two saves). The add-on and the way back by their READMEs give exactly the intended files.
- `extras`: 58 of 58 switches by the README steps (release to each look and back, look to look, release to the add-on and back) give exactly the intended files.
- Jotti: the two changed DLLs 0 of 13.

**Known issues**
- A one-piece avenue or boulevard bridge with a road or rail line under it keeps the older deck pieces, with one lane per direction in use.
- Under the six material looks an avenue or boulevard passes 2 levels below the deck, and the ground is cut or filled to fit. The suspension looks have road crossings at 2 drops, not 4. Next to a crossing, the tower of a one-piece bridge in those looks draws as two cut towers.
- A boulevard passes only under bridges with three deck cells in a row between columns. Under the others the drag is refused at the column.
- On boulevard slopes away from bridges, the third lanes of the middle row do not line up with the flat boulevard's lanes.
- At a rail line under a rail bridge, a rail trip may switch between the two lines at the crossing cell, as at a rail junction. Trains are drawn on their own line.
- A city saved before 2026-12-10 keeps the old look at the ends of its forced avenue and boulevard bridges until a road next to them is edited.
- A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing. On level ground it passes.
- When a road drag cannot be paid, the game refuses it with no message. This is the game's own behaviour.
- While the Bridge window is open in a multiplayer session, the other players' games wait for the answer. The pipe cost of a forced bridge over pipes is not in the Bridge window's total.
- The new text in German, French, Italian, Dutch and Swedish is a machine translation. Corrections are welcome.
- The mods' graph checkboxes (Graphs, Environment and the others) come back unticked each time the window opens.

The 2026-12-10 notes follow.

---

Replaces sc3mods-2026-12-09. Changed: `Apps\sc3resize.dll`, `Apps\sc3netmod.dll`, `Apps\sc3undo.dll` and road data in `mods\netmod` (165 files). Added: 100 files of road data in `mods\netmod` and the optional folder `extras\avenue_underpass_more`. The optional looks in `extras\bridge_looks` were rebuilt. Nothing was removed, so unzipping over 2026-12-09 is fine. The other ten mod DLLs are the 2026-12-09 files.

**Avenue and Boulevard on bent drags**
- An Avenue or Boulevard drag that runs straight and then turns 45 degrees left plain road behind (yellow lines, grey joints, stubs past the corner) when one of its two parts was short. The avenue pieces need 4 straight cells for an avenue, 6 for a boulevard, and 4 diagonal cells. A drag with a shorter part is now laid as the nearest pure shape, all straight or all 45 degrees, and the preview shows it while you drag. The end moves at most 2 cells from the cursor (avenue) or 3 (boulevard).
- A bent avenue puts its second row on the inner side of the turn. The outer side never converted. Straight and 45 degree avenues keep the side of the point where you pressed.
- Off: `SC3RESIZE_DIAGSNAP=0` in `sc3mods.ini [env]`.

**Avenue junctions**
- Building a road across an avenue could turn a diagonal avenue far from that road back into a two-way road, and the straight avenue it meets too. Fixed: a road across the avenue now changes only the cells next to it (in the test, 145 cells away from the road changed before, 0 now), also after a save and reload and after bulldozing that road. Off: `SC3NETMOD_DAVKEEP=0`, `SC3NETMOD_DAVDEFER=0`.
- An avenue that crosses another avenue and a road in one drag gets its avenue crossing box at once, not only after a reload. Off: `SC3NETMOD_AVXTWICE=0`.
- The paved box where a diagonal avenue crosses a straight avenue no longer shows a grid of grey squares: it matches the asphalt of the roads entering it. Package `diagonal_avenue` 0.9.1 (art only).

**Avenue and boulevard bridge ends**
- An avenue or boulevard dragged with Force bridge from open ground to open ground now converts at both ends: one-way lanes on the slopes, the avenue's U-turn end, the boulevard's end cap. Before, its ends stayed a two-way road with yellow lines. Off: `SC3NETMOD_AVBSHORT=0`, `SC3NETMOD_BVBSHORT=0`, `SC3NETMOD_ABTSHORT=0`.
- On a one-piece boulevard deck the two median lines sat almost together in the middle, so each direction's third lane was about twice as wide as on land. They now sit where the land boulevard has them. Packages `bridge_onepiece` 0.4.0 and `avenue_bridge` 0.4.1, and the middle-row art of the decorated bridges and of the optional looks.
- A city saved before keeps its short bridge ends as they were until a road next to them is edited.

**Undo**
- Undo of a forced bridge left thin slivers of the ramps and railings on the ground until a zoom or a rotation. They were trees that kept a picture of the raised ground. Undo now redraws them once the ground is back. Off: `SC3UNDO_TERRAINBATCH=0`.

**Avenue and boulevard tunnels**
- Two or three road tunnels side by side at the same height (an Avenue or Boulevard tunnel, forced or the game's own) now show one wide portal across all rows: a stone headwall with one wide arch, the lane lines and the median running in, stepped walls on the outer sides. Both axes, all 4 views. A single tunnel keeps the game's portal.
- Saves keep the game's portal pieces, so a city still opens without the mods. Bulldozing a portal of the new look removes the tunnel's other end, as for the game's portal (off: `SC3NETMOD_TWTRM=0`).
- Package `tunnel_twin` 2.0.0 (new in the release). Off: `SC3NETMOD_TWT=0` (all of it), `SC3NETMOD_TWTWIDE=0` (separate portals with shared piers instead of the wide one).

**Roads and rail under bridges**
- A rail line now passes under a rail bridge, along both axes, with trains on both levels. Before, it stopped at the deck with a dead-end shed on each side. A rail drag across a rail bridge column is refused with the reason. Off: `SC3NETMOD_UBRSAME=0`.
- Roads and rail pass under the game's arch and long suspension bridges, which the Bridge window offers since 2026-12-09. A valley under an arch is filled 2 levels.
- The bridge columns next to a road crossing are cut at the ground. Before, a forced land bridge's columns reached into the ground and were drawn over the road in front of them. Off: `SC3NETMOD_UBTRIM=0`.
- Package `bridge_underpass` 0.5.0.

**Avenues and boulevards under bridges**
- An avenue or boulevard dragged under a bridge keeps its one-way lanes and its markings through the crossing and on both sides. Before, it became a two-way road there. Under the decorated bridges, the lamp-lined viaduct, the one-piece avenue bridges and the game's arch and long suspension bridges. Two separate roads side by side under a bridge join into an avenue the same way.
- The Roads panel checks every row before it builds: if one row cannot pass (a bridge column on it, for example), nothing is built and the Engineer's Report gives the reason. A boulevard needs three deck cells in a row between columns, which the game's arch and long suspension bridges have.
- Under the decorated looks and the lamp-lined viaduct the ground is cut or filled so an avenue or boulevard passes 2 or 3 levels below the deck. The optional add-on `extras\avenue_underpass_more` adds the pieces for 0 and 1 level (358 MB unpacked). Its README has the steps.
- Package `avenue_underpass` (new). Off: `SC3NETMOD_AVUNDER=0` and `SC3RESIZE_AVUNDER=0`.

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


