"""mpchat_closeload.py - why the first posted Close click on the Multiplayer window missed on MARIANO-PA (stream mpchat).

verify/mplan2/RESULTS.md open item 1: in LAN test 6 the guest's first Close click did not register, the second did.
The guest's logs put that first click inside the city load (click ~10.1 s game time, LOAD 9.2 s to prestart 11.8 s).
This test does it on purpose on one PC: guest B with the window open, host A starts, B's Close is clicked once while
B loads the city ("LOAD> loading" seen in its log) and once after the load.

  py -3.12 re/tools/mplan/mpchat_closeload.py --tree <dev\\mpchat\\tree> --inst <dev\\mpchat\\inst> --out <dir>

Prints "[N/M] name PASS|FAIL" lines; "during_load" PASSES when the click during the load is lost (the explanation holds).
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30342)
    a = ap.parse_args()
    ctx = T.Ctx(a, "closeload")
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    env.update({"SC3RESIZE_CIVDLG": "0", "SC3PERF_OVERLAY": "0"})
    res = []
    try:
        A = T.Game(ctx, "A", city=M.CITY, env=env)
        A.wait(lambda st: st.get("city"), 400, "A city")
        A.ctl("host %d Ana" % a.port)
        A.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting")
        ctx.gap()
        eb = dict(env)
        eb["SC3MP_UI_OPEN"] = "1"
        B = T.Game(ctx, "B", city=M.CITY, env=eb)
        B.wait(lambda st: st.get("city"), 400, "B city")
        m = B.wait_log(r"UI> window built: 0x[0-9A-F]+ at \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", 60, "B window")
        l, t = int(m.group(1)), int(m.group(2))
        cx, cy = l + 420 - 120 + 50, t + 8 + 30 + 10 + 54 + 13   # Close (mplan.py window_close)
        sc3io._make_dpi_aware()
        h = sc3io.game_hwnd(B.pid)
        B.ctl("join 127.0.0.1 %d Beto" % a.port)
        A.wait(T.nplayers(2), 120, "2 players")
        A.ctl("start")
        lm = B.wait_log(r"LOAD> loading", 120, "B loads the city")
        t_click = time.time()
        sc3io.click(h, cx, cy)
        ctx.say("B: Close clicked %.2f s after the LOAD line was seen" % (time.time() - t_click))
        lost = not B.wait_log(r"UI> window closed", 3, "close during the load")
        done = B.wait_log(r"TURN> prestart done[^\r\n]*", 60, "B load done")
        logtxt = B.log()
        tl = re.search(r"\[pid \d+ tid \w+\s+([\d.]+) ms\] LOAD> loading", logtxt)
        tp = re.search(r"\[pid \d+ tid \w+\s+([\d.]+) ms\] TURN> prestart done", logtxt)
        span = "load %s ms -> prestart %s ms" % (tl.group(1) if tl else "?", tp.group(1) if tp else "?")
        res.append(("during_load", bool(lm) and lost, "(click while loading lost: %s, %s)" % (lost, span)))
        time.sleep(2)
        sc3io.click(h, cx, cy)
        after = B.wait_log(r"UI> window closed", 4, "close after the load")
        res.append(("after_load", bool(after), "(registered: %s)" % bool(after)))
    except Exception as e:
        import traceback
        ctx.say("harness error %r %s" % (e, traceback.format_exc()))
        res.append(("harness", False, repr(e)))
    for i, (name, ok, det) in enumerate(res):
        print("[%d/%d] %s %s %s" % (i + 1, len(res), name, "PASS" if ok else "FAIL", det), flush=True)
        ctx.check(ok, name + " " + det)
    r = ctx.finish()
    print("summary %s" % ("PASS" if r else "FAIL"), flush=True)


if __name__ == "__main__":
    main()
