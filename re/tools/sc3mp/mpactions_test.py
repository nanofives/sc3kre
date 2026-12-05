"""mpactions_test.py - the remaining player actions as session commands (stream mpactions, 2026-12-05): two games on one
PC, host + guest through the real session, all mods on (SC3MODS_LOCKSTEP=1), each action made by ONE mayor through the
path its UI takes (sc3mp test lines, sc3mp_cmd.c cmd_test_ctl), recorded, sent, and applied by sc3mp on both games at the
boundary.

  py -3.12 re/tools/sc3mp/mpactions_test.py --tree <dev\\mpactions\\tree> --inst <dev\\mpactions\\inst> --out <verify\\mpactions> <test> [...]

tests:
  probe     session up, a land-use map of the whole city from both games (to pick test spots), nothing else
  actions   zones 14 / 15 / 17, water and level strokes (level over the same mayor's pending raise), City Properties
            (name, mayor, description, style), a disaster from the guest through the menu command, ... ; hashes equal
            every boundary, saves equal, APPLY lines equal entry for entry, the touched cells equal in both games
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


def apply_lines(g):
    return [l.split("APPLY> ", 1)[1] for l in g.log().splitlines() if "APPLY> " in l]


def test_lines(g, rx):
    return [m.group(0) for m in re.finditer(rx, g.log())]


def strip_seq(lines):
    """APPLY lines without the 'k.sub seq N' prefix: the host and the guest number the same list the same way, but keep
    the comparison on the command text"""
    return [re.sub(r"^\S+ seq \d+ ", "", l) for l in lines]


def t_probe(ctx):
    """session up, a land-use map of the whole city from both games"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 1, "pause")], 2, 120)
    time.sleep(3)
    for g in (a, b):
        g.ctl("landuse 0 0 255 255")
        g.ctl("props")
    time.sleep(6)
    la = test_lines(a, r"TEST> landuse [^\r\n]*")
    lb = test_lines(b, r"TEST> landuse [^\r\n]*")
    ctx.say("landuse A:\n%s" % "\n".join(la))
    ctx.say("props A: %s" % test_lines(a, r"TEST> props[^\r\n]*"))
    ctx.check(la and la == lb, "probe: land use equal in both games (%d lines)" % len(la))


# Frankfurt cells, picked from the probe map (verify/mpactions/probe.log, both games equal): '.' = empty, '~' = water
AIRPORT = "232 108 237 113"         # zone 14 tool (SIMRCI zone tool, menu 0x10003006)
SEAPORT = "219 219 222 222"         # beside the river, menu 0x10003005
LANDFILL = "143 13 148 18"          # menu 0x10003004
BRIDGE1 = (63, 59, 63, 74)          # along z: land z 58..63, water z 64..69, land z 70..75
BRIDGE2 = (1, 146, 14, 146)         # along x: land x 0..6, water x 7..10, land x 11..18
THEME = (245, 136)                  # 10 x 10 empty square x 245..254, z 136..145 (a 4-piece lot is anchored at its min corner)
THEME_SITES = "245 136 246 137 230 118"   # tried in order by the multi test line, first that passes the check
SUBWAY = (234, 122)                 # 10 x 10 empty square x 230..239, z 118..127
HWY = (106, 3, 120, 3)              # 16 x 8 empty strip x 105..121, z 0..7
HWY2 = (106, 4, 120, 4)             # a highway is two lanes (rows); the On-ramp tool needs both (NET_RAMPS.md 1.1, netramp S0)
TERRAIN = (251, 112)                # 8 x 8 empty square x 248..255, z 109..116
WATER = (228, 99)                   # 8 x 8 empty square x 225..232, z 96..103
RAMP_SITES = [(119, 96), (123, 96)]  # Frankfurt's interchange: netramp arm T built stock strips at x 118..120 / 122..124, z 96

