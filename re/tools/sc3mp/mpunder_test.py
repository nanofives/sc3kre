"""mpunder_test.py - Avenue / Boulevard drags under a bridge in a multiplayer session, compared with single player
(stream mpunder, round 2026-12-11).

  py -3.12 re/tools/sc3mp/mpunder_test.py --tree <dev\\mpunder\\tree> --inst <dev\\mpunder\\inst> --out <dir> sp|mp|reload|proto

City: mpunder_lab.sc3 (Roadless Paradise + a statues bridge along x at z 42 and a stock arch along x at z 55, x 100..118,
both built with av_lab.py bridge on flat land 82: verify/mpunder/RESULTS.md). Every drag is the real Road tool with the
Road panel (posted window messages, roadover_drive.py; TAB sets the width while the Road tool is current).

  sp      one single-player game (SC3_PID = its pid, already on mpunder_lab.sc3, SC3RESIZE_FRAMEDUMP=<out>\\dump_SP_):
          the CASES then UNDO_CASE, the cells / vertex heights of both boxes after each into <out>\\sp_<case>.json (the
          reference the session is compared with)
  mp      two games in one loopback session (host A, guest B): the CASES, each by the mayor named, then, session paused,
          UNDO_CASE by B, one undo, one redo (sc3undo through the session); after every step: the APPLY lines and every
          cell and vertex of both boxes equal on both games and equal to single player, host hash_bad 0. Then 20 days of
          play, saves at one boundary compared (cmpsec)
  reload  host A loads A's save, guest B loads B's save (both on their own first), B joins: cells after each load equal
          to the session's, the boundary hashes equal after some days
  off     SC3NETMOD_MPUNDER=0 on both: the avenue under the statues bridge is refused by the panel, as before
  proto   a peer with an older sc3netmod.dll is refused by the mod-set check, naming the file (fakepeer.py)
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
import mpforce_test as F  # noqa: E402

T.Game = mplan.LoopbackGame
CITY = os.environ.get("MPUNDER_CITY", "mpunder_lab.sc3")
SAVE_DAYS = int(os.environ.get("MPUNDER_SAVE_DAYS", "20"))
BOX_S = (106, 34, 118, 50)      # statues bridge (z 42) and the drags under it
BOX_A = (100, 47, 118, 63)      # arch (z 55)
CASES = [   # (mayor, name, width 1 Avenida / 2 Bulevar, drag start, drag end, expect)
    ("A", "avenue_statues", 1, (113, 37), (113, 47), "built"),
    ("B", "boulevard_statues", 2, (110, 37), (110, 47), "refused"),   # a column on the middle row: refused, as in SP
    ("B", "boulevard_arch", 2, (108, 50), (108, 60), "built"),
    ("A", "avenue_arch", 1, (104, 50), (104, 60), "built"),         # the dragged row red on every cell (roadmenu fix)
]
UNDO_CASE = ("B", "avenue_arch_undo", 1, (112, 50), (112, 60), "built")
OK_PIXEL = (500, 354)           # the Engineer's Report OK button in an 800x600 window
TWINS = (38000, 39843)          # avenue_underpass ids


def mid(p0, p1):
    return ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2)


def rd(ctx, g, *a, **k):
    return F.tool(ctx, g, [os.path.join(TOOLS, "roadover_drive.py")] + list(a), **k)


def snap(ctx, g, tag, paused=False):
    """both boxes: {"S": {cells, alt}, "A": {cells, alt}}"""
    out = {}
    for name, bx in (("S", BOX_S), ("A", BOX_A)):
        p = os.path.join(os.path.abspath(ctx.a.out), "cells_%s_%s_%s.json" % (g.tag, tag, name))
        if os.path.exists(p):
            os.remove(p)
        F.tool(ctx, g, [os.path.join(NETMOD, "avu_probe.py"), "cells", "%d,%d,%d,%d" % bx, p],
               env={"SC3_FORCE_PAUSED": "1"} if paused else None)
        try:
            out[name] = json.load(open(p))
        except (OSError, ValueError):
            out[name] = None
    return out


def twins(s):
    n = 0
    for b in s.values():
        for v in (b or {}).get("cells", {}).values():
            try:
                if TWINS[0] <= int(v.split(".")[0]) <= TWINS[1]:
                    n += 1
            except ValueError:
                pass
    return n


def ncells(s):
    return sum(len((b or {}).get("cells", {})) for b in s.values())


def set_width(ctx, g, want):
    """TAB while the Road tool is current steps Calle -> Avenida -> Bulevar (sc3resize rdm_key)"""
    cur = getattr(g, "width", 1)
    for _ in range((want - cur) % 3):
        rd(ctx, g, "key", "0x09")
        time.sleep(0.4)
    g.width = want


def prepare(ctx, g, width, p0, p1):
    for _ in range(2):
        rd(ctx, g, "cam", "%d,%d" % mid(p0, p1), "2")
    rd(ctx, g, "tool", "road")
    time.sleep(1.0)
    set_width(ctx, g, width)


def drag(ctx, g, p0, p1):
    rd(ctx, g, "drag", "%d,%d" % p0, "%d,%d" % p1)
    rd(ctx, g, "key", "0x1B")


def refusal_lines(g, n0):
    return F.netmod_lines(g, r"forcebridge: REFUSED|avunder: \d+ rows across")[n0:]


def ok_click(ctx, g):
    """the refusal's Engineer's Report: a posted click on its OK button"""
    e = dict(os.environ, SC3_PID=str(g.pid))
    subprocess.run([sys.executable, "-B", os.path.join(TOOLS, "sc3io_cli.py"), "click", str(OK_PIXEL[0]), str(OK_PIXEL[1])],
                   env=e, capture_output=True, timeout=30)
    ctx.say("  %s: OK clicked on the Engineer's Report" % g.tag)
    time.sleep(1.0)


def save_ref(ctx, name, s):
    json.dump(s, open(os.path.join(os.path.abspath(ctx.a.out), "sp_%s.json" % name), "w"), indent=0, sort_keys=True)


def load_ref(ctx, name):
    p = os.path.join(os.path.abspath(ctx.a.out), "sp_%s.json" % name)
    return json.load(open(p)) if os.path.exists(p) else None


class SPGame:
    """the single-player game started by the caller (sc3dev run), for the shared helpers"""
    def __init__(self, ctx):
        self.ctx, self.tag = ctx, "SP"
        self.pid = int(os.environ["SC3_PID"])
        self.inst = ctx.inst
        self.width = 1 if os.environ.get("SC3RESIZE_ROADMENU_MODE", "0") == "1" else 0
        F.lab(self)

    def log(self):
        return ""


# ------------------------------------------------------------------------------------------------ single player
def sp_picture(ctx, g, name, at):
    for _ in range(2):
        rd(ctx, g, "cam", "%d,%d" % at, "2")
    time.sleep(1.0)
    im = F.frame(ctx, g, name)
    if im is None:
        return
    from PIL import Image
    im = im.resize((1400, round(im.height * 1400 / im.width)), Image.LANCZOS)
    os.makedirs(ctx.a.shots, exist_ok=True)
    out = os.path.join(ctx.a.shots, "%s.jpg" % name)
    im.save(out, quality=88)
    ctx.say("picture %s" % out)


def t_sp(ctx):
    g = SPGame(ctx)
    s = snap(ctx, g, "start")
    save_ref(ctx, "start", s)
    ctx.check(s["S"] and s["A"] and twins(s) == 0, "SP: lab city read, %d cells, no twin yet" % ncells(s))
    for who, name, width, p0, p1, expect in CASES + [UNDO_CASE]:
        ctx.say("=== SP %s: width %d, %s -> %s" % (name, width, p0, p1))
        prepare(ctx, g, width, p0, p1)
        n0 = len(refusal_lines(g, 0))
        nb = len(F.netmod_lines(g, r"ROADMENU> .* built:"))
        drag(ctx, g, p0, p1)
        time.sleep(2)
        new = refusal_lines(g, n0)
        for l in new:
            ctx.say("  SP sc3netmod: %s" % l)
        if any("REFUSED" in l for l in new):
            ok_click(ctx, g)
        s = snap(ctx, g, name)
        save_ref(ctx, name, s)
        if expect == "refused":
            ctx.check(any("REFUSED" in l for l in new), "SP %s: refused before row 1 (%s)" % (name, [l for l in new if "REFUSED" in l]))
        else:
            ctx.check(twins(s) > 0 and not any("REFUSED" in l for l in new), "SP %s: built, %d twin cells in the boxes" % (name, twins(s)))
        sp_picture(ctx, g, "sp_" + name, mid(p0, p1))


# ------------------------------------------------------------------------------------------------ session
def compare(ctx, a, b, tag, ref=None, paused=False):
    sa, sb = snap(ctx, a, tag, paused), snap(ctx, b, tag, paused)
    ok = sa == sb and sa["S"] is not None and sa["A"] is not None
    ctx.check(ok, "%s: every cell and vertex height of both boxes equal on both games (%d cells, %d twin cells)"
              % (tag, ncells(sa), twins(sa)))
    if ref is not None:
        r = load_ref(ctx, ref)
        if r is None:
            ctx.check(False, "%s: no single-player reference sp_%s.json" % (tag, ref))
        else:
            same = r == sa
            if not same:
                for k in ("S", "A"):
                    ca, cr = (sa[k] or {}).get("cells", {}), (r[k] or {}).get("cells", {})
                    d = sorted(set(ca) | set(cr), key=lambda c: tuple(map(int, c.split(","))))
                    d = [(c, cr.get(c), ca.get(c)) for c in d if cr.get(c) != ca.get(c)]
                    ctx.say("  %s box %s vs SP: %d cell(s) differ %s; heights %s" % (tag, k, len(d), d[:12],
                            "equal" if (sa[k] or {}).get("alt") == (r[k] or {}).get("alt") else "DIFFER"))
            ctx.check(same, "%s: the same cells and vertex heights as single player (sp_%s)" % (tag, ref))
    return sa


def session_up(ctx, env, city=CITY, b_city=None):
    d = os.path.abspath(ctx.a.out)
    a = T.host_up(ctx, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_")), city=city)
    if not ctx.check(a, "host A is hosting"):
        return None, None
    F.lab(a)
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_")), city=b_city or city)
    if b:
        F.lab(b)
    return a, b


def start(ctx, a, b):
    ok = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 90, "welcomed")
    if not ctx.check(ok, "B welcomed (same mods)"):
        return False
    a.ctl("start")
    ctx.check(a.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 90, "B running"), "B RUNNING")
    time.sleep(4)
    return True


def t_mp(ctx):
    d = os.path.abspath(ctx.a.out)
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1", SC3RESIZE_ROADMENU_LOG="1")
    a, b = session_up(ctx, env)
    if not a or not start(ctx, a, b):
        return
    a.width = b.width = 1
    G = {"A": a, "B": b}
    compare(ctx, a, b, "start", "start")
    for who, name, width, p0, p1, expect in CASES:
        g = G[who]
        ctx.say("=== %s: %s drags width %d %s -> %s" % (name, who, width, p0, p1))
        prepare(ctx, g, width, p0, p1)
        n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
        r0 = len(refusal_lines(g, 0))
        c0 = g.log().count("CMD> netrows recorded")
        drag(ctx, g, p0, p1)
        if expect == "refused":
            time.sleep(4)
            new = refusal_lines(g, r0)
            for l in new:
                ctx.say("  %s sc3netmod: %s" % (who, l))
            ctx.check(any("REFUSED" in l for l in new), "%s: refused on the recording PC %s before anything was sent (%s)"
                      % (name, who, [l for l in new if "REFUSED" in l]))
            if any("REFUSED" in l for l in new):
                ok_click(ctx, g)
            time.sleep(6)
            ctx.check(g.log().count("CMD> netrows recorded") == c0 and all(len(F.applies(x)) == n0[x.tag] for x in (a, b)),
                      "%s: no record sent, nothing applied on either game" % name)
        else:
            new = F.wait_apply(ctx, (a, b), n0, name)
            la, lb = F.strip_seq(new["A"]), F.strip_seq(new["B"])
            for t, ls in (("A", la), ("B", lb)):
                for l in ls:
                    ctx.say("  %s APPLY %s" % (t, l[:400]))
            nr = 3 if width == 2 else 2
            ctx.check(la == lb and any("netrows: %d of %d rows built" % (nr, nr) in l for l in la),
                      "%s: one netrows record, %d of %d rows built, the same APPLY lines on both games" % (name, nr, nr))
            for t, x in (("A", a), ("B", b)):
                ctx.say("  %s sc3netmod:\n    %s" % (t, "\n    ".join(F.netmod_lines(x, r"avunder: |forcebridge under: (\(|plan)")[-6:])))
        compare(ctx, a, b, name, name)
        st = M.say_status(ctx, a)
        ctx.check(st.get("hash_bad") == "0", "%s: host saw no hash mismatch (hash_ok %s)" % (name, st.get("hash_ok")))
        F.pictures(ctx, a, b, name, mid(p0, p1), 2)
    # undo / redo of an avenue under the arch (session paused, B's own action)
    who, name, width, p0, p1, expect = UNDO_CASE
    prepare(ctx, b, width, p0, p1)
    for _ in range(2):   # camera jobs on A before the pause (no Frida camera call while paused)
        rd(ctx, a, "cam", "%d,%d" % mid(p0, p1), "2")
    b.ctl("pause")
    ctx.check(a.wait(lambda st: st.get("paused", "0") not in ("0", None), 60, "session paused") is not None, "session paused")
    time.sleep(2)
    before = compare(ctx, a, b, "undo_before", "avenue_arch", paused=True)
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    drag(ctx, b, p0, p1)
    new = F.wait_apply(ctx, (a, b), n0, name)
    la = F.strip_seq(new["A"])
    ctx.say("  %s APPLY A: %s" % (name, la))
    ctx.check(la == F.strip_seq(new["B"]) and any("netrows: 2 of 2 rows built" in l for l in la), "%s: built on both while paused" % name)
    built = compare(ctx, a, b, "undo_built", name, paused=True)
    for verb, want, tag in (("undo", before, "after_undo"), ("redo", built, "after_redo")):
        n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
        b.ctl(verb)
        new = F.wait_apply(ctx, (a, b), n0, verb)
        la, lb = F.strip_seq(new["A"]), F.strip_seq(new["B"])
        ctx.say("  %s APPLY A: %s" % (verb, la))
        ctx.check(la == lb and any(("%s by player" % verb) in l for l in la), "%s: the %s record applied on both games" % (tag, verb))
        s = compare(ctx, a, b, tag, None, paused=True)
        ctx.check(s == want, "%s: ONE %s gives the state %s the drag on both games (cells and vertex heights)"
                  % (tag, verb, "before" if verb == "undo" else "after"))
        if verb == "undo":
            ctx.say("  undo lines: %s" % [l.split("] ", 1)[-1] for l in a.log().splitlines() if "undid entry" in l][-2:])
    b.ctl("resume")
    time.sleep(4)
    F.pictures(ctx, a, b, "after_redo", mid(p0, p1), 2)
    pa, pb = os.path.join(d, "mpunder_A.sc3"), os.path.join(d, "mpunder_B.sc3")
    for p in (pa, pb):
        if os.path.exists(p):
            os.remove(p)
    save_day = M.tday(a.status()) + SAVE_DAYS
    a.ctl("saveat %d %s" % (save_day, pa))
    b.ctl("saveat %d %s" % (save_day, pb))
    a.ctl("speed 3")
    ctx.check(M.run_script(ctx, G, [], save_day, 1800), "ran to day %d" % save_day)
    ctx.check(a.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "A saved"), "A saved at %d" % save_day)
    ctx.check(b.wait(lambda st: st.get("turn_state") == "STOPPED", 180, "B saved"), "B saved at %d" % save_day)
    time.sleep(2)
    M.final_checks(ctx, a, b, save_day, "mpunder")
    res = M.compare_saves(ctx, pa, pb, "mpunder")
    if res:
        ctx.check(res[0], "mpunder: saves at boundary %d equal (byte-identical, or only the camera record differs)" % save_day)
    end = compare(ctx, a, b, "saved", None, paused=True)
    json.dump(end, open(os.path.join(d, "mp_saved.json"), "w"), indent=0, sort_keys=True)


def t_reload(ctx):
    d = os.path.abspath(ctx.a.out)
    ref = json.load(open(os.path.join(d, "mp_saved.json")))
    for t in ("A", "B"):
        src = os.path.join(d, "mpunder_%s.sc3" % t)
        dst = os.path.join(ctx.tree, "Cities", "mpunder_saved_%s.sc3" % t)
        if os.path.exists(dst):
            os.remove(dst)
        shutil.copy2(src, dst)
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1")
    a, b = session_up(ctx, env, city="mpunder_saved_A.sc3", b_city="mpunder_saved_B.sc3")
    if not a or not b:
        return
    time.sleep(8)   # the full-map retile pass after the load
    for g in (a, b):
        ls = F.netmod_lines(g, r"load: all \d+ variant tiles restored")
        ctx.check(ls, "%s: its own save loaded with the mods: %s" % (g.tag, ls[-1:]))
    # B has only loaded its own save here (welcomed, waiting for START): its cells before the transfer
    for g in (a, b):
        s = snap(ctx, g, "own_load", paused=True)
        ctx.check(s == ref, "%s: after loading its own save, every cell and vertex of both boxes as when it was saved (%d twin cells)"
                  % (g.tag, twins(s)))
    if not start(ctx, a, b):
        return
    compare(ctx, a, b, "reloaded_session", None)
    s = snap(ctx, a, "reloaded_session_ref")
    ctx.check(s == ref, "reloaded session: the cells as saved")
    day = M.tday(a.status()) + 10
    a.ctl("speed 3")
    M.run_script(ctx, {"A": a, "B": b}, [], day, 900)
    M.final_checks(ctx, a, b, day, "reload")
    F.pictures(ctx, a, b, "reloaded_arch", (108, 55), 2)
    F.pictures(ctx, a, b, "reloaded_statues", (113, 42), 2)


def t_off(ctx):
    """SC3NETMOD_MPUNDER=0 on both: the old session rule (the panel refuses the avenue under the statues bridge)"""
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1", SC3RESIZE_ROADMENU_LOG="1", SC3NETMOD_MPUNDER="0")
    a, b = session_up(ctx, env)
    if not a or not start(ctx, a, b):
        return
    a.width = b.width = 1
    who, name, width, p0, p1, expect = CASES[0]
    prepare(ctx, a, width, p0, p1)
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    try:
        k0 = len(open(os.path.join(a.inst, "sc3resize.log"), encoding="latin-1").read().splitlines())
    except OSError:
        k0 = 0
    drag(ctx, a, p0, p1)
    time.sleep(8)
    try:
        rl = [l for l in open(os.path.join(a.inst, "sc3resize.log"), encoding="latin-1").read().splitlines()[k0:]
              if "ROADMENU> Avenida drag" in l]
    except OSError:
        rl = []
    ctx.say("  A roadmenu: %s" % rl[-2:])
    ctx.check(any("REFUSED" in l for l in rl) and all(len(F.applies(x)) == n0[x.tag] for x in (a, b)),
              "MPUNDER off: the panel refuses the avenue under the bridge in a session, nothing applied (the old rule)")
    ctx.check(F.netmod_lines(a, r"multiplayer rows under a bridge off"), "MPUNDER off: logged on A")


def t_proto(ctx):
    """an older sc3netmod.dll (the stage build, before MPUNDER) on a peer: refused by the mod-set check, which names it"""
    fake = os.path.join(HERE, "fakepeer.py")
    a = T.host_up(ctx, env=dict(M.ENV), city=CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    a.ctl("manifest")
    time.sleep(2)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    txt = open(mf, encoding="latin-1").read() if os.path.exists(mf) else ""
    old = os.environ.get("MPUNDER_OLD_NETMOD")
    import hashlib
    ln = [l for l in txt.splitlines() if l.upper().startswith("FILE SC3NETMOD.DLL=")]
    ctx.check(ln and old and os.path.exists(old), "the host manifest has its sc3netmod.dll line; old build %s" % (os.path.basename(old or "?")))
    if not ln or not old:
        return
    h = hashlib.sha256(open(old, "rb").read()).hexdigest()
    rest = ln[0].split("=", 1)[1].split(" ", 1)
    bad = txt.replace(ln[0], "%s=%s %d %s" % (ln[0].split("=", 1)[0], h, os.path.getsize(old), rest[1].split(" ", 1)[1] if " " in rest[1] else "-"))
    mf2 = os.path.join(os.path.abspath(ctx.a.out), "manifest_oldnetmod.txt")
    open(mf2, "w", encoding="latin-1").write(bad)
    r = subprocess.run([sys.executable, "-B", fake, "guest", "--port", str(ctx.a.port), "--name", "Old", "--manifest", mf2],
                       capture_output=True, text=True, timeout=60)
    out = (r.stdout + r.stderr).strip()
    ctx.say(out[-600:])
    ctx.check(r.returncode == 2 and "SC3NETMOD.DLL" in out.upper(), "a peer with the older sc3netmod.dll is refused, the reason names the file")


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--shots", default=None)
    ap.add_argument("--port", type=int, default=30377)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    a.shots = a.shots or os.path.join(a.out, "shots")
    ctx = T.Ctx(a, "mpunder_" + "_".join(a.tests))
    try:
        for t in a.tests:
            {"sp": t_sp, "mp": t_mp, "reload": t_reload, "proto": t_proto, "off": t_off}[t](ctx)
            if t != "sp":
                for g in list(ctx.started):
                    g.kill()
                ctx.started.clear()
                time.sleep(3)
    finally:
        ok = ctx.finish()
        n = len(ctx.checks)
        for i, (c, what) in enumerate(ctx.checks, 1):
            print("[%d/%d] %s %s" % (i, n, what[:150], "PASS" if c else "FAIL"), flush=True)
        print("RESULT %s" % ("PASS" if ok else "FAIL"), flush=True)


if __name__ == "__main__":
    main()
