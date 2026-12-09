#!/usr/bin/env python3
r"""ub_art.py - art and manifest of bridge_underpass 0.4.0: a road or rail line under ANY bridge deck look
(task underbridge2, round 2026-12-09; replaces fb_underart.py, whose 44 ids 30100..30143 keep their slots).

A crossing is one piece on the deck cell, written by sc3netmod FORCEBRIDGE UNDER:
  same   a road under a ROAD deck: a variant of the deck's stock piece (base 88, 11271, ...), straight-only lanes on both
         axes (no turn between the levels), written at the deck's own state
  other  a rail line under a road deck, or a road under a rail deck: a variant of the level crossing 69 (road and rail
         both run through it; without the mod a stock level crossing), written at state axis ^ (deck is rail)
Art per frame (zoom z, slot r), from the look's OWN frames (package png_dir art, else the stock frames of its base):
  the under network's straight (road 29 / rail 44, across the deck) at its anchor, then the deck frame of both layers
  drawn (drop << z) px lower: the crossing stands at the ground vertex, the deck at the deck surface = ground - drop.
  The game shows frame (state + view) & 3, so a crossing at state s shows the deck slot (deck state + r - s) & 3 and
  the straight slot (its axis + r - s) & 3. Layer 1 (front railings, lamps, statues) is shifted with the deck: the
  0.3.0 art had no layer 1 (rail-under ids drew none, road-under ids drew the deck's layer 1 unshifted).
One-piece forms: every look with SPB forms (mask 1 / 2 / 3) gets crossing forms from the form's frames, tied by `spb`
lines, so a crossing inside an avenue / boulevard bridge keeps the one-piece look. `ubx` lines tell sc3netmod which
crossing belongs to which deck look, state, under network and drop.

Ids (granted ... see NETPACK.md 11): entry e of LOOKS, kind k (0 same, 1 other), drop d (0..3), form m (0 look, 1..3):
  34000 + 32 e + 16 k + 4 d + m.  The 0.3.0 ids keep their meaning: (stock deck, kind, drop 2 / 3, m 0) -> 30100..30143.
Drops: 0..3 where the deck's underside clears a car (underside - drop >= 1.375 zoom-3 units, the 0.3.0 drop-3 case),
measured from the frames: plain / suspension / arch / rail decks 0..3, long suspension 0..2.

  py -3.12 ub_art.py <package dir> --game <tree> [--examples <examples dir>] [--tiers A,B] [--sheet out.png]
Game art: the art/ folder is built from the game's and the packages' frames and is never committed or shipped.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
from PIL import Image  # noqa: E402
import netart  # noqa: E402

ROAD_STRAIGHT, RAIL_STRAIGHT = 29, 44
BASE_ID = 34000
# LOOKS: append-only, a slot never moves (a save restores an id whatever it meant). (look, stock base deck, axis
# 0 = deck along x / 1 = along z, deck network 1 road / 2 rail, deck state, max drop, tier)
LOOKS = [
    # tier A: the release looks (stock plain / suspension decks, the lamps viaduct and viaduct looks use 88 / 11271)
    (88, 88, 0, 1, 0, 3, "A"), (11271, 11271, 1, 1, 0, 3, "A"),
    (11268, 11268, 0, 1, 0, 3, "A"), (11269, 11269, 0, 1, 0, 3, "A"), (82, 82, 0, 1, 0, 3, "A"), (81, 81, 0, 1, 0, 3, "A"),
    (11270, 11270, 1, 1, 0, 3, "A"), (11272, 11272, 1, 1, 0, 3, "A"), (11274, 11274, 1, 1, 0, 3, "A"),
    (11273, 11273, 1, 1, 0, 3, "A"),
    (32200, 88, 0, 1, 0, 3, "A"), (32201, 11271, 1, 1, 0, 3, "A"),      # stone bridge with gate towers
    (32400, 88, 0, 1, 0, 3, "A"), (32401, 11271, 1, 1, 0, 3, "A"),      # memorial bridge with statues
    (32600, 88, 0, 1, 0, 3, "A"), (32601, 11271, 1, 1, 0, 3, "A"),      # stone bridge with obelisks
    (16002, 16002, 0, 2, 0, 3, "A"), (16003, 16003, 1, 2, 0, 3, "A"),  # rail viaduct decks
    # tier B: the stock long suspension and arch families (the game's own looks once the decorated tables are removed)
    (11266, 11266, 0, 1, 0, 2, "B"), (11301, 11301, 0, 1, 0, 2, "B"), (11302, 11302, 0, 1, 0, 2, "B"),
    (11303, 11303, 0, 1, 0, 2, "B"), (11304, 11304, 0, 1, 0, 2, "B"),
    (16048, 16048, 1, 1, 0, 2, "B"), (16050, 16050, 1, 1, 0, 2, "B"), (16051, 16051, 1, 1, 0, 2, "B"),
    (16052, 16052, 1, 1, 0, 2, "B"), (16053, 16053, 1, 1, 0, 2, "B"),
    # the same long decks laid at state 2 (the record's mirrored half): only the rail-under kind differs
    (11301, 11301, 0, 1, 2, 2, "B"), (11302, 11302, 0, 1, 2, 2, "B"), (11303, 11303, 0, 1, 2, 2, "B"),
    (11304, 11304, 0, 1, 2, 2, "B"), (16048, 16048, 1, 1, 2, 2, "B"),
    (16050, 16050, 1, 1, 2, 2, "B"), (16051, 16051, 1, 1, 2, 2, "B"), (16052, 16052, 1, 1, 2, 2, "B"),
    (16053, 16053, 1, 1, 2, 2, "B"),
    (18069, 18069, 0, 1, 0, 3, "B"), (18059, 18059, 0, 1, 0, 3, "B"), (18061, 18061, 0, 1, 0, 3, "B"),
    (18063, 18063, 0, 1, 0, 3, "B"), (18065, 18065, 0, 1, 0, 3, "B"),
    (18070, 18070, 1, 1, 0, 3, "B"), (18060, 18060, 1, 1, 0, 3, "B"), (18062, 18062, 1, 1, 0, 3, "B"),
    (18064, 18064, 1, 1, 0, 3, "B"), (18066, 18066, 1, 1, 0, 3, "B"),
]
# the 0.3.0 ids: (deck, kind) -> drop-2 id; drop 3 = + 22
LEGACY = {(16002, 1): 30100, (16003, 1): 30101,
          (88, 1): 30102, (11268, 1): 30103, (11269, 1): 30104, (82, 1): 30105, (81, 1): 30106,
          (11271, 1): 30107, (11270, 1): 30108, (11272, 1): 30109, (11274, 1): 30110, (11273, 1): 30111,
          (88, 0): 30112, (11268, 0): 30113, (11269, 0): 30114, (82, 0): 30115, (81, 0): 30116,
          (11271, 0): 30117, (11270, 0): 30118, (11272, 0): 30119, (11274, 0): 30120, (11273, 0): 30121}
DROP3_OFFSET = 22
STRAIGHT4 = [["x-", "x+"], ["x+", "x-"], ["z-", "z+"], ["z+", "z-"]]
NAMES = {
    (0, 1): ("Road under a road bridge", "Carretera bajo un puente de carretera"),
    (1, 1): ("Rail under a road bridge", "Tren bajo un puente de carretera"),
    (1, 2): ("Road under a rail viaduct", "Carretera bajo un viaducto ferroviario"),
}
PACKS_WITH_FORMS = ["bridge_onepiece", "bridge_onepiece_rail", "bridge_deco_towers", "bridge_deco_statues",
                    "bridge_deco_obelisks", "bridge_deco_lamps", "bridge_viaduct"]


def same_spec(vid):
    return {
        "piece": vid, "states": [0, 1, 2, 3], "flag": 1, "mirror_uk": True,
        "_comment": "ub_art.py (underbridge2): a road under a road bridge deck. The X 43's straight lanes and "
                    "pedestrian walks, no turning lanes; turn matrix straight on both axes.",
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


class Frames:
    """frames of any piece id: a package variant's png_dir (falling back to its art 'from' piece per frame, as netpack
    does), else the stock frames"""

    def __init__(self, examples):
        self.var = {}
        self.cache = {}
        for name in os.listdir(examples):
            mp = os.path.join(examples, name, "manifest.json")
            if not os.path.isfile(mp) or name == "bridge_underpass":
                continue
            m = json.load(open(mp, encoding="utf-8"))
            for v in m.get("variants", []):
                a = v.get("art", {})
                self.var[v["id"]] = (os.path.join(examples, name, a["png_dir"]) if a.get("png_dir") else None,
                                     a.get("from", v["base"]), v["base"])
        self.forms = {}                       # look -> {mask: form id}
        for name in PACKS_WITH_FORMS:
            mp = os.path.join(examples, name, "manifest.json")
            if not os.path.isfile(mp):
                continue
            for ln in json.load(open(mp, encoding="utf-8")).get("onepiece_lines", []):
                t = ln.split()
                self.forms.setdefault(int(t[2]), {})[int(t[3])] = int(t[1])

    def get(self, pid, layer):
        key = (pid, layer)
        if key in self.cache:
            return self.cache[key]
        if pid in self.var:
            d, src, _ = self.var[pid]
            base = netart.stock_frames(src, layer)
            out = dict(base)
            if d and os.path.isdir(d):
                anc = {}
                ap = os.path.join(d, "anchors.json")
                if os.path.isfile(ap):
                    anc = {k: tuple(v) for k, v in json.load(open(ap, encoding="utf-8")).items() if not k.startswith("_")}
                for z in range(5):
                    for r in range(4):
                        fn = netart.frame_name(z, r, layer)
                        f = os.path.join(d, fn)
                        if os.path.isfile(f):
                            img = Image.open(f).convert("RGBA")
                            a = anc.get(fn) or (base[(z, r)][1] if (z, r) in base else None)
                            if a is None:
                                raise SystemExit("%d %s: no anchor" % (pid, fn))
                            out[(z, r)] = (img, a)
        else:
            out = netart.stock_frames(pid, layer)
        self.cache[key] = out
        return out


def compose(parts):
    """parts = [(img, (L, T), shift)] drawn in order -> (img, (L, T))"""
    left = min(-L for _, (L, T), s in parts)
    top = min(-T + s for _, (L, T), s in parts)
    right = max(i.width - L for i, (L, T), s in parts)
    bottom = max(i.height - T + s for i, (L, T), s in parts)
    out = Image.new("RGBA", (right - left, bottom - top), (0, 0, 0, 0))
    for img, (L, T), s in parts:
        out.alpha_composite(img, (-left - L, -top - T + s))
    return out, (-left, -top)


def crossing_id(e, kind, drop, m):
    look, base, axis, dnet, dst, maxd, tier = LOOKS[e]
    if m == 0 and dst == 0 and drop in (2, 3) and (look, kind) in LEGACY:
        return LEGACY[(look, kind)] + (DROP3_OFFSET if drop == 3 else 0)
    return BASE_ID + 32 * e + 16 * kind + 4 * drop + m


def build(pack, examples, tiers, sheet=None):
    F = Frames(examples)
    under = {ROAD_STRAIGHT: F.get(ROAD_STRAIGHT, 0), RAIL_STRAIGHT: F.get(RAIL_STRAIGHT, 0)}
    variants, lanes, spb, ubx = [], [], [], []
    made = set()
    previews = []
    for e, (look, base, axis, dnet, dst, maxd, tier) in enumerate(LOOKS):
        if tier not in tiers:
            continue
        forms = F.forms.get(look, {})
        for kind in (0, 1):
            if kind == 0 and dnet == 2:
                continue                                      # rail under a rail deck: no such crossing
            if kind == 0 and dst != 0:
                continue                                      # a road-under crossing is written at the deck's state
            st = dst if kind == 0 else (axis ^ (dnet == 2))   # the crossing's own state
            upiece = RAIL_STRAIGHT if (kind == 1 and dnet == 1) else ROAD_STRAIGHT
            uaxis = 1 - axis                                  # the under straight's state = its axis
            en, es = NAMES[(kind, dnet)]
            for drop in range(0, maxd + 1):
                ids = {}
                for m in [0] + sorted(forms):
                    vid = crossing_id(e, kind, drop, m)
                    if vid in made:
                        raise SystemExit("id %d twice" % vid)
                    made.add(vid)
                    ids[m] = vid
                    src = look if m == 0 else forms[m]
                    d = os.path.join(pack, "art", str(vid))
                    os.makedirs(d, exist_ok=True)
                    anchors = {"_note": "ub_art.py: %d under %s %d (axis %d, state %d), drop %d, crossing state %d" %
                               (upiece, "form" if m else "deck", src, axis, dst, drop, st)}
                    l1 = F.get(src, 1)
                    for z in range(5):
                        for r in range(4):
                            sd = (dst + r - st) & 3
                            su = (uaxis + r - st) & 3
                            dfr = F.get(src, 0)[(z, sd)]
                            img, LT = compose([(under[upiece][(z, su)][0], under[upiece][(z, su)][1], 0),
                                               (dfr[0], dfr[1], drop << z)])
                            img.save(os.path.join(d, netart.frame_name(z, r)))
                            anchors[netart.frame_name(z, r)] = list(LT)
                            if (z, sd) in l1:
                                im1, LT1 = compose([(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])
                                im1.save(os.path.join(d, netart.frame_name(z, r, 1)))
                                anchors[netart.frame_name(z, r, 1)] = list(LT1)
                            if z == 3 and r == 0 and m == 0 and drop == 2:
                                previews.append((vid, img, LT, l1.get((z, sd)) and compose([(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])))
                    json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)
                    vbase = base if kind == 0 else 69
                    v = {"id": vid, "base": vbase, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                         "art": {"from": base, "png_dir": "art/%d" % vid, "first_pass": False}, "trblkatt": "copy_base"}
                    variants.append(v)
                    if kind == 0:
                        spec = "under_%d.lanes.json" % vid
                        json.dump(same_spec(vid), open(os.path.join(pack, spec), "w", newline="\n"), indent=1)
                        lanes.append({"piece": vid, "spec": spec})
                ubx.append("ubx %d %d %d %d %d" % (ids[0], look, dst, 2 if upiece == RAIL_STRAIGHT else 1, drop))
                for m in sorted(forms):
                    spb.append("spb %d %d %d %s" % (ids[m], ids[0], m, "x" if axis == 0 else "z"))
        print("look %d (base %d, axis %d, state %d, tier %s): forms %s" % (look, base, axis, dst, tier, sorted(forms)),
              flush=True)
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": "bridge_underpass",
        "version": "0.4.0",
        "author": "netmod (tasks forcebridge, underbridge2)",
        "description": "A road under a rail viaduct, a rail line under a road bridge, a road under a road bridge, on "
                       "the deck cells of a bridge (columns excluded), for every deck look and its one-piece forms "
                       "(ub_art.py LOOKS), at 0 to 3 altitude units between the deck surface and the ground. Variants of "
                       "the level crossing 69 (road and rail both keep running; without the mod a stock level crossing) "
                       "and of the road deck piece with straight-only lanes on both axes (no turn between the levels; "
                       "without the mod the stock deck). sc3netmod's FORCEBRIDGE UNDER block writes them "
                       "(SC3NETMOD_FBUNDER=0: off). Art built by `py -3.12 ub_art.py <this folder> --game <tree>` from "
                       "the game's and the bridge packages' frames (not shipped).",
        "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
        "variants": sorted(variants, key=lambda v: v["id"]),
        "lanes": sorted(lanes, key=lambda l: l["piece"]),
        "onepiece_lines": spb,
        "underpass_lines": ubx,
    }
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", newline="\n"), indent=1, ensure_ascii=False)
    print("%d variants (%d new), %d ubx, %d spb lines -> %s" % (len(variants), len([v for v in variants if v["id"] >= BASE_ID]),
                                                              len(ubx), len(spb), pack))
    if sheet and previews:
        W, H = 180, 200
        cols = 8
        rows = (len(previews) + cols - 1) // cols
        sh = Image.new("RGBA", (W * cols, H * rows), (54, 88, 54, 255))
        for i, (vid, img, (L, T), l1c) in enumerate(previews):
            ox, oy = (i % cols) * W + 50, (i // cols) * H + 130
            sh.alpha_composite(img, (ox - L, oy - T))
            if l1c:
                sh.alpha_composite(l1c[0], (ox - l1c[1][0], oy - l1c[1][1]))
        sh.save(sheet)
        print("sheet -> %s" % sheet)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("pack")
    ap.add_argument("--game", required=True)
    ap.add_argument("--examples", default=os.path.join(HERE, "examples"))
    ap.add_argument("--tiers", default="A,B")
    ap.add_argument("--sheet")
    a = ap.parse_args()
    netart.set_game(os.path.abspath(a.game))
    build(os.path.abspath(a.pack), os.path.abspath(a.examples), set(a.tiers.split(",")), a.sheet)
