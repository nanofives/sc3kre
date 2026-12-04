"""mpundo_test.py - undo / redo of a mayor's own actions in a session (stream mpundo, 2026-12-03, MP_DESIGN "Undo in
sessions"): two games on one PC, host A (player 0) + guest B (player 1) through the real session, all mods on
(SC3MODS_LOCKSTEP=1). Every action goes through the game's own path (sc3mp test lines: the tool's Apply, the road drag's
commit, sc3undo's own WM_UNDO_CMD = what Ctrl+Z / Ctrl+Y and its buttons post).

  py -3.12 re/tools/sc3mp/mpundo_test.py --tree <dev\\mpundo\\tree> --inst <dev\\mpundo\\inst> --out <verify\\mpundo> undo

Steps, while the session is paused (B pauses at day 4):
   1 A builds a park           2 B builds a park elsewhere      3 A undoes  -> A's park gone, B's stays, on both
   4 A redoes -> park back     5 A builds a road                6 B builds a road across it
   7 A undoes -> refused (B's later road shares a cell), message on A's screen only, city unchanged
   8 B undoes his road          9 A undoes -> allowed now       10 B redoes -> refused (built on A's road, undone)
  11 A redoes                  12 B redoes
then resume, A presses undo while the session runs (refused: pause first), run to day 40.
Checks: after every step the probed cells read the same in both games and as expected; the APPLY lines of both games
equal entry for entry; the refusal notices only on the refused mayor's game; every boundary hash equal; saves at 40 equal.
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

PARK = "SIMGEOM.DLL 970f 10006601"       # small park, 1x1 (mpturn two60 / mpmodcmd)
PA, PB = (140, 30), (214, 66)            # A's park, B's park (both built in earlier streams' runs on Frankfurt)
RA = "road 1 166 10 171 10"              # A's road (mpturn two60)
RB = "road 1 169 6 169 14"               # B's road, across A's at (169, 10)
CELLS = [PA, PB, (166, 10), (169, 10), (171, 10), (169, 7), (169, 13)]


def applied(g):
    return [l.split("APPLY> ", 1)[1] for l in g.log().splitlines() if "APPLY> " in l]


def notices(g):
    return [l.split("NOTICE> ", 1)[1] for l in g.log().splitlines() if "NOTICE> " in l]


def wait_applied(ctx, a, b, n, what, timeout=30):
    """until both games have applied n records"""
    t0 = time.time()
    while time.time() - t0 < timeout:
        if len(applied(a)) >= n and len(applied(b)) >= n:
            time.sleep(1.5)   # the game's deferred processing after an apply (retiles, traffic bytes: sc3undo PENDING)
            return True
        time.sleep(0.3)
    ctx.say("TIMEOUT waiting for %s (A %d, B %d applied, want %d)" % (what, len(applied(a)), len(applied(b)), n))
    return False


def probe(ctx, a, b, step):
    """occupant of every probed cell in both games; returns {cell: text} of A, checks A == B"""
    rx = r"TEST> cell \((\d+),(\d+)\): ([^\r\n]*)"
    na, nb = len(re.findall(rx, a.log())), len(re.findall(rx, b.log()))
    for g in (a, b):
        for (x, z) in CELLS:
            g.ctl("occ %d %d" % (x, z))
    t0 = time.time()
    while time.time() - t0 < 20:
        la, lb = re.findall(rx, a.log())[na:], re.findall(rx, b.log())[nb:]
        if len(la) >= len(CELLS) and len(lb) >= len(CELLS):
            break
        time.sleep(0.3)
    la, lb = re.findall(rx, a.log())[na:na + len(CELLS)], re.findall(rx, b.log())[nb:nb + len(CELLS)]
    ctx.check(la == lb and len(la) == len(CELLS), "step %s: the probed cells read the same in both games" % step)
    return {(int(x), int(z)): t for x, z, t in la}


def typ(cells, c):
    """occupant type at the cell, 0 none (Frankfurt's test cells hold trees, type 300, and an industrial building 8300)"""
    m = re.match(r"occupant type (\d+)", cells.get(c, ""))
    return int(m.group(1)) if m else 0


def has(cells, c):        # a park (14311) at a park cell
    return typ(cells, c) == 14311


def road(cells, c):       # a road piece (16000)
    return typ(cells, c) == 16000


def session_up(ctx):
    """MT.session_up with one frame-dump prefix per game (sc3resize FRAMEDUMP) and the Multiplayer window open, so each
    mayor's screen can be pictured (--shots)"""
    ea, eb = dict(MT.ENV), dict(MT.ENV)
    if ctx.a.shots:
        d = os.path.abspath(ctx.a.shots)
        os.makedirs(d, exist_ok=True)
        ea["SC3RESIZE_FRAMEDUMP"], eb["SC3RESIZE_FRAMEDUMP"] = os.path.join(d, "A_"), os.path.join(d, "B_")
        ea["SC3MP_UI_OPEN"] = eb["SC3MP_UI_OPEN"] = "1"
    a = T.host_up(ctx, env=ea, city=MT.CITY)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=eb, city=MT.CITY)
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
    if not ctx.check(ok, "B welcomed"):
        return a, b
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running + turns"), "A RUNNING with turns")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 60, "B running + turns"), "B RUNNING with turns")
    return a, b


