"""mpfeedback_test.py - live tests of the session tool feedback and terrain strokes (stream mpfeedback, 2026-12-04).

Two games at most, windowed, posted input only: the terrain drags are WM_LBUTTONDOWN / WM_MOUSEMOVE / WM_LBUTTONUP posted to
the game window by sc3mp's test line `tdrag` (the path a player's mouse takes through the game's input), the other actions
are the game's own tools through mpturn's `tool` / `road` lines. Uses mptest.py's Game / Ctx and mpturn_test.py's helpers.

  py -3.12 re/tools/sc3mp/mpfeedback_test.py --tree <dev\\mpfeedback\\tree> --inst <dev\\mpfeedback\\inst> --out <verify\\mpfeedback> <test> [...]
tests:
  probe     one game, no session: the cells under the view centre and around it (where to aim), one picture
  terrain   the same posted raise drags in (1) one game without a session (stock), (2) a session with strokes, (3) a session
            with SC3MP_STROKE=0 (one record per commit, as before); vertex altitudes of the area compared; hashes equal
  feedback  a session at speed 1: A zones, builds a road and a police station and raises ground; pictures of A and B right
            after the clicks (A shows the placeholder and the pending money, B nothing yet) and after the apply; the
            pending queue empties; hashes equal and saves identical at the end
Prints one "[N/M] name PASS|FAIL" line per test. Pictures: <out>/owner_shots/*.png + *_1400.jpg (BMP dumps deleted).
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

CITY = MT.CITY
ENV = {"SC3MODS_LOCKSTEP": "1", "SC3MP_TEST": "1", "SC3RESIZE_CIVDLG": "0"}
A = None   # argparse namespace
# feedback test: Farmsville, open ground in the start view (cityprobe 2026-12-04: occ = no occupant, zone 0; canraise = 1)
FB_CITY = "Farmsville.sc3"
FB_ZONE = (123, 158, 126, 160)      # residential low, 4 x 3
FB_ROAD = (137, 157, 137, 163)      # 7 cells
FB_PARK = (138, 159)                # small park 1 x 1
FB_RAISE = (124, 162)               # raise drag point
FB_RAISE_EST = (225, 0)             # its screen offset from the client centre, estimated from the probe grid


# ------------------------------------------------------------------ pictures (sc3resize FRAMEDUMP)
def shots_dir(ctx):
    d = os.path.join(os.path.abspath(ctx.a.out), "owner_shots")
    os.makedirs(d, exist_ok=True)
    return d


def fd_env(ctx, tag):
    prefix = os.path.join(shots_dir(ctx), "fd_%s_%s_" % (ctx.name, tag))
    return prefix, {"SC3RESIZE_FRAMEDUMP": prefix}


def shot(ctx, g, name, timeout=15):
    """ask the game for its next presented frame; keep it as PNG + a 1400 px JPEG"""
    prefix = g.fd_prefix
    bmp = prefix + name + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    with open(prefix + "req", "w") as f:
        f.write(name + "\n")
    t0 = time.time()
    while time.time() - t0 < timeout:
        if os.path.exists(bmp) and not os.path.exists(prefix + "req"):
            time.sleep(0.3)
            break
        time.sleep(0.1)
    else:
        ctx.say("%s: no frame for %s" % (g.tag, name))
        return None
    from PIL import Image
    out = os.path.join(shots_dir(ctx), "%s_%s.png" % (ctx.name, name))
    im = Image.open(bmp).convert("RGB")
    im.save(out)
    w, h = im.size
    if w > 1400:
        im = im.resize((1400, int(h * 1400 / w)), Image.LANCZOS)
    im.save(out[:-4] + "_1400.jpg", quality=85)
    os.remove(bmp)
    ctx.say("%s: picture %s (%dx%d)" % (g.tag, os.path.basename(out), w, h))
    return out


# ------------------------------------------------------------------ log readers
def log_after(g, mark):
    s = g.log()
    return s[mark:] if mark <= len(s) else s


def wait_new(g, rx, mark, timeout, what):
    t0 = time.time()
    r = re.compile(rx)
    while time.time() - t0 < timeout:
        m = r.search(log_after(g, mark))
        if m:
            g.ctx.say("%s: log '%s' after %.1f s" % (g.tag, m.group(0)[:200], time.time() - t0))
            return m
        if not g.alive():
            return None
        time.sleep(0.3)
    g.ctx.say("%s: TIMEOUT waiting for %s (%s)" % (g.tag, rx, what))
    return None


def center(g, ox=0, oy=0):
    mark = len(g.log())
    g.ctl("center %d %d" % (ox, oy))
    m = wait_new(g, r"TEST> center \((-?\d+),(-?\d+)\) of (\d+)x(\d+): pick (\d) cell \((-?\d+),(-?\d+)\)", mark, 10, "center")
    return (int(m.group(6)), int(m.group(7))) if m and m.group(5) == "1" else None


def altitudes(g, x0, z0, x1, z1):
    mark = len(g.log())
    g.ctl("alt %d %d %d %d" % (x0, z0, x1, z1))
    m = wait_new(g, r"TEST> alt \[[^\]]*\] fnv ([0-9A-F]{8}), funds (-?\d+)", mark, 10, "alt")
    if not m:
        return None, None, None
    rows = re.findall(r"TEST> alt x=(-?\d+):([ \d]*)", log_after(g, mark))
    grid = {int(x): [int(v) for v in vals.split()] for x, vals in rows}
    return m.group(1), grid, int(m.group(2))


def drag(g, kind, moves, dx, dy, ox, oy, per=1, timeout=60):
    mark = len(g.log())
    g.ctl("tdrag %s %d %d %d %d %d %d" % (kind, moves, dx, dy, ox, oy, per))
    m1 = wait_new(g, r"TEST> tdrag \w+: tool[^\r\n]*", mark, 15, "tool installed")
    m2 = wait_new(g, r"TEST> tdrag done[^\r\n]*", mark, timeout, "drag done")
    return m1, m2


def grid_text(grid):
    return "\n".join("x=%d: %s" % (x, " ".join("%3d" % v for v in grid[x])) for x in sorted(grid))


# ------------------------------------------------------------------ session (per-game env, for the frame dumps)
def session_up(ctx, env_extra=None, pictures=False, city=None):
    city = city or CITY
    envs = {}
    for tag in ("A", "B"):
        e = dict(ENV)
        e.update(env_extra or {})
        if pictures:
            p, fe = fd_env(ctx, tag)
            e.update(fe)
            envs[tag] = (e, p)
        else:
            envs[tag] = (e, None)
    a = T.Game(ctx, "A", city=city, env=envs["A"][0])
    a.fd_prefix = envs["A"][1]
    if not ctx.check(a.wait(lambda st: st.get("city"), 300, "city loaded"), "A city loaded"):
        return a, None
    a.ctl("host %d Ana" % ctx.a.port)
    if not ctx.check(a.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting"), "A hosting"):
        return a, None
    ctx.gap()
    b = T.Game(ctx, "B", city=city, env=envs["B"][0])
    b.fd_prefix = envs["B"][1]
    if not ctx.check(b.wait(lambda st: st.get("city"), 300, "city loaded"), "B city loaded"):
        return a, b
    b.ctl("join 127.0.0.1 %d Beto" % ctx.a.port)
    ok = b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "welcomed")
    if not ctx.check(ok, "B welcomed"):
        return a, b
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF", "PRESTART"), 240, "A running"), "A RUNNING with turns")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF", "PRESTART"), 60, "B running"), "B RUNNING with turns")
    return a, b


def wait_day(ctx, games, day, timeout=300):
    return MT.run_script(ctx, games, [], day, timeout)


def find_offset(g, target, est, span=48, step=8):
    """the screen offset (from the client centre) whose cell is `target`, searched around `est`"""
    best = None
    for r in range(0, span + 1, step):
        for oy in range(est[1] - r, est[1] + r + 1, step):
            for ox in range(est[0] - r, est[0] + r + 1, step):
                if max(abs(ox - est[0]), abs(oy - est[1])) != r:
                    continue
                c = center(g, ox, oy)
                if c == tuple(target):
                    return ox, oy
                if c and best is None:
                    best = None
    return None


# ------------------------------------------------------------------ tests
def t_probe(ctx):
    """one game, no session: cells under the view centre and around it; one picture"""
    p, fe = fd_env(ctx, "P")
    e = dict(ENV)
    e.update(fe)
    g = T.Game(ctx, "P", city=CITY, env=e)
    g.fd_prefix = p
    if not ctx.check(g.wait(lambda st: st.get("city"), 300, "city loaded"), "city loaded"):
        return
    time.sleep(8)
    for ox, oy in ((0, 0), (-250, 0), (250, 0), (0, -180), (0, 180), (-250, -180), (250, 180), (-250, 180), (250, -180)):
        c = center(g, ox, oy)
        ctx.say("offset (%d,%d) -> cell %s" % (ox, oy, c))
        if c:
            g.ctl("occ %d %d" % c)
    time.sleep(2)
    for l in re.findall(r"TEST> cell \([^\r\n]*", g.log()):
        ctx.say(l)
    ctx.check(shot(ctx, g, "probe_view"), "picture of the view")
    # where can the raise tool act? cells under a grid of screen offsets, and the CanRaise + clearing check around the centre
    c0 = center(g, 0, 0)
    for oy in range(-240, 241, 60):
        row = []
        for ox in range(-360, 241, 60):
            row.append("%s" % (center(g, ox, oy),))
        ctx.say("oy %4d: %s" % (oy, " ".join(row)))
    if c0:
        mark = len(g.log())
        g.ctl("canraise %d %d %d %d" % (c0[0] - 20, c0[1] - 30, c0[0] + 20, c0[1] + 30))
        time.sleep(2)
        ctx.say("canraise from (%d,%d):\n%s" % (c0[0] - 20, c0[1] - 30, "\n".join(re.findall(r"TEST> canraise [^\r\n]*", log_after(g, mark)))))
    c = center(g, ctx.a.ox, ctx.a.oy)
    if c:   # does a posted drag reach the raise tool? (no session: stock behaviour)
        area = area_of(c)
        b0 = altitudes(g, *area)
        m1, m2 = drag(g, "raise", 6, 0, 0, ctx.a.ox, ctx.a.oy)
        time.sleep(2)
        b1 = altitudes(g, *area)
        ctx.say("before fnv %s funds %s\n%s\nafter fnv %s funds %s\n%s" % (b0[0], b0[2], grid_text(b0[1] or {}), b1[0], b1[2], grid_text(b1[1] or {})))
        ctx.check(m2 and b0[0] != b1[0], "a posted raise drag changed the ground under the drag point %s" % (c,))
        shot(ctx, g, "probe_after_raise")


DRAGS = [   # (kind, moves, dx, dy) at offset (ox, oy) given on the command line
    ("raise", 12, 0, 0),     # 12 steps on one spot: the hill grows under the cursor
    ("raise", 10, 7, 0),     # a line of steps
]


def area_of(c, pad=6):
    return c[0] - pad, c[1] - pad, c[0] + pad + 6, c[1] + pad + 6


def do_drags(ctx, g, ox, oy):
    """the DRAGS on game g (aimed at the offset); returns the area measured"""
    c = center(g, ox, oy)
    ctx.check(c, "%s: cell under the drag point (%d,%d): %s" % (g.tag, ox, oy, c))
    if not c:
        return None
    for kind, moves, dx, dy in DRAGS:
        m1, m2 = drag(g, kind, moves, dx, dy, ox, oy)
        ctx.check(m2, "%s: posted drag %s %d moves (%d,%d) px done" % (g.tag, kind, moves, dx, dy))
        time.sleep(1.5)
    return c


def raised(before, after):
    """(volume, vertices, peak): altitude units added by the drags over the area"""
    vol = n = 0
    peak = 0
    for x in after:
        for i, v in enumerate(after[x]):
            d = v - before[x][i]
            vol += d
            n += d > 0
            peak = max(peak, v)
    return vol, n, peak


TERRAIN_MODES = [   # (name, env, pause the session before the drags)
    ("strokes", {}, False),
    ("strokes-paused", {}, True),
    ("per-commit", {"SC3MP_STROKE": "0"}, False),
]


def t_terrain(ctx):
    """the same posted raise drags: stock (no session), sessions with strokes (running, paused), one record per commit"""
    ox, oy = ctx.a.ox, ctx.a.oy
    res = {}
    # (1) stock: one game, no session
    s = T.Game(ctx, "S", city=CITY, env=dict(ENV))
    if not ctx.check(s.wait(lambda st: st.get("city"), 300, "city loaded"), "S city loaded"):
        return
    time.sleep(8)
    c = center(s, ox, oy)
    if not ctx.check(c, "S: cell under the drag point: %s" % (c,)):
        return
    area = area_of(c)
    b0 = altitudes(s, *area)
    do_drags(ctx, s, ox, oy)
    time.sleep(2)
    r = altitudes(s, *area)
    res["stock"] = (r, raised(b0[1], r[1]), b0[2] - r[2])
    ctx.say("stock: raised %s, spent $%d, fnv %s\n%s" % (res["stock"][1], res["stock"][2], r[0], grid_text(r[1] or {})))
    s.kill()
    ctx.started.remove(s)
    time.sleep(T.START_GAP)
    # (2) sessions: A drags, B watches
    for mode, extra, paused in TERRAIN_MODES:
        a, b = session_up(ctx, extra)
        if not (a and b) or a.status().get("state") != "RUNNING":
            return
        games = {"A": a, "B": b}
        wait_day(ctx, games, 2, 300)
        if paused:
            a.ctl("pause")
            ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "%s: A paused" % mode)
            ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "%s: B paused" % mode)
        before = altitudes(a, *area)
        ctx.check(before[0] == altitudes(b, *area)[0] == b0[0], "%s: A and B ground before the drags = the stock game's" % mode)
        ca = do_drags(ctx, a, ox, oy)
        ctx.check(ca == c, "%s: the drag point is the same cell as in the stock game (%s / %s)" % (mode, ca, c))
        if paused:
            time.sleep(4)
        else:
            wait_day(ctx, games, MT.tday(a.status()) + 4, 300)
        ra, rb = altitudes(a, *area), altitudes(b, *area)
        rs = raised(before[1], ra[1])
        res[mode] = (ra, rs)
        ctx.say("%s: raised %s (stock %s), A fnv %s / B fnv %s\n%s" % (mode, rs, res["stock"][1], ra[0], rb[0], grid_text(ra[1] or {})))
        ctx.check(ra[0] == rb[0], "%s: A and B ground equal after the drags (%s / %s)" % (mode, ra[0], rb[0]))
        st = MT.say_status(ctx, a)
        ctx.check(st.get("hash_bad") == "0", "%s: no hash mismatch (hash_ok %s)" % (mode, st.get("hash_ok")))
        al = a.log()
        ctx.say("A stroke lines (%d):\n%s" % (len(re.findall(r"CMD> stroke [^\r\n]*", al)), "\n".join(re.findall(r"CMD> stroke [^\r\n]*", al)[:30])))
        ctx.say("A stroke applies:\n" + "\n".join(re.findall(r"APPLY[^\r\n]*stroke[^\r\n]*", al)[:30]))
        ctx.say("A raise/demolish_t records: %d" % len(re.findall(r"CMD> local (raise|demolish_t)", al)))
        sv = res["stock"][1][0]
        if mode == "strokes-paused":
            ctx.check(ra[0] == res["stock"][0][0], "strokes-paused: the same ground as the stock game, vertex for vertex (%s / %s)" % (ra[0], res["stock"][0][0]))
        elif mode == "strokes":
            ctx.check(abs(rs[0] - sv) <= max(3, sv // 10) and rs[2] <= res["stock"][1][2],
                      "strokes: raised volume within 10%% of stock and no higher peak (%s / stock %s)" % (rs, res["stock"][1]))
        else:
            ctx.say("per-commit (one record per commit, before this stream): raised %s vs stock %s: %+d units (%+.0f%%)"
                    % (rs, res["stock"][1], rs[0] - sv, 100.0 * (rs[0] - sv) / max(1, sv)))
        if paused:
            a.ctl("resume")
            time.sleep(2)
        for g in (a, b):
            g.kill()
            ctx.started.remove(g)
            ctx.lf.write(ctx.scrub("\n----- %s %s sc3mp.log\n%s\n" % (mode, g.tag, g.log())))
        time.sleep(T.START_GAP)
    ctx.say("SUMMARY raised (volume, vertices, peak): " + ", ".join("%s %s" % (k, v[1]) for k, v in res.items()))


def t_feedback(ctx):
    """speed 1: A's actions show at once on A (placeholder + pending money), nothing on B until the apply; then equal"""
    a, b = session_up(ctx, {}, pictures=True, city=FB_CITY)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    pa = os.path.join(os.path.abspath(ctx.a.out), "feedback_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "feedback_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    games = {"A": a, "B": b}
    wait_day(ctx, games, 1, 120)
    a.ctl("speed 1")
    wait_day(ctx, games, 3, 300)
    off = find_offset(a, FB_RAISE, FB_RAISE_EST)
    ctx.check(off, "screen offset over the raise cell %s: %s" % (FB_RAISE, off))
    if not off:
        return
    ox, oy = off
    shot(ctx, a, "A0_before")
    shot(ctx, b, "B0_before")
    mark = len(a.log())
    # the game's own tools, as a click reaches them (mpturn lines), on open ground of Farmsville in the start view (probed
    # with occ: no occupant, zone 0): residential zone, road, small park
    a.ctl("tool SIMRCI.DLL b7d0 10003101 %d %d %d %d" % FB_ZONE)
    a.ctl("road 1 %d %d %d %d" % FB_ROAD)
    a.ctl("tool SIMGEOM.DLL 970f 10006601 %d %d" % FB_PARK)
    m = wait_new(a, r"TEST> tool SIMGEOM[^\r\n]*", mark, 20, "park placed")
    a.ctl("hover 60 470")   # the tool's cost label off the action area (posted move, the cursor is not touched)
    time.sleep(0.6)
    a.ctl("pend")
    wait_new(a, r"FB> \d+ pending, \$\d+ pending[^\r\n]*", mark, 10, "pending report")
    sa = shot(ctx, a, "A1_pending")
    sb = shot(ctx, b, "B1_not_yet")
    al = log_after(a, mark)
    ctx.say("A pending report:\n" + "\n".join(re.findall(r"FB> pending \d+:[^\r\n]*", al)))
    marked = re.findall(r"FB> pending \d+: (\w+), cost \$\d+, cells[^:]*: (\d+) of (\d+) marked now", al)
    ctx.check(marked and all(int(m_[1]) == int(m_[2]) for m_ in marked if m_[0] in ("zone", "net", "building")),
              "every cell of the pending zone, road and park holds the mark at picture time (%s)" % (marked,))
    ctx.check(re.search(r"FB> marks: [1-9]\d* cell\(s\) drawn", al), "A drew the placeholder cells at once")
    ctx.check(re.search(r"FB> funds shown to the control bar: [^\r\n]* pending", al), "A's funds field showed the pending money")
    ctx.say("A feedback lines:\n" + "\n".join(re.findall(r"FB> [^\r\n]*", al)[:20]))
    # terrain: a posted raise drag (strokes)
    a.ctl("tdrag raise 8 0 0 %d %d 2" % (ox, oy))   # 8 moves on the spot, 2 per 250 ms
    wait_new(a, r"TEST> tdrag done[^\r\n]*", mark, 30, "drag done")
    a.ctl("hover 60 470")
    time.sleep(0.6)
    shot(ctx, a, "A2_raise_pending")
    shot(ctx, b, "B2_raise_not_yet")
    # wait for every one of A's records to come back: pending 0
    t0 = time.time()
    while time.time() - t0 < 60:
        mk = len(a.log())
        a.ctl("pend")
        mm = wait_new(a, r"FB> (\d+) pending, \$(-?\d+) pending[^\r\n]*", mk, 10, "pending report")
        if mm and mm.group(1) == "0":
            break
        time.sleep(1)
    ctx.check(mm and mm.group(1) == "0", "A's pending queue emptied once its records were applied")
    al = log_after(a, mark)
    ctx.check(re.search(r"FB> marks: \d+ cell\(s\) drawn, [1-9]\d* taken back", al), "A took the placeholder cells back after the apply")
    a.ctl("hover 60 470")
    time.sleep(1.0)
    shot(ctx, a, "A3_applied")
    shot(ctx, b, "B3_applied")
    a.ctl("speed 4")
    d = MT.tday(a.status())
    a.ctl("saveat %d %s" % (d + 10, pa))
    b.ctl("saveat %d %s" % (d + 10, pb))
    ok = wait_day(ctx, games, d + 10, 600)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "A saved"), "A saved")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 120, "B saved"), "B saved")
    time.sleep(2)
    sa, sb = MT.final_checks(ctx, a, b, d + 10, "feedback")
    res = MT.compare_saves(ctx, pa, pb, "feedback")
    if res:
        ctx.check(res[0], "feedback: saves identical (or only the camera record differs)")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)


