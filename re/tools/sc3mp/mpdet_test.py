"""mpdet_test.py - live tests of sc3mp_det.c (stream mpdet, 2026-12-03): two games on one PC, host + guest through the
real session, determinism done by the DLL (no Frida). Reuses mpturn_test.py's session / script / save helpers.

  py -3.12 re/tools/sc3mp/mpdet_test.py --tree <dev\\mpdet\\tree> --inst <dev\\mpdet\\inst> --out <verify\\mpdet\\x> <test> [...]
tests:
  quiet365  no player command but speed: both games save at boundary 365; hashes equal every boundary; the saves are
            compared byte for byte (no masking)
  quake     earthquake (0x42963812, lockstep) from the host at day 10; saves at 60 equal
  fire      fire (0x621CDA33, lockstep) at day 10; saves at 60 equal
  toxic     toxic cloud (0x22963800, lockstep); saves at 60 equal
  tornado   tornado (0x02963821, host-only) from the host at day 10: the guest skips it, mismatches are expected, the
            host resyncs when it is over; both save equal at boundary 30 of the new epoch

Both games run with SC3MODS_LOCKSTEP=0 in their environment unless --env says otherwise, so the mods' lockstep state
comes from the session's live switch (mp_det_begin -> <mod>_lockstep_set), not from the start-time variable.
Prints one "[N/M] name PASS|FAIL" line per test.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mptest as T  # noqa: E402
import mpturn_test as MT  # noqa: E402

MT.ENV["SC3MODS_LOCKSTEP"] = "0"


def strict_compare(ctx, pa, pb, name):
    res = MT.compare_saves(ctx, pa, pb, name)
    if not res:
        return False
    same = T.same_bytes(pa, pb)
    ctx.say("%s: byte-identical: %s" % (name, same))
    return same


def run_to_save(ctx, a, b, script, day, name, timeout=1800):
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat %d %s" % (day, pa))
    b.ctl("saveat %d %s" % (day, pb))
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "B": b}, script, day, timeout)
    ctx.say("%d days in %.0f s" % (day, time.time() - t0))
    ctx.check(ok, "%s: ran to day %d" % (name, day))
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "%s: A saved at %d" % (name, day))
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "%s: B saved at %d" % (name, day))
    time.sleep(2)
    a.ctl("detreport")
    b.ctl("detreport")
    time.sleep(1)
    return pa, pb


def t_quiet365(ctx):
    """no commands (speed only) for 365 days: hashes equal every boundary, saves byte-identical with no masking"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa, pb = run_to_save(ctx, a, b, [("A", 2, "speed 4")], 365, "quiet365", 2400)
    sa, sb = MT.final_checks(ctx, a, b, 365, "quiet365")
    ctx.check(sa.get("resyncs") == "0" and sa.get("epoch") == "1", "quiet365: no resync (epoch %s, resyncs %s)" % (sa.get("epoch"), sa.get("resyncs")))
    ctx.check(int(sa.get("hash_ok", "0")) >= 360, "quiet365: host compared >= 360 boundaries equal (%s)" % sa.get("hash_ok"))
    ctx.check(strict_compare(ctx, pa, pb, "quiet365"), "quiet365: saves at 365 byte-identical")


def _disaster_first(ctx, a, b, did, name):
    """the disaster from the host right away, wait until both applied it, then speed 4 from the guest (a disaster puts the
    city at speed 0 by itself: SetDisasterActive SIMCITY 0x100072d8, 12 real minutes per game day)"""
    a.ctl("disaster %s" % did)
    rx = r"APPLY> [^\r\n]*(0x6373D4E2|disaster 0x)[^\r\n]*"
    ok_a = a.wait_log(rx, 180, "applied A")
    ok_b = b.wait_log(rx, 180, "applied B")
    ctx.check(ok_a, "%s: the disaster command was applied on the host" % name)
    ctx.check(ok_b, "%s: the disaster command was applied on the guest" % name)
    b.ctl("speed 4")


