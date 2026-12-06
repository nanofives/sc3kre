"""roadmenu_mp_test.py - ROADMENU in a two-game loopback session (stream roadmenu round 2, 2026-12-06).

The host (A) drags an Avenue and a Boulevard with the real road tool (posted input on its window, panel radio click),
the guest (B) only plays along. Each row of a drag is one vt+0xf0 commit, so sc3mp records one `net` command per row
and both games apply them at the turn boundary. Both games save at boundary 30; the saves are compared with cmpsec
(the camera record 620edfce is view state and may differ).

  py -3.12 re/tools/sc3mp/roadmenu_mp_test.py --tree <dev\\roadmenu\\tree> --inst <dev\\roadmenu\\inst> --out <dir> rm30

Games are spawned as mplan.LoopbackGame (listen bind on 127.0.0.1, no firewall prompt), like verify/lanmp3/work/lb.py.
Prints "[N/M] name PASS|FAIL" per check (mptest.Ctx).
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [HERE, os.path.join(TOOLS, "mplan"), TOOLS]
import mptest as T  # noqa: E402
import mplan  # noqa: E402
import mpturn_test as M  # noqa: E402

T.Game = mplan.LoopbackGame
RD = os.path.join(TOOLS, "roadover_drive.py")
CLI = os.path.join(TOOLS, "sc3io_cli.py")
CITY = M.CITY   # Frankfurt, Germany.sc3: flat free block x 10..31, z 130..141 (tiler scan, networks)


def drive(ctx, pid, city_path, *a):
    env = dict(os.environ, SC3_PID=str(pid), SC3_CITY=city_path)
    r = subprocess.run([sys.executable] + list(a), capture_output=True, text=True, env=env, cwd=ctx.a.out)
    out = (r.stdout + r.stderr).strip().splitlines()
    ctx.say("  %s -> %s" % (" ".join(os.path.basename(x) for x in a[:2]) + " " + " ".join(a[2:]), out[-1] if out else ""))
    return r.returncode


def t_rm30(ctx):
    host_env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1", SC3RESIZE_ROADMENU_LOG="1")
    a = T.host_up(ctx, env=host_env, city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=host_env, city=CITY)   # same SC3RESIZE_* switches: the session's mod-set check compares them
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
    if not ctx.check(ok, "B welcomed"):
        return
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 60, "B running"), "B RUNNING")
    pa = os.path.join(os.path.abspath(ctx.a.out), "rm30_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "rm30_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 30 %s" % pa)
    b.ctl("saveat 30 %s" % pb)
    M.run_script(ctx, {"A": a, "B": b}, [("A", 2, "speed 2")], 4, 300)
    rec0 = M.say_status(ctx, a).get("cmds_recorded", "?")
    city_path = os.path.join(ctx.tree, "Cities", CITY)
    drive(ctx, a.pid, city_path, RD, "cam", "18,136", "3")
    drive(ctx, a.pid, city_path, RD, "tool", "road")
    time.sleep(1.0)
    drive(ctx, a.pid, city_path, RD, "drag", "24,133", "12,133")      # Avenue (start mode 1); right to left, so the press is off the panel
    time.sleep(2.0)
    rec1 = M.say_status(ctx, a).get("cmds_recorded", "?")
    drive(ctx, a.pid, city_path, CLI, "click", "487", "111")          # the panel's "Bulevar (3 filas)" radio
    time.sleep(0.8)
    drive(ctx, a.pid, city_path, RD, "drag", "12,139", "24,139")      # Boulevard
    time.sleep(2.0)
    drive(ctx, a.pid, city_path, RD, "key", "0x1B")
    rec2 = M.say_status(ctx, a).get("cmds_recorded", "?")
    ctx.say("host commands recorded: %s before, %s after the avenue, %s after the boulevard" % (rec0, rec1, rec2))
    try:
        ctx.check(int(rec1) - int(rec0) == 2 and int(rec2) - int(rec1) == 3, "one net command per row (2 + 3)")
    except ValueError:
        ctx.check(False, "cmds_recorded readable")
    ok = M.run_script(ctx, {"A": a, "B": b}, [], 30, 900)
    ctx.check(ok, "ran to day 30")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 30")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 30")
    time.sleep(2)
    M.final_checks(ctx, a, b, 30, "rm30")
    res = M.compare_saves(ctx, pa, pb, "rm30")
    if res:
        ctx.check(res[0], "rm30: saves at boundary 30 equal (byte-identical, or only the camera record differs)")


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    ctx = T.Ctx(a, "roadmenu_mp")
    try:
        for t in a.tests:
            {"rm30": t_rm30}[t](ctx)
    finally:
        ctx.finish()


if __name__ == "__main__":
    main()
