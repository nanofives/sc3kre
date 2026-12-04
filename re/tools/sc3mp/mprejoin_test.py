"""mprejoin_test.py - live tests of joining a running session (stream mprejoin, 2026-12-03): real games on one PC, host +
guests through the real session (sc3mp_ctl_<pid>.txt), commands made through the game's own tools.

  py -3.12 re/tools/sc3mp/mprejoin_test.py --tree <dev\\mprejoin\\tree> --inst <dev\\mprejoin\\inst> --out <verify\\mprejoin\\x> <test> [...]
tests:
  rejoin60  host A + guest B build; B's game is killed at day 20; A plays on alone; a fresh game C (another city loaded)
            joins under B's name: it gets B's player id back, everyone reloads A's city at the next boundary (epoch 2),
            both mayors build again, chat both ways; A and C save at absolute day 60 of the session: hashes equal every
            boundary of epoch 2, saves byte-identical
  third     host A + guest B running; a third game D joins at day 10 (three games): epoch 2, all three build, all three
            save at boundary 30 of epoch 2: byte-identical, hashes equal
  noperf    one game without sc3perf.dll: Host and Join are refused with the readable message (no SC3MP_ALLOW_NOPERF)
  tornado   mpdet's host-only tornado test plus: the tornado's demolitions run at once on the host (called from
            SIMDSTR.DLL, passed through), none is relayed as a host command, exactly one resync (the planned one)

Uses mptest.py's Game / Ctx and mpturn_test.py's session / script / save helpers (one mods-folder copy per game, 16 s
between game starts, only our PIDs are killed). Games run with sc3perf (sessions require it) and SC3MODS_LOCKSTEP=0 in
their environment (the session's live switch turns the mods' lockstep on). Prints one "[N/M] name PASS|FAIL" line per test.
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

MT.ENV["SC3MODS_LOCKSTEP"] = "0"
CITY2 = "Farmsville.sc3"       # the fresh game that joins has another city loaded: the session's replaces it


def tday(st):
    return MT.tday(st)


def absday(st):
    try:
        return int(st.get("day", "-1"))
    except ValueError:
        return -1


def epoch_start(st):
    """absolute game day the current epoch started at (status day - turn_day)"""
    return absday(st) - tday(st)


def running_epoch(e):
    return lambda st: st.get("state") == "RUNNING" and st.get("epoch") == str(e) and st.get("turn_state") not in (None, "OFF", "PRESTART")


def running_epoch_ge(e):
    def f(st):
        try:
            ep = int(st.get("epoch", "0"))
        except ValueError:
            ep = 0
        return st.get("state") == "RUNNING" and ep >= e and st.get("turn_state") not in (None, "OFF", "PRESTART")
    return f


def save_paths(ctx, name, tags):
    out = {}
    for t in tags:
        p = os.path.join(os.path.abspath(ctx.a.out), "%s_%s.sc3" % (name, t))
        if os.path.exists(p):
            os.remove(p)
        out[t] = p
    return out


def strict_pair(ctx, pa, pb, name):
    res = MT.compare_saves(ctx, pa, pb, name)
    same = T.same_bytes(pa, pb)
    ctx.say("%s: byte-identical: %s" % (name, same))
    return same


def pings(ctx, g):
    st = g.status()
    rows = st.get("players_list", [])
    ctx.say("%s players: %s" % (g.tag, rows))
    return rows


def wait_saved(ctx, games, name, k):
    for t, g in games.items():
        ctx.check(g.wait(lambda st: st.get("turn_state") == "STOPPED", 240, "%s saved" % t), "%s: %s saved at boundary %d" % (name, t, k))
    time.sleep(2)


def t_rejoin60(ctx):
    """drop at day 20, a fresh game rejoins under the same name, both run to day 60, saves identical"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    s1 = epoch_start(a.status())
    script1 = [("A", 2, "speed 4"), ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"), ("B", 5, "road 1 166 10 171 10"),
               ("B", 8, "tool SIMGEOM.DLL 970f 10006201 131 7"), ("A", 12, "funding a2963983 80"),
               ("B", 14, "tool SIMRCI.DLL b7d0 10003301 144 24 148 28")]
    ok = MT.run_script(ctx, {"A": a, "B": b}, script1, 20, 600)
    ctx.check(ok, "rejoin60: epoch 1 ran to day 20 with commands from both")
    sb = b.status()
    ctx.check(sb.get("my_id") == "1", "rejoin60: B is player 1 (%s)" % sb.get("my_id"))
    pings(ctx, a)
    b.kill()
    ctx.check(a.wait_log(r"PLAYER> 1 \"Beto\" left: connection lost[^\r\n]*", 30, "drop seen"), "rejoin60: host saw B's drop")
    ctx.check(a.wait(lambda st: len(st.get("players_list", [])) == 1, 30, "A alone"), "rejoin60: host's list has only the host")
    d0 = tday(a.status())
    time.sleep(1.5)
    d1 = tday(a.status())
    ctx.check(d1 > d0, "rejoin60: host plays on alone (day %d -> %d)" % (d0, d1))
    # the clock runs ~6 days/s at speed 4: the host pauses (a command like any other) and waits for the mayor to come back
    a.ctl("pause")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 30, "A paused"), "rejoin60: host paused alone at day %s" % tday(a.status()))
    ctx.gap()
    c = T.guest_up(ctx, "C", "Beto", env=MT.ENV, city=CITY2)
    ctx.check(c and c.wait(lambda st: st.get("my_id") == "1", 60, "C welcomed as 1"), "rejoin60: C welcomed with B's old id 1")
    ctx.check(a.wait_log(r"HELLO> \"Beto\"[^\r\n]*returning, same id[^\r\n]*late[^\r\n]*", 30, "late hello"), "rejoin60: host logged a returning, late join")
    ctx.check(c.wait_log(r"NOTICE> The session is running: the host sends the city at the next turn", 30, "late notice"), "rejoin60: C told the city comes at the next turn")
    ctx.check(a.wait_log(r"TURN> RESYNC at boundary [^\r\n]*join\tBeto[^\r\n]*", 60, "join resync"), "rejoin60: host resynced for the join at a boundary")
    ctx.check(a.wait(running_epoch(2), 240, "A epoch 2"), "rejoin60: A runs epoch 2")
    ctx.check(c.wait(running_epoch(2), 240, "C epoch 2"), "rejoin60: C runs epoch 2")
    sa, sc = a.status(), c.status()
    s2 = epoch_start(sa)
    ctx.say("epoch 1 started at absolute day %d, epoch 2 at %d (C reads %d)" % (s1, s2, epoch_start(sc)))
    ctx.check(epoch_start(sc) == s2, "rejoin60: A and C start epoch 2 at the same game day (%d / %d)" % (s2, epoch_start(sc)))
    ctx.check(len(sa.get("players_list", [])) == 2 and len(sc.get("players_list", [])) == 2, "rejoin60: both lists show 2 players")
    # the pause made before the join is kept: START runs everyone, the host's queued pause stops all at boundary 2
    ctx.check(a.wait_log(r"START> the session was paused before the resync: pause queued again", 10, "pause kept"), "rejoin60: the host queued the pause again")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused again") and c.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "C paused"),
              "rejoin60: both paused again after the join")
    sa, sc = a.status(), c.status()
    ctx.check(sa.get("boundary") == sc.get("boundary"), "rejoin60: paused at the same boundary (%s / %s)" % (sa.get("boundary"), sc.get("boundary")))
    c.ctl("resume")
    k2 = s1 + 60 - s2
    ctx.check(k2 > 10, "rejoin60: day 60 of the session is boundary %d of epoch 2" % k2)
    p = save_paths(ctx, "rejoin60", ["A", "C"])
    a.ctl("saveat %d %s" % (k2, p["A"]))
    c.ctl("saveat %d %s" % (k2, p["C"]))
    c.ctl("chat hola desde C")
    a.ctl("chat hola desde A")
    script2 = [("A", 2, "speed 4"), ("C", 4, "road 1 172 5 172 20"), ("A", 6, "tool SIMGEOM.DLL 970f 10006601 214 66"),
               ("C", 8, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28"), ("C", 10, "ordinance a0d07129 1")]
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "C": c}, script2, k2, 900)
    ctx.say("epoch 2: %d days in %.0f s" % (k2, time.time() - t0))
    ctx.check(ok, "rejoin60: epoch 2 ran to boundary %d (session day 60)" % k2)
    wait_saved(ctx, {"A": a, "C": c}, "rejoin60", k2)
    ctx.check(re.search(r"CHAT> 1 \"Beto\": hola desde C", a.log()), "rejoin60: host got C's chat line")
    ctx.check(re.search(r"CHAT> 0 \"Ana\": hola desde A", c.log()), "rejoin60: C got the host's chat line")
    rows = pings(ctx, a)
    m = [re.search(r"ping=(-?\d+)\|.*ping_us=(-?\d+)", r) for r in rows if "host=0" in r]
    if m and m[0]:
        ctx.check(int(m[0].group(2)) > 0, "rejoin60: ping measured in microseconds (%s us, shown %s ms)" % (m[0].group(2), m[0].group(1)))
    sa, sc = MT.final_checks(ctx, a, c, k2, "rejoin60")
    ctx.check(int(sa.get("hash_ok", "0")) >= k2 - 2, "rejoin60: host compared >= %d boundaries equal in epoch 2 (%s)" % (k2 - 2, sa.get("hash_ok")))
    ctx.check(sa.get("epoch") == "2", "rejoin60: exactly one resync, the join (epoch %s)" % sa.get("epoch"))
    ctx.check(strict_pair(ctx, p["A"], p["C"], "rejoin60"), "rejoin60: saves at session day 60 byte-identical")


