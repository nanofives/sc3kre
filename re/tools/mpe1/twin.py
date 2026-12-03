"""twin.py - E1 twin run (stream mpe1): two games from one save, no input, stopped at the same game day, saved, compared.

    py -3.12 twin.py --tree dev/mpe1/tree --inst dev/mpe1/inst --city "Frankfurt, Germany.sc3" --out verify/mpe1/run1 \
        [--mods] [--pin] [--days 60] [--speed 3] [--disasters 0|1] [--fire-day N] [--trace] [--gap 25] [--games 2]

Each game is SPAWNED by Frida with twin.js loaded before it runs (seed hooks need to see the first Seed call), env as
`sc3dev.ps1 run`: SC3MODS_MULTI=1, SC3RESIZE_WINMEM=0, SC3MODS_DIR=<inst>, and with --mods absent
SC3MODS_LIST=sc3winonly.dll (the windowed stock control). Games start --gap seconds apart (memory
project-game-launch-is-serial: >= 15 s). Saves are written one at a time to <out>/<X>/twin.sc3 (same base name, the
Save command renames the city after the file). Kills only the PIDs it spawned. Prints one line per step:
[N/M] name STATUS.
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import threading
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--city", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--mods", action="store_true")
    ap.add_argument("--pin", action="store_true")
    ap.add_argument("--days", type=int, default=60)
    ap.add_argument("--speed", type=int, default=3)
    ap.add_argument("--disasters", type=int, default=-1, help="set SimSettings.bEnableDisasters (prefs+0x86); -1 = leave")
    ap.add_argument("--fire-day", type=int, default=0, help="post a disaster message at day +N under a clock hold")
    ap.add_argument("--disaster-id", default="0x621CDA33", help="disaster type id in the message (SC3U SC3DisasterCmd.obj "
                    "Execute bodies: fire 0x621CDA33 @0x00411ed8, earthquake 0x42963812 @0x0041203a)")
    ap.add_argument("--drain", action="store_true", help="post the event only after the sim queue is empty and idle")
    ap.add_argument("--trace", action="store_true", help="count time/rand import callers on the clock thread")
    ap.add_argument("--gap", type=float, default=25)
    ap.add_argument("--games", type=int, default=2)
    ap.add_argument("--timeout", type=float, default=900)
    ap.add_argument("--env", action="append", default=[], help="extra NAME=VALUE for the games")
    a = ap.parse_args()

    tree, inst, out = (os.path.abspath(x) for x in (a.tree, a.inst, a.out))
    exe = os.path.join(tree, "Apps", "SC3U.exe")
    city = os.path.join(tree, "Cities", a.city)
    if not os.path.exists(city):
        print("no city", city); return 2
    os.makedirs(out, exist_ok=True)
    env = {"SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0", "SC3MODS_DIR": inst}
    if a.mods:
        env["SC3MODS_LIST"] = ""
    else:
        env["SC3MODS_LIST"] = "sc3winonly.dll"
        if not os.path.exists(os.path.join(inst, "sc3winonly.dll")):
            print("build sc3winonly.dll first (sc3dev run -Stock builds it)"); return 2
    for kv in a.env:
        k, v = kv.split("=", 1); env[k] = v
    events = [{"name": "disaster " + a.disaster_id, "day": a.fire_day, "msg": [0x6373D4E2, int(a.disaster_id, 16), 0, 0]}] if a.fire_day else []
    cfg = {"pin": a.pin, "days": a.days, "speed": a.speed, "disasters": a.disasters, "events": events,
           "traceTime": a.trace, "drain": a.drain}
    json.dump({"args": vars(a), "cfg": cfg, "env": env}, open(os.path.join(out, "run.json"), "w"), indent=1)

    dev = frida.get_local_device()
    js = open(os.path.join(HERE, "twin.js"), encoding="utf-8").read()
    names = "ABCDEFGH"[:a.games]
    games = {}
    save_lock = threading.Lock()
    total = 4 * a.games + 1
    step = [0]

    def say(name, status):
        step[0] += 1
        print("[%d/%d] %s %s" % (step[0], total, name, status), flush=True)

    for i, n in enumerate(names):
        if i:
            time.sleep(a.gap)
        gdir = os.path.join(out, n)
        os.makedirs(gdir, exist_ok=True)
        lf = open(os.path.join(gdir, "agent.log"), "w", encoding="utf-8")
        g = {"name": n, "dir": gdir, "log": lf, "ev": {}, "cv": threading.Condition()}
        envg = dict(env)
        if a.mods:                                       # per-game mod logs (the inst logs are rewritten per start)
            envg["SC3PERF_LOG"] = os.path.join(gdir, "sc3perf.log")
        pid = dev.spawn([exe, city], cwd=os.path.join(tree, "Apps"), env=envg)
        g["pid"] = pid
        sess = dev.attach(pid)
        scr = sess.create_script(js)

        def on_msg(m, data, g=g):
            if m["type"] == "send":
                p = m["payload"]
                if p.get("t") == "log":
                    g["log"].write("%7d %s\n" % (p["ms"], p["s"])); g["log"].flush()
                else:
                    with g["cv"]:
                        g["ev"][p["t"]] = p; g["cv"].notify_all()
            else:
                g["log"].write("ERR %s\n" % json.dumps(m)); g["log"].flush()

        scr.on("message", on_msg)
        scr.load()
        scr.exports_sync.init(cfg)
        dev.resume(pid)
        g["sess"], g["scr"] = sess, scr
        games[n] = g
        say(n, "SPAWNED pid %d" % pid)

    def wait(g, t, timeout):
        end = time.time() + timeout
        with g["cv"]:
            while t not in g["ev"]:
                left = end - time.time()
                if left <= 0:
                    return None
                g["cv"].wait(min(left, 5))
        return g["ev"][t]

    def run_game(g):
        n = g["name"]
        try:
            if not wait(g, "started", 300):
                say(n, "FAIL no start (state %s)" % safe_state(g)); return
            say(n, "STARTED")
            if a.trace:
                g["scr"].exports_sync.trace()
            st = wait(g, "stopped", a.timeout)
            if not st:
                say(n, "FAIL no stop (state %s)" % safe_state(g)); return
            say(n, "STOPPED day %d (+%d)" % (st["day"], st["k"]))
            time.sleep(2)
            with save_lock:
                path = os.path.join(g["dir"], "twin.sc3")
                if os.path.exists(path):
                    os.remove(path)
                g["scr"].exports_sync.save(path)
                sv = wait(g, "saved", 120)
                say(n, "SAVED %s" % (sv["r"] if sv else "TIMEOUT"))
            rep = g["scr"].exports_sync.report()
            json.dump(rep, open(os.path.join(g["dir"], "report.json"), "w"), indent=1)
        except Exception as e:  # noqa: BLE001
            say(n, "FAIL %r" % e)
        finally:
            try:
                dev.kill(g["pid"])                       # only the PID this script spawned (before detach: a
            except Exception:                            # detach from a mods game hung once, mods_run2_pin)
                pass

    def safe_state(g):
        try:
            return json.dumps(g["scr"].exports_sync.state())
        except Exception as e:  # noqa: BLE001
            return repr(e)

    th = [threading.Thread(target=run_game, args=(g,)) for g in games.values()]
    for t in th:
        t.start()
    for t in th:
        t.join()
    files = [os.path.join(out, n, "twin.sc3") for n in names]
    if all(os.path.exists(f) for f in files):
        same = all(open(f, "rb").read() == open(files[0], "rb").read() for f in files[1:])
        say("compare", "IDENTICAL" if same else "DIFFERENT")
    else:
        say("compare", "MISSING saves")
    return 0


if __name__ == "__main__":
    sys.exit(main())
