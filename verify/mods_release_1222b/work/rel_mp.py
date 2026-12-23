"""rel_mp.py - release smoke, two games on loopback with the shipped bytes (rel1222b, 2026-12-22b): a guest with the 12-18b
sc3resize.dll + sc3mp.dll is refused at the join, a guest with the same files joins and the hashes stay equal for --days days.
py -3.12 rel_mp.py --tree T --inst I --out O --old <12-18b sc3netmod.dll> [--days 30]"""
import argparse, os, shutil, sys, time
sys.path.insert(0, os.path.abspath("re/tools/sc3mp"))
import mptest as T
import mpturn_test as MT
ap = argparse.ArgumentParser()
for x in ("tree", "inst", "out", "old"): ap.add_argument("--" + x, required=True)
ap.add_argument("--port", type=int, default=30352); ap.add_argument("--days", type=int, default=30)
a = ap.parse_args()
ctx = T.Ctx(a, "relmp"); res = []
def say(k, name, good): print("[%d/3] %s %s" % (k, name, "PASS" if good else "FAIL"), flush=True); res.append(bool(good))
try:
    A = T.Game(ctx, "A", city=MT.CITY, env=MT.ENV, inst=ctx.clone("A"))
    ok = A.wait(lambda s: s.get("city"), 600, "city loaded")
    A.ctl("host %d Ana" % a.port); ok = ok and A.wait(lambda s: s.get("state") == "HOSTING_LOBBY", 30, "hosting")
    ctx.gap()
    io = ctx.clone("O", lambda d: [shutil.copyfile(os.path.join(a.old, f), os.path.join(d, f)) for f in ("sc3resize.dll", "sc3mp.dll")])
    O = T.Game(ctx, "O", city=MT.CITY, env=MT.ENV, inst=io)
    okb = O.wait(lambda s: s.get("city"), 600, "city loaded")
    O.ctl("join 127.0.0.1 %d Old" % a.port); time.sleep(20)
    st = O.status(); txt = " ".join("%s=%s" % kv for kv in st.items())
    print("   old guest:", txt[:900], flush=True)
    say(1, "12-18b guest refused, naming sc3resize", ok and okb and st.get("state") not in ("JOINING", "RUNNING", "LOBBY", "JOINED") and "sc3resize.dll" in txt.lower())
    O.kill() if hasattr(O, "kill") else O.stop()
    ctx.gap()
    B = T.Game(ctx, "B", city=MT.CITY, env=MT.ENV, inst=ctx.clone("B"))
    okb = B.wait(lambda s: s.get("city"), 600, "city loaded"); B.ctl("join 127.0.0.1 %d Beto" % a.port)
    j = okb and B.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 60, "welcomed")
    A.ctl("start"); run = lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF")
    say(2, "equal guest joins, both running", j and A.wait(run, 240, "A running") and B.wait(run, 90, "B running"))
    MT.run_script(ctx, {"A": A, "B": B}, [("A", 1, "speed 4"), ("B", a.days, "pause")], a.days, 1800)
    p = A.wait(lambda s: s.get("turn_state") == "PAUSED", 60, "A paused") and B.wait(lambda s: s.get("turn_state") == "PAUSED", 60, "B paused")
    time.sleep(3); sa, sb = MT.say_status(ctx, A), MT.say_status(ctx, B)
    say(3, "%s days, hash %s / %s, ok %s bad %s" % (sa.get("turn_day"), sa.get("hash_last"), sb.get("hash_last"), sa.get("hash_ok"), sa.get("hash_bad")),
        p and MT.tday(sa) >= a.days and sa.get("boundary") == sb.get("boundary") and sa.get("hash_last") == sb.get("hash_last") and sa.get("hash_bad") == "0" and int(sa.get("hash_ok", "0")) >= a.days)
except Exception:
    import traceback; traceback.print_exc(); res.append(False)
ctx.finish(); print("relmp", "PASS" if len(res) == 3 and all(res) else "FAIL"); sys.exit(not (len(res) == 3 and all(res)))
