#!/usr/bin/env python3
r"""spb_build.py - posted-input lab for the one-piece bridges (stream spbridge): avenue drags that build parallel road
bridges, one per family. SC3_PID / SC3_CITY as roadover_drive.py. Start the game with SC3RESIZE_ROADMENU_MODE=1 (the
Road tool lays two rows) and, for bridges over land, SC3NETMOD_FORCESPAN=2. Each drag: camera on its middle, Road
tool, posted drag, then a posted click on "Si" of the bridge question (one question per avenue, roadmenu ONEASK).

  py -3.12 spb_build.py X0,Z0 X1,Z1 [X0,Z0 X1,Z1 ...] [--gz] [--tool road|rail|hway]

--gz (stream spbridge2): the drag goes through fb_drive.py gzdrag (the engine's own GZ mouse events) and the bridge
question is answered Yes inside the call, a refusal (0x285) answered No: no modal dialog stays up. Measured
2026-12-07: with posted input a 0x285 refusal dialog stayed open for 150 s while this driver posted Escape and tool
commands, and on closing it the game faulted in cSLCityViewSelectionHandler::UpdateStatusDisplay (SIMNTWRK
0x1002596b, *(this+0x14) NULL) called from CVOnMouseUpL 0x10025b3c. Drag starts and ends need 4 land cells beyond the
water (the stock approach, re/analysis/FORCE_BRIDGE.md 1): spb_water.py finds them.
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
    gz = "--gz" in a
    tool = "road"
    if "--tool" in a:                          # stream hwrail1: rail / hway drags (roadover_drive tool names)
        tool = a[a.index("--tool") + 1]
        del a[a.index("--tool"):a.index("--tool") + 2]
    a = [t for t in a if t != "--gz"]
    if len(a) < 3 or len(a) % 2 == 0:
        print(__doc__)
        return 2
    for i in range(1, len(a), 2):
        p0, p1 = a[i], a[i + 1]
        x0, z0 = map(int, p0.split(","))
        x1, z1 = map(int, p1.split(","))
        for _ in range(2):                      # the first camera call can leave the old centre: set it twice
            run(RD, "cam", "%d,%d" % ((x0 + x1) // 2, (z0 + z1) // 2), "2")
        run(RD, "tool", tool)
        time.sleep(0.5)
        if gz:
            sys.path.insert(0, os.path.dirname(RD))
            import roadover_drive as R
            q0, q1 = R.px((x0, z0)), R.px((x1, z1))
            run(os.path.join(HERE, "fb_drive.py"), "gzdrag", "%d,%d" % q0, "%d,%d" % q1)
            time.sleep(3)
            continue
        run(RD, "drag", p0, p1)
        time.sleep(2.5)
        run(CLI, "click", "441", "357")         # Si on the bridge question (Engineer's Report, 800x600)
        time.sleep(4)
        run(RD, "key", "0x1B")
        time.sleep(0.5)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
