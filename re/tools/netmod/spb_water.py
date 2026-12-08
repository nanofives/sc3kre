#!/usr/bin/env python3
r"""spb_water.py - water map of the loaded city and candidate avenue spans over water (stream spbridge2).

SC3_PID = the game (running, not paused). One Frida attach, reads only (fb_probe.py's probe: IsWater, the surface
occupant). Writes OUT.txt (one row per z: '~' water, '=' water with an occupant, '#' occupied land, '.' free land) and prints, per wanted span
length, the first straight pair of rows (2 cells wide, along x or z) whose cells are water for exactly that many cells
with free dry land at both ends (2 cells each side for the ramp and the approach).

  py -3.12 spb_water.py OUT.txt [--spans 4,6-9,12,20] [--box X0,Z0,X1,Z1] [--width N]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import fb_probe  # noqa: E402
import sc3io  # noqa: E402
import sc3pause  # noqa: E402


def scan(box):
    import frida
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "spb_water")
    s = frida.attach(pid)
    sc = s.create_script(fb_probe.JS)
    sc.load()
    x0, z0, x1, z1 = box
    cells = {}
    try:
        for zs in range(z0, z1 + 1, 32):
            for r in sc.exports_sync.probe(x0, zs, x1, min(z1, zs + 31)):
                cells[(r["x"], r["z"])] = r
    finally:
        sc.unload()
        s.detach()
    return cells


def kind(r):
    if r is None or r.get("out"):
        return " "
    if r.get("w"):
        return "=" if "cls" in r else "~"          # '=' water with something on it (a bridge)
    return "#" if "cls" in r else "."


LAND = "."                          # --trees: '#' (an occupant: trees, the road tool clears them) counts as land too
SAME_LEVEL = False                  # --level: every water cell of both rows at one altitude (the pond pair at z 27 / 28
                                    # had 81 under one row and 80 under the other: the second row's terraform hit the
                                    # first row's bridge, refusal 0x285)
BANK_H = 2                          # --bank H: bank cells at least H above the water, the approach cell as high


APPROACH = 4                        # land cells each side: the stock approach is validated on vertices -4..-1, +1..+4
WIDTH = 2                           # --width N (stream hwrail1): rows across (2 = a pair; 4 = two highways side by side)


def find(cells, box, n, used):
    """first pair of rows (along x or z) with water for exactly n cells, APPROACH land cells (no water) on both sides,
    both rows the same, the bank cells at least BANK_H above the water. -> (axis, drag start, drag end): the drag runs
    from APPROACH + 1 cells before the water to APPROACH + 1 after it (roadmenu's water pair: drag 28..44 over 33..39)."""
    x0, z0, x1, z1 = box
    k = lambda x, z: kind(cells.get((x, z)))
    A = APPROACH
    for axis in ("x", "z"):
        for c in range(z0 if axis == "x" else x0, (z1 if axis == "x" else x1)):
            for a in range((x0 if axis == "x" else z0) + A + 1, (x1 if axis == "x" else z1) - n - A - 1):
                ok = True
                for row in range(c, c + WIDTH):
                    at = (lambda i, row=row: k(i, row)) if axis == "x" else (lambda i, row=row: k(row, i))
                    if any(at(i) not in LAND for i in list(range(a - A - 1, a)) + list(range(a + n, a + n + A + 1))):
                        ok = False
                    if ok and any(at(i) != "~" for i in range(a, a + n)):
                        ok = False
                    if ok and BANK_H:
                        alt = (lambda i, row=row: cells[(i, row) if axis == "x" else (row, i)]["a"])
                        wa = min(alt(i) for i in range(a, a + n))
                        if alt(a - 1) < wa + BANK_H or alt(a + n) < wa + BANK_H:
                            ok = False
                    if ok and SAME_LEVEL:
                        alt = (lambda i, row=row: cells[(i, row) if axis == "x" else (row, i)]["a"])
                        lv = {alt(i) for i in range(a, a + n)}
                        if len(lv) != 1 or (row > c and lv != lv0):
                            ok = False
                        lv0 = lv
                    if not ok:
                        break
                cellset = {(i, row) if axis == "x" else (row, i) for row in range(c - 1, c + WIDTH + 1)
                           for i in range(a - A - 2, a + n + A + 2)}
                if ok and not (cellset & used):
                    used |= cellset
                    if axis == "x":
                        return "x", (a - A - 1, c), (a + n + A, c)
                    return "z", (c, a - A - 1), (c, a + n + A)
    return None


def main(a):
    if len(a) < 2:
        print(__doc__)
        return 2
    spans = ["4", "7", "12", "20"]
    if "--spans" in a:
        spans = a[a.index("--spans") + 1].split(",")          # N or LO-HI (the first length found in the range)
    box = (0, 0, 255, 255)
    if "--box" in a:
        box = tuple(int(t) for t in a[a.index("--box") + 1].split(","))
    global BANK_H, LAND, SAME_LEVEL, WIDTH
    if "--width" in a:
        WIDTH = int(a[a.index("--width") + 1])
    SAME_LEVEL = "--level" in a
    if "--trees" in a:
        LAND = ".#"
    if "--bank" in a:
        BANK_H = int(a[a.index("--bank") + 1])
    cells = scan(box)
    with open(a[1], "w") as fh:
        for z in range(box[1], box[3] + 1):
            fh.write("".join(kind(cells.get((x, z))) for x in range(box[0], box[2] + 1)) + "\n")
    used = set()
    for sp in spans:
        lo, hi = (int(t) for t in sp.split("-")) if "-" in sp else (int(sp), int(sp))
        f, n = None, lo
        for n in range(lo, hi + 1):
            f = find(cells, box, n, used)
            if f:
                break
        # the drag: from the dry cell before the water to the dry cell after it (the ramps), first row; the Avenue
        # mode adds the second row on the side roadmenu picks (verify with the cell read after the build)
        print("span %d: %s" % (n, "none found" if not f else "%s axis, drag %d,%d -> %d,%d (rows %s)" % (
            f[0], f[1][0], f[1][1], f[2][0], f[2][1], "z %d,%d" % (f[1][1], f[1][1] + 1) if f[0] == "x" else
            "x %d,%d" % (f[1][0], f[1][0] + 1))), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
