#!/usr/bin/env python3
r"""fb_underart.py - art and manifest of the "network under a bridge deck" crossings (task forcebridge, round 2).

Each crossing is a variant of the level crossing 69 (it keeps 69's class: road and rail both run through it, its
Protected rows and its save id). sc3netmod's FORCEBRIDGE UNDER block writes it on a bridge deck cell crossed by the
other network. Art per frame (zoom z, slot r), from the game's own frames:

  the under network's straight (road 29 / rail 44, along the axis across the deck) at its own anchor, then
  the deck piece's frame drawn (2 << z) px lower: the crossing stands at the ground vertex, the deck pieces of a forced
  bridge at the deck surface = ground - 2 altitude units (1 << z px per unit, re/analysis/NET_ART.md 2).

Slots: the variant is written at state s (69.0 = road along x / rail along z, 69.1 = rail along x / road along z), so
slot r shows view v = (r - s) & 3: the deck (state 0) at its slot v, the straight (state = its axis) at slot
(axis + v) & 3. Frames of any size go through anchors.json (NET_ART.md 3).

  py -3.12 fb_underart.py <package dir> [--game <tree>]   # writes art/<id>/, manifest.json (ids 30100..30149,
                                                           # granted 2026-12-06)
Game art: the art/ folder is built from the game's frames and is never committed or shipped (.gitignore).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
from PIL import Image  # noqa: E402
import netart  # noqa: E402

DECK_DROP = 2                      # altitude units between the ground vertex and the deck surface (FB_RAISE)
ROAD_STRAIGHT, RAIL_STRAIGHT = 29, 44
# (variant, deck piece, deck axis 0 = along x / 1 = along z, deck network 1 road / 2 rail)
DECKS = [
    (30100, 16002, 0, 2), (30101, 16003, 1, 2),
    (30102, 88, 0, 1), (30103, 11268, 0, 1), (30104, 11269, 0, 1), (30105, 82, 0, 1), (30106, 81, 0, 1),
    (30107, 11271, 1, 1), (30108, 11270, 1, 1), (30109, 11272, 1, 1), (30110, 11274, 1, 1), (30111, 11273, 1, 1),
]
NAME = {2: ("Road under a rail viaduct", "Carretera bajo un viaducto ferroviario"),
        1: ("Rail under a road bridge", "Tren bajo un puente de carretera")}


def compose(deck_fr, under_fr, shift):
    (di, (dl, dt)), (ui, (ul, ut)) = deck_fr, under_fr
    left = min(-dl, -ul)
    top = min(-dt + shift, -ut)
    right = max(di.width - dl, ui.width - ul)
    bottom = max(di.height - dt + shift, ui.height - ut)
    L, T = -left, -top
    out = Image.new("RGBA", (right - left, bottom - top), (0, 0, 0, 0))
    out.alpha_composite(ui, (L - ul, T - ut))
    out.alpha_composite(di, (L - dl, T - dt + shift))
    return out, (L, T)


def build(pack):
    os.makedirs(pack, exist_ok=True)
    under = {ROAD_STRAIGHT: netart.stock_frames(ROAD_STRAIGHT), RAIL_STRAIGHT: netart.stock_frames(RAIL_STRAIGHT)}
    variants = []
    for vid, deck, axis, net in DECKS:
        state = axis ^ (net == 2)
        upiece = ROAD_STRAIGHT if net == 2 else RAIL_STRAIGHT
        uaxis = 1 - axis
        dfr = netart.stock_frames(deck)
        d = os.path.join(pack, "art", str(vid))
        os.makedirs(d, exist_ok=True)
        anchors = {"_note": "fb_underart.py: %d under deck %d (axis %d) written at state %d" % (upiece, deck, axis, state)}
        for z in range(5):
            for r in range(4):
                v = (r - state) & 3
                img, LT = compose(dfr[(z, v)], under[upiece][(z, (uaxis + v) & 3)], DECK_DROP << z)
                img.save(os.path.join(d, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
        json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)
        en, es = NAME[net]
        variants.append({"id": vid, "base": 69, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                         "art": {"from": 69, "png_dir": "art/%d" % vid, "first_pass": False},
                         "trblkatt": "copy_base"})
        print("%d: %d under deck %d (axis %d), state %d" % (vid, upiece, deck, axis, state))
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": "bridge_underpass",
        "version": "0.1.0",
        "author": "netmod (task forcebridge)",
        "description": "A road under a rail viaduct, a rail line under a road bridge, on the deck cells of a bridge "
                       "(columns excluded). Variants of the level crossing 69: road and rail both keep running, and "
                       "a save loads without the mod as a stock level crossing. sc3netmod's FORCEBRIDGE UNDER block "
                       "writes them (SC3NETMOD_FBUNDER=0: off). Art built by `py -3.12 fb_underart.py <this folder>` "
                       "from the game's frames (not shipped).",
        "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
        "variants": variants,
    }
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", newline="\n"), indent=1, ensure_ascii=False)
    print("%d variants -> %s" % (len(variants), pack))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    if "--game" in sys.argv:
        netart.set_game(os.path.abspath(sys.argv[sys.argv.index("--game") + 1]))
    build(os.path.abspath(sys.argv[1]))
