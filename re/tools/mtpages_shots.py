#!/usr/bin/env python3
r"""mtpages_shots.py - posted-input pictures of the "Activar mods" pages (roadmenu round 2, 2026-12-06).

SC3_PID = the game (a city open), SC3RESIZE_FRAMEDUMP = the prefix it was started with. Coordinates are client pixels
at 800x600 (side panel options button, Preferencias first flyout item, "Opciones de mods", "Activar mods", page button);
--scale F multiplies them for an enlarged HUD (Auto at 1600x900 = 2 when the dialog is scaled by DLGSCALE).

  py -3.12 mtpages_shots.py OUTDIR TAG [--scale F]
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CLI = os.path.join(HERE, "sc3io_cli.py")
RD = os.path.join(HERE, "roadover_drive.py")


def run(*a):
    r = subprocess.run([sys.executable] + list(a), capture_output=True, text=True)
    return (r.stdout + r.stderr).strip()


def main(a):
    out, tag = a[1], a[2]
    f = float(a[a.index("--scale") + 1]) if "--scale" in a else 1.0
    pts = {k: (int(x * f), int(y * f)) for k, (x, y) in
           {"opts": (765, 380), "prefs": (717, 140), "mods": (240, 514), "toggle": (540, 114), "page": (436, 513),
            "back": (220, 513)}.items()}
    if "--dialog-only" not in a:
        run(CLI, "click", *map(str, pts["opts"])); time.sleep(1)
        run(CLI, "click", *map(str, pts["prefs"])); time.sleep(2)
    run(CLI, "click", *map(str, pts["mods"])); time.sleep(1.5)
    print(run(RD, "shot", os.path.join(out, tag + "_modsopt.png")).splitlines()[-1])
    run(CLI, "click", *map(str, pts["toggle"])); time.sleep(1.5)
    print(run(RD, "shot", os.path.join(out, tag + "_page1.png")).splitlines()[-1])
    run(CLI, "click", *map(str, pts["page"])); time.sleep(1.5)
    print(run(RD, "shot", os.path.join(out, tag + "_page2.png")).splitlines()[-1])
    run(CLI, "key", "0x1B"); time.sleep(1)   # Escape closes Preferencias without saving
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
