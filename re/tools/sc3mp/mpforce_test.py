"""mpforce_test.py - Force tunnel / Force bridge and avenue undo in a two-game loopback session (stream mpforce,
round 2026-12-09 part 2).

  py -3.12 re/tools/sc3mp/mpforce_test.py --tree <dev\\mpforce\\tree> --inst <dev\\mpforce\\inst> --out <dir> all

Both games start in Avenida mode (SC3RESIZE_ROADMENU_MODE=1, same env: the session's mod-set check compares SC3*
switches), so every road drag is a 2-row avenue: one netrows record per drag (sc3mp_cmd.c MPFORCE). City: Roadless
Paradise (128 map, water 80, land 82, a hill of 86 at x 100..110 z 17..30; terrain read with fb_probe.py alt). The host's
funds are raised before the session starts (set_funds.py), so the transfer gives both games the same city.

Cases, each a real Road tool drag with posted window messages (roadover_drive.py drag), the force mode set with the
game's own keys (F9 tunnel, F10 bridge; the road panel boxes follow the shared mode), one case per mayor:
  tunnel  A (96..114, 24) through the hill, B (110..124, 6) on flat land
  water   A (78..99, 27) and B (60..90, 95): across water where the stock compute refuses (FBWATER, lowbank A7 / A8)
  land    A (100..118, 42), B (100..118, 55): flat land, the bridge type window answered by
          SC3NETMOD_BRIDGEPICK_AUTO (A 3, B 4: not the game's own pick; record-time only, left out of the mod check)
After each case: the APPLY line of that record on both games, every cell of the rows' lines (fb_probe line) and every
vertex height of the drag's box (fb_probe alt) compared between the games, the host's hash_bad.
Undo: session paused, B drags a plain avenue (110..122, 14) while paused, then Ctrl+Z (sc3undo through the session):
both rows gone on both games after ONE undo. Resume, run to SAVE_DAY (MPFORCE_SAVE_DAY, default 60), saves compared
(cmpsec, camera record aside), boundary hashes equal.
Pictures: side by side per case (each game's own frame dump), JPEG ~1400 px in --shots.
Prints "[N/M] name PASS|FAIL" per check (mptest.Ctx).
"""
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
NETMOD = os.path.join(TOOLS, "netmod")
sys.path[:0] = [HERE, os.path.join(TOOLS, "mplan"), TOOLS]
import mptest as T  # noqa: E402
import mplan  # noqa: E402
import mpturn_test as M  # noqa: E402

T.Game = mplan.LoopbackGame
CITY = os.environ.get("MPFORCE_CITY", "Roadless Paradise.sc3")
SAVE_DAY = int(os.environ.get("MPFORCE_SAVE_DAY", "30"))   # days played after the last action
VK_F9, VK_F10 = 0x78, 0x79
CASES = [   # (game, name, key, start, end, zoom)
    ("A", "tunnel_A", VK_F9, (96, 24), (114, 24), 2),
    ("B", "tunnel_B", VK_F9, (110, 6), (124, 6), 2),
    ("A", "water_A", VK_F10, (78, 27), (99, 27), 1),
    ("B", "water_B", VK_F10, (60, 95), (90, 95), 1),
    ("A", "land_A", VK_F10, (100, 42), (118, 42), 2),
    ("B", "land_B", VK_F10, (100, 55), (118, 55), 2),
]
UNDO = ((110, 14), (122, 14))
UNDO_FT = ((114, 33), (126, 33))   # A: a forced tunnel avenue made while paused, then undone (terrain included)


def tool(ctx, g, args, env=None, timeout=180):
    e = dict(os.environ, SC3_PID=str(g.pid), SC3_CITY=os.path.join(ctx.tree, "Cities", CITY), SC3_LAB_DIR=g.lab)
    e.update(env or {})
    try:
        r = subprocess.run([sys.executable, "-B"] + args, capture_output=True, text=True, env=e, cwd=g.lab, timeout=timeout)
    except subprocess.TimeoutExpired:
        ctx.say("  %s %s: TIMEOUT" % (g.tag, os.path.basename(args[0])))
        return ""
    out = (r.stdout + r.stderr).strip().splitlines()
    ctx.say("  %s %s %s -> %s" % (g.tag, os.path.basename(args[0]), " ".join(args[1:])[:120], out[-1][:200] if out else ""))
    return r.stdout


