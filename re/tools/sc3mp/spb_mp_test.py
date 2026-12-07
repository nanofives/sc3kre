"""spb_mp_test.py - one-piece parallel bridges (sc3netmod SPB, package bridge_onepiece) in a two-game loopback session
(stream spbridge2, round 2026-12-06 part 4).

  py -3.12 re/tools/sc3mp/spb_mp_test.py --tree <dev\\spbridge2\\tree> --inst <dev\\spbridge2\\inst> --out <dir> TEST [...]

tests:
  build   Both games Avenida mode (SC3RESIZE_ROADMENU_MODE=1, same env: the mod-set check compares SC3* switches).
          Host A drags an arch and a plain avenue pair over water, guest B a suspension and a long suspension pair, each
          with the real road tool (fb_drive.py gzdrag: the engine's GZ mouse events; the bridge question answered Yes
          inside the call). sc3mp records one `net` command per row; both games apply them at the boundary and each
          game's own SPB retile pass writes the one-piece variants. Then A demolishes the plain pair with the bulldozer
          (gzdrag over one span cell), the session is paused, B undoes its last action (the long pair, sc3undo through
          the session), resume, run to SAVE_DAY. Checks: every boundary hash equal (host hash_bad 0), the bridge rows'
          cells read the same in both games (fb_probe), the saves at SAVE_DAY equal (cmpsec, camera record aside).
  nopack  The guest runs from a second tree whose mods\\netmod\\tables has no bridge_onepiece.txt (the package is not
          installed there). Does the session refuse the join? If it runs: A builds one arch pair; what the boundary
          hash does next is the finding (hash_bad, resync). SPBMP_PACKCHECK=0: both games with SC3MP_PACKCHECK=0
          (the mod check as it was before PACKCHECK).
  spboff  The guest with SC3NETMOD_SPB=0 (the package installed, the switch off): refused at the join (env switch)?

Water sites (bvb_grown, Roadless Paradise lab town, measured with spb_water.py and built in single-player first):
  arch x 28..43 z 35 (water 33..38), plain x 60 z 65..79 (water 70..74, rows x 60 / 61), suspension x 78..96 z 1,
  long x 9..36 z 4. Camera / pixel state per game in its own folder (SC3_LAB_DIR), so the two games never share it.
City: SPBMP_CITY (default spbmp.sc3) = those four sites cleared, saved from a game whose clock runs. The first
stream's bvb_grown.sc3 loads with all four speed lights dark and its date did not advance in 3 of 4 single-player
loads (speed keys, P, bar clicks: no effect; the field was not read), and in a session no turn boundary came
(turn_day 0 after 100 s). A save made from a game whose date ran loads with speed 3 lit and runs.
Prints "[N/M] name PASS|FAIL" per check (mptest.Ctx).
"""
import json
import os
import shutil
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
CITY = os.environ.get("SPBMP_CITY", "spbmp.sc3")
SAVE_DAY = int(os.environ.get("SPBMP_SAVE_DAY", "120"))
PAIRS = {   # name: (drag start, drag end, the two rows' lines for the cell read)
    "arch": ((28, 35), (43, 35), [((27, 34), (44, 34)), ((27, 35), (44, 35)), ((27, 36), (44, 36))]),
    "plain": ((60, 65), (60, 79), [((59, 64), (59, 80)), ((60, 64), (60, 80)), ((61, 64), (61, 80))]),
    "susp": ((78, 1), (96, 1), [((76, 0), (97, 0)), ((76, 1), (97, 1)), ((76, 2), (97, 2))]),
    "long": ((9, 4), (36, 4), [((8, 3), (37, 3)), ((8, 4), (37, 4)), ((8, 5), (37, 5))]),
}
SPAN_CELL = {"plain": (60, 72), "arch": (35, 35), "susp": (86, 1), "long": (22, 4)}


