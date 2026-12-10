#!/usr/bin/env python3
r"""avjunc item 4, the orchestrator's extra checks (2026-12-10). Game-thread calls only (nb_drive).

  SC3_PID=<pid> py -3.12 verify/avjunc/item4_checks.py save <tag>         save the city (menu 0x10009002), copy the file
                                                                          to tree/Cities/avjunc_<tag>.sc3
  SC3_PID=<pid> py -3.12 verify/avjunc/item4_checks.py bulldoze <tag>     remove road B of both item4.py shapes, cell by
                                                                          cell; snapshot S4 of each shape; S4 vs S2
  SC3_PID=<pid> py -3.12 verify/avjunc/item4_checks.py reload <tag>       snapshot both shapes' boxes of a reloaded city;
                                                                          vs S3 of the run that saved it
Shapes and boxes as item4.py (cross at 50,50; bend at 125,100). <tag> = item4.py's run tag (lab/<tag>_cross_snaps.json).
"""
import json
import os
import shutil
import sys
import time

MAIN = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(MAIN, "dev", "avjunc", "wt", "re", "tools", "netmod"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nb_drive  # noqa: E402
import item4  # noqa: E402

LAB = os.path.join(MAIN, "verify", "avjunc", "lab")
LOG = os.path.join(MAIN, "dev", "avjunc", "inst", "sc3netmod.log")
CITIES = os.path.join(MAIN, "dev", "avjunc", "tree", "Cities")
SHAPES = {"cross": (50, 50, (86, 52, 82), (65, 66)), "bend": (125, 100, (136, 129, 159), (141, 142))}
# ox, oz, (z, x0, x1) of road B, the two cells B shares with the straight avenue (kept: bulldozing them cuts the avenue)


def cmp(a, b):
    keys = sorted(set(a) | set(b), key=lambda k: tuple(int(v) for v in k.split(",")[::-1]))
    return ["%s: %s -> %s" % (k, a.get(k), b.get(k)) for k in keys if a.get(k) != b.get(k)]


def main(argv):
    cmd, tag = argv[1], argv[2]
    out = []
    if cmd == "save":
        size0 = os.path.getsize(LOG)
        s = nb_drive.Session()
        s.job({"kind": "post4", "w": [0x025F0A91, 0x10009002, 0, 0]})
        s.close()
        t0 = time.time()
        while time.time() - t0 < 120:
            with open(LOG, "rb") as f:
                f.seek(size0)
                t = f.read().decode("latin-1")
            if "section 0x4E56 written" in t:
                break
            time.sleep(1)
        print([l for l in t.splitlines() if "save:" in l][-1:], flush=True)
        src = os.path.join(CITIES, "xsect_sandbox_clear.sc3")
        last = -1
        while os.path.getmtime(src) != last:            # the file settles after the log line
            last = os.path.getmtime(src)
            time.sleep(3)
        shutil.copyfile(src, os.path.join(CITIES, "avjunc_%s.sc3" % tag))
        shutil.copyfile(os.path.join(MAIN, "stage", "sandbox_1117c", "xsect_sandbox_clear.sc3"), src)   # keep the base clean
        print("saved -> avjunc_%s.sc3 (%d bytes)" % (tag, os.path.getsize(src)), flush=True)
        return 0
    d = item4.Drv()
    for name, (ox, oz, (bz, bx0, bx1), keep) in SHAPES.items():
        snaps = json.load(open(os.path.join(LAB, "%s_%s_snaps.json" % (tag, name))))
        box = tuple(snaps["box"])
        if cmd == "compare4":                          # road B already bulldozed (posted bulldozer, roadover_drive.py)
            s4 = d.snap(box)
            dd = cmp(snaps["s2"], s4)
            out.append("== %s: road B bulldozed, S4 vs S2 (before B): %d cell(s) differ" % (name, len(dd)))
            out += ["  " + l for l in dd]
            json.dump({"box": box, "s4": s4}, open(os.path.join(LAB, "%s_%s_s4.json" % (tag, name)), "w"))
        elif cmd == "bulldoze":                        # nb_drive remove: answered "removed" but left the cells (2026-12-10)
            xs = [x for x in range(bx0, bx1 + 1) if x not in keep]
            for i, x in enumerate(xs, 1):
                r = d.s.job({"kind": "remove", "x": x, "z": bz}, timeout=300)
                if i % 10 == 0 or i == len(xs) or "error" in r:
                    print("  [%d/%d] %s remove (%d,%d) %s" % (i, len(xs), name, x, bz, r.get("ret", r)), flush=True)
                time.sleep(0.3)
            time.sleep(2)
            s4 = d.snap(box)
            dd = cmp(snaps["s2"], s4)
            out.append("== %s: road B bulldozed, S4 vs S2 (before B): %d cell(s) differ" % (name, len(dd)))
            out += ["  " + l for l in dd]
            json.dump({"box": box, "s4": s4}, open(os.path.join(LAB, "%s_%s_s4.json" % (tag, name)), "w"))
        elif cmd == "reload":
            s5 = d.snap(box)
            dd = cmp(snaps["s3"], s5)
            out.append("== %s: reloaded city vs S3 (after B, as saved): %d cell(s) differ" % (name, len(dd)))
            out += ["  " + l for l in dd]
            json.dump({"box": box, "s5": s5}, open(os.path.join(LAB, "%s_%s_s5.json" % (tag, name)), "w"))
    d.s.close()
    open(os.path.join(LAB, "%s_%s_check.txt" % (tag, cmd)), "w").write("\n".join(out) + "\n")
    print("\n".join(out[:80]), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
