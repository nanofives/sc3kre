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
# round 3 (packs smoke): with ends one unit apart the deck (lower end - 2) sits 3 below the ground under the span; a
# second art set for drop 3, ids = the drop-2 id + DROP3_OFFSET (30122..30143), same names, lanes and bases
DROP3_OFFSET = 22
ROAD_STRAIGHT, RAIL_STRAIGHT = 29, 44
# (variant, deck piece, deck axis 0 = along x / 1 = along z, deck network 1 road / 2 rail)
DECKS = [
    (30100, 16002, 0, 2), (30101, 16003, 1, 2),
    (30102, 88, 0, 1), (30103, 11268, 0, 1), (30104, 11269, 0, 1), (30105, 82, 0, 1), (30106, 81, 0, 1),
    (30107, 11271, 1, 1), (30108, 11270, 1, 1), (30109, 11272, 1, 1), (30110, 11274, 1, 1), (30111, 11273, 1, 1),
]
NAME = {2: ("Road under a rail viaduct", "Carretera bajo un viaducto ferroviario"),
        1: ("Rail under a road bridge", "Tren bajo un puente de carretera")}
# round 3: a road under a ROAD bridge deck. Variant of the deck piece itself (a game without the mod loads the stock
# deck there, the road under it stops on both sides as in stock), written at state 0 like the deck, with its own lanes:
# only the four straight lanes of the stock X 43 (x- 1 -> x+ 1, x+ 2 -> x- 2, z+ 1 -> z- 1, z- 2 -> z+ 2) and the turn
# matrix x- / x+, z- / z+ (no turn: sc3netmod LANEDENSITY ld_eval evaluates every variant with its own matrix).
SAME = [
    (30112, 88, 0), (30113, 11268, 0), (30114, 11269, 0), (30115, 82, 0), (30116, 81, 0),
    (30117, 11271, 1), (30118, 11270, 1), (30119, 11272, 1), (30120, 11274, 1), (30121, 11273, 1),
]
STRAIGHT4 = [["x-", "x+"], ["x+", "x-"], ["z-", "z+"], ["z+", "z-"]]   # both halves: straight on, both directions
DROP3_META = {}
SAME_NAME = ("Road under a road bridge", "Carretera bajo un puente de carretera")


