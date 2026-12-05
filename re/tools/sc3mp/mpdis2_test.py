"""mpdis2_test.py - disasters in two-game sessions (stream mpdis2, 2026-12-05). Host + guest through the real session,
determinism by sc3mp.dll (no Frida), on top of mpdet_test.py / mpturn_test.py.

  py -3.12 re/tools/sc3mp/mpdis2_test.py --tree <dev\\mpdis2\\tree> --inst <dev\\mpdis2\\inst> --out <verify\\mpdis2\\x> <test> [...]

tests (a disaster name runs that disaster from the host at the first boundary it can, then speed 4 from the guest):
  whirlpool locusts debris smite tornado riot ufo earthquake fire toxic
            lockstep check: every boundary's hash compared by the host, saves at MPDIS_DAYS (60) compared byte for byte.
            --force lockstep runs a host-only disaster in lockstep anyway (SC3MP_DIS_FORCE, measurement); --no-resync
            (SC3MP_AUTO_RESYNC=0) keeps a divergence to the end so the first mismatch and the save diff are both seen
  random    random disasters in a session: the host's disaster preference on, the guest's off; START carries the host's
            value. Runs MPDIS_RANDOM_DAYS (365) and reports every disaster the sim started, the mode it ran in and whether
            the hashes stayed equal (resyncs allowed only after a host-only one)
Prints one "[N/M] name PASS|FAIL" line per test.
"""
import argparse
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mptest as T  # noqa: E402
import mpturn_test as MT  # noqa: E402
import mpdet_test as DT  # noqa: E402

MT.ENV["SC3MODS_LOCKSTEP"] = "0"
MT.ENV["SC3MP_TEST_DISSPEED"] = "1"

IDS = {"fire": "621CDA33", "tornado": "02963821", "earthquake": "42963812", "riot": "4296380E", "ufo": "E2963828",
       "toxic": "22963800", "whirlpool": "13873254", "locusts": "13873255", "debris": "13873256", "smite": "13873257"}


DISRX = DT.__dict__.get("DISRX") or "APPLY> [^\\r\\n]*(0x6373D4E2|disaster 0x)[^\\r\\n]*"


def first_mismatch(g):
    m = re.search(r"HASH> (MISMATCH|mismatch during the host-only[^:]*:) ([^\r\n]*)", g.log())
    return m.group(2)[:300] if m else None


def instances(g):
    """the last DET report line of a game (instances numbered since begin)"""
    ls = [l for l in g.log().splitlines() if "DET> report" in l or "DET> REPORT" in l]
    return ls[-1][:300] if ls else None


def t_disaster(ctx, name):
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    days = int(os.environ.get("MPDIS_DAYS", "60"))
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat %d %s" % (days, pa))
    b.ctl("saveat %d %s" % (days, pb))
    # speed 4 first (a command: applied at the same boundary on both), then the disaster; with SC3MP_TEST_DISSPEED=1
    # (default here) the disaster's slow motion is skipped on every peer, so a long disaster reaches MPDIS_DAYS
    a.ctl("speed 4")
    MT.run_script(ctx, {"A": a, "B": b}, [], 4, 300)
    a.ctl("disaster %s" % IDS[name])
    rx = DISRX
    ctx.check(a.wait_log(rx, 180, "applied A"), "%s: the disaster command was applied on the host" % name)
    ctx.check(b.wait_log(rx, 180, "applied B"), "%s: the disaster command was applied on the guest" % name)
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "B": b}, [], days, 2400)
    ctx.say("to day %d in %.0f s" % (days, time.time() - t0))
    ctx.check(ok, "%s: ran to day %d" % (name, days))
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "%s: A saved at %d" % (name, days))
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "%s: B saved at %d" % (name, days))
    time.sleep(2)
    a.ctl("detreport")
    b.ctl("detreport")
    time.sleep(1.5)
    ctx.say("%s: A %s" % (name, instances(a)))
    ctx.say("%s: B %s" % (name, instances(b)))
    fm = first_mismatch(a)
    ctx.say("%s: first mismatch: %s" % (name, fm))
    sa, sb = MT.final_checks(ctx, a, b, days, name)
    ctx.check(sa.get("resyncs") == "0" and sa.get("epoch") == "1", "%s: no resync (epoch %s, resyncs %s)" % (name, sa.get("epoch"), sa.get("resyncs")))
    ctx.check(fm is None, "%s: no boundary mismatch" % name)
    ctx.check(DT.strict_compare(ctx, pa, pb, name), "%s: saves at %d byte-identical" % (name, days))


