"""mpchat_test.py - the chat panel (Enter in a session) with two games on this PC (stream mpchat, 2026-12-04).

Host A "Ana", guest B "Beto", loopback, all mods, posted input only: Enter / Esc are posted key messages, text is posted
WM_CHAR, the one click (the cheat field) is a posted click (sc3io). Pictures from SC3RESIZE_FRAMEDUMP, PNG + a JPEG copy
1400 px wide.

  py -3.12 re/tools/mplan/mpchat_test.py --tree <dev\\mpchat\\tree> --inst <dev\\mpchat\\inst> --out <dir> --lang es|en

Checks (one "[N/M] name PASS|FAIL" line each):
  enter_no_session   Enter in A's city before any session: the panel does not open
  open_send_B        B: Enter opens the panel, typed text + Enter sends and closes; A gets the line
  open_send_A        A: the same the other way
  no_pause           A: the panel stays open 8 s and the city date keeps moving
  esc                A: Enter, text, Esc closes, nothing is sent
  cheat_ok           A: click on the cheat field, "Internet chat", Enter: the game takes the code and the panel closes
  cheat_bad          A: an unknown code leaves the panel open (stock), Esc closes it
  dialog_enter       A: Budget open (modal), Enter goes to Budget, the panel does not open
  window_enter       A: the Multiplayer window's chat line (clicked), text + Enter: the window sends it, no panel
  lockstep           both still RUNNING, no resync line
Only the PIDs this script started are stopped.
"""
import argparse
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TOOLS, "sc3mp"))
sys.path.insert(0, TOOLS)
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402
import sc3io  # noqa: E402
from mplan_pics import shot as _shot  # noqa: E402

WM_CHAR, VK_RETURN, VK_ESCAPE = 0x0102, 0x0D, 0x1B
NAMES = ["enter_no_session", "open_send_B", "open_send_A", "no_pause", "esc", "cheat_ok", "cheat_bad", "dialog_enter", "window_enter", "lockstep"]
n = [0]


def say(ctx, what, ok, detail=""):
    n[0] += 1
    print("[%d/%d] %s %s %s" % (n[0], len(NAMES), what, "PASS" if ok else "FAIL", detail), flush=True)
    ctx.check(ok, "%s %s" % (what, detail))


def hw(g):
    sc3io._make_dpi_aware()
    return sc3io.game_hwnd(g.pid)


def key(g, vk):
    sc3io.key(hw(g), vk)
    time.sleep(0.4)


def type_text(g, text):
    h = hw(g)
    for ch in text:
        sc3io._post(h, WM_CHAR, ord(ch), 1)
        time.sleep(0.04)
    time.sleep(0.3)


def click_virtual(g, x, y, vw=800):
    import ctypes
    from ctypes import wintypes
    h = hw(g)
    r = wintypes.RECT()
    ctypes.windll.user32.GetClientRect(wintypes.HWND(h), ctypes.byref(r))
    s = (r.right - r.left) / float(vw)
    sc3io.click(h, round(x * s), round(y * s))
    time.sleep(0.4)


def count(g, rx):
    return len(re.findall(rx, g.log()))


