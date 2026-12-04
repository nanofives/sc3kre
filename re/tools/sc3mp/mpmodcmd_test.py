"""mpmodcmd_test.py - our mods' actions as session commands (stream mpmodcmd, 2026-12-03): two games on one PC, host +
guest through the real session, all mods on (SC3MODS_LOCKSTEP=1), each action made by ONE mayor through the path its UI
takes (sc3mp test lines in sc3mp_cmd.c cmd_test_ctl), recorded, sent, and applied by sc3mp on both games at the boundary.

  py -3.12 re/tools/sc3mp/mpmodcmd_test.py --tree <dev\\mpmodcmd\\tree> --inst <dev\\mpmodcmd\\inst> --out <verify\\mpmodcmd> modcmd

Checks: every boundary hash equal (host compare), saves at boundary 60 equal, the APPLY lines of both games equal entry for
entry, every action class applied with the expected result in both games, the cells the actions touched read the same in
both games, undo / redo applied as session commands (nothing to undo here; mpundo_test.py covers undo). Prints one "[N/M] name PASS|FAIL" line per test.

The tree needs the test template tree/mods/netmod/tables/zz_mpmodcmd_test.txt (verify/mpmodcmd/RESULTS.md).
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

POLICE = "SIMGEOM.DLL 970f 10006201"     # police station, 3x3, a square plain building (kind 0)
PARK = "SIMGEOM.DLL 970f 10006601"       # small park, 1x1
IND = "SIMRCI.DLL b7d0 10003301"         # industrial low zone tool

# (game, day, line): one mayor each, through the action's own path. Coordinates on Frankfurt, checked with a probe.
SCRIPT1 = [
    ("A", 2, "speed 4"),
    ("A", 3, "rottool %s 131 7 1" % POLICE),        # ROTPLACE: one TAB -> rotation 1
    ("B", 5, "rottool %s 131 11 2" % POLICE),       # ROTPLACE: two TABs -> rotation 2
    ("A", 8, "tool %s 100 76" % PARK),              # PLOPOVER: park over the zoned house at (100, 76)
    ("B", 10, "tool %s 100 95 101 96" % IND),       # ZONEDEMO: industrial zone over the residential building at (100, 95)
    ("A", 12, "road 1 99 108 101 108"),             # ROADOVER: road over the zoned buildings at (100, 108)..
    ("B", 15, "move 131 7 134 11"),                 # RELOCATE: B moves A's police station (rotation 1) to (134, 11)
    ("A", 18, "tmpl 0 0 140 20"),                   # TMPL: the test template at (140, 20)
    ("B", 20, "restore -1 -1"),                     # sc3restore: the oldest building with a lifespan
    ("A", 22, "salt"),                              # SALTFIX: recompute (Frankfurt has no sea: proves the path only)
    ("A", 23, "road 1 64 58 72 58"),                # owner decision: bridge / tunnel questions answered yes (the Main)
    ("B", 25, "pause"),
]
CELLS = [(131, 7), (134, 11), (131, 11), (100, 76), (100, 95), (100, 108), (140, 20), (141, 21), (64, 58), (68, 58), (72, 58)]


def apply_lines(g):
    return [l.split("APPLY> ", 1)[1] for l in g.log().splitlines() if "APPLY> " in l]


def test_lines(g, rx):
    return [m.group(0) for m in re.finditer(rx, g.log())]


def t_modcmd(ctx):
    """our mods' actions (TAB rotation, build-over, Mover, template, restore, salt, landfill, rebuild) as session commands;
    undo refused"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "modcmd_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "modcmd_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 60 %s" % pa)
    b.ctl("saveat 60 %s" % pb)
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "B": b}, SCRIPT1, 25, 900)
    ctx.check(ok, "script 1 ran to day 25 (pause from B)")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused by B's command")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    sa, sb = MT.say_status(ctx, a), MT.say_status(ctx, b)
    ctx.check(sa.get("boundary") == sb.get("boundary"), "both paused at boundary %s / %s" % (sa.get("boundary"), sb.get("boundary")))
    # test setup made in BOTH games while paused at the same boundary (equal state): a landfill with fill, a building
    # past its lifespan (rubble later, for Reconstruir)
    m = re.search(r"restore Restaurar on \((\d+),(\d+)\) type (\d+)", b.log())
    rx, rz = (m.group(1), m.group(2)) if m else ("252", "32")
    for g in (a, b):
        g.ctl("lfpoke -1 -1 300")
        g.ctl("lifeleft %s %s -2" % (rx, rz))
    time.sleep(2)
    a.ctl("landfill -1 -1")                          # sc3landfill "Vaciar" by A, applied as a sub-turn while paused
    time.sleep(4)
    a.ctl("undo")                                    # sc3undo: a session command since mpundo (nothing of A's journaled)
    b.ctl("redo")
    time.sleep(3)
    a.ctl("resume")
    script2 = [("B", 50, "rebuild %s %s" % (rx, rz))]  # REBUILD by B, if the building died by then
    ok = MT.run_script(ctx, {"A": a, "B": b}, script2, 60, 900)
    ctx.say("60 days in %.0f s" % (time.time() - t0))
    ctx.check(ok, "script 2 ran to day 60")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 60")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 60")
    time.sleep(2)
    sa, sb = MT.final_checks(ctx, a, b, 60, "modcmd")
    ctx.check(int(sa.get("hash_ok", "0")) >= 55, "modcmd: host compared >= 55 boundaries equal (%s)" % sa.get("hash_ok"))
    res = MT.compare_saves(ctx, pa, pb, "modcmd")
    if res:
        ctx.check(res[0], "modcmd: saves at boundary 60 equal (byte-identical, or only the camera record differs)")
    # the same commands, applied the same way, in both games
    la, lb = apply_lines(a), apply_lines(b)
    ctx.say("A applied %d, B applied %d:\n  %s" % (len(la), len(lb), "\n  ".join(la)))
    ctx.check(la == lb, "modcmd: the APPLY lines of A and B are equal entry for entry (%d / %d)" % (len(la), len(lb)))
    want = [
        ("TAB rotation 1 (A)", r"building .* ret 1 .*\(tool: rotation 1"),
        ("TAB rotation 2 (B)", r"building .* ret 1 .*\(tool: rotation 2"),
        ("PLOPOVER park over a zoned house (A)", r"building \S+ at 100,76 kind 0 ret 1 .*build over zones\)"),
        ("ZONEDEMO industrial over a residential building (B)", r"zone 9 .* ret 1 .*\(tool, build over zones\)"),
        ("ROADOVER road over zoned buildings (A)", r"net 1, 3 cells, ret 1, .*build over zones"),
        ("Mover of A's building by B", r"building .* ret 1 .*Mover\)"),
        ("netmod template (A)", r"template 0 rot 0 at \(140,20\): 1 "),
        ("restore (B)", r"restore op 1 .*: 1 "),
        ("salt recompute (A)", r"salt water recomputed: \d+ salt cells"),
        ("landfill Vaciar (A, while paused)", r"landfill empty at .*: 1 "),
    ]
    for name, rx_ in want:
        ha = [l for l in la if re.search(rx_, l)]
        hb = [l for l in lb if re.search(rx_, l)]
        ctx.check(bool(ha) and ha == hb, "applied in both: %s -> %s" % (name, ha[0] if ha else "NOT FOUND"))
    rb = [l for l in la if "restore op 3" in l]
    ctx.say("rebuild: %s" % (rb or "not applied (the building was not rubble yet at day 50: Reconstruir records only on rubble)"))
    # the cells the actions touched, read in both games
    for g in (a, b):
        for (x, z) in CELLS + [(int(rx), int(rz))]:
            g.ctl("occ %d %d" % (x, z))
    time.sleep(4)
    oa = test_lines(a, r"TEST> cell \(\d+,\d+\)[^\r\n]*")
    ob = test_lines(b, r"TEST> cell \(\d+,\d+\)[^\r\n]*")
    ctx.say("cells A:\n  %s" % "\n  ".join(oa))
    ctx.check(oa and oa == ob, "modcmd: the touched cells read the same in both games (%d lines)" % len(oa))
    qa = test_lines(a, r"network question [^\r\n]*")
    qb = test_lines(b, r"network question [^\r\n]*")
    ctx.say("bridge / tunnel questions A: %s | B: %s" % (qa, qb))
    ctx.check(qa == qb and all("answered 1 (yes)" in q for q in qa), "questions answered yes, the same in both games (%d)" % len(qa))
    # mpundo: undo / redo are session commands now (mpundo_test.py proves them); A's only paused action here is the landfill
    # empty, which is not journaled, and B made none: nothing to undo / redo, applied the same on both
    ctx.check(any(re.search(r"undo by player 0: nothing", l) for l in la), "undo by A applied on both: nothing to undo")
    ctx.check(any(re.search(r"redo by player 1: nothing", l) for l in la), "redo by B applied on both: nothing to redo")