def rd(ctx, g, *a, **k):
    return tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py")] + list(a), **k)


def lab(g):
    g.lab = os.path.join(os.path.abspath(g.ctx.a.out), "lab_" + g.tag)
    os.makedirs(g.lab, exist_ok=True)


def box_of(p0, p1, m=3):
    return (min(p0[0], p1[0]) - m, min(p0[1], p1[1]) - m, max(p0[0], p1[0]) + m, max(p0[1], p1[1]) + m)


def cells(ctx, g, bx, tag):
    """every surface piece in the box, line by line (fb_probe line), {x,z: piece.state}"""
    out = os.path.join(os.path.abspath(ctx.a.out), "cells_%s_%s.json" % (g.tag, tag))
    args = [os.path.join(NETMOD, "spb_cells.py"), out]
    for z in range(bx[1], bx[3] + 1):
        args += ["%d,%d" % (bx[0], z), "%d,%d" % (bx[2], z)]
    tool(ctx, g, args, env={"SC3_FORCE_PAUSED": "1"})
    try:
        return json.load(open(out))
    except (OSError, ValueError):
        return {}


def heights(ctx, g, bx, tag):
    out = tool(ctx, g, [os.path.join(NETMOD, "fb_probe.py"), "alt", "%d,%d" % (bx[0], bx[1]), "%d,%d" % (bx[2], bx[3])],
               env={"SC3_FORCE_PAUSED": "1"})
    rows = [l.rstrip() for l in out.splitlines() if re.match(r"^\s+\d+ ", l)]
    with open(os.path.join(os.path.abspath(ctx.a.out), "alt_%s_%s.txt" % (g.tag, tag)), "w") as f:
        f.write("\n".join(rows) + "\n")
    return rows


def applies(g):
    return [l.split("] ", 1)[-1] for l in g.log().splitlines() if "APPLY> " in l]


def netmod_lines(g, rx):
    try:
        with open(os.path.join(g.inst, "sc3netmod.log"), "r", encoding="latin-1") as f:
            return [re.sub(r"^\[[^\]]*\]\[[^\]]*\] ", "", l.rstrip()) for l in f if re.search(rx, l)]
    except OSError:
        return []


def frame(ctx, g, tag):
    pre = os.path.join(os.path.abspath(ctx.a.out), "dump_" + g.tag + "_")
    with open(pre + "req", "w") as f:
        f.write(tag + "\n")
    bmp = pre + tag + ".bmp"
    t0 = time.time()
    while time.time() - t0 < 15 and not os.path.exists(bmp):
        time.sleep(0.3)
    time.sleep(0.5)
    if not os.path.exists(bmp):
        ctx.say("frame %s %s: not written" % (g.tag, tag))
        return None
    from PIL import Image
    im = Image.open(bmp).convert("RGB")
    im.load()
    os.remove(bmp)
    return im