def session_up_pref(ctx, a_pref, b_pref):
    """session_up with each game's own random-disaster setting (ctl disflag) set before the host starts"""
    a = T.host_up(ctx, env=MT.ENV, city=MT.CITY)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    a.ctl("disflag %d" % a_pref)
    if os.environ.get("MPDIS_CITYDIS", "1") != "0":
        a.ctl("citydis 1")   # the city's own disasters flag (City Properties), carried to the guest by the city file
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=MT.ENV, city=MT.CITY)
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
    if not ctx.check(ok, "B welcomed"):
        return a, b
    b.ctl("disflag %d" % b_pref)
    time.sleep(1.5)
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running + turns"), "A RUNNING with turns")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 60, "B running + turns"), "B RUNNING with turns")
    return a, b


def lines(g, rx):
    return [l[:240] for l in g.log().splitlines() if re.search(rx, l)]


def t_sim(ctx, name):
    """the disaster started outside the command path at the same boundary on both games (what a random start is): a
    lockstep type stays in lockstep (no resync); a host-only type puts both in host-only mode and the host resyncs"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    days = int(os.environ.get("MPDIS_DAYS", "60"))
    pa = os.path.join(os.path.abspath(ctx.a.out), "sim_%s_A.sc3" % name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "sim_%s_B.sc3" % name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("speed 4")
    MT.run_script(ctx, {"A": a, "B": b}, [], 4, 300)
    k = int(a.status().get("boundary", "4")) + 3
    a.ctl("simdisat %d %s" % (k, IDS[name]))
    b.ctl("simdisat %d %s" % (k, IDS[name]))
    ctx.check(a.wait_log("TEST> simdis: disaster [^ ]+ started", 180, "simdis A"), "%s: started on A at %d" % (name, k))
    ctx.check(b.wait_log("TEST> simdis: disaster [^ ]+ started", 180, "simdis B"), "%s: started on B at %d" % (name, k))
    exp_ho = name in (os.environ.get("MPDIS_HOSTONLY", "riot,ufo").split(","))
    if exp_ho:
        ctx.check(a.wait_log("TURN> the sim started host-only disaster", 120, "auto A"), "%s: A entered host-only mode by itself" % name)
        ctx.check(b.wait_log("TURN> the sim started host-only disaster", 120, "auto B"), "%s: B entered host-only mode by itself" % name)
        ctx.check(a.wait(lambda st: int(st.get("resyncs", "0")) >= 1, 2400, "resync"), "%s: the host resynced once it was over" % name)
        MT.run_script(ctx, {"A": a, "B": b}, [], 2, 300)   # the new epoch runs
    a.ctl("saveat %d %s" % (int(a.status().get("boundary", "0")) + 20, pa))
    b.ctl("saveat %d %s" % (int(a.status().get("boundary", "0")) + 20, pb))
    ok = MT.run_script(ctx, {"A": a, "B": b}, [], 10 ** 6, 2400)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "%s: A saved" % name)
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "%s: B saved" % name)
    for l in lines(a, "DET> disaster instance|TURN> the sim started|RESYNC|HASH> (MISMATCH|mismatch)")[:12]:
        ctx.say("A| " + l)
    sa, sb = MT.final_checks(ctx, a, b, 0, "sim_" + name)
    if not exp_ho:
        ctx.check(sa.get("resyncs") == "0", "%s: lockstep type, no resync (resyncs %s)" % (name, sa.get("resyncs")))
        ctx.check(first_mismatch(a) is None, "%s: no boundary mismatch" % name)
    ctx.check(DT.strict_compare(ctx, pa, pb, "sim_" + name), "%s: saves byte-identical" % name)


def t_random(ctx):
    """random disasters: the host's setting on, the guest's off; START carries the host's value; run MPDIS_RANDOM_DAYS
    and report every disaster instance the sim created, its mode, resyncs, and the final saves"""
    MT.ENV.setdefault("SC3MP_TEST_DISPERIOD", os.environ.get("MPDIS_PERIOD", "3"))   # tornado's first random wait (test only)
    a, b = session_up_pref(ctx, 1, 0)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    ctx.check(a.wait_log(r"DET> random disasters ON for the session \(the host's own", 30, "pref A"), "A: random disasters on (its own)")
    ctx.check(b.wait_log(r"DET> random disasters ON for the session \(the host's START", 30, "pref B"), "B: random disasters on (the host's START)")
    days = int(os.environ.get("MPDIS_RANDOM_DAYS", "500"))
    pa = os.path.join(os.path.abspath(ctx.a.out), "random_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "random_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("speed 4")
    # run by the clock day (a resync restarts the boundary count at 0)
    d0 = int(a.status().get("day", "0"))
    t0 = time.time()
    ok = False
    while time.time() - t0 < 3600:
        sa, sb = a.status(), b.status()
        if int(sa.get("day", "0")) >= d0 + days and int(sb.get("day", "0")) >= d0 + days:
            ok = True
            break
        if not (a.alive() and b.alive()):
            break
        time.sleep(1)
    ctx.check(ok, "ran %d days" % days)
    # r5: a saveat sent after the run reached A two boundaries late at speed 4 (~4 boundaries a second): 40 of margin
    kk = max(int(a.status().get("boundary", "0")), int(b.status().get("boundary", "0"))) + 40
    a.ctl("saveat %d %s" % (kk, pa))
    b.ctl("saveat %d %s" % (kk, pb))
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 600, "A saved"), "random: A saved")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 600, "B saved"), "random: B saved")
    ia = lines(a, "DET> disaster instance|TURN> the sim started|RESYNC")
    ib = lines(b, "DET> disaster instance")
    na = len([l for l in ia if "instance" in l])
    ctx.say("random: A created %d instance(s), B %d" % (na, len(ib)))
    for l in lines(a, "DIS> TEST tornado random period|city's own disasters flag") + lines(b, "city's own disasters flag"):
        ctx.say("| " + l)
    ctx.check(na >= 1 and len(ib) >= 1, "random: the sim started disasters by itself on both (A %d, B %d)" % (na, len(ib)))
    for l in ia[:40]:
        ctx.say("A| " + l)
    sa, sb = MT.final_checks(ctx, a, b, 0, "random")
    ctx.say("random: epoch %s, resyncs %s" % (sa.get("epoch"), sa.get("resyncs")))
    ctx.check(DT.strict_compare(ctx, pa, pb, "random"), "random: saves byte-identical")


def make(name):
    def f(ctx):
        t_disaster(ctx, name)
    f.__doc__ = "%s (0x%s) from the host at the start, hashes every boundary, saves equal at MPDIS_DAYS" % (name, IDS[name])
    return f


def make_sim(name):
    def f(ctx):
        t_sim(ctx, name)
    f.__doc__ = "%s (0x%s) started outside the command path on both games at one boundary (a random start)" % (name, IDS[name])
    return f


TESTS = {n: make(n) for n in IDS}
TESTS.update({"sim_" + n: make_sim(n) for n in IDS})
TESTS["random"] = t_random


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30320)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("--mods", default=None, help="SC3MODS_LIST for both games, e.g. sc3winonly.dll;sc3mp.dll (default: every mod)")
    ap.add_argument("--force", default=None, help="lockstep | hostonly: SC3MP_DIS_FORCE for both games")
    ap.add_argument("--no-resync", action="store_true", help="SC3MP_AUTO_RESYNC=0: keep a divergence to the end")
    a = ap.parse_args()
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
    if a.mods:
        MT.ENV["SC3MODS_LIST"] = a.mods
    if a.force:
        MT.ENV["SC3MP_DIS_FORCE"] = a.force
    if a.no_resync:
        MT.ENV["SC3MP_AUTO_RESYNC"] = "0"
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
