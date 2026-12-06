#!/usr/bin/env python3
r"""bvbridge_paths.py - read-only analysis of avbridge_trips.py output for a boulevard on three parallel bridges
(stream roadmenu round 4, 2026-12-06, sc3netmod BV block BVB).

Paths in the probe file are in popped order (destination first, CAR_TRIPS.md 3.1), so travel order is the reverse.
The deck box is x0..x1 on rows z0, z0 + 1, z0 + 2 (a bridge along x). Row z0 = the boulevard's row 0 (travels +x when
converted), z0 + 2 = row 2 (travels -x), z0 + 1 = the middle bridge (two-way).

  py -3.12 bvbridge_paths.py PATHS.json --x 103,170 --z0 133

Prints per row: trips that crossed it (entered and left the deck span on that row), steps +x / -x on it, plus
side steps (a z change between two deck cells of the box) and the arrival counts from the probe.
"""
import argparse
import json
import sys


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("paths")
    ap.add_argument("--x", required=True)
    ap.add_argument("--z0", type=int, required=True)
    a = ap.parse_args(argv)
    x0, x1 = map(int, a.x.split(","))
    z0 = a.z0
    d = json.load(open(a.paths))
    rows = {z: {"E": 0, "W": 0, "trips_E": 0, "trips_W": 0} for z in (z0, z0 + 1, z0 + 2)}
    side = 0
    for p in d["kept"]:
        t = list(reversed(p))                     # travel order
        per = {z: {"E": 0, "W": 0} for z in rows}
        for (ax, az), (bx, bz) in zip(t, t[1:]):
            ina = x0 <= ax <= x1 and az in rows
            inb = x0 <= bx <= x1 and bz in rows
            if ina and inb and az != bz:
                side += 1
            if ina and inb and az == bz and bx != ax:
                per[az]["E" if bx > ax else "W"] += 1
        for z in rows:
            rows[z]["E"] += per[z]["E"]
            rows[z]["W"] += per[z]["W"]
            span = (x1 - x0) // 2                  # a crossing walks most of the deck on one row
            if per[z]["E"] >= span:
                rows[z]["trips_E"] += 1
            if per[z]["W"] >= span:
                rows[z]["trips_W"] += 1
    print("probe: %.0f s, trips %d, arrived %d (%.1f%%), touching the box %d, kept %d" % (
        d.get("secs", 0), d["trips"], d["arrived"], 100.0 * d["arrived"] / max(1, d["trips"]), d["touch"], len(d["kept"])))
    names = {z0: "row 0 (z %d)" % z0, z0 + 1: "middle (z %d)" % (z0 + 1), z0 + 2: "row 2 (z %d)" % (z0 + 2)}
    for z in sorted(rows):
        r = rows[z]
        print("%-16s crossings +x %4d  -x %4d   deck steps +x %6d  -x %6d" % (names[z], r["trips_E"], r["trips_W"], r["E"], r["W"]))
    print("side steps between deck rows: %d" % side)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