def pictures(ctx, a, b, name, at, zoom=2):
    ims = []
    for g in (a, b):
        for _ in range(2):
            rd(ctx, g, "cam", "%d,%d" % at, str(zoom))
        time.sleep(1.0)
        ims.append(frame(ctx, g, name))
    if None in ims:
        return
    from PIL import Image, ImageDraw
    w, h = ims[0].size
    sheet = Image.new("RGB", (2 * w + 8, h + 24), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    for i, im in enumerate(ims):
        sheet.paste(im, (i * (w + 8), 24))
        d.text((i * (w + 8) + 6, 5), "%s, %s, camera on %d,%d" % (("host A", "guest B")[i], name, at[0], at[1]), fill=(255, 255, 0))
    sheet = sheet.resize((1400, round(sheet.height * 1400 / sheet.width)), Image.LANCZOS)
    os.makedirs(ctx.a.shots, exist_ok=True)
    out = os.path.join(ctx.a.shots, "mp_%s.jpg" % name)
    sheet.save(out, quality=88)
    ctx.say("picture %s" % out)


def wait_apply(ctx, games, n0, what, timeout=90):
    """until every game logged a new APPLY line; returns {tag: [new lines]}"""
    t0 = time.time()
    while time.time() - t0 < timeout:
        new = {g.tag: applies(g)[n0[g.tag]:] for g in games}
        if all(new.values()):
            time.sleep(6)   # the boundary's other records and the retile passes
            return {g.tag: applies(g)[n0[g.tag]:] for g in games}
        time.sleep(1)
    ctx.say("TIMEOUT waiting for the apply of %s" % what)
    return {g.tag: applies(g)[n0[g.tag]:] for g in games}


def strip_seq(lines):
    """the APPLY lines after the prefix: boundary, host seq (player in the top byte), class, result: equal on every PC"""
    return [l.split("APPLY> ", 1)[-1] for l in lines]


def second_tree(ctx, ini):
    """a hard-linked copy of the tree whose mods\netmod\bridgeprice.ini says other factors (spb_mp_test pattern)"""
    import shutil
    t2 = os.path.join(os.path.dirname(ctx.tree), "tree_price")
    if not os.path.isdir(t2):
        subprocess.run([sys.executable, "-B", os.path.join(NETMOD, "link_tree.py"), ctx.tree, t2], check=True, capture_output=True)
        shutil.copy2(os.path.join(ctx.tree, "Apps", "SC3U.exe"), os.path.join(t2, "Apps", "SC3U.exe.tmp"))
        os.replace(os.path.join(t2, "Apps", "SC3U.exe.tmp"), os.path.join(t2, "Apps", "SC3U.exe"))
        for f in os.listdir(os.path.join(ctx.tree, "Apps")):
            if f.lower() == "sc3mods.dll" and not os.path.exists(os.path.join(t2, "Apps", f)):
                os.link(os.path.join(ctx.tree, "Apps", f), os.path.join(t2, "Apps", f))
    p = os.path.join(t2, "mods", "netmod", "bridgeprice.ini")
    if os.path.exists(p):
        os.remove(p)   # a link would write through to the source tree
    with open(p, "w") as f:
        f.write(ini)
    return t2


PRICE_A = "[factors]\nstock_arch=2.0\nbridge_deco_statues=3.0\n"
PRICE_B = "[factors]\nstock_arch=0.5\nbridge_deco_statues=1.5\n"


def t_price(ctx):
    """bridgeprice.ini differs between the PCs: each record carries its PC's factor, every PC charges that"""
    p = os.path.join(ctx.tree, "mods", "netmod", "bridgeprice.ini")
    if os.path.exists(p):
        os.remove(p)
    with open(p, "w") as f:
        f.write(PRICE_A)
    t2 = second_tree(ctx, PRICE_B)
    try:
        t_all(ctx, only=("land_A", "land_B"), undo=False, tree_b=t2)
    finally:
        os.remove(p)
    for g in ctx.started:
        ls = netmod_lines(g, r"bridgepick: session (apply|drag)|bridgeprice")
        ctx.say("%s price lines:\n    %s" % (g.tag, "\n    ".join(ls[-8:])))
    la = [l for l in netmod_lines(ctx.started[0], r"bridgepick: session apply")]
    lb = [l for l in netmod_lines(ctx.started[1], r"bridgepick: session apply")]
    ctx.check(la == lb and any("x 3.00" in l for l in la) and any("x 0.50" in l for l in la),
              "each drag charged its recording PC's factor on both games (A statues x 3.00, B arch x 0.50)")


def t_all(ctx, only=None, undo=True, tree_b=None):
    d = os.path.abspath(ctx.a.out)
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    a = T.host_up(ctx, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_"), SC3NETMOD_BRIDGEPICK_AUTO="3"), city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    lab(a)
    ctx.gap()
    keep = ctx.tree
    if tree_b:
        ctx.tree = tree_b
    try:
        b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_"), SC3NETMOD_BRIDGEPICK_AUTO="4"), city=CITY)
    finally:
        ctx.tree = keep
    if b:
        lab(b)
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 90, "welcomed")
    if not ctx.check(ok, "B welcomed (same mods: protocol 2, force blocks armed alike)"):
        return
    if "pause depth 0" not in tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):
        rd(ctx, a, "key", "0x50")   # the lobby city loaded paused (P = sc3resize pause toggle): set_funds attaches Frida
        time.sleep(1)
    tool(ctx, a, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 90, "B running"), "B RUNNING")
    pa, pb = os.path.join(d, "mpforce_A.sc3"), os.path.join(d, "mpforce_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    time.sleep(4)   # speed 1: a saveat set now would stop the session (turn_state STOPPED) before the last case
    G = {"A": a, "B": b}
    for tag, name, key, p0, p1, zoom in CASES:
        if only and name not in only:
            continue
        g = G[tag]
        bx = box_of(p0, p1)
        ctx.say("=== %s: %s drags %s -> %s with %s" % (name, tag, p0, p1, "F9 (Force tunnel)" if key == VK_F9 else "F10 (Force bridge)"))
        ha0, hb0 = heights(ctx, a, bx, name + "_before"), heights(ctx, b, bx, name + "_before")
        for _ in range(2):
            rd(ctx, g, "cam", "%d,%d" % ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2), str(zoom))
        rd(ctx, g, "tool", "road")
        time.sleep(1.0)
        nlog = len(netmod_lines(g, r"F9 -> mode|F10 -> force span mode"))
        rd(ctx, g, "key", "0x%x" % key)
        time.sleep(0.5)
        ml = netmod_lines(g, r"F9 -> mode|F10 -> force span mode")[nlog:]
        want = 1 if key == VK_F9 else 2
        ctx.check(ml and ml[-1].endswith(str(want)), "%s: %s set force mode %d in a session (%s)" % (name, tag, want, ml[-1:] if ml else "no log line"))
        n0 = {x.tag: len(applies(x)) for x in (a, b)}
        rd(ctx, g, "drag", "%d,%d" % p0, "%d,%d" % p1)
        rd(ctx, g, "key", "0x1B")
        new = wait_apply(ctx, (a, b), n0, name)
        la, lb = strip_seq(new["A"]), strip_seq(new["B"])
        for t, ls in (("A", la), ("B", lb)):
            for l in ls:
                ctx.say("  %s APPLY %s" % (t, l[:400]))
        rows = [l for l in la if "netrows" in l or l.split(":", 1)[0].endswith(" net")]
        ctx.check(la == lb and rows, "%s: the same APPLY lines on both games (%d line(s), %d network record(s))" % (name, len(la), len(rows)))
        built = [l for l in rows if re.search(r"netrows: 2 of 2 rows built, force %d" % want, l)]
        ctx.check(built, "%s: both rows built with force mode %d on both games" % (name, want))
        ca, cb = cells(ctx, a, bx, name), cells(ctx, b, bx, name)
        ctx.check(ca == cb and len(ca) > 0, "%s: every cell of the drag's box reads the same on both games (%d pieces)" % (name, len(ca)))
        ha1, hb1 = heights(ctx, a, bx, name + "_after"), heights(ctx, b, bx, name + "_after")
        moved = sum(1 for r0, r1 in zip(ha0, ha1) for u, v in zip(r0.split(), r1.split()) if u != v)
        ctx.check(ha1 == hb1 and ha0 == hb0, "%s: vertex heights of the box equal on both games before and after (%d values changed)" % (name, moved))
        for t, x in (("A", a), ("B", b)):
            fl = netmod_lines(x, r"forcetunnel: (planned|built|plan|REFUSED)|forcerows:|bridgepick: session|forcebridge: (deck|water|span|REFUSED)")[-8:]
            ctx.say("  %s sc3netmod:\n    %s" % (t, "\n    ".join(fl)))
        st = M.say_status(ctx, a)
        ctx.check(st.get("hash_bad") == "0", "%s: host saw no hash mismatch (hash_ok %s)" % (name, st.get("hash_ok")))
        pictures(ctx, a, b, name, ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2), 2)
    # the bridge type picks (record time on the recording PC, applied on both)
    for t, x in (("A", a), ("B", b)):
        ctx.say("%s bridgepick lines: %s" % (t, netmod_lines(x, r"bridgepick: session")[-6:]))
    pk = netmod_lines(a, r"bridgepick: session drag.*recorded") + netmod_lines(b, r"bridgepick: session drag.*recorded")
    ctx.check(any("picked" in l for l in pk), "a non-default bridge type was picked at record time (%d record-time lines)" % len(pk))
    if not undo:
        a.ctl("speed 3")
        save_day = M.tday(a.status()) + 10
        pa, pb = os.path.join(d, "mpforce_price_A.sc3"), os.path.join(d, "mpforce_price_B.sc3")
        for p in (pa, pb):
            if os.path.exists(p):
                os.remove(p)
        a.ctl("saveat %d %s" % (save_day, pa))
        b.ctl("saveat %d %s" % (save_day, pb))
        M.run_script(ctx, G, [], save_day, 900)
        a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved")
        b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved")
        time.sleep(2)
        M.final_checks(ctx, a, b, save_day, "price")
        res = M.compare_saves(ctx, pa, pb, "price")
        if res:
            ctx.check(res[0], "price: saves at boundary %d equal (funds included)" % save_day)
        return
    # undo of an avenue drag (session paused, own action)
    p0, p1 = UNDO
    bx = box_of(p0, p1)
    for _ in range(2):
        rd(ctx, b, "cam", "%d,%d" % ((p0[0] + p1[0]) // 2, p0[1]), "2")
    rd(ctx, b, "tool", "road")
    q0, q1 = UNDO_FT
    for _ in range(2):   # camera jobs before the pause (no Frida game call while paused)
        rd(ctx, a, "cam", "%d,%d" % ((q0[0] + q1[0]) // 2, q0[1]), "2")
    rd(ctx, a, "tool", "road")
    time.sleep(1)
    b.ctl("pause")
    ctx.check(a.wait(lambda st: st.get("paused", "0") not in ("0", None), 60, "session paused") is not None, "session paused")
    time.sleep(2)
    c0 = cells(ctx, a, bx, "undo_before")
    n0 = {x.tag: len(applies(x)) for x in (a, b)}
    rd(ctx, b, "drag", "%d,%d" % p0, "%d,%d" % p1)
    rd(ctx, b, "key", "0x1B")
    new = wait_apply(ctx, (a, b), n0, "undo avenue")
    ctx.say("  undo avenue APPLY A: %s" % strip_seq(new["A"]))
    ca, cb = cells(ctx, a, bx, "undo_built"), cells(ctx, b, bx, "undo_built")
    nb = len(ca) - len(c0)
    ctx.check(ca == cb and nb >= 20, "B's avenue while paused: %d new pieces, the same on both games" % nb)
    n0 = {x.tag: len(applies(x)) for x in (a, b)}
    b.ctl("undo")
    new = wait_apply(ctx, (a, b), n0, "undo")
    la, lb = strip_seq(new["A"]), strip_seq(new["B"])
    ctx.say("  undo APPLY A: %s" % la)
    ca, cb = cells(ctx, a, bx, "undo_after"), cells(ctx, b, bx, "undo_after")
    ctx.check(la == lb and any("undo by player" in l for l in la), "the undo record applied on both games")
    ctx.check(ca == cb == c0, "ONE undo removed both rows of B's avenue on both games (%d pieces, %d before the drag)" % (len(ca), len(c0)))
    # A: forced tunnel avenue while paused, then ONE undo: pieces and terrain back on both games
    fbx = box_of(q0, q1)
    f0, h0 = cells(ctx, a, fbx, "ftundo_before"), heights(ctx, a, fbx, "ftundo_before")
    rd(ctx, a, "key", "0x%x" % VK_F9, env={"SC3_FORCE_PAUSED": "1"})
    n0 = {x.tag: len(applies(x)) for x in (a, b)}
    rd(ctx, a, "drag", "%d,%d" % q0, "%d,%d" % q1)
    rd(ctx, a, "key", "0x1B")
    new = wait_apply(ctx, (a, b), n0, "forced tunnel avenue while paused")
    la = strip_seq(new["A"])
    ctx.say("  forced avenue while paused APPLY A: %s" % la)
    fa, fb = cells(ctx, a, fbx, "ftundo_built"), cells(ctx, b, fbx, "ftundo_built")
    ha, hb = heights(ctx, a, fbx, "ftundo_built"), heights(ctx, b, fbx, "ftundo_built")
    ctx.check(fa == fb and ha == hb and len(fa) > len(f0) and ha != h0 and any("force 1" in l for l in la),
              "A's forced tunnel avenue while paused: %d new pieces, terrain moved, the same on both games" % (len(fa) - len(f0)))
    n0 = {x.tag: len(applies(x)) for x in (a, b)}
    a.ctl("undo")
    new = wait_apply(ctx, (a, b), n0, "undo of the forced avenue")
    la, lb = strip_seq(new["A"]), strip_seq(new["B"])
    ctx.say("  undo APPLY A: %s" % la)
    fa, fb = cells(ctx, a, fbx, "ftundo_after"), cells(ctx, b, fbx, "ftundo_after")
    ha, hb = heights(ctx, a, fbx, "ftundo_after"), heights(ctx, b, fbx, "ftundo_after")
    ctx.check(la == lb and any("undid entry" in l for l in la) and fa == fb == f0 and ha == hb == h0,
              "ONE undo removed A's forced tunnel avenue on both games: pieces (%d) and every vertex height as before" % len(fa))
    b.ctl("resume")
    time.sleep(4)
    pictures(ctx, a, b, "undo_after", ((p0[0] + p1[0]) // 2, p0[1]), 2)   # camera jobs only while the sim runs
    save_day = M.tday(a.status()) + SAVE_DAY   # MPFORCE_SAVE_DAY more days of play after the last action
    a.ctl("saveat %d %s" % (save_day, pa))
    b.ctl("saveat %d %s" % (save_day, pb))
    a.ctl("speed 3")
    ok = M.run_script(ctx, G, [], save_day, 1800)
    ctx.check(ok, "ran to day %d" % save_day)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "A saved at %d" % save_day)
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "B saved at %d" % save_day)
    time.sleep(2)
    M.final_checks(ctx, a, b, save_day, "mpforce")
    res = M.compare_saves(ctx, pa, pb, "mpforce")
    if res:
        ctx.check(res[0], "mpforce: saves at boundary %d equal (byte-identical, or only the camera record differs)" % save_day)
    for t, x in (("A", a), ("B", b)):
        ctx.say("%s undo lines: %s" % (t, [l.split("] ", 1)[-1] for l in x.log().splitlines() if "undo" in l.lower()][-4:]))


def t_window(ctx):
    """the real bridge type window in a session (no AUTO): it opens on the recording PC at the drag, the session waits,
    the pick replays on both games. Interactive: the driver dumps A's frame to <out>/window_N.png and posts the
    clicks written as "x,y" lines in <out>/click.txt ("done" ends the wait)."""
    d = os.path.abspath(ctx.a.out)
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    a = T.host_up(ctx, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_")), city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    lab(a)
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_")), city=CITY)
    if b:
        lab(b)
    if not ctx.check(b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 90, "welcomed"), "B welcomed"):
        return
    if "pause depth 0" not in tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):
        rd(ctx, a, "key", "0x50")
        time.sleep(1)
    tool(ctx, a, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 90, "B running"), "B RUNNING")
    time.sleep(4)
    p0, p1 = (100, 42), (118, 42)
    for _ in range(2):
        rd(ctx, a, "cam", "109,42", "2")
    rd(ctx, a, "tool", "road")
    time.sleep(1)
    rd(ctx, a, "key", "0x%x" % VK_F10)
    n0 = {x.tag: len(applies(x)) for x in (a, b)}
    h = subprocess.Popen([sys.executable, "-B", os.path.join(TOOLS, "roadover_drive.py"), "drag", "%d,%d" % p0, "%d,%d" % p1],
                         env=dict(os.environ, SC3_PID=str(a.pid), SC3_CITY=os.path.join(ctx.tree, "Cities", CITY), SC3_LAB_DIR=a.lab),
                         cwd=a.lab)
    time.sleep(8)
    day0 = M.tday(b.status())
    clk = os.path.join(d, "click.txt")
    if os.path.exists(clk):
        os.remove(clk)
    k, done_lines, t0 = 0, 0, time.time()
    while time.time() - t0 < 1200:
        im = frame(ctx, a, "window_%d" % k)
        if im:
            im.save(os.path.join(d, "window_%d.png" % k))
            ctx.say("frame %s/window_%d.png, B turn_day %d (was %d when the window opened)" % (d, k, M.tday(b.status()), day0))
        k += 1
        while time.time() - t0 < 1200:
            lines = open(clk).read().split() if os.path.exists(clk) else []
            if len(lines) > done_lines:
                break
            time.sleep(1)
        lines = open(clk).read().split() if os.path.exists(clk) else []
        new, done_lines = lines[done_lines:], len(lines)
        if "done" in new:
            break
        for xy in new:
            x, y = xy.split(",")
            tool(ctx, a, [os.path.join(TOOLS, "sc3io_cli.py"), "click", x, y])
            time.sleep(1.5)
    h.wait(30)
    new = wait_apply(ctx, (a, b), n0, "window pick")
    la, lb = strip_seq(new["A"]), strip_seq(new["B"])
    for l in la:
        ctx.say("  A APPLY %s" % l[:400])
    ctx.check(la == lb and any("netrows: 2 of 2 rows built, force 2" in l for l in la), "the picked bridge applied on both games")
    for t, x in (("A", a), ("B", b)):
        ctx.say("%s bridgepick lines: %s" % (t, netmod_lines(x, r"bridgepick: session")[-4:]))
    bx = box_of(p0, p1)
    ca, cb = cells(ctx, a, bx, "window"), cells(ctx, b, bx, "window")
    ctx.check(ca == cb and len(ca) > 0, "every cell of the drag's box reads the same on both games (%d pieces)" % len(ca))
    st = M.say_status(ctx, a)
    ctx.check(st.get("hash_bad") == "0", "host saw no hash mismatch (hash_ok %s)" % st.get("hash_ok"))
    pictures(ctx, a, b, "window_built", (109, 42), 2)


def t_proto(ctx):
    """a protocol v1 peer (a build before mpforce) is refused with a readable reason; a v2 peer with the same manifest
    is welcomed (fakepeer.py)"""
    fake = os.path.join(HERE, "fakepeer.py")
    a = T.host_up(ctx, env=dict(M.ENV), city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    a.ctl("manifest")
    time.sleep(2)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    txt = open(mf, encoding="latin-1").read() if os.path.exists(mf) else ""
    arm = [l for l in txt.splitlines() if "FORCESPAN_ARMED" in l]
    ctx.check(arm, "the manifest carries the forced-span blocks: %s" % arm)
    r = subprocess.run([sys.executable, "-B", fake, "guest", "--port", str(ctx.a.port), "--name", "Old", "--manifest", mf,
                        "--proto", "1"], capture_output=True, text=True, timeout=60)
    out = (r.stdout + r.stderr).strip()
    ctx.say(out[-600:])
    ctx.check(r.returncode == 2 and "protocol version 1, the host runs version 2" in out,
              "a protocol 1 peer is refused: 'protocol version 1, the host runs version 2: use the same sc3mp.dll'")
    try:   # welcomed, it waits in the lobby for START: the timeout ends it
        r = subprocess.run([sys.executable, "-B", fake, "guest", "--port", str(ctx.a.port), "--name", "New", "--manifest", mf,
                            "--stay", "1", "--no-ready"], capture_output=True, text=True, timeout=12)
        out = (r.stdout + r.stderr).strip()
    except subprocess.TimeoutExpired as e:
        out = ((e.stdout or b"").decode("latin-1") if isinstance(e.stdout, bytes) else (e.stdout or "")).strip()
    ctx.say(out[-400:])
    ctx.check("WELCOME" in out, "a protocol 2 peer with the same manifest is welcomed")
    bad = [l if "FORCESPAN_ARMED" not in l else l.split("=")[0] + "=00000000" for l in txt.splitlines()]
    mf2 = os.path.join(os.path.abspath(ctx.a.out), "manifest_unarmed.txt")
    open(mf2, "w", encoding="latin-1").write("\n".join(bad) + "\n")
    r = subprocess.run([sys.executable, "-B", fake, "guest", "--port", str(ctx.a.port), "--name", "Unarmed", "--manifest", mf2],
                       capture_output=True, text=True, timeout=60)
    out = (r.stdout + r.stderr).strip()
    ctx.say(out[-600:])
    ctx.check(r.returncode == 2 and "FORCESPAN_ARMED" in out, "a peer whose forced-span blocks did not install is refused (names the switch)")


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--shots", default=None)
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    a.shots = a.shots or os.path.join(a.out, "shots")
    ctx = T.Ctx(a, "mpforce")
    try:
        for t in a.tests:
            {"all": t_all, "price": t_price, "window": t_window, "proto": t_proto}[t](ctx)
            for g in list(ctx.started):
                g.kill()
            ctx.started.clear()
            time.sleep(3)
    finally:
        ctx.finish()


if __name__ == "__main__":
    main()