def tool(ctx, g, args, env=None):
    e = dict(os.environ, SC3_PID=str(g.pid), SC3_CITY=os.path.join(ctx.tree, "Cities", CITY),
             SC3_LAB_DIR=g.lab)
    e.update(env or {})
    r = subprocess.run([sys.executable, "-B"] + args, capture_output=True, text=True, env=e, cwd=g.lab)
    out = (r.stdout + r.stderr).strip().splitlines()
    ctx.say("  %s %s %s -> %s" % (g.tag, os.path.basename(args[0]), " ".join(args[1:]), out[-1] if out else ""))
    return r.stdout


def lab(g):
    g.lab = os.path.join(os.path.abspath(g.ctx.a.out), "lab_" + g.tag)
    os.makedirs(g.lab, exist_ok=True)


def cam(ctx, g, p0, p1, zoom=2):
    mx, mz = (p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2
    for _ in range(2):         # twice: the first call can keep the old centre
        tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "cam", "%d,%d" % (mx, mz), str(zoom)])


def gzdrag(ctx, g, p0, p1, what, zoom=2, paused=False):
    """camera on the drag's middle, then the GZ drag in pixels from roadover_drive's cell -> pixel map (it needs SC3_CITY
    for the terrain heights). paused=True: no camera job (set it with cam() before the pause: a camera job attached
    while paused is the deadlock of memory project-frida-paused-attach-deadlock), the tool pick and fb_drive run with
    SC3_FORCE_PAUSED=1 (fb_drive's game calls use exceptions 'propagate')"""
    env = {"SC3_FORCE_PAUSED": "1"} if paused else None
    if not paused:
        cam(ctx, g, p0, p1, zoom)
    tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "tool", what], env)
    time.sleep(1.0)
    q = tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "hold", "%d,%d" % p0, "%d,%d" % p1], env)
    tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "key", "0x1B"], env)   # the hold only gave us the pixels
    try:
        a, b = q.split("pixels")[1].strip().split(") (")
        px0 = a.strip("() ").replace(" ", "")
        px1 = b.strip("() ").replace(" ", "")
    except (IndexError, ValueError):
        ctx.say("  %s: no pixels for %s" % (g.tag, what))
        return None
    time.sleep(0.5)
    tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "tool", what], env)
    time.sleep(1.0)
    out = tool(ctx, g, [os.path.join(NETMOD, "fb_drive.py"), "gzdrag", px0, px1], env)
    time.sleep(2.0)
    tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "key", "0x1B"], env)
    return out


def frame(ctx, g, tag):
    """the frame the game presents next (sc3resize FRAMEDUMP, prefix set at launch), as an RGB image; BMP deleted"""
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


