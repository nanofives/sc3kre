#!/usr/bin/env python3
r"""avmerge_paint.py - an avenue that goes on as a road: the merge look (task avsweep, owner sweep 2026-12-05, xsect 62).

sc3netmod's AVL writes an avenue end whose one half goes on as a road (avends A2, "U-turn with a road") as a paved T
box (avlt 22400, or its mirror 22001) beside the U-turn quarter 21701, so the owner saw a box and a curb bulb. These
twins draw the same two cells as a merge: the ending half's outer curb moves in over the pair's cell until it is the
road's curb, the median ends in a concrete nose, and the road's yellow centre line runs straight from the nose to its
own place (the rule of the diagonal avenue merge and the boulevard taper). The rest of the taper is lane asphalt.

Canonical scene (boulevard_paint's frame): the avenue runs along world x and goes on +x, rows z 0 (north half, stock
11204 state 2) and z 1 (south half, 11204 state 0); T = z * 256 lane units across (0 .. 512), s = x along. s < 0 the
avenue, the pair's column 0 <= s < 1, past it the road (stock 29) on row `keep`. keep 0 is xsect 62: the T cell
(0, 0) holds 22400 at state 3 and the U-turn cell (0, 1) 21701 at state 1. keep 1 is the mirror: 22001 at state 1 on
(0, 1), 21701 at state 0 on (0, 0) (states from the avlt modes and AVL's U-turn states). A twin's frame slot k is the
scene's view (k - state) & 3, so the twin at the piece's state shows the scene.

    py -3.12 re/tools/netmod/avmerge_paint.py build re/tools/netmod/examples/avenue_ends [--zooms 0,1,2,3,4]

The writer is sc3netmod_avl.c's AVMERGE block (`avlm <box twin> <avlt piece> <U-turn twin>` lines,
SC3NETMOD_AVMERGE=0 for the box and the bulb).
"""
import argparse
import copy
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from netmod import boulevard_paint as BP   # noqa: E402
from netmod import diagave_paint as DP     # noqa: E402
from netmod import netart as NA            # noqa: E402
from netmod.diagave_paint import CLEAR, STOCK   # noqa: E402

CURB = BP.CURB              # sidewalk + curb + gutter band kept along the moving outer edge (29's 0..56)
NOSE = BP.NOSE              # the median ends in concrete this long (cells)
MEDIAN = (220.0, 292.0)     # T band of the avenue's median at the shared row edge (11204's grass + both curbs)
EDGE = 64.0                 # the kept outer side band, 29's profile

# twin id: (piece, its lanes spec (pack-relative), keep, cell, state of the piece showing the scene)
TWINS = {
    22920: (22400, "ct_22400.lanes.json", 0, (0, 0), 3),      # T cell, xsect 62
    22921: (21701, None, 0, (0, 1), 1),                       # its U-turn cell
    22922: (22001, "ct_22001.lanes.json", 1, (0, 1), 1),      # T cell, mirror
    22923: (21701, None, 1, (0, 0), 0),                       # its U-turn cell
}
MERGE_LINES = [(22920, 22400, 22921), (22922, 22001, 22923)]  # avlm <box twin> <avlt piece> <U-turn twin>
UTURN_SPEC = os.path.join("..", "avenue_lanes", "avl_21701.lanes.json")


class AvenueMerge:
    """The avenue's half on row 1 - keep ends: over 0 <= s < 1 its outer curb moves in to row keep's road curb."""

    def __init__(self, keep):
        self.keep = keep

    def colour(self, z, r, wx, wz):
        s, T = wx, wz * 256.0
        x = (wx % 1.0) * 256.0
        if s < 0.0 or s >= 1.0 or T < 0.0 or T >= 512.0:
            return CLEAR
        if self.keep == 0:
            S = 512.0 - 256.0 * s                               # the ending (south) half's outer edge
            if T >= S:
                return CLEAR
            if S - T < CURB:
                return BP.s29(z, r, x, 256.0 - (S - T))
            if T < EDGE:                                        # the kept north side: 29's (11204 sampled here
                return BP.s29(z, r, x, T)                       # off its own frame showed median grass, view 0)
            zs = T                                              # the road's own lane point
            pc = 256.0 - 128.0 * s
        else:
            N = 256.0 * s                                       # the ending (north) half's outer edge
            if T < N:
                return CLEAR
            if T - N < CURB:
                return BP.s29(z, r, x, T - N)
            if T >= 512.0 - EDGE:                               # the kept south side: 29's
                return BP.s29(z, r, x, T - 256.0)
            zs = T - 256.0
            pc = 256.0 + 128.0 * s
        if MEDIAN[0] <= T < MEDIAN[1] and s < NOSE:
            return BP.s29(z, r, x, 240.0)                       # the nose: 29's sidewalk concrete
        cl = BP.centre_line(z, r)
        if s >= NOSE and cl is not None and abs(T - pc) <= cl[1]:
            return BP.s29(z, r, x, cl[0] + (T - pc))            # the road's yellow line, nose to its own place
        if BP.LANE_N[0] <= zs <= BP.LANE_S[1] and (cl is None or abs(zs - cl[0]) > cl[1] + 10.0):
            return BP.s29(z, r, x, zs)
        return BP.s29(z, r, x, BP.fold(T, BP.LANE_S))


