"""Replace the 'Optional bridge looks' section of NOTES.md with the extras-in-the-zip version (owner 2026-12-08)."""
p = "verify/mods_release_1208/NOTES.md"
s = open(p, encoding="utf-8", newline="").read()
a = s.index("**Optional bridge looks")
b = s.index("**Building styles**")
BS = "\\"
new = """**Optional bridge looks (in the zip, not active)**
- Seven more looks in `extras{b}bridge_looks`: long suspension bridge in grey steel or green painted steel, suspension bridge with concrete or red brick towers, arch bridge in grey painted steel or green painted iron, and a low viaduct on concrete piers for every bridge length. Each one replaces the decorated look of its length (the viaduct replaces all four). One optional look at a time.
- To use one: close the game, delete `mods{b}netmod{b}overlay{b}Apps{b}Res{b}Sprites{b}4E3D00*_netpack.DAT`, `mods{b}netmod{b}tables{b}bridge_*.txt` and `mods{b}netmod{b}overlay{b}Apps{b}Res{b}TilingRules{b}ROAD_GRND_Bridges.txt`, then copy the mods folder from `extras{b}bridge_looks{b}<look>` into the game folder. `extras{b}bridge_looks{b}README.txt` has the steps. To go back to the decorated bridges, delete the same files and unzip the mods folder of this release again.
- Back to the game's own bridge looks: delete `mods{b}netmod{b}tables{b}bridge_deco_lamps.txt`, `bridge_deco_towers.txt`, `bridge_deco_statues.txt`, `bridge_deco_obelisks.txt` and `mods{b}netmod{b}overlay{b}Apps{b}Res{b}TilingRules{b}ROAD_GRND_Bridges.txt`. Bridges side by side still draw as one deck unless "Parallel bridges as one" is off.
- A bridge built with a look that is no longer installed shows the game's own look the next time its city loads. In a multiplayer session every player needs the same look.
- Unzipping a newer release, or the LAN updater, puts the release's own bridge files back: apply the look again after every update, before you start the game. There is no in-game switch for the bridge looks yet.

""".replace("{b}", BS)
s = s[:a] + new + s[b:]
open(p, "w", encoding="utf-8", newline="").write(s)
print("ok", [hex(ord(c)) for c in s if ord(c) < 32 and c != "\n"])
