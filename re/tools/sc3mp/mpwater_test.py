"""mpwater_test.py - WATERSEL (2026-12-22): two players with different water colours in one session.

  py -3.12 re/tools/sc3mp/mpwater_test.py --tree <dev\\watersel\\tree> --inst <dev\\watersel\\inst> --out <verify\\watersel\\mp> [--days 30]

Host A runs sc3resize.ini [water] look=deep_ocean, guest B look=river_teal (plus Natural World on in B), both all mods on
(SC3MODS_LOCKSTEP=1), loopback (127.0.0.1, no Frida). The water look lives in sc3resize.ini, which the session check does
not compare: B must join, both run the same city, and the boundary hashes stay equal for --days game days.
Prints one "[N/M] name PASS|FAIL" line per check group.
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


_wait = T.Game.wait


def wait_dump(self, pred, timeout, what):
    """a start without a city after 180 s: memory dump first (frozen start, f1 W)"""
    st = _wait(self, pred, 180 if what == "city loaded" else timeout, what)
    if not st and what == "city loaded" and self.alive():
        sys.path.insert(0, os.path.dirname(HERE))
        import minidump
        fn = os.path.join(os.path.abspath(self.ctx.a.out), "stuck_%d.dmp" % self.pid)
        print("FREEZE: %s pid %d, dump %s %s" % (self.tag, self.pid, fn, minidump.dump(self.pid, fn)), flush=True)
        self.kill()
    return st


T.Game.wait = wait_dump


def water_ini(look, natworld):
    def mut(d):
        with open(os.path.join(d, "sc3resize.ini"), "w") as f:
            f.write("[water]\nlook=%s\n[natworld]\non=%d\n" % (look, natworld))
    return mut


def rlog(g):
    try:
        return open(os.path.join(g.inst, "sc3resize.log"), encoding="latin-1").read()
    except OSError:
        return ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30342)
    ap.add_argument("--days", type=int, default=30)
    a = ap.parse_args()
    ctx = T.Ctx(a, "water")
    ctx.say("TEST water: host deep_ocean, guest river_teal + Natural World; join, then %d days of equal hashes" % a.days)
    n, k = 4, 0
    res = []
    try:
        ia = ctx.clone("A", water_ini("deep_ocean", 0))
        ib = ctx.clone("B", water_ini("river_teal", 1))
        A = T.Game(ctx, "A", city=MT.CITY, env=MT.ENV, inst=ia)
        ok = A.wait(lambda st: st.get("city"), 300, "city loaded")
        if ok:
            A.ctl("host %d Ana" % a.port)
            ok = A.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting")
        ctx.gap()
        B = T.Game(ctx, "B", city=MT.CITY, env=MT.ENV, inst=ib)
        okb = B.wait(lambda st: st.get("city"), 300, "city loaded")
        if okb:
            B.ctl("join 127.0.0.1 %d Beto" % a.port)
        joined = okb and B.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
        k += 1
        good = ctx.check(ok and joined, "B with other water joined (no mismatch refusal)")
        if not joined:
            ctx.say("B status: %s" % B.status())
        print("[%d/%d] join PASS" % (k, n) if good else "[%d/%d] join FAIL" % (k, n), flush=True)
        res.append(good)
        A.ctl("start")
        ra = A.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running")
        rb = B.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 90, "B running")
        k += 1
        good = ctx.check(ra and rb, "both RUNNING with turns")
        print("[%d/%d] running %s" % (k, n, "PASS" if good else "FAIL"), flush=True)
        res.append(good)
        MT.run_script(ctx, {"A": A, "B": B}, [("A", 1, "speed 4"), ("B", a.days, "pause")], a.days, 1800)
        pa_ = A.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused")
        pb_ = B.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused")
        time.sleep(3)
        k += 1
        sa, sb = MT.say_status(ctx, A), MT.say_status(ctx, B)
        good = bool(pa_ and pb_ and MT.tday(sa) >= a.days and sa.get("boundary") == sb.get("boundary")
                    and sa.get("hash_last") == sb.get("hash_last") and sa.get("hash_bad") == "0" and int(sa.get("hash_ok", "0")) >= a.days
                    and sa.get("resyncs", "0") == "0" and sb.get("resyncs", "0") == "0")
        ctx.check(good, "paused at day %s / %s, boundary %s / %s, hash %s / %s, host hash_ok %s hash_bad %s, resyncs %s / %s" % (
            sa.get("turn_day"), sb.get("turn_day"), sa.get("boundary"), sb.get("boundary"), sa.get("hash_last"), sb.get("hash_last"),
            sa.get("hash_ok"), sa.get("hash_bad"), sa.get("resyncs"), sb.get("resyncs")))
        print("[%d/%d] hashes %d days %s (day %s, A %s / B %s, %s boundaries checked, %s bad)" % (k, n, a.days, "PASS" if good else "FAIL",
              sa.get("turn_day"), sa.get("hash_last"), sb.get("hash_last"), sa.get("hash_ok"), sa.get("hash_bad")), flush=True)
        res.append(good)
        k += 1
        la, lb = rlog(A), rlog(B)
        wa = re.findall(r"WATERSEL> look now (\S+)", la)
        wb = re.findall(r"WATERSEL> look now (\S+)", lb)
        pa = len(re.findall(r"WATERSEL> palette \d: water deep_ocean written", la))
        pb = len(re.findall(r"WATERSEL> palette \d: water river_teal written", lb))
        nb = len(re.findall(r"NATWORLD> palette \d written", lb))
        good = ctx.check(wa[-1:] == ["deep_ocean"] and wb[-1:] == ["river_teal"] and pa >= 3 and pb >= 3 and nb >= 1,
                         "each PC drew its own water: A %s (%d palette writes), B %s (%d, Natural World %d)" % (wa[-1:], pa, wb[-1:], pb, nb))
        print("[%d/%d] own water %s" % (k, n, "PASS" if good else "FAIL"), flush=True)
        res.append(good)
    except Exception as e:
        import traceback
        ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
        res.append(False)
    ok = ctx.finish()
    print("water %s" % ("PASS" if ok and all(res) else "FAIL"), flush=True)
    sys.exit(0 if ok and all(res) else 1)


if __name__ == "__main__":
    main()
