"""mpturn_test.py - live tests of the sc3mp.dll turn engine (stream mpturn, 2026-12-03): two games on one PC, host +
guest through the real session (sc3mp_ctl_<pid>.txt), commands made through the game's own tools in BOTH games.

  py -3.12 re/tools/sc3mp/mpturn_test.py --tree <dev\\mpturn\\tree> --inst <dev\\mpturn\\inst> --out <verify\\mpturn> <test> [...]
tests:
  two60   both mayors build (zone, road, plop, bulldoze, budget, ordinance, speed) during 60 game days; every boundary's
          hash compared by the host; both games save at boundary 60; the saves are compared section by section
  resync  run, poke one byte (the guest's funds) at day 12, expect the host to see the mismatch, RESYNC, reload; play
          goes on (commands from both again) and both save equal at boundary 40 of the new epoch
  pause   pause as a command (from the guest), build in both games while paused (sub-turns), resume, save equal at 30

Uses mptest.py's Game / Ctx (one mods-folder copy per game, 16 s between game starts, only our PIDs are killed).
Prints one "[N/M] name PASS|FAIL" line per test. Env of both games: SC3MODS_LOCKSTEP=1 (mpmods), SC3MP_TEST=1.
"""
import argparse
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mptest as T  # noqa: E402

CITY = os.environ.get("MPTURN_CITY", "Frankfurt, Germany.sc3")   # mphash1024: e.g. "Europolis 1024.sc3"
BASE = "Frankfurt, Germany"
ENV = {"SC3MODS_LOCKSTEP": "1", "SC3MP_TEST": "1", "SC3MP_HASHDUMP": ""}
CMPSEC = os.path.join(HERE, "..", "mpe1", "cmpsec.py")

