"""mpgameover_test.py - game over in a session, the host decides for all (stream mpgameover, owner decision 2026-12-05,
MP_DESIGN.md "Game over in sessions"). Two games on one PC, host A "Ana" (player 0) + guest B "Beto" (player 1) through
the real session, all mods on (SC3MODS_LOCKSTEP=1), the Multiplayer window open in both (--shots pictures each screen).

City: Frankfurt, Germany (stock). Europolis 1024 no longer goes broke on this base (main's bigtax fix: 3,748 days and
no firing), so the firing is injected in lockstep on both games: test line "fundsat 4 -5000000" (real debt) and
"fireat 6" (posts the finance advisor's own firing message {0x724a82e3, 0x628d0c45, 0xce}, SIMADV FUN_10004e4d) at
the same session boundary. The fired window's text is then the advisor's "news is stale" line, not the firing speech
(the advisor has no matching record); the window, its buttons and results are the stock ones.

  py -3.12 re/tools/sc3mp/mpgameover_test.py --tree <dev\\mpgameover\\tree> --inst <dev\\mpgameover\\inst> \\
     --out <verify\\mpgameover> --shots <verify\\mpgameover\\owner_shots> load new quit guestdrop hostdrop

tests (each: both fired on the same game day first, then the guest's pick is refused: test line "endmodal 1" = the
modal loop's own end message, and a posted click on its Cargar button)
  load       A picks Cargar: the stock Load window opens on A, B is told. A closes it without loading ("endmodal 0"):
             A's fired window is back (stock re-post), B is told the host picks again. A picks Cargar again and loads
             Berlin through the Load window (posted clicks): B's fired window closes, B gets Berlin by the resync
             path, both run the new epoch; saves 20 days after the reload equal.
  new        A picks Nueva: the stock New City flow on A (posted clicks, see NEWCITY_CLICKS); once A's new city runs, B
             gets it; saves 20 days after equal.
  quit       A picks Salir: A's game quits, B's session ends ("The host picked Quit"), B's fired window takes clicks
             again (its Cargar opens the stock Load window).
  guestdrop  B's game is killed while both are fired: A's session goes on alone, A's pick still works (Salir).
  hostdrop   A's game is killed while both are fired: B's session ends, B's fired window takes its pick again.
  explore    both fired, then reads <out>/explore_cmd.txt lines ("A ctl <line>", "B click x y", "A shot tag",
             "A status", "wait n", "end") until "end" or 40 minutes: for finding click positions by hand.
Prints one "[N/M] name PASS|FAIL" line per test.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import mptest as T  # noqa: E402
import mpturn_test as MT  # noqa: E402
import mpundo_test as U  # noqa: E402
import mpmodal_test as M  # noqa: E402

FIRED = "You're fired!"
# 800 x 600 client (sc3resize windowed). Measured on the pictures of this stream (owner_shots/*_explore_*).
CARGAR_BTN = (186, 355)          # the fired window's "Cargar Ciudad" radio button
LOAD_ITEM = {"Berlin": (470, 270), "Frankfurt": (470, 355)}   # Load window rows (Cities folder, list scrolled to the top)
LOAD_OK = (605, 448)             # the Load window's check-mark button
# the stock New City flow after "Nueva" (explore run 2026-12-05, pictures explore/shots/A_explore_n1..n4):
# "Guardar: Quieres guardar tu ciudad?" -> No; "Nuevas opciones de ciudad" -> Pequena, check mark; terrain editor ->
# "Aceptar este Terreno". (kind, xy, what, seconds after)
NEWCITY_CLICKS = [("click", (402, 319), "No on the save prompt", 3.0),
                  ("click", (145, 307), "size Pequena", 1.0),
                  ("shot", "new_ana_newcity_options", "", 0.5),
                  ("click", (640, 446), "the New City options' check mark", 6.0),
                  ("shot", "new_ana_terrain_editor", "", 0.5),
                  ("click", (705, 465), "Aceptar este Terreno", 5.0)]


def io():
    sys.path.insert(0, os.path.join(HERE, ".."))
    import sc3io
    return sc3io


def click(ctx, g, xy, what):
    s = io()
    h = s.game_hwnd(g.pid)
    s.click(h, xy[0], xy[1])
    ctx.say("%s: posted click at %s (%s)" % (g.tag, xy, what))


def notices(g):
    return M.notices(g)


FIRE_K = int(os.environ.get("MPGO_FIRE_K", "6"))       # boundary of the advisor's firing message (test line fireat)
FUNDS_K = int(os.environ.get("MPGO_FUNDS_K", "4"))     # boundary of the debt (test line fundsat), before the firing


def fired_both(ctx):
    """session up (Frankfurt), the treasury set to -5,000,000 at boundary FUNDS_K and the finance advisor's own firing
    message posted at boundary FIRE_K, both in lockstep on both games; both show the fired window on the same day"""
    a, b = U.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return None, None
    for g in (a, b):
        g.ctl("fundsat %d -5000000" % FUNDS_K)
        g.ctl("fireat %d" % FIRE_K)
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], 2, 120)
    ra = a.wait(lambda st: st.get("hold_local") == FIRED, 120, "A fired")
    rb = b.wait(lambda st: st.get("hold_local") == FIRED, 60, "B fired")
    ctx.check(ra and rb, "\"You're fired!\" opened in BOTH games")
    if not (ra and rb):
        return None, None
    sa, sb = a.status(), b.status()
    ctx.say("fired at: A city day %s session day +%s, B city day %s session day +%s; hash_ok A %s, hash_bad A %s" % (
        sa.get("gameover_day"), sa.get("gameover_k"), sb.get("gameover_day"), sb.get("gameover_k"), sa.get("hash_ok"), sa.get("hash_bad")))
    ctx.check(sa.get("gameover_day") == sb.get("gameover_day"), "fired on the same game day in both (%s / %s)" % (sa.get("gameover_day"), sb.get("gameover_day")))
    # hash_ok counts boundaries the guest's hash already came back for: it can trail the firing boundary by 1-2 turns
    ctx.check(sa.get("hash_bad") == "0" and int(sa.get("hash_ok", "0")) >= FIRE_K - 2, "no hash mismatch up to the firing (hash_ok %s, hash_bad %s)" % (sa.get("hash_ok"), sa.get("hash_bad")))
    ctx.check(a.wait(lambda st: "1:You're fired!" in M.holds(st) and "0:You're fired!" in M.holds(st), 20, "both listed"), "A: the session lists both mayors as fired")
    ctx.check(b.wait(lambda st: "1:You're fired!" in M.holds(st) and "0:You're fired!" in M.holds(st), 20, "both listed"), "B: the session lists both mayors as fired")
    time.sleep(1.5)
    sa, sb = a.status(), b.status()
    ctx.check(sa.get("go_line", "") != "" and sb.get("go_line", "") != "", "both windows say who picks (A \"%s\", B \"%s\")" % (sa.get("go_line"), sb.get("go_line")))
    ctx.check(sb.get("go_locked") == "1" and sa.get("go_locked") == "0", "B (guest) is locked, A (host) is not")
    ctx.check(any("the host picks for everyone" in x for x in notices(b)), "B: the line \"You were fired for debt: the host picks for everyone\"")
    ctx.check(any("your pick (Load / New / Quit) is for the whole session" in x for x in notices(a)), "A: the line \"your pick ... is for the whole session\"")
    return a, b


def guest_refused(ctx, a, b):
    """B tries to pick: the end message (endmodal 1) and a posted click on Cargar; both refused, B stays fired"""
    r0 = int(b.status().get("gameover_refused", "0"))
    b.ctl("endmodal 1")
    ok = b.wait(lambda st: int(st.get("gameover_refused", "0")) > r0, 15, "refused")
    time.sleep(1.5)
    st = b.status()
    ctx.check(ok and st.get("hold_local") == FIRED and st.get("state") == "RUNNING",
              "B's pick (endmodal 1 = Cargar) refused: still fired, still in the session (refused %s)" % st.get("gameover_refused"))
    r1 = int(st.get("gameover_refused", "0"))
    click(ctx, b, CARGAR_BTN, "B's Cargar Ciudad")
    time.sleep(2.5)
    st = b.status()
    ctx.say("B after the posted click: hold %s, refused %s, state %s" % (st.get("hold_local"), st.get("gameover_refused"), st.get("state")))
    ctx.check(st.get("hold_local") == FIRED and st.get("state") == "RUNNING",
              "B's posted click on Cargar: still fired, still in the session (refused %d -> %s)" % (r1, st.get("gameover_refused")))
    ctx.check(any("Only the host picks" in x for x in notices(b)), "B: the line \"Only the host picks: waiting for Ana\"")
    ctx.check(a.status().get("state") == "RUNNING" and a.status().get("hold_local") == FIRED, "A unaffected (still fired, still hosting)")
    U.shot(ctx, "B", "beto_pick_refused")


def resync_and_compare(ctx, a, b, name, days=20):
    """after the host's next city: both in the next epoch, run `days`, saves equal"""
    ok_a = a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF", "PRESTART") and st.get("go_wait") == "0", 300, "A runs the next epoch")
    ok_b = b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF", "PRESTART") and st.get("go_resync") == "0", 300, "B runs the next epoch")
    ctx.check(ok_a and ok_b, "%s: both run the host's next city (epoch A %s / B %s)" % (name, a.status().get("epoch"), b.status().get("epoch")))
    if not (ok_a and ok_b):
        return
    sa, sb = a.status(), b.status()
    ctx.cities = (sa.get("city", ""), sb.get("city", ""))   # before the saveat below renames them
    ctx.say("%s: city A \"%s\" / B \"%s\"" % (name, sa.get("city"), sb.get("city")))
    ctx.check(sb.get("hold_local") != FIRED, "%s: B's fired window closed (hold now %s)" % (name, sb.get("hold_local")))
    ctx.check(sa.get("epoch") == sb.get("epoch"), "%s: same epoch (%s)" % (name, sa.get("epoch")))
    pa = os.path.join(os.path.abspath(ctx.a.out), "%s_A.sc3" % name)
    pb = os.path.join(os.path.abspath(ctx.a.out), "%s_B.sc3" % name)
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat %d %s" % (days, pa))
    b.ctl("saveat %d %s" % (days, pb))
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "speed 4")], days, 600)
    a.wait(lambda st: st.get("turn_state") == "STOPPED", 90, "A saved at %d" % days)
    b.wait(lambda st: st.get("turn_state") == "STOPPED", 90, "B saved at %d" % days)
    MT.final_checks(ctx, a, b, days, name)
    ok, _ = MT.compare_saves(ctx, pa, pb, name)
    ctx.check(ok, "%s: saves %d days after the reload equal (sim state)" % (name, days))
    ctx.say("%s: save sizes A %s B %s" % (name, os.path.getsize(pa) if os.path.exists(pa) else -1, os.path.getsize(pb) if os.path.exists(pb) else -1))
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)


