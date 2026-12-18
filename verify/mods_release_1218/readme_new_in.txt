NEW IN 2026-12-18
Replaces sc3mods-2026-12-11. Three downloads, as in 2026-12-11: sc3mods_2026-12-18.zip (the release) and two optional
ones, sc3mods_2026-12-18_extras_1.zip and sc3mods_2026-12-18_extras_2.zip (the extras folder). Changed:
Apps\sc3resize.dll, Apps\sc3netmod.dll, Apps\sc3mp.dll, Apps\sc3mods.dll and 2 files of data in mods\netmod. Added: 4
files of tree art in mods\netmod (package tree_mix). Nothing was removed from Apps or mods, so unzipping over 2026-12-11
is fine. The other nine mod DLLs are the 2026-12-11 files.

Download: three zips
- sc3mods_2026-12-18.zip is the release. Unzip it over the game folder as before.
- sc3mods_2026-12-18_extras_1.zip holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick.
  sc3mods_2026-12-18_extras_2.zip holds arch_steel, arch_green, viaduct and the avenue add-on
  extras\avenue_underpass_more. Download the one with the folder you want, unzip it into the game folder (next to Apps
  and mods), then follow the README.txt of that folder. Nothing in them is active until you do its steps.
- Use the 2026-12-18 extras with this release, not the 2026-12-11 ones. The 2026-12-11 folders carry two data files from
  before the tree styles, and applying them would leave the tree copies without their data.

Tree styles mix (asked for on Simtropolis)
- New City Options and City Properties have a box under each Trees icon, as the building styles have. Tick two or more
  and every new tree takes one of the ticked styles. The pick follows the tree's cell, so it is the same on every PC. No
  box ticked = the game's behaviour: the picked icon's style.
- Trees that already stand keep their look. City Properties no longer re-skins every tree when you change the Trees
  icon.
- The city saves the ticked styles and the style of each tree. A city saved with mixed trees opens without the mods,
  with every tree in the city's own style. Cities saved before this release load with stock trees.
- Each style gets its own copy of the 29 tree pieces, made at install time from the game's own art. Nothing of the game
  is replaced. Package tree_mix 1.0.0 (new). Without the package the boxes do not show and trees stay stock.
- Multiplayer: City Properties sends the tree boxes to every PC, and a player whose game would plant other tree ids is
  refused at the join.
- Off: SC3NETMOD_TREEMIX=0 (stock trees), SC3RESIZE_TREEBOX=0 (no boxes).

Language button: any language folder
- The language button lists every folder under Apps\Res\Text that holds SC3StringsApp.IXF, whatever its name, and the
  game loads it on the next start. Japanese, Simplified and Traditional Chinese, Korean and Thai are recognised by the
  folder name or by the font files in the folder. The game draws them with its own double-byte fonts, so such a folder
  needs its .fon files.
- A folder with a name the game does not know is loaded too. Its label shows the folder name in brackets.
- The mods' own text falls back to English in a language they have no table for, converted to that language's code page.
- No EA language files ship with the mods. Off: SC3RESIZE_LANGANY=0.

Optional folders (extras zips)
- extras\bridge_looks: the seven optional bridge looks, rebuilt with this release's data (the tree copies' data is now
  in each look). Same steps as before (README).
- extras\avenue_underpass_more: rebuilt the same way. Same steps as before (README).
- One optional folder at a time, as before. Remove the add-on before an update (its README says why).

Checks on the shipped files
- New City with three tree boxes ticked (posted clicks on the real dialog): the generated terrain planted 209 trees, all
  in the three ticked styles (79 / 74 / 63), 0 failed. A patch planted with the tree tool mixes the same three. Saved:
  329 trees written with their style.
- That save opens in the game without the mods, every tree in the city's own style.
- A city saved by 2026-12-11 (the bridge lab) loads: 856 of 856 road pieces restored, its 29 bridges unchanged, 2,829
  trees with the game's own ids, no tree styles.
- The language button with a Japanese folder made here (not an EA pack) under a name the game does not know: listed as
  "Japanese (JapaneseTest)", loaded as language 15, the game's menu draws its Japanese strings, the mods' text falls
  back to English.
- tree_mix validated against every package installed in the release: OK, 0 errors.
- extras: 58 of 58 switches by the README steps (release to each look and back, look to look, release to the add-on and
  back) give exactly the intended files. Every look and the add-on carry the tree copies' data.
- Jotti: the four changed DLLs 0 of 12.

Known issues
- Tree style mixing was not tested in a multiplayer session with two players. The session code sends the tree boxes and
  checks them at the join, but no two-player game was run.
- The language button was tested only with a Japanese folder made here from the English one (a few strings and a font
  made from a Windows font), not with real Japanese or Chinese packs.
- Japanese and Chinese text stays the game's own bitmap text when the interface is scaled. The sharp text the mods draw
  covers single-byte languages only.
- On the Mod options page, the double-byte fonts are fixed width, so a few English labels sit wider and can touch.
- The known issues of 2026-12-11 below still apply.
