#!/usr/bin/env python3
r"""mu_art.py - crossings under the six optional material bridge looks and the stock arch / long one-piece crossing
forms (stream matunder, round 2026-12-11, owner item 8 "can you work on the known issues?").

Known issues of the sc3mods-2026-12-10 post this kit closes:
  (a) "The six optional material looks in extras\bridge_looks still refuse a road or avenue under them, with the
      reason": sc3netmod UNDER finds the material deck (a variant of a stock deck, so it IS in the deck table) but no
      `ubx` line has its look, so fbx_check refuses with r_ulook.
  (b) "A one-piece avenue bridge in the arch or long suspension look shows the plain deck on a cell where a road passes
      under it": bridge_underpass 0.5.0 ships the stock arch / long crossings (tier B) without one-piece forms.

No sc3netmod change: every rule is in the tables (ubx / ubp / ubv / spb / avlx / bvu lines), as in bridge_underpass 0.5.0
and avenue_underpass 0.1.0. The art is drawn exactly as ub_art.py (single crossings, trimmed columns) and ubav_art.py
(avenue / boulevard twins) draw theirs, from the material look's own frames (its package png_dir) and its own forms.

Packages (one per material look, installed after that look's bridge_mat_* package into its extras tree, so the main zip
does not grow; plus one for the stock looks):
  bridge_mat_<look>_under   for every deck piece of the look (10, the long look's 9 mirrored halves at state 2 too):
                            road and rail under at the drops the stock family ships for tier B (suspension and arch 2 / 3,
                            long 1 / 2; the UBADJ cut / fill reaches 0..5 / 0..4 units), with the look's one-piece forms;
                            the avenue / boulevard twins (t 0..4) of every road-under crossing at drop 2 (the level case,
                            forced deck = ground - 2) with the forms; the look's columns trimmed at cut 1..3 (no forms)
  bridge_underpass_forms    the stock arch / long tier B crossings' one-piece forms (both drops, road and rail under)
                            and their avenue / boulevard twins at drop 2

Ids (grant 40000..42999, NETPACK.md 11; slots never move, append-only):
  material look block B (MAT below): entry e of the look's state-0 decks (STATE0 order), kind k (0 road under, 1 rail
  under), drop index di (0 / 1 = the family's two drops), form m (0 look, 1..3):
      crossing           B + 16 e + 8 k + 4 di + m                                   (10 entries: 160)
      long, state 2      B + 160 + 8 s + 4 di + m       (kind 1 only, s = STATE2 index, 9 entries: 72)
      twin               TW + 20 e + 5 m + t            (TW = B + 160, long B + 232; drop 2 only: 200)
      trimmed column     TW + 200 + 3 p + cut - 1       (p = column index, cut 1..3, no forms)
  stock forms (FORMS_BASE): i0 = index among the tier B state-0 LOOKS entries (20), i2 among the state-2 ones (9):
      crossing form      42380 + 12 i0 + 6 k + 3 di + m - 1                          (240)
      state-2 form       42620 + 6 i2 + 3 di + m - 1                                 (54)
      twin of a form     42674 + 15 i0 + 5 (m - 1) + t  (drop 2)                     (300)
  Free: 42974..42999 and the block tails (see the printout).

  py -3.12 mu_art.py <examples dir> --game <tree> [--only <package>] [--sheet out.png]
Game art: the art/ folders are built from the game's and the packages' frames and are never committed or shipped.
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
import ubav_art as V  # noqa: E402

# material looks: package -> (block start, family). Order = the bridgemat packages' id blocks (31200, 31300, ...).
MAT = [
    ("bridge_mat_long_grey", 40000, "long"), ("bridge_mat_long_green", 40440, "long"),
    ("bridge_mat_susp_concrete", 40880, "susp"), ("bridge_mat_susp_redbrick", 41250, "susp"),
    ("bridge_mat_arch_steel", 41620, "arch"), ("bridge_mat_arch_green", 42000, "arch"),
]
BLOCK_END = {40000: 40440, 40440: 40880, 40880: 41250, 41250: 41620, 41620: 42000, 42000: 42380}
FORMS_BASE, FORMS_END = 42380, 43000
# per family: the stock deck bases in ub_art.LOOKS order (state-0 entries), the drops of the single crossings (as tier B
# ships them: ub_art.tier_drops("B", maxd)), the twin drop, the column bases
FAM = {
    "susp": ([88, 11271, 11268, 11269, 82, 81, 11270, 11272, 11274, 11273], (2, 3), 2, [83, 11275]),
    "arch": ([18069, 18059, 18061, 18063, 18065, 18070, 18060, 18062, 18064, 18066], (2, 3), 2,
             [18057, 18067, 18058, 18068]),
    "long": ([11266, 11301, 11302, 11303, 11304, 16048, 16050, 16051, 16052, 16053], (1, 2), 2, [11300, 16049]),
}
LONG_STATE2 = [11301, 11302, 11303, 11304, 16048, 16050, 16051, 16052, 16053]   # ub_art.LOOKS state-2 entries
TWIN_DROP = 2
CUTS = (1, 2, 3)
MAT_NAME = {"long": ("long suspension", "puente colgante largo"), "susp": ("suspension", "puente colgante"),
            "arch": ("arch", "puente de arco")}


def stock_entry(base, dst):
    """the ub_art.LOOKS entry of a stock deck at state dst"""
    for e, ent in enumerate(U.LOOKS):
        if ent[0] == base and ent[1] == base and ent[4] == dst:
            return e, ent
    raise SystemExit("no LOOKS entry for %d state %d" % (base, dst))


def load_mat(examples, name):
    m = json.load(open(os.path.join(examples, name, "manifest.json"), encoding="utf-8"))
    forms, axis_of, form_ids = {}, {}, set()
    for ln in m.get("onepiece_lines", []):
        t = ln.split()
        form_ids.add(int(t[1]))
        if int(t[3]) not in (1, 2, 3):     # bvdeck's one-way forms (masks 4..8): no crossing forms (a bridge with a
            continue                        # crossing stays in merge mode, owb_group_forms)
        forms.setdefault(int(t[2]), {})[int(t[3])] = int(t[1])
        axis_of[int(t[2])] = t[4]
    look_of = {}                                   # stock base -> the material look (not a form)
    for v in m["variants"]:
        if v["id"] in form_ids:
            continue
        if v["base"] in look_of:
            raise SystemExit("%s: two looks on base %d" % (name, v["base"]))
        look_of[v["base"]] = v["id"]
    return m, look_of, forms, axis_of


class Art:
    def __init__(self, examples):
        self.F = U.Frames(examples)
        self.under = {U.ROAD_STRAIGHT: self.F.get(U.ROAD_STRAIGHT, 0), U.RAIL_STRAIGHT: self.F.get(U.RAIL_STRAIGHT, 0)}
        self.surf = V.paint_surfaces(os.path.join(examples, "avenue_underpass", "art", "_surfaces"))
        self.previews = []

    def crossing(self, d, src, upiece, dst, st, uaxis, drop, note):
        os.makedirs(d, exist_ok=True)
        anchors = {"_note": note}
        l0, l1 = self.F.get(src, 0), self.F.get(src, 1)
        for z in range(5):
            for r in range(4):
                sd = (dst + r - st) & 3
                su = (uaxis + r - st) & 3
                dfr = l0[(z, sd)]
                ufr = self.under[upiece][(z, su)]
                img, LT = U.compose([(ufr[0], ufr[1], 0), (dfr[0], dfr[1], drop << z)])
                img.save(os.path.join(d, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
                if (z, sd) in l1:
                    im1, LT1 = U.compose([(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])
                    im1.save(os.path.join(d, netart.frame_name(z, r, 1)))
                    anchors[netart.frame_name(z, r, 1)] = list(LT1)
        json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)

    def twin(self, d, src, sname, q, dst, st, drop, note, prev=None):
        os.makedirs(d, exist_ok=True)
        anchors = {"_note": note}
        l0, l1 = self.F.get(src, 0), self.F.get(src, 1)
        for z in range(5):
            for r in range(4):
                sd = (dst + r - st) & 3
                su = (q + r - st) & 3
                dfr = l0[(z, sd)]
                img, LT = U.compose([(self.surf[sname][(z, su)][0], self.surf[sname][(z, su)][1], 0),
                                     (dfr[0], dfr[1], drop << z)])
                img.save(os.path.join(d, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
                l1c = None
                if (z, sd) in l1:
                    im1, LT1 = U.compose([(l1[(z, sd)][0], l1[(z, sd)][1], drop << z)])
                    im1.save(os.path.join(d, netart.frame_name(z, r, 1)))
                    anchors[netart.frame_name(z, r, 1)] = list(LT1)
                    l1c = (im1, LT1)
                if prev is not None and z == 3 and r in (0, 1):
                    self.previews.append((prev, img, LT, l1c))
        json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)

    def trim(self, d, src, cut, note):
        os.makedirs(d, exist_ok=True)
        anchors = {"_note": note}
        l0, l1 = self.F.get(src, 0), self.F.get(src, 1)
        for z in range(5):
            for r in range(4):
                if (z, r) not in l0:
                    continue
                img, LT = l0[(z, r)]
                U.trim_frame(img, LT, z, cut).save(os.path.join(d, netart.frame_name(z, r)))
                anchors[netart.frame_name(z, r)] = list(LT)
                if (z, r) in l1:
                    l1[(z, r)][0].save(os.path.join(d, netart.frame_name(z, r, 1)))
                    anchors[netart.frame_name(z, r, 1)] = list(l1[(z, r)][1])
        json.dump(anchors, open(os.path.join(d, "anchors.json"), "w", newline="\n"), indent=1)


class Pack:
    """one package's tables, written as ub_art / ubav_art write theirs"""

    def __init__(self, path, examples):
        self.path, self.examples = path, examples
        os.makedirs(path, exist_ok=True)
        for old in os.listdir(path):
            if old.endswith(".lanes.json"):
                os.remove(os.path.join(path, old))
        self.variants, self.lanes, self.spb, self.ul, self.avl, self.bvr = [], [], [], [], [], []
        self.ids, self.written = set(), set()
        self.ped = U.same_spec(0)["pedestrian"]

    def add(self, vid, base, name, net="ROAD", art_from=None):
        if vid in self.ids:
            raise SystemExit("id %d twice" % vid)
        self.ids.add(vid)
        self.variants.append({"id": vid, "base": base, "network": net, "name": {"*": name[0], "ENGLISH": name[1]},
                              "art": {"from": art_from or base, "png_dir": "art/%d" % vid, "first_pass": False},
                              "trblkatt": "copy_base"})

    def lane(self, vid, spec, make):
        if spec not in self.written:
            sp = make()
            sp.pop("piece", None)
            json.dump(sp, open(os.path.join(self.path, spec), "w", newline="\n"), indent=1)
            self.written.add(spec)
        self.lanes.append({"piece": vid, "spec": spec})

    def twin_lines(self, vid, cbase, cid, t, side, sname):
        if sname == "av":
            self.avl.append("avlx %d %d %d %d" % (vid, cbase, side, cid))
        else:
            self.bvr.append("bvu %d %d %d %d" % (vid, cbase, side, cid))
        self.ul.append("ubv %d %d %d" % (vid, cid, t))

    def save(self, name, version, desc):
        man = {"netpack": 1, "lang_twin": True, "name": name, "version": version,
               "author": "netmod (stream matunder)", "description": desc,
               "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
               "variants": sorted(self.variants, key=lambda v: v["id"]),
               "lanes": sorted(self.lanes, key=lambda l: l["piece"])}
        if self.avl:
            man["avenue_lines"] = self.avl
        if self.bvr:
            man["boulevard_slope_lines"] = self.bvr
        man["onepiece_lines"] = self.spb
        man["underpass_lines"] = self.ul
        json.dump(man, open(os.path.join(self.path, "manifest.json"), "w", newline="\n"), indent=1, ensure_ascii=False)
        print("%s: %d variants (%d..%d), %d ubx/ubp/ubv, %d spb, %d avlx, %d bvu" % (
            name, len(self.variants), min(self.ids), max(self.ids), len(self.ul), len(self.spb), len(self.avl),
            len(self.bvr)), flush=True)