def t_load(ctx):
    """host picks Cargar: cancel brings the fired window back; then loads Berlin, the guest gets it, saves equal"""
    a, b = fired_both(ctx)
    if not a:
        return
    U.shot(ctx, "A", "load_ana_fired")
    U.shot(ctx, "B", "load_beto_fired_waits")
    guest_refused(ctx, a, b)
    nb = len(notices(b))
    a.ctl("endmodal 1")   # Ana picks Cargar Ciudad
    ctx.check(a.wait(lambda st: st.get("go_wait") == "1" and st.get("hold_local") != FIRED, 20, "A in the Load window"), "A picked Cargar: waiting for its next city, the Load window open")
    ctx.check(b.wait(lambda st: st.get("go_news") == "1", 20, "B told"), "B: told the host picks a city to load")
    time.sleep(2.0)
    ctx.check(any("picked Load City" in x for x in notices(b)[nb:]), "B: the line \"Ana picked Load City: the city they load is everyone's\"")
    ctx.check(b.status().get("hold_local") == FIRED and b.status().get("state") == "RUNNING", "B: still fired and waiting")
    U.shot(ctx, "A", "load_ana_load_window")
    U.shot(ctx, "B", "load_beto_told_load")
    # cancel: the Load window closes without a load -> the stock DoLoadCity re-posts the fired window
    a.ctl("endmodal 0")
    ctx.check(a.wait(lambda st: st.get("hold_local") == FIRED and st.get("go_wait") == "0", 20, "A fired again"), "A cancelled the Load window: the fired window is back")
    ctx.check(b.wait(lambda st: st.get("go_news") == "0", 20, "B told again"), "B: told the host is back at the fired window")
    time.sleep(1.5)
    ctx.check(any("still picking" in x for x in notices(b)), "B: the line \"Ana is back at the fired window: still picking\"")
    ctx.check(a.status().get("state") == "RUNNING" and b.status().get("state") == "RUNNING", "the session is still on for both")
    # pick again and load Berlin through the Load window
    a.ctl("endmodal 1")
    ctx.check(a.wait(lambda st: st.get("go_wait") == "1" and st.get("hold_local") != FIRED, 20, "A in the Load window"), "A picked Cargar again")
    time.sleep(2.0)
    click(ctx, a, LOAD_ITEM["Berlin"], "Berlin, Germany in the list")
    time.sleep(1.5)
    U.shot(ctx, "A", "load_ana_picks_berlin")
    click(ctx, a, LOAD_OK, "the Load window's OK")
    ctx.check(b.wait(lambda st: st.get("go_resync") == "1" or st.get("state") in ("RESYNC", "TRANSFER") or int(st.get("epoch", "1") or 1) >= 2, 240, "B gets the city"), "B: the host's city comes")
    ctx.cities = ("", "")
    resync_and_compare(ctx, a, b, "load")
    ca, cb = ctx.cities
    ctx.check("Berlin" in ca and "Berlin" in cb, "both run Berlin (A \"%s\", B \"%s\")" % (ca, cb))
    U.shot(ctx, "A", "load_ana_runs_berlin")
    U.shot(ctx, "B", "load_beto_runs_berlin")


