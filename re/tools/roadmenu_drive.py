#!/usr/bin/env python3
r"""roadmenu_drive.py - posted-input cases for the ROADMENU block (stream roadmenu, round 2026-12-06). No cursor, no focus.

SC3_PID = the game, SC3_CITY = the save it loaded (cell -> pixel map), SC3RESIZE_FRAMEDUMP = the prefix the game was
started with (in-game frame dumps). Wraps roadover_drive.py (camera, road tool, hold / release, shot).

  py -3.12 roadmenu_drive.py case NAME CAMX,CAMZ ZOOM X0,Z0 X1,Z1 OUTDIR   camera, road tool, hold (shot NAME_hold),
                                                                         release (shot NAME_built)
  py -3.12 roadmenu_drive.py hold NAME X0,Z0 X1,Z1 OUTDIR                 hold + shot only (refusal cases), then Escape
  py -3.12 roadmenu_drive.py press X0,Z0 X1,Z1 DX,DY [up]                 round 4: press DX,DY pixels off X0,Z0's centre (the
                                                                         avenue side follows the press point), move to X1,Z1,
                                                                         keep the button down ("up": release = build)
  py -3.12 roadmenu_drive.py tab [N]                                      round 4: N posted TAB presses (default 1)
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
    elif verb == "press":   # round 4
        sys.path.insert(0, HERE)
        sys.path.insert(0, os.path.join(HERE, "netmod"))
        import sc3io
        import roadover_drive as rdv
        h = sc3io.game_hwnd(sc3io.game_pid())
        p0, p1 = rdv.px(rdv.cell(a[2])), rdv.px(rdv.cell(a[3]))
        dx, dy = map(int, a[4].split(","))
        q0 = (p0[0] + dx, p0[1] + dy)
        q1 = (p1[0] + dx, p1[1] + dy)
        sc3io.move(h, *q0)
        time.sleep(0.3)
        sc3io._post(h, 0x201, 1, sc3io._lp(*q0))
        time.sleep(0.2)
        for s_ in range(1, 13):
            sc3io._post(h, 0x200, 1, sc3io._lp(q0[0] + (q1[0] - q0[0]) * s_ // 12, q0[1] + (q1[1] - q0[1]) * s_ // 12))
            time.sleep(0.06)
        if len(a) > 5 and a[5] == "up":
            time.sleep(0.3)
            sc3io._post(h, 0x202, 0, sc3io._lp(*q1))
            time.sleep(2.0)
        print("press", a[2], a[3], "pixels", q0, q1)
    elif verb == "tab":   # round 4
        sys.path.insert(0, HERE)
        import sc3io
        h = sc3io.game_hwnd(sc3io.game_pid())
        for _ in range(int(a[2]) if len(a) > 2 else 1):
            sc3io.key(h, 0x09)
            time.sleep(0.4)
        print("tab", a[2] if len(a) > 2 else 1)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