def turn(src, dst, q):
    """dst frame slot k = src slot (k - q) & 3 (the piece at state q shows the scene); anchors with them"""
    os.makedirs(dst, exist_ok=True)
    anc = json.load(open(os.path.join(src, "anchors.json")))
    out = {"_": anc.get("_", "")}
    for z in range(NA.ZOOMS):
        for k in range(NA.ROTS):
            a = NA.frame_name(z, (k - q) & 3)
            if not os.path.exists(os.path.join(src, a)):
                continue
            b = NA.frame_name(z, k)
            shutil.copyfile(os.path.join(src, a), os.path.join(dst, b))
            out[b] = anc[a]
    json.dump(out, open(os.path.join(dst, "anchors.json"), "w"), indent=1)


def build(pack, zooms, tmp):
    man_path = os.path.join(pack, "manifest.json")
    man = json.load(open(man_path, encoding="utf-8"))
    by_id = {v["id"]: v for v in man["variants"]}
    lanes_man = json.load(open(os.path.join(pack, "..", "avenue_lanes", "manifest.json"), encoding="utf-8"))
    uturn_v = {v["id"]: v for v in lanes_man["variants"]}[21701]
    for vid, (piece, spec, keep, cell, q) in sorted(TWINS.items()):
        canon = os.path.join(tmp, "keep%d_%d_%d" % (keep, cell[0], cell[1]))
        anc = DP.paint_cell(AvenueMerge(keep), cell, canon, zooms=zooms)
        anc["_"] = "avmerge_paint.py build: avenue merge, keep %d, cell %s, twin of %d at state %d" % (keep, cell, piece, q)
        json.dump(anc, open(os.path.join(canon, "anchors.json"), "w"), indent=1)
        turn(canon, os.path.join(pack, "art", str(vid)), q)
        src = by_id.get(piece) or uturn_v
        v = copy.deepcopy(src)
        v["id"] = vid
        v["name"] = {"*": "Avenue merge", "ENGLISH": "Avenida a calle"}
        v["art"] = {"from": src["art"]["from"], "png_dir": "art/%d" % vid}
        if vid in by_id:
            man["variants"][man["variants"].index(by_id[vid])] = v
        else:
            man["variants"].append(v)
        ls = json.load(open(os.path.join(pack, spec or UTURN_SPEC), encoding="utf-8"))
        ls["piece"] = vid
        ls["_"] = "avmerge_paint.py: lanes of %d (%s), merge-look twin" % (piece, spec or "avenue_lanes avl_21701")
        out = "avm_%d.lanes.json" % vid
        json.dump(ls, open(os.path.join(pack, out), "w", newline="\n"), indent=1)
        if not any(e.get("piece") == vid for e in man["lanes"]):
            man["lanes"].append({"piece": vid, "spec": out})
        print("built %d (twin of %d, keep %d, cell %s, state %d)" % (vid, piece, keep, cell, q))
    for t, c, u in MERGE_LINES:
        line = "avlm %d %d %d" % (t, c, u)
        if line not in man["avenue_lines"]:
            man["avenue_lines"].append(line)
    s = json.dumps(man, indent=1, ensure_ascii=False)
    raw = open(man_path, encoding="utf-8", newline="").read()
    if raw.endswith("\n"):
        s += "\n"
    if "\r\n" in raw:
        s = s.replace("\n", "\r\n")
    open(man_path, "w", encoding="utf-8", newline="").write(s)
    print("manifest: %d merge twins, %d avlm lines" % (len(TWINS), len(MERGE_LINES)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("pack")
    b.add_argument("--zooms", default=",".join(str(z) for z in range(NA.ZOOMS)))
    b.add_argument("--tmp", default=None, help="scene frames before turning (default: a temp folder)")
    a = ap.parse_args()
    if a.cmd == "build":
        import tempfile
        build(a.pack, [int(z) for z in a.zooms.split(",")], a.tmp or tempfile.mkdtemp(prefix="avmerge_"))


if __name__ == "__main__":
    main()