def twins_of(A, P, cid, cbase, src, axis, dst, drop, idfn, note, spb_of=None, prev=False):
    """the five one-way twins of road-under crossing cid (src = the deck look or form whose frames it shows):
    idfn(t) -> twin id; spb_of(t) -> (twin look id, mask, axis) when this is a form"""
    st = dst                      # a road under a road deck is written at the deck's state
    uaxis = 1 - axis
    ms = V.median_sides(uaxis)
    for t, (sname, lh) in enumerate(V.TWINS):
        vid = idfn(t)
        q = uaxis if sname == "bvm" else ms[lh]
        d = None if sname == "bvm" else (q + 3) & 3
        side = 4 if sname == "bvm" else (d - st) & 3
        A.twin(os.path.join(P.path, "art", str(vid)), src, sname, q, dst, st, drop,
               "mu_art.py: %s %s under %d (axis %d, state %d), drop %d, crossing %d" %
               (sname, "middle" if lh is None else ("low", "high")[lh], src, axis, dst, drop, cid),
               prev=vid if prev else None)
        P.add(vid, cbase, V.NAMES[(sname, 1)])
        spec = "mu_road_deck_%s_%s.lanes.json" % ("xz"[axis], sname if sname == "bvm" else "%s_d%d" % (sname, d))
        P.lane(vid, spec, lambda: V.spec_kind0(0, axis, sname, d, P.ped))
        P.twin_lines(vid, cbase, cid, t, side, sname)
        if spb_of:
            tl, m, ax = spb_of(t)
            P.spb.append("spb %d %d %d %s" % (vid, tl, m, ax))


