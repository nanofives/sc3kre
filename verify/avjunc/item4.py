#!/usr/bin/env python3
r"""avjunc item 4 (round 2026-12-10): avenues near a new road revert to two-way. Game-thread calls only (nb_drive).

  SC3_PID=<pid> py -3.12 verify/avjunc/item4.py <tag> [--ox N --oz N]

Builds on the flat sandbox, from origin (ox, oz) (default 50, 50):
  A  straight avenue along z: x ox+15 / ox+16, z oz-5 .. oz+42
  D  diagonal avenue axis 0: 30 rows from (ox, oz) (crosses A at z oz+13 .. oz+17)
  S1 snapshot
  L  a lone road touching nothing: (ox+22 .. ox+26, oz+10)
  S2 snapshot
  B  a straight avenue along x crossing A 19 rows past the junction: z oz+36 / oz+37, x ox+2 .. ox+32
  S3 snapshot
Snapshots cover (ox-10, oz-10) .. (ox+50, oz+50): piece.state of every network cell. Out: verify/avjunc/lab/<tag>_*.
"""
import json
import os
import sys
import time

MAIN = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WT = os.path.join(MAIN, "dev", "avjunc", "wt", "re", "tools", "netmod")
sys.path.insert(0, WT)
sys.path.insert(0, os.path.join(MAIN, "dev", "avjunc", "wt", "re", "tools"))
import nb_drive  # noqa: E402

OUT = os.path.join(MAIN, "verify", "avjunc", "lab")


def stair(x, z, n):
    cells = []
    for k in range(n):
        cells.append((x + k, z + k))
        cells.append((x + k + 1, z + k))
    return cells


def line(a, b):
    (x0, z0), (x1, z1) = a, b
    if x0 == x1:
        return [(x0, z) for z in range(min(z0, z1), max(z0, z1) + 1)]
    return [(x, z0) for x in range(min(x0, x1), max(x0, x1) + 1)]


class Drv:
    def __init__(self):
        self.s = nb_drive.Session()
        self.s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})

    def build(self, name, cells):
        t0 = time.time()
        try:
            r = self.s.job(timeout=120, j={"kind": "build", "net": 1, "cost": 10 * len(cells),
                                           "cells": [[x, z, 0] for x, z in cells]})
        except SystemExit as e:
            print("  %s: no reply (%s), new session" % (name, e), flush=True)
            try:
                self.s.close()
            except Exception:
                pass
            self.s = nb_drive.Session()
            r = {"ret": None}
        print("  %s %s..%s ret=%s err=%s %.1f s" % (name, cells[0], cells[-1], r.get("ret"), r.get("error"), time.time() - t0), flush=True)
        time.sleep(1.0)

    def snap(self, box):
        x0, z0, x1, z1 = box
        cells = {}
        for z in range(z0, z1 + 1):
            r = self.s.job({"kind": "cells", "x0": x0, "y0": z, "x1": x1, "y1": z})
            for c in r.get("cells", []):
                if "piece" in c:
                    cells["%d,%d" % (c["x"], c["y"])] = [c["piece"], c["state"]]
        return cells


def grid(cells, box):
    x0, z0, x1, z1 = box
    out = []
    for z in range(z0, z1 + 1):
        row = []
        for x in range(x0, x1 + 1):
            v = cells.get("%d,%d" % (x, z))
            row.append("%5d.%d" % (v[0], v[1]) if v else "      .")
        out.append("%4d %s" % (z, " ".join(row)))
    return "\n".join(["     " + " ".join("%7d" % x for x in range(x0, x1 + 1))] + out)


def diff(a, b, touched):
    """cells that differ between snapshots a and b; split into 'connected' (within 1 cell of a cell the edit drew)
    and 'untouched'"""
    keys = sorted(set(a) | set(b), key=lambda k: tuple(int(v) for v in k.split(",")[::-1]))
    near, far = [], []
    for k in keys:
        if a.get(k) == b.get(k):
            continue
        x, z = (int(v) for v in k.split(","))
        line_ = "%s: %s -> %s" % (k, a.get(k), b.get(k))
        (near if any(abs(x - tx) <= 1 and abs(z - tz) <= 1 for tx, tz in touched) else far).append(line_)
    return near, far


def main(argv):
    tag = argv[1]
    ox = int(argv[argv.index("--ox") + 1]) if "--ox" in argv else 50
    oz = int(argv[argv.index("--oz") + 1]) if "--oz" in argv else 50
    box = (ox - 10, oz - 10, ox + 50, oz + 50)
    os.makedirs(OUT, exist_ok=True)
    d = Drv()
    shape = argv[argv.index("--shape") + 1] if "--shape" in argv else "cross"
    if shape == "cross":
        print("[1/7] A straight avenue", flush=True)
        d.build("A0", line((ox + 15, oz - 5), (ox + 15, oz + 42)))
        d.build("A1", line((ox + 16, oz - 5), (ox + 16, oz + 42)))
        print("[2/7] D diagonal avenue", flush=True)
        d.build("D0", stair(ox, oz, 30))
        d.build("D1", stair(ox + 1, oz, 30))
        cross = (oz + 36, ox + 2, ox + 32)
    else:
        # bend: D (16 rows from (ox, oz)) turns into a straight avenue along z at x ox+16 / ox+17, z oz+16 .. oz+44
        print("[1/7] D diagonal avenue bending into a straight avenue C", flush=True)
        d.build("C0", line((ox + 16, oz + 16), (ox + 16, oz + 44)))
        d.build("C1", line((ox + 17, oz + 16), (ox + 17, oz + 44)))
        print("[2/7] D diagonal avenue ending on C's first row", flush=True)
        d.build("D0", stair(ox, oz, 16))
        d.build("D1", stair(ox + 1, oz, 16))
        cross = (oz + 36, ox + 4, ox + 34)
    print("[3/7] S1 snapshot", flush=True)
    s1 = d.snap(box)
    print("[4/7] L lone road", flush=True)
    lone = line((ox + 24, oz + 6), (ox + 28, oz + 6))
    d.build("L", lone)
    print("[5/7] S2 snapshot", flush=True)
    s2 = d.snap(box)
    print("[6/7] B road across the straight avenue", flush=True)
    b0 = line((cross[1], cross[0]), (cross[2], cross[0]))
    b1 = []
    d.build("B0", b0)
    print("[7/7] S3 snapshot", flush=True)
    s3 = d.snap(box)
    d.s.close()
    res = {"box": box, "s1": s1, "s2": s2, "s3": s3}
    json.dump(res, open(os.path.join(OUT, tag + "_snaps.json"), "w"))
    rep = []
    for name, a, b, touched in (("lone road L", s1, s2, lone), ("road B across the straight avenue", s2, s3, b0 + b1)):
        near, far = diff(a, b, touched)
        rep.append("== %s: %d cell(s) changed within 1 cell of the drag, %d changed further away" % (name, len(near), len(far)))
        rep += ["  near " + l for l in near] + ["  FAR  " + l for l in far]
    rep.append("")
    for nm, s in (("S1 (A + D built)", s1), ("S2 (after L)", s2), ("S3 (after B)", s3)):
        rep += ["== grid %s" % nm, grid(s, box), ""]
    open(os.path.join(OUT, tag + "_report.txt"), "w").write("\n".join(rep) + "\n")
    print("\n".join(l for l in rep if l.startswith("==")), flush=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
