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
