"""mpwinclose_test.py - does the Multiplayer window leave its picture behind when it closes? (stream mpwinclose, 2026-12-05)

Owner report (LAN build 2026-12-04-mp): the window opened at the MAIN MENU and closed stayed on screen under the
menu's map buttons. Two games one after the other (main menu, then a city), all mods, windowed, posted input only
(sc3io posted clicks / keys, sc3mp control lines). Pictures from SC3RESIZE_FRAMEDUMP as PNG + a JPEG copy 1400 px wide.
At the main menu under Auto scale sc3resize's MENUSCALE draws the frame itself and FRAMEDUMP is not written: those
pictures are PrintWindow copies of the game window (tag suffix "_pw").

  py -3.12 re/tools/mplan/mpwinclose_test.py --tree <dev\\mpwinclose\\tree> --inst <dev\\mpwinclose\\inst> --out <dir> [--tag after]
      [--env SC3MP_REPAINT=0]

Checks (one "[N/M] name PASS|FAIL" line each). A ghost is measured in the closed window's old rect against the picture
taken before it opened: the share of pixels in the window body's lavender gained since then (PASS below 0.05).
  menu_normal     game 1, main menu 800x600: open, Close click taken, no ghost
  menu_drag       main menu: open, drag the title bar 140 px right / 60 px down, the uncovered strip repainted, Close,
                  no ghost, and a second click on the same spot does not reach the hidden window
  menu_auto       main menu 1600x900 (Auto: the menu frame scaled x1.5): open, Close click taken, no ghost
  chat_panel      game 2, Frankfurt loaded from the command line: host a session, Enter opens the chat panel, Esc
                  closes it, no ghost (then Leave)
  city_auto       the city at 1600x900: open, Close click, no ghost
  city_normal     the city at 800x600: open, Close click, no ghost
The game's own Load (control line "load") is not used for the city: it runs inside the main menu's modal loop, which
then stays active, so no window outside the menu takes input (the chat panel and the Multiplayer window both refuse).
Only the PIDs this script started are stopped.
"""
import argparse
import ctypes
import os
import re
import sys
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TOOLS, "sc3mp"))
sys.path.insert(0, TOOLS)
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402
import sc3io  # noqa: E402

NAMES = ["menu_normal", "menu_drag", "menu_auto", "chat_panel", "city_auto", "city_normal"]
UI_W, FRAME, TITLE_H = 420, 8, 30          # sc3mp_ui.c
n = [0]


def say(ctx, what, ok, detail=""):
    n[0] += 1
    print("[%d/%d] %s %s %s" % (n[0], len(NAMES), what, "PASS" if ok else "FAIL", detail), flush=True)
    ctx.check(ok, "%s %s" % (what, detail))


def hw(g):
    sc3io._make_dpi_aware()
    return sc3io.game_hwnd(g.pid)


def client_size(g):
    r = wintypes.RECT()
    ctypes.windll.user32.GetClientRect(wintypes.HWND(hw(g)), ctypes.byref(r))
    return r.right - r.left, r.bottom - r.top