def t_new(ctx):
    """host picks Nueva: its new city runs, the guest gets it, saves equal"""
    a, b = fired_both(ctx)
    if not a:
        return
    guest_refused(ctx, a, b)
    a.ctl("endmodal 2")   # Ana picks Nueva Ciudad
    ctx.check(a.wait(lambda st: st.get("go_wait") == "1", 20, "A in New City"), "A picked Nueva: waiting for its next city")
    ctx.check(b.wait(lambda st: st.get("go_news") == "2", 20, "B told"), "B: told the host starts a new city")
    time.sleep(3.0)
    U.shot(ctx, "A", "new_ana_newcity_flow")
    U.shot(ctx, "B", "new_beto_told_new")
    for step in NEWCITY_CLICKS:
        kind = step[0]
        if kind == "click":
            click(ctx, a, step[1], step[2])
        elif kind == "ctl":
            a.ctl(step[1])
        elif kind == "shot":
            U.shot(ctx, "A", step[1])
        time.sleep(step[3] if len(step) > 3 else 2.0)
    ctx.check(b.wait(lambda st: st.get("go_resync") == "1" or st.get("state") in ("RESYNC", "TRANSFER") or int(st.get("epoch", "1") or 1) >= 2, 300, "B gets the city"), "B: the host's new city comes")
    resync_and_compare(ctx, a, b, "new")
    U.shot(ctx, "A", "new_ana_runs_new_city")
    U.shot(ctx, "B", "new_beto_runs_new_city")