# the game's own tools (mpcmds p0 / p1 / p2): (game, day, ctl line)
SCRIPT60 = [
    ("A", 2, "speed 4"),
    ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"),          # residential low zone
    ("B", 5, "road 1 166 10 171 10"),                               # road drag commit
    ("B", 8, "tool SIMGEOM.DLL 970f 10006201 131 7"),               # police station
    ("A", 10, "tool SIMGEOM.DLL 8ee8 10002006 167 12 169 14"),      # bulldozer
    ("B", 12, "funding a2963983 80"),                               # department funding slider
    ("A", 14, "ordinance a0d07129 1"),                              # ordinance on
    ("A", 16, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28"),       # commercial low
    ("B", 16, "tool SIMRCI.DLL b7d0 10003301 144 24 148 28"),       # industrial low
    ("B", 20, "tool SIMGEOM.DLL 970f 10006601 214 66"),             # small park
    ("A", 25, "road 1 172 5 172 20"),
    ("B", 30, "bond 10000"),
    ("A", 33, "tool SIMRCI.DLL b7d0 10003007 175 25 176 26"),       # dezone
    ("B", 40, "road 1 144 23 150 23"),
]


def say_status(ctx, g):
    st = g.status()
    keys = ["state", "turn_state", "epoch", "boundary", "turn_day", "turns", "cmds_recorded", "cmds_applied", "hash_ok",
            "hash_bad", "hash_last", "hash_ms_avg", "resyncs", "paused", "hold_ms_max", "seed_calls", "mismatch"]
    ctx.say("%s: %s" % (g.tag, " ".join("%s=%s" % (k, st.get(k, "?")) for k in keys)))
    return st


def tday(st):
    try:
        return int(st.get("turn_day", "-1"))
    except ValueError:
        return -1


def session_up(ctx):
    a = T.host_up(ctx, env=ENV, city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=ENV, city=CITY)
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
    if not ctx.check(ok, "B welcomed"):
        return a, b
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running + turns"), "A RUNNING with turns")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 60, "B running + turns"), "B RUNNING with turns")
    return a, b


def run_script(ctx, games, script, until_day, timeout):
    """issue each ctl line when its game's turn_day reaches its day; returns when every game reached until_day"""
    todo = list(script)
    t0 = time.time()
    last = 0
    while time.time() - t0 < timeout:
        sts = {t: g.status() for t, g in games.items()}
        for item in list(todo):
            tag, day, line = item
            if sts[tag].get("turn_state") in (None, "OFF", "PRESTART") or sts[tag].get("state") != "RUNNING":
                continue   # between epochs (resync) or before the clock runs: a line now would be refused
            if tday(sts[tag]) >= day:
                games[tag].ctl(line)
                todo.remove(item)
        if time.time() - last > 15:
            last = time.time()
            for g in games.values():
                say_status(ctx, g)
        if not todo and all(tday(s) >= until_day or s.get("turn_state") == "STOPPED" for s in sts.values()):
            return True
        if not all(g.alive() for g in games.values()):
            ctx.say("a game exited")
            return False
        time.sleep(0.3)
    ctx.say("TIMEOUT in run_script, %d step(s) left" % len(todo))
    return False


def compare_saves(ctx, pa, pb, name):
    ok = os.path.exists(pa) and os.path.exists(pb)
    if not ctx.check(ok, "%s: both saves written" % name):
        return False
    same = T.same_bytes(pa, pb)
    r = subprocess.run([sys.executable, CMPSEC, pa, pb], capture_output=True, text=True, timeout=300)
    tail = "\n".join(r.stdout.strip().splitlines()[-25:])
    ctx.say("cmpsec %s:\n%s" % (name, tail))
    # the SIMSPR camera record 620edfce is view state, not sim state (mpcmds: a UI tool path can move the camera)
    lines = [l for l in r.stdout.splitlines() if l.startswith("RECORD ") or l.startswith("SECTION ")]
    sim_equal = all(l.startswith("RECORD 620edfce:") for l in lines)
    if not same:
        ctx.say("%s: bytes differ; only the camera record differs: %s" % (name, sim_equal))
    return same or sim_equal, r.stdout


def final_checks(ctx, a, b, k, name):
    sa, sb = say_status(ctx, a), say_status(ctx, b)
    ctx.check(sa.get("hash_last") == sb.get("hash_last"), "%s: last boundary hash equal (%s / %s)" % (name, sa.get("hash_last"), sb.get("hash_last")))
    ctx.check(sa.get("hash_bad") == "0", "%s: host saw no hash mismatch after the last start (hash_bad %s, hash_ok %s)" % (name, sa.get("hash_bad"), sa.get("hash_ok")))
    ctx.check(sa.get("cmds_applied") == sb.get("cmds_applied"), "%s: both applied the same number of commands (%s / %s)" % (name, sa.get("cmds_applied"), sb.get("cmds_applied")))
    return sa, sb


def t_two60(ctx):
    """two mayors build through the game's tools for 60 game days; hashes equal every boundary; saves equal at 60"""
    a, b = session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "two60_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "two60_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 60 %s" % pa)
    b.ctl("saveat 60 %s" % pb)
    t0 = time.time()
    ok = run_script(ctx, {"A": a, "B": b}, SCRIPT60, 60, 1500)
    ctx.say("60 days in %.0f s" % (time.time() - t0))
    ctx.check(ok, "script ran to day 60")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 60")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 60")
    time.sleep(2)
    sa, sb = final_checks(ctx, a, b, 60, "two60")
    ctx.check(int(sa.get("hash_ok", "0")) >= 55, "two60: host compared >= 55 boundaries equal (%s)" % sa.get("hash_ok"))
    ctx.check(int(sa.get("cmds_applied", "0")) >= len(SCRIPT60), "two60: %s commands applied (script %d)" % (sa.get("cmds_applied"), len(SCRIPT60)))
    res = compare_saves(ctx, pa, pb, "two60")
    if res:
        same, out = res
        ctx.check(same, "two60: saves at boundary 60 equal (byte-identical, or only the camera record differs)")


