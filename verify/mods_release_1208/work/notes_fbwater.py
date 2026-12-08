"""NOTES.md for the 12-08 rebuild with lowbank (FBWATER): Force bridge over water, multiplayer, checks, known issues."""
p = "verify/mods_release_1208/NOTES.md"
s = open(p, encoding="utf-8", newline="").read()


def rep(a, b):
    global s
    assert a in s, a[:60]
    s = s.replace(a, b)


rep("- An avenue or boulevard asks once for all its rows.\n\n**Roads under bridges**",
    "- Across water too, where the game itself offers no bridge (a sloped bank, or fewer than 4 land cells before or after "
    "the water): a straight road or rail drag that starts and ends on land becomes a bridge with its deck at the water "
    "surface. An avenue or boulevard first levels the ground at its approach ends so every row builds. Off: "
    "`SC3NETMOD_FBWATER=0` in `sc3mods.ini [env]`.\n"
    "- Still refused over water: a drag that starts or ends on a water cell, a building or network on the water cells, "
    "ground in the span more than 2 levels above the deck. The Engineer's Report gives the reason.\n"
    "- An avenue or boulevard asks once for all its rows.\n"
    "- Force bridge does nothing in a multiplayer session (the box is greyed there): forced bridges, on land or across "
    "water, are not sent to the other players.\n\n**Roads under bridges**")

rep("- Road panel: TAB cycles Road, Avenue and Boulevard. Avenues dragged across water became one-piece bridges with the "
    "statues (arch) and obelisk (plain) looks, one question for both rows. Force bridge on land gave the gate tower and "
    "obelisk looks. Force tunnel on flat land: one question, built and charged.",
    "- Road panel: TAB cycles Road, Avenue and Boulevard. Avenues dragged across water became one-piece bridges with the "
    "statues (arch) and obelisk (plain) looks, one question for both rows. Force bridge on land gave the gate tower and "
    "obelisk looks. Force tunnel on flat land: one question, built and charged.\n"
    "- Force bridge across water where the game offers no bridge: an avenue (2 of 2 rows, one deck), a road and a rail "
    "line built. Undo and redo of one, then a save and a reload: the same 171 cells. The save loads in the game without "
    "the mods.")

rep("- An optional look installed with the steps above: new bridges of its length use it, the game loads.",
    "- An optional look copied from the zip's extras folder with the steps above: new bridges of its length use it, the "
    "game loads. The way back to the decorated bridges by the same steps.")

rep("- Jotti: the five changed DLLs 0 of 13.", "- Jotti: the five changed DLLs 0 of 13.")

rep("- At low river banks, where the game itself offers no bridge, Force bridge did not build across the water in the "
    "release test either.\n", "")

open(p, "w", encoding="utf-8", newline="").write(s)
print("ok")
