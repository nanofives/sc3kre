sc3mods 2026-12-11, optional: avenues and boulevards closer under the decorated bridges (avenue_underpass_more)

Without this folder, an avenue or boulevard dragged under a decorated bridge or the lamp-lined viaduct passes 2 or 3
levels below the deck, and the ground there is cut or filled to fit. This folder adds the pieces for 0 and 1 level, so
that ground stays as it is. It is about 450 MB unpacked and comes in sc3mods_2026-12-11_extras_2.zip.

Only one optional folder at a time: this one, or one of the looks in extras\bridge_looks.

To use it
1. Close the game.
2. In the game folder (the one that holds Apps, mods and this extras folder) delete these files:
     mods\netmod\overlay\Apps\Res\Sprites\4E3D*_netpack.DAT     (every file with that name pattern)
     mods\netmod\tables\bridge_*.txt                             (every file with that name pattern)
     mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt
3. Copy the mods folder from extras\avenue_underpass_more into the game folder. Replace the files when asked.

To remove it, do steps 1 and 2, also delete mods\netmod\tables\avenue_underpass_more.txt, then unzip the mods folder of
sc3mods_2026-12-11.zip again. An avenue already built closer under a deck then shows the bridge deck on its crossing
cells the next time the city loads, as in the game without the mods.

In a multiplayer session every player needs it, or nobody: the session's mod check names the file that differs.

Before you unzip a newer sc3mods release or run the LAN updater (sc3_update.ps1), remove this folder with the steps
above: some of its files have names the release does not use, so an update alone leaves them behind. Add it again after
the update if the new release still ships it.
