sc3mods 2026-12-11, optional bridge looks

The optional folders come in two downloads (GitHub limits the size of one file):
  sc3mods_2026-12-11_extras_1.zip   long_grey, long_green, susp_concrete, susp_redbrick
  sc3mods_2026-12-11_extras_2.zip   arch_steel, arch_green, viaduct, and extras\avenue_underpass_more
Download the one that holds the folder you want and unzip it into the game folder. Both unzip into the same
extras folder.

The release builds every new road bridge with a decorated look, chosen by the length of water it crosses:
  1 to 5 cells     stone bridge with obelisks
  6 to 9 cells     memorial bridge with statues
  10 to 17 cells   stone bridge with gate towers
  18 and more      lamp-lined viaduct

Each folder here replaces one of them (price, pick rule and traffic stay the game's own):
  long_grey        long suspension bridge in grey steel           replaces the lamp-lined viaduct (18 and more)
  long_green       long suspension bridge in green painted steel  replaces the lamp-lined viaduct (18 and more)
  susp_concrete    suspension bridge with concrete towers         replaces the gate tower bridge (10 to 17)
  susp_redbrick    suspension bridge with red brick towers        replaces the gate tower bridge (10 to 17)
  arch_steel       arch bridge in grey painted steel              replaces the statues bridge (6 to 9)
  arch_green       arch bridge in green painted iron              replaces the statues bridge (6 to 9)
  viaduct          low viaduct on concrete piers                  replaces all four, every length

Only one optional folder at a time: one of these looks, or extras\avenue_underpass_more.

To use one
1. Close the game.
2. In the game folder (the one that holds Apps, mods and this extras folder) delete these files:
     mods\netmod\overlay\Apps\Res\Sprites\4E3D*_netpack.DAT     (every file with that name pattern)
     mods\netmod\tables\bridge_*.txt                             (every file with that name pattern)
     mods\netmod\tables\avenue_underpass_more.txt                (only there if you added that optional folder)
     mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt
3. Copy the mods folder from extras\bridge_looks\<look> into the game folder. Replace the files when asked.

To switch to another look, do steps 1 to 3 with the other folder.
To go back to the decorated bridges, do steps 1 and 2, then unzip the mods folder of sc3mods_2026-12-11.zip again.
To switch between a look and extras\avenue_underpass_more, go back to the decorated bridges first.

Back to the game's own bridge looks (no folder needed): close the game and delete
     mods\netmod\tables\bridge_deco_lamps.txt
     mods\netmod\tables\bridge_deco_towers.txt
     mods\netmod\tables\bridge_deco_statues.txt
     mods\netmod\tables\bridge_deco_obelisks.txt
     mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt
Bridges side by side still draw as one deck unless "Parallel bridges as one" is off on the "Activar mods" page.

Good to know
- The Bridge window lists the look with its own picture and price when a span fits it.
- A road, rail line, avenue or boulevard passes under the six material looks: each of those folders carries its own
  crossing pieces. An avenue or boulevard there passes 2 levels below the deck, and the ground is cut or filled to fit.
  Roads and rail pass under the low viaduct.
- New bridges get the look. A bridge built with a look that is no longer installed shows the game's own look the next
  time its city loads.
- In a multiplayer session every player needs the same look: the session's mod check names the file that differs.
- Unzipping a newer sc3mods release, or running the LAN updater (sc3_update.ps1), puts the release's own bridge files
  back. Do steps 1 to 3 again after every update, before you start the game.
