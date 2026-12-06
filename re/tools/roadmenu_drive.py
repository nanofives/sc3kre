#!/usr/bin/env python3
r"""roadmenu_drive.py - posted-input cases for the ROADMENU block (stream roadmenu, round 2026-12-06). No cursor, no focus.

SC3_PID = the game, SC3_CITY = the save it loaded (cell -> pixel map), SC3RESIZE_FRAMEDUMP = the prefix the game was
started with (in-game frame dumps). Wraps roadover_drive.py (camera, road tool, hold / release, shot).

  py -3.12 roadmenu_drive.py case NAME CAMX,CAMZ ZOOM X0,Z0 X1,Z1 OUTDIR   camera, road tool, hold (shot NAME_hold),
                                                                         release (shot NAME_built)
  py -3.12 roadmenu_drive.py hold NAME X0,Z0 X1,Z1 OUTDIR                 hold + shot only (refusal cases), then Escape
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
RD = os.path.join(HERE, "roadover_drive.py")


def rd(*a):
    r = subprocess.run([sys.executable, RD] + list(a), capture_output=True, text=True)
    out = (r.stdout + r.stderr).strip().splitlines()
    print("  ", a[0], out[-1] if out else "")
    return r.returncode


def shot(outdir, tag):
    rd("shot", os.path.join(outdir, tag + ".png"))


def main(a):
    verb = a[1]
    if verb == "case":
        name, cam, zoom, p0, p1, outdir = a[2], a[3], a[4], a[5], a[6], a[7]
        rd("cam", cam, zoom)
        rd("tool", "road")
        rd("hold", p0, p1)
        time.sleep(0.6)
        shot(outdir, name + "_hold")
        rd("release", p1)
        time.sleep(2.5)   # retile + sc3netmod pass
        rd("key", "0x1B")
        time.sleep(0.8)
        shot(outdir, name + "_built")
    elif verb == "hold":
        name, p0, p1, outdir = a[2], a[3], a[4], a[5]
        rd("tool", "road")
        rd("hold", p0, p1)
        time.sleep(0.6)
        shot(outdir, name + "_hold")
        rd("key", "0x1B")
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
