#!/usr/bin/env python3
r"""owlanes_tracks.py - which lanes cars use on a bridge deck (stream bvdeck), from hwcars_tracks.py output.

  py -3.12 owlanes_tracks.py TRACKS.json AXIS X0,Z0,X1,Z1 [--rows N]
AXIS x: the deck runs along x, rows are z X0..; z: along z. The box = the deck cells (ramps excluded). For every pair of
consecutive samples of a car inside the box that moved along the deck, the cross position (cells from the band's first
row edge, 1/256 cell resolution) goes into a 1/16-cell histogram per travel direction. Prints the histogram and the
lane clusters (runs of non-empty bins): an avenue deck should show 2 per direction, a boulevard 3.
"""
import json
import sys


def main(a):
    tr = json.load(open(a[1]))
    axis = a[2]
    x0, z0, x1, z1 = map(int, a[3].split(","))
    rows = (z1 - z0 + 1) if axis == "x" else (x1 - x0 + 1)
    nb = rows * 16
    hist = {+1: [0] * nb, -1: [0] * nb}
    cars = {+1: set(), -1: set()}
    for cid, s in tr["cars"].items():
        for p, q in zip(s, s[12:]):             # direction over 12 samples (one every ~10 ms of game time)
            x, z = q[1] / 256.0, q[3] / 256.0
            if not (x0 <= x < x1 + 1 and z0 <= z < z1 + 1):
                continue
            along = (q[1] - p[1]) if axis == "x" else (q[3] - p[3])
            cross = (z - z0) if axis == "x" else (x - x0)
            if abs(along) < 8 or abs(along) > 256:   # moved along the deck (not a jump to another car)
                continue
            d = 1 if along > 0 else -1
            b = int(cross * 16)
            if 0 <= b < nb:
                hist[d][b] += 1
                cars[d].add(cid)
    for d in (+1, -1):
        h = hist[d]
        print("direction %s%s: %d samples, %d cars" % ("+" if d > 0 else "-", axis, sum(h), len(cars[d])))
        print("  " + " ".join("%d" % min(9, (v * 9 + max(h) - 1) // max(h)) if max(h) else "0" for v in h))
        clusters, cur = [], None
        for i, v in enumerate(h):
            if v > max(1, sum(h) // 200):
                if cur is None:
                    cur = [i, i, 0]
                cur[1] = i
                cur[2] += v
            elif cur is not None:
                clusters.append(cur)
                cur = None
        if cur:
            clusters.append(cur)
        print("  lanes (cross position in cells, share of samples): " + ", ".join(
            "%.2f..%.2f %d%%" % (c[0] / 16.0, (c[1] + 1) / 16.0, round(100.0 * c[2] / max(1, sum(h)))) for c in clusters))


if __name__ == "__main__":
    main(sys.argv)
