"""mpmodal_test.py - "everyone waits for a holding dialog" (stream mpmodal, 2026-12-04, MP_DESIGN.md owner decision): two
games on one PC, host A "Ana" (player 0) + guest B "Beto" (player 1) through the real session, all mods on
(SC3MODS_LOCKSTEP=1), the Multiplayer window open in both so each mayor's screen can be pictured (--shots).

  py -3.12 re/tools/sc3mp/mpmodal_test.py --tree <dev\\mpmodal\\tree> --inst <dev\\mpmodal\\inst> --out <verify\\mpmodal> \\
     --shots <verify\\mpmodal\\owner_shots> budget gameover

tests:
  budget    A opens the Budget window (its own command, sc3mp test line "dialog budget"): B stops at the next boundary,
            B's window and ticker say "Ana: Budget"; A closes it ("endmodal 1", the modal loop's own end message): B goes
            on. Then the same with B holding and A waiting. Run to day 40: every boundary hash equal, saves equal.
  gameover  run with MPTURN_CITY="Europolis 1024.sc3" (verify/mpstall: its first year end takes the treasury from 364,671
            to about -3.3 million and the stock finance advisor fires the mayor at day +367): "You're fired!" opens on
            BOTH games at the same game day, each shows the other as fired; B picks Cargar (leaves the session, A is
            told), then A picks Cargar (A, the host, ends the session). MPMODAL_FUNDSAT="k n" also sets the treasury to n
            at boundary k on both (test line fundsat; on Frankfurt -5,000,000 at day 5 did NOT fire in 5 game years: the
            advisor's test reads more than the treasury, SIMADV 0x10005052).
  gameover_host  the same, but the host picks first: the session ends for everyone, B is told "the host was fired".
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
import mpundo_test as U  # noqa: E402


def notices(g):
    return [l.split("NOTICE> ", 1)[1] for l in g.log().splitlines() if "NOTICE> " in l]


def holds(st):
    return st.get("holds", "")


def day(g):
    return MT.tday(g.status())


def waits_at_boundary(ctx, g, other, secs=6):
    """g's session day does not move for secs while it waits at a boundary (turn_state WAIT). It may first run up to
    the input delay (2 turns) past the holder's last boundary, so the window starts after 3 s."""
    time.sleep(3)
    d0, t0 = day(g), time.time()
    time.sleep(secs)
    st = g.status()
    d1 = MT.tday(st)
    ctx.say("%s: day +%d -> +%d in %.0f s, turn_state %s, boundary %s; %s holds, day +%d" % (
        g.tag, d0, d1, time.time() - t0, st.get("turn_state"), st.get("boundary"), other.tag, day(other)))
    return d0 == d1 and st.get("turn_state") == "WAIT"


def hold_round(ctx, holder, waiter, hname, wname):
    nh, nw = len(notices(holder)), len(notices(waiter))
    holder.ctl("dialog budget")
    ctx.check(holder.wait(lambda st: st.get("hold_local") == "Budget", 20, "budget open"), "%s: Budget open, its hold counted" % holder.tag)
    want = "%s:Budget" % ("0" if holder.tag == "A" else "1")
    ctx.check(waiter.wait(lambda st: want in holds(st), 20, "the hold relayed"), "%s: the session says %s holds the Budget (%s)" % (waiter.tag, hname, want))
    ctx.check(waits_at_boundary(ctx, waiter, holder), "%s waits at a boundary while %s has the Budget open" % (waiter.tag, holder.tag))
    wd = day(waiter)
    nl = notices(waiter)[nw:]
    ctx.say("%s notices: %s | %s notices: %s" % (waiter.tag, nl, holder.tag, notices(holder)[nh:]))
    ctx.check(any(x.startswith("%s: Budget (everyone waits)" % hname) for x in nl), "%s: the line \"%s: Budget (everyone waits)\"" % (waiter.tag, hname))
    ctx.check(any("The others wait while you have Budget open" in x for x in notices(holder)[nh:]), "%s: the line \"The others wait while you have Budget open\"" % holder.tag)
    time.sleep(1.0)
    U.shot(ctx, waiter.tag, "%s_waits_for_%s_budget" % (wname.lower(), hname.lower()))
    U.shot(ctx, holder.tag, "%s_has_budget_open" % hname.lower())
    holder.ctl("endmodal 1")
    ctx.check(holder.wait(lambda st: st.get("hold_local") == "none", 20, "budget closed"), "%s: Budget closed" % holder.tag)
    ctx.check(waiter.wait(lambda st: holds(st) == "", 20, "hold list empty"), "%s: nobody holds any more" % waiter.tag)
    ok = waiter.wait(lambda st: MT.tday(st) >= wd + 5, 30, "the session goes on")
    ctx.check(ok, "%s goes on after %s closed the Budget" % (waiter.tag, holder.tag))
    ctx.check(any(x.startswith("%s closed Budget" % hname) for x in notices(waiter)[nw:]), "%s: the line \"%s closed Budget: the session goes on\"" % (waiter.tag, hname))


def t_budget(ctx):
    """A opens Budget, B waits and sees it; A closes, B goes on; then B holds and A waits; lockstep kept to day 40"""
    a, b = U.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "budget_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "budget_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 40 %s" % pa)
    b.ctl("saveat 40 %s" % pb)
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], 6, 300)
    hold_round(ctx, a, b, "Ana", "Beto")
    hold_round(ctx, b, a, "Beto", "Ana")
    MT.run_script(ctx, {"A": a, "B": b}, [], 40, 300)
    a.wait(lambda st: st.get("turn_state") == "STOPPED", 60, "A saved at 40")
    b.wait(lambda st: st.get("turn_state") == "STOPPED", 60, "B saved at 40")
    MT.final_checks(ctx, a, b, 40, "budget")
    ok, _ = MT.compare_saves(ctx, pa, pb, "budget")
    ctx.check(ok, "budget: saves at boundary 40 equal (sim state)")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)


