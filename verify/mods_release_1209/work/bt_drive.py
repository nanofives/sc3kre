#!/usr/bin/env python3
r"""bt_drive.py - stream bptotal driver. SC3_PID = my game. Posted window messages + Frida game calls only (no cursor).

  py bt_drive.py px X,Z                      client pixel of cell X,Z (PerformPick search, radius 48 around the iso estimate)
  py bt_drive.py drag NET X0,Z0 X1,Z1        pick the tool (sc3undo test command) and drag with POSTED messages from the
                                             pixel of X0,Z0 to the pixel of X1,Z1, then release. Nothing is answered: the
                                             game (or the Puente window) asks; answer with `click`.
  py bt_drive.py click X Y                   posted left click at client X,Y
  py bt_drive.py lit X0,Z0 X1,Z1             cells the held tool lights now (highlighter low nibble 1)
"""
import json
import os
import sys
import time

M = r"<repo>\dev\rel1209\wt\re\tools"
sys.path.insert(0, os.path.join(M, "netmod"))
sys.path.insert(0, M)
import ft_r2  # noqa: E402
import nb_drive  # noqa: E402
import sc3io  # noqa: E402


def px(r2, x, z, r=48):
    p = r2.px(x, z, r)
    if "error" in p:
        p = r2.px(x, z, 160)
    return p


def post(h, msg, x, y, down):
    sc3io._post(h, msg, 1 if down else 0, sc3io._lp(int(x), int(y)))
    time.sleep(0.05)


def main(argv):
    cmd = argv[1]
    if cmd == "click":
        h = sc3io.game_hwnd()
        sc3io.click(h, int(argv[2]), int(argv[3]))
        print("clicked", argv[2], argv[3])
        return 0
    r2 = ft_r2.R2()
    try:
        if cmd == "px":
            print(json.dumps(px(r2, *nb_drive.xy(argv[2]))))
        elif cmd == "lit":
            a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            print(json.dumps(r2.s.job({"kind": "hl", "x0": a[0], "z0": a[1], "x1": b[0], "z1": b[1]})))
        elif cmd == "drag":
            net, a, b = int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4])
            p0, p1 = px(r2, *a), px(r2, *b)
            if "error" in p0 or "error" in p1:
                print(json.dumps({"error": "pixel", "p0": p0, "p1": p1}))
                return 1
            r2.post_undo(10, ft_r2.TOOL[net])
            time.sleep(1.2)
            h = r2.h
            for _ in range(int(os.environ.get("BT_TAB", "0"))):   # ROADMENU: TAB = next width (Calle, Avenida, Bulevar)
                sc3io.key(h, 0x09)
                time.sleep(0.6)
            post(h, 0x200, p0["x"], p0["y"], 0)
            post(h, 0x201, p0["x"], p0["y"], 1)
            for k in range(1, 13):
                post(h, 0x200, p0["x"] + (p1["x"] - p0["x"]) * k / 12, p0["y"] + (p1["y"] - p0["y"]) * k / 12, 1)
                time.sleep(0.06)
            box = {"x0": min(a[0], b[0]) - 3, "z0": min(a[1], b[1]) - 3, "x1": max(a[0], b[0]) + 3, "z1": max(a[1], b[1]) + 3}
            want = int(os.environ.get("BT_LIT", "0")) or (abs(b[0] - a[0]) + abs(b[1] - a[1]) + 1)
            for k in range(40):                       # wait until the tool has lit the whole drag (its path compute
                time.sleep(0.25)                      # follows the posted moves with a delay)
                lit = r2.s.job(dict(box, kind="hl"))
                n = len(lit.get("cells", [])) + len(lit.get("red", []))
                if n >= want:
                    break
                post(h, 0x200, p1["x"] + (k % 2), p1["y"], 1)
            r2.close() if hasattr(r2, "close") else None
            r2 = None
            post(h, 0x202, p1["x"], p1["y"], 0)
            print(json.dumps({"p0": p0, "p1": p1, "lit": len(lit.get("cells", [])), "red": len(lit.get("red", [])),
                              "ends": [lit["cells"][0], lit["cells"][-1]] if lit.get("cells") else None}))
    finally:
        if r2 is not None and hasattr(r2, "s"):
            try:
                r2.s.close()
            except Exception:
                pass
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
