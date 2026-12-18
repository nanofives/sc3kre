**Download: three zips**
- `sc3mods_2026-12-18.zip` is the release. Unzip it over the game folder as before.
- `sc3mods_2026-12-18_extras_1.zip` holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick. `sc3mods_2026-12-18_extras_2.zip` holds arch_steel, arch_green, viaduct and the avenue add-on `extras\avenue_underpass_more`. Download the one with the folder you want, unzip it into the game folder (next to `Apps` and `mods`), then follow the `README.txt` of that folder. Nothing in them is active until you do its steps.
- Use the 2026-12-18 extras with this release, not the 2026-12-11 ones. The 2026-12-11 folders carry two data files from before the tree styles, and applying them would leave the tree copies without their data.

**Tree styles mix (asked for on Simtropolis)**
- New City Options and City Properties have a box under each Trees icon, as the building styles have. Tick two or more and every new tree takes one of the ticked styles. The pick follows the tree's cell, so it is the same on every PC. No box ticked = the game's behaviour: the picked icon's style.
- Trees that already stand keep their look. City Properties no longer re-skins every tree when you change the Trees icon.
- The city saves the ticked styles and the style of each tree. A city saved with mixed trees opens without the mods, with every tree in the city's own style. Cities saved before this release load with stock trees.
- Each style gets its own copy of the 29 tree pieces, made at install time from the game's own art. Nothing of the game is replaced. Package `tree_mix` 1.0.0 (new). Without the package the boxes do not show and trees stay stock.
- Multiplayer: City Properties sends the tree boxes to every PC, and a player whose game would plant other tree ids is refused at the join.
- Off: `SC3NETMOD_TREEMIX=0` (stock trees), `SC3RESIZE_TREEBOX=0` (no boxes).

**Language button: any language folder**
- The language button lists every folder under `Apps\Res\Text` that holds `SC3StringsApp.IXF`, whatever its name, and the game loads it on the next start. Japanese, Simplified and Traditional Chinese, Korean and Thai are recognised by the folder name or by the font files in the folder. The game draws them with its own double-byte fonts, so such a folder needs its `.fon` files.
- A folder with a name the game does not know is loaded too. Its label shows the folder name in brackets.
- The mods' own text falls back to English in a language they have no table for, converted to that language's code page.
- No EA language files ship with the mods. Off: `SC3RESIZE_LANGANY=0`.
