"""twin.py - E1 twin run (stream mpe1): two games from one save, no input, stopped at the same game day, saved, compared.

    py -3.12 twin.py --tree dev/mpe1/tree --inst dev/mpe1/inst --city "Frankfurt, Germany.sc3" --out verify/mpe1/run1 \
        [--mods] [--pin] [--days 60] [--speed 3] [--disasters 0|1] [--fire-day N] [--trace] [--gap 25] [--games 2]
        [--fix-b8]

mpe2 (E2, 2026-12-03): --days takes a list ("60,365"). The game then holds at each listed day, saves to
<out>/<X>/d<k>/twin.sc3 (same base name, so the city name stays "twin"), releases the hold and runs on to the next.
One --days value keeps the E1 layout <out>/<X>/twin.sc3. --fix-b8 zeroes the SIMDSTR disaster layer obj+0xb8 right
after its ctor (E1 finding 2: never initialised, saved, never loaded). Every run also writes <out>/host.json: CPU,
Windows build, Python/Frida versions and the SHA-256 of every module game A had loaded at its first stop (system
DLLs included), and twin.js logs the x87 control word and MXCSR of the sim and game threads (report.json "fpu").

Each game is SPAWNED by Frida with twin.js loaded before it runs (seed hooks need to see the first Seed call), env as
`sc3dev.ps1 run`: SC3MODS_MULTI=1, SC3RESIZE_WINMEM=0, SC3MODS_DIR=<inst>, and with --mods absent
SC3MODS_LIST=sc3winonly.dll (the windowed stock control). Games start --gap seconds apart (memory
project-game-launch-is-serial: >= 15 s). Saves are written one at a time to <out>/<X>/twin.sc3 (same base name, the
Save command renames the city after the file). Kills only the PIDs it spawned. Prints one line per step:
[N/M] name STATUS.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import platform
import os
import sys
import threading
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))


# zone type (zone tool +0x124) -> its MenuItem.INI command (re/analysis/formats/MENUITEM_INI.md)
ZT2CMD = {1: 0x10003101, 2: 0x10003102, 3: 0x10003103, 5: 0x10003201, 6: 0x10003202, 7: 0x10003203,
          9: 0x10003301, 10: 0x10003302, 11: 0x10003303}


def cpu_sets():
    """[(logical index, core index, efficiency class)] from GetSystemCpuSetInformation (group 0)."""
    import ctypes
    from ctypes import wintypes
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    need = wintypes.ULONG(0)
    k32.GetSystemCpuSetInformation(None, 0, ctypes.byref(need), None, 0)
    buf = ctypes.create_string_buffer(need.value)
    if not k32.GetSystemCpuSetInformation(buf, need.value, ctypes.byref(need), None, 0):
        return []
    raw, out, off = buf.raw, [], 0
    while off < need.value:
        size = int.from_bytes(raw[off:off + 4], "little")
        if size == 0:
            break
        if int.from_bytes(raw[off + 4:off + 8], "little") == 0:           # CpuSetInformation
            out.append((raw[off + 14], raw[off + 15], raw[off + 18]))        # LogicalProcessorIndex, CoreIndex, EfficiencyClass
        off += size
    return out


def affinity_mask(spec, cpuset):
    if not spec:
        return 0
    if spec in ("ecores", "pcores"):
        classes = sorted({c for _, _, c in cpuset})
        want = classes[0] if spec == "ecores" else classes[-1]
        if len(classes) < 2:
            return 0
        return sum(1 << lp for lp, _, c in cpuset if c == want)
    return int(spec, 16)


def set_affinity(pid, mask):
    import ctypes
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.OpenProcess.restype = ctypes.c_void_p
    h = k32.OpenProcess(0x0200 | 0x0400, False, pid)                          # SET_INFORMATION | QUERY_INFORMATION
    ok = h and k32.SetProcessAffinityMask(ctypes.c_void_p(h), ctypes.c_size_t(mask))
    if h:
        k32.CloseHandle(ctypes.c_void_p(h))
    print("affinity pid %d mask %s %s" % (pid, hex(mask), "ok" if ok else "FAILED %d" % ctypes.get_last_error()), flush=True)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--city", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--mods", action="store_true")
    ap.add_argument("--pin", action="store_true")
    ap.add_argument("--days", default="60", help="stop day(s) after load, comma list (mpe2)")
    ap.add_argument("--fix-b8", action="store_true", help="zero SIMDSTR disaster layer obj+0xb8 after its ctor")
    ap.add_argument("--speed", type=int, default=3)
    ap.add_argument("--disasters", type=int, default=-1, help="set SimSettings.bEnableDisasters (prefs+0x86); -1 = leave")
    ap.add_argument("--fire-day", type=int, default=0, help="post a disaster message at day +N under a clock hold")
    ap.add_argument("--disaster-id", default="0x621CDA33", help="disaster type id in the message (SC3U SC3DisasterCmd.obj "
                    "Execute bodies: fire 0x621CDA33 @0x00411ed8, earthquake 0x42963812 @0x0041203a)")
    ap.add_argument("--drain", action="store_true", help="post the event only after the sim queue is empty and idle")
    ap.add_argument("--agent", action="append", default=[], help="extra agent JS appended to twin.js (mphash: "
                    "re/tools/mphash/mphash.js)")
    ap.add_argument("--xcfg", default="", help="JSON object merged into the agent cfg, e.g. '{\"mphash\": {...}}'")
    ap.add_argument("--trace", action="store_true", help="count time/rand import callers on the clock thread")
    ap.add_argument("--gap", type=float, default=25)
    ap.add_argument("--games", type=int, default=2)
    ap.add_argument("--timeout", type=float, default=900)
    ap.add_argument("--env", action="append", default=[], help="extra NAME=VALUE for the games")
    ap.add_argument("--actions", default="", help="E3 (mpe2): JSON {day, steps:[...], journal, record}; tool steps "
                    "run by re/tools/mpe2/e3.js inside a clock hold on a drained sim queue")
    ap.add_argument("--replay", action="store_true", help="E3: only the first game runs the steps (recording what reached "
                    "the tools); the others replay that record")
    ap.add_argument("--extra-save", default="", help="mpmods: extra stop + save for one game only, 'A:30,A:200' "
                    "(tests that a save on one peer leaves its sim unchanged); compared days stay --days")
    ap.add_argument("--affinity", default="", help="CPU affinity for each game, set before it runs: a hex mask, "
                    "'ecores' / 'pcores' (lowest / highest EfficiencyClass, hybrid CPUs) or empty = OS default")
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
    act = json.load(open(a.actions, encoding="utf-8")) if a.actions else None
    if act:
        for st in act["steps"]:
            if isinstance(st.get("cmd"), str):
                st["cmd"] = int(st["cmd"], 16)
        events.append({"name": "e3", "day": act["day"], "action": True, "steps": act["steps"]})
    stops = sorted(int(x) for x in str(a.days).split(",") if x.strip())
    extra = {}
    for x in str(a.extra_save).split(","):
        if x.strip():
            g_, d_ = x.split(":")
            extra.setdefault(g_.strip(), []).append(int(d_))
    multi = len(stops) > 1 or bool(extra)
    cfg = {"pin": a.pin, "days": stops[-1], "stops": stops if multi else None, "fixB8": a.fix_b8, "speed": a.speed, "disasters": a.disasters, "events": events,
           "traceTime": a.trace, "drain": a.drain, **(json.loads(a.xcfg) if a.xcfg else {}),
           "e3": {"journal": bool(act and act.get("journal")), "record": bool(act and (act.get("record") or a.replay)),
                  "verbose": bool(act and act.get("verbose"))}}
    json.dump({"args": vars(a), "cfg": cfg, "env": env}, open(os.path.join(out, "run.json"), "w"), indent=1)

    cpuset = cpu_sets()
    aff = affinity_mask(a.affinity, cpuset)
    if a.affinity and not aff:
        print("affinity %r gives no CPUs (cpu sets %s)" % (a.affinity, cpuset)); return 2
    dev = frida.get_local_device()
    js = open(os.path.join(HERE, "twin.js"), encoding="utf-8").read()
    if act:                                              # E3: the tool-step agent rides on twin.js
        js += "\n" + open(os.path.join(HERE, "..", "mpe2", "e3.js"), encoding="utf-8").read()
    for agent_js in a.agent:                                # mphash (12-03): agents that ride on twin.js globals
        js += "\n" + open(agent_js, encoding="utf-8").read()
    names = "ABCDEFGH"[:a.games]
    games = {}
    save_lock = threading.Lock()
    total = a.games * (2 + 2 * len(stops)) + len(stops) + 1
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
            envg["SC3RESIZE_LOG"] = os.path.join(gdir, "sc3resize.log")      # mpmods: per-game LMBUFF / LOTGROW lines
            envg["SC3SIMRUN_LOG"] = os.path.join(gdir, "sc3simrun.log")
        pid = dev.spawn([exe, city], cwd=os.path.join(tree, "Apps"), env=envg)
        g["pid"] = pid
        if aff:
            set_affinity(pid, aff)
        sess = dev.attach(pid)
        scr = sess.create_script(js)

        def on_msg(m, data, g=g):
            if m["type"] == "send":
                p = m["payload"]
                if p.get("t") == "qchunk":                # mpquake: streamed quake.js rows -> <game>/q_<kind>.jsonl
                    for kind in ("rng", "tile", "fire", "occ"):
                        rows = p.get(kind) or []
                        if rows:
                            with open(os.path.join(g["dir"], "q_%s.jsonl" % kind), "a", encoding="utf-8") as qf:
                                qf.write("".join(json.dumps(r) + "\n" for r in rows))
                    return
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

        def on_detached(*args, g=g):                       # mpquake: a game that died ends its waits at once
            reason = args[0] if args else "?"
            crash = args[1] if len(args) > 1 else None
            with g["cv"]:
                g["dead"] = "%s %s" % (reason, getattr(crash, "summary", "") if crash else "")
                g["cv"].notify_all()
            g["log"].write("DETACHED %s\n" % g["dead"]); g["log"].flush()

        sess.on("detached", on_detached)
        scr.load()
        cfgg = json.loads(json.dumps(cfg))
        g["stops"] = sorted(set(stops + extra.get(n, [])))
        if multi:
            cfgg["stops"] = g["stops"]
        if act and a.replay and i > 0:                   # replay: the later games wait for game A's record
            for e in cfgg["events"]:
                if e.get("action"):
                    e["steps"] = None
                    e["replay"] = True
        scr.exports_sync.init(cfgg)
        dev.resume(pid)
        g["sess"], g["scr"] = sess, scr
        games[n] = g
        say(n, "SPAWNED pid %d" % pid)

    def wait(g, t, timeout):
        end = time.time() + timeout
        with g["cv"]:
            while t not in g["ev"]:
                if g.get("dead"):
                    return None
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
            if act and a.replay and n != names[0]:
                threading.Thread(target=hand_record, args=(g,), daemon=True).start()
            gst = g["stops"]
            for si, k in enumerate(gst):
                st = wait(g, "stopped:%d" % k, a.timeout)
                if not st:
                    say(n, "FAIL no stop +%d (state %s)" % (k, safe_state(g))); return
                say(n, "STOPPED day %d (+%d)" % (st["day"], st["k"]))
                if n == names[0] and si == 0:
                    try:
                        host_info(g["scr"].exports_sync.modules())
                    except Exception as e:  # noqa: BLE001
                        print("host.json failed %r" % e, flush=True)
                time.sleep(2)
                with save_lock:
                    sdir = os.path.join(g["dir"], "d%d" % k) if multi else g["dir"]
                    os.makedirs(sdir, exist_ok=True)
                    path = os.path.join(sdir, "twin.sc3")
                    if os.path.exists(path):
                        os.remove(path)
                    g["ev"].pop("saved", None)
                    g["scr"].exports_sync.save(path)
                    sv = wait(g, "saved", 120)
                    say(n, "SAVED +%d %s" % (k, sv["r"] if sv else "TIMEOUT"))
                if si + 1 < len(gst):
                    g["ev"].pop("released", None)
                    g["scr"].exports_sync.release()
                    if not wait(g, "released", 60):
                        say(n, "FAIL no release after +%d" % k); return
            rep = g["scr"].exports_sync.report()
            json.dump(rep, open(os.path.join(g["dir"], "report.json"), "w"), indent=1)
            if a.agent:                                  # mpquake: quake.js / fix.js reports
                try:
                    json.dump(g["scr"].exports_sync.xreport(), open(os.path.join(g["dir"], "xreport.json"), "w"))
                except Exception as e:  # noqa: BLE001
                    print("xreport failed %r" % e, flush=True)
            if act:
                json.dump(g["scr"].exports_sync.e3report(), open(os.path.join(g["dir"], "e3.json"), "w"), indent=1)
        except Exception as e:  # noqa: BLE001
            say(n, "FAIL %r" % e)
        finally:
            try:
                dev.kill(g["pid"])                       # only the PID this script spawned (before detach: a
            except Exception:                            # detach from a mods game hung once, mods_run2_pin)
                pass

    def hand_record(g):
        """E3 replay: wait for game A's e3done (what its tool calls received), turn it into steps, give them to g."""
        ev = wait(games[names[0]], "e3done", a.timeout)
        if not ev:
            print("replay: game A never finished its steps", flush=True)
            return
        steps = []
        for r in ev["rec"]:
            if r["tool"] == "zone":
                steps.append({"kind": "zone", "cmd": ZT2CMD[r["zt"]], "rect6": r["rect"]})
            elif r["tool"] == "bulldoze":
                steps.append({"kind": "bulldoze", "cmd": 0x10002006, "rect6": r["rect"]})
            elif r["tool"] == "road":
                steps.append({"kind": "road", "net": r["net"], "cost": r["cost"], "cells": r["cells"]})
        json.dump({"record": ev["rec"], "steps": steps}, open(os.path.join(out, "record.json"), "w"), indent=1)
        print("replay: %d record(s) from A -> %d step(s) for %s" % (len(ev["rec"]), len(steps), g["name"]), flush=True)
        g["scr"].exports_sync.e3replay(steps)

    def safe_state(g):
        try:
            return json.dumps(g["scr"].exports_sync.state())
        except Exception as e:  # noqa: BLE001
            return repr(e)

    def host_info(mods):
        def real(p):                                     # the game is 32-bit: its System32 is SysWOW64 (WOW64 redirection)
            win = os.environ.get("SystemRoot", "C:/Windows")
            s32 = os.path.join(win, "System32").lower()
            if p.lower().startswith(s32 + os.sep) and platform.architecture()[0] == "64bit":
                return os.path.join(win, "SysWOW64", p[len(s32) + 1:])
            return p

        def sha(p):
            try:
                return hashlib.sha256(open(p, "rb").read()).hexdigest()
            except Exception as e:  # noqa: BLE001
                return "unreadable %r" % e
        cpu = ""
        try:
            import winreg
            k = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, "HARDWARE/DESCRIPTION/System/CentralProcessor/0".replace("/", chr(92)))
            cpu = winreg.QueryValueEx(k, "ProcessorNameString")[0].strip()
        except Exception:  # noqa: BLE001
            pass
        reg = {}
        try:                                             # app init 0x0040586a reads Language here (32-bit view)
            import winreg
            bs = chr(92)
            for hive, hn in ((winreg.HKEY_LOCAL_MACHINE, "HKLM"), (winreg.HKEY_CURRENT_USER, "HKCU")):
                path = bs.join(["Software", "Electronic Arts", "Maxis", "SimCity 3000 Unlimited"])
                try:
                    kk = winreg.OpenKey(hive, path, 0, winreg.KEY_READ | winreg.KEY_WOW64_32KEY)
                except OSError:
                    reg[hn] = "absent"; continue
                vals, i = {}, 0
                while True:
                    try:
                        nm, v, t = winreg.EnumValue(kk, i)
                    except OSError:
                        break
                    vals[nm] = v if isinstance(v, (int, str)) else repr(v)
                    i += 1
                reg[hn] = vals
        except Exception as e:  # noqa: BLE001
            reg["error"] = repr(e)
        try:
            import ctypes
            lcid = ctypes.windll.kernel32.GetUserDefaultLCID()
        except Exception:  # noqa: BLE001
            lcid = -1
        info = {"registry": reg, "user_lcid": hex(lcid), "affinity": a.affinity, "affinity_mask": hex(aff or 0), "cpu_sets": cpuset, "host": platform.node(), "cpu": cpu, "cpus": os.cpu_count(), "windows": platform.version(),
                "win32_ver": platform.win32_ver(), "python": sys.version, "frida": frida.__version__,
                "modules": [dict(m, file=real(m["path"]), sha256=sha(real(m["path"])),
                                 bytes=os.path.getsize(real(m["path"])) if os.path.exists(real(m["path"])) else -1)
                            for m in mods]}
        json.dump(info, open(os.path.join(out, "host.json"), "w"), indent=1)
        print("host.json: %s, %s, %d modules" % (info["host"], cpu, len(mods)), flush=True)

    th = [threading.Thread(target=run_game, args=(g,)) for g in games.values()]
    for t in th:
        t.start()
    for t in th:
        t.join()
    for k in stops:
        files = [os.path.join(out, n, "d%d" % k if multi else "", "twin.sc3") for n in names]
        if all(os.path.exists(f) for f in files):
            same = all(open(f, "rb").read() == open(files[0], "rb").read() for f in files[1:])
            say("compare +%d" % k, "IDENTICAL" if same else "DIFFERENT")
        else:
            say("compare +%d" % k, "MISSING saves")
    return 0


if __name__ == "__main__":
    sys.exit(main())