def wait_more(g, rx, before, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        if count(g, rx) > before:
            return True
        time.sleep(0.25)
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--lang", choices=["es", "en"], default="es")
    ap.add_argument("--port", type=int, default=30341)
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    ctx = T.Ctx(a, "mpchat_" + a.lang)
    L = a.lang
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    env.update({"SC3RESIZE_CIVDLG": "0", "SC3PERF_OVERLAY": "0"})
    if L == "en":
        env["SC3MODS_LANG"] = "en"
    es = L == "es"

    def ini_for(name):
        def lang_ini(dst):
            p = os.path.join(dst, "sc3resize.ini")
            if L == "en":
                open(p, "w").write("[language]\nfolder=English-UK\n[hud]\nlang=en\n")
            elif os.path.exists(p):
                os.remove(p)
            open(os.path.join(dst, "sc3mp.ini"), "w").write("[ui]\nname=%s\nport=%d\nhost=127.0.0.1\n" % (name, a.port))
        return lang_ini

    def pic(who, tag):
        return _shot(ctx, out, who, tag)

    OPEN, SENT, CLOSED = r"UI> chat panel opened", r"UI> chat panel: sent", r"UI> chat panel closed"
    try:
        ea, eb = dict(env), dict(env)
        ea["SC3RESIZE_FRAMEDUMP"], eb["SC3RESIZE_FRAMEDUMP"] = os.path.join(out, "A_"), os.path.join(out, "B_")
        A = T.Game(ctx, "A", city=M.CITY, env=ea, inst=ctx.clone("A", ini_for("Ana")))
        A.wait(lambda st: st.get("city"), 400, "A city")
        time.sleep(6)
        # 1. no session: Enter is left alone
        o0 = count(A, OPEN)
        key(A, VK_RETURN)
        time.sleep(2)
        say(ctx, "enter_no_session", count(A, OPEN) == o0 and A.alive(), "(no 'chat panel opened' line)")

        A.ctl("host %d Ana" % a.port)
        A.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting")
        ctx.gap()
        B = T.Game(ctx, "B", city=M.CITY, env=eb, inst=ctx.clone("B", ini_for("Beto")))
        B.wait(lambda st: st.get("city"), 400, "B city")
        B.ctl("join 127.0.0.1 %d Beto" % a.port)
        A.wait(T.nplayers(2), 120, "2 players")
        A.ctl("start")
        okR = A.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running") and \
            B.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 120, "B running")
        M.run_script(ctx, {"A": A, "B": B}, [("A", 1, "speed 2")], 3, 120)
        time.sleep(3)

        # 2. B opens, types, sends
        tb = "Hola Ana, hago la zona industrial al norte" if es else "Hi Ana, I'll zone industry up north"
        o, s, c = count(B, OPEN), count(B, SENT), count(B, CLOSED)
        key(B, VK_RETURN)
        opened = wait_more(B, OPEN, o, 5)
        type_text(B, tb)
        p1 = pic("B", "01_%s_panel_escribiendo" % L)
        key(B, VK_RETURN)
        sent = wait_more(B, SENT, s, 5) and wait_more(B, CLOSED, c, 5)
        got = A.wait_log(r'CHAT> 1 "Beto": ' + re.escape(tb), 10, "A got B's line")
        say(ctx, "open_send_B", opened and sent and bool(got), "(opened %s, sent+closed %s, A got it %s, picture %s)" % (opened, sent, bool(got), p1))

        # 3. A answers
        ta = "Bien, yo pongo la comisaria" if es else "Good, I'll place the police station"
        o, s = count(A, OPEN), count(A, SENT)
        key(A, VK_RETURN)
        opened = wait_more(A, OPEN, o, 5)
        type_text(A, ta)
        key(A, VK_RETURN)
        sent = wait_more(A, SENT, s, 5)
        got = B.wait_log(r'CHAT> 0 "Ana": ' + re.escape(ta), 10, "B got A's line")
        say(ctx, "open_send_A", opened and sent and bool(got), "(opened %s, sent %s, B got it %s)" % (opened, sent, bool(got)))

        # 4. the panel open does not pause the city
        o = count(A, OPEN)
        key(A, VK_RETURN)
        opened = wait_more(A, OPEN, o, 5)
        time.sleep(1)
        d0 = int(A.status().get("day", "-1"))
        time.sleep(8)
        d1 = int(A.status().get("day", "-1"))
        p2 = pic("A", "02_%s_panel_lineas" % L)
        pb = pic("B", "03_%s_teletipo_invitado" % L)
        say(ctx, "no_pause", opened and d1 > d0, "(day %d -> %d with the panel open, pictures %s %s)" % (d0, d1, p2, pb))

        # 5. Esc closes and sends nothing (panel still open from 4)
        junk = "esto no se envia" if es else "this is not sent"
        type_text(A, junk)
        c = count(A, CLOSED)
        key(A, VK_ESCAPE)
        closed = wait_more(A, CLOSED, c, 5) and "closed (Esc)" in A.log()
        time.sleep(2)
        leaked = junk in B.log() or junk in A.log().split("UI> chat panel closed (Esc)")[-1]
        say(ctx, "esc", closed and not leaked and A.alive(), "(closed by Esc %s, text sent %s)" % (closed, leaked))

        # 6. a stock cheat code in the cheat field
        o, c = count(A, OPEN), count(A, CLOSED)
        key(A, VK_RETURN)
        wait_more(A, OPEN, o, 5)
        click_virtual(A, 60, 14)
        type_text(A, "Internet chat")
        p3 = pic("A", "04_%s_panel_truco" % L)
        key(A, VK_RETURN)
        took = wait_more(A, CLOSED, c, 5) and "closed (the game took a cheat code)" in A.log()
        say(ctx, "cheat_ok", took and "Enter in the cheat field" in A.log(), "(the game took 'Internet chat' and the panel closed: %s, picture %s)" % (took, p3))

        o, c = count(A, OPEN), count(A, CLOSED)
        key(A, VK_RETURN)
        wait_more(A, OPEN, o, 5)
        click_virtual(A, 60, 14)
        type_text(A, "zzz no code")
        e9 = count(A, r"Enter in the cheat field")
        key(A, VK_RETURN)
        time.sleep(2)
        stayed = count(A, CLOSED) == c and count(A, r"Enter in the cheat field") > e9
        key(A, VK_ESCAPE)
        wait_more(A, CLOSED, c, 5)
        time.sleep(1.5)
        pic("A", "04b_%s_despues_truco" % L)   # brackets the view before Budget opens
        say(ctx, "cheat_bad", stayed, "(unknown code: checked by the game, panel stayed open %s)" % stayed)

        # 7. a modal dialog's Enter is the dialog's
        o = count(A, OPEN)
        A.ctl("dialog budget")
        hb = A.wait(lambda st: st.get("hold_local") == "Budget", 20, "budget open")
        time.sleep(2)
        p4 = pic("A", "05_%s_presupuesto_antes_enter" % L)
        key(A, VK_RETURN)
        closed = A.wait_log(r"TEST> dialog budget: closed", 6, "Budget closed by Enter")
        if not closed:
            A.ctl("endmodal 1")
            A.wait_log(r"TEST> dialog budget: closed", 10, "Budget closed by endmodal")
        say(ctx, "dialog_enter", bool(hb) and count(A, OPEN) == o, "(Budget open %s, Enter closed Budget %s, panel opened %s, picture %s)"
            % (bool(hb), bool(closed), count(A, OPEN) != o, p4))

        # 8. Enter in the Multiplayer window's chat line is the window's (sc3mp_ui.c build(): chat line at local (20, 416))
        o = count(A, OPEN)
        A.ctl("uiopen")
        m = A.wait_log(r"UI> window built: 0x[0-9A-F]+ at \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", 20, "window built")
        tw = "Escribo desde la ventana" if es else "Typing in the window"
        okw = False
        if m:
            l, t = int(m.group(1)), int(m.group(2))
            time.sleep(1.5)
            click_virtual(A, l + 120, t + 416 + 9)
            type_text(A, tw)
            ws = count(A, r"UI> chat sent")
            key(A, VK_RETURN)
            okw = wait_more(A, r"UI> chat sent", ws, 5)
            got = B.wait_log(r'CHAT> 0 "Ana": ' + re.escape(tw), 10, "B got the window line")
            time.sleep(1.5)
            p5 = pic("A", "06_%s_ventana_enter" % L)
            okw = okw and bool(got) and count(A, OPEN) == o
            say(ctx, "window_enter", okw, "(window sent it, B got it, panel opened %s, picture %s)" % (count(A, OPEN) != o, p5))
        else:
            say(ctx, "window_enter", False, "(window not built)")

        time.sleep(4)
        sa, sb = A.status(), B.status()
        rs = len(re.findall(r"-> RESYNC", A.log())) + len(re.findall(r"-> RESYNC", B.log()))
        say(ctx, "lockstep", sa.get("state") == "RUNNING" and sb.get("state") == "RUNNING" and rs == 0 and okR,
            "(A %s day %s, B %s day %s, resync lines %d)" % (sa.get("state"), sa.get("day"), sb.get("state"), sb.get("day"), rs))
    except Exception as e:
        import traceback
        ctx.say("harness error %r %s" % (e, traceback.format_exc()))
        ctx.checks.append((False, "harness"))
    r = ctx.finish()
    for f in os.listdir(out):
        if f.endswith("req") or f.endswith(".bmp"):
            os.remove(os.path.join(out, f))
    print("summary %s" % ("PASS" if r else "FAIL"), flush=True)


if __name__ == "__main__":
    main()
