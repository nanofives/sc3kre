#!/usr/bin/env python3
r"""lmbuff_place.py - child lmbuff (round 2026-12-01b): place landmarks the player's way, from the landmark window with
the stock tool. Posted input (sc3io) and the game's own camera call (netmod/rb_lab.py cam, nramp_cam on the game
thread); no real mouse, no focus. SC3_PID = the game (running, not paused), client 800x600, SC3RESIZE_FRAMEDUMP set.

  py -3.12 lmbuff_place.py pick TAB ROW [--grab NAME]   open the landmark window, tab 0..5 (All, Small..Giant), row
                                                        0..10 of that tab, a frame of the window, OK (arms the tool)
  py -3.12 lmbuff_place.py place X Z [--zoom 3]          camera on cell X,Z, posted click on the view centre
  py -3.12 lmbuff_place.py demolish X Z [--zoom 3]       the Demolish tool (menu command 0x1000400A), the same click
  py -3.12 lmbuff_place.py window [--grab NAME]          open the landmark window and dump it (the Effect line)
  py -3.12 lmbuff_place.py modspage [--grab NAME]        open the mods page (Preferences, Mod options) and dump it
Rows are dialog-local (230, 61 + 14 n), measured on an 800x600 frame. Tab centres are dialog-local (51, 104, 169, 222, 276, 332) at y 231 (the VDTABS strip, LANDMARK_SELECTOR.md 6).
"""
import argparse, os, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "netmod"))
import popslow_ab, nopause_probe, sc3io  # noqa: E402
import rb_lab  # noqa: E402

TABS = (51, 104, 169, 222, 276, 332)
LIST = "SC3U.exe+0xd22a0"


def grab(name):
    r = subprocess.run([sys.executable, os.path.join(HERE, "civmod_lab.py"), "dump", name, "--fd",
                        os.environ["LMBUFF_FD"]], capture_output=True, text=True)
    print((r.stdout + r.stderr).strip().splitlines()[-1:], flush=True)


def window(R, fn):
    fn["open"]("landmarks")
    ds = R.dialogs()
    if not ds:
        raise SystemExit("no landmark window")
    return ds[-1]


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=("pick", "place", "demolish", "window", "modspage"))
    ap.add_argument("args", nargs="*", type=int)
    ap.add_argument("--grab")
    ap.add_argument("--zoom", type=int, default=3)
    ap.add_argument("--tabx", type=int, help="dialog-local x of the tab (English labels are shorter: Giant at 296)")
    a = ap.parse_args(argv)
    if a.cmd == "modspage":   # Preferences > Mod options > Turn mods on/off (popslow_ab's opener), then a frame
        R = popslow_ab.Rig(os.environ.get("LMBUFF_FD", "."), 1.0)
        try:
            nopause_probe._pop_fns(R)["open"]("modspage")
            time.sleep(1.5)
            print("dialogs", [d["abs"] for d in R.dialogs()], flush=True)
            if a.grab:
                grab(a.grab)
        finally:
            R.sess.detach()
        return 0
    if a.cmd in ("pick", "window"):
        R = popslow_ab.Rig(os.environ.get("LMBUFF_FD", "."), 1.0)
        try:
            fn = nopause_probe._pop_fns(R)
            d = window(R, fn)
            r = d["abs"]
            if a.cmd == "pick":
                tab, row = a.args
                R.click((r[0] + (a.tabx or TABS[tab]), r[1] + 231), wait=1.5)
                R.click((r[0] + 230, r[1] + 61 + 14 * row), wait=1.5)   # list rows: dialog-local y 61 + 14 n (800x600)
                print("dialog", r, flush=True)
            if a.grab:
                grab(a.grab)
            if a.cmd == "pick":
                R.click((r[2] - 36, r[3] - 22), wait=2.0)   # OK tick
                print("picked tab %d row %d, OK" % tuple(a.args), flush=True)
        finally:
            R.sess.detach()
        return 0
    x, z = a.args
    h = sc3io.game_hwnd()
    if a.cmd == "demolish":
        subprocess.run([sys.executable, os.path.join(HERE, "netmod", "np_drive.py"), "cmd", "0x1000400A"], capture_output=True)
        time.sleep(1.0)
    rb_lab.cam(x, z, a.zoom, 0)
    _, _, cw, ch = sc3io.client_rect_on_screen(h)
    sc3io.move(h, cw // 2, ch // 2, repeat=3)
    time.sleep(0.8)
    sc3io.click(h, cw // 2, ch // 2)
    time.sleep(2.0)
    print("%s at cell %d,%d (view centre %d,%d)" % (a.cmd, x, z, cw // 2, ch // 2), flush=True)
    if a.grab:
        grab(a.grab)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
