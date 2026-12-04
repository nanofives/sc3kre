"""mplan_pics.py - fresh pictures of the final Multiplayer window (stream mplan2, 2026-12-04).

Two games on this PC (host A "Ana", guest B "Beto", loopback), all mods, the window open in both, posted input only
(sc3mp control lines), pictures from SC3RESIZE_FRAMEDUMP as PNG + a JPEG copy 1400 px wide.

  py -3.12 re/tools/mplan/mplan_pics.py --tree <dev\\mplan\\tree> --inst <dev\\mplan\\inst> --out <dir> --lang es|en

Pictures (<lang> = es / en):
  01_<lang>_sin_sesion            A: the window before any session
  02_<lang>_anfitrion_sala        A: host lobby with the guest in the list, chat both ways
  03_<lang>_anfitrion_en_partida  A: in game, chat lines and the ping column
  03b_<lang>_invitado_en_partida  B: the same session from the guest
  04_<lang>_invitado_espera       B: waiting while Ana has Budget open (status line + row + chat line)
  04b_<lang>_anfitrion_presupuesto A: the holder's screen
Prints "[N/M] step STATUS" lines. Only the PIDs this script started are stopped.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TOOLS, "sc3mp"))
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402

STEPS = 6
n = [0]


def say(ctx, what, ok):
    n[0] += 1
    print("[%d/%d] %s %s" % (n[0], STEPS, what, ok), flush=True)
    ctx.say("STEP %s %s" % (what, ok))


def shot(ctx, out, who, tag):
    pre = os.path.join(out, who + "_")
    bmp = pre + tag + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    with open(pre + "req", "w") as f:
        f.write(tag + "\n")
    t0 = time.time()
    while time.time() - t0 < 20 and not os.path.exists(bmp):
        time.sleep(0.3)
    time.sleep(0.5)
    if not os.path.exists(bmp):
        ctx.say("picture %s %s: not written" % (who, tag))
        return False
    from PIL import Image
    im = Image.open(bmp).convert("RGB")
    im.save(os.path.join(out, tag + ".png"))
    w = 1400
    jp = im.resize((w, round(im.height * w / im.width)), Image.LANCZOS)
    jp.save(os.path.join(out, tag + ".jpg"), quality=85)
    os.remove(bmp)
    ctx.say("picture %s %s (%dx%d)" % (who, tag, im.width, im.height))
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--lang", choices=["es", "en"], default="es")
    ap.add_argument("--port", type=int, default=30331)
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    ctx = T.Ctx(a, "pics_" + a.lang)
    L = a.lang
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    env.update({"SC3RESIZE_CIVDLG": "0", "SC3MP_UI_OPEN": "1", "SC3PERF_OVERLAY": "0"})
    if L == "en":
        env["SC3MODS_LANG"] = "en"

    def ini_for(name):
        def lang_ini(dst):   # LANGSEL: the game's English-UK text and the mods' English tables (exb_lab.py)
            p = os.path.join(dst, "sc3resize.ini")
            if L == "en":
                open(p, "w").write("[language]\nfolder=English-UK\n[hud]\nlang=en\n")
            elif os.path.exists(p):
                os.remove(p)
            # the window's fields (sc3mp_ui.c reads [ui] name/port/host): show the mayor and port of the session
            open(os.path.join(dst, "sc3mp.ini"), "w").write(
                "[ui]\nname=%s\nport=%d\nhost=127.0.0.1\n" % (name, a.port))
        return lang_ini

    ok = True
    try:
        ea, eb = dict(env), dict(env)
        ea["SC3RESIZE_FRAMEDUMP"], eb["SC3RESIZE_FRAMEDUMP"] = os.path.join(out, "A_"), os.path.join(out, "B_")
        A = T.Game(ctx, "A", city=M.CITY, env=ea, inst=ctx.clone("A", ini_for("Ana")))
        okA = A.wait(lambda st: st.get("city"), 400, "A city") and A.wait_log(r"UI> window built[^\r\n]*", 120, "A window")
        time.sleep(4)
        say(ctx, "no session", "OK" if okA and shot(ctx, out, "A", "01_%s_sin_sesion" % L) else "FAIL")
        A.ctl("host %d Ana" % a.port)
        A.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting")
        ctx.gap()
        B = T.Game(ctx, "B", city=M.CITY, env=eb, inst=ctx.clone("B", ini_for("Beto")))
        B.wait(lambda st: st.get("city"), 400, "B city")
        B.ctl("join 127.0.0.1 %d Beto" % a.port)
        okL = A.wait(T.nplayers(2), 120, "2 players")
        A.ctl("chat " + ("Hola Beto, empiezo en un momento" if L == "es" else "Hi Beto, starting in a moment"))
        time.sleep(1.5)
        B.ctl("chat " + ("Listo cuando quieras" if L == "es" else "Ready when you are"))
        time.sleep(4)
        say(ctx, "host lobby with a guest", "OK" if okL and shot(ctx, out, "A", "02_%s_anfitrion_sala" % L) else "FAIL")
        A.ctl("start")
        okR = A.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running") and \
            B.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 120, "B running")
        M.run_script(ctx, {"A": A, "B": B}, [("A", 1, "speed 2")], 3, 120)
        B.ctl("chat " + ("Hago la zona industrial al norte" if L == "es" else "I'll zone industry up north"))
        time.sleep(1.5)
        A.ctl("chat " + ("Bien, yo pongo la comisaria" if L == "es" else "Good, I'll place the police station"))
        time.sleep(6)
        s3 = shot(ctx, out, "A", "03_%s_anfitrion_en_partida" % L)
        s3b = shot(ctx, out, "B", "03b_%s_invitado_en_partida" % L)
        say(ctx, "in game with chat and pings", "OK %s" % A.status().get("players_list") if okR and s3 and s3b else "FAIL")
        A.ctl("dialog budget")
        okH = A.wait(lambda st: st.get("hold_local") == "Budget", 20, "budget open") and \
            B.wait(lambda st: "0:Budget" in st.get("holds", ""), 20, "B sees the hold")
        time.sleep(5)
        s4 = shot(ctx, out, "B", "04_%s_invitado_espera" % L)
        s4b = shot(ctx, out, "A", "04b_%s_anfitrion_presupuesto" % L)
        say(ctx, "waiting for a dialog", "OK" if okH and s4 and s4b else "FAIL")
        A.ctl("endmodal 1")
        A.wait(lambda st: st.get("hold_local") == "none", 20, "budget closed")
        say(ctx, "budget closed", "OK")
    except Exception as e:
        import traceback
        ctx.say("harness error %r %s" % (e, traceback.format_exc()))
        ok = False
    ctx.checks.append((ok, "ran"))
    r = ctx.finish()
    for f in os.listdir(out):
        if f.endswith("req"):
            os.remove(os.path.join(out, f))
    print("[%d/%d] summary %s" % (STEPS, STEPS, "PASS" if r else "FAIL"), flush=True)


if __name__ == "__main__":
    main()
