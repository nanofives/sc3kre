#!/usr/bin/env python3
r"""avjunc item 3 (round 2026-12-10): a straight avenue crossing a diagonal avenue, every orientation.

  SC3_PID=<pid> py -3.12 verify/avjunc/item3.py build <tag> [CASE ...]     build cases, dump cells, log lines
  SC3_PID=<pid> py -3.12 verify/avjunc/item3.py shots <tag> [CASE ...]     zoom 4 pictures in the 4 views
  SC3_PID=<pid> py -3.12 verify/avjunc/item3.py snap <tag> [CASE ...]      cell dump only

Cases (centre c): straight avenue S along x or z (2 roads, 13 cells each side of c), diagonal avenue D axis 0 (+x+z)
or axis 1 (-x+z), 2 joined stairs of 24 rows centred on c. `order` = which one is drawn first.
Out: verify/avjunc/lab/item3_<tag>_<case>.{json,txt,_r<rot>.png}
"""
import json
import os
import subprocess
import sys
import time

MAIN = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOLS = os.path.join(MAIN, "dev", "avjunc", "wt", "re", "tools")
sys.path.insert(0, os.path.join(TOOLS, "netmod"))
sys.path.insert(0, TOOLS)
import nb_drive  # noqa: E402

OUT = os.path.join(MAIN, "verify", "avjunc", "lab")
LOG = os.path.join(MAIN, "dev", "avjunc", "inst", "sc3netmod.log")
RB = os.path.join(TOOLS, "netmod", "rb_lab.py")

GRID = [20, 56, 92, 128, 164]


def _cases():
    out, i = {}, 0
    names = ["x0", "z0", "x1", "z1"]                                   # crossings
    for s_ in "xz":
        for ax in (0, 1):
            for side in "pm":
                names.append("%s%dT%s" % (s_, ax, side))               # T: diagonal stem ending on the straight
    for nm in names:
        c = (GRID[i % 5], GRID[i // 5])
        d = {"c": c, "s": nm[0], "axis": int(nm[1])}
        if "T" in nm:
            d["side"] = nm[-1]
        out[nm] = d
        i += 1
    return out


CASES = _cases()
ARM = 13
ROWS = 12


def stair(x, z, k0, k1, sx):
    cells = []
    for k in range(k0, k1 + 1):
        cells.append((x + sx * k, z + k))
        cells.append((x + sx * (k + 1), z + k))
    return cells


def drags(case):
    cx, cz = case["c"]
    ax = case["axis"]
    sx = -1 if ax else 1
    side = case.get("side")
    if not side:
        x0, k0, k1 = cx, -ROWS, ROWS
    elif case["s"] == "x":                     # straight rows cz, cz+1: the stem covers both, then goes on away
        x0, (k0, k1) = cx, ((0, ROWS) if side == "p" else (-ROWS, 1))
    elif ax == 0:                              # straight columns cx, cx+1; p = stem on the east (+x) side
        x0, (k0, k1) = (cx, (0, ROWS)) if side == "p" else (cx - 1, (-ROWS, 0))
    else:
        x0, (k0, k1) = (cx + 2, (-ROWS, 0)) if side == "p" else (cx + 1, (0, ROWS))
    d = [stair(x0, cz, k0, k1, sx), stair(x0 + sx, cz, k0, k1, sx)]
    if case["s"] == "x":
        s = [[(x, cz + o) for x in range(cx - ARM, cx + ARM + 1)] for o in (0, 1)]
    else:
        s = [[(cx + o, z) for z in range(cz - ARM, cz + ARM + 1)] for o in (0, 1)]
    return (d + s) if case.get("order") == "D" else (s + d)


def logsize():
    return os.path.getsize(LOG)


def logtail(off):
    with open(LOG, "rb") as f:
        f.seek(off)
        t = f.read().decode("latin-1")
    return [l for l in t.splitlines() if any(k in l for k in ("dav:", "avl:", "avx:", "dbv:", "bv:")) and "stats" not in l]


def snap(s, c, half=16):
    cx, cz = c
    cells = {}
    for z in range(cz - half, cz + half + 1):
        r = s.job({"kind": "cells", "x0": cx - half, "y0": z, "x1": cx + half, "y1": z})
        for q in r.get("cells", []):
            if "piece" in q:
                cells["%d,%d" % (q["x"], q["y"])] = [q["piece"], q["state"]]
    return cells


def grid(cells, c, half=16):
    cx, cz = c
    out = ["     " + " ".join("%7d" % x for x in range(cx - half, cx + half + 1))]
    for z in range(cz - half, cz + half + 1):
        out.append("%4d " % z + " ".join(("%5d.%d" % tuple(cells["%d,%d" % (x, z)])) if "%d,%d" % (x, z) in cells
                                          else "      ." for x in range(cx - half, cx + half + 1)))
    return "\n".join(out)


def main(argv):
    cmd, tag = argv[1], argv[2]
    names = argv[3:] or list(CASES)
    os.makedirs(OUT, exist_ok=True)
    if cmd in ("build", "snap"):
        s = nb_drive.Session()
        s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})
        for i, nm in enumerate(names, 1):
            case = CASES[nm]
            off = logsize()
            if cmd == "build":
                for cells in drags(case):
                    r = s.job(timeout=120, j={"kind": "build", "net": 1, "cost": 10 * len(cells),
                                              "cells": [[x, z, 0] for x, z in cells]})
                    if r.get("ret") != 1:
                        print("  drag %s..%s -> %s" % (cells[0], cells[-1], r), flush=True)
                    time.sleep(1.0)
                time.sleep(1.5)
            cells = snap(s, case["c"])
            lines = logtail(off)
            json.dump({"case": nm, "def": case, "cells": cells, "log": lines},
                      open(os.path.join(OUT, "item3_%s_%s.json" % (tag, nm)), "w"))
            open(os.path.join(OUT, "item3_%s_%s.txt" % (tag, nm)), "w").write(grid(cells, case["c"]) + "\n\n" +
                                                                            "\n".join(lines) + "\n")
            print("[%d/%d] %s %s cells=%d" % (i, len(names), nm, cmd.upper(), len(cells)), flush=True)
            for l in lines:
                if "stays two-way" in l or "left to the stock" in l or "crossing" in l:
                    print("    " + l[l.index("]", l.index("]") + 1) + 2:][:220], flush=True)
        s.close()
    elif cmd == "shots":
        env = dict(os.environ, SC3_LAB_DIR=OUT)
        for i, nm in enumerate(names, 1):
            cx, cz = CASES[nm]["c"]
            for rot in range(4):
                subprocess.run([sys.executable, RB, "cam", "%d,%d" % (cx, cz), "4", str(rot)], capture_output=True,
                               text=True, env=env)
                subprocess.run([sys.executable, RB, "shot", os.path.join(OUT, "item3_%s_%s_r%d.png" % (tag, nm, rot))],
                               capture_output=True, text=True, env=env)
            print("[%d/%d] %s SHOTS" % (i, len(names), nm), flush=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
