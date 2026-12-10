#!/usr/bin/env python3
r"""avjunc DAVDEFER check (diagpanel's finding 1, round 2026-12-10): a NEW straight avenue that crosses a road and
bends into a diagonal avenue, the box and the bend made by the same edit.

  SC3_PID=<pid> py -3.12 verify/avjunc/defer.py <tag> [--ox N --oz N]

  B   road along x at z oz+30, x ox+4 .. ox+34
  C0  first straight row x ox+16, z oz+16 .. oz+44 (crosses B)
  D   diagonal avenue axis 0, 16 rows from (ox, oz), ends on C's first row
  C1  second straight row x ox+17: this edit makes the C x B box AND the D -> C bend
Out: verify/avjunc/lab/defer_<tag>.txt (cell grid, counts, log lines)
"""
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import item4  # noqa: E402

LOG = os.path.join(item4.MAIN, "dev", "avjunc", "inst", "sc3netmod.log")


def main(argv):
    tag = argv[1]
    ox = int(argv[argv.index("--ox") + 1]) if "--ox" in argv else 60
    oz = int(argv[argv.index("--oz") + 1]) if "--oz" in argv else 60
    box = (ox - 4, oz - 4, ox + 38, oz + 48)
    d = item4.Drv()
    d.build("B", item4.line((ox + 4, oz + 30), (ox + 34, oz + 30)))
    d.build("C0", item4.line((ox + 16, oz + 16), (ox + 16, oz + 44)))
    d.build("D0", item4.stair(ox, oz, 16))
    d.build("D1", item4.stair(ox + 1, oz, 16))
    off = os.path.getsize(LOG)
    d.build("C1", item4.line((ox + 17, oz + 16), (ox + 17, oz + 44)))
    time.sleep(2)
    cells = d.snap(box)
    d.s.close()
    with open(LOG, "rb") as f:
        f.seek(off)
        lines = [l for l in f.read().decode("latin-1").splitlines()
                 if any(k in l for k in ("dav:", "avl:", "avx:")) and "stats" not in l]
    ids = {}
    for v in cells.values():
        ids[v[0]] = ids.get(v[0], 0) + 1
    straight = {k: v for k, v in cells.items() if int(k.split(",")[0]) in (ox + 16, ox + 17)}
    s_ids = {}
    for v in straight.values():
        s_ids[v[0]] = s_ids.get(v[0], 0) + 1
    summ = ("straight columns: %s | twins 21830..21835: %d | 20500/20505: %d"
            % (sorted(s_ids.items()), sum(n for i, n in ids.items() if 21830 <= i <= 21835),
               ids.get(20500, 0) + ids.get(20505, 0)))
    open(os.path.join(item4.OUT, "defer_%s.txt" % tag), "w").write(summ + "\n\n" + item4.grid(cells, box) + "\n\n" +
                                                                 "\n".join(lines) + "\n")
    json.dump(cells, open(os.path.join(item4.OUT, "defer_%s.json" % tag), "w"))
    print(summ)
    for l in lines:
        if any(k in l for k in ("two-way", "DAVDEFER", "DAVKEEP", "-> one-way", "DAVTWO", "put back")):
            print("  " + l[l.index("]", l.index("]") + 1) + 2:][:230])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
