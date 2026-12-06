#!/usr/bin/env python3
r"""ft_r3.py - forcetunnel round 3 driver (2026-12-06): forced Avenue / Boulevard rows planned before row 1.

SC3_PID = your game (launched with SC3RESIZE_ROADMENU_MODE=1 for Avenue, 2 for Boulevard, SC3UNDO_TEST=1).
Uses ft_r2.py's session (posted window messages, aiming from the lit cells).

  py ft_r3.py state X0,Z0 X1,Z1 OUT.json    # funds (manager +0x38 vt+0x10), every occupant over the box (id per
                                            # cell), vertex heights over the box, sc3undo journal (log line count)
  py ft_r3.py mode N                        # sc3_force_span_set(N)
  py ft_r3.py drag NET X0,Z0 X1,Z1 [--real] # ft_r2 drag: a real Road tool drag with the held width
  py ft_r3.py diff A.json B.json            # what changed between two states
  py ft_r3.py case NET X0,Z0 X1,Z1 B0X,B0Z B1X,B1Z OUT [--real] [--keep-paused]
                                            # attach, state of the box B0..B1 -> OUT_before.json, pause (P), the drag,
                                            # state -> OUT_after.json, unpause; prints the diff and the sc3undo / log lines
                                            # the drag wrote. Treasury is compared paused (no monthly change between).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ft_r2  # noqa: E402
import nb_drive  # noqa: E402

EXTRA = r"""
function funds(j) {
  if (!MGR) return {error: 'manager not known yet'};
  var bud = MGR.add(0x38).readPointer();
  return {funds: '' + vfn(bud, 0x10, 'int64', [])(bud)};
}
"""


def js():
    s = ft_r2.js_orig().replace("var ISO = null;", "var ISO = null;" + EXTRA)
    a = "  if (j.kind === 'heights') return heights(j);"
    return s.replace(a, a + "\n  if (j.kind === 'funds') return funds(j);")


def state(r2, a, b):
    x0, z0, x1, z1 = min(a[0], b[0]), min(a[1], b[1]), max(a[0], b[0]), max(a[1], b[1])
    out = {"funds": r2.s.job({"kind": "funds"}).get("funds")}
    out["cells"] = r2.s.job({"kind": "cells", "x0": x0, "y0": z0, "x1": x1, "y1": z1})["cells"]
    out["heights"] = r2.s.job({"kind": "heights", "x0": x0, "z0": z0, "x1": x1, "z1": z1})
    return out


def diff(a, b):
    A, B = json.load(open(a)), json.load(open(b))
    print("funds %s -> %s" % (A["funds"], B["funds"]))
    ca = {json.dumps(c, sort_keys=True) for c in A["cells"]}
    cb = {json.dumps(c, sort_keys=True) for c in B["cells"]}
    print("occupant records: %d -> %d, %d gone, %d new" % (len(ca), len(cb), len(ca - cb), len(cb - ca)))
    for c in sorted(ca - cb)[:40]:
        print("  - " + c)
    for c in sorted(cb - ca)[:40]:
        print("  + " + c)
    ha, hb = A["heights"], B["heights"]
    n = 0
    for zi, (ra, rb) in enumerate(zip(ha["rows"], hb["rows"])):
        for xi, (va, vb) in enumerate(zip(ra, rb)):
            if va != vb:
                n += 1
                if n <= 40:
                    print("  vertex %d,%d: %d -> %d" % (ha["x0"] + xi, ha["z0"] + zi, va, vb))
    print("vertices changed: %d" % n)


def main(argv):
    cmd = argv[1]
    if cmd == "diff":
        diff(argv[2], argv[3])
        return
    ft_r2.js_orig = ft_r2.js
    ft_r2.js = js
    r2 = ft_r2.R2()
    try:
        if cmd == "state":
            a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            st = state(r2, a, b)
            json.dump(st, open(argv[4], "w"))
            print("funds %s, %d occupant records" % (st["funds"], len(st["cells"])))
        elif cmd == "mode":
            print(json.dumps(r2.s.job({"kind": "mode", "mode": int(argv[2])})))
        elif cmd == "case":
            import time
            import sc3io
            net, a, b = int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4])
            b0, b1, out = nb_drive.xy(argv[5]), nb_drive.xy(argv[6]), argv[7]
            inst = os.environ.get("SC3MODS_DIR") or os.path.join(HERE, "..", "..", "..", "..", "inst")
            logs = {n: os.path.join(inst, n) for n in ("sc3netmod.log", "sc3resize.log", "sc3undo.log")}
            sizes = {n: os.path.getsize(f) if os.path.exists(f) else 0 for n, f in logs.items()}
            print("centre", json.dumps(r2.job({"kind": "center", "x": (a[0] + b[0]) // 2, "z": (a[1] + b[1]) // 2})), flush=True)
            time.sleep(2)
            sc3io.key(r2.h, 0x50)                           # pause (sc3resize P), after the attach
            time.sleep(3)
            json.dump(state(r2, b0, b1), open(out + "_before.json", "w"))
            r2.post_undo(11)                                # sc3undo TEST: journal count -> sc3undo.log
            time.sleep(1)
            print("drag", json.dumps(r2.drag(net, a, b, "--real" in argv)), flush=True)
            time.sleep(3)
            json.dump(state(r2, b0, b1), open(out + "_after.json", "w"))
            r2.post_undo(11)
            time.sleep(1)
            if "--undo" in argv:                           # one Undo step, then the state again
                r2.post_undo(1)
                time.sleep(5)
                json.dump(state(r2, b0, b1), open(out + "_undo.json", "w"))
                r2.post_undo(11)
                time.sleep(1)
            if "--keep-paused" not in argv:
                sc3io.key(r2.h, 0x50)
            print("== before -> after")
            diff(out + "_before.json", out + "_after.json")
            if "--undo" in argv:
                print("== before -> after one undo")
                diff(out + "_before.json", out + "_undo.json")
            for n, f in logs.items():
                with open(f, "rb") as fh:
                    fh.seek(sizes[n])
                    for ln in fh.read().decode("cp1252", "replace").splitlines():
                        if any(k in ln for k in ("forcetunnel", "forcerows", "forcebridge", "ROADMENU> ", "APPLY>", "JOURNAL>", "UNDO>", "TEST> city")):
                            print("%s: %s" % (n, ln.strip()[:300]))
        elif cmd == "drag":
            print(json.dumps(r2.drag(int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4]), "--real" in argv)))
    finally:
        r2.close()


if __name__ == "__main__":
    main(sys.argv)