def t_third(ctx):
    """a third player joins a running two-player session at day 10; all three equal 30 days later"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pre = int(os.environ.get("MPJOIN_PRE", "8"))      # mpjoinfix: days the two players run before D starts (D's start
    post = int(os.environ.get("MPJOIN_POST", "30"))   # takes ~20 s more, ~120 days at speed 4); boundary of the save
    script1 = [("A", 2, "speed 4"), ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"), ("B", 5, "road 1 166 10 171 10")]
    ok = MT.run_script(ctx, {"A": a, "B": b}, script1, pre, 600)
    ctx.check(ok, "third: two players ran to day %d" % pre)
    ctx.gap()
    d = T.guest_up(ctx, "D", "Caro", env=MT.ENV, city=CITY2)   # its start takes ~20 s: A and B run on meanwhile
    ctx.check(d and d.wait(lambda st: st.get("my_id") not in (None, "-1"), 120, "D welcomed"), "third: D welcomed")
    ctx.check(b.wait_log(r"NOTICE> Caro is joining: reloading the host's city", 120, "B notice"), "third: B told that Caro is joining")
    for t, g in (("A", a), ("B", b), ("D", d)):
        ctx.check(g.wait(running_epoch_ge(2), 240, "%s epoch >= 2" % t), "third: %s runs the join epoch" % t)
    sts = {t: g.status() for t, g in (("A", a), ("B", b), ("D", d))}
    starts = {t: epoch_start(s) for t, s in sts.items()}
    ctx.check(len(set(starts.values())) == 1, "third: all three start epoch 2 at the same game day %s" % starts)
    ctx.check(all(len(s.get("players_list", [])) == 3 for s in sts.values()), "third: every list shows 3 players")
    p = save_paths(ctx, "third", ["A", "B", "D"])
    for t, g in (("A", a), ("B", b), ("D", d)):
        g.ctl("saveat %d %s" % (post, p[t]))
    script2 = [("A", 2, "speed 4"), ("D", 4, "tool SIMGEOM.DLL 970f 10006201 131 7"), ("B", 6, "funding a2963983 80"),
               ("D", 9, "road 1 144 23 150 23"), ("A", 12, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28")]
    ok = MT.run_script(ctx, {"A": a, "B": b, "D": d}, script2, post, 900)
    ctx.check(ok, "third: epoch 2 ran to %d with commands from all three" % post)
    wait_saved(ctx, {"A": a, "B": b, "D": d}, "third", post)
    sa, sb = MT.final_checks(ctx, a, b, post, "third A/B")
    sd = MT.say_status(ctx, d)
    ctx.check(sd.get("hash_last") == sa.get("hash_last") and sd.get("cmds_applied") == sa.get("cmds_applied"),
              "third: D's last hash and command count equal the host's (%s %s / %s %s)" % (sd.get("hash_last"), sd.get("cmds_applied"), sa.get("hash_last"), sa.get("cmds_applied")))
    ctx.check(int(sa.get("hash_ok", "0")) >= 2 * (post - 2), "third: host compared >= %d guest boundaries equal in the last epoch (%s)" % (2 * (post - 2), sa.get("hash_ok")))
    ctx.say("third: epochs %s (2 = the join resync only), resyncs A %s B %s D %s" % (sa.get("epoch"), sa.get("resyncs"), sb.get("resyncs"), sd.get("resyncs")))
    for t in ("B", "D"):   # MT.compare_saves: byte-identical, or only the camera record 620edfce (view state) differs
        res = MT.compare_saves(ctx, p["A"], p[t], "third A/%s" % t)
        ctx.check(res and res[0], "third: A and %s saves equal (byte-identical: %s)" % (t, T.same_bytes(p["A"], p[t])))


def t_noperf(ctx):
    """without sc3perf.dll, Host and Join are refused with a readable reason"""
    env = dict(MT.ENV)
    env["SC3MODS_LIST"] = "sc3winonly.dll;sc3mp.dll"
    env["SC3MP_ALLOW_NOPERF"] = "0"
    g = T.Game(ctx, "N", city=MT.CITY, env=env)
    if not ctx.check(g.wait(lambda st: st.get("city"), 300, "city loaded"), "noperf: city loaded"):
        return
    g.ctl("host %d Ana" % ctx.a.port)
    st = g.wait(lambda st: "sc3perf" in st.get("error_en", ""), 20, "host refused")
    ctx.check(st and st.get("state") == "IDLE", "noperf: Host refused, state stays IDLE (%s)" % (st or {}).get("state"))
    ctx.say("noperf: error shown = %r / English %r" % ((st or {}).get("error"), (st or {}).get("error_en")))
    g.ctl("join 127.0.0.1 %d Beto" % ctx.a.port)
    time.sleep(3)
    ctx.check(len(re.findall(r"PERF> refused", g.log())) >= 2, "noperf: Join refused too (two PERF> refused lines)")
    ctx.check(g.status().get("state") == "IDLE", "noperf: still IDLE after Join")


def t_tornado(ctx):
    """host-only tornado: its demolitions are not relayed as host commands; one resync; equal 30 days into epoch 2"""
    import mpdet_test as MD
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    MD._disaster_first(ctx, a, b, "02963821", "tornado")
    ctx.check(b.wait_log(r"APPLY> [^\r\n]*host only, this PC waits[^\r\n]*", 30, "guest skipped"), "tornado: the guest skipped it")
    ctx.check(a.wait_log(r"TURN> resync requested: host-only disaster[^\r\n]*", 900, "over"), "tornado: host saw it end and asked for a resync")
    ctx.check(a.wait(running_epoch_ge(2), 300, "A epoch >= 2"), "tornado: A running a new epoch")
    ctx.check(b.wait(running_epoch_ge(2), 120, "B epoch >= 2"), "tornado: B running a new epoch")
    log = a.log()
    passed = re.findall(r"CMD> demolish(?:_t)? during a host-only disaster, called from ([^\r\n]*)", log)
    ctx.say("tornado: demolition callers during the disaster: %s" % passed[:8])
    if passed:
        ctx.check(all("SIMDSTR.DLL" in x and "passed through" in x for x in passed),
                  "tornado: every demolition during it came from SIMDSTR.DLL and ran at once (%d logged)" % len(passed))
    else:
        ctx.say("tornado: it demolished nothing on the host this run (no demolition call during the disaster)")
    relayed = re.findall(r"CMD> host queued demolish[^\r\n]*from player 0", log)
    ctx.check(not relayed, "tornado: no demolition relayed as a host command (%d)" % len(relayed))
    m = re.search(r"TURN> RESYNC at boundary [^\r\n]*?(\d+) command\(s\) kept", log)
    ctx.say("tornado: %s command(s) kept for after the reload (the test's own speed command counts)" % (m.group(1) if m else "?"))
    k = max(MT.tday(a.status()), MT.tday(b.status())) + 30
    pa, pb = MD.run_to_save(ctx, a, b, [], k, "tornado")
    sa, sb = MT.final_checks(ctx, a, b, k, "tornado")
    ctx.say("tornado: epochs %s (1 = the planned host-only resync only)" % sa.get("epoch"))
    ctx.check(strict_pair(ctx, pa, pb, "tornado"), "tornado: saves 30 days into epoch 2 byte-identical")


def t_othercity(ctx):
    """diagnostic: a normal lobby start where the guest had ANOTHER city loaded (Farmsville) before the session's; boundary
    hashes over 10 days (with --hashdump the record bytes of boundaries 0..3 land in <out>/hashdump)"""
    a = T.host_up(ctx, env=MT.ENV, city=MT.CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=MT.ENV, city=CITY2)
    if not ctx.check(b and b.wait(lambda st: st.get("my_id") not in (None, "-1"), 60, "welcomed"), "B (Farmsville loaded) welcomed"):
        return
    a.ctl("start")
    ctx.check(a.wait(running_epoch(1), 240, "A running"), "A running")
    ctx.check(b.wait(running_epoch(1), 120, "B running"), "B running")
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], 10, 300)
    sa = MT.say_status(ctx, a)
    ctx.check(sa.get("hash_bad") == "0" and sa.get("epoch") == "1", "othercity: no mismatch, no resync (hash_bad %s, epoch %s, %s)" % (sa.get("hash_bad"), sa.get("epoch"), sa.get("mismatch")))


def _history(ctx, mode):
    a = T.Game(ctx, "A", city=MT.CITY, env=MT.ENV)
    if not ctx.check(a.wait(lambda st: st.get("city"), 300, "city loaded"), "A city loaded"):
        return
    if mode == "loads":
        city = os.path.join(ctx.tree, "Cities", MT.CITY)
        for i in range(2):
            a.ctl("load %s" % city)
            time.sleep(1)
            a.wait(lambda st: st.get("city"), 60, "reloaded")
            time.sleep(3)
        ctx.check(len(re.findall(r"CTL> load [^\r\n]*: ok", a.log())) == 2, "history: A loaded the city 2 more times")
    else:
        d0 = absday(a.status())
        a.ctl("resume")
        a.ctl("speed 4")
        time.sleep(25)   # the city runs unturned at its own pace (3 days in 25 s measured)
        ctx.check(absday(a.status()) > d0, "history: A simulated alone before hosting (day %d -> %d)" % (d0, absday(a.status())))
        city = os.path.join(ctx.tree, "Cities", MT.CITY)
        a.ctl("load %s" % city)   # back to the same city file, so only the process history differs
        time.sleep(2)
        a.wait(lambda st: st.get("city"), 60, "reloaded")
        time.sleep(3)
    a.ctl("host %d Ana" % ctx.a.port)
    a.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting")
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=MT.ENV, city=MT.CITY)
    ctx.check(b and b.wait(lambda st: st.get("my_id") not in (None, "-1"), 60, "welcomed"), "B welcomed")
    a.ctl("start")
    ctx.check(a.wait(running_epoch(1), 240, "A running"), "A running")
    ctx.check(b.wait(running_epoch(1), 120, "B running"), "B running")
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], 40, 400)
    sa = MT.say_status(ctx, a)
    ctx.check(sa.get("epoch") == "1" and sa.get("hash_bad") == "0", "history %s: no mismatch in 40 days (epoch %s, hash_bad %s, %s)" % (mode, sa.get("epoch"), sa.get("hash_bad"), sa.get("mismatch")))


def _datadump(ctx, played):
    """host A (played some days first, or not), fresh guest B; both paused at the same early boundary; every writable
    section of every game module dumped on both (<out>/datadump_<played>), for an offline diff"""
    a = T.Game(ctx, "A", city=MT.CITY, env=MT.ENV)
    if not ctx.check(a.wait(lambda st: st.get("city"), 300, "city loaded"), "A city loaded"):
        return
    if played:
        d0 = absday(a.status())
        a.ctl("resume")
        a.ctl("speed 4")
        time.sleep(25)
        ctx.say("A played alone: day %d -> %d" % (d0, absday(a.status())))
        a.ctl("load %s" % os.path.join(ctx.tree, "Cities", MT.CITY))
        time.sleep(2)
        a.wait(lambda st: st.get("city"), 60, "reloaded")
        time.sleep(3)
    a.ctl("host %d Ana" % ctx.a.port)
    a.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting")
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=MT.ENV, city=MT.CITY)
    ctx.check(b and b.wait(lambda st: st.get("my_id") not in (None, "-1"), 60, "welcomed"), "B welcomed")
    a.ctl("start")
    ctx.check(a.wait(running_epoch(1), 240, "A running") and b.wait(running_epoch(1), 120, "B running"), "both running")
    a.ctl("pause")
    ok = a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused") and b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused")
    sa, sb = MT.say_status(ctx, a), MT.say_status(ctx, b)
    ctx.check(ok and sa.get("boundary") == sb.get("boundary"), "both paused at boundary %s / %s" % (sa.get("boundary"), sb.get("boundary")))
    dd = os.path.abspath(os.path.join(ctx.a.out, "datadump_%s" % ("played" if played else "fresh")))
    a.ctl("datadump %s" % dd)
    b.ctl("datadump %s" % dd)
    a.wait_log(r"CTL> datadump: \d+ section", 30, "A dumped")
    b.wait_log(r"CTL> datadump: \d+ section", 30, "B dumped")
    ctx.say("dump: %s, A pid %d, B pid %d, hash A %s B %s" % (dd, a.pid, b.pid, sa.get("hash_last"), sb.get("hash_last")))


def t_ddthird(ctx):
    """diagnostic: A + B play 60 days in a session, a fresh D joins; as soon as all three run the new epoch the host
    pauses; every writable section of every game module and mod dumped on all three (<out>/datadump_third)"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 2, "speed 4"), ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9")], 60, 600)
    a.ctl("pause")
    a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused")
    ctx.gap()
    d = T.guest_up(ctx, "D", "Caro", env=MT.ENV, city=CITY2)
    ok = all(g.wait(lambda st: st.get("turn_state") == "PAUSED" and int(st.get("epoch", "0")) >= 2, 240, "%s paused in the new epoch" % t)
             for t, g in (("A", a), ("B", b), ("D", d)))
    sts = [MT.say_status(ctx, g) for g in (a, b, d)]
    ctx.check(ok and len(set(s_.get("boundary") for s_ in sts)) == 1 and len(set(s_.get("epoch") for s_ in sts)) == 1,
              "ddthird: all three paused at one boundary of one epoch")
    dd = os.path.abspath(os.path.join(ctx.a.out, "datadump_third"))
    for g in (a, b, d):
        g.ctl("datadump %s" % dd)
    for g in (a, b, d):
        g.wait_log(r"CTL> datadump: \d+ section", 30, "%s dumped" % g.tag)
    ctx.say("dump: A pid %d, B pid %d, D pid %d; hashes %s" % (a.pid, b.pid, d.pid, [s_.get("hash_last") for s_ in sts]))


