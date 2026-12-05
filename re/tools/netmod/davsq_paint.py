#!/usr/bin/env python3
r"""davsq_paint.py - squared ends for the diagonal avenue (task avsweep, owner sweep 2026-12-05, xsect case 59).

Both drags of a diagonal avenue stop on the same row, so the band ends on that row's three cells: the far cell holding
one carriageway's cap (21803, stock 18004 art), the middle cell where the other caps (20501, or 20502 at the band's
other end) and its outer cell (20505). A row is a slant across the band, so the stock caps leave the two carriageways
ending half a cell apart (owner: "staggered"). These twins draw that row cut square across the band instead.

Scene (diagave_paint's world, axis 0: p = x - z across the band, strip A 0..1, strip B 1..2, q = x + z along it), the
end row is row 0: far (0, 0), middle (1, 0), outer (2, 0). Row 0's cells hold the whole band only for q >= 2 (strip
B's outer edge leaves row 0 at q = 2), so the end is the line q = Q_S = 2: nothing before it (the far cell is left
empty, its cell keeps its no-lane road piece), an end curb KERB deep (stock 35's outer curb profile turned across the
band), then both carriageways as the straight avenue draws them. The median opens into a turning gap of asphalt
before its concrete nose, the way Merge ends a median (NOSE as StraightAvenue).

The middle twins of 20501 and 20502 share one art: the two ends are point-symmetric (20501 at state 0 on one end,
20502 at state 2 on the other).

    py -3.12 re/tools/netmod/davsq_paint.py build re/tools/netmod/examples/diagonal_avenue [--zooms 0,1,2,3,4]

The writer is sc3netmod_dav.c's DAVSQEND block (`davq <twin> <piece>` lines, SC3NETMOD_DAVSQEND=0 turns it off).
"""
import argparse
import copy
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from netmod import diagave_paint as P   # noqa: E402
from netmod import netart as NA         # noqa: E402

Q_S = 2.0                   # the square end, q units (row 0 holds the whole band from here on)
KERB = 0.17                 # the end curb's depth, as Merge's curb band
GAP_END = 3.0 - P.StraightAvenue.NOSE   # the median's turning gap ends here; the nose runs to q = 3 (row 1)
GAP_HALF = 0.3              # half width (p units) around the seam where the gap repaints sidewalk / curb as asphalt

# twin id: (piece, its lanes spec, canonical cell of the scene, art shared with)
TWINS = {
    22910: (21803, "avd_21803.lanes.json", (0, 0), None),      # far: the cap cell, left empty
    22911: (20501, "mid_20501.lanes.json", (1, 0), None),      # middle
    22912: (20502, "mid_20502.lanes.json", (1, 0), 22911),     # middle at the other end (state 2): same art
    22913: (20505, "mid_20505.lanes.json", (2, 0), None),      # outer
}


class SquareEnd(P.StraightAvenue):
    """The straight avenue from q = Q_S on, an end curb across both carriageways, a median gap then nose."""

    def colour(self, z, r, wx, wz):
        p, q = wx - wz, wx + wz
        if p < -0.5 or p >= 2.5 or q < Q_S:
            return P.CLEAR
        if q >= 3.0:
            return P.StraightAvenue.colour(self, z, r, wx, wz)
        d = q - Q_S
        if d < KERB:                                   # the end curb: stock 35's outer edge profile, d in from it
            if p < 0.0 or p >= 2.0:
                return P.CLEAR
            return P.diag_at(0, d, 10.0 + p, z, r)
        s = 0 if p < 1.0 else 1
        col = P.diag(s, wx, wz, z, r)
        cen, hw = P.seam(z, r)
        if abs(p - cen) < GAP_HALF and col[3] and not P.lane_grey(col):
            if q < GAP_END:
                return P.lane_fill(s, wx, wz, z, r)    # the turning gap: lane asphalt over the inner sidewalks
            return col                                 # the nose: the stock concrete
        return P.avenue_line(col, s, p, wx, wz, z, r)


def build(pack, zooms):
    man_path = os.path.join(pack, "manifest.json")
    man = json.load(open(man_path, encoding="utf-8"))
    by_id = {v["id"]: v for v in man["variants"]}
    scene = SquareEnd()
    for vid, (piece, spec, cell, share) in sorted(TWINS.items()):
        if share is None:
            d = os.path.join(pack, "art", str(vid))
            anc = P.paint_cell(scene, cell, d, zooms=zooms)
            anc = dict(anc)
            anc["_"] = "davsq_paint.py build: diagonal avenue squared end, cell %s of the end row (twin of %d)" % (cell, piece)
            json.dump(anc, open(os.path.join(d, "anchors.json"), "w"), indent=1)
            print("built %d (twin of %d, cell %s)" % (vid, piece, cell))
        v = copy.deepcopy(by_id[piece])
        v["id"] = vid
        v["art"] = dict(v["art"], png_dir="art/%d" % (share or vid))
        if vid in by_id:
            man["variants"][man["variants"].index(by_id[vid])] = v
        else:
            man["variants"].append(v)
        ls = json.load(open(os.path.join(pack, spec), encoding="utf-8"))
        ls["piece"] = vid
        ls["_"] = "davsq_paint.py: lanes of %d (%s), squared-end twin" % (piece, spec)
        out = "davsq_%d.lanes.json" % vid
        json.dump(ls, open(os.path.join(pack, out), "w", newline="\n"), indent=1)
        if not any(e.get("piece") == vid for e in man["lanes"]):
            man["lanes"].append({"piece": vid, "spec": out})
        line = "davq %d %d" % (vid, piece)
        if line not in man["avenue_lines"]:
            man["avenue_lines"].append(line)
    json.dump(man, open(man_path, "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("manifest: %d squared-end twins" % len(TWINS))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("pack")
    b.add_argument("--zooms", default=",".join(str(z) for z in range(NA.ZOOMS)))
    a = ap.parse_args()
    if a.cmd == "build":
        build(a.pack, [int(z) for z in a.zooms.split(",")])


if __name__ == "__main__":
    main()