def t_quit(ctx):
    """host picks Salir: its game quits, the guest's session ends and the guest picks on its own"""
    a, b = fired_both(ctx)
    if not a:
        return
    guest_refused(ctx, a, b)
    refused = b.status().get("gameover_refused")
    a.ctl("endmodal 3")   # Ana picks Salir de SimCity 3000
    ctx.check(b.wait(lambda st: st.get("state") == "ERROR", 30, "B told"), "B: the session ended")
    st = b.status()
    ctx.check("The host picked Quit" in st.get("error_en", ""), "B: \"The host picked Quit SimCity 3000: the session is over\" (%s)" % st.get("error_en"))
    ctx.check(st.get("go_locked") == "0" and st.get("hold_local") == FIRED, "B: its fired window is open and unlocked")
    time.sleep(1.5)
    ctx.check(any("Your fired window works again" in x for x in notices(b)), "B: the line \"Your fired window works again: you pick\"")
    t0 = time.time()
    while time.time() - t0 < 30 and a.alive():
        time.sleep(0.5)
    ctx.check(not a.alive(), "A's game quit (the stock Salir) after %.0f s" % (time.time() - t0))
    U.shot(ctx, "B", "quit_beto_host_left")
    b.ctl("endmodal 1")   # now Beto picks Cargar on his own
    ok = b.wait(lambda st: st.get("hold_local") != FIRED, 20, "B's window closed")
    ctx.check(ok and b.status().get("gameover_refused") == refused, "B's own pick (Cargar) runs now: window closed, nothing refused")
    time.sleep(2.0)
    U.shot(ctx, "B", "quit_beto_picked_cargar")


