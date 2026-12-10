#!/usr/bin/env python3
r"""avjunc item 5 (orchestrator 2026-12-10, diagpanel RESULTS section 4 item 2): avenue x avenue near an avenue's end
stays stock 43 / 39 and two-way after the edit; only a save + reload gives the AVX box.

  SC3_PID=<pid> py -3.12 verify/avjunc/item5.py build <tag>     S, then the bent avenue (two drags), snapshot
  SC3_PID=<pid> py -3.12 verify/avjunc/item5.py snap <tag>      snapshot only (after a reload), compared with build's

  Layout read from diagpanel's grid (verify/diagpanel/work/grid_before_save.txt, rows z 17..47, x 120..147):
  S   straight avenue along z: x 128 / 129, z 20 .. 45
  R   road along z: x 132, z 20 .. 45
  A1  outer row of the bent avenue: z 24, x 122 .. 138, then staircase B (z+115, z+116) for z 24 .. 30
  A2  inner row: z 25, x 122 .. 138, then staircase A (z+114, z+115) for z 25 .. 31
The last drag makes the S crossing box (finding 2), the R crossing box and the D -> straight bend (finding 1).
"""
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import item4  # noqa: E402

LOG = os.path.join(item4.MAIN, "dev", "avjunc", "inst", "sc3netmod.log")
BOX = (118, 16, 152, 50)


def stairk(x, z, k0, k1):
    out = []
    for k in range(k0, k1 + 1):
        out += [(x + k, z + k), (x + k + 1, z + k)]
    return out


def main(argv):
    cmd, tag = argv[1], argv[2]
    d = item4.Drv()
    off = os.path.getsize(LOG)
    if cmd == "build":
        d.build("S0", item4.line((128, 20), (128, 45)))
        d.build("S1", item4.line((129, 20), (129, 45)))
        d.build("R", item4.line((132, 20), (132, 45)))
        d.build("A1", item4.line((122, 24), (138, 24)) + [c for z in range(24, 31) for c in ((z + 115, z), (z + 116, z))])
        d.build("A2", item4.line((122, 25), (138, 25)) + [c for z in range(25, 32) for c in ((z + 114, z), (z + 115, z))])
        time.sleep(2)
    cells = d.snap(BOX)
    d.s.close()
    with open(LOG, "rb") as f:
        f.seek(off)
        lines = [l for l in f.read().decode("latin-1").splitlines()
                 if any(k in l for k in ("dav:", "avl:", "avx:")) and "stats" not in l]
    json.dump(cells, open(os.path.join(item4.OUT, "item5_%s.json" % tag), "w"))
    open(os.path.join(item4.OUT, "item5_%s.txt" % tag), "w").write(item4.grid(cells, BOX) + "\n\n" + "\n".join(lines) + "\n")
    xs = {k: v for k, v in cells.items() if k in ["%d,%d" % (x, z) for x in (128, 129) for z in range(22, 28)]}
    print("crossing cells:", sorted(xs.items()))
    ids = {}
    for v in cells.values():
        ids[v[0]] = ids.get(v[0], 0) + 1
    print("11204: %d  21700: %d  43: %d  39: %d  twins 21830..5: %d" % (ids.get(11204, 0), ids.get(21700, 0), ids.get(43, 0),
          ids.get(39, 0), sum(n for i, n in ids.items() if 21830 <= i <= 21835)))
    for l in lines:
        if any(k in l for k in ("two-way", "DAVDEFER", "DAVKEEP", "-> one-way", "DAVTWO", "put back", "box(es)", "bends")):
            print("  " + l[l.index("]", l.index("]") + 1) + 2:][:240])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
