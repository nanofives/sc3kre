#!/usr/bin/env python3
r"""roadpanel2_drive.py - posted-input checks of the Roads panel (stream roadpanel2, round 2026-12-09). No cursor, no focus.

SC3_PID = the game, SC3RESIZE_FRAMEDUMP = the frame-dump prefix it was started with, RP2_LOG = its sc3resize.log,
RP2_OUT = where JPEG pictures go (default MAIN\verify\roadpanel2\owner_shots).

  py -3.12 roadpanel2_drive.py size W H            client size (sc3io.resize_client: WM_SIZING + SetWindowPos, no focus)
  py -3.12 roadpanel2_drive.py tool road|rail|query  pick the tool (menu command through roadover_drive.py)
  py -3.12 roadpanel2_drive.py shot NAME           frame dump -> NAME.jpg (1400 px wide) in RP2_OUT, BMP deleted
  py -3.12 roadpanel2_drive.py panel               the last placement line of the panel (drawn rect, factor)
  py -3.12 roadpanel2_drive.py click LX,LY         posted left click at panel-local NATIVE point LX,LY (mapped to the
                                                   drawn panel through its factor; DLGSCALE maps it back)
  py -3.12 roadpanel2_drive.py drag LX,LY DX,DY    press at panel-local LX,LY, move by DX,DY client px in 12 steps, release
  py -3.12 roadpanel2_drive.py run                 unpause (posted P) when paused
  py -3.12 roadpanel2_drive.py key VK              posted key (0x09 TAB, 0x78 F9, 0x0D Enter, 0x1B Escape)
"""
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sc3io  # noqa: E402

MAIN = os.path.abspath(os.path.join(HERE, "..", "..", "..", "..", ".."))   # dev\<name>\wt\re\tools -> MAIN
OUT = os.environ.get("RP2_OUT", os.path.join(MAIN, "verify", "roadpanel2", "owner_shots"))
LOG = os.environ.get("RP2_LOG", os.path.join(MAIN, "dev", "roadpanel2", "inst", "sc3resize.log"))
# roadpanel3: also the embedded line ("embedded in the bar at native [...], drawn [...] (client WxH, HUD factor F, ...")
PLACE = re.compile(r"ROADPANEL> (docked|floating|embedded in the bar) at native \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\], drawn \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] "
                   r"\(client (\d+)x(\d+), (?:dialog|HUD) factor ([\d.]+)")


def hwnd():
    return sc3io.game_hwnd(sc3io.game_pid())


def panel():
    last = None
    with open(LOG, encoding="latin-1", errors="replace") as f:
        for ln in f:
            m = PLACE.search(ln)
            if m:
                last = m
    if not last:
        raise SystemExit("no ROADPANEL placement line in " + LOG)
    g = last.groups()
    return {"mode": g[0], "native": list(map(int, g[1:5])), "drawn": list(map(int, g[5:9])),
            "client": (int(g[9]), int(g[10])), "f": float(g[11])}


def to_client(lx, ly):
    p = panel()
    return int(p["drawn"][0] + (lx + 0.5) * p["f"]), int(p["drawn"][1] + (ly + 0.5) * p["f"])


def shot(name):
    pre = os.environ["SC3RESIZE_FRAMEDUMP"]
    bmp = pre + name + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    open(pre + "req", "w").write(name + "\n")
    for _ in range(150):
        if os.path.exists(bmp) and not os.path.exists(pre + "req"):
            break
        time.sleep(0.1)
    time.sleep(0.4)
    from PIL import Image
    im = Image.open(bmp).convert("RGB")
    if im.width > 1400:
        im = im.resize((1400, round(im.height * 1400 / im.width)), Image.LANCZOS)
    os.makedirs(OUT, exist_ok=True)
    out = os.path.join(OUT, name + ".jpg")
    im.save(out, quality=88)
    os.remove(bmp)
    print("shot", out)


def main(a):
    verb = a[1]
    if verb == "size":
        print("client", sc3io.resize_client(hwnd(), int(a[2]), int(a[3])))
        time.sleep(1.5)
    elif verb == "tool":
        r = subprocess.run([sys.executable, os.path.join(HERE, "roadover_drive.py"), "tool", a[2]], capture_output=True, text=True)
        print((r.stdout + r.stderr).strip().splitlines()[-1:])
        time.sleep(1.0)
    elif verb == "shot":
        shot(a[2])
    elif verb == "panel":
        print(panel())
    elif verb == "click":
        lx, ly = map(int, a[2].split(","))
        x, y = to_client(lx, ly)
        sc3io.click(hwnd(), x, y)
        time.sleep(0.6)
        print("click local", (lx, ly), "client", (x, y))
    elif verb == "drag":
        lx, ly = map(int, a[2].split(","))
        dx, dy = map(int, a[3].split(","))
        h = hwnd()
        x, y = to_client(lx, ly)
        sc3io.move(h, x, y)
        time.sleep(0.2)
        sc3io._post(h, 0x201, 1, sc3io._lp(x, y))
        time.sleep(0.2)
        for s in range(1, 13):
            sc3io._post(h, 0x200, 1, sc3io._lp(x + dx * s // 12, y + dy * s // 12))
            time.sleep(0.06)
        time.sleep(0.2)
        sc3io._post(h, 0x202, 0, sc3io._lp(x + dx, y + dy))
        time.sleep(1.0)
        print("drag from", (x, y), "by", (dx, dy))
    elif verb == "run":   # unpause with a posted P only when the sim is paused (sc3pause reads the state, no attach)
        import sc3pause
        pid = sc3io.game_pid()
        for _ in range(3):
            if not sc3pause.sim_paused(pid):
                break
            sc3io.key(hwnd(), 0x50)
            time.sleep(1.0)
        print("paused" if sc3pause.sim_paused(pid) else "running")
    elif verb == "key":
        sc3io.key(hwnd(), int(a[2], 0))
        time.sleep(0.6)
        print("key", a[2])
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
