"""mpcmds.py - multiplayer command recorder / replayer driver (stream mpcmds, round 2026-12-03).

Runs N games from one save (pinned seeds, stock or mods) like re/tools/mpe1/twin.py, with re/tools/mpcmds/mpcmd.js
appended to twin.js. Player commands are recorded at their commit entries and replayed there (record format and
command classes: re/analysis/MP_COMMANDS.md).

    # proof: game A runs a script through the player path (menu command -> tool -> Apply), recording; the other games
    # get only A's records and replay them at the same day boundary
    py -3.12 mpcmds.py --tree dev/<n>/tree --inst dev/<n>/inst --city "Frankfurt, Germany.sc3" --out verify/<n>/p1 \
        --script script.json --replay --days 11,30

    # replay a saved record file in every game (no script)
    py -3.12 mpcmds.py ... --record verify/<n>/p1/record.json --days 11,30

script.json: {"journal": true, "events": [{"day": 10, "steps": [ {kind: ui-tool|cmd|msg|look|...}, ... ]}]}
Steps run on the game thread inside a clock hold at the end of game day +day, after the sim queue drained (E1/E3 rule).

Writes <out>/record.json (game A's records, format sc3mp-cmds/1), <out>/<X>/{agent.log, mc.json, report.json,
d<k>/twin.sc3}, <out>/compare.json. Prints one line per step: [N/M] name STATUS. Kills only the PIDs it spawned.
Wrap in the test slot: test-slot bash -c 'py -3.12 re/tools/mpcmds/mpcmds.py ...'.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
import threading
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))
TWIN_JS = os.path.join(HERE, "..", "mpe1", "twin.js")
FORMAT = "sc3mp-cmds/1"
# top-level save records that hold view state, not sim state: SIMSPR iso city view (camera) 0x620EDFCE, written by
# sc3_cityviewiso_save SIMSPR 0x1001c041 (p0: the only difference after a direct replay, one camera float)
VIEW_RECORDS = {0x620EDFCE}


def sim_hash(path):
    """SHA-256 of the save with the VIEW_RECORDS bodies zeroed (sim-equal compare)."""
    sys.path.insert(0, os.path.join(HERE, ".."))
    import ixf_parse  # noqa: E402
    recs, d = ixf_parse.parse(path)
    b = bytearray(d)
    for r in recs:
        if r["type"] in VIEW_RECORDS:
            b[r["offset"]:r["offset"] + r["size"]] = bytes(r["size"])
    return hashlib.sha256(bytes(b)).hexdigest()


def load_js():
    js = open(TWIN_JS, encoding="utf-8").read()
    for f in ("mpcmd.js", "mpcmd_more.js"):
        p = os.path.join(HERE, f)
        if os.path.exists(p):
            js += "\n" + open(p, encoding="utf-8").read()
    return js


def intify(steps):
    for st in steps:
        for k in ("cmd", "apply", "id", "a", "b", "c", "rva"):
            if isinstance(st.get(k), str) and st[k].startswith("0x"):
                st[k] = int(st[k], 16)
        for k, v in list((st.get("c") or {}).items()):
            if isinstance(v, str) and v.startswith("0x"):
                st["c"][k] = int(v, 16)
            elif isinstance(v, list):
                st["c"][k] = [int(x, 16) if isinstance(x, str) and x.startswith("0x") else x for x in v]
    return steps


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--city", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--script", default="")
    ap.add_argument("--record", default="", help="replay this record file in every game")
    ap.add_argument("--replay", action="store_true", help="game A runs the script; the others replay A's records")
    ap.add_argument("--days", default="11,30")
    ap.add_argument("--games", type=int, default=2)
    ap.add_argument("--gap", type=float, default=25)
    ap.add_argument("--speed", type=int, default=3)
    ap.add_argument("--disasters", type=int, default=0)
    ap.add_argument("--no-pin", action="store_true")
    ap.add_argument("--mods", action="store_true")
    ap.add_argument("--hold-ms", type=int, default=1500)
    ap.add_argument("--timeout", type=float, default=900)
    ap.add_argument("--env", action="append", default=[])
    a = ap.parse_args()

    tree, inst, out = (os.path.abspath(x) for x in (a.tree, a.inst, a.out))
    exe = os.path.join(tree, "Apps", "SC3U.exe")
    city = os.path.join(tree, "Cities", a.city)
    if not os.path.exists(city):
        print("no city", city); return 2
    os.makedirs(out, exist_ok=True)
    env = {"SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0", "SC3MODS_DIR": inst,
           "SC3MODS_LIST": "" if a.mods else "sc3winonly.dll"}
    for kv in a.env:
        k, v = kv.split("=", 1); env[k] = v

    script = json.load(open(a.script, encoding="utf-8")) if a.script else {"events": []}
    recfile = json.load(open(a.record, encoding="utf-8")) if a.record else None
    events = []
    if recfile:
        if recfile.get("format") != FORMAT:
            print("record format %r, expected %r" % (recfile.get("format"), FORMAT)); return 2
        for day in sorted({r["day"] for r in recfile["records"]}):
            events.append({"name": "rec+%d" % day, "day": day, "action": True, "steps": None, "replay": True})
    else:
        for e in script["events"]:
            events.append({"name": "script+%d" % e["day"], "day": e["day"], "action": True, "steps": intify(e["steps"])})
    stops = sorted(int(x) for x in str(a.days).split(",") if x.strip())
    cfg = {"pin": not a.no_pin, "days": stops[-1], "stops": stops if len(stops) > 1 else None, "fixB8": True,
           "speed": a.speed, "disasters": a.disasters, "events": events, "holdMs": a.hold_ms, "traceTime": False,
           "drain": True, "mc": {"journal": bool(script.get("journal", True))}}
    json.dump({"args": vars(a), "cfg": cfg, "env": env}, open(os.path.join(out, "run.json"), "w"), indent=1)

    dev = frida.get_local_device()
    js = load_js()
    names = "ABCDEFGH"[:a.games]
    games = {}
    save_lock = threading.Lock()
    total = a.games * (2 + 2 * len(stops)) + len(stops) + 2
    step = [0]

    def say(name, status):
        step[0] += 1
        print("[%d/%d] %s %s" % (step[0], total, name, status), flush=True)

    def wait(g, t, timeout):
        end = time.time() + timeout
        with g["cv"]:
            while t not in g["ev"]:
                left = end - time.time()
                if left <= 0:
                    return None
                g["cv"].wait(min(left, 5))
        return g["ev"][t]

    for i, n in enumerate(names):
        if i:
            time.sleep(a.gap)
        gdir = os.path.join(out, n)
        os.makedirs(gdir, exist_ok=True)
        g = {"name": n, "dir": gdir, "log": open(os.path.join(gdir, "agent.log"), "w", encoding="utf-8"),
             "ev": {}, "cv": threading.Condition()}
        pid = dev.spawn([exe, city], cwd=os.path.join(tree, "Apps"), env=dict(env))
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
                        g["ev"][p["t"]] = p
                        if "k" in p:
                            g["ev"]["%s:%d" % (p["t"], p["k"])] = p
                        g["cv"].notify_all()
            else:
                g["log"].write("ERR %s\n" % json.dumps(m)); g["log"].flush()

        scr.on("message", on_msg)
        scr.load()
        cfgg = json.loads(json.dumps(cfg))
        if a.replay and i > 0:
            for e in cfgg["events"]:
                e["steps"] = None; e["replay"] = True
        scr.exports_sync.init(cfgg)
        if recfile:
            by = {}
            for r in recfile["records"]:
                by.setdefault(r["day"], []).append(r)
            for day, rs in by.items():
                scr.exports_sync.mcreplay(day, rs)
        dev.resume(pid)
        g["sess"], g["scr"] = sess, scr
        games[n] = g
        say(n, "SPAWNED pid %d" % pid)

    a_records = []

    def hand_records(g):
        """--replay: forward each of game A's finished events (its records) to game g."""
        for e in events:
            ev = wait(games[names[0]], "mcdone:%d" % e["day"], a.timeout)
            if not ev:
                print("replay: game A never finished day +%d" % e["day"], flush=True); return
            g["scr"].exports_sync.mcreplay(e["day"], ev["recs"])
            print("replay: day +%d, %d record(s) from A -> %s" % (e["day"], len(ev["recs"]), g["name"]), flush=True)

    def run_game(g):
        n = g["name"]
        try:
            if not wait(g, "started", 300):
                say(n, "FAIL no start"); return
            say(n, "STARTED")
            if a.replay and n != names[0]:
                threading.Thread(target=hand_records, args=(g,), daemon=True).start()
            for si, k in enumerate(stops):
                st = wait(g, "stopped:%d" % k, a.timeout)
                if not st:
                    say(n, "FAIL no stop +%d" % k); return
                say(n, "STOPPED +%d" % k)
                time.sleep(2)
                with save_lock:
                    sdir = os.path.join(g["dir"], "d%d" % k)
                    os.makedirs(sdir, exist_ok=True)
                    path = os.path.join(sdir, "twin.sc3")
                    if os.path.exists(path):
                        os.remove(path)
                    g["ev"].pop("saved", None)
                    g["scr"].exports_sync.save(path)
                    sv = wait(g, "saved", 120)
                    say(n, "SAVED +%d %s" % (k, sv["r"] if sv else "TIMEOUT"))
                if si + 1 < len(stops):
                    g["ev"].pop("released", None)
                    g["scr"].exports_sync.release()
                    if not wait(g, "released", 60):
                        say(n, "FAIL no release +%d" % k); return
            json.dump(g["scr"].exports_sync.report(), open(os.path.join(g["dir"], "report.json"), "w"), indent=1)
            g["mc"] = g["scr"].exports_sync.e3report()
            json.dump(g["mc"], open(os.path.join(g["dir"], "mc.json"), "w"), indent=1)
        except Exception as e:  # noqa: BLE001
            say(n, "FAIL %r" % e)
        finally:
            try:
                dev.kill(g["pid"])                       # only the PID this script spawned
            except Exception:  # noqa: BLE001
                pass

    th = [threading.Thread(target=run_game, args=(g,)) for g in games.values()]
    for t in th:
        t.start()
    for t in th:
        t.join()

    cmp = {"saves": {}, "journal": {}, "records": {}}
    for k in stops:
        files = [os.path.join(out, n, "d%d" % k, "twin.sc3") for n in names]
        if all(os.path.exists(f) for f in files):
            hs = [hashlib.sha256(open(f, "rb").read()).hexdigest() for f in files]
            cmp["saves"]["+%d" % k] = hs
            sh = [sim_hash(f) for f in files]
            cmp["sim"] = cmp.get("sim", {}); cmp["sim"]["+%d" % k] = sh
            say("compare save +%d" % k, ("IDENTICAL %s" % hs[0][:16] if len(set(hs)) == 1 else "DIFFERENT %s" % [h[:16] for h in hs])
                + (", sim-equal (view record masked)" if len(set(sh)) == 1 else ", SIM DIFFERENT"))
        else:
            say("compare save +%d" % k, "MISSING")
    mcs = [games[n].get("mc") for n in names]
    if all(mcs):
        for m in mcs:                                    # the event marker carries the step count (script vs replay)
            m["journal"] = [e for e in m["journal"] if e[0] != "event"]
        js0 = json.dumps(mcs[0]["journal"])
        same = all(json.dumps(m["journal"]) == js0 for m in mcs[1:])
        cmp["journal"] = {"entries": [len(m["journal"]) for m in mcs], "equal": same}
        if not same:
            for n, m in zip(names[1:], mcs[1:]):
                for idx, (x, y) in enumerate(zip(mcs[0]["journal"], m["journal"])):
                    if x != y:
                        cmp["journal"]["first_diff_" + n] = [idx, x, y]; break
        # the command's own writes are the game-thread entries; sim-thread entries in the window depend on where the
        # sim command thread is when the journal closes at the day end (p10: 7 growable swaps on one side only, saves equal)
        gj = [json.dumps([e for e in m["journal"] if e[1] == "game"]) for m in mcs]
        cmp["journal"]["game_thread_equal"] = all(x == gj[0] for x in gj[1:])
        cmp["journal"]["game_thread_entries"] = len(json.loads(gj[0]))
        say("compare journal", ("EQUAL %d entries" % len(mcs[0]["journal"]) if same else "DIFFERENT %s" % cmp["journal"]["entries"])
            + ", game thread %s (%d)" % ("EQUAL" if cmp["journal"]["game_thread_equal"] else "DIFFERENT", cmp["journal"]["game_thread_entries"]))
        a_records = mcs[0]["recs"]
        cmp["records"] = {n: len(m["recs"]) for n, m in zip(names, mcs)}
        if not recfile:
            json.dump({"format": FORMAT, "city": a.city, "note": "game A records, day = days after load (clock+0x4c - d0)",
                       "records": [r for r in a_records if r.get("day", -1) >= 0],
                       "outside_days": [r for r in a_records if r.get("day", -1) < 0]}, open(os.path.join(out, "record.json"), "w"), indent=1)
        say("records", json.dumps(cmp["records"]))
    json.dump(cmp, open(os.path.join(out, "compare.json"), "w"), indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