def build_mat(A, examples, name, B, fam, prev=False):
    man, look_of, forms, axis_of = load_mat(examples, name)
    bases, drops, tdrop, cols = FAM[fam]
    P = Pack(os.path.join(examples, name + "_under"), examples)
    nm = MAT_NAME[fam]
    is_long = fam == "long"
    TW = B + (232 if is_long else 160)
    for e, base in enumerate(bases):
        look = look_of[base]
        _, ent = stock_entry(base, 0)
        _, _, axis, dnet, _, _, _ = ent
        fl = forms.get(look, {})
        if sorted(fl) != [1, 2, 3]:
            raise SystemExit("%s: look %d has forms %s" % (name, look, sorted(fl)))
        ax = axis_of[look]
        for k in (0, 1):
            upiece = U.ROAD_STRAIGHT if k == 0 else U.RAIL_STRAIGHT
            st = 0 if k == 0 else axis
            en, es = U.NAMES[(k, 1)]
            for di, drop in enumerate(drops):
                for m in (0, 1, 2, 3):
                    vid = B + 16 * e + 8 * k + 4 * di + m
                    src = look if m == 0 else fl[m]
                    A.crossing(os.path.join(P.path, "art", str(vid)), src, upiece, 0, st, 1 - axis, drop,
                               "mu_art.py: %d under %s %d (axis %d, state 0), drop %d, crossing state %d" %
                               (upiece, "form" if m else "deck", src, axis, drop, st))
                    P.add(vid, base if k == 0 else 69, ("%s (%s)" % (en, nm[0]), "%s (%s)" % (es, nm[1])), art_from=base)
                    if k == 0:
                        P.lane(vid, "mu_under_road.lanes.json", lambda: U.same_spec(0))
                    if m:
                        P.spb.append("spb %d %d %d %s" % (vid, B + 16 * e + 8 * k + 4 * di, m, ax))
                P.ul.append("ubx %d %d 0 %d %d" % (B + 16 * e + 8 * k + 4 * di, look, 2 if k else 1, drop))
        # twins of the road-under crossing at the twin drop, with the forms
        di = drops.index(tdrop)
        for m in (0, 1, 2, 3):
            cid = B + 16 * e + 4 * di + m
            src = look if m == 0 else fl[m]
            twins_of(A, P, cid, base, src, axis, 0, tdrop, lambda t, m=m: TW + 20 * e + 5 * m + t,
                     "x", spb_of=(lambda t, m=m: (TW + 20 * e + t, m, ax)) if m else None,
                     prev=prev and m == 0 and e in (0, 5))
        print("%s: look %d (base %d) done" % (name, look, base), flush=True)
    if is_long:
        for s, base in enumerate(LONG_STATE2):
            look = look_of[base]
            _, ent = stock_entry(base, 2)
            axis = ent[2]
            fl, ax = forms[look], axis_of[look]
            en, es = U.NAMES[(1, 1)]
            for di, drop in enumerate(drops):
                for m in (0, 1, 2, 3):
                    vid = B + 160 + 8 * s + 4 * di + m
                    src = look if m == 0 else fl[m]
                    A.crossing(os.path.join(P.path, "art", str(vid)), src, U.RAIL_STRAIGHT, 2, axis, 1 - axis, drop,
                               "mu_art.py: rail under %s %d (axis %d, state 2), drop %d, crossing state %d" %
                               ("form" if m else "deck", src, axis, drop, axis))
                    P.add(vid, 69, ("%s (%s)" % (en, nm[0]), "%s (%s)" % (es, nm[1])), art_from=base)
                    if m:
                        P.spb.append("spb %d %d %d %s" % (vid, B + 160 + 8 * s + 4 * di, m, ax))
                P.ul.append("ubx %d %d 2 2 %d" % (B + 160 + 8 * s + 4 * di, look, drop))
    for p, cbase in enumerate(cols):
        look = look_of[cbase]
        for cut in CUTS:
            vid = TW + 200 + 3 * p + cut - 1
            A.trim(os.path.join(P.path, "art", str(vid)), look, cut,
                   "mu_art.py: column %d trimmed %d units above its height" % (look, cut))
            P.add(vid, cbase, U.PIER_NAME)
            P.ul.append("ubp %d %d %d" % (vid, look, cut))
    if max(P.ids) >= BLOCK_END[B]:
        raise SystemExit("%s: id %d past its block" % (name, max(P.ids)))
    look_name = man["variants"][0]["name"]["*"]
    P.save(name + "_under", "0.1.0",
           "Roads, rail lines, avenues and boulevards under the optional bridge look '%s' (package %s): crossing "
           "pieces on its deck cells (road and rail under, drops %d and %d, with the look's one-piece forms), the "
           "avenue / boulevard one-way twins of the road-under crossings at drop %d (with the forms), and its columns "
           "trimmed at the ground beside a crossing. Variants of the stock deck / level crossing 69 / stock column: "
           "without the mod the stock piece. Install after %s, bridge_underpass 0.5.0 and avenue_underpass 0.1.0. "
           "sc3netmod FORCEBRIDGE UNDER and AVL / BV write them (no code change: ubx / ubp / ubv / spb / avlx / bvu "
           "lines). Art built by `py -3.12 mu_art.py <examples> --game <tree>` (not shipped)." %
           (look_name, name, drops[0], drops[1], tdrop, name))
    return P