def gameover_common(ctx):
    a, b = U.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return None, None
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], 2, 120)
    if os.environ.get("MPMODAL_FUNDSAT"):   # e.g. "5 -5000000": the same treasury on both at one boundary (lockstep)
        a.ctl("fundsat " + os.environ["MPMODAL_FUNDSAT"])
        b.ctl("fundsat " + os.environ["MPMODAL_FUNDSAT"])
    fired = lambda st: st.get("hold_local") == "You're fired!"
    ra = a.wait(fired, 1200, "A fired")
    rb = b.wait(fired, 60, "B fired")
    ctx.check(ra and rb, "the debt firing opened \"You're fired!\" in BOTH games")
    if not (ra and rb):
        return a, b
    sa, sb = a.status(), b.status()
    ctx.say("fired at: A city day %s session day +%s, B city day %s session day +%s; hash_bad A %s" % (
        sa.get("gameover_day"), sa.get("gameover_k"), sb.get("gameover_day"), sb.get("gameover_k"), sa.get("hash_bad")))
    ctx.check(sa.get("gameover_day") == sb.get("gameover_day"), "fired on the same game day in both (%s / %s)" % (sa.get("gameover_day"), sb.get("gameover_day")))
    ctx.check(sa.get("hash_bad") == "0", "no hash mismatch up to the firing (hash_ok %s)" % sa.get("hash_ok"))
    ctx.check(a.wait(lambda st: "1:You're fired!" in holds(st) and "0:You're fired!" in holds(st), 20, "both listed"), "A: the session lists both mayors as fired")
    ctx.check(b.wait(lambda st: "1:You're fired!" in holds(st) and "0:You're fired!" in holds(st), 20, "both listed"), "B: the session lists both mayors as fired")
    time.sleep(1.5)
    ctx.say("A notices: %s" % notices(a)[-4:])
    ctx.say("B notices: %s" % notices(b)[-4:])
    ctx.check(any(x.startswith("Beto: You're fired!") for x in notices(a)), "A: the line \"Beto: You're fired!\"")
    ctx.check(any(x.startswith("Ana: You're fired!") for x in notices(b)), "B: the line \"Ana: You're fired!\"")
    U.shot(ctx, "A", "gameover_ana_fired")
    U.shot(ctx, "B", "gameover_beto_fired")
    return a, b


def t_gameover(ctx):
    """debt game over in a session: fired on both at the same day; the guest's choice leaves, the host's ends it"""
    a, b = gameover_common(ctx)
    if not (a and b) or a.status().get("hold_local") != "You're fired!":
        return
    b.ctl("endmodal 1")   # Beto picks Cargar Ciudad
    ctx.check(b.wait(lambda st: st.get("state") == "IDLE", 20, "B left"), "B (guest) picked Cargar: B left the session")
    ctx.check(a.wait(lambda st: len(st.get("players_list", [])) == 1, 20, "A alone"), "A: Beto is gone from the player list")
    time.sleep(1.0)
    ctx.check(any("Beto was fired and left the session" in x for x in notices(a)), "A: the line \"Beto was fired and left the session\"")
    ctx.check(not any("closed You're fired" in x for x in notices(a)), "A: no \"closed You're fired!: the session goes on\" line (Beto left)")
    ctx.check(a.status().get("state") == "RUNNING", "A: the session goes on for the host (its own fired window still open)")
    U.shot(ctx, "A", "gameover_ana_after_beto_left")
    U.shot(ctx, "B", "gameover_beto_picked_cargar")
    a.ctl("endmodal 1")
    ctx.check(a.wait(lambda st: st.get("state") == "IDLE", 20, "A ended"), "A (host) picked Cargar: the session ended")
    ctx.check(any("the session is over for everyone" in x for x in notices(a)), "A: the line \"You were fired: the session is over for everyone\"")
    ctx.check("GAMEOVER>" in b.log() and "GAMEOVER>" in a.log(), "both logs show the game-over leave")


def t_gameover_host(ctx):
    """debt game over in a session, the host picks first: the session ends for everyone, the guest is told"""
    a, b = gameover_common(ctx)
    if not (a and b) or a.status().get("hold_local") != "You're fired!":
        return
    a.ctl("endmodal 1")
    ctx.check(a.wait(lambda st: st.get("state") == "IDLE", 20, "A ended"), "A (host) picked Cargar: the session ended")
    ctx.check(b.wait(lambda st: st.get("state") == "ERROR", 20, "B told"), "B: the session ended (state ERROR = the host's end)")
    ctx.check("The host was fired" in b.status().get("error_en", ""), "B: \"The host was fired: the session is over\" (%s)" % b.status().get("error_en"))
    ctx.check(b.status().get("hold_local") == "You're fired!", "B: its own fired window is still open (B picks on its own)")
    U.shot(ctx, "B", "gameover_host_first_beto_told")
    b.ctl("endmodal 1")
    time.sleep(2.0)
    st = b.status()
    ctx.check(st.get("hold_local") != "You're fired!" and "HOLD> You're fired! closed" in b.log(),
              "B picked Cargar: its fired window closed (now: %s, the stock Load window)" % st.get("hold_local"))
    U.shot(ctx, "B", "gameover_host_first_beto_picked_cargar")


TESTS = {"budget": t_budget, "gameover": t_gameover, "gameover_host": t_gameover_host}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--shots", default="")
    ap.add_argument("--port", type=int, default=30310)
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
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
