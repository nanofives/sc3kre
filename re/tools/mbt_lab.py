#!/usr/bin/env python3
"""mbt_lab.py - main-menu button checks for stream menubtn (posted input + SC3RESIZE_FRAMEDUMP only).

Needs a game started with `sc3dev.ps1 run <name>` and SC3RESIZE_FRAMEDUMP=<prefix>, SC3PERF_OVERLAY=1 (the menu
presents only on change). SC3_PID selects the game. Never moves the real cursor or takes the foreground.

  py -3.12 re/tools/mbt_lab.py <prefix> <outdir> [steps...]
steps (default: menu idle hover_mp hover_sty click_sty close_stub click_mp):
  menu        post Esc (title picture) and wait for "MENUBTN> ... button(s) added" in the log
  idle        dump the menu
  hover_mp    posted mouse moves onto the Multiplayer sheet, then 8 frames in a burst
  hover_sty   same on the Styles sheet
  click_sty   posted click on Styles, dump
  close_stub  posted click on the stub's Cerrar, dump
  click_mp    posted click on Multiplayer, dump after 1 s (the window opens on sc3mp's next tick)
  away        move the pointer to an empty spot, dump
  click:x,y  move:x,y  dump:tag  key:0x1b  sleep:s    generic steps
  burst:tag:n   the next n presents (SC3PERF_OVERLAY=1 presents every frame: 60 = about 1 s, 10 hover steps)
  size:w,h      client size via sc3io.resize_client (no activation); 1200,900 = MENUSCALE x1.5
  msdump:tag    one scaled client picture (needs SC3RESIZE_MENUSCALE_DUMP=<prefix>), the other dump files deleted
The click points are paper points of each sheet (screen coords at Normal scale = client coords).
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sc3io  # noqa: E402
from PIL import Image  # noqa: E402

PT_MP = (640, 145)       # on the Multiplayer paper (sheet at 568,62)
PT_STY = (150, 140)      # on the Styles paper (sheet at 84,60)
PT_AWAY = (760, 560)


def dump(prefix, outdir, tag, n=1, timeout=6.0):
    req = prefix + "req"
    with open(req, "w") as f:
        f.write(tag if n == 1 else "%s %d" % (tag, n))
    t0 = time.time()
    while os.path.exists(req) and time.time() - t0 < timeout:
        time.sleep(0.1)
    time.sleep(0.4 if n == 1 else 0.2 + n * 0.12)
    outs = []
    names = [prefix + tag + ".bmp"] if n == 1 else [prefix + "%s_%02d.bmp" % (tag, k) for k in range(n)]
    for b in names:
        if os.path.exists(b):
            png = os.path.join(outdir, os.path.basename(b)[len(os.path.basename(prefix)):-4] + ".png")
            Image.open(b).convert("RGB").save(png)
            os.remove(b)
            outs.append(png)
    print("dump %s -> %d file(s)" % (tag, len(outs)), flush=True)
    return outs


def msdump(msprefix, outdir, tag, timeout=6.0):
    """MENUSCALE dump: <prefix>req -> <prefix>NNN_client.bmp (+ frame, picture, mask, ring: deleted here)."""
    d = os.path.dirname(msprefix)
    base = os.path.basename(msprefix)
    before = set(os.listdir(d))
    open(msprefix + "req", "w").close()
    t0 = time.time()
    while os.path.exists(msprefix + "req") and time.time() - t0 < timeout:
        time.sleep(0.1)
    time.sleep(0.8)
    new = [f for f in os.listdir(d) if f.startswith(base) and f not in before]
    for f in new:
        if f.endswith("_client.bmp"):
            Image.open(os.path.join(d, f)).convert("RGB").save(os.path.join(outdir, tag + ".png"))
        os.remove(os.path.join(d, f))
    print("msdump %s -> %d file(s)" % (tag, len(new)), flush=True)


def wait_log(log, needle, timeout=90):
    t0 = time.time()
    while time.time() - t0 < timeout:
        try:
            if needle in open(log, encoding="latin-1").read():
                return True
        except OSError:
            pass
        time.sleep(1)
    return False


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    prefix, outdir = argv[0], argv[1]
    steps = argv[2:] or ["menu", "idle", "hover_mp", "hover_sty", "click_sty", "close_stub", "click_mp"]
    os.makedirs(outdir, exist_ok=True)
    h = sc3io.game_hwnd()
    log = os.path.join(os.path.dirname(os.path.dirname(prefix)), "sc3resize.log")   # prefix = <inst>/shots/fd_
    for st in steps:
        print("[step] %s" % st, flush=True)
        if st == "menu":
            for _ in range(3):
                sc3io.key(h, 0x1B)
                if wait_log(log, "button(s) added", 15):
                    break
            time.sleep(2)
        elif st == "idle":
            sc3io.move(h, *PT_AWAY)
            time.sleep(0.6)
            dump(prefix, outdir, "idle")
        elif st in ("hover_mp", "hover_sty"):
            sc3io.move(h, *(PT_MP if st == "hover_mp" else PT_STY))
            time.sleep(0.25)
            dump(prefix, outdir, st, n=8)
        elif st == "away":
            sc3io.move(h, *PT_AWAY)
            time.sleep(0.8)
            dump(prefix, outdir, "away")
        elif st == "click_sty":
            sc3io.click(h, *PT_STY)
            time.sleep(1.0)
            dump(prefix, outdir, "click_sty")
        elif st == "close_stub":
            sc3io.click(h, 80 + 250 + 300 - 65, 60 + 220 + 130 - 27)   # stub at menu-local (250,220) 300x130, Cerrar bottom right
            time.sleep(0.8)
            sc3io.move(h, *PT_AWAY)
            time.sleep(0.5)
            dump(prefix, outdir, "close_stub")
        elif st == "click_mp":
            sc3io.click(h, *PT_MP)
            time.sleep(1.5)
            dump(prefix, outdir, "click_mp")
        elif st.startswith("click:"):          # click:x,y (client coords)
            x, y = map(int, st[6:].split(","))
            sc3io.click(h, x, y)
            time.sleep(1.2)
        elif st.startswith("move:"):
            x, y = map(int, st[5:].split(","))
            sc3io.move(h, x, y)
            time.sleep(0.6)
        elif st.startswith("dump:"):
            dump(prefix, outdir, st[5:])
        elif st.startswith("key:"):
            sc3io.key(h, int(st[4:], 0))
            time.sleep(0.8)
        elif st.startswith("burst:"):
            _, tag, n = st.split(":")
            dump(prefix, outdir, tag, n=int(n), timeout=10.0)
        elif st.startswith("size:"):
            w, hh = map(int, st[5:].split(","))
            print("client now %dx%d" % sc3io.resize_client(h, w, hh), flush=True)
            time.sleep(2.0)
        elif st.startswith("msdump:"):
            msdump(os.environ["SC3RESIZE_MENUSCALE_DUMP"], outdir, st[7:])
        elif st.startswith("sleep:"):
            time.sleep(float(st[6:]))
        else:
            print("unknown step", st)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