def _lockstep_disaster(ctx, did, name):
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    days = int(os.environ.get("MPDET_DAYS", "60"))
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat %d %s" % (days, pa))
    b.ctl("saveat %d %s" % (days, pb))
    _disaster_first(ctx, a, b, did, name)
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "B": b}, [], days, 2400)
    ctx.say("to day %d in %.0f s" % (days, time.time() - t0))
    ctx.check(ok, "%s: ran to day %d" % (name, days))
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "%s: A saved at %d" % (name, days))
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "%s: B saved at %d" % (name, days))
    time.sleep(2)
    a.ctl("detreport")
    b.ctl("detreport")
    time.sleep(1)
    sa, sb = MT.final_checks(ctx, a, b, days, name)
    ctx.check(sa.get("resyncs") == "0" and sa.get("epoch") == "1", "%s: no resync (epoch %s, resyncs %s)" % (name, sa.get("epoch"), sa.get("resyncs")))
    ctx.check(int(sa.get("hash_ok", "0")) >= days, "%s: host compared >= %d boundaries equal (%s)" % (name, days, sa.get("hash_ok")))
    ctx.check(strict_compare(ctx, pa, pb, name), "%s: saves at %d byte-identical" % (name, days))


def t_quake(ctx):
    """earthquake (lockstep) right after the start, equal at 60 (MPDET_DAYS)"""
    _lockstep_disaster(ctx, "42963812", "quake")


def t_fire(ctx):
    """fire (lockstep) right after the start, equal at 60 (MPDET_DAYS)"""
    _lockstep_disaster(ctx, "621CDA33", "fire")


def t_toxic(ctx):
    """toxic cloud (lockstep) right after the start, equal at 60 (MPDET_DAYS)"""
    _lockstep_disaster(ctx, "22963800", "toxic")


def t_tornado(ctx):
    """tornado host-only right after the start: guest skips it, host resyncs when it is over, equal at 30 of the new epoch"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    _disaster_first(ctx, a, b, "02963821", "tornado")
    ctx.check(b.wait_log(r"APPLY> [^\r\n]*host only, this PC waits[^\r\n]*", 30, "guest skipped"), "tornado: the guest skipped it")
    ctx.check(a.wait_log(r"TURN> resync requested: host-only disaster[^\r\n]*", 900, "over"), "tornado: host saw it end and asked for a resync")
    ctx.check(a.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None), 300, "A epoch 2"), "tornado: A running epoch 2")
    ctx.check(b.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None), 120, "B epoch 2"), "tornado: B running epoch 2")
    k = max(MT.tday(a.status()), MT.tday(b.status())) + 30   # the games run on while the test waits
    pa, pb = run_to_save(ctx, a, b, [], k, "tornado")
    sa, sb = MT.final_checks(ctx, a, b, k, "tornado")
    ctx.check(strict_compare(ctx, pa, pb, "tornado"), "tornado: saves 30 days into epoch 2 byte-identical")


def t_resync2(ctx):
    """two resyncs back to back (mplan #3: a host reload ~600 ms after the previous load FAILED): poke the guest at 12,
    poke again as soon as epoch 2 runs, play on; both reloads must succeed and the last epoch must be identical"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    MT.run_script(ctx, {"A": a, "B": b}, [("B", 12, "poke")], 13, 600)
    ctx.check(a.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", None, "PRESTART"), 240, "A epoch 2"), "resync2: epoch 2 runs")
    b.ctl("poke")
    ok3 = a.wait(lambda st: st.get("epoch") == "3" and st.get("turn_state") not in ("OFF", None, "PRESTART"), 240, "A epoch 3")
    ctx.check(ok3, "resync2: the second resync reloaded (epoch 3 runs)")
    ctx.check(not a.wait_log(r"host reload of its own save: FAILED", 1, "reload failed"), "resync2: no host reload FAILED")
    if not ok3:
        return
    k = max(MT.tday(a.status()), MT.tday(b.status())) + 20
    pa, pb = run_to_save(ctx, a, b, [], k, "resync2")
    sa, sb = MT.final_checks(ctx, a, b, k, "resync2")
    ctx.check(strict_compare(ctx, pa, pb, "resync2"), "resync2: saves 20 days into epoch 3 byte-identical")


TESTS = {"quiet365": t_quiet365, "quake": t_quake, "fire": t_fire, "toxic": t_toxic, "tornado": t_tornado, "resync2": t_resync2}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30320)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("--mods", default=None, help="SC3MODS_LIST for both games, e.g. sc3winonly.dll;sc3mp.dll (default: every mod)")
    a = ap.parse_args()
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
    if a.mods:
        MT.ENV["SC3MODS_LIST"] = a.mods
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
