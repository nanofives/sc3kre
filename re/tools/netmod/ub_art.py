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
Round 2026-12-10 (underbridge3, bridge_underpass 0.5.0):
  same   now also a RAIL line under a RAIL deck (owner item 9): a RAIL variant of the rail deck piece (16002 / 16003),
         train lanes straight on both axes (the under line at the rail height 79, the deck's line at the deck height
         1885 - 256 x drop, new VPATHATT curves for drops 1..3: shapes RAIL_SHAPE0.., from this package's grant), so a
         train never turns between the levels and the deck's trains do not dip at the crossing
  tier B the stock long suspension and arch looks get their crossings (owner item 10), in the slots LOOKS fixed
  pier   a column beside a crossing is swapped for a TRIMMED pier (owner item 11): every pier frame rests at the pier's
         own height = the deck surface, which a forced land bridge puts 2 units below the ground, so the pier reached
         2+ units into the ground and its lower part landed on the cells in front (painted over a first-pass road, under
         the sorted crossing). The trimmed pier is the same frames cut where the ground stands <drop> units up
         (PIERS, `ubp <trimmed> <pier look> <drop>` lines, ids PIER_BASE + 16 p + 4 (drop - 1) + m)
One-piece forms: every look with SPB forms (mask 1 / 2 / 3) gets crossing forms from the form's frames, tied by `spb`
lines, so a crossing inside an avenue / boulevard bridge keeps the one-piece look. `ubx` lines tell sc3netmod which
crossing belongs to which deck look, state, under network and drop.

Ids (granted ... see NETPACK.md 11): entry e of LOOKS, kind k (0 same, 1 other), drop d (0..3), form m (0 look, 1..3):
  34000 + 32 e + 16 k + 4 d + m.  The 0.3.0 ids keep their meaning: (stock deck, kind, drop 2 / 3, m 0) -> 30100..30143.
Drops: 0..3 where the deck's underside clears a car (underside - drop >= 1.375 zoom-3 units, the 0.3.0 drop-3 case),
measured from the frames: plain / suspension / arch / rail decks 0..3, long suspension 0..2.

  py -3.12 ub_art.py <package dir> --game <tree> [--examples <examples dir>] [--tiers A,B] [--sheet out.png]
                     [--piers-sheet out.png]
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
# underbridge3: rail under a rail deck (kind 0 on a RAIL look). The rail deck's own train lanes run at y 1885 (16002 /
# 16003 TrBlkAtt: nodes x 0..255 at z 80 / 175 along x, curves 59136 / 58880); the crossing stands at the ground =
# deck + drop, so the deck's lanes go to 1885 - 256 drop. The stock curve library has no rail curve at 1629 / 1373 /
# 1117, so drops 1..3 get new curves (two per drop, rotations by hwlanes): shapes RAIL_SHAPE0 + 2 (drop - 1) + lane,
# numbers from this package's piece grant 34000..35999 (no piece id of the package uses 35990..35999).
RAIL_DECK_Y, RAIL_Y, RAIL_SHAPE0 = 1885, 79, 35990
# underbridge3: trimmed piers. (pier look, stock base, tier); id = PIER_BASE + 16 p + 4 (drop - 1) + m, drops 1..3
PIER_BASE = 35536
PIERS = [
    (87, 87, "A"), (11265, 11265, "A"), (83, 83, "A"), (11275, 11275, "A"), (90, 90, "A"), (91, 91, "A"),
    (32000, 87, "A"), (32001, 11265, "A"),        # lamp-lined viaduct
    (32202, 87, "A"), (32203, 11265, "A"),        # gate towers
    (32402, 87, "A"), (32403, 11265, "A"),        # statues
    (32602, 87, "A"), (32603, 11265, "A"),        # obelisks
    (31800, 87, "A"), (31801, 11265, "A"),        # viaduct
    (11300, 11300, "B"), (16049, 16049, "B"),     # long suspension towers
    (18057, 18057, "B"), (18067, 18067, "B"), (18058, 18058, "B"), (18068, 18068, "B"),   # arch abutment piers
]
PIER_DROPS = (1, 2, 3)
# underbridge3: size. The full tier B with one-piece forms would add about 770 pieces (+60 art containers, +80 MB of
# sprites) for one-piece arch / long avenue bridges with a road under. So tier B ships no forms (a crossing inside a
# one-piece arch / long bridge keeps the plain deck look on that cell) and only its two deepest drops (the UBADJ cut /
# fill reaches the others: a valley under an arch is filled 2 units). Trimmed columns of tier A keep their forms, so
# the merged twin column of a one-piece avenue bridge stays merged beside a crossing.
FORMS_TIERS = {"A"}              # looks of these tiers get crossing forms (tier A: as 0.4.0)
PIER_FORMS = {"A"}               # trimmed columns of these tiers get one-piece forms
def tier_drops(tier, maxd):
    return range(0, maxd + 1) if tier == "A" else range(max(0, maxd - 1), maxd + 1)
GROUND_COL_UNITS = 2.9    # a column whose lowest pixel stands at most this far above the cell's front edge rests on the
                          # ground (pier faces); deck undersides stand 3.4+ units up (FORCE_BRIDGE.md 4e)
STRAIGHT4 = [["x-", "x+"], ["x+", "x-"], ["z-", "z+"], ["z+", "z-"]]
NAMES = {
    (0, 1): ("Road under a road bridge", "Carretera bajo un puente de carretera"),
    (1, 1): ("Rail under a road bridge", "Tren bajo un puente de carretera"),
    (1, 2): ("Road under a rail viaduct", "Carretera bajo un viaducto ferroviario"),
    (0, 2): ("Rail under a rail viaduct", "Tren bajo un viaducto ferroviario"),
}
PIER_NAME = ("Bridge column over raised ground", "Columna de puente sobre terreno elevado")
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


def rail_same_spec(vid, axis, drop):
    """underbridge3: a rail line under a rail deck. Four one-way train lanes, no turn: the deck's two (along the deck
    axis, at the deck height relative to the crossing) and the under line's two (across, at the rail height). Curves:
    drop 0 the stock deck curves (59136 / 58880 and rotations), else this package's shapes; the under line the stock
    44 curves. Exits on the four sides; turn matrix straight on both axes."""
    y = RAIL_DECK_Y - 256 * drop
    along_x = [{"from": [0, y, 80], "to": [255, y, 80]}, {"from": [255, y, 175], "to": [0, y, 175]}]
    along_z = [{"from": [175, y, 0], "to": [175, y, 255]}, {"from": [80, y, 255], "to": [80, y, 0]}]
    under_x = [{"from": [0, RAIL_Y, 80], "to": [255, RAIL_Y, 80]}, {"from": [255, RAIL_Y, 175], "to": [0, RAIL_Y, 175]}]
    under_z = [{"from": [80, RAIL_Y, 255], "to": [80, RAIL_Y, 0]}, {"from": [175, RAIL_Y, 0], "to": [175, RAIL_Y, 255]}]
    lanes = (along_x + under_z) if axis == 0 else (along_z + under_x)
    spec = {
        "piece": vid, "states": [0, 1, 2, 3], "flag": 1, "mirror_uk": True,
        "_comment": "ub_art.py (underbridge3): a rail line under a rail viaduct deck, drop %d. The deck's train lanes "
                    "at its own height, the under line's at the rail height; straight on both axes, no turn." % drop,
        "vehicle": {"class": "train", "speed": 64000, "lanes": lanes},
        "connects": {"rail": {"low": STRAIGHT4, "high": STRAIGHT4}},
    }
    if drop:
        s0 = RAIL_SHAPE0 + 2 * (drop - 1)
        spec["curves"] = [{"shape": s0, "pts": [[0, y, 80], [255, y, 80]]},
                          {"shape": s0 + 1, "pts": [[255, y, 175], [0, y, 175]]}]
    return spec


def ground_cols(img, LT, z):
    """per column x: the lowest opaque row when that column rests on the ground (a pier face), else None"""
    L, T = LT
    W = 8 << z
    a = img.getchannel("A").load()
    out = []
    for x in range(img.width):
        b = None
        for y in range(img.height - 1, -1, -1):
            if a[x, y]:
                b = y
                break
        dx = x - L
        if b is None or dx < 0 or dx > W:
            out.append(None)
            continue
        f0 = T + (dx if dx <= W // 2 else W - dx) / 2.0      # the cell's front edge at the pier's own height
        out.append(b if b >= f0 - GROUND_COL_UNITS * (1 << z) else None)
    return out


def trim_frame(img, LT, z, drop):
    """the frame without what stands below the ground at <drop> units above the pier's height: in a ground column the
    pixels less than drop units above its lowest pixel; in every column the pixels below the cell's front edge raised
    by drop (certainly underground whatever the shape)"""
    L, T = LT
    W, u = 8 << z, 1 << z
    out = img.copy()
    px = out.load()
    gc = ground_cols(img, LT, z)
    for x in range(img.width):
        dx = x - L
        f = T + ((dx if dx <= W // 2 else W - dx) / 2.0 if 0 <= dx <= W else 0) - drop * u
        cut = img.height
        if 0 <= dx <= W:
            cut = f
        if gc[x] is not None:
            cut = min(cut, gc[x] - drop * u)
        for y in range(img.height):
            if y > cut:
                px[x, y] = (0, 0, 0, 0)
    return out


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
        self.form_axis = {}                   # look -> "x" / "z" (its spb lines)
        for name in PACKS_WITH_FORMS:
            mp = os.path.join(examples, name, "manifest.json")
            if not os.path.isfile(mp):
                continue
            for ln in json.load(open(mp, encoding="utf-8")).get("onepiece_lines", []):
                t = ln.split()
                if int(t[3]) not in (1, 2, 3):   # matunder: bvdeck's one-way forms (masks 4..8) get no crossing forms
                    continue
                self.forms.setdefault(int(t[2]), {})[int(t[3])] = int(t[1])
                self.form_axis[int(t[2])] = t[4]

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


def build(pack, examples, tiers, sheet=None, piers_sheet=None):
    F = Frames(examples)
    under = {ROAD_STRAIGHT: F.get(ROAD_STRAIGHT, 0), RAIL_STRAIGHT: F.get(RAIL_STRAIGHT, 0)}
    variants, lanes, spb, ubx = [], [], [], []
    made = set()
    previews = []
    for e, (look, base, axis, dnet, dst, maxd, tier) in enumerate(LOOKS):
        if tier not in tiers:
            continue
        forms = F.forms.get(look, {}) if tier in FORMS_TIERS else {}
        for kind in (0, 1):
            if kind == 0 and dst != 0:
                continue                                      # a road-under crossing is written at the deck's state
            st = dst if kind == 0 else (axis ^ (dnet == 2))   # the crossing's own state
            # kind 0 = the deck's own network under it (road under road, underbridge3: rail under rail), kind 1 = the other
            upiece = (RAIL_STRAIGHT if dnet == 2 else ROAD_STRAIGHT) if kind == 0 else \
                (RAIL_STRAIGHT if dnet == 1 else ROAD_STRAIGHT)
            uaxis = 1 - axis                                  # the under straight's state = its axis
            en, es = NAMES[(kind, dnet)]
            for drop in tier_drops(tier, maxd):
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
                    v = {"id": vid, "base": vbase, "network": "RAIL" if (kind == 0 and dnet == 2) else "ROAD",
                         "name": {"*": en, "ENGLISH": es},
                         "art": {"from": base, "png_dir": "art/%d" % vid, "first_pass": False}, "trblkatt": "copy_base"}
                    variants.append(v)
                    if kind == 0:
                        spec = "under_%d.lanes.json" % vid
                        sp = same_spec(vid) if dnet == 1 else rail_same_spec(vid, axis, drop)
                        json.dump(sp, open(os.path.join(pack, spec), "w", newline="\n"), indent=1)
                        lanes.append({"piece": vid, "spec": spec})
                ubx.append("ubx %d %d %d %d %d" % (ids[0], look, dst, 2 if upiece == RAIL_STRAIGHT else 1, drop))
                for m in sorted(forms):
                    spb.append("spb %d %d %d %s" % (ids[m], ids[0], m, "x" if axis == 0 else "z"))
        print("look %d (base %d, axis %d, state %d, tier %s): forms %s" % (look, base, axis, dst, tier, sorted(forms)),
              flush=True)
    pier_prev = []
    for p, (look, base, tier) in enumerate(PIERS):        # underbridge3: trimmed piers (owner item 11)
        if tier not in tiers:
            continue
        forms = F.forms.get(look, {}) if tier in PIER_FORMS else {}
        for drop in PIER_DROPS:
            ids = {}
            for m in [0] + sorted(forms):
                vid = PIER_BASE + 16 * p + 4 * (drop - 1) + m
                if vid in made or vid >= RAIL_SHAPE0:
                    raise SystemExit("pier id %d twice or past the pier slots" % vid)
                made.add(vid)
                ids[m] = vid
                src = look if m == 0 else forms[m]
                d = os.path.join(pack, "art", str(vid))
                os.makedirs(d, exist_ok=True)
                anchors = {"_note": "ub_art.py: column %d (%s) trimmed %d units above its height" %
                           (src, "form" if m else "look", drop)}
                l0, l1 = F.get(src, 0), F.get(src, 1)
                for z in range(5):
                    for r in range(4):
                        if (z, r) not in l0:
                            continue
                        img, LT = l0[(z, r)]
                        t = trim_frame(img, LT, z, drop)
                        t.save(os.path.join(d, netart.frame_name(z, r)))
                        anchors[netart.frame_name(z, r)] = list(LT)
                        if (z, r) in l1:
                            l1[(z, r)][0].save(os.path.join(d, netart.frame_name(z, r, 1)))
                            anchors[netart.frame_name(z, r, 1)] = list(l1[(z, r)][1])
                        if z == 3 and r == 0 and m == 0:
                            pier_prev.append((vid, drop, img, t, LT, l1.get((z, r))))
                json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)
                variants.append({"id": vid, "base": base, "network": "RAIL" if base in (90, 91) else "ROAD",
                                 "name": {"*": PIER_NAME[0], "ENGLISH": PIER_NAME[1]},
                                 "art": {"from": base, "png_dir": "art/%d" % vid, "first_pass": False},
                                 "trblkatt": "copy_base"})
            ubx.append("ubp %d %d %d" % (ids[0], look, drop))
            for m in sorted(forms):
                spb.append("spb %d %d %d %s" % (ids[m], ids[0], m, F.form_axis[look]))
        print("pier %d (base %d, tier %s): forms %s" % (look, base, tier, sorted(forms)), flush=True)
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": "bridge_underpass",
        "version": "0.5.0",
        "author": "netmod (tasks forcebridge, underbridge2, underbridge3)",
        "description": "A road under a rail viaduct, a rail line under a road bridge, a road under a road bridge, a "
                       "rail line under a rail viaduct, on "
                       "the deck cells of a bridge (columns excluded), for every deck look and its one-piece forms "
                       "(ub_art.py LOOKS), at 0 to 3 altitude units between the deck surface and the ground. Variants of "
                       "the level crossing 69 (road and rail both keep running; without the mod a stock level crossing) "
                       "and of the road deck piece with straight-only lanes on both axes (no turn between the levels; "
                       "without the mod the stock deck), and trimmed bridge columns for the columns beside a crossing "
                       "(the column's frames cut at the ground; without the mod the stock column). sc3netmod's "
                       "FORCEBRIDGE UNDER block writes them "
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
    if piers_sheet and pier_prev:
        W, H = 150, 260
        cols = 6
        rows = (len(pier_prev) + cols - 1) // cols
        sh = Image.new("RGBA", (W * cols, H * rows), (54, 88, 54, 255))
        for i, (vid, drop, img, t, (L, T), l1) in enumerate(pier_prev):
            ox, oy = (i % cols) * W + 40, (i // cols) * H + 200
            sh.alpha_composite(t, (ox - L, oy - T))
            if l1:
                sh.alpha_composite(l1[0], (ox - l1[1][0], oy - l1[1][1]))
        sh.save(piers_sheet)
        print("piers sheet -> %s" % piers_sheet)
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
    ap.add_argument("--piers-sheet")
    a = ap.parse_args()
    netart.set_game(os.path.abspath(a.game))
    build(os.path.abspath(a.pack), os.path.abspath(a.examples), set(a.tiers.split(",")), a.sheet, a.piers_sheet)