def pictures(ctx, a, b, name, at):
    """both games' view of one pair (camera on `at`, zoom 3, view 0), from each game's own frame dump, side by side,
    ~1400 px JPEG for the owner"""
    ims = []
    for g in (a, b):
        tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "cam", "%d,%d" % at, "3"])
        tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py"), "cam", "%d,%d" % at, "3"])
        time.sleep(1.0)
        ims.append(frame(ctx, g, name))
    if None in ims:
        return
    from PIL import Image, ImageDraw
    ims = [im.crop((0, 0, 704, 540)) for im in ims]
    sheet = Image.new("RGB", (2 * 704 + 8, 540 + 24), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    for i, im in enumerate(ims):
        sheet.paste(im, (i * 712, 24))
        d.text((i * 712 + 6, 5), "%s, %s pair, camera on %d,%d" % (("host A", "guest B")[i], name, at[0], at[1]),
               fill=(255, 255, 0))
    sheet = sheet.resize((1400, round(sheet.height * 1400 / sheet.width)), Image.LANCZOS)
    out = os.path.join(os.path.abspath(ctx.a.out), "mp_side_by_side_%s.jpg" % name)
    sheet.save(out, quality=88)
    ctx.say("picture %s" % out)


def cells(ctx, g, names, out):
    out = os.path.abspath(out)
    args = [os.path.join(NETMOD, "spb_cells.py"), out]
    for n in names:
        for p0, p1 in PAIRS[n][2]:
            args += ["%d,%d" % p0, "%d,%d" % p1]
    tool(ctx, g, args, env={"SC3_FORCE_PAUSED": "1"})   # reads only; a session holds the clock between turns
    try:
        return json.load(open(out))
    except (OSError, ValueError):
        return {}


def spb_lines(g):
    try:
        with open(os.path.join(g.inst, "sc3netmod.log"), "r", encoding="latin-1") as f:
            return [l.rstrip() for l in f if "spb:" in l]
    except OSError:
        return []


def up(ctx, env_a, env_b, tree_b=None):
    a = T.host_up(ctx, env=env_a, city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    lab(a)
    ctx.gap()
    keep = ctx.tree
    if tree_b:
        ctx.tree = tree_b
    try:
        b = T.guest_up(ctx, "B", "Beto", env=env_b, city=CITY)
    finally:
        ctx.tree = keep
    if b:
        lab(b)
    return a, b


def t_build(ctx):
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    d = os.path.abspath(ctx.a.out)
    os.makedirs(d, exist_ok=True)
    # FRAMEDUMP is left out of the session's mod check (env names with DUMP, sc3mp_session.c env_skipped)
    a, b = up(ctx, dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_")),
              dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_")))
    if not a or not b:
        return
    ok = b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 90, "welcomed")
    if not ctx.check(ok, "B welcomed (same mods, same tables)"):
        return
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 90, "B running"), "B RUNNING")
    pa = os.path.join(os.path.abspath(ctx.a.out), "spbmp_A.sc3")
    pb = os.path.join(os.path.abspath(ctx.a.out), "spbmp_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    a.ctl("saveat %d %s" % (SAVE_DAY, pa))
    b.ctl("saveat %d %s" % (SAVE_DAY, pb))
    a.ctl("speed 2")
    time.sleep(3)
    rec0 = M.say_status(ctx, a).get("cmds_recorded", "?"), M.say_status(ctx, b).get("cmds_recorded", "?")
    for g, names in ((a, ("arch", "plain")), (b, ("susp",))):
        for n in names:
            p0, p1, _ = PAIRS[n]
            ctx.say("%s builds the %s pair: drag %s -> %s" % (g.tag, n, p0, p1))
            gzdrag(ctx, g, p0, p1, "road")
            time.sleep(3)
    rec1 = M.say_status(ctx, a).get("cmds_recorded", "?"), M.say_status(ctx, b).get("cmds_recorded", "?")
    ctx.say("commands recorded (A, B): before %s, after A's two pairs and B's one %s" % (rec0, rec1))
    try:
        ctx.check(int(rec1[0]) - int(rec0[0]) == 4 and int(rec1[1]) - int(rec0[1]) == 2,
                  "one net command per row: A 2 pairs x 2 rows, B 1 pair x 2 rows")
    except ValueError:
        ctx.check(False, "cmds_recorded readable")
    time.sleep(8)                                           # the boundary applies them on both, then the retile passes
    ca = cells(ctx, a, PAIRS, os.path.join(ctx.a.out, "cells_A_built.json"))
    cb = cells(ctx, b, PAIRS, os.path.join(ctx.a.out, "cells_B_built.json"))
    nvar = sum(1 for v in ca.values() if 31000 <= int(v.split(".")[0]) <= 31199)
    ctx.check(ca == cb and nvar > 0, "after the builds: the bridge rows read the same in both games (%d cells, %d one-piece)" % (len(ca), nvar))
    pictures(ctx, a, b, "arch", (35, 35))
    pictures(ctx, a, b, "susp", (86, 2))
    # A demolishes the plain pair: bulldozer over one span cell (the tool's Apply, recorded as `demolish`)
    sx, sz = SPAN_CELL["plain"]
    gzdrag(ctx, a, (sx, sz), (sx, sz), "bulldoze")
    time.sleep(8)
    cd_a = cells(ctx, a, ["plain"], os.path.join(ctx.a.out, "cells_A_demolish.json"))
    cd_b = cells(ctx, b, ["plain"], os.path.join(ctx.a.out, "cells_B_demolish.json"))
    ctx.check(cd_a == cd_b, "after A's demolish: the plain rows read the same in both games (%d cells)" % len(cd_a))
    # session pause; B builds the long pair while paused (session undo covers actions made while paused), then undoes it
    cam(ctx, b, PAIRS["long"][0], PAIRS["long"][1], 1)
    b.ctl("pause")
    ctx.check(a.wait(lambda st: st.get("paused", "0") not in ("0", None), 60, "session paused") is not None, "session paused")
    time.sleep(2)
    n0 = len([l for l in b.log().splitlines() if "APPLY> " in l])
    for attempt in range(2):
        p0, p1, _ = PAIRS["long"]
        ctx.say("B builds the long pair while paused (attempt %d): drag %s -> %s" % (attempt + 1, p0, p1))
        # zoom 1: at zoom 2 this 28-cell drag ends at x 128 of 800 and did not apply in a session (twice, running and
        # paused) while the same drag applied in single player; at zoom 1 it spans half the pixels
        gzdrag(ctx, b, p0, p1, "road", zoom=1, paused=True)
        time.sleep(6)
        if len([l for l in b.log().splitlines() if "APPLY> " in l]) > n0:
            break
    cp_a = cells(ctx, a, ["long"], os.path.join(ctx.a.out, "cells_A_paused_long.json"))
    cp_b = cells(ctx, b, ["long"], os.path.join(ctx.a.out, "cells_B_paused_long.json"))
    nlong = sum(1 for v in cp_a.values() if 31000 <= int(v.split(".")[0]) <= 31199)
    ctx.check(cp_a == cp_b, "B's long pair while paused: the rows read the same in both games (%d one-piece cells)" % nlong)
    b.ctl("undo")
    time.sleep(8)
    cu_a = cells(ctx, a, ["long"], os.path.join(ctx.a.out, "cells_A_undo.json"))
    cu_b = cells(ctx, b, ["long"], os.path.join(ctx.a.out, "cells_B_undo.json"))
    nleft = sum(1 for v in cu_a.values() if 31000 <= int(v.split(".")[0]) <= 31199)
    ctx.check(cu_a == cu_b, "after B's undo: the long rows read the same in both games (%d one-piece cells left)" % nleft)
    ctx.say("undo lines on B: %s" % [l.split("] ", 1)[-1] for l in b.log().splitlines() if "undo" in l.lower()][-3:])
    b.ctl("resume")
    time.sleep(6)
    ca2 = cells(ctx, a, PAIRS, os.path.join(ctx.a.out, "cells_A_after.json"))
    cb2 = cells(ctx, b, PAIRS, os.path.join(ctx.a.out, "cells_B_after.json"))
    ctx.check(ca2 == cb2, "after resume: every bridge row reads the same in both games (%d cells)" % len(ca2))
    ok = M.run_script(ctx, {"A": a, "B": b}, [], SAVE_DAY, 1500)
    ctx.check(ok, "ran to day %d" % SAVE_DAY)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "A saved at %d" % SAVE_DAY)
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "B saved at %d" % SAVE_DAY)
    time.sleep(2)
    M.final_checks(ctx, a, b, SAVE_DAY, "spbmp")
    res = M.compare_saves(ctx, pa, pb, "spbmp")
    if res:
        ctx.check(res[0], "spbmp: saves at boundary %d equal (byte-identical, or only the camera record differs)" % SAVE_DAY)
    for g in (a, b):
        ctx.say("%s spb lines:\n  %s" % (g.tag, "\n  ".join(spb_lines(g)[-8:])))


