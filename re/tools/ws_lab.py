#!/usr/bin/env python3
r"""ws_lab.py - in-game checks for sc3resize WATERSEL (water colour list on "Opciones de mods", 2026-12-22).

No Frida, no cursor, no focus: posted messages (zoomband_run helpers) and SC3RESIZE_FRAMEDUMP pictures. The client is
800x600, where the Preferences dialog (480x472) sits at client (160, 64) and the side panel / flyout points of
mtpages_shots.py apply.

  py -3.12 ws_lab.py --tree T --inst I --out DIR --tag TAG --city "Liverpool, England" --script "shot:a,pick:deep_ocean,shot:b"
      [--water stock|deep_ocean|...] [--natworld 0|1] [--env K=V] [--extra SRC=RELPATH] [--base B] [--keep]

Script items (one "[N/M] item STATUS" line each):
  shot:tag          frame dump -> <out>/<tag>.png
  page:tag          open Preferencias > Opciones de mods, dump, Escape (nothing saved)
  pick:<look>[:tag] open the mods page, click that radio (rect from the WATERSEL log line), OK; checks the log line
  in:n / out:n      zoom buttons; map:dx:dy = left click dx,dy px left/up of the client's bottom-right corner (minimap)
  key:addxN / key:subxN  posted numpad +/- (cityzoom steps past 4)
  load:<city>       the game's own Load through sc3mp's test line (sc3mp_ctl_<pid>.txt), waits for the city
  restart           close the game (our PID) and start it again on the same city, same env
  wait:s            sleep
  open / lclick:x:y / esc   open the mods page (no dump) / click at dialog-local x,y / Escape (cancel, nothing saved)
--water / --natworld write sc3resize.ini [water] look / [natworld] on before the first start (removed keys otherwise).
--extra copies a file into the tree by delete + copy (tree files are hard links) and --base restores it at the end.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import zoomband_run as Z  # noqa: E402
from PIL import Image  # noqa: E402

DLG = (160, 64)                         # dialog origin at client 800x600
PTS = {"opts": (765, 380), "prefs": (717, 140), "mods": (240, 514), "ok": (612, 513)}


def click(h, x, y):
    Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(x, y)); time.sleep(0.1)
    Z.post(h, Z.WM_LBUTTONDOWN, 1, Z.lp(x, y)); time.sleep(0.12)
    Z.post(h, Z.WM_LBUTTONUP, 0, Z.lp(x, y))


def key(h, vk):
    Z.post(h, 0x100, vk, 1); time.sleep(0.05); Z.post(h, 0x101, vk, 0xC0000001)


def settle(h, secs):
    r = Z.wintypes.DWORD()
    for _ in range(2):
        time.sleep(secs / 2)
        Z.user32.SendMessageTimeoutW(Z.wintypes.HWND(h), 0, 0, 0, 0, 60000, Z.ctypes.byref(r))


def retry(fn, *a):
    for k in range(40):
        try:
            return fn(*a)
        except PermissionError:
            if k == 39:
                raise
            time.sleep(0.5)


def put(src, dst):
    if os.path.exists(dst):
        retry(os.remove, dst)
    shutil.copyfile(src, dst)


def ini_set(path, sec, k, v):
    """rewrite one key of an ini (None removes it), keeping everything else"""
    lines = open(path, encoding="latin-1").read().splitlines() if os.path.exists(path) else []
    out, cur, done = [], None, False
    for ln in lines:
        m = re.match(r"\s*\[(.+)\]", ln)
        if m:
            if cur == sec and not done and v is not None:
                out.append("%s=%s" % (k, v)); done = True
            cur = m.group(1)
        elif cur == sec and ln.split("=", 1)[0].strip().lower() == k:
            if v is not None and not done:
                out.append("%s=%s" % (k, v)); done = True
            continue
        out.append(ln)
    if not done and v is not None:
        if cur != sec:
            out.append("[%s]" % sec)
        out.append("%s=%s" % (k, v))
    open(path, "w", encoding="latin-1").write("\n".join(out) + "\n")


def newest_start():
    o = subprocess.run(["powershell", "-NoProfile", "-Command",
                        "(Get-Process SC3U -ErrorAction SilentlyContinue | %{((Get-Date)-$_.StartTime).TotalSeconds} | Measure -Minimum).Minimum"],
                       capture_output=True, text=True).stdout.strip().replace(",", ".")
    return float(o) if o else 1e9


class Game:
    def __init__(self, a, env):
        self.a, self.env, self.p, self.h = a, env, None, None
        self.log = Z.Log(os.path.join(a.inst, "sc3resize.log"))

    def alive(self):
        return self.p is not None and self.p.poll() is None

    def start(self, city):
        while newest_start() < 15:          # 15 s between game starts on this PC (other sessions too)
            time.sleep(3)
        for f in ("sc3resize.log",):
            try:
                os.remove(os.path.join(self.a.inst, f))
            except OSError:
                pass
        t0 = time.time()
        self.p = subprocess.Popen([os.path.join(self.a.tree, "Apps", "SC3U.exe"), os.path.join(self.a.tree, "Cities", city + ".sc3")],
                                  cwd=os.path.join(self.a.tree, "Apps"), env=self.env)
        self.h = None
        while self.h is None and self.alive() and time.time() - t0 < 300:
            self.h = Z.hwnd_of(self.p.pid)
            time.sleep(0.5)
        if not self.h:
            return False
        m, pos = self.log.wait(r"HOLD> released|HUDSCALE> Auto: client", 180, alive=self.alive)
        if m is None and self.alive():      # frozen start: keep its stacks
            import minidump
            fn = os.path.join(self.a.out, "stuck_%d.dmp" % self.p.pid)
            print("FREEZE: pid %d, no city after 180 s, dump %s %s" % (self.p.pid, fn, minidump.dump(self.p.pid, fn)), flush=True)
            return False
        time.sleep(8)
        if Z.client(self.h) != (800, 600):
            Z.set_client(self.h, 800, 600)
            self.log.wait(r"RZ   TIMING pass 800x600", 60, pos, alive=self.alive)
        time.sleep(3)
        return self.alive()

    def stop(self):
        if not self.alive():
            return
        Z.post(self.h, Z.WM_CLOSE, 0, 0)
        try:
            self.p.wait(25)
        except subprocess.TimeoutExpired:
            self.p.kill()                   # our own process handle
            self.p.wait(120)
        time.sleep(3)

    def shot(self, tag):
        pre = self.env["SC3RESIZE_FRAMEDUMP"]
        bmp = pre + tag + ".bmp"
        if os.path.exists(bmp):
            os.remove(bmp)
        with open(pre + "req", "w") as fo:
            fo.write(tag + "\n")
        t1 = time.time()
        while time.time() - t1 < 40 and not (os.path.exists(bmp) and not os.path.exists(pre + "req")):
            time.sleep(0.2)
        time.sleep(0.8)
        if not os.path.exists(bmp):
            return None
        png = os.path.join(self.a.out, tag + ".png")
        retry(lambda: Image.open(bmp).convert("RGB").save(png))
        retry(os.remove, bmp)
        return png

    def open_page(self):
        h = self.h
        pos = len(self.log.text())   # the page's controls are made when Preferencias opens
        for _ in range(2):   # after the dialog closes, the first click on the side panel's options button is taken by the
            click(h, *PTS["opts"]); settle(h, 1.5)          # flyout still marked open (measured: every 2nd open missed)
            click(h, *PTS["prefs"]); settle(h, 2.5)
            m, _ = self.log.wait(r"MODSPAGE> \d+ game controls", 8, pos, alive=self.alive)
            if m:
                break
            key(h, 0x1B); settle(h, 1)
        click(h, *PTS["mods"]); settle(h, 2)
        Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(400, 75)); settle(h, 1)
        return pos


def main():
    ap = argparse.ArgumentParser()
    for n in ("tree", "inst", "out", "tag"):
        ap.add_argument("--" + n, required=True)
    ap.add_argument("--city", default="Liverpool, England")
    ap.add_argument("--script", required=True)
    ap.add_argument("--water")
    ap.add_argument("--natworld")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--extra", action="append", default=[])
    ap.add_argument("--base")
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    a.tree, a.inst = os.path.abspath(a.tree), os.path.abspath(a.inst)
    a.out = os.path.abspath(os.path.join(a.out, a.tag))
    os.makedirs(a.out, exist_ok=True)
    ini = os.path.join(a.inst, "sc3resize.ini")
    ini_set(ini, "water", "look", a.water)
    ini_set(ini, "natworld", "on", a.natworld)
    extra = [e.split("=", 1) for e in a.extra]
    for src, rel in extra:
        put(src, os.path.join(a.tree, rel))
    env = dict(os.environ)
    env.update({"SC3MODS_DIR": a.inst, "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0", "SC3PERF_OVERLAY": "0",
                "SC3RESIZE_FRAMEDUMP": os.path.join(a.out, "fd_")})
    env.update(e.split("=", 1) for e in a.env)
    items = a.script.split(",")
    total, k, bad = len(items) + 1, 1, 0
    g = Game(a, env)
    ok = g.start(a.city)
    print("[%d/%d] %s launch pid %s %s" % (k, total, a.tag, g.p.pid if g.p else "-", "PASS" if ok else "FAIL"), flush=True)
    city = a.city
    try:
        for it in items:
            k += 1
            w = it.split(":")
            note, good = "", g.alive()
            if not good:
                print("[%d/%d] %s %s FAIL game not running" % (k, total, a.tag, it), flush=True)
                bad += 1
                continue
            h = g.h
            if w[0] == "shot":
                Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(300, 590)); settle(h, 2)   # on the status bar: no edge scroll, no tooltip
                note = g.shot(w[1]); good = bool(note)
            elif w[0] == "page":
                g.open_page()
                note = g.shot(w[1]); good = bool(note)
                key(h, 0x1B); settle(h, 1.5)
            elif w[0] == "pick":
                pos = g.open_page()
                g.log.wait(r"MODSPAGE> mods page", 20, pos, alive=g.alive)   # the mod's log is flushed late
                t = g.log.text()[pos:]
                btn = re.findall(r"WATERSEL> page button local \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\], shows (\w+)", t)
                if not btn:
                    good, note = False, "no WATERSEL page button line"
                    key(h, 0x1B); settle(h, 1.5)
                else:
                    l, tp, r, b = (int(v) for v in btn[-1][:4])
                    cur, n = btn[-1][4], 0
                    while cur != w[1] and n < 5:
                        p1 = len(g.log.text())
                        click(h, DLG[0] + (l + r) // 2, DLG[1] + (tp + b) // 2)
                        m, _ = g.log.wait(r"WATERSEL> page pick: (\w+)", 10, p1, alive=g.alive)
                        cur = m.group(1) if m else cur
                        n += 1
                        settle(h, 0.6)
                    Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(400, 75)); settle(h, 1)
                    if len(w) > 2:
                        g.shot(w[2])
                    p2 = len(g.log.text())
                    click(h, *PTS["ok"])
                    m, _ = g.log.wait(r"WATERSEL> (look \S+ from the mods page.*|mods page: no change.*)", 15, p2, alive=g.alive)
                    settle(h, 3)
                    good = bool(m) and cur == w[1]
                    note = "%d click(s), %s" % (n, m.group(0) if m else "no WATERSEL line after OK")
            elif w[0] == "open":
                pos = g.open_page()
                m, _ = g.log.wait(r"MODSPAGE> mods page", 20, pos, alive=g.alive)
                good = bool(m)
            elif w[0] == "lclick":   # dialog-local click (a page button), then the pointer off it
                click(h, DLG[0] + int(w[1]), DLG[1] + int(w[2])); settle(h, 1)
                Z.post(h, Z.WM_MOUSEMOVE, 0, Z.lp(400, 75)); settle(h, 0.8)
            elif w[0] == "esc":
                key(h, 0x1B); settle(h, 1.5)
            elif w[0] in ("in", "out"):
                ox = 134 if w[0] == "in" else 28
                for _ in range(int(w[1])):
                    click(h, 800 - ox, 600 - 53); settle(h, 2)
            elif w[0] == "map":
                click(h, int(800 - float(w[1])), int(600 - float(w[2]))); settle(h, 3)
            elif w[0] == "key":
                n, _, c = w[1].partition("x")
                for _ in range(int(c or 1)):
                    key(h, {"add": 0x6B, "sub": 0x6D}[n]); settle(h, 2)
            elif w[0] == "load":
                city = w[1]
                p2 = len(g.log.text())
                with open(os.path.join(a.inst, "sc3mp_ctl_%d.txt" % g.p.pid), "w") as fo:
                    fo.write("load %s\n" % os.path.join(a.tree, "Cities", city + ".sc3"))
                m, _ = g.log.wait(r"city HUD became visible|HOLD> released", 300, p2, alive=g.alive)
                settle(h, 8)
                good = bool(m) and g.alive()
                note = city
            elif w[0] == "restart":
                g.stop()
                try:
                    shutil.copy(os.path.join(a.inst, "sc3resize.log"), os.path.join(a.out, "sc3resize_before_restart_%d.log" % k))
                except OSError:
                    pass
                good = g.start(city)
                note = "pid %d" % g.p.pid
            elif w[0] == "wait":
                time.sleep(float(w[1]))
            bad += not good
            print("[%d/%d] %s %s %s %s" % (k, total, a.tag, it, "PASS" if good else "FAIL", note or ""), flush=True)
    finally:
        t = g.log.text()
        with open(os.path.join(a.out, "watersel_lines.txt"), "w", encoding="latin-1") as fo:
            fo.write("\n".join(l for l in t.splitlines() if "WATERSEL>" in l or "NATWORLD>" in l) + "\n")
        try:
            shutil.copy(os.path.join(a.inst, "sc3resize.log"), os.path.join(a.out, "sc3resize.log"))
        except OSError:
            pass
        if not a.keep:
            g.stop()
        if a.base:
            for _, rel in extra:
                put(os.path.join(a.base, rel), os.path.join(a.tree, rel))
        for f in os.listdir(a.out):
            if f.endswith(".bmp"):
                try:
                    os.remove(os.path.join(a.out, f))
                except OSError:
                    pass
    print("%s done, %d failed" % (a.tag, bad), flush=True)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
