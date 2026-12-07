#!/usr/bin/env python3
r"""spb_build.py - posted-input lab for the one-piece bridges (stream spbridge): avenue drags that build parallel road
bridges, one per family. SC3_PID / SC3_CITY as roadover_drive.py. Start the game with SC3RESIZE_ROADMENU_MODE=1 (the
Road tool lays two rows) and, for bridges over land, SC3NETMOD_FORCESPAN=2. Each drag: camera on its middle, Road
tool, posted drag, then a posted click on "Si" of the bridge question (one question per avenue, roadmenu ONEASK).

  py -3.12 spb_build.py X0,Z0 X1,Z1 [X0,Z0 X1,Z1 ...]
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
RD = os.path.join(HERE, "..", "roadover_drive.py")
CLI = os.path.join(HERE, "..", "sc3io_cli.py")


def run(*a):
    r = subprocess.run([sys.executable, "-B"] + list(a), capture_output=True, text=True)
    out = (r.stdout + r.stderr).strip().splitlines()
    print("  ", os.path.basename(a[0]), " ".join(a[1:]), "->", out[-1] if out else "", flush=True)


def main(a):
    if len(a) < 3 or len(a) % 2 == 0:
        print(__doc__)
        return 2
    for i in range(1, len(a), 2):
        p0, p1 = a[i], a[i + 1]
        x0, z0 = map(int, p0.split(","))
        x1, z1 = map(int, p1.split(","))
        for _ in range(2):                      # the first camera call can leave the old centre: set it twice
            run(RD, "cam", "%d,%d" % ((x0 + x1) // 2, (z0 + z1) // 2), "2")
        run(RD, "tool", "road")
        time.sleep(0.5)
        run(RD, "drag", p0, p1)
        time.sleep(2.5)
        run(CLI, "click", "441", "357")         # Si on the bridge question (Engineer's Report, 800x600)
        time.sleep(4)
        run(RD, "key", "0x1B")
        time.sleep(0.5)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