def t_resync(ctx):
    """forced mismatch: poke the guest's funds; the host sees it, RESYNC, reload, play goes on equal"""
    a, b = session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    script = [("A", 2, "speed 4"), ("A", 4, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"), ("B", 6, "road 1 166 10 171 10"),
              ("B", 12, "poke")]
    ok = run_script(ctx, {"A": a, "B": b}, script, 14, 600)
    ctx.check(ok, "ran to day 14 with the poke at 12")
    ctx.check(a.wait_log(r"HASH> MISMATCH [^\r\n]*", 60, "mismatch"), "host saw the hash mismatch")
    ctx.check(a.wait_log(r"TURN> RESYNC at boundary [^\r\n]*", 60, "resync"), "host started the resync")
    ctx.check(b.wait_log(r"TURN> RESYNC from the host[^\r\n]*", 60, "guest resync"), "guest got RESYNC")
    ctx.check(a.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None), 240, "A epoch 2"), "A running epoch 2")
    ctx.check(b.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None), 120, "B epoch 2"), "B running epoch 2")
    pa = os.path.join(os.path.abspath(ctx.a.out), "resync_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "resync_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 40 %s" % pa)
    b.ctl("saveat 40 %s" % pb)
    script2 = [("A", 2, "speed 4"), ("B", 5, "tool SIMGEOM.DLL 970f 10006201 131 7"), ("A", 8, "road 1 172 5 172 20"),
               ("B", 15, "funding a2963983 80"), ("A", 20, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28")]
    ok = run_script(ctx, {"A": a, "B": b}, script2, 40, 900)
    ctx.check(ok, "epoch 2 ran to day 40")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 40")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 40")
    time.sleep(2)
    sa, sb = final_checks(ctx, a, b, 40, "resync")
    res = compare_saves(ctx, pa, pb, "resync")
    if res:
        ctx.check(res[0], "resync: saves at boundary 40 of epoch 2 identical")


def t_pause(ctx):
    """pause as a command; both build while paused (sub-turns); resume; equal at 30"""
    a, b = session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "pause_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "pause_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 30 %s" % pa)
    b.ctl("saveat 30 %s" % pb)
    ok = run_script(ctx, {"A": a, "B": b}, [("A", 2, "speed 4"), ("B", 8, "pause")], 9, 300)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused by B's command")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    sa, sb = say_status(ctx, a), say_status(ctx, b)
    ctx.check(sa.get("boundary") == sb.get("boundary"), "both paused at the same boundary (%s / %s)" % (sa.get("boundary"), sb.get("boundary")))
    a.ctl("tool SIMRCI.DLL b7d0 10003101 166 5 171 9")
    b.ctl("road 1 166 10 171 10")
    time.sleep(6)
    sa, sb = say_status(ctx, a), say_status(ctx, b)
    ctx.check(sa.get("cmds_applied") == sb.get("cmds_applied") and int(sa.get("cmds_applied", "0")) >= 4, "both applied the paused commands (%s / %s)" % (sa.get("cmds_applied"), sb.get("cmds_applied")))
    ctx.check(sa.get("turn_day") == sb.get("turn_day"), "no day passed while paused (%s / %s)" % (sa.get("turn_day"), sb.get("turn_day")))
    a.ctl("resume")
    ok = run_script(ctx, {"A": a, "B": b}, [], 30, 600)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 30")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 30")
    time.sleep(2)
    final_checks(ctx, a, b, 30, "pause")
    res = compare_saves(ctx, pa, pb, "pause")
    if res:
        ctx.check(res[0], "pause: saves at 30 identical")


TESTS = {"two60": t_two60, "resync": t_resync, "pause": t_pause}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30310)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("--mods", default=None, help="SC3MODS_LIST for both games, e.g. sc3winonly.dll;sc3mp.dll (default: every mod)")
    ap.add_argument("--settle", type=int, default=None, help="SC3MP_SETTLE_MS for both games (prestart settle time)")
    ap.add_argument("--hashdump", action="store_true", help="record bytes of boundaries 1..3 to <out>/hashdump (SC3MP_HASHDUMP)")
    a = ap.parse_args()
    for kv in a.env:
        k, v = kv.split("=", 1)
        ENV[k] = v
    if a.mods:
        # a listed DLL missing from --inst is silently skipped by the loader: without sc3winonly.dll the "stock" games
        # start NOT windowed (mpmodcmd 2026-12-03: sc3dev build does not build sc3winonly). Refuse instead.
        missing = [m for m in a.mods.split(";") if m and not os.path.exists(os.path.join(a.inst, m))]
        if missing:
            sys.exit("--mods names DLLs that are not in --inst: %s (build them first, e.g. build_mod.ps1 -Mod sc3winonly)" % missing)
        ENV["SC3MODS_LIST"] = a.mods
    if a.settle is not None:
        ENV["SC3MP_SETTLE_MS"] = str(a.settle)
    if a.hashdump:
        ENV["SC3MP_HASHDUMP"] = os.path.abspath(os.path.join(a.out, "hashdump"))
    names = list(TESTS) if a.tests == ["all"] else a.tests
    res = []
    for i, n in enumerate(names, 1):
        ctx = T.Ctx(a, n)
        ctx.say("TEST %s: %s" % (n, TESTS[n].__doc__))
        try:
            TESTS[n](ctx)
        except Exception as e:
            import traceback
            ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
        ok = ctx.finish()
        res.append((n, ok))
        print("[%d/%d] %s %s" % (i, len(names), n, "PASS" if ok else "FAIL"), flush=True)
        time.sleep(T.START_GAP)
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
