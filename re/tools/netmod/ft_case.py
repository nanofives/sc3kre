#!/usr/bin/env python3
r"""ft_case.py NAME NET X0,Z X1,Z [--real] [--level stock|cut] [--nobuild] - one forced-tunnel picture case (round 12-06):
centre the view on the run, nudge-scroll so the view repaints, shot NAME_before, build through manager vt+0xf0 (ft_drive),
shot NAME_after, heights of the run box before/after into NAME_heights.txt. Pictures in MAIN\verify\forcetunnel\owner_shots.
SC3_PID = your game."""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
OUT = os.environ.get("FT_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "verify", "forcetunnel", "owner_shots"))
PY = sys.executable


def run(*a, timeout=600):
    r = subprocess.run([PY, *a], capture_output=True, text=True, timeout=timeout)
    return (r.stdout + r.stderr).strip()


def nudge():
    import sc3io
    h = sc3io.game_hwnd()
    sc3io.scroll(h, "left", 1, hold=0.01)
    sc3io.scroll(h, "right", 1, hold=0.01)
    sc3io.end_scroll()


def heights(a, b, pad=3):
    x0, z0 = [int(v) for v in a.split(",")]
    x1, z1 = [int(v) for v in b.split(",")]
    lo = "%d,%d" % (min(x0, x1) - pad, min(z0, z1) - pad)
    hi = "%d,%d" % (max(x0, x1) + pad, max(z0, z1) + pad)
    return run(os.path.join(HERE, "ft_drive.py"), "heights", lo, hi)


def main(argv):
    name, net, a, b = argv[1], argv[2], argv[3], argv[4]
    os.makedirs(OUT, exist_ok=True)
    x0, z0 = [int(v) for v in a.split(",")]
    x1, z1 = [int(v) for v in b.split(",")]
    print(run(os.path.join(HERE, "nb_drive.py"), "center", "%d,%d" % ((x0 + x1) // 2, (z0 + z1) // 2)))
    nudge()
    hb = heights(a, b)
    print(run(os.path.join(HERE, "ft_shot.py"), os.path.join(OUT, name + "_before.png")))
    if "--nobuild" in argv:
        return
    args = [os.path.join(HERE, "ft_drive.py"), "build", net, a, b] + (["--real"] if "--real" in argv else [])
    print(run(*args))
    time.sleep(1)
    nudge()
    ha = heights(a, b)
    print(run(os.path.join(HERE, "ft_shot.py"), os.path.join(OUT, name + "_after.png")))
    with open(os.path.join(OUT, "..", name + "_heights.txt"), "w") as f:
        f.write("BEFORE\n" + hb + "\n\nAFTER\n" + ha + "\n")


if __name__ == "__main__":
    main(sys.argv)