def t_undo(ctx):
    """paused session: A's raise drag (several stroke commands of one press) is one undo entry: undo -> the ground before on
    both, redo -> the raised ground on both; hashes equal"""
    ox, oy = ctx.a.ox, ctx.a.oy
    a, b = session_up(ctx, {})
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    games = {"A": a, "B": b}
    wait_day(ctx, games, 2, 300)
    a.ctl("pause")
    ctx.check(a.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "A paused"), "A paused")
    ctx.check(b.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "B paused"), "B paused")
    c = center(a, ox, oy)
    area = area_of(c)
    g0 = altitudes(a, *area)
    mark = len(a.log())
    m1, m2 = drag(a, "raise", 12, 0, 0, ox, oy)
    time.sleep(3)
    g1a, g1b = altitudes(a, *area), altitudes(b, *area)
    n_str = len(re.findall(r"CMD> stroke raise[^\r\n]*press (\d+)", log_after(a, mark)))
    presses = set(re.findall(r"CMD> stroke raise[^\r\n]*press (\d+)", log_after(a, mark)))
    ctx.check(g1a[0] == g1b[0] and g1a[0] != g0[0], "the drag raised the ground, equal on both (%s / %s, before %s)" % (g1a[0], g1b[0], g0[0]))
    ctx.check(n_str >= 2 and len(presses) == 1, "the press made %d stroke command(s) with one press id %s" % (n_str, sorted(presses)))
    a.ctl("undo")
    time.sleep(4)
    g2a, g2b = altitudes(a, *area), altitudes(b, *area)
    ctx.say("A undo lines:\n" + "\n".join(re.findall(r"(?:APPLY[^\r\n]*undo[^\r\n]*|UNDO>[^\r\n]*)", log_after(a, mark))[:10]))
    ctx.check(g2a[0] == g2b[0] == g0[0], "one undo took the whole drag back on both (%s / %s, before %s)" % (g2a[0], g2b[0], g0[0]))
    a.ctl("redo")
    time.sleep(4)
    g3a, g3b = altitudes(a, *area), altitudes(b, *area)
    ctx.check(g3a[0] == g3b[0] == g1a[0], "redo put the raised ground back on both (%s / %s, raised %s)" % (g3a[0], g3b[0], g1a[0]))
    a.ctl("resume")
    d = MT.tday(a.status())
    wait_day(ctx, games, d + 10, 300)
    st = MT.say_status(ctx, a)
    ctx.check(st.get("hash_bad") == "0", "no hash mismatch (hash_ok %s)" % st.get("hash_ok"))


TESTS = {"probe": t_probe, "terrain": t_terrain, "feedback": t_feedback, "undo": t_undo}


def main():
    global A
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30320)
    ap.add_argument("--ox", type=int, default=120, help="drag / action point: x offset from the client centre (px)")
    ap.add_argument("--oy", type=int, default=60)
    ap.add_argument("--env", action="append", default=[], help="K=V for every game (repeatable)")
    ap.add_argument("tests", nargs="+")
    A = ap.parse_args()
    for kv in A.env:
        k, v = kv.split("=", 1)
        ENV[k] = v
    names = list(TESTS) if A.tests == ["all"] else A.tests
    res = []
    for i, n in enumerate(names, 1):
        ctx = T.Ctx(A, n)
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