SCRIPT1 = [
    ("A", 3, "tool SIMRCI.DLL b7d0 10003006 " + AIRPORT),
    ("B", 4, "tool SIMRCI.DLL b7d0 10003005 " + SEAPORT),
    ("A", 5, "tool SIMRCI.DLL b7d0 10003004 " + LANDFILL),
    ("B", 7, "cheat 62e8630b"),                               # "I am weak": refused in a session
    ("A", 8, "road 1 %d %d %d %d" % BRIDGE1),
    ("B", 9, "road 1 %d %d %d %d" % BRIDGE2),
    ("A", 10, "multi " + THEME_SITES),                          # Theme Park: the 4-piece tool's check + commit calls
    ("B", 11, "tool SIMGEOM.DLL 9d3f 10004202 %d %d" % SUBWAY),  # Subway Station, the subway plop tool (kind 3)
    ("A", 12, "road 4 %d %d %d %d" % HWY),
    ("A", 12, "road 4 %d %d %d %d" % HWY2),
    ("B", 13, "cityname 0 Neustadt am Main"),
    ("A", 14, "cityname 2 Ana Maria"),
    ("B", 15, "scheme cur 0"),
    ("A", 16, "camto %d %d" % TERRAIN),
    ("A", 16, "tdrag level 6 6 3"),                           # on flat ground: the level tool refuses on a slope
    ("B", 22, "camto %d %d" % WATER),
    ("B", 22, "tdrag water 4 8 0"),
    ("A", 28, "pause"),
]
# more river crossings (probe map: water run with 5+ empty cells each side), tried while paused: the builder takes the
# ground as it is, so the ones it refuses show the same refusal on both PCs
BRIDGES_MORE = [(77, 47, 77, 61), (80, 44, 80, 59), (222, 206, 222, 223), (2, 146, 15, 146), (220, 221, 236, 221),
                (224, 225, 240, 225), (226, 228, 243, 228), (63, 58, 63, 75)]


def landuse(g, box):
    g.ctl("landuse " + box)


def rows_of(text, x0, x1):
    out = {}
    for m in re.finditer(r"TEST> landuse x=(\d+): (\S+)", text):
        x = int(m.group(1))
        if x0 <= x <= x1:
            out[x] = m.group(2)
    return out


