#!/usr/bin/env python3
r"""ubav_art.py - avenue and boulevard rows under bridge decks (stream avunder, round 2026-12-10 follow-up).

Owner, 2026-12-10: "did you fix underneath bridges avenues textures?". A road under a bridge deck is the crossing piece
of bridge_underpass (ub_art.py): a variant of the deck piece (road under a road deck) or of the level crossing 69 (road
under a rail deck), drawn as road 29 with its yellow centre line under the deck frames, two-way. An avenue (2 rows) or a
boulevard (3 rows) crossing under a deck got that two-way crossing on every row, and sc3netmod AVL / BV refused the
band there (the crossing is an id >= 20000 they did not know), so both sides stayed two-way too.

This kit builds, per road-under crossing C of bridge_underpass (every look, drop and one-piece form), five ONE-WAY
TWINS: the same deck frames over a painted avenue / boulevard surface instead of road 29 (bvxing_paint.Section: the
lanes' white dashes and a painted median, no median trees under a deck), lanes of the row (one-way 80 / 175 toward the
half's direction; the boulevard middle row's third lanes 14 / 241), the deck's own lanes and turns kept:
  t 0 / 1   avenue half of the low / high cell across the band (the low cell is x- for a band along z, z- along x)
  t 2 / 3   boulevard outer row, low / high
  t 4       boulevard middle row
A twin has C's base (the deck piece or 69), so a game without the mod loads the stock piece (saved as base). sc3netmod
writes them through the crossing FAMILY lines: `avlx <twin> <base> <side> <C>` (AVL: an avlc family line, read only
while SC3NETMOD_AVUNDER is on, t 0 / 1), `bvu <twin> <base> <side|4> <C>` (BV: a bvr line with a family, t 2..4), `ubv <twin> <C> <t>` (UNDER: the twin counts as C's look for SPB and the deck table),
`spb <twin form> <twin look> <mask> <axis>` (one-piece forms).

Surfaces (canonical, road along x at state 0, painted once with diagave_paint.paint_cell):
  av    Section(2) row 1: the south half of an avenue, median on its N edge (as 11204 at state 0; a half whose median is
        on world side m is this surface turned m states)
  bvo   Section(3) row 2: the south outer row of a boulevard, its inner side N (same rule)
  bvm   Section(3) row 1: the middle row (symmetric: state = the road's axis)
The game shows frame (state + view) & 3; a twin at the crossing's state st shows the deck slot (dst + r - st) & 3 and
the surface slot (q + r - st) & 3, q = the surface's state for that cell.

Ids (grant 38000..39999, NETPACK.md 11, append-only): 38000 + 5 slot + t. Tier A looks (ub_art.LOOKS, the release
looks): slot = 16 jA + 4 drop + m (jA = the look's index among tier A looks with a road-under crossing, 18 of them);
tier B (stock long / arch looks, no forms): slot = 288 + 4 jB + drop. 38000..39839 reserved, 39840..39999 free.

Packages (size, orchestrator 2026-12-10: a crossing costs about 78 KB of sprite records, all twins about 128 MB):
  avenue_underpass        tier A drops 2 and 3 (level ground and ends one unit apart, the UBADJ cut / fill reaches
                          ground 0..5 units above the deck) with forms, tier B's two drops
  avenue_underpass_more   tier A drops 0 and 1 (optional: no earthwork in valleys); sc3netmod limits an avenue /
                          boulevard drag to the drops whose twins are installed

  py -3.12 ubav_art.py <examples dir> --game <tree> [--only <package>] [--looks 32400,88] [--sheet out.png]
Game art: art/ folders are built from the game's and the packages' frames and are never committed or shipped.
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
import ub_art as U  # noqa: E402

BASE_ID = 38000
TIER_A_SLOTS = 288
PACKS = {"avenue_underpass": {"A": (2, 3), "B": None}, "avenue_underpass_more": {"A": (0, 1)}}
SURF = {"av": (2, 1), "bvo": (3, 2), "bvm": (3, 1)}          # surface -> (Section rows, row)
TWINS = [("av", 0), ("av", 1), ("bvo", 0), ("bvo", 1), ("bvm", None)]   # t -> (surface, low 0 / high 1)
SIDE = {0: "z-", 1: "x+", 2: "z+", 3: "x-"}                   # world side N E S W -> lanekit side name
NAMES = {
    ("av", 1): ("Avenue under a road bridge", "Avenida bajo un puente de carretera"),
    ("av", 2): ("Avenue under a rail viaduct", "Avenida bajo un viaducto ferroviario"),
    ("bvo", 1): ("Boulevard under a road bridge", "Bulevar bajo un puente de carretera"),
    ("bvo", 2): ("Boulevard under a rail viaduct", "Bulevar bajo un viaducto ferroviario"),
    ("bvm", 1): ("Boulevard under a road bridge", "Bulevar bajo un puente de carretera"),
    ("bvm", 2): ("Boulevard under a rail viaduct", "Bulevar bajo un viaducto ferroviario"),
}


def road_under_kind(entry):
    """the kind of the road-under crossing of a LOOKS entry (0 road deck, 1 rail deck), None = it has none"""
    look, base, axis, dnet, dst, maxd, tier = entry
    if dnet == 1:
        return 0 if dst == 0 else None
    return 1


def slots():
    """[(slot, e, kind, drop, m)] of every road-under crossing, in the fixed slot layout"""
    out, ja, jb = [], 0, 0
    for e, entry in enumerate(U.LOOKS):
        k = road_under_kind(entry)
        if k is None:
            continue
        look, base, axis, dnet, dst, maxd, tier = entry
        if tier == "A":
            for d in range(0, maxd + 1):
                for m in range(4):
                    out.append((16 * ja + 4 * d + m, e, k, d, m))
            ja += 1
        else:
            for d in U.tier_drops(tier, maxd):
                out.append((TIER_A_SLOTS + 4 * jb + d, e, k, d, 0))
            jb += 1
    assert ja == 18, "tier A road-under looks moved (%d): the slot layout is fixed" % ja
    return out


def twin_id(slot, t):
    return BASE_ID + 5 * slot + t


def median_sides(uaxis):
    """world side of the median (avenue) / inner side (boulevard outer) of the low and high cell across a band whose
    road runs along uaxis (0 x, 1 z): along z the low cell is x- (median E), along x the low cell is z- (median S)"""
    return (1, 3) if uaxis == 1 else (2, 0)


class Surface:
    def __init__(self, rows, row):
        from bvxing_paint import Section
        self.sec, self.row = Section(rows), row

    def colour(self, z, r, wx, wz):
        x = (wx % 1.0) * 256.0
        return self.sec.colour_at(z, r, min(255.5, max(0.5, x)), wx, self.row * 256.0 + (wz % 1.0) * 256.0, lines=True)


def paint_surfaces(cache):
    from diagave_paint import paint_cell
    out = {}
    for name, (rows, row) in SURF.items():
        d = os.path.join(cache, name)
        ap = os.path.join(d, "anchors.json")
        if not os.path.isfile(ap):
            anc = paint_cell(Surface(rows, row), (0, 0), d)
            json.dump(anc, open(ap, "w"), indent=1)
        anc = json.load(open(ap))
        out[name] = {(z, r): (Image.open(os.path.join(d, netart.frame_name(z, r))).convert("RGBA"),
                              tuple(anc[netart.frame_name(z, r)])) for z in range(5) for r in range(4)}
    return out


# lane curves (shapes from the grant's spare, 39840..39843; a library holds each shape at 4 rotations, key = shape * 256 +
# rotation). The stock library has the straight lanes of a two-way road only (one direction per slot, mirrored in
# English-UK); a one-way row drives both slots the same way. W@80 and W@175 at their 4 rotations give all 8 straight
# lanes (positions 80 / 175, 4 directions) in every language (English-UK writes a curve reversed, the reverse set is
# the other shape's rotations). The boulevard middle row's third lanes at 14 / 241: E@14 and W@14 (rotation 2 gives
# 241). The same as avcore's 23600 / 23603 and bvlanes' 24000 / 24001, which live in their own packages.
CURVE_W80, CURVE_W175, CURVE_E14, CURVE_W14 = 39840, 39841, 39842, 39843


def _curve(shape, a, b):
    return {"shape": shape, "pts": [[round(a[0] + (b[0] - a[0]) * i / 8.0), 0, round(a[1] + (b[1] - a[1]) * i / 8.0)]
                                    for i in range(9)]}


def row_curves(surf):
    if surf == "bvm":
        return [_curve(CURVE_E14, (0, 14), (255, 14)), _curve(CURVE_W14, (255, 14), (0, 14))]
    return [_curve(CURVE_W80, (255, 80), (0, 80)), _curve(CURVE_W175, (255, 175), (0, 175))]


def lane_points(d, p):
    """one lane at position p (0..255 across) travelling toward world side d, flat: [from, to] as [x, z]"""
    if d == 0:
        return [p, 255], [p, 0]
    if d == 2:
        return [p, 0], [p, 255]
    if d == 1:
        return [0, p], [255, p]
    return [255, p], [0, p]


def spec_kind0(vid, axis, surf, d, ped):
    """a twin of a road-under-road-deck crossing (state 0 = world): the deck's two straight lanes along its axis (as
    ub_art.same_spec), the row's lanes across it (one-way toward d, or the boulevard middle's 14 / 241 pair), the deck
    axis straight both ways and the row straight only, no turn between the levels"""
    deck = ([{"from": "x- 1", "to": "x+ 1", "path": 512}, {"from": "x+ 2", "to": "x- 2", "path": 256}] if axis == 0 else
            [{"from": "z+ 1", "to": "z- 1", "path": 257}, {"from": "z- 2", "to": "z+ 2", "path": 259}])
    dk = [["x-", "x+"], ["x+", "x-"]] if axis == 0 else [["z-", "z+"], ["z+", "z-"]]
    if surf == "bvm":
        if axis == 1:                               # row along x: canonical middle lanes
            ln = [([0, 14], [255, 14]), ([255, 241], [0, 241])]
        else:                                       # row along z: canonical turned one state, (x, z) -> (255 - z, x)
            ln = [([241, 0], [241, 255]), ([14, 255], [14, 0])]
        under = [{"from": a, "to": b, "uk_keep": True} for a, b in ln]
        uk = [["z-", "z+"], ["z+", "z-"]] if axis == 0 else [["x-", "x+"], ["x+", "x-"]]
        low = dk + uk
        high = dk + uk
        what = "the boulevard middle row's third lanes 14 / 241 (bvl_20701) across"
    else:
        under = []
        for p in (80, 175):
            a, b = lane_points(d, p)
            under.append({"from": a, "to": b, "uk_keep": True})
        ex, en = SIDE[d], SIDE[(d + 2) & 3]
        low = dk + [[en, ex]]
        high = dk + [[ex, en]]
        what = "one-way lanes 80 / 175 toward side %d across (AVENUE_LANES.md 2)" % d
    return {
        "piece": vid, "states": [0, 1, 2, 3], "flag": 1,
        "_comment": "ubav_art.py (avunder): %s under a road deck along %s: the deck's straight lanes (ub_art same_spec) "
                    "and %s; straight only, no turn between the levels. Row lanes right-hand in every language "
                    "(uk_keep)." % ("boulevard middle row" if surf == "bvm" else "one-way row", "xz"[axis], what),
        "vehicle": {"class": "car", "lanes": deck + under},
        "pedestrian": ped,
        "connects": {"road": {"low": low, "high": high}},
        "curves": row_curves(surf),
    }


def spec_kind1(vid, examples, surf, side):
    """a twin of a road-under-rail-deck crossing (variant of 69, road along x at state 0): the lanes of the stock-crossing
    twins already shipped (AVL 21710 / 21711, BV 20769 / 20770 / 20771) under this id"""
    if surf == "av":
        src = os.path.join(examples, "avenue_lanes", "avl_%d.lanes.json" % (21710 if side == 1 else 21711))
    elif surf == "bvo":
        src = os.path.join(examples, "boulevard", "bvr_%d.lanes.json" % (20769 if side == 1 else 20770))
    else:
        src = os.path.join(examples, "boulevard", "bvr_20771.lanes.json")
    sp = json.load(open(src, encoding="utf-8"))
    sp["piece"] = vid
    sp["curves"] = row_curves(surf)
    sp["_comment"] = "ubav_art.py (avunder): row under a rail viaduct deck, the lanes of %s under this id" % \
        os.path.basename(src).split(".")[0]
    return sp


def build(examples, game_dir, only=None, looks=None, sheet=None):
    F = U.Frames(examples)
    bu = json.load(open(os.path.join(examples, "bridge_underpass", "manifest.json"), encoding="utf-8"))
    bu_ids = {v["id"]: v for v in bu["variants"]}
    ped = U.same_spec(0)["pedestrian"]
    cache = os.path.join(examples, "avenue_underpass", "art", "_surfaces")   # gitignored, as the art
    surf = paint_surfaces(cache)
    previews = []
    for pname, want in PACKS.items():
        if only and pname != only:
            continue
        pack = os.path.join(examples, pname)
        os.makedirs(pack, exist_ok=True)
        variants, lanes, avl, bvr, spb, ubv = [], [], [], [], [], []
        written = set()
        for old in os.listdir(pack):                     # specs of an earlier run
            if old.startswith("ubav_") and old.endswith(".lanes.json"):
                os.remove(os.path.join(pack, old))
        for slot, e, kind, drop, m in slots():
            look, base, axis, dnet, dst, maxd, tier = U.LOOKS[e]
            drops = want.get(tier, "none")
            if drops == "none" or (drops is not None and drop not in drops):
                continue
            if looks and look not in looks:
                continue
            forms = F.forms.get(look, {}) if tier in U.FORMS_TIERS else {}
            if m and m not in forms:
                continue
            cid = U.crossing_id(e, kind, drop, m)
            if cid not in bu_ids:
                raise SystemExit("crossing %d (look %d, drop %d, form %d) is not in bridge_underpass" % (cid, look, drop, m))
            cbase = bu_ids[cid]["base"]
            st = dst if kind == 0 else (axis ^ (dnet == 2))
            uaxis = 1 - axis
            src = look if m == 0 else forms[m]
            l0, l1 = F.get(src, 0), F.get(src, 1)
            ms = median_sides(uaxis)
            for t, (sname, lh) in enumerate(TWINS):
                vid = twin_id(slot, t)
                q = uaxis if sname == "bvm" else ms[lh]
                d = None if sname == "bvm" else (q + 3) & 3            # travel side of the half (11204 rule)
                side = 4 if sname == "bvm" else (d - st) & 3           # lanes' side at the twin's state 0
                adir = os.path.join(pack, "art", str(vid))
                os.makedirs(adir, exist_ok=True)
                anchors = {"_note": "ubav_art.py: %s %s under %s %d (axis %d, state %d), drop %d, crossing %d state %d" %
                           (sname, "middle" if lh is None else ("low", "high")[lh], "form" if m else "deck", src, axis,
                            dst, drop, cid, st)}
                for z in range(5):
                    for r in range(4):
                        sd = (dst + r - st) & 3
                        su = (q + r - st) & 3
                        dfr = l0[(z, sd)]
                        img, LT = U.compose([(surf[sname][(z, su)][0], surf[sname][(z, su)][1], 0),
                                             (dfr[0], dfr[1], drop << z)])
                        img.save(os.path.join(adir, netart.frame_name(z, r)))
                        anchors[netart.frame_name(z, r)] = list(LT)
                        if (z, sd) in l1:
                            im1, LT1 = U.compose([(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])
                            im1.save(os.path.join(adir, netart.frame_name(z, r, 1)))
                            anchors[netart.frame_name(z, r, 1)] = list(LT1)
                        if sheet and z == 3 and m == 0 and drop == 2 and r in (0, 1):
                            previews.append((vid, r, img, LT, (z, sd) in l1 and U.compose(
                                [(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])))
                json.dump(anchors, open(os.path.join(adir, "anchors.json"), "w", newline="\n"), indent=1)
                en, es = NAMES[(sname, dnet)]
                variants.append({"id": vid, "base": cbase, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                                 "art": {"from": cbase, "png_dir": "art/%d" % vid, "first_pass": False},
                                 "trblkatt": "copy_base"})
                # one spec file per lane layout, shared by every twin with it (netpack_lanes.compile_entries sets each
                # entry's piece): 20 files instead of one per twin
                if kind == 0:
                    spec = "ubav_road_deck_%s_%s.lanes.json" % ("xz"[axis], sname if sname == "bvm" else "%s_d%d" % (sname, d))
                else:
                    spec = "ubav_rail_deck_%s_%s.lanes.json" % ("xz"[axis], sname if sname == "bvm" else "%s_s%d" % (sname, side))
                if spec not in written:
                    sp = spec_kind0(0, axis, sname, d, ped) if kind == 0 else spec_kind1(0, examples, sname, side)
                    sp.pop("piece", None)
                    json.dump(sp, open(os.path.join(pack, spec), "w", newline="\n"), indent=1)
                    written.add(spec)
                lanes.append({"piece": vid, "spec": spec})
                if sname == "av":
                    avl.append("avlx %d %d %d %d" % (vid, cbase, side, cid))
                else:
                    bvr.append("bvu %d %d %d %d" % (vid, cbase, side, cid))
                ubv.append("ubv %d %d %d" % (vid, cid, t))
                if m:
                    spb.append("spb %d %d %d %s" % (vid, twin_id(slot - m, t), m, "x" if axis == 0 else "z"))
            print("%s: slot %d look %d kind %d drop %d form %d -> %d..%d" % (pname, slot, look, kind, drop, m,
                                                                            twin_id(slot, 0), twin_id(slot, 4)), flush=True)
        man = {
            "netpack": 1,
            "lang_twin": True,
            "name": pname,
            "version": "0.1.0",
            "author": "netmod (stream avunder)",
            "description": ("Avenue and boulevard rows under bridge decks: one-way twins of every bridge_underpass "
                            "road-under crossing (%s), drawn as the deck over the avenue / boulevard lanes and painted "
                            "median, with the row's one-way lanes (the boulevard middle row's third lanes). Variants of "
                            "the crossing's base (the deck piece, or the level crossing 69 under a rail viaduct): without "
                            "the mod the stock piece. sc3netmod AVL / BV write them on an avenue / boulevard band "
                            "through a bridge (SC3NETMOD_AVUNDER=0: off). Needs bridge_underpass 0.5.0. Art built by "
                            "`py -3.12 ubav_art.py <examples> --game <tree>` (not shipped)." %
                            ("drops 2 and 3 of the release looks and both drops of the stock long / arch looks"
                             if pname == "avenue_underpass" else "drops 0 and 1 of the release looks, optional")),
            "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
            "variants": sorted(variants, key=lambda v: v["id"]),
            "lanes": sorted(lanes, key=lambda l: l["piece"]),
            "avenue_lines": avl,
            "boulevard_slope_lines": bvr,
            "onepiece_lines": spb,
            "underpass_lines": ubv,
        }
        json.dump(man, open(os.path.join(pack, "manifest.json"), "w", newline="\n"), indent=1, ensure_ascii=False)
        print("%s: %d variants, %d avlc, %d bvr, %d spb, %d ubv -> %s" % (pname, len(variants), len(avl), len(bvr),
                                                                       len(spb), len(ubv), pack), flush=True)
    if sheet and previews:
        W, H = 180, 200
        cols = 10
        rows = (len(previews) + cols - 1) // cols
        sh = Image.new("RGBA", (W * cols, H * rows), (54, 88, 54, 255))
        for i, (vid, r, img, (L, T), l1c) in enumerate(previews):
            ox, oy = (i % cols) * W + 50, (i // cols) * H + 130
            sh.alpha_composite(img, (ox - L, oy - T))
            if l1c:
                sh.alpha_composite(l1c[0], (ox - l1c[1][0], oy - l1c[1][1]))
        sh.save(sheet)
        print("sheet -> %s" % sheet)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("examples")
    ap.add_argument("--game", required=True)
    ap.add_argument("--only")
    ap.add_argument("--looks")
    ap.add_argument("--sheet")
    a = ap.parse_args()
    netart.set_game(os.path.abspath(a.game))
    build(os.path.abspath(a.examples), a.game, a.only, set(int(x) for x in a.looks.split(",")) if a.looks else None,
          a.sheet)