def t_ddplayed(ctx):
    """diagnostic: data sections of a host that played before hosting vs a fresh guest, paused at the same boundary"""
    _datadump(ctx, True)


def t_ddfresh(ctx):
    """diagnostic (control): data sections of a fresh host vs a fresh guest, paused at the same boundary"""
    _datadump(ctx, False)


def t_hloads(ctx):
    """diagnostic: the host's process loaded the city 2 more times before hosting; a fresh guest; 40 days"""
    _history(ctx, "loads")


def t_hdays(ctx):
    """diagnostic: the host's process simulated some days then reloaded the same file before hosting; a fresh guest; 40 days"""
    _history(ctx, "days")


TESTS = {"ddthird": t_ddthird, "ddplayed": t_ddplayed, "ddfresh": t_ddfresh, "hloads": t_hloads, "hdays": t_hdays, "rejoin60": t_rejoin60, "third": t_third, "noperf": t_noperf, "tornado": t_tornado, "othercity": t_othercity}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30340)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for every game (repeatable)")
    ap.add_argument("--mods", default="sc3winonly.dll;sc3perf.dll;sc3mp.dll",
                    help="SC3MODS_LIST for every game (default: windowed + sc3perf + sc3mp; 'all' = every mod)")
    ap.add_argument("--hashdump", action="store_true", help="record bytes of boundaries 0..3 to <out>/hashdump (SC3MP_HASHDUMP)")
    a = ap.parse_args()
    if a.hashdump:
        MT.ENV["SC3MP_HASHDUMP"] = os.path.abspath(os.path.join(a.out, "hashdump"))
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
    if a.mods != "all":
        missing = [m for m in a.mods.split(";") if m and not os.path.exists(os.path.join(a.inst, m))]
        if missing:
            sys.exit("--mods names DLLs that are not in --inst: %s" % missing)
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