def printwindow(g):
    """the game window's client area through PrintWindow (PW_CLIENTONLY | PW_RENDERFULLCONTENT); no focus, no cursor"""
    from PIL import Image
    u, gdi = ctypes.windll.user32, ctypes.windll.gdi32
    h = hw(g)
    w, hh = client_size(g)
    hdc = u.GetDC(wintypes.HWND(h))
    mdc = gdi.CreateCompatibleDC(hdc)
    bmp = gdi.CreateCompatibleBitmap(hdc, w, hh)
    old = gdi.SelectObject(mdc, bmp)
    ok = u.PrintWindow(wintypes.HWND(h), mdc, 3)

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", ctypes.c_uint32), ("biWidth", ctypes.c_int32), ("biHeight", ctypes.c_int32),
                    ("biPlanes", ctypes.c_uint16), ("biBitCount", ctypes.c_uint16), ("biCompression", ctypes.c_uint32),
                    ("biSizeImage", ctypes.c_uint32), ("biXPelsPerMeter", ctypes.c_int32), ("biYPelsPerMeter", ctypes.c_int32),
                    ("biClrUsed", ctypes.c_uint32), ("biClrImportant", ctypes.c_uint32)]
    bi = BIH(ctypes.sizeof(BIH), w, -hh, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * hh * 4)
    gdi.GetDIBits(mdc, bmp, 0, hh, buf, ctypes.byref(bi), 0)
    gdi.SelectObject(mdc, old)
    gdi.DeleteObject(bmp)
    gdi.DeleteDC(mdc)
    u.ReleaseDC(wintypes.HWND(h), hdc)
    if not ok:
        return None
    return Image.frombuffer("RGB", (w, hh), buf.raw, "raw", "BGRX", 0, 1)


def save(ctx, out, im, tag):
    im.save(os.path.join(out, tag + ".png"))
    w = 1400
    jp = im.resize((w, round(im.height * w / im.width)), Image_LANCZOS())
    jp.save(os.path.join(out, tag + ".jpg"), quality=85)
    ctx.say("picture %s (%dx%d)" % (tag, im.width, im.height))


def Image_LANCZOS():
    from PIL import Image
    return Image.LANCZOS


def shot(ctx, out, g, tag, pw_ok=False):
    """the next presented frame (FRAMEDUMP); with pw_ok a PrintWindow copy when no frame comes. Returns RGB or None."""
    from PIL import Image
    pre = g.env_prefix
    bmp = pre + tag + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    with open(pre + "req", "w") as f:
        f.write(tag + "\n")
    t0 = time.time()
    while time.time() - t0 < (8 if pw_ok else 40) and not os.path.exists(bmp):
        time.sleep(0.3)
    time.sleep(0.5)
    if not os.path.exists(bmp):
        if os.path.exists(pre + "req"):
            os.remove(pre + "req")
        if pw_ok:
            im = printwindow(g)
            if im is not None:
                save(ctx, out, im, tag + "_pw")
                return im
        ctx.say("picture %s: not written" % tag)
        return None
    im = Image.open(bmp).convert("RGB")
    save(ctx, out, im, tag)
    os.remove(bmp)
    return im