def second_tree(ctx):
    """a hard-linked copy of the tree without the package's table (deleting a link never touches the source file)"""
    t2 = os.path.join(os.path.dirname(ctx.tree), "tree_nopack")
    if not os.path.isdir(t2):
        subprocess.run([sys.executable, "-B", os.path.join(NETMOD, "link_tree.py"), ctx.tree, t2], check=True,
                       capture_output=True)
        shutil.copy2(os.path.join(ctx.tree, "Apps", "SC3U.exe"), os.path.join(t2, "Apps", "SC3U.exe.tmp"))
        os.replace(os.path.join(t2, "Apps", "SC3U.exe.tmp"), os.path.join(t2, "Apps", "SC3U.exe"))
        for f in os.listdir(os.path.join(ctx.tree, "Apps")):            # the loader (link_tree skips mod DLLs in Apps)
            if f.lower() == "sc3mods.dll":
                os.link(os.path.join(ctx.tree, "Apps", f), os.path.join(t2, "Apps", f))
    tb = os.path.join(t2, "mods", "netmod", "tables", "bridge_onepiece.txt")
    if os.path.exists(tb):
        os.remove(tb)
    return t2


def t_nopack(ctx):
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    if os.environ.get("SPBMP_PACKCHECK") == "0":      # the session as it was before PACKCHECK (both games)
        env["SC3MP_PACKCHECK"] = "0"
    ctx.say("nopack: SC3MP_PACKCHECK=%s on both games" % env.get("SC3MP_PACKCHECK", "1 (default)"))
    t2 = second_tree(ctx)
    a, b = up(ctx, env, env, tree_b=t2)
    if not a or not b:
        return
    st = b.wait(lambda s: (s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1") or s.get("state") == "ERROR", 90,
                "welcomed or refused")
    refused = bool(st) and st.get("state") == "ERROR"
    ctx.say("B without the package: %s (%s)" % ("REFUSED" if refused else "welcomed", (st or {}).get("error", "")))
    ctx.check(st is not None, "B got an answer")
    if refused:
        return
    a.ctl("start")
    a.wait(lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF"), 240, "A running")
    b.wait(lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF"), 90, "B running")
    a.ctl("speed 2")
    time.sleep(3)
    p0, p1, _ = PAIRS["arch"]
    gzdrag(ctx, a, p0, p1, "road")
    t0 = time.time()
    while time.time() - t0 < 90:
        sa = a.status()
        if sa.get("hash_bad", "0") != "0" or sa.get("state") == "RESYNC":
            break
        time.sleep(1)
    sa, sb = M.say_status(ctx, a), M.say_status(ctx, b)
    ca = cells(ctx, a, ["arch"], os.path.join(ctx.a.out, "cells_A_nopack.json"))
    cb = cells(ctx, b, ["arch"], os.path.join(ctx.a.out, "cells_B_nopack.json"))
    diff = sorted(k for k in set(ca) | set(cb) if ca.get(k) != cb.get(k))
    ctx.say("arch rows: %d cells differ between the games: %s" % (len(diff), [(k, ca.get(k), cb.get(k)) for k in diff[:6]]))
    ctx.say("host hash_ok %s hash_bad %s state %s; B state %s" % (sa.get("hash_ok"), sa.get("hash_bad"), sa.get("state"), sb.get("state")))
    rs = [l for l in a.log().splitlines() if "MISMATCH" in l.upper() or "RESYNC" in l.upper()][:6]
    ctx.say("host log, mismatch / resync lines:\n  %s" % "\n  ".join(rs))
    time.sleep(60)
    sa = M.say_status(ctx, a)
    rs = [l for l in a.log().splitlines() if "RESYNC>" in l or "resync" in l.lower()]
    ctx.say("after 60 s more: host hash_bad %s, %d resync lines" % (sa.get("hash_bad"), len(rs)))


def t_spboff(ctx):
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    a, b = up(ctx, env, dict(env, SC3NETMOD_SPB="0"))
    if not a or not b:
        return
    st = b.wait(lambda s: (s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1") or s.get("state") == "ERROR", 90,
                "welcomed or refused")
    refused = bool(st) and st.get("state") == "ERROR"
    ctx.say("B with SC3NETMOD_SPB=0: %s (%s)" % ("REFUSED" if refused else "welcomed", (st or {}).get("error", "")))
    ctx.check(refused, "the join with SC3NETMOD_SPB=0 on one side is refused (env switch in the mod-set check)")
    rj = [l for l in a.log().splitlines() if "REJECT" in l or "mismatch" in l][:4]
    ctx.say("host log:\n  %s" % "\n  ".join(rj))


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    ctx = T.Ctx(a, "spb_mp")
    try:
        for t in a.tests:
            {"build": t_build, "nopack": t_nopack, "spboff": t_spboff}[t](ctx)
            for g in list(ctx.started):
                g.kill()
            ctx.started.clear()
            time.sleep(3)
    finally:
        ctx.finish()


if __name__ == "__main__":
    main()
