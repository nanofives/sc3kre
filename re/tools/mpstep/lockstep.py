"""lockstep.py - day-locked turn engine controller (stream mpstep, 2026-12-03). Two (or more) games on one PC, one
controller, no network.

    py -3.12 lockstep.py --tree dev/mpstep/tree --inst dev/mpstep/inst --city "Frankfurt, Germany.sc3" \
        --out verify/mpstep/<run> [--mode turn|free] [--turn 1] [--window 0] [--speed 3] [--ms-per-day 0] \
        [--days 365] [--save-at 60,180] [--actions verify/mpe2/e3/action.json] [--journal] [--games 2] [--gap 25]

Each game is spawned by Frida with re/tools/mpe1/twin.js (seed pins, fixB8, start/speed, doSave), re/tools/mpe2/e3.js
(tool steps on the game thread) and step.js (the turn engine) loaded before it runs. Every game: stock
(SC3MODS_LIST=sc3winonly.dll), windowed, SC3MODS_MULTI=1, disasters off, all cRZRandom::Seed copies pinned.

Turn engine (step.js header): a game holds its clock at every turn boundary (day k = T * turn), drains the sim queue
with a marker command, reports, and waits. --window 0 = barrier: the controller releases boundary k when every game
reported it. --window W > 0 = the controller grants W turns past the slowest game, so a game holds only where it
would run past its grant, or at a boundary with commands or a save. Commands (--actions: e3 action.json {day, steps}
or {"turns": {"<day>": [steps]}}) are applied at the first boundary at or after their day, in the same order on every
game, inside the hold, then the sim queue is drained again before the release. Saves (--save-at, and the stop day) are
taken inside the hold. --mode free = no holds, the free-running baseline (same timings).

Prints one line per step: [N/M] name STATUS. Writes <out>/<X>/{agent.log, step.json, e3.json, twin.sc3 or d<k>/twin.sc3},
<out>/summary.json. Kills only the PIDs it spawned.
"""
from __future__ import annotations

import argparse
import json
import os
import queue
import statistics
import sys
import threading
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.abspath(os.path.join(HERE, ".."))