def same_spec(vid):
    return {
        "piece": vid, "states": [0, 1, 2, 3], "flag": 1, "mirror_uk": True,
        "_comment": "fb_underart.py (forcebridge round 3): a road under a road bridge deck. The X 43's straight lanes "
                    "and pedestrian walks, no turning lanes; turn matrix straight on both axes.",
        "vehicle": {"class": "car", "lanes": [
            {"from": "x- 1", "to": "x+ 1", "path": 512}, {"from": "x+ 2", "to": "x- 2", "path": 256},
            {"from": "z+ 1", "to": "z- 1", "path": 257}, {"from": "z- 2", "to": "z+ 2", "path": 259}]},
        "pedestrian": {"walks": [
            {"from": [15, 240], "to": [15, 15], "path": 259}, {"from": [15, 15], "to": [240, 15], "path": 256},
            {"from": [240, 240], "to": [15, 240], "path": 258}, {"from": [240, 15], "to": [240, 240], "path": 257}],
            "exits": [{"at": [15, 15], "code": 8}, {"at": [15, 15], "code": 0}, {"at": [15, 240], "code": 0},
                      {"at": [15, 240], "code": 24}, {"at": [240, 15], "code": 8}, {"at": [240, 15], "code": 16},
                      {"at": [240, 240], "code": 24}, {"at": [240, 240], "code": 16}]},
        "connects": {"road": {"low": STRAIGHT4, "high": STRAIGHT4}},
    }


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
        DROP3_META[vid] = (deck, uaxis, state, upiece)
        en, es = NAME[net]
        variants.append({"id": vid, "base": 69, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                         "art": {"from": 69, "png_dir": "art/%d" % vid, "first_pass": False},
                         "trblkatt": "copy_base"})
        print("%d: %d under deck %d (axis %d), state %d" % (vid, upiece, deck, axis, state))
    lanes = []
    for vid, deck, axis in SAME:
        dfr = netart.stock_frames(deck)
        d = os.path.join(pack, "art", str(vid))
        os.makedirs(d, exist_ok=True)
        anchors = {"_note": "fb_underart.py: road 29 under road deck %d (axis %d) written at state 0" % (deck, axis)}
        for z in range(5):
            for r in range(4):
                img, LT = compose(dfr[(z, r)], under[ROAD_STRAIGHT][(z, (1 - axis + r) & 3)], DECK_DROP << z)
                img.save(os.path.join(d, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
        json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)
        DROP3_META[vid] = (deck, 1 - axis, 0, ROAD_STRAIGHT)
        spec = "under_%d.lanes.json" % vid
        json.dump(same_spec(vid), open(os.path.join(pack, spec), "w", newline="\n"), indent=1)
        lanes.append({"piece": vid, "spec": spec})
        variants.append({"id": vid, "base": deck, "network": "ROAD", "name": {"*": SAME_NAME[0], "ENGLISH": SAME_NAME[1]},
                         "art": {"from": deck, "png_dir": "art/%d" % vid, "first_pass": False},
                         "trblkatt": "copy_base"})
        print("%d: road 29 under road deck %d (axis %d), state 0, lanes %s" % (vid, deck, axis, spec))
    for v in list(variants):
        if v["id"] >= 30100 + DROP3_OFFSET:
            continue
        vid3 = v["id"] + DROP3_OFFSET
        src = os.path.join(pack, "art", str(v["id"]))
        d3 = os.path.join(pack, "art", str(vid3))
        os.makedirs(d3, exist_ok=True)
        meta = json.load(open(os.path.join(src, "anchors.json")))
        deck, uaxis, state, upiece = DROP3_META[v["id"]]
        dfr = netart.stock_frames(deck)
        anchors = {"_note": meta["_note"] + "; drop 3"}
        for z in range(5):
            for r in range(4):
                vv = (r - state) & 3
                img, LT = compose(dfr[(z, vv)], under[upiece][(z, (uaxis + vv) & 3)], 3 << z)
                img.save(os.path.join(d3, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
        json.dump(anchors, open(os.path.join(d3, "anchors.json"), "w", newline="\n"), indent=1)
        v3 = json.loads(json.dumps(v))
        v3["id"] = vid3
        v3["art"]["png_dir"] = "art/%d" % vid3
        variants.append(v3)
        if any(l["piece"] == v["id"] for l in lanes):
            spec = "under_%d.lanes.json" % vid3
            json.dump(same_spec(vid3), open(os.path.join(pack, spec), "w", newline="\n"), indent=1)
            lanes.append({"piece": vid3, "spec": spec})
        print("%d: drop 3 copy of %d" % (vid3, v["id"]))
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": "bridge_underpass",
        "version": "0.3.0",
        "author": "netmod (task forcebridge)",
        "description": "A road under a rail viaduct, a rail line under a road bridge, a road under a road bridge, on "
                       "the deck cells of a bridge (columns excluded). 30100..30111: variants of the level crossing 69 "
                       "(road and rail both keep running; without the mod a stock level crossing). 30112..30121: "
                       "variants of the road deck piece with straight-only lanes on both axes (no turn between the "
                       "levels; without the mod the stock deck, the road under it stopping on both sides). "
                       "sc3netmod's FORCEBRIDGE UNDER block "
                       "writes them (SC3NETMOD_FBUNDER=0: off). Art built by `py -3.12 fb_underart.py <this folder>` "
                       "from the game's frames (not shipped).",
        "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
        "variants": variants,
        "lanes": lanes,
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
