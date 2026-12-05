"""mpinet_test.py - sessions over a simulated internet link (stream mpinet, 2026-12-05).

Two games on one PC, as mpturn_test.py, but the guest joins through wanproxy.py, which adds delay, jitter, loss and a
bandwidth cap between the guest and the host. Every run appends one JSON line per test to <out>/latency.jsonl.

  py -3.12 re/tools/sc3mp/mpinet_test.py --tree <dev\\mpinet\\tree> --inst <dev\\mpinet\\inst> --out <verify\\mpinet\\runs>
         --delay 75 --jitter 10 --loss 0 --rate 10000 [--delay-turns 2|auto] [--label x] <test> [...]
tests:
  wan60    both mayors build (mpturn_test SCRIPT60) for 60 game days at speed 4; hashes every boundary; saves at 60
           compared. Measures days/s, boundary waits (stalls), own-command latency on both PCs, the chosen input delay
  resync   (use --city "Europolis 1024.sc3") run to day 8, poke the guest's funds, time the resync over the link
           (mismatch -> both running the new epoch), then 10 more days
--delay is ONE-WAY per direction (round trip = 2 x delay). --rate kbit/s per direction (--up-rate for the host's
upload, the city transfer). Prints "[N/M] name PASS|FAIL" per test.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mptest as T  # noqa: E402
import mpturn_test as U  # noqa: E402

ENV = dict(U.ENV)
PROXY = os.path.join(HERE, "wanproxy.py")


def num(st, k, default=-1.0):
    try:
        return float(st.get(k, default))
    except ValueError:
        return default


def snap(st):
    keys = ["delay", "turns", "boundary", "wait_ms_sum", "wait_ms_max", "stalls_50", "stalls_250", "ms_per_turn", "cmd_lat_n",
            "cmd_lat_avg", "cmd_lat_max", "hash_ok", "hash_bad", "resyncs", "cmds_applied", "hold_ms_max", "epoch"]
    return {k: st.get(k) for k in keys}


class Proxy:
    def __init__(self, ctx, a):
        self.stats = os.path.join(os.path.abspath(ctx.a.out), "proxy_%s.json" % ctx.name)
        args = [sys.executable, PROXY, "--listen", str(a.port + 1), "--target", "127.0.0.1:%d" % a.port, "--delay", str(a.delay),
                "--jitter", str(a.jitter), "--loss", str(a.loss), "--rate", str(a.rate), "--stats", self.stats]
        if a.up_rate is not None:
            args += ["--up-rate", str(a.up_rate)]
        self.log = open(os.path.join(os.path.abspath(ctx.a.out), "proxy_%s.log" % ctx.name), "w")
        self.p = subprocess.Popen(args, stdout=self.log, stderr=subprocess.STDOUT)
        ctx.say("proxy pid %d: %s" % (self.p.pid, " ".join(args[2:])))
        time.sleep(1.0)

    def stop(self):
        if self.p.poll() is None:
            subprocess.run(["taskkill", "/PID", str(self.p.pid), "/F"], capture_output=True)
        self.log.close()


def session_up(ctx, city):
    a = T.host_up(ctx, env=ENV, city=city)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    ctx.gap()
    b = T.Game(ctx, "B", city=city, env=ENV)
    if not b.wait(lambda st: st.get("city"), 300, "city loaded"):
        return a, None
    b.ctl("join 127.0.0.1 %d Beto" % (ctx.a.port + 1))   # through the proxy
    ok = b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 90, "welcomed")
    if not ctx.check(ok, "B welcomed through the proxy"):
        return a, b
    time.sleep(6)   # a few PINGs, so the host's round-trip high is measured before START
    sa = a.status()
    ctx.say("host players before start: %s" % sa.get("players_list"))
    t0 = time.time()
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 400, "A running + turns"), "A RUNNING with turns")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 200, "B running + turns"), "B RUNNING with turns")
    ctx.res["start_to_running_s"] = round(time.time() - t0, 1)
    return a, b


def t_wan60(ctx):
    """60 days of both mayors building over the simulated link"""
    a, b = session_up(ctx, ctx.a.city)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % ctx.name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % ctx.name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 60 %s" % pa)
    b.ctl("saveat 60 %s" % pb)
    t_start = time.time()   # wall days/s includes day 0-1 at the city's own speed; days_per_s_turns is the steady rate
    ok =U.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")] + [x for x in U.SCRIPT60 if x[2] != "speed 4"], 60, 1500)
    t_end = time.time()
    ctx.check(ok, "script ran to day 60")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 60")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 60")
    time.sleep(2)
    sa, sb = U.final_checks(ctx, a, b, 60, ctx.name)
    ctx.res["A"], ctx.res["B"] = snap(sa), snap(sb)
    ctx.res["days_per_s_wall"] = round(60.0 / max(0.1, t_end - t_start), 2)
    mpt = max(num(sa, "ms_per_turn"), num(sb, "ms_per_turn"))
    ctx.res["days_per_s_turns"] = round(1000.0 / mpt, 2) if mpt > 0 else None
    m = re.search(r"START> input delay (\d+) turn\(s\) \((\w+), slowest round trip (-?\d+) ms", a.log())
    if m:
        ctx.res["delay_chosen"], ctx.res["delay_mode"], ctx.res["rtt_at_start"] = int(m.group(1)), m.group(2), int(m.group(3))
    pings = re.findall(r"ping=(\d+)\|", "\n".join(sa.get("players_list", [])))
    ctx.res["ping_end_ms"] = [int(x) for x in pings]
    res = U.compare_saves(ctx, pa, pb, ctx.name)
    if res:
        ctx.check(res[0], "%s: saves at 60 equal (or only the camera record)" % ctx.name)
    for p in (pa, pb):   # the saves are only for the compare
        try:
            os.remove(p)
        except OSError:
            pass


def t_resync(ctx):
    """forced mismatch over the link: time from the mismatch to both running the new epoch"""
    a, b = session_up(ctx, ctx.a.city)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    ok = U.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4"), ("B", 6, "road 1 166 10 171 10"), ("B", 8, "poke")], 9, 900)
    ctx.check(ok, "ran to day 9 with the poke at 8")
    m = a.wait_log(r"HASH> MISMATCH[^\r\n]*", 120, "mismatch")
    ctx.check(m, "host saw the mismatch")
    t0 = time.time()
    ctx.check(a.wait_log(r"TURN> RESYNC at boundary [^\r\n]*", 60, "resync"), "host started the resync")
    sa = a.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None, "PRESTART"), 600, "A epoch 2")
    sb = b.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None, "PRESTART"), 600, "B epoch 2")
    ctx.check(sa and sb, "both running epoch 2")
    ctx.res["resync_s"] = round(time.time() - t0, 1)
    m2 = re.findall(r"START> saved [^\r\n]*? (\d+) bytes", a.log())   # the last save is the resync city sent to the guest
    ctx.res["city_bytes"] = int(m2[-1]) if m2 else None
    # stop both at epoch-2 day 20 before comparing: hash_last of two running games races (the host runs D turns ahead)
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % ctx.name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % ctx.name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 20 %s" % pa)
    b.ctl("saveat 20 %s" % pb)
    ok = U.run_script(ctx, {"A": a, "B": b}, [], 20, 900)
    ctx.check(ok, "epoch 2 ran 20 days")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 300, "A saved"), "A saved at 20")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 300, "B saved"), "B saved at 20")
    time.sleep(2)
    sa, sb = U.final_checks(ctx, a, b, 20, ctx.name)
    ctx.res["A"], ctx.res["B"] = snap(sa), snap(sb)
    res = U.compare_saves(ctx, pa, pb, ctx.name)
    if res:
        ctx.check(res[0], "%s: saves at epoch-2 day 20 equal (or only the camera record)" % ctx.name)
    for p in (pa, pb):
        try:
            os.remove(p)
        except OSError:
            pass


TESTS = {"wan60": t_wan60, "resync": t_resync}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30320)
    ap.add_argument("--city", default=U.CITY)
    ap.add_argument("--delay", type=int, default=0)
    ap.add_argument("--jitter", type=int, default=0)
    ap.add_argument("--loss", type=float, default=0.0)
    ap.add_argument("--rate", type=int, default=0)
    ap.add_argument("--up-rate", type=int, default=None)
    ap.add_argument("--delay-turns", default="2", help="input delay: a number (fixed) or auto")
    ap.add_argument("--label", default="")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    for kv in a.env:
        k, v = kv.split("=", 1)
        ENV[k] = v
    if a.delay_turns == "auto":
        ENV["SC3MP_DELAY_AUTO"] = "1"
    else:
        ENV["SC3MP_DELAY_AUTO"] = "0"
        ENV["SC3MP_DELAY"] = a.delay_turns
    res = []
    for i, n in enumerate(a.tests, 1):
        name = "%s_%s" % (n, a.label or "d%dj%dl%gD%s" % (a.delay, a.jitter, a.loss, a.delay_turns))
        ctx = T.Ctx(a, name)
        ctx.res = {"test": n, "label": a.label, "delay_one_way": a.delay, "jitter": a.jitter, "loss": a.loss, "rate": a.rate,
                   "up_rate": a.up_rate, "delay_turns": a.delay_turns, "city": a.city, "time": time.strftime("%Y-%m-%d %H:%M")}
        ctx.say("TEST %s: %s" % (name, TESTS[n].__doc__))
        px = Proxy(ctx, a)
        try:
            TESTS[n](ctx)
        except Exception as e:   # noqa: BLE001
            import traceback
            ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
        ok = ctx.finish()
        px.stop()
        try:
            with open(px.stats, encoding="utf-8") as f:
                ctx.res["proxy"] = json.load(f)["connections"]
        except (OSError, ValueError, KeyError):
            pass
        ctx.res["pass"] = ok
        with open(os.path.join(a.out, "latency.jsonl"), "a", encoding="utf-8") as f:
            f.write(json.dumps(ctx.res) + "\n")
        res.append((name, ok))
        print("[%d/%d] %s %s" % (i, len(a.tests), name, "PASS" if ok else "FAIL"), flush=True)
        time.sleep(T.START_GAP)
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