def ghost(before, after, rect):
    """(mean abs diff, lavender share gained) inside rect (picture pixels)"""
    from PIL import ImageChops, ImageStat
    if before is None or after is None or before.size != after.size:
        return 999.0, 1.0
    box = tuple(int(v) for v in rect)
    a, b = before.crop(box), after.crop(box)
    diff = sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0

    def share(im):
        px = im.tobytes()
        k = 0
        for i in range(0, len(px), 3):
            r, g_, bl = px[i], px[i + 1], px[i + 2]
            if bl >= 235 and 185 <= r <= 235 and 185 <= g_ <= 235 and abs(r - g_) < 14:
                k += 1
        return k / max(1, len(px) // 3)
    return diff, share(b) - share(a)


def rz_log(g):
    try:
        with open(os.path.join(g.inst, "sc3resize.log"), "r", encoding="latin-1") as f:
            return f.read()
    except OSError:
        return ""


def last_shown(g, nbefore):
    """the window's screen rects: new build 'window shown' line, else the old build's 'window built' line (root 800x600)"""
    txt = g.log()
    m = list(re.finditer(r"UI> window shown(?: in the (root|main menu))?: root \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] "
                         r"window \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] close \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", txt))
    if len(m) > nbefore:
        v = [int(x) for x in m[-1].groups()[1:]]
        d = {"in": m[-1].group(1) or "root", "root": v[0:4], "win": v[4:8], "close": v[8:12]}
        # sc3resize may place it again after it is shown (DLGSCALE, the remembered spot), and a drag moves it: the
        # window logs where it is now on every move
        mv = re.findall(r"UI> window now at \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] close \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]",
                        txt[m[-1].end():])
        if mv:
            v = [int(x) for x in mv[-1]]
            d["win"], d["close"] = v[0:4], v[4:8]
        return d
    b = re.findall(r"UI> window built: 0x[0-9A-F]+ at \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", txt)
    if not b:
        return None
    l, t, r, bt = (int(x) for x in b[-1])
    cy = t + FRAME + TITLE_H + 10 + 26 + 28
    return {"in": "root", "root": [0, 0, 800, 600], "win": [l, t, r, bt], "close": [l + UI_W - 120, cy, l + UI_W - 20, cy + 26]}


def mapper(g, rects, menu):
    """GZ screen coords -> client pixels (= picture pixels). At the main menu under MENUSCALE the 800x600 menu frame is
    drawn scaled at the rect the last MENUSCALE line names; elsewhere the root spans the client."""
    cw, ch = client_size(g)
    if menu and cw != 800:
        m = re.findall(r"MENUSCALE> client (\d+)x(\d+): menu frame scaled to \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", rz_log(g))
        if m:
            l, t, r, _ = (int(x) for x in m[-1][2:6])
            s = (r - l) / 800.0
            return lambda x, y: (round(l + x * s), round(t + y * s))
    rw = (rects["root"][2] - rects["root"][0]) or 800
    s = cw / float(rw)
    return lambda x, y: (round(x * s), round(y * s))


def find_window(before, opened):
    """the window's box in the picture: rows and columns where the body's lavender appeared (DLGSCALE draws it enlarged
    at its own place under Auto, so GZ coordinates do not map to picture pixels there)"""
    if before is None or opened is None or before.size != opened.size:
        return None
    w, h = opened.size
    a, b = before.tobytes(), opened.tobytes()

    def lav(px, i):
        r, g_, bl = px[i], px[i + 1], px[i + 2]
        return bl >= 235 and 185 <= r <= 235 and 185 <= g_ <= 235 and abs(r - g_) < 14
    cols, rows = [0] * w, [0] * h
    for y in range(0, h, 2):
        for x in range(0, w, 2):
            i = (y * w + x) * 3
            if lav(b, i) and not lav(a, i):
                cols[x] += 1
                rows[y] += 1
    xs = [x for x in range(w) if cols[x] > 20]
    ys = [y for y in range(h) if rows[y] > 20]
    if not xs or not ys:
        return None
    return [xs[0], ys[0], xs[-1] + 2, ys[-1] + 2]


def count(g, rx):
    return len(re.findall(rx, g.log()))


def wait_more(g, rx, before, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        if count(g, rx) > before:
            return True
        time.sleep(0.25)
    return False


OPENREQ = r"UI> open requested"
CLOSED = r"UI> window closed"


CLOSE_BY = ["click"]


def open_close(ctx, out, g, name, menu, drag=False):
    """picture before, open, picture, (drag, picture), Close click, picture; returns (ok, detail)"""
    pw = menu and client_size(g)[0] != 800
    time.sleep(1.5)
    pre = shot(ctx, out, g, name + "_0_antes", pw)
    s0 = count(g, r"UI> window shown")
    b0 = count(g, OPENREQ)
    g.ctl("uiopen")
    if not wait_more(g, OPENREQ, b0, 15):
        return False, "(window did not open)"
    time.sleep(3.0)
    rects = last_shown(g, s0)
    if not rects:
        return False, "(no window rect in the log)"
    opened = shot(ctx, out, g, name + "_1_abierta", pw)
    rects = last_shown(g, s0)
    h = hw(g)
    px = mapper(g, rects, menu)
    old = rects["win"]
    if not menu:   # in the city: where the picture shows it (picture pixels = client pixels)
        box = find_window(pre, opened)
        if box:
            s = (box[2] - box[0]) / float(UI_W)
            rects["close"] = [box[0] + (UI_W - 120) * s, box[1] + 102 * s, box[0] + (UI_W - 20) * s, box[1] + 128 * s]
            rects["close"] = [round(v) for v in rects["close"]]
            old = box
            px = lambda x, y: (x, y)   # noqa: E731
            ctx.say("%s: window seen at %s (x%.2f)" % (name, box, s))
    det = "(in the %s" % rects["in"]
    ok = True
    if drag:
        # press on the title bar right of the title label (the label, local x 18..318, does not pass a press to the
        # dialog, so a drag there does nothing)
        x0, y0 = px(old[0] + 380, old[1] + FRAME + 14)
        x1, y1 = px(old[0] + 520, old[1] + FRAME + 74)
        sc3io.drag(h, x0, y0, x1, y1, button="left", steps=14)
        time.sleep(1.5)
        im = shot(ctx, out, g, name + "_2_arrastrada", pw)
        l, t = px(old[0], old[1])
        r, b = px(old[0] + 140, old[3])          # the strip the move uncovered (left part of the old rect)
        d, lav = ghost(pre, im, (l, t, r, b))
        det += ", drag strip lavender %+.3f" % lav
        ok = ok and lav < 0.05
        rects = last_shown(g, s0)
        det += ", moved to [%d %d %d %d]" % tuple(rects["win"])
    c = rects["close"]
    cx, cy = px((c[0] + c[2]) // 2, (c[1] + c[3]) // 2)
    k0 = count(g, CLOSED)
    if CLOSE_BY[0] == "ctl":
        g.ctl("uiclose")
        det += ", closed by the control line"
    else:
        sc3io.click(h, cx, cy)
    if not wait_more(g, CLOSED, k0, 6):
        return False, det + ", Close click not taken at %d,%d)" % (cx, cy)
    time.sleep(2.0)
    post = shot(ctx, out, g, name + "_3_cerrada", pw)
    l, t = px(old[0], old[1])
    r, b = px(old[2], old[3])
    d, lav = ghost(pre, post, (l, t, r, b))
    det += ", old rect diff %.1f lavender %+.3f" % (d, lav)
    ok = ok and lav < 0.05
    if drag and CLOSE_BY[0] == "click":   # the next click must not reach the hidden window (its Close button kept the mouse capture)
        k1 = count(g, CLOSED)
        sc3io.click(h, cx, cy)
        time.sleep(2.0)
        again = count(g, CLOSED) > k1
        det += ", second click on the spot %s" % ("closed it AGAIN (hidden window took it)" if again else "not taken by it")
        ok = ok and not again
    return ok, det + ")"


def chat_panel(ctx, out, a, B):
    B.ctl("host %d Ana" % a.port)
    B.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting")
    time.sleep(2)
    pre = shot(ctx, out, B, "p1_panel_0_antes")
    o0 = count(B, r"UI> chat panel opened")
    sc3io.key(hw(B), 0x0D)
    opened = wait_more(B, r"UI> chat panel opened", o0, 6)
    time.sleep(1.5)
    shot(ctx, out, B, "p1_panel_1_abierto")
    c0 = count(B, r"UI> chat panel closed")
    sc3io.key(hw(B), 0x1B)
    closed = wait_more(B, r"UI> chat panel closed", c0, 6)
    time.sleep(2.0)
    post = shot(ctx, out, B, "p1_panel_2_cerrado")
    w = pre.width if pre is not None else 800
    d, lav = ghost(pre, post, (0, 0, int(440 * w / 800), int(260 * w / 800)))   # the panel's corner, generous
    say(ctx, "chat_panel", opened and closed and lav < 0.05,
        "(opened %s, closed %s, corner diff %.1f lavender %+.3f)" % (opened, closed, d, lav))
    B.ctl("leave")
    time.sleep(1)


def start(ctx, a, out, tag, city):
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    # the perf overlay on (as in the owner's picture): it redraws every second, so the main menu presents and the frame
    # dumps there are written (without it the menu presents only when something on it changes)
    env.update({"SC3RESIZE_CIVDLG": "0", "SC3PERF_OVERLAY": "1", "SC3RESIZE_FRAMEDUMP": os.path.join(out, tag + "_")})
    env.update(dict(kv.split("=", 1) for kv in a.env))

    def ini(dst):
        p = os.path.join(dst, "sc3resize.ini")
        if os.path.exists(p):
            os.remove(p)
        open(os.path.join(dst, "sc3mp.ini"), "w").write("[ui]\nname=Ana\nport=%d\nhost=127.0.0.1\n" % a.port)
    g = T.Game(ctx, tag, city=city, env=env, inst=ctx.clone(tag, ini))
    g.env_prefix = env["SC3RESIZE_FRAMEDUMP"]
    return g


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--tag", default="after")
    ap.add_argument("--port", type=int, default=30351)
    ap.add_argument("--close", choices=["click", "ctl"], default="click",
                    help="ctl: close with the control line 'uiclose' (the Close button's path) where no click reaches it")
    ap.add_argument("--menu-only", action="store_true", help="game 1 only (the main menu checks)")
    ap.add_argument("--env", action="append", default=[], help="KEY=VALUE for both games (SC3MP_REPAINT=0: the fix off)")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    ctx = T.Ctx(a, "mpwinclose_" + a.tag)
    CLOSE_BY[0] = a.close
    if a.menu_only:
        del NAMES[3:]
    try:
        # ---- game 1: the main menu
        A = start(ctx, a, out, "A", None)
        if not A.wait_log(r"game window 0x[0-9A-F]+ subclassed", 120, "window"):
            raise SystemExit("no game window")
        menu = False
        for i in range(8):       # the title picture waits for a key: post Esc until sc3resize logs the main menu
            time.sleep(8)
            if re.search(r"LOGOBLACK> .*: the menu", rz_log(A)):
                menu = True
                break
            sc3io.key(hw(A), 0x1B)
            ctx.say("posted Esc to leave the title picture")
        if not menu:
            raise SystemExit("main menu not reached")
        time.sleep(4)
        ok, det = open_close(ctx, out, A, "m1_menu_normal", True)
        say(ctx, "menu_normal", ok, det)
        ok, det = open_close(ctx, out, A, "m2_menu_drag", True, drag=True)
        say(ctx, "menu_drag", ok, det)
        cw, ch = sc3io.resize_client(hw(A), 1600, 900)
        ctx.say("client now %dx%d" % (cw, ch))
        time.sleep(4)
        ok, det = open_close(ctx, out, A, "m3_menu_auto", True)
        say(ctx, "menu_auto", ok, det + " %dx%d" % (cw, ch))
        A.kill()
        if a.menu_only:
            return
        ctx.gap()

        # ---- game 2: a city from the command line
        B = start(ctx, a, out, "B", M.CITY)
        B.wait(lambda st: st.get("city"), 400, "city")
        time.sleep(10)
        # chat panel first: Enter opens it only while the city view has the keyboard focus, and a closed window hands
        # the focus to its parent (cGZWin::SetFlag 0x004405b4), not back to the city view
        chat_panel(ctx, out, a, B)
        cw, ch = sc3io.resize_client(hw(B), 1600, 900)
        time.sleep(5)
        ok, det = open_close(ctx, out, B, "c1_city_auto", False)
        say(ctx, "city_auto", ok, det + " %dx%d" % (cw, ch))
        cw, ch = sc3io.resize_client(hw(B), 800, 600)
        time.sleep(5)
        ok, det = open_close(ctx, out, B, "c2_city_normal", False)
        say(ctx, "city_normal", ok, det + " %dx%d" % (cw, ch))

    finally:
        ok = ctx.finish()
        print("RESULT", "PASS" if ok else "FAIL", flush=True)


if __name__ == "__main__":
    main()