def build_forms(A, examples, prev=False):
    F = A.F
    bu = {v["id"]: v for v in json.load(open(os.path.join(examples, "bridge_underpass", "manifest.json"),
                                             encoding="utf-8"))["variants"]}
    P = Pack(os.path.join(examples, "bridge_underpass_forms"), examples)
    slot_of = {}                                       # (e, drop) -> avenue_underpass slot (tier B, m 0)
    for slot, e, kind, drop, m in V.slots():
        slot_of[(e, drop)] = slot
    i0 = i2 = 0
    for e, (look, base, axis, dnet, dst, maxd, tier) in enumerate(U.LOOKS):
        if tier != "B":
            continue
        fl = {m: v for m, v in F.forms.get(look, {}).items() if m in (1, 2, 3)}   # not bvdeck's one-way masks 4..8
        if sorted(fl) != [1, 2, 3]:
            raise SystemExit("stock look %d has forms %s" % (look, sorted(fl)))
        ax = F.form_axis[look]
        drops = list(U.tier_drops(tier, maxd))
        kinds = (0, 1) if dst == 0 else (1,)
        for k in kinds:
            upiece = U.ROAD_STRAIGHT if k == 0 else U.RAIL_STRAIGHT
            st = dst if k == 0 else axis
            en, es = U.NAMES[(k, 1)]
            for di, drop in enumerate(drops):
                c0 = U.crossing_id(e, k, drop, 0)
                if c0 not in bu:
                    raise SystemExit("crossing %d (look %d, kind %d, drop %d) not in bridge_underpass" % (c0, look, k, drop))
                for m in (1, 2, 3):
                    vid = (FORMS_BASE + 12 * i0 + 6 * k + 3 * di + m - 1) if dst == 0 else \
                        (FORMS_BASE + 240 + 6 * i2 + 3 * di + m - 1)
                    A.crossing(os.path.join(P.path, "art", str(vid)), fl[m], upiece, dst, st, 1 - axis, drop,
                               "mu_art.py: %d under form %d of %d (axis %d, state %d), drop %d, crossing state %d" %
                               (upiece, fl[m], look, axis, dst, drop, st))
                    P.add(vid, bu[c0]["base"], (en, es), art_from=bu[c0]["art"]["from"])
                    if k == 0:
                        P.lane(vid, "mu_under_road.lanes.json", lambda: U.same_spec(0))
                    P.spb.append("spb %d %d %d %s" % (vid, c0, m, ax))
        if dst == 0:                                   # twins of the road-under forms at drop 2
            c0 = U.crossing_id(e, 0, TWIN_DROP, 0)
            slot = slot_of[(e, TWIN_DROP)]
            di = drops.index(TWIN_DROP)
            for m in (1, 2, 3):
                cid = FORMS_BASE + 12 * i0 + 3 * di + m - 1
                twins_of(A, P, cid, bu[c0]["base"], fl[m], axis, dst, TWIN_DROP,
                         lambda t, m=m: FORMS_BASE + 294 + 15 * i0 + 5 * (m - 1) + t, "x",
                         spb_of=lambda t, m=m: (V.twin_id(slot, t), m, ax), prev=prev and m == 1 and i0 in (0, 10))
            i0 += 1
        else:
            i2 += 1
        print("forms: look %d state %d done" % (look, dst), flush=True)
    if max(P.ids) >= FORMS_END:
        raise SystemExit("forms past the grant: %d" % max(P.ids))
    P.save("bridge_underpass_forms", "0.1.0",
           "One-piece forms of the bridge_underpass crossings under the game's own arch and long suspension looks "
           "(road and rail under, both drops bridge_underpass 0.5.0 ships for them) and the avenue / boulevard one-way "
           "twins of the road-under forms at drop 2: a road, avenue or boulevard under a one-piece arch / long avenue "
           "bridge keeps the one-piece look on the crossing cell. Variants of the stock deck / 69: without the mod the "
           "stock piece. Needs bridge_onepiece, bridge_underpass 0.5.0 and avenue_underpass 0.1.0. Art built by "
           "`py -3.12 mu_art.py <examples> --game <tree> --only bridge_underpass_forms` (not shipped).")
    return P


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("examples")
    ap.add_argument("--game", required=True)
    ap.add_argument("--only")
    ap.add_argument("--sheet")
    a = ap.parse_args()
    netart.set_game(os.path.abspath(a.game))
    ex = os.path.abspath(a.examples)
    A = Art(ex)
    for name, B, fam in MAT:
        if a.only and a.only not in (name, name + "_under"):
            continue
        build_mat(A, ex, name, B, fam, prev=bool(a.sheet))
    if not a.only or a.only == "bridge_underpass_forms":
        build_forms(A, ex, prev=bool(a.sheet))
    if a.sheet and A.previews:
        W, H = 180, 200
        cols = 10
        rows = (len(A.previews) + cols - 1) // cols
        sh = Image.new("RGBA", (W * cols, H * rows), (54, 88, 54, 255))
        for i, (vid, img, (L, T), l1c) in enumerate(A.previews):
            ox, oy = (i % cols) * W + 50, (i // cols) * H + 130
            sh.alpha_composite(img, (ox - L, oy - T))
            if l1c:
                sh.alpha_composite(l1c[0], (ox - l1c[1][0], oy - l1c[1][1]))
        sh.save(a.sheet)
        print("sheet -> %s" % a.sheet)


if __name__ == "__main__":
    main()
