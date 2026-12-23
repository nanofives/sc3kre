#!/usr/bin/env python3
r"""waterpal_shots.py - the same views of one city with each water palette (2026-12-22). No Frida, no cursor, no focus:
posted messages (zoomband_run.py's helpers) + sc3resize FRAMEDUMP. The palette files are put
in <tree>\Apps\Res\Dirt\PALETTE by delete + copy (the tree's files are hard links to other trees: never written through)
and the stock bytes come back at the end from --base. The overlay folder does not work for them: sc3netmod drops an overlay
file that shadows a stock one and is not listed in overlay_base.txt (log "ovstale"). <arm>-noedge = PALWATER.BMP only.

  py waterpal_shots.py --tree T --inst I --out DIR --city "Liverpool, England" --client 1400x900 --arms stock,clear_blue
      --script "map:718:508,in:1,shot:shore,out:3,shot:wide" [--env K=V] [--keep] [--extra SRC=RELPATH]
Script: map:dx:dy = left click dx,dy px left/up of the client's bottom-right corner (the minimap); in:n / out:n = zoom
buttons; key:addx1 / key:subx1 = posted numpad keys; wait:s; shot:tag -> <out>\<arm>_<tag>.png
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import zoomband_run as Z  # noqa: E402
from PIL import Image  # noqa: E402

PDIR = r"Apps\Res\Dirt\PALETTE"
BMPS = ("PALWATER.BMP", "PALEDGEL.BMP", "PALEDGED.BMP")


def sc3_newest_start():
    o = subprocess.run(["powershell", "-NoProfile", "-Command",
                        "(Get-Process SC3U -ErrorAction SilentlyContinue | %{((Get-Date)-$_.StartTime).TotalSeconds} | Measure -Minimum).Minimum"],
                       capture_output=True, text=True).stdout.strip().replace(",", ".")
    return float(o) if o else 1e9


def click(h, x, y):
    Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(x, y)); time.sleep(0.08)
    Z.post(h, Z.WM_LBUTTONDOWN, 1, Z.lp(x, y)); time.sleep(0.12)
    Z.post(h, Z.WM_LBUTTONUP, 0, Z.lp(x, y))


def retry(fn, *a):
    """a scanner or the game itself can hold a fresh file for a moment"""
    for k in range(40):
        try:
            return fn(*a)
        except PermissionError:
            if k == 39:
                raise
            time.sleep(0.5)


def put(src, dst):
    """delete, then copy: breaks the hard link instead of writing through it"""
    if os.path.exists(dst):
        retry(os.remove, dst)
    shutil.copyfile(src, dst)
    assert os.stat(dst).st_nlink == 1


def settle(h, secs):
    """wait until the game thread has answered twice (a loaded PC takes seconds per frame), secs apart"""
    r = Z.wintypes.DWORD()
    for _ in range(2):
        time.sleep(secs / 2)
        Z.user32.SendMessageTimeoutW(Z.wintypes.HWND(h), 0, 0, 0, 0, 60000, Z.ctypes.byref(r))


def main():
    ap = argparse.ArgumentParser()
    for n in ("tree", "inst", "out"):
        ap.add_argument("--" + n, required=True)
    ap.add_argument("--city", default="Liverpool, England")
    ap.add_argument("--client", default="1400x900")
    ap.add_argument("--arms", required=True)
    ap.add_argument("--script", required=True)
    ap.add_argument("--options", default=os.path.join(HERE, "options"), help="folder of <arm>/*.BMP (waterpal.py edges)")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--extra", action="append", default=[], help="SRC=file name in the PALETTE folder")
    ap.add_argument("--base", required=True, help="tree with the stock files, read only")
    ap.add_argument("--pid", type=int)
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    a.tree, a.inst, a.out = map(os.path.abspath, (a.tree, a.inst, a.out))
    os.makedirs(a.out, exist_ok=True)
    cw, ch = map(int, a.client.split("x"))
    dst = os.path.join(a.tree, PDIR)
    base = os.path.join(os.path.abspath(a.base), PDIR)
    arms = a.arms.split(",")
    items = a.script.split(",")
    total, k, bad = len(arms) * (len(items) + 1), 0, 0
    extra = [e.split("=", 1) for e in a.extra]
    for arm in arms:
        for f in BMPS if not a.pid else ():
            name = arm.replace("-noedge", "")
            ours = arm != "stock" and (f == "PALWATER.BMP" or name == arm)
            put(os.path.join(a.options, name, f) if ours else os.path.join(base, f), os.path.join(dst, f))
        for src, rel in extra if not a.pid else ():
            put(src, os.path.join(dst, rel))
        pre = os.path.join(a.out, "fd_")
        env = dict(os.environ)
        env.update({"SC3MODS_DIR": a.inst, "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0",
                    "SC3RESIZE_FRAMEDUMP": pre})
        env.update(e.split("=", 1) for e in a.env)
        t0 = time.time()
        if a.pid:
            p = Z.Proc(a.pid)
        else:
            while sc3_newest_start() < 15:
                time.sleep(3)
            p = subprocess.Popen([os.path.join(a.tree, "Apps", "SC3U.exe"), os.path.join(a.tree, "Cities", a.city + ".sc3")],
                                 cwd=os.path.join(a.tree, "Apps"), env=env)
        alive = lambda: p.poll() is None
        log = Z.Log(os.path.join(a.inst, "sc3resize.log"))
        h = None
        while h is None and alive() and time.time() - t0 < 300:
            h = Z.hwnd_of(p.pid)
            time.sleep(0.5)
        if h and not a.pid:
            m, pos = log.wait(r"HOLD> released|HUDSCALE> Auto: client", 400, alive=alive)
            time.sleep(8)
            if Z.client(h) != (cw, ch):
                Z.set_client(h, cw, ch)
                m, pos = log.wait(r"RZ   TIMING pass %dx%d" % (cw, ch), 60, pos, alive=alive)
            time.sleep(3)
        k += 1
        ok = bool(h) and alive()
        print("[%d/%d] %s launch pid %d client %s %.0fs %s" % (k, total, arm, p.pid, Z.client(h) if ok else "-", time.time() - t0, "PASS" if ok else "FAIL"), flush=True)
        for it in items:
            k += 1
            w = it.split(":")
            note, good = "", ok and alive()
            if good:
                f = re.findall(r"HUDSCALE> Auto: client %dx%d -> factor ([0-9.]+)" % (cw, ch), log.text())
                f = float(f[-1]) if f and env.get("SC3RESIZE_HUDSCALE") != "0" else 1.0
                if w[0] in ("in", "out"):
                    ox = 134 if w[0] == "in" else 28
                    for _ in range(int(w[1])):
                        click(h, int(cw - ox * f), int(ch - 53 * f)); settle(h, 2)
                elif w[0] == "map":
                    click(h, int(cw - float(w[1]) * f), int(ch - float(w[2]) * f)); settle(h, 3)
                elif w[0] == "key":
                    n, _, c = w[1].partition("x")
                    for _ in range(int(c or 1)):
                        vk = {"add": 0x6B, "sub": 0x6D}[n]
                        Z.post(h, 0x100, vk, 1); time.sleep(0.05); Z.post(h, 0x101, vk, 0xC0000001); settle(h, 2)
                elif w[0] == "wait":
                    time.sleep(float(w[1]))
                elif w[0] == "shot":
                    Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(cw // 2, 5))
                    settle(h, 2)
                    bmp = pre + w[1] + ".bmp"
                    if os.path.exists(bmp):
                        os.remove(bmp)
                    with open(pre + "req", "w") as fo:
                        fo.write(w[1] + "\n")
                    t1 = time.time()
                    while time.time() - t1 < 30 and not (os.path.exists(bmp) and not os.path.exists(pre + "req")):
                        time.sleep(0.2)
                    time.sleep(0.8)
                    good = os.path.exists(bmp)
                    if good:
                        png = os.path.join(a.out, arm + "_" + w[1] + ".png")
                        retry(lambda: Image.open(bmp).convert("RGB").save(png))
                        retry(os.remove, bmp)
                        note = png
            bad += not good
            print("[%d/%d] %s %s %s %s" % (k, total, arm, it, "PASS" if good else "FAIL", note), flush=True)
        if a.keep:
            print("left running pid", p.pid)
            return 0
        if alive():
            Z.post(h, Z.WM_CLOSE, 0, 0) if h else None
            try:
                p.wait(20)
            except subprocess.TimeoutExpired:
                p.kill()                       # our own process handle
                p.wait(120)
            time.sleep(3)
        try:
            t = open(os.path.join(a.inst, "sc3netmod.log"), encoding="latin-1").read()
            for l in t.splitlines():
                if "palwater" in l.lower() and "redirect" not in l:
                    print("   ", l[:230], flush=True)
        except OSError as e:
            print("   no sc3netmod.log", e)
    if not a.pid:
        for f in list(BMPS) + [r for _, r in extra]:
            put(os.path.join(base, f), os.path.join(dst, f))
    print("done, %d failed" % bad, flush=True)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
