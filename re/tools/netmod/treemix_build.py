r"""treemix_build.py - writes the tree_mix netpack package (task treemix, 2026-12-17).

Every tree style of the game (the base trees and the four FloraSets folders) gets its own tree ids, so one city can show
several tree looks side by side. The copies are computed at install time by netpack from the tree's own flora archives
(netpack_florasets.py), so the manifest is all there is and no game art is stored in the package. Nothing plants the
new ids by itself: sc3netmod TREEMIX does, for a city that ticks more than its own tree style (New City / City
Properties, the boxes under the "Trees" icons).

  py -3.12 re/tools/netmod/treemix_build.py [--out <dir>]

The offsets are fixed: sc3netmod_treemix.c reads a copy id as (style = id / 100000, base = id % 100000) with the same
table. Change them in both places or not at all.
"""
import argparse
import json
import os

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "examples", "tree_mix")

# (folder under Apps/Res/Sprites/FloraSets, offset) - keep equal to TX_SETS in re/harness/src/sc3netmod_treemix.c
SETS = (("00000000", 100000),     # the base trees (00000009_Landscape.DAT)
        ("39edf62b", 200000),     # Flora_North West
        ("79ef435a", 300000),     # Flora_Jungle
        ("c55a6d62", 400000),     # Flora_Desert
        ("c55a6d84", 500000))     # BlackForest


def manifest():
    return {
        "netpack": 1,
        "name": "tree_mix",
        "version": "1.0.0",
        "author": "sc3kre",
        "description": "All five tree styles (the base trees, North West, Jungle, Desert and Black Forest) can grow side by side in one city: every tree of each style is added as a NEW tree id (id + 100000 x style), so nothing stock is replaced. With sc3netmod TREEMIX (default on) the boxes under the Trees icons of New City and City Properties pick which styles new trees use, at random among the ticked ones; standing trees keep their look and the city saves which style each tree has.",
        "flora_sets": [{"set": s, "offset": o} for s, o in SETS],
    }


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", default=HERE)
    a = ap.parse_args(argv)
    os.makedirs(a.out, exist_ok=True)
    p = os.path.join(a.out, "manifest.json")
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest(), f, indent=2, ensure_ascii=False)
        f.write("\n")
    print("wrote " + p)


if __name__ == "__main__":
    main()