def t_actions(ctx):
    """the remaining player actions as session commands: port zones, bridges, a 4-piece plop, a subway station, an on-ramp,
    City Properties, water and level strokes, a petition answered by both mayors, a cheat code, a fire from the guest's
    disaster menu; hashes equal every boundary, saves equal at day 60, APPLY lines equal, the cells equal"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "actions_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "actions_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat 60 %s" % pa)
    b.ctl("saveat 60 %s" % pb)
    t0 = time.time()
    ok = MT.run_script(ctx, {"A": a, "B": b}, SCRIPT1, 28, 900)
    ctx.check(ok, "script 1 ran to day 28 (pause from A)")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    sa, sb = MT.say_status(ctx, a), MT.say_status(ctx, b)
    ctx.check(sa.get("boundary") == sb.get("boundary"), "both paused at boundary %s / %s" % (sa.get("boundary"), sb.get("boundary")))
    # --- more bridges (paused: each applies as a sub-turn at once)
    for k, br in enumerate(BRIDGES_MORE):
        (a if k % 2 == 0 else b).ctl("road 1 %d %d %d %d" % br)
        time.sleep(2.5)
    # --- on-ramp: the On-ramp tool's own hover + click (posted) beside Frankfurt's highway (a strip needs the two-lane
    # highway, the lane past each end and a road past one end: NET_RAMPS.md 1.1); the next site only if nothing was recorded
    x0, z0, x1, z1 = HWY
    for (rx, rz) in RAMP_SITES:
        n0 = len(re.findall(r"CMD> on-ramp recorded", a.log()))
        a.ctl("camto %d %d" % (rx, rz))
        a.ctl("menucmd 10004302")                               # Onramps (MenuItem.INI)
        time.sleep(2)
        a.ctl("clickcell %d %d 0" % (rx, rz))                   # hover first: the tool's vt+0x54 builds the selection
        time.sleep(1.5)
        a.ctl("clickcell %d %d" % (rx, rz))
        time.sleep(4)
        for x in range(rx - 2, rx + 3):
            a.ctl("occ %d %d" % (x, rz))
        time.sleep(2)
        if len(re.findall(r"CMD> on-ramp recorded", a.log())) > n0:
            ctx.say("on-ramp recorded at (%d,%d)" % (rx, rz))
            break
    # --- petitions: the queue, a petition both mayors answer yes in the same pause
    for g in (a, b):
        g.ctl("petq")
    time.sleep(2)
    q = test_lines(a, r"TEST> petition \d+ closed 0[^\r\n]*")
    ctx.say("open petitions on A: %s" % q)
    pid = None
    m = re.search(r"TEST> petition (\d+) closed 0 .*open-check 1", "\n".join(q))
    if m:
        pid = m.group(1)
        a.ctl("petans %s 1" % pid)                              # both mayors answer yes in the same pause
        b.ctl("petans %s 1" % pid)
        time.sleep(5)
    else:
        ctx.say("no open petition in this city at this boundary")
    for g in (a, b):
        g.ctl("petq")
        g.ctl("disflag 1")                                      # every PC's own SimPrefs, as an owner would set them
    time.sleep(2)
    a.ctl("resume")
    script2 = [("A", 34, "camto %d %d" % TERRAIN), ("A", 34, "tdrag raise 8"),
               ("B", 46, "execmd 411ed8")]                     # Fire, from the guest: the disaster menu's own command
    # (SC3U cSC3CmdFireDisaster::Execute 0x00411ed8, made by cSC3CmdFactory::CreateCommand 0x00411523 for menu id 0xc26ce54d)
    ok = MT.run_script(ctx, {"A": a, "B": b}, script2, 60, 900)
    ctx.say("60 days in %.0f s" % (time.time() - t0))
    ctx.check(ok, "script 2 ran to day 60")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved at 60")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved at 60")
    time.sleep(2)
    sa, sb = MT.final_checks(ctx, a, b, 60, "actions")
    ctx.check(int(sa.get("hash_ok", "0")) >= 55, "actions: host compared >= 55 boundaries equal (%s)" % sa.get("hash_ok"))
    res = MT.compare_saves(ctx, pa, pb, "actions")
    if res:
        ctx.check(res[0], "actions: saves at boundary 60 equal (byte-identical, or only the camera record differs)")
    la, lb = apply_lines(a), apply_lines(b)
    ctx.say("A applied %d, B applied %d:\n  %s" % (len(la), len(lb), "\n  ".join(la)))
    ctx.check(la == lb, "actions: the APPLY lines of A and B are equal entry for entry (%d / %d)" % (len(la), len(lb)))
    want = [
        ("airport zone (A)", r"zone 14 .* ret 1"),
        ("seaport zone (B)", r"zone 15 .* ret 1"),
        ("landfill zone (A)", r"zone 17 .* ret 1"),
        ("a road drag over the river builds (any of 10)", r"net 1, 1\d cells, ret 1, [12] question"),
        ("theme park, 4 pieces (A)", r"4-piece plop .* ret 1"),
        ("subway station kind 3 (B)", r"building .* kind 3 ret 1"),
        ("highway (A)", r"net 4, .* ret 1"),
        ("city name (B)", r"city name = \"Neustadt am Main\""),
        ("mayor name (A)", r"mayor = \"Ana Maria\""),
        ("style mix (B)", r"scheme .* ret 1"),
        ("level stroke (A)", r"stroke level .* [1-9]\d* done"),
        ("water stroke (B)", r"stroke water .* [1-9]\d* done"),
        ("raise stroke (A)", r"stroke raise .* [1-9]\d* done"),
        ("on-ramp (A)", r"on-ramp .* ret 1"),
        ("petition answered (first)", r"petition %s answer 1 ret 1" % pid),
        ("petition answered again (second, refused)", r"petition %s answer 1: not open any more" % pid),
        ("fire from the guest's menu", r"msg: message 0x6373D4E2 "),
    ]
    if pid is None:
        want = [w for w in want if not w[0].startswith("petition")]
    for name, rx_ in want:
        ha = [l for l in la if re.search(rx_, l)]
        hb = [l for l in lb if re.search(rx_, l)]
        ctx.check(bool(ha) and ha == hb, "applied in both: %s -> %s" % (name, ha[:2] if ha else "NOT FOUND"))
    ctx.check(re.search(r"CMD> cheat code 0x62E8630B refused", b.log()) is not None, "cheat code refused on B with a chat line")
    ctx.check(re.search(r"TEST> cheat 0x62e8630b through the game's cheat manager \S+ \(vtable 0x004D7900\) slot 0x28: 0", b.log()) is not None,
              "the cheat went through the game's own cheat manager (vtable 0x004D7900, the slot DoDefaultCheatCodeProcessing calls)")
    ctx.check(not any("cheat" in l for l in la), "no cheat in the applied list")
    for g in (a, b):
        g.ctl("props")
        g.ctl("petq")
        g.ctl("landuse 0 0 255 255")
        for (x, z) in [(63, 66), (8, 146), THEME, SUBWAY, (113, 3), (113, 4)] + [(x, rz) for (rx, rz) in RAMP_SITES for x in (rx - 1, rx, rx + 1)]:
            g.ctl("occ %d %d" % (x, z))
    time.sleep(8)
    for rx_, what in [(r"TEST> props[^\r\n]*", "props"), (r"TEST> landuse [^\r\n]*", "land use"), (r"TEST> cell \(\d+,\d+\)[^\r\n]*", "cells"),
                      (r"TEST> petq: [^\r\n]*", "petition queue + funds")]:
        oa, ob = test_lines(a, rx_), test_lines(b, rx_)
        if what != "land use":
            ctx.say("%s A:\n  %s" % (what, "\n  ".join(oa[-8:])))
        ctx.check(oa and oa[-257 if what == "land use" else -1:] == ob[-257 if what == "land use" else -1:],
                  "actions: %s the same in both games" % what)


def solo_game(ctx, tag, env=None):
    e = dict(MT.ENV)
    e.update(env or {})
    g = T.Game(ctx, tag, city=MT.CITY, env=e)
    if not ctx.check(g.wait(lambda st: st.get("city"), 300, "city loaded"), "%s: city loaded" % tag):
        return None
    time.sleep(5)
    return g


def t_solo(ctx):
    """calibration, ONE game and no session (every call runs straight through): bridge drags with the ground around them,
    the theme park commit, the on-ramp geometry beside a new highway, the petition queue; then the bridge drags again in a
    second game with sc3resize ROADOVER off"""
    g = solo_game(ctx, "A")
    if not g:
        return
    g.ctl("alt 60 55 66 78")
    g.ctl("alt 0 143 18 149")
    for x, z in [(63, 61), (63, 62), (63, 63), (63, 70), (63, 71), (63, 72), (6, 146), (11, 146)]:
        g.ctl("occ %d %d" % (x, z))
    time.sleep(2)
    g.ctl("road 1 %d %d %d %d" % BRIDGE1)
    time.sleep(2)
    g.ctl("road 1 %d %d %d %d" % BRIDGE2)
    time.sleep(2)
    g.ctl("occ 63 66")
    g.ctl("occ 8 146")
    g.ctl("multi " + THEME_SITES)
    time.sleep(2)
    for dx in (-3, 0, 3):
        for dz in (-3, 0, 3):
            g.ctl("occ %d %d" % (THEME[0] + dx, THEME[1] + dz))
    g.ctl("road 4 %d %d %d %d" % HWY)
    time.sleep(2)
    g.ctl("road 4 %d %d %d %d" % HWY2)
    time.sleep(2)
    for z in range(0, 8):
        g.ctl("occ 113 %d" % z)
    g.ctl("petq")
    time.sleep(3)
    lanes = [int(m.group(1)) for m in re.finditer(r"TEST> cell \(113,(\d)\): occupant", g.log())]
    ctx.say("highway lanes at x=113: %s" % lanes)
    if lanes:
        s = max(lanes) + 1
        g.ctl("road 1 %d %d %d %d" % (HWY[0] + 7, s, HWY[2], s))
        time.sleep(2)
        g.ctl("camto %d %d" % (HWY[0] + 5, s))
        g.ctl("menucmd 10004302")
        time.sleep(2)
        g.ctl("clickcell %d %d 0" % (HWY[0] + 5, s))
        time.sleep(1)
        g.ctl("clickcell %d %d" % (HWY[0] + 5, s))
        time.sleep(3)
        for x in range(HWY[0] + 3, HWY[0] + 9):
            g.ctl("occ %d %d" % (x, s))
    time.sleep(3)
    for rx_ in [r"TEST> alt [^\r\n]*", r"TEST> road [^\r\n]*", r"TEST> cell [^\r\n]*", r"TEST> multi [^\r\n]*",
                r"TEST> petition [^\r\n]*", r"TEST> petq[^\r\n]*", r"TEST> click[^\r\n]*", r"CMD> network question[^\r\n]*",
                r"TEST> camto[^\r\n]*"]:
        ctx.say("\n".join(test_lines(g, rx_)) or ("(none: %s)" % rx_))
    g.kill()
    time.sleep(T.START_GAP)
    g2 = solo_game(ctx, "A2", {"SC3RESIZE_ROADOVER": "0"})
    if not g2:
        return
    g2.ctl("road 1 %d %d %d %d" % BRIDGE1)
    time.sleep(2)
    g2.ctl("road 1 %d %d %d %d" % BRIDGE2)
    time.sleep(2)
    g2.ctl("occ 63 66")
    g2.ctl("occ 8 146")
    time.sleep(2)
    ctx.say("ROADOVER off:\n" + "\n".join(test_lines(g2, r"(TEST> road|TEST> cell|CMD> network question)[^\r\n]*")))
    g2.kill()


TESTS = {"probe": t_probe, "actions": t_actions, "solo": t_solo}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30314)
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
        time.sleep(T.START_GAP)
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
