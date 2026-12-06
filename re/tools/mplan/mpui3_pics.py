"""mpui3_pics.py - pictures of the Multiplayer window layout (stream mpui3, 2026-12-05).

One game per language (es, en), the city loaded from the command line, a hosted session with a few chat lines so
the player and chat rows are filled, the window opened with the control line "uiopen" at 800x600 and 1600x900 (Auto).
Posted input only. Pictures: PNG + JPEG 1400 px in --out.

  py -3.12 re/tools/mplan/mpui3_pics.py --tree <dev\mpui3\tree> --inst <dev\mpui3\inst> --out <dir>
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(TOOLS, "sc3mp"))
sys.path.insert(0, TOOLS)
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402
import mpwinclose_test as W  # noqa: E402
import sc3io  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30361)
    ap.add_argument("--langs", default="es,en")
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)
    ctx = T.Ctx(a, "mpui3_pics")
    for lang in a.langs.split(","):
        a.env = ["SC3MODS_LANG=" + lang]
        g = W.start(ctx, a, a.out, lang, M.CITY)
        try:
            g.wait(lambda st: st.get("city"), 400, "city")
            time.sleep(10)
            g.ctl("host %d Ana" % a.port)
            time.sleep(3)
            for t in ("hola desde el anfitrion", "second line of chat", "tercera linea del chat"):
                g.ctl("chat " + t)
                time.sleep(1)
            for tag, (w, h) in (("n800", (800, 600)), ("a1600", (1600, 900))):
                sc3io.resize_client(W.hw(g), w, h)
                time.sleep(5)
                g.ctl("uiopen")
                time.sleep(4)
                W.shot(ctx, a.out, g, "%s_%s" % (lang, tag))
                g.ctl("uiclose")
                time.sleep(2)
            g.ctl("leave")
        finally:
            g.kill()
            ctx.gap() if hasattr(ctx, "gap") else None
    ctx.finish()


if __name__ == "__main__":
    main()