def t_guestdrop(ctx):
    """the guest's game dies while both are fired: the host goes on alone and its pick still works"""
    a, b = fired_both(ctx)
    if not a:
        return
    b.kill()
    ok = a.wait(lambda st: len(st.get("players_list", [])) == 1, 40, "A alone")
    ctx.check(ok and a.status().get("state") == "RUNNING", "A: Beto is gone, the session goes on (state %s)" % a.status().get("state"))
    ctx.check(a.status().get("hold_local") == FIRED, "A: its fired window is still open")
    U.shot(ctx, "A", "guestdrop_ana_alone")
    a.ctl("endmodal 3")
    ok = a.wait(lambda st: st.get("state") == "IDLE", 20, "A ended")
    ctx.check(ok or not a.alive(), "A's pick (Salir) runs: session over, the game quits")


def t_hostdrop(ctx):
    """the host's game dies while both are fired: the guest's session ends, its fired window takes its pick"""
    a, b = fired_both(ctx)
    if not a:
        return
    a.kill()
    ok = b.wait(lambda st: st.get("state") == "ERROR", 60, "B told")
    st = b.status()
    ctx.check(ok, "B: the session ended (%s)" % st.get("error_en"))
    ctx.check(st.get("go_locked") == "0" and st.get("hold_local") == FIRED, "B: its fired window is open and unlocked")
    time.sleep(1.5)
    ctx.check(any("Your fired window works again" in x for x in notices(b)), "B: the line \"Your fired window works again: you pick\"")
    U.shot(ctx, "B", "hostdrop_beto_alone")
    r = b.status().get("gameover_refused")
    b.ctl("endmodal 1")
    ok = b.wait(lambda st: st.get("hold_local") != FIRED, 20, "B's window closed")
    ctx.check(ok and b.status().get("gameover_refused") == r, "B's own pick (Cargar) runs: window closed, nothing refused")


def t_explore(ctx):
    """both fired, then lines from <out>/explore_cmd.txt"""
    a, b = fired_both(ctx)
    if not a:
        return
    games = {"A": a, "B": b}
    path = os.path.join(os.path.abspath(ctx.a.out), "explore_cmd.txt")
    ctx.say("explore: write lines to %s" % path)
    t0 = time.time()
    while time.time() - t0 < 2400:
        if not os.path.exists(path):
            time.sleep(0.5)
            continue
        with open(path, "r", encoding="latin-1") as f:
            lines = [l.strip() for l in f if l.strip()]
        os.remove(path)
        for line in lines:
            ctx.say("explore> " + line)
            p = line.split(" ", 2)
            if p[0] == "end":
                return
            if p[0] == "wait":
                time.sleep(float(p[1]))
                continue
            g = games.get(p[0])
            if not g:
                continue
            if p[1] == "ctl":
                g.ctl(p[2])
            elif p[1] == "click":
                x, y = p[2].split()
                click(ctx, g, (int(x), int(y)), "explore")
            elif p[1] == "shot":
                U.shot(ctx, p[0], "explore_" + p[2])
            elif p[1] == "status":
                ctx.say("%s status %s" % (p[0], {k: v for k, v in g.status().items() if k in (
                    "state", "city", "day", "hold_local", "go_wait", "go_pick", "go_news", "go_resync", "go_locked", "go_line",
                    "modal_nest", "turn_state", "epoch", "gameover_refused", "error_en")}))
            elif p[1] == "log":
                ctx.say("%s log tail:\n%s" % (p[0], "\n".join(g.log().splitlines()[-int(p[2] if len(p) > 2 else 20):])))


TESTS = {"load": t_load, "new": t_new, "quit": t_quit, "guestdrop": t_guestdrop, "hostdrop": t_hostdrop, "explore": t_explore}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--shots", default="")
    ap.add_argument("--port", type=int, default=30350)
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
    names = list(t for t in TESTS if t != "explore") if a.tests == ["all"] else a.tests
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