def load_actions(path, turn):
    """-> {boundary day: [steps]} with each command moved to the first boundary at or after its day."""
    a = json.load(open(path, encoding="utf-8"))
    turns = a.get("turns") or {str(a["day"]): a["steps"]}
    out = {}
    for d, steps in sorted(turns.items(), key=lambda x: int(x[0])):
        d = int(d)
        k = -(-d // turn) * turn
        for st in steps:
            if isinstance(st.get("cmd"), str):
                st["cmd"] = int(st["cmd"], 16)
        out.setdefault(k, []).extend(steps)
    return out, bool(a.get("journal"))


def load_records(path, turn):
    """sc3mp-cmds/1 (re/analysis/MP_COMMANDS.md 1): {format, records:[{seq, day, cls, ...}]} -> {boundary: [cmd steps]}.
    A record of day k is applied at the first boundary at or after k, records of one boundary in seq order."""
    a = json.load(open(path, encoding="utf-8"))
    if a.get("format") != "sc3mp-cmds/1":
        raise SystemExit("not a sc3mp-cmds/1 file: %s" % path)
    out = {}
    for r in sorted(a["records"], key=lambda r: (r["day"], r["seq"])):
        k = -(-int(r["day"]) // turn) * turn
        out.setdefault(k, []).append({"kind": "cmd", "c": r})
    return out


def rate(days, k0, k1):
    """game days per real second between day k0 and day k1 from step.json 'days' [[k, us, simUs], ...]."""
    t = {k: (u, s) for k, u, s in days}
    if k0 not in t or k1 not in t or k1 <= k0:
        return None
    dt = (t[k1][0] - t[k0][0]) / 1e6
    return {"from": k0, "to": k1, "s": round(dt, 3), "days_per_s": round((k1 - k0) / dt, 3),
            "ms_per_day": round(dt * 1000 / (k1 - k0), 1), "sim_ms_per_day": round((t[k1][1] - t[k0][1]) / 1000 / (k1 - k0), 1)}


def phases(turns, k0):
    """mean ms per turn of each phase, turns past day k0."""
    keys = {"run": ("start", "hold"), "mark": ("hold", "mark"), "drain": ("mark", "drained"), "msg": ("drained", "msgDone"),
            "wait": ("drained", "go"),
            "work": ("go", "rel"), "total": ("start", "rel")}
    out = {}
    tt = [t for t in turns if t.get("k", 0) > k0 and t.get("start")]
    for name, (a, b) in keys.items():
        v = [(t[b] - t[a]) / 1000 for t in tt if t.get(a) and t.get(b)]
        if v:
            out[name] = {"mean": round(statistics.mean(v), 2), "median": round(statistics.median(v), 2), "max": round(max(v), 1), "n": len(v)}
    hu = [t["hashUs"] / 1000 for t in tt if t.get("hashUs")]
    if hu:
        out["hash"] = {"mean": round(statistics.mean(hu), 2), "max": round(max(hu), 1), "n": len(hu)}
    sim = [(t["simDrain"] - t["simAtHold"]) / 1000 for t in tt if "simDrain" in t]
    if sim:
        out["sim_in_drain"] = {"mean": round(statistics.mean(sim), 2), "n": len(sim)}
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--city", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--mode", default="turn", choices=["turn", "free"])
    ap.add_argument("--turn", type=int, default=1, help="turn length in game days")
    ap.add_argument("--window", type=int, default=0, help="turns granted past the slowest game (0 = barrier every turn)")
    ap.add_argument("--speed", type=int, default=3)
    ap.add_argument("--ms-per-day", type=int, default=0, help="turbo: clock ms per day (+0x60) after the start, 0 = speed's")
    ap.add_argument("--period", type=int, default=0, help="clock timer period in ms (stock 1000), 0 = leave")
    ap.add_argument("--days", type=int, default=365, help="stop day after load (saved)")
    ap.add_argument("--save-at", default="", help="extra save days (comma list), taken inside the hold")
    ap.add_argument("--actions", default="")
    ap.add_argument("--records", default="", help="sc3mp-cmds/1 record file (mpcmds): applied through mpcmd.js")
    ap.add_argument("--mpcmd-js", default=os.path.join(TOOLS, "mpcmds", "mpcmd.js"), help="mpcmds agent")
    ap.add_argument("--hash", action="store_true", help="mphash state hash at every boundary, compared across games")
    ap.add_argument("--mphash-js", default=os.path.join(TOOLS, "mphash", "mphash.js"))
    ap.add_argument("--mphash-dll", default=os.path.join(TOOLS, "mphash", "bin", "mphash.dll"))
    ap.add_argument("--mark", default="game", choices=["game", "clock"], help="thread that pushes the drain marker")
    ap.add_argument("--msg-sync", action="store_true", help="boundary waits until the game thread dispatched the sim's posted messages")
    ap.add_argument("--credit", action="store_true", help="hold time counts toward the next day (free-play pacing)")
    ap.add_argument("--journal", action="store_true", help="e3.js write journal from the first command to the end")
    ap.add_argument("--no-drain-after", action="store_true")
    ap.add_argument("--games", type=int, default=2)
    ap.add_argument("--gap", type=float, default=25)
    ap.add_argument("--timeout", type=float, default=1800)
    ap.add_argument("--rate-from", type=int, default=10, help="first day of the rate window")
    ap.add_argument("--env", action="append", default=[])
    a = ap.parse_args()

    tree, inst, out = (os.path.abspath(x) for x in (a.tree, a.inst, a.out))
    exe = os.path.join(tree, "Apps", "SC3U.exe")
    city = os.path.join(tree, "Cities", a.city)
    if not os.path.exists(city):
        print("no city", city); return 2
    if not os.path.exists(os.path.join(inst, "sc3winonly.dll")):
        print("build sc3winonly.dll into inst first"); return 2
    os.makedirs(out, exist_ok=True)
    env = {"SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0", "SC3MODS_DIR": inst, "SC3MODS_LIST": "sc3winonly.dll"}
    for kv in a.env:
        k, v = kv.split("=", 1); env[k] = v
    cmds, jr = load_actions(a.actions, a.turn) if a.actions else ({}, False)
    if a.records:
        if a.actions:
            print("--actions or --records, not both"); return 2
        cmds = load_records(a.records, a.turn)
    journal = a.journal or jr
    if a.mode == "free" and cmds:
        print("free mode takes no commands"); return 2
    if a.days % a.turn and a.mode == "turn":
        print("--days must be a multiple of --turn"); return 2
    saves = sorted(int(x) for x in a.save_at.split(",") if x.strip())
    bad = [k for k in saves + list(cmds) if a.mode == "turn" and k % a.turn]
    if bad:
        print("save/command days not on a boundary", bad); return 2

    twin = {"pin": True, "days": 999999, "stops": None, "fixB8": True, "speed": a.speed, "disasters": 0, "events": [],
            "traceTime": False, "drain": False, "e3": {"journal": journal, "record": False, "verbose": False},
            "mc": {"journal": journal}}
    if a.hash:
        twin["mphash"] = {"dll": os.path.abspath(a.mphash_dll).replace(os.sep, "/"), "every": False}
    json.dump({"args": vars(a), "twin": twin, "cmds": {str(k): v for k, v in cmds.items()}, "env": env},
              open(os.path.join(out, "run.json"), "w"), indent=1)
    cmdjs = a.mpcmd_js if a.records else os.path.join(TOOLS, "mpe2", "e3.js")
    js ="\n".join(open(p, encoding="utf-8").read() for p in
                   [os.path.join(TOOLS, "mpe1", "twin.js"), cmdjs, os.path.join(HERE, "step.js")] + ([a.mphash_js] if a.hash else []))
    dev = frida.get_local_device()
    names = "ABCDEFGH"[:a.games]
    evq: "queue.Queue[tuple]" = queue.Queue()
    games = {}
    total = a.games * (3 + len(saves)) + 1 + (1 if a.games > 1 else 0) + (1 if a.hash else 0)
    step = [0]

    def say(name, status):
        step[0] += 1
        print("[%d/%d] %s %s" % (step[0], total, name, status), flush=True)

    for i, n in enumerate(names):
        if i:
            time.sleep(a.gap)
        gdir = os.path.join(out, n)
        os.makedirs(gdir, exist_ok=True)
        g = {"name": n, "dir": gdir, "log": open(os.path.join(gdir, "agent.log"), "w", encoding="utf-8"), "k": 0, "turn": -1}
        pid = dev.spawn([exe, city], cwd=os.path.join(tree, "Apps"), env=env)
        g["pid"] = pid
        sess = dev.attach(pid)
        scr = sess.create_script(js)

        def on_msg(m, data, g=g):
            if m["type"] == "send":
                p = m["payload"]
                if p.get("t") == "log":
                    g["log"].write("%7d %s\n" % (p["ms"], p["s"])); g["log"].flush()
                elif p.get("t") == "day":
                    g["k"] = p["k"]
                    evq.put((g["name"], p))
                else:
                    g["log"].write("%7s EV %s\n" % ("", json.dumps(p)[:400])); g["log"].flush()
                    evq.put((g["name"], p))
            else:
                g["log"].write("ERR %s\n" % json.dumps(m)); g["log"].flush()
                evq.put((g["name"], {"t": "error", "m": m}))

        scr.on("message", on_msg)
        scr.load()
        scr.exports_sync.init(twin)
        sav = {str(k): os.path.join(gdir, "d%d" % k, "twin.sc3") for k in saves}
        for p in sav.values():
            os.makedirs(os.path.dirname(p), exist_ok=True)
            if os.path.exists(p):
                os.remove(p)
        scr.exports_sync.stepinit({"mode": a.mode, "L": a.turn, "window": a.window, "msPerDay": a.ms_per_day, "periodMs": a.period, "credit": a.credit, "hash": a.hash, "markFrom": a.mark, "msgSync": a.msg_sync,
                                   "drainAfter": not a.no_drain_after, "saveAt": sav,
                                   "cmds": {str(k): v for k, v in cmds.items()}, "stopK": a.days})
        dev.resume(pid)
        g["sess"], g["scr"] = sess, scr
        games[n] = g
        say(n, "SPAWNED pid %d" % pid)

    # ---------------------------------------------------------------- controller loop
    arrived = {}             # boundary k -> set of games held there
    stopped, saved_stop = set(), {}
    grant_sent = a.window * a.turn
    t_end = time.time() + a.timeout
    rpc_ms = []
    hashes, mism, hash_ok = {}, [], [0]
    started = set()
    fail = None
    while len(stopped) < len(games) and time.time() < t_end:
        try:
            n, p = evq.get(timeout=5)
        except queue.Empty:
            continue
        t = p.get("t")
        g = games[n]
        if t == "started":
            started.add(n); say(n, "STARTED")
        elif t == "turn":
            g["turn"] = p["k"]
            if a.hash:
                hk = hashes.setdefault(p["k"], {})
                hk[n] = p.get("hash")
                if len(hk) == len(games):
                    if len(set(hk.values())) != 1 or any(v is None or str(v).startswith("threw") for v in hk.values()):
                        mism.append({"k": p["k"], "h": hk})
                        if len(mism) <= 3:
                            print("HASH MISMATCH +%d %s" % (p["k"], json.dumps(hk)), flush=True)
                    else:
                        hash_ok[0] += 1
            if a.mode == "turn" and a.window == 0:
                arrived.setdefault(p["k"], set()).add(n)
                if len(arrived[p["k"]]) == len(games) and p["k"] != a.days:
                    t0 = time.perf_counter()
                    for gg in games.values():
                        r = gg["scr"].exports_sync.go(p["k"], None)
                        if r != "ok":
                            print("go(%d) %s: %s" % (p["k"], gg["name"], r), flush=True)
                    rpc_ms.append((time.perf_counter() - t0) * 1000)
                    del arrived[p["k"]]
        elif t == "day" and a.mode == "turn" and a.window > 0:
            lo = min(gg["k"] for gg in games.values())
            gr = (lo // a.turn + a.window) * a.turn
            if gr > grant_sent:
                t0 = time.perf_counter()
                for gg in games.values():
                    gg["scr"].exports_sync.grant(gr)
                rpc_ms.append((time.perf_counter() - t0) * 1000)
                grant_sent = gr
        elif t == "saved":
            say(n, "SAVED +%d %s" % (p["k"], p["r"]))
            if p["k"] == a.days:
                saved_stop[n] = p["r"]
                stopped.add(n)
        elif t == "stopped":
            say(n, "STOPPED +%d" % p["k"])
            path = os.path.join(g["dir"], "twin.sc3")
            if os.path.exists(path):
                os.remove(path)
            g["scr"].exports_sync.stepsave(path)
        elif t == "applied":
            bad = [r for r in p["results"] if r.get("error") or ("ret" in r and r["ret"] != 1)]
            g["log"].write("APPLIED +%d %s\n" % (p["k"], json.dumps(p["results"])))
            if bad:
                print("%s commands at +%d: %s" % (n, p["k"], json.dumps(bad)), flush=True)
        elif t == "error":
            fail = p["m"]; print("%s script error %s" % (n, json.dumps(p["m"])[:600]), flush=True)
    if len(stopped) < len(games):
        for g in games.values():
            try:
                print("%s state %s" % (g["name"], json.dumps(g["scr"].exports_sync.stepstate())), flush=True)
            except Exception as e:  # noqa: BLE001
                print("%s state failed %r" % (g["name"], e), flush=True)

    summ = {"hash": {"equal_boundaries": hash_ok[0], "mismatches": mism[:20], "n_mismatch": len(mism)} if a.hash else None,
            "args": vars(a), "rpc_ms": {"mean": round(statistics.mean(rpc_ms), 2), "max": round(max(rpc_ms), 1), "n": len(rpc_ms)} if rpc_ms else None, "games": {}}
    for g in games.values():
        try:
            rep = g["scr"].exports_sync.stepreport()
            json.dump(rep, open(os.path.join(g["dir"], "step.json"), "w"), indent=0)
            if journal or cmds:
                json.dump(g["scr"].exports_sync.e3report(), open(os.path.join(g["dir"], "e3.json"), "w"), indent=0)
            last = max(k for k, _, _ in rep["days"]) if rep["days"] else 0
            summ["games"][g["name"]] = {
                "rate": rate(rep["days"], a.rate_from, last), "rate_sim": rate(rep.get("d5") or [], a.rate_from, a.days), "rate_late": rate(rep["days"], max(a.rate_from, last - 100), last),
                "phases": phases(rep["turns"], a.rate_from), "turns": len(rep["turns"]), "markers": rep["markers"],
                "err": rep["err"][:20], "cmdCount": rep["cmdCount"], "sim_ms": {c: round(v / 1000, 1) for c, v in rep["cmdUs"].items()},
                "save": saved_stop.get(g["name"])}
        except Exception as e:  # noqa: BLE001
            summ["games"][g["name"]] = {"error": repr(e)}
        finally:
            try:
                dev.kill(g["pid"])
            except Exception:  # noqa: BLE001
                pass
    json.dump(summ, open(os.path.join(out, "summary.json"), "w"), indent=1)
    for n, s in summ["games"].items():
        r = s.get("rate") or {}
        say(n, "RATE %s days/s (%s ms/day, sim %s ms/day) over +%s..+%s, phases %s" % (
            r.get("days_per_s"), r.get("ms_per_day"), r.get("sim_ms_per_day"), r.get("from"), r.get("to"),
            json.dumps({k: v["mean"] for k, v in s.get("phases", {}).items()})))
    if a.hash:
        say("hashes", "%d boundaries equal, %d differ%s" % (hash_ok[0], len(mism), (", first +%d" % mism[0]["k"]) if mism else ""))
    if a.games > 1:
        files = [os.path.join(out, n, "twin.sc3") for n in names]
        if all(os.path.exists(f) for f in files):
            same = all(open(f, "rb").read() == open(files[0], "rb").read() for f in files[1:])
            say("compare +%d" % a.days, "IDENTICAL" if same else "DIFFERENT")
        else:
            say("compare +%d" % a.days, "MISSING saves")
        for k in saves:
            files = [os.path.join(out, n, "d%d" % k, "twin.sc3") for n in names]
            if all(os.path.exists(f) for f in files):
                same = all(open(f, "rb").read() == open(files[0], "rb").read() for f in files[1:])
                print("compare +%d %s" % (k, "IDENTICAL" if same else "DIFFERENT"), flush=True)
    return 0 if not fail else 1


if __name__ == "__main__":
    sys.exit(main())