def shot(ctx, who, tag):
    """the frame the game presents next (sc3resize FRAMEDUMP), as PNG + a 1400 px JPEG for the phone; BMP deleted"""
    if not ctx.a.shots:
        return
    pre = os.path.join(os.path.abspath(ctx.a.shots), who + "_")
    with open(pre + "req", "w") as f:
        f.write(tag + "\n")
    bmp = pre + tag + ".bmp"
    t0 = time.time()
    while time.time() - t0 < 15 and not os.path.exists(bmp):
        time.sleep(0.3)
    time.sleep(0.5)
    if not os.path.exists(bmp):
        ctx.say("picture %s %s: not written" % (who, tag))
        return
    try:
        from PIL import Image
        im = Image.open(bmp).convert("RGB")
        im.save(pre + tag + ".png")
        w = min(1400, im.width)
        im.resize((w, im.height * w // im.width)).save(pre + tag + ".jpg", quality=85)
        os.remove(bmp)
        ctx.say("picture %s%s.png / .jpg" % (os.path.basename(pre), tag))
    except Exception as e:   # no PIL: keep the BMP
        ctx.say("picture %s kept as BMP (%r)" % (bmp, e))


def t_undo(ctx):
    """undo / redo of own actions in a session: A builds, B builds elsewhere, A undoes / redoes; a road across another
    mayor's road blocks the undo with a message on that mayor's screen; undo refused while the session runs"""
    a, b = session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "undo_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "undo_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 40 %s" % pa)
    b.ctl("saveat 40 %s" % pb)
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 2, "speed 4"), ("B", 4, "pause")], 4, 300)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused by B's command")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    sa, sb = MT.say_status(ctx, a), MT.say_status(ctx, b)
    ctx.check(sa.get("boundary") == sb.get("boundary"), "both paused at boundary %s / %s" % (sa.get("boundary"), sb.get("boundary")))
    c0 = probe(ctx, a, b, "0 (before)")
    ctx.check(not has(c0, PA) and not any(road(c0, x) for x in CELLS), "step 0: no park at A's cell, no road on the test cells")
    ctx.say("step 0 cells: %s" % c0)
    n = len(applied(a))
    if len(applied(b)) != n:
        ctx.say("A applied %d, B %d before the steps" % (n, len(applied(b))))

    def step(g, line, label):
        nonlocal n
        g.ctl(line)
        n += 1
        wait_applied(ctx, a, b, n, label)
        return probe(ctx, a, b, label)

    c = step(a, "tool %s %d %d" % ((PARK,) + PA), "1 A park")
    ctx.check(has(c, PA), "step 1: A's park built on both")
    c = step(b, "tool %s %d %d" % ((PARK,) + PB), "2 B park")
    ctx.check(has(c, PB), "step 2: B's park built on both")
    c = step(a, "undo", "3 A undo")
    ctx.check(not has(c, PA) and has(c, PB), "step 3: A's undo removed A's park on both, B's park stays")
    c = step(a, "redo", "4 A redo")
    ctx.check(has(c, PA) and has(c, PB), "step 4: A's redo put A's park back on both")
    c4 = c
    c = step(a, RA, "5 A road")
    ctx.check(re.search(r"net 1, 6 cells, ret 1", applied(a)[-1]) is not None and c != c4, "step 5: A's road applied on both")
    c5 = c
    c = step(b, RB, "6 B road across")
    lb = applied(a)[-1]
    # with sc3netmod (ROADOVER) the road clears the trees and the industrial building on its way; stock keeps the trees
    # under the road (the probe then reads the tree) and stops at the building: the snapshot compares cover both
    ctx.check(re.search(r"net 1, 9 cells, ret 1", lb) is not None, "step 6: B's road across A's applied on both (%s)" % lb)
    c6 = c
    na_n, nb_n = len(notices(a)), len(notices(b))
    c = step(a, "undo", "7 A undo refused")
    ctx.check(c == c6, "step 7: A's undo refused, the city unchanged on both")
    new_a, new_b = notices(a)[na_n:], notices(b)[nb_n:]
    ctx.say("step 7 notices A: %s | B: %s" % (new_a, new_b))
    ctx.check(any("Cannot undo" in x for x in new_a) and not any("Cannot undo" in x for x in new_b),
              "step 7: the refusal message on A's screen only")
    time.sleep(1.5)
    shot(ctx, "A", "step7_undo_refused")
    shot(ctx, "B", "step7_no_message")
    c = step(b, "undo", "8 B undo")
    ctx.check(c == c5, "step 8: B's undo removed B's road, A's stays: the cells read exactly as after step 5")
    ctx.check(typ(c, (169, 7)) == typ(c0, (169, 7)) and typ(c, (169, 13)) == typ(c0, (169, 13)),
              "step 8: what B's road cleared is back (%d at (169,7), %d at (169,13))" % (typ(c, (169, 7)), typ(c, (169, 13))))
    c = step(a, "undo", "9 A undo allowed")
    ctx.check(has(c, PA) and not road(c, (166, 10)), "step 9: A's undo removed A's road (B's road undone first), A's park stays")
    ctx.check(c == c4, "step 9: the cells read exactly as after step 4 (before both roads)")
    c9 = c
    nb_n = len(notices(b))
    c = step(b, "redo", "10 B redo refused")
    ctx.check(c == c9 and any("Cannot redo" in x for x in notices(b)[nb_n:]), "step 10: B's redo refused (built on A's undone road), message on B")
    time.sleep(1.5)
    shot(ctx, "B", "step10_redo_refused")
    c = step(a, "redo", "11 A redo")
    ctx.check(c == c5, "step 11: A's redo put A's road back: the cells read exactly as after step 5")
    c = step(b, "redo", "12 B redo")
    ctx.check(c == c6, "step 12: B's redo put B's road back: the cells read exactly as after step 6")
    c12 = c
    # running: undo refused (the journal lives only while paused), message on A
    a.ctl("resume")
    MT.run_script(ctx, {"A": a, "B": b}, [], 30, 600)
    na_n = len(notices(a))
    a.ctl("undo")
    time.sleep(3)
    ctx.check(any("Pause the game" in x for x in notices(a)[na_n:]), "running: A's undo refused with 'pause first' on A")
    MT.run_script(ctx, {"A": a, "B": b}, [], 40, 600)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 40")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 40")
    time.sleep(2)
    sa, sb = MT.final_checks(ctx, a, b, 40, "undo")
    ctx.check(int(sa.get("hash_ok", "0")) >= 36, "undo: host compared >= 36 boundaries equal (%s)" % sa.get("hash_ok"))
    res = MT.compare_saves(ctx, pa, pb, "undo")
    if res:
        ctx.check(res[0], "undo: saves at 40 equal (byte-identical, or only the camera record differs)")
    c = probe(ctx, a, b, "end")
    ctx.check(all(typ(c, x) == typ(c12, x) for x in CELLS), "end: the cells as after step 12")
    la, lb = applied(a), applied(b)
    ctx.say("A applied %d, B applied %d:\n  %s" % (len(la), len(lb), "\n  ".join(la)))
    ctx.check(la == lb, "undo: the APPLY lines of A and B are equal entry for entry (%d / %d)" % (len(la), len(lb)))
    ctx.say("notices A: %s\nnotices B: %s" % (notices(a), notices(b)))
    for g in (a, b):
        p = os.path.join(g.inst, "sc3undo.log")
        lines = [l for l in open(p, encoding="latin-1").read().splitlines() if re.search(r"MP>|UNDO>|REDO>|JOURNAL>|PENDING>", l)] \
            if os.path.exists(p) else []
        ctx.say("%s sc3undo.log:\n  %s" % (g.tag, "\n  ".join(lines[-40:])))


TESTS = {"undo": t_undo}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30314)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    ap.add_argument("--shots", default=None, help="folder for pictures of each mayor's screen (needs sc3resize)")
    ap.add_argument("--mods", default=None, help="SC3MODS_LIST for both games, e.g. sc3winonly.dll;sc3mp.dll;sc3undo.dll "
                    "(default: every mod)")
    a = ap.parse_args()
    MT.ENV["SC3RESIZE_CIVDLG"] = "0"
    for kv in a.env:
        k, v = kv.split("=", 1)
        MT.ENV[k] = v
    if a.mods:
        missing = [m for m in a.mods.split(";") if m and not os.path.exists(os.path.join(a.inst, m))]
        if missing:
            sys.exit("--mods names DLLs that are not in --inst: %s (build them first)" % missing)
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
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
