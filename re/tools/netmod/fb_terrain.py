#!/usr/bin/env python3
r"""fb_terrain.py - shape test terrain for the forcebridge tests (task forcebridge, 2026-12-06).

Writes a copy of a saved city with square, symmetric features in the DirtBag corner grid A (city_flatten.py layout),
so a row / column transpose of the grid does not matter:

  --valley R,Q   a dry bowl: floor 7x7 at the base height, sides rising 1 per corner to base+6, a plateau ring at
                 base+6, then sides back down to base (Chebyshev distance d from the centre: d<=3 floor, 3..9 up,
                 9..14 plateau, 14..20 down)
  --ridge R,Q    a square hill: top 7x7 at base+6, sides down 1 per corner to base (d<=3 top, 3..9 down)

Base = the most common grid-A value. Water level (grid B) is untouched.
Usage: py fb_terrain.py <in.sc3> <out.sc3> [--valley R,Q] [--ridge R,Q]
"""
import argparse
import collections
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import city_write  # noqa: E402

TERRAIN_GROUP = 0x21737DE5


def valley(d, base):
    if d <= 3: return base
    if d <= 9: return base + (d - 3)
    if d <= 14: return base + 6
    if d <= 20: return base + 6 - (d - 14)
    return None


def ridge(d, base):
    if d <= 3: return base + 6
    if d <= 9: return base + 6 - (d - 3)
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("--valley")
    ap.add_argument("--ridge")
    a = ap.parse_args()
    c = city_write.City.load(a.src)
    n = c.n
    sec = [s for s in c.sections if s.group == TERRAIN_GROUP and s.instance == 0][0]
    m = (n + 1) ** 2
    if len(sec.data) != 2 * m + n * n // 8 + 13:
        raise SystemExit("terrain section layout differs")
    grid = sec.data[12:12 + m]
    base = collections.Counter(grid).most_common(1)[0][0]
    out = bytearray(grid)
    for spec, fn in ((a.valley, valley), (a.ridge, ridge)):
        if not spec:
            continue
        r0, q0 = (int(v) for v in spec.split(","))
        for r in range(max(0, r0 - 21), min(n, r0 + 21) + 1):
            for q in range(max(0, q0 - 21), min(n, q0 + 21) + 1):
                h = fn(max(abs(r - r0), abs(q - q0)), base)
                if h is not None:
                    out[r * (n + 1) + q] = h
        print("%s at grid (%d,%d), base %d" % (fn.__name__, r0, q0, base))
    sec.data[12:12 + m] = bytes(out)
    c.save(a.dst)
    print("-> %s" % a.dst)


if __name__ == "__main__":
    main()
