#!/usr/bin/env python3
r"""avbridge_drive.py - posted-input lab for AVB (stream roadmenu round 3, 2026-12-06): an avenue across two parallel
forced bridges on flat land in Roadless Paradise, then the approach avenues on both banks.

SC3_PID, SC3_CITY, SC3RESIZE_FRAMEDUMP as roadover_drive.py. The game must start with SC3RESIZE_ROADMENU_MODE=1 and
SC3NETMOD_FORCESPAN=2 and an sc3netmod.dll that has forcebridge's batch (sc3_force_bridge_batch) and AVB.

  py -3.12 avbridge_drive.py lab OUTDIR [Z]     rows Z and Z-1 (default 24): bridge drag x 45..57, yes, force off,
                                                approaches x 37..44 and 58..65, shots
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
RD = os.path.join(HERE, "roadover_drive.py")
CLI = os.path.join(HERE, "sc3io_cli.py")


def run(*a):
    r = subprocess.run([sys.executable] + list(a), capture_output=True, text=True)
    out = (r.stdout + r.stderr).strip().splitlines()
    print("  ", os.path.basename(a[0]), " ".join(a[1:]), "->", out[-1] if out else "")


def main(a):
    if len(a) < 3 or a[1] != "lab":
        print(__doc__)
        return 2
    out = a[2]
    z = int(a[3]) if len(a) > 3 else 24
    run(RD, "cam", "51,%d" % (z - 3), "3")
    run(RD, "tool", "road"); time.sleep(0.5)
    run(RD, "drag", "45,%d" % z, "57,%d" % z); time.sleep(2.5)
    run(RD, "shot", os.path.join(out, "avb_ask.png"))
    run(CLI, "click", "441", "357"); time.sleep(5)              # Si on the bridge question (one per drag)
    run(RD, "tool", "road"); time.sleep(0.6)
    run(CLI, "click", "504", "136"); time.sleep(0.6)            # the panel's Forzar puente box: off
    run(RD, "cam", "47,%d" % (z - 3), "3")
    run(RD, "tool", "road"); time.sleep(0.5)
    run(RD, "drag", "37,%d" % z, "44,%d" % z); time.sleep(3)
    run(RD, "cam", "58,%d" % z, "3")
    run(RD, "tool", "road"); time.sleep(0.5)
    run(RD, "drag", "58,%d" % z, "65,%d" % z); time.sleep(3)
    run(RD, "key", "0x1B"); time.sleep(0.5)
    run(RD, "cam", "51,%d" % (z - 2), "2"); time.sleep(1)
    run(RD, "shot", os.path.join(out, "avb_built.png"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