def t_undo(ctx):
    """undo / redo in a session, as they are (run it with an inst whose sc3undo.dll predates mpmodcmd to see the old
    behaviour, or with the current one to see the refusal): a mayor builds while paused, then presses undo"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "undo_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "undo_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 20 %s" % pa)
    b.ctl("saveat 20 %s" % pb)
    ok = MT.run_script(ctx, {"A": a, "B": b}, [("A", 2, "speed 4"), ("A", 3, "tool %s 131 7" % POLICE), ("B", 5, "pause")], 5, 300)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    a.ctl("tool %s 140 30" % PARK)                    # built while paused: the tool's Apply runs inside sc3undo's scope
    time.sleep(5)
    a.ctl("occ 140 30")
    b.ctl("occ 140 30")
    a.ctl("undo")                                    # A presses Ctrl+Z (sc3undo's own message)
    time.sleep(3)
    a.ctl("occ 140 30")
    b.ctl("occ 140 30")
    time.sleep(3)
    a.ctl("resume")
    ok = MT.run_script(ctx, {"A": a, "B": b}, [], 20, 600)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 20")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 20")
    time.sleep(2)
    MT.final_checks(ctx, a, b, 20, "undo")
    res = MT.compare_saves(ctx, pa, pb, "undo")
    if res:
        ctx.check(res[0], "undo: saves at 20 equal")
    for g in (a, b):
        ctx.say("%s cells: %s" % (g.tag, test_lines(g, r"TEST> cell \(140,30\)[^\r\n]*")))
        p = os.path.join(g.inst, "sc3undo.log")
        lines = [l for l in open(p, encoding="latin-1").read().splitlines() if re.search(r"APPLY>|UNDO>|REDO>", l)] if os.path.exists(p) else []
        ctx.say("%s sc3undo.log:\n  %s" % (g.tag, "\n  ".join(lines[-12:])))
    ctx.say("A sc3mp undo lines: %s" % test_lines(a, r"CMD> (undo|redo) refused[^\r\n]*"))


TESTS = {"modcmd": t_modcmd, "undo": t_undo}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30312)
    ap.add_argument("tests", nargs="+")
    ap.add_argument("--env", action="append", default=[], help="K=V for both games (repeatable)")
    a = ap.parse_args()
    MT.ENV["SC3RESIZE_CIVDLG"] = "0"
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
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
