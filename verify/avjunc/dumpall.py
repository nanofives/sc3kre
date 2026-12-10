#!/usr/bin/env python3
r"""avjunc: piece.state of every network cell of the loaded city, or a comparison of two dumps.

  SC3_PID=<pid> py -3.12 verify/avjunc/dumpall.py dump OUT.json [X0,Z0,X1,Z1]
  py -3.12 verify/avjunc/dumpall.py diff A.json B.json
"""
import json
import os
import sys

MAIN = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(MAIN, "dev", "avjunc", "wt", "re", "tools", "netmod"))


def dump(out, box):
    import nb_drive
    s = nb_drive.Session()
    if box is None:
        r = s.job({"kind": "isoinfo"}, timeout=400) if False else None
        box = (0, 0, 255, 255)
    x0, z0, x1, z1 = box
    cells = {}
    for z in range(z0, z1 + 1):
        r = s.job({"kind": "cells", "x0": x0, "y0": z, "x1": x1, "y1": z})
        for c in r.get("cells", []):
            if "piece" in c:
                cells["%d,%d" % (c["x"], c["y"])] = [c["piece"], c["state"]]
        if z % 32 == 0:
            print("[dump] row %d of %d, %d network cells" % (z, z1, len(cells)), flush=True)
    s.close()
    json.dump({"box": box, "cells": cells}, open(out, "w"))
    print("%d network cells -> %s" % (len(cells), out), flush=True)


def diff(a, b):
    A, B = json.load(open(a))["cells"], json.load(open(b))["cells"]
    keys = sorted(set(A) | set(B), key=lambda k: tuple(int(v) for v in k.split(",")[::-1]))
    d = [k for k in keys if A.get(k) != B.get(k)]
    print("%s: %d cells, %s: %d cells, %d differ" % (a, len(A), b, len(B), len(d)))
    for k in d[:60]:
        print("  %s: %s -> %s" % (k, A.get(k), B.get(k)))
    return len(d)


if __name__ == "__main__":
    if sys.argv[1] == "dump":
        bx = tuple(int(v) for v in sys.argv[3].split(",")) if len(sys.argv) > 3 else None
        dump(sys.argv[2], bx)
    else:
        sys.exit(1 if diff(sys.argv[2], sys.argv[3]) else 0)
