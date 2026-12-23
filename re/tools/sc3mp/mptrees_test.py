"""mptrees_test.py - mixed tree styles (TREEMIX) and forced bridges over water pipes (FBPIPEMOVE) in a two-game loopback
session (stream mptrees, 2026-12-21). Both were shipped in sc3mods-2026-12-18b and never run in a session.

  py -3.12 -u re/tools/sc3mp/mptrees_test.py --tree <dev\\mptrees\\tree> --inst <dev\\mptrees\\inst> --out <dir> --shots <dir>

One pass (light testing), Roadless Paradise (its tree skin is the base trees), every game windowed, posted input, sc3mp test
lines and Frida reads only (Frida only while the session runs):
  1a host A ticks Jungle + Desert + Black Forest (sc3mp "trees" = the City Properties OK calls) and plants P0 before
     hosting; a guest whose sc3netmod plants other tree ids (SC3NETMOD_TREEMIX=0) is refused at the join; guest B joins:
     its treemix load line reads the host's record 0x54524545, every tree of the map has the same id on both games
  1b A plants P1, B plants P2, both plant P3 in the same turn, B plants over A's P1 cells
  1c City Properties in the session: A ticks North West + Jungle, plants P4; B (guest) ticks base + Black Forest, plants P5
  2  water pipes laid in the session (net 5); Force bridge (F10) over them from A (pipe under the whole road) and from B
     (pipes across the ends); session paused: A and B each build one more over pipes and undo it (one Ctrl+Z each).
     Compared on both games: APPLY lines, network pieces of the box, every vertex height, every pipe piece
  1e B's game is killed, a fresh game C rejoins as B (resync, everyone reloads the host's city): trees still equal
  3  about 30 game days after the last action: last boundary hash equal, host hash_bad 0, saves equal (cmpsec)
Tree compare = sc3mp test line "treedump" (this stream): one "x z id" line per tree, id / 100000 = style (0 = stock id),
taken on both games while the session is paused at the same boundary. Prints "[N/M] name PASS|FAIL" per check.
"""
import argparse
import json
import os
import re
import shutil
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
CITY = F.CITY                       # Roadless Paradise.sc3
CITY2 = "Farmsville.sc3"            # the fresh game that rejoins has another city loaded
SAVE_DAYS = int(os.environ.get("MPTREES_SAVE_DAYS", "30"))
BASE, NW, JUNGLE, DESERT, BF = "00000000", "39edf62b", "79ef435a", "c55a6d62", "c55a6d84"
SETS = [BASE, NW, JUNGLE, DESERT, BF]          # style s = SETS[s]; copy id = id + 100000 * (s + 1)
NAMES = {BASE: "base", NW: "North West", JUNGLE: "Jungle", DESERT: "Desert", BF: "Black Forest"}
SKIN = BASE                                    # Roadless Paradise's flora set: its stock ids draw as the base trees
P = {"P0": (8, 112, 13, 119), "P1": (14, 112, 19, 119), "P2": (20, 112, 25, 119), "P3": (26, 112, 31, 119),
     "P4": (32, 112, 37, 119), "P5": (38, 112, 43, 119)}
ALL = (0, 0, 255, 255)   # the whole map (treemix run_check counts 0..255)
VK_F10 = 0x79
# forced bridges over pipes: (game, name, drag start, drag end, pipe drags (net 5)), flat land at 82 (terrain read offline)
FB_RUN = [("A", "fbpipe_A", (100, 42), (114, 42), [((97, 42), (117, 42))]),                       # pipe under the whole road
          ("B", "fbpipe_B", (100, 50), (114, 50), [((x, 47), (x, 53)) for x in (101, 102, 112, 113)]),   # paired pipe lines across the ends
          ("A", "fbpipe_Az", (122, 34), (122, 48), [((119, z), (125, z)) for z in (35, 36, 46, 47)]),    # the same along z
          ("B", "fbsubway_B", (134, 34), (134, 48), [((131, z), (137, z), 6) for z in (35, 36, 46, 47)])]   # subway tubes (net 6)
FB_UNDO = [("A", "fbundo_A", (100, 46), (114, 46), [((x, 44), (x, 48)) for x in (101, 102, 112, 113)]),
           ("B", "fbundo_B", (100, 54), (114, 54), [((97, 54), (117, 54))])]


# ---- one Frida session per game. A Frida attach unpacks helpers (~50 MB) into %TEMP%\frida-<hex>, and a process that
# attaches and exits leaves them: on 2026-12-21 this driver's tools (spb_cells.py = one fb_probe.py process per map row)
# made ~900 folders an hour and filled C:. So the lab tools run INSIDE this process (same command lines, same output) and
# their frida.attach gets the session the driver already holds on that game (mplan.LoopbackGame); detach() only unloads
# the scripts that tool loaded. TEMP / TMP are TMPD, its frida-* folders go at the start and at the end, and the driver
# stops when a disk is short or more than MAX_FDIRS folders exist.
TMPD = os.environ.get("MPTREES_TEMP", r"D:\temp\mptrees")
MIN_FREE_GB, MAX_FDIRS = 20, 20
CRASHES = []                         # games that ended on their own
ATTACHES = {"real": 0, "shared": 0}
_sessions = {}                       # pid -> the driver's session


class Guard(Exception):
    pass


def _fdirs():
    return [os.path.join(TMPD, n) for n in os.listdir(TMPD) if n.startswith("frida-")]


def guard():
    import shutil
    for d in ("C:\\", "D:\\"):
        free = shutil.disk_usage(d).free / 2 ** 30
        if free < MIN_FREE_GB:
            raise Guard("STOP: %s has %.1f GB free, under %d GB" % (d, free, MIN_FREE_GB))
    n = len(_fdirs())
    if n > MAX_FDIRS:
        raise Guard("STOP: %d frida-* folders in %s, more than %d: something attaches per query again" % (n, TMPD, MAX_FDIRS))


def purge():
    import shutil
    for d in _fdirs():
        shutil.rmtree(d, ignore_errors=True)
    return len(_fdirs())


class Shared:
    """what a lab tool gets from frida.attach"""
    def __init__(self, session):
        self.s, self.scripts = session, []

    def create_script(self, *a, **k):
        sc = self.s.create_script(*a, **k)
        self.scripts.append(sc)
        return sc

    def detach(self):
        for sc in self.scripts:
            try:
                sc.unload()
            except Exception:        # the tool unloaded it itself
                pass
        self.scripts = []

    def __getattr__(self, n):
        return getattr(self.s, n)


_wait = T.Game.wait


STACK_JS = """rpc.exports = { st() { return Process.enumerateThreads().map(t => { let b = [];
  try { b = Thread.backtrace(t.context, Backtracer.FUZZY).slice(0, 40).map(a => { const m = Process.findModuleByAddress(a);
    return m ? m.name + '+0x' + a.sub(m.base).toString(16) : a.toString(); }); } catch (e) { b = ['' + e]; }
  const pc = t.context.pc, m = Process.findModuleByAddress(pc);
  return [t.id, t.state, m ? m.name + '+0x' + pc.sub(m.base).toString(16) : pc.toString(), b]; }); } };"""


def stacks(g, what):
    """every thread's pc and stack, twice 2 s apart, into <out>/stuck_<tag>_<pid>.txt (the session of the spawn, no new attach)"""
    fn = os.path.join(os.path.abspath(g.ctx.a.out), "stuck_%s_%d.txt" % (g.tag, g.pid))
    import minidump                     # first: it does not touch the game, the live stacks can end it
    g.ctx.say("%s: minidump %s" % (g.tag, minidump.dump(g.pid, fn[:-4] + ".dmp")))
    try:
        sc = g.session.create_script(STACK_JS)
        sc.load()
        with open(fn, "w") as f:
            for n in (1, 2):
                f.write("==== sample %d (%s)\n" % (n, what))
                for t in sc.exports_sync.st():
                    f.write("tid %x %s pc %s\n    %s\n" % (t[0], t[1], t[2], "\n    ".join(t[3])))
                time.sleep(2)
        sc.unload()
        g.ctx.say("%s: thread stacks -> %s" % (g.tag, fn))
    except Exception as e:
        g.ctx.say("%s: no thread stacks: %r" % (g.tag, e))


def t_starts(ctx):
    """MPTREES_STARTS starts with a city, stops at the first that hangs and leaves its thread stacks"""
    n = int(os.environ.get("MPTREES_STARTS", "100"))
    for i in range(1, n + 1):
        g = T.Game(ctx, "W", city=CITY, env=dict(M.ENV))
        t0 = time.time()
        ok = follow(g, lambda: _wait(g, lambda st: st.get("city"), 5, "city"), "starts", quiet=60)
        ctx.check(ok, "start %d of %d: city up after %.0f s" % (i, n, time.time() - t0))
        g.kill()
        if not ok:
            break
        ctx.gap()


def follow(g, probe, what, limit=3600, quiet=180):
    """probe() until it is true, for as long as the game keeps opening files (sc3netmod.log overlay lines): `quiet` s without
    one, a closed game or `limit` s end it. On a starved PC a start took more than 600 s (r22 E, r23 K and M)"""
    p, t0 = os.path.join(g.inst, "sc3netmod.log"), time.time()

    def opened():
        try:
            with open(p, errors="replace") as f:
                return sum("overlay: " in ln for ln in f)
        except OSError:
            return 0
    n, t = opened(), time.time()
    while time.time() - t0 < limit and time.time() - t < quiet and _alive(g.pid):
        r = probe()
        if r:
            return r
        m = opened()
        if m != n:
            n, t = m, time.time()
    if _alive(g.pid):
        g._stuck = True
        stacks(g, what)
    g.ctx.say("%s: STUCK START (%s): no file opened for %.0f s, at the main menu %s, alive %s" % (
        g.tag, what, time.time() - t, at_menu(g.pid), _alive(g.pid)))
    return None


FREEZES = []


def wait_progress(self, pred, timeout, what="", *a, **k):
    """a slow start is not a failure: the wait for a city follows the files the game opens. A start that opens none for 180 s
    is frozen (f1 W): stacks saved, killed, counted, and the caller starts it once more (again())"""
    if what != "city loaded":
        return _wait(self, pred, timeout, what, *a, **k)
    t0 = time.time()

    def probe():
        st = self.status()
        if pred(st):
            return st
        time.sleep(0.5)
    st = follow(self, probe, what)
    if st:
        self.ctx.say("%s: city loaded after %.1f s" % (self.tag, time.time() - t0))
    elif getattr(self, "_stuck", False):
        FREEZES.append("%s pid %d" % (self.tag, self.pid))
        self.ctx.check(False, "FREEZE: start %s pid %d opened no file for 180 s, closed" % (self.tag, self.pid))
        self.kill()
    return st


def again(fn):
    """fn starts a game and returns it or None: one more try when that start froze (the freeze stays a failed check)"""
    def run(ctx, *a, **k):
        n = len(FREEZES)
        g = fn(ctx, *a, **k)
        if g is None and len(FREEZES) > n:
            ctx.gap()
            g = fn(ctx, *a, **k)
        return g
    return run


def first_host(ctx, **k):
    g = T.Game(ctx, "A", **k)
    return g if g.wait(lambda st: st.get("city"), 300, "city loaded") else None


T.Game.wait = wait_progress
T.host_up, T.guest_up, first_host = again(T.host_up), again(T.guest_up), again(first_host)


def frida_setup(ctx):
    os.makedirs(TMPD, exist_ok=True)
    left = purge()
    os.environ["TEMP"] = os.environ["TMP"] = TMPD      # before frida's first use
    guard()
    import frida
    real = frida.attach

    def attach(pid, *a, **k):
        g = next((g for g in ctx.started if g.pid == pid and getattr(g, "session", None)), None)
        if g:
            ATTACHES["shared"] += 1
            return Shared(g.session)
        ATTACHES["real"] += 1        # LoopbackGame's own attach at the spawn
        return real(pid, *a, **k)
    frida.attach = attach
    ctx.say("temp folder %s, %d frida folder(s) at the start" % (TMPD, left))


def run_tool(argv, env, cwd, timeout=180):
    """a lab tool as a command line, run in this process: (exit code, stdout, stderr). The tools read SC3_PID and friends at
    import, so the modules one call loads are dropped after it"""
    import contextlib
    import io
    import runpy
    import subprocess
    path = os.path.abspath(argv[0])
    old = (dict(os.environ), sys.argv, os.getcwd(), list(sys.path), set(sys.modules), subprocess.run)
    out, err, code = io.StringIO(), io.StringIO(), 0

    def nested(cmd, **k):            # rb_lab.py starts np_drive.py: in this process too
        a = [str(x) for x in cmd]
        if a and os.path.normcase(a[0]) == os.path.normcase(sys.executable):
            a = [x for x in a[1:] if x not in ("-B", "-u")]
            c, o, e = run_tool(a, k.get("env") or dict(os.environ), k.get("cwd") or os.getcwd())
            return subprocess.CompletedProcess(cmd, c, o, e)
        return old[5](cmd, **k)
    try:
        os.environ.clear()
        os.environ.update(env)
        os.chdir(cwd)
        sys.argv = [path] + [str(x) for x in argv[1:]]
        sys.path.insert(0, os.path.dirname(path))
        for m in [m for m, v in sys.modules.items() if m not in KEEP and _is_tool(v)]:
            del sys.modules[m]
        subprocess.run = nested
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                runpy.run_path(path, run_name="__main__")
            except SystemExit as e:
                code = e.code if isinstance(e.code, int) else (0 if e.code is None else 1)
                if isinstance(e.code, str):
                    err.write(e.code)
            except Guard:
                raise
            except Exception as e:
                code = 1
                err.write("%s: %s" % (type(e).__name__, e))
    finally:
        subprocess.run = old[5]
        for m in [m for m, v in sys.modules.items() if m not in KEEP and _is_tool(v)]:
            del sys.modules[m]
        os.environ.clear()
        os.environ.update(old[0])
        sys.argv, sys.path[:] = old[1], old[3]
        os.chdir(old[2])
    return code, out.getvalue(), err.getvalue()


def _is_tool(m):
    f = getattr(m, "__file__", None)
    return bool(f) and os.path.normcase(os.path.abspath(f)).startswith(os.path.normcase(TOOLS) + os.sep)


KEEP = {m for m, v in sys.modules.items() if _is_tool(v)}      # the driver's own imports


def _tool(ctx, g, args, env=None, timeout=180):
    guard()
    e = dict(os.environ, SC3_PID=str(g.pid), SC3_CITY=os.path.join(ctx.tree, "Cities", getattr(g, "aim_city", F.CITY)), SC3_LAB_DIR=g.lab)
    e.update(env or {})
    code, out, err = run_tool(args, e, g.lab)
    ls = (out + err).strip().splitlines()
    ctx.say("  %s %s %s -> %s%s" % (g.tag, os.path.basename(args[0]), " ".join(args[1:])[:120], "exit %d " % code if code else "",
                                    ls[-1][:200] if ls else ""))
    return out


def _cells(ctx, g, bx, tag):
    """every surface network piece in the box, one probe: {x,z: piece.state}"""
    out = _tool(ctx, g, [os.path.join(NETMOD, "fb_probe.py"), "line", "%d,%d" % (bx[0], bx[1]), "%d,%d" % (bx[2], bx[3])],
                env={"SC3_FORCE_PAUSED": "1"})
    d = {}
    for ln in out.splitlines():
        if ln.startswith("{"):
            r = json.loads(ln)
            if r.get("piece") is not None:
                d["%d,%d" % (r["x"], r["z"])] = "%s.%s" % (r["piece"], r["state"])
    with open(os.path.join(os.path.abspath(ctx.a.out), "cells_%s_%s.json" % (g.tag, tag)), "w") as f:
        json.dump(d, f, indent=0, sort_keys=True)
    return d


F.tool, F.cells = _tool, _cells
_frame0 = F.frame


def _frame(ctx, g, tag):
    for _ in range(20):                    # the game still has the BMP open on a loaded PC
        try:
            return _frame0(ctx, g, tag)
        except (PermissionError, OSError):
            time.sleep(1)
    return _frame0(ctx, g, tag)


F.frame = _frame


def style_of(tid):
    s = tid // 100000
    return SKIN if s == 0 else (SETS[s - 1] if s <= 5 else "other")


# SIMGEOM 0x100303c8: the only (type, density) entries with two different ids. No tree id is saved: every load draws one of
# the two again (CreateOccupant 0x1000c882), so a tree is the same tree across a load when style and pair are the same
PAIRS = {7056: 12, 7052: 7006, 7053: 7046, 7055: 7054}


def norm(d):
    return {k: v // 100000 * 100000 + PAIRS.get(v % 100000, v % 100000) for k, v in d.items()}


def tdump(ctx, g, tag, rect=ALL):
    out = os.path.join(os.path.abspath(ctx.a.out), "trees_%s_%s.txt" % (g.tag, tag))
    if os.path.exists(out):
        os.remove(out)
    mark = "TEST> treedump [%d,%d]-[%d,%d]" % rect
    n0 = g.log().count(mark)
    g.ctl("treedump %d %d %d %d %s" % (rect + (out,)))
    t0 = time.time()
    while time.time() - t0 < 30 and g.log().count(mark) <= n0:
        time.sleep(0.3)
    d = {}
    try:
        for ln in open(out):
            x, z, i = ln.split()
            d[(int(x), int(z))] = int(i)
    except OSError:
        ctx.say("%s treedump %s: no file" % (g.tag, tag))
        return None
    return d


def in_rect(d, r):
    return {k: v for k, v in d.items() if r[0] <= k[0] <= r[2] and r[1] <= k[1] <= r[3]}


def styles(d):
    c = {}
    for v in d.values():
        s = style_of(v)
        c[NAMES.get(s, s)] = c.get(NAMES.get(s, s), 0) + 1
    return c


def diff(da, db):
    keys = set(da) | set(db)
    return sorted(k for k in keys if da.get(k) != db.get(k))


def compare_trees(ctx, ga, gb, tag, rects=()):
    """both games paused at the same boundary: every tree of the map has the same id (so the same style) on both"""
    da, db = tdump(ctx, ga, tag), tdump(ctx, gb, tag)
    if da is None or db is None:
        ctx.check(False, "%s: tree dumps written on both games" % tag)
        return None, None
    dd = diff(da, db)
    for name in rects:
        ctx.say("  %s %s: %s %s / %s %s" % (tag, name, ga.tag, styles(in_rect(da, P[name])), gb.tag, styles(in_rect(db, P[name]))))
    ctx.check(not dd, "%s: every tree of the map has the same id and style on %s and %s (%d trees, %d mixed-style, %d cells differ%s)"
              % (tag, ga.tag, gb.tag, len(da), sum(1 for v in da.values() if v >= 100000), len(dd),
                 ": %s" % [(k, da.get(k), db.get(k)) for k in dd[:6]] if dd else ""))
    return da, db


def pause_both(ctx, by, games, what):
    by.ctl("pause")
    ok = all(g.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "paused (%s)" % what) for g in games)
    bs = [g.status().get("boundary") for g in games]
    ctx.check(ok and len(set(bs)) == 1, "%s: session paused, every game at boundary %s" % (what, bs))
    time.sleep(1)


def resume(ctx, by, games):
    by.ctl("resume")
    for g in games:
        g.wait(lambda st: st.get("turn_state") not in ("PAUSED",) and st.get("paused", "0") == "0", 60, "resumed")
    time.sleep(2)


def wait_days(ctx, games, n, timeout=240):
    d0 = {g.tag: M.tday(g.status()) for g in games}
    t0 = time.time()
    while time.time() - t0 < timeout:
        if all(M.tday(g.status()) >= d0[g.tag] + n for g in games):
            return True
        time.sleep(0.5)
    ctx.say("TIMEOUT waiting %d days (%s)" % (n, {g.tag: M.tday(g.status()) for g in games}))
    return False


def plant(g, r, times=3):
    for _ in range(times):
        g.ctl("plant %d %d %d %d" % r)


def treemix_lines(g, rx):
    return F.netmod_lines(g, r"treemix: " + rx)


def pipes(ctx, g, bx, tag):
    out = F.tool(ctx, g, [os.path.join(NETMOD, "fb_probe.py"), "pipes", "%d,%d" % (bx[0], bx[1]), "%d,%d" % (bx[2], bx[3])],
                 env={"SC3_FORCE_PAUSED": "1"})
    rows = sorted((r["x"], r["z"], r["L"], r["piece"], r["state"]) for r in (json.loads(l) for l in out.splitlines() if l.startswith("{")))
    with open(os.path.join(os.path.abspath(ctx.a.out), "pipes_%s_%s.json" % (g.tag, tag)), "w") as f:
        json.dump(rows, f)
    return rows


def state3(ctx, a, b, bx, tag):
    """network pieces, vertex heights and pipe pieces of the box on both games (Frida reads, session running)"""
    return {g.tag: (F.cells(ctx, g, bx, tag), F.heights(ctx, g, bx, tag), pipes(ctx, g, bx, tag)) for g in (a, b)}


def wait_applies(ctx, a, b, n0, count, what, timeout=240):
    """until both games logged `count` new APPLY lines (a loaded PC can act on an input 20 s late), then 4 s for more"""
    t0 = time.time()
    while time.time() - t0 < timeout and not all(len(F.applies(g)) >= n0[g.tag] + count for g in (a, b)):
        time.sleep(0.5)
    if time.time() - t0 >= timeout:
        ctx.say("TIMEOUT: %s: %d apply line(s) expected" % (what, count))
    time.sleep(4)
    return tuple(F.strip_seq(F.applies(g)[n0[g.tag]:]) for g in (a, b))


def lay_pipes(ctx, a, b, g, drags, name):
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    for q in drags:
        g.ctl("road %d %d %d %d %d" % ((q[2] if len(q) > 2 else 5,) + q[0] + q[1]))
    la, lb = wait_applies(ctx, a, b, n0, len(drags), name + " pipes")
    ctx.say("  pipes APPLY A: %s" % [l[:160] for l in la])
    return la == lb and len(la) == len(drags) and all("ret 1" in l for l in la)


def force_mode(ctx, g, env=None):
    """F10 until the game logs mode 2 (it is a toggle; the key can be read late): the last mode line"""
    ml = []
    for _ in range(2):
        nk = len(F.netmod_lines(g, r"F10 -> force span mode"))
        F.rd(ctx, g, "key", "0x%x" % VK_F10, env=env)
        t0, ml = time.time(), []
        while time.time() - t0 < 60 and not ml:
            time.sleep(0.5)
            ml = F.netmod_lines(g, r"F10 -> force span mode")[nk:]
        if ml and ml[-1].endswith("2"):
            break
    return ml[-1] if ml else ""


def fb_drag(ctx, a, b, g, name, p0, p1, paused=False):
    env = {"SC3_FORCE_PAUSED": "1"} if paused else None
    ml = force_mode(ctx, g, env)
    ctx.check(ml.endswith("2"), "%s: %s set Force bridge (mode 2) in the session (%s)" % (name, g.tag, ml or "no log line"))
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    rec0 = int(g.status().get("cmds_recorded", "0"))
    F.rd(ctx, g, "drag", "%d,%d" % p0, "%d,%d" % p1, env=env)
    t0 = time.time()                       # Escape only after the game recorded the drag: posted behind a stalled game
    while time.time() - t0 < 60 and int(g.status().get("cmds_recorded", "0")) <= rec0:   # thread it cancels it (test burst)
        time.sleep(0.5)
    ctx.say("  drag recorded after %.1f s" % (time.time() - t0))
    la, lb = wait_applies(ctx, a, b, n0, 1, name)
    F.rd(ctx, g, "key", "0x1B", env=env)
    for l in la:
        ctx.say("  A APPLY %s" % l[:300])
    nets = [l for l in la if l.split(":", 1)[0].endswith(" net") or "netrows" in l]
    ctx.check(la == lb and nets, "%s: the same APPLY lines on both games (%d line(s), %d network record(s))" % (name, len(la), len(nets)))
    return la


def changed_off_ground(s0, s1, bx):
    """pipe / subway pieces whose id or state changed on a cell none of whose 4 corners changed height"""
    def alt(rows):
        d = {}
        for r in rows:
            v = r.split()
            for i, h in enumerate(v[1:]):
                d[(bx[0] + i, int(v[0]))] = re.sub(r"[~#].*$", "", h)[:2]     # two digits = height, the rest marks the cell
        return d
    h0, h1 = alt(s0[1]), alt(s1[1])
    p0, p1 = ({(r[0], r[1], r[2]): r[3:] for r in s[2]} for s in (s0, s1))
    return [k + tuple(p0[k]) + tuple(p1[k]) for k in sorted(set(p0) & set(p1)) if p0[k] != p1[k]
            and all(h0.get((k[0] + i, k[1] + j)) == h1.get((k[0] + i, k[1] + j)) for i in (0, 1) for j in (0, 1))]


def bridges_over_pipes(ctx, a, b, run, undo, rx, nrows, pic=None, margin=3):
    """run: each case built while the session runs and kept; undo: built while it is paused, then ONE undo. rx: the APPLY
    text of a built drag. Pieces, vertex heights and pipe / subway pieces compared on both games at every step"""
    G = {"A": a, "B": b}
    for tag, name, p0, p1, pdrags in run + undo:
        ctx.check(lay_pipes(ctx, a, b, G[tag], pdrags, name),
                  "2 %s: %s laid %d pipe / subway drag(s), the same APPLY lines on both games" % (name, tag, len(pdrags)))
    wait_days(ctx, (a, b), 2)
    for tag, name, p0, p1, pdrags in run:
        g = G[tag]
        bx = F.box_of(p0, p1, margin)
        mid = ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2)
        ctx.say("=== %s: %s Force bridge %s -> %s over %s" % (name, tag, p0, p1, pdrags))
        s0 = state3(ctx, a, b, bx, name + "_before")
        ctx.check(s0["A"] == s0["B"] and s0["A"][2], "2 %s: before: pieces, heights and %d pipe / subway piece(s) equal on both games" % (name, len(s0["A"][2])))
        for _ in range(2):
            F.rd(ctx, g, "cam", "%d,%d" % mid, "2")
        F.rd(ctx, g, "tool", "road")
        time.sleep(1.0)
        nf = {x.tag: len(fbpm_lines(x)) for x in (a, b)}
        la = fb_drag(ctx, a, b, g, name, p0, p1)
        ctx.check(any(re.search(rx, l) for l in la), "2 %s: the drag replayed as a forced bridge, %d row(s), on both games" % (name, nrows))
        s1 = state3(ctx, a, b, bx, name + "_after")
        moved = sum(1 for r0, r1 in zip(s0["A"][1], s1["A"][1]) for u, v in zip(r0.split(), r1.split()) if u != v)
        new = len(s1["A"][0]) - len(s0["A"][0])
        ctx.check(s1["A"][0] == s1["B"][0] and new == 15 * nrows,
                  "2 %s: network pieces of the box equal on both games (%d pieces, %d new, 15 per row)" % (name, len(s1["A"][0]), new))
        ctx.check(s1["A"][1] == s1["B"][1] and moved > 0, "2 %s: every vertex height of the box equal on both games (%d values moved)" % (name, moved))
        c0 = {(r[0], r[1], r[2]) for r in s0["A"][2]}
        c1 = {(r[0], r[1], r[2]) for r in s1["A"][2]}
        ctx.check(s1["A"][2] == s1["B"][2] and c0 == c1,
                  "2 %s: pipe / subway pieces equal on both games and every cell kept (%d before, %d after, lost %s; %d piece(s) changed id or state)"
                  % (name, len(c0), len(c1), sorted(c0 - c1), len(set(s0["A"][2]) ^ set(s1["A"][2])) // 2))
        off = changed_off_ground(s0["A"], s1["A"], bx)
        ctx.check(not off, "2 %s: only pieces on moved ground changed id or state (%d others changed%s)" % (name, len(off), ": %s" % off[:6] if off else ""))
        la_, lb_ = fbpm_lines(a)[nf["A"]:], fbpm_lines(b)[nf["B"]:]
        ctx.say("  FBPIPEMOVE lines A:\n    %s" % "\n    ".join(la_[-12:]))
        ctx.check(la_ == lb_ and len([l for l in la_ if "bridge built over" in l]) >= 1 and not any("(NOT)" in l or "###" in l for l in la_),
                  "2 %s: the FBPIPEMOVE block ran on both games with the same log lines, no failure line (%d)" % (name, len(la_)))
        st = M.say_status(ctx, a)
        ctx.check(st.get("hash_bad") == "0", "2 %s: host saw no hash mismatch (hash_ok %s)" % (name, st.get("hash_ok")))
        if pic:
            F.pictures(ctx, a, b, pic, mid, 2)
            pic = None
    if not undo:
        return
    before = {c[1]: state3(ctx, a, b, F.box_of(c[2], c[3], margin), c[1] + "_before") for c in undo}
    for tag, name, p0, p1, pdrags in undo:   # camera jobs before the pause (no Frida while paused)
        for _ in range(2):
            F.rd(ctx, G[tag], "cam", "%d,%d" % ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2), "2")
        F.rd(ctx, G[tag], "tool", "road")
    time.sleep(1)
    pause_both(ctx, b, (a, b), "2 undo")
    for tag, name, p0, p1, pdrags in undo:
        g = G[tag]
        nf = {x.tag: len(fbpm_lines(x)) for x in (a, b)}
        la = fb_drag(ctx, a, b, g, name, p0, p1, paused=True)
        la_ = fbpm_lines(a)[nf["A"]:]
        ctx.check(any(re.search(rx, l) for l in la) and la_ == fbpm_lines(b)[nf["B"]:] and any("bridge built over" in l for l in la_),
                  "2 %s: %s's forced bridge over pipes while paused applied on both games (FBPIPEMOVE lines equal)" % (name, tag))
        n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
        g.ctl("undo")
        la, lb = wait_applies(ctx, a, b, n0, 1, name + " undo")
        ctx.say("  undo APPLY A: %s" % [l[:240] for l in la])
        ctx.check(la == lb and any("undid entry" in l for l in la), "2 %s: ONE undo by %s applied on both games" % (name, tag))
    resume(ctx, b, (a, b))
    for tag, name, p0, p1, pdrags in undo:
        s2 = state3(ctx, a, b, F.box_of(p0, p1, margin), name + "_after_undo")
        ctx.check(s2["A"] == s2["B"] == before[name]["A"] and s2["A"][2],
                  "2 %s: after the undo, pieces (%d), every vertex height and every pipe piece (%d) as before, on both games"
                  % (name, len(s2["A"][0]), len(s2["A"][2])))


def fbpm_lines(g):
    return F.netmod_lines(g, r"forcebridge pipemove:")


def t_all(ctx):
    d = os.path.abspath(ctx.a.out)
    env = dict(M.ENV)
    trees_dump = {}
    # ---- 1a: the host's city has several tree styles before anyone joins
    a = first_host(ctx, city=CITY, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_"), SC3NETMOD_BRIDGEPICK_AUTO="3"))
    if not ctx.check(a, "A: Roadless Paradise loaded"):
        return
    F.lab(a)
    time.sleep(3)
    ld = treemix_lines(a, r"load:")
    ctx.check(ld and "no tree styles" in ld[-1], "A: the stock city loads with no tree styles (%s)" % (ld[-1:] if ld else "no line"))
    a.ctl("trees %s %s %s" % (JUNGLE, DESERT, BF))
    a.wait_log(r"TEST> trees: City Properties OK with 3 tree box", 20, "trees")
    plant(a, P["P0"])
    a.wait_log(r"TEST> plant: tree tool on 48 cell\(s\) of \[8,112\]", 20, "P0 planted")
    time.sleep(2)
    d0 = tdump(ctx, a, "p0_local", P["P0"])
    ctx.say("  A P0 before hosting: %s" % styles(d0 or {}))
    ctx.check(d0 and {style_of(v) for v in d0.values() if v >= 100000} >= {JUNGLE, DESERT, BF},
              "1a: A planted P0 with Jungle + Desert + Black Forest ticked: all three styles in P0 (%s)" % styles(d0 or {}))
    a.ctl("host %d Ana" % ctx.a.port)
    if not ctx.check(a.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting"), "host A is hosting"):
        return
    # ---- 1d: a guest whose sc3netmod would plant other tree ids is refused at the join
    ctx.gap()
    dg = T.guest_up(ctx, "D", "SinArboles", env=dict(env, SC3NETMOD_TREEMIX="0"), city=CITY)
    st = dg and dg.wait(lambda s: s.get("state") == "ERROR", 90, "refused")
    err = (st or {}).get("error_en", "")
    ctx.say("D refused: %s" % err)
    ctx.say("D's window (game language): %s" % (st or {}).get("error"))
    ctx.check(st and "TREEMIX" in err, "1d: a guest with SC3NETMOD_TREEMIX=0 is refused at the join, the reason names the tree switch")
    mm = a.wait_log(r"MISMATCH>[^\r\n]*TREEMIX[^\r\n]*", 10, "host mismatch line")
    ctx.check(mm, "1d: the host logged the tree mismatch (%s)" % (mm.group(0)[:160] if mm else "none"))
    if dg:
        dg.kill()
        ctx.started.remove(dg)
    # ---- 1a: guest B joins, the transfer carries the tree record
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_"), SC3NETMOD_BRIDGEPICK_AUTO="4"), city=CITY)
    if b:
        F.lab(b)
    ok = b and b.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 90, "welcomed")
    if not ctx.check(ok, "B welcomed (TREEMIX active on both: env SC3NETMOD_TREEMIX_ACTIVE=1)"):
        return
    if "pause depth 0" not in F.tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):
        F.rd(ctx, a, "key", "0x50")
        time.sleep(1)
    F.tool(ctx, a, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    a.ctl("start")
    ctx.check(a.wait(lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF"), 240, "A running"), "A RUNNING")
    ctx.check(b.wait(lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF"), 90, "B running"), "B RUNNING")
    sv = treemix_lines(a, r"save:")
    lb = treemix_lines(b, r"load:")
    ctx.say("  A save lines: %s" % sv[-2:])
    ctx.say("  B load line: %s" % lb[-1:])
    m_sv = re.search(r"styles ([0-9A-F]{2})", sv[-1]) if sv else None
    m_ld = re.search(r"the city has tree styles, styles ([0-9A-F]{2})[^;]*; (\d+) tree\(s\) planted from the loader, (\d+) saved", lb[-1]) if lb else None
    ctx.check(m_sv and m_ld and m_sv.group(1) == m_ld.group(1) and m_ld.group(2) == m_ld.group(3) and "MISMATCH" not in lb[-1]
              and "not installed" not in lb[-1],
              "1a: B's load read the host's tree record 0x54524545: styles %s, every tree's style handed to the loader"
              % (m_ld.group(1) if m_ld else "?"))
    G = {"A": a, "B": b}
    time.sleep(3)
    pause_both(ctx, a, (a, b), "1a")
    da, db = compare_trees(ctx, a, b, "1a_join", ["P0"])
    trees_dump["join"] = da
    flip = sorted(k for k in d0 if da and in_rect(da, P["P0"]).get(k) not in (None, d0[k]))
    ctx.check(da and norm(in_rect(da, P["P0"])) == norm(d0), "1a: P0 on both games is the tree for tree copy of what A planted before "
              "hosting: same cells, style, type and density (%d redrawn as the other id of its pair at the load: %s)" % (
                  len(flip), [(k, d0[k], da[k]) for k in flip if k in da] if da else ""))
    resume(ctx, a, (a, b))
    # ---- 1b: both mayors plant, also over the same cells
    plant(a, P["P1"])
    plant(b, P["P2"])
    wait_days(ctx, (a, b), 3)
    plant(a, P["P3"], 2)
    plant(b, P["P3"], 2)      # the same cells as A, issued in the same turn
    plant(b, P["P1"], 1)      # over A's trees: a re-created tree keeps its style
    wait_days(ctx, (a, b), 4)
    pause_both(ctx, b, (a, b), "1b")
    da, db = compare_trees(ctx, a, b, "1b_plant", ["P1", "P2", "P3"])
    if da:
        for name in ("P1", "P2", "P3"):
            st_ = {style_of(v) for v in in_rect(da, P[name]).values() if v >= 100000}
            ctx.check(st_ and st_ <= {JUNGLE, DESERT, BF}, "1b: %s holds mixed styles from the ticked set only (%s)" % (name, styles(in_rect(da, P[name]))))
        p1a = in_rect(trees_dump["join"], P["P1"])
        kept = [k for k, v in p1a.items() if k in da and da[k] // 100000 != v // 100000]
        ctx.check(not kept, "1b: trees that stood in P1 before keep their style after both plant over them (%d of %d changed)" % (len(kept), len(p1a)))
    trees_dump["plant"] = da
    resume(ctx, a, (a, b))
    F.pictures(ctx, a, b, "1b_trees_mixed_both_games", (26, 116), 2)
    # ---- 1c: City Properties in the session, from each side
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    a.ctl("trees %s %s" % (NW, JUNGLE))
    new = F.wait_apply(ctx, (a, b), n0, "A City Properties")
    ra = re.findall(r"CMD> City Properties style recorded[^\r\n]*", a.log())
    ctx.say("  A recorded: %s" % ra[-1:])
    ctx.check(ra and ra[-1].endswith("2 tree box key(s)"), "1c: A's City Properties recorded with its 2 tree boxes ('T' block)")
    for t, g in (("A", a), ("B", b)):
        ap = re.findall(r"CMD> City Properties tree boxes:[^\r\n]*", g.log())
        ctx.check(ap and ap[-1].endswith("2 key(s)"), "1c: %s applied A's tree boxes (%s)" % (t, ap[-1:]))
    ctx.check(F.strip_seq(new["A"]) == F.strip_seq(new["B"]), "1c: the same APPLY lines on both games")
    plant(a, P["P4"])
    wait_days(ctx, (a, b), 3)
    n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
    b.ctl("trees %s %s" % (BASE, BF))
    new = F.wait_apply(ctx, (a, b), n0, "B City Properties")
    rb = re.findall(r"CMD> City Properties style recorded[^\r\n]*", b.log())
    ctx.say("  B recorded: %s" % rb[-1:])
    refused = re.findall(r"TEST> trees:[^\r\n]*", b.log())
    ctx.say("  B test line: %s" % refused[-1:])
    ctx.check(rb and rb[-1].endswith("2 tree box key(s)"), "1c: the guest B may change City Properties: recorded with its 2 tree boxes")
    for t, g in (("A", a), ("B", b)):
        ap = re.findall(r"CMD> City Properties tree boxes:[^\r\n]*", g.log())
        ctx.check(len(ap) >= 2 and ap[-1].endswith("2 key(s)"), "1c: %s applied B's tree boxes (%s)" % (t, ap[-1:]))
    plant(b, P["P5"])
    wait_days(ctx, (a, b), 4)
    pause_both(ctx, a, (a, b), "1c")
    da, db = compare_trees(ctx, a, b, "1c_props", ["P1", "P2", "P3", "P4", "P5"])
    if da:
        s4 = {style_of(v) for v in in_rect(da, P["P4"]).values() if v >= 100000 or style_of(v) == SKIN}
        s5 = {style_of(v) for v in in_rect(da, P["P5"]).values()}
        new4 = {k: v for k, v in in_rect(da, P["P4"]).items() if trees_dump["plant"].get(k) is None}
        new5 = {k: v for k, v in in_rect(da, P["P5"]).items() if trees_dump["plant"].get(k) is None}
        ctx.check(new4 and {style_of(v) for v in new4.values()} <= {NW, JUNGLE},
                  "1c: new trees in P4 (A, North West + Jungle) are North West / Jungle only (%s)" % styles(new4))
        ctx.check(new5 and {style_of(v) for v in new5.values()} <= {BASE, BF},
                  "1c: new trees in P5 (B, base + Black Forest) are base (stock id) / Black Forest only (%s)" % styles(new5))
        old = {k: v for k, v in trees_dump["plant"].items() if k in da and da[k] // 100000 != v // 100000}
        ctx.check(not old, "1c: no standing tree changed style when City Properties changed (%d changed)" % len(old))
        ctx.say("  (s4 %s, s5 %s)" % (s4, s5))
    trees_dump["props"] = da
    resume(ctx, a, (a, b))
    # ---- 2: forced bridges over water pipes and subway tubes, from each side
    bridges_over_pipes(ctx, a, b, FB_RUN, FB_UNDO, r"force bridge", 1, pic="2_fbpipe_A_both_games")
    # ---- 1e: B leaves, a fresh game rejoins as B: the resync reloads the host's city everywhere
    pause_both(ctx, a, (a, b), "1e before the drop")
    da, db = compare_trees(ctx, a, b, "1e_before_drop")
    trees_dump["before_drop"] = da
    resume(ctx, a, (a, b))
    b.kill()
    ctx.check(a.wait_log(r"PLAYER> 1 \"Beto\" left: connection lost[^\r\n]*", 30, "drop seen"), "1e: host saw B leave")
    a.ctl("pause")
    a.wait(lambda s: s.get("turn_state") == "PAUSED", 30, "A paused alone")
    # the reference is A's city right before the resync: A plays on alone for some days after the drop and the sim can
    # remove trees then (run r5: 5 stock trees between boundary 90 and 93, already gone in the city sent at 93)
    trees_dump["before_drop"] = tdump(ctx, a, "1e_alone") or trees_dump["before_drop"]
    ctx.gap()
    c = T.guest_up(ctx, "C", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_C_"), SC3NETMOD_BRIDGEPICK_AUTO="4"), city=CITY2)
    if c:
        F.lab(c)
    ctx.check(c and c.wait(lambda s: s.get("my_id") == "1", 90, "C welcomed as 1"), "1e: C welcomed with B's id 1")
    ok = a.wait(lambda s: s.get("state") == "RUNNING" and s.get("epoch") == "2" and s.get("turn_state") not in (None, "OFF", "PRESTART"), 300, "A epoch 2")
    ok = ok and c.wait(lambda s: s.get("state") == "RUNNING" and s.get("epoch") == "2" and s.get("turn_state") not in (None, "OFF", "PRESTART"), 300, "C epoch 2")
    ctx.check(ok, "1e: the join resynced the session (epoch 2 on A and C)")
    for t, g in (("A", a), ("C", c)):
        ld = treemix_lines(g, r"load:")
        ctx.say("  %s load line: %s" % (t, ld[-1:]))
        m_ = re.search(r"; (\d+) tree\(s\) planted from the loader, (\d+) saved", ld[-1]) if ld else None
        ctx.check(ld and "the city has tree styles" in ld[-1] and m_ and m_.group(1) == m_.group(2) and "MISMATCH" not in ld[-1],
                  "1e: %s reloaded the session city with its tree record, every saved style handed to the loader" % t)
    if not a.wait(lambda s: s.get("turn_state") == "PAUSED", 60, "A paused again"):
        a.ctl("pause")
    a.wait(lambda s: s.get("turn_state") == "PAUSED", 60, "A paused")
    c.wait(lambda s: s.get("turn_state") == "PAUSED", 60, "C paused")
    da, dc = compare_trees(ctx, a, c, "1e_rejoin", ["P0", "P1", "P2", "P3", "P4", "P5"])
    if da:
        bd = trees_dump["before_drop"] or {}
        # the session runs a few days between the resync and the pause and the sim can remove trees then (f1: 2, the same on
        # both games). The load line says how many trees came back from the save; after that a tree may only be gone
        gone = sorted(k for k in set(bd) - set(da) if k not in dc)
        sd = sorted(k for k in (set(bd) | set(da)) - set(gone) if norm(bd).get(k) != norm(da).get(k))
        ctx.say("  1e: %d tree(s) removed by the sim after the resync, on both games: %s" % (len(gone), gone[:8]))
        ctx.check(bd and not sd and m_ and int(m_.group(1)) == len(bd), "1e: after the resync every tree stands where it stood with the style, type and density it had before B left (%d trees, %d differ%s)"
                  % (len(da), len(sd), ": %s" % sd[:6] if sd else ""))
        idv = sorted(k for k in set(bd) & set(da) if bd[k] != da[k])
        pairs = sorted({(bd[k] % 100000, da[k] % 100000) for k in idv})
        ctx.say("  1e: %d tree(s) came back as the other id of their (type, density) pair (stock load: no tree id is saved, "
                "CreateOccupant draws one of 2 ids, SIMGEOM 0x1000c882): %s" % (len(idv), pairs))
    resume(ctx, c, (a, c))
    F.pictures(ctx, a, c, "1e_after_rejoin_both_games", (26, 116), 2)
    # ---- 3: about 30 days after the last action, saves equal
    pa, pc = os.path.join(d, "mptrees_A.sc3"), os.path.join(d, "mptrees_C.sc3")
    for p_ in (pa, pc):
        if os.path.exists(p_):
            os.remove(p_)
    k = M.tday(a.status()) + SAVE_DAYS
    a.ctl("saveat %d %s" % (k, pa))
    c.ctl("saveat %d %s" % (k, pc))
    a.ctl("speed 3")
    ok = M.run_script(ctx, {"A": a, "C": c}, [], k, 1800)
    ctx.check(ok, "3: ran to boundary %d (%d days after the last action)" % (k, SAVE_DAYS))
    ctx.check(a.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "A saved"), "3: A saved at %d" % k)
    ctx.check(c.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "C saved"), "3: C saved at %d" % k)
    time.sleep(2)
    M.final_checks(ctx, a, c, k, "3")
    res = M.compare_saves(ctx, pa, pc, "3")
    if res:
        ctx.check(res[0], "3: saves at boundary %d equal (byte-identical, or only the camera record differs)" % k)
    compare_trees(ctx, a, c, "3_end")
    hs = [l for l in treemix_lines(a, r"save:")]
    ctx.say("treemix save lines on A (one per hash boundary when the hash runs the flora layer's Save): %d, last %s" % (len(hs), hs[-1:]))
    ctx.check(len(hs) > SAVE_DAYS and "written" in hs[-1],
              "hash coverage: the flora layer's Save hook (treemix tx_save) runs inside every boundary hash and writes record 0x54524545 into it")


SP_CASES = [("x", [((x, 47), (x, 53)) for x in (101, 102, 112, 113)], (100, 50), (114, 50)),
            ("z", [((119, z), (125, z)) for z in (35, 36, 46, 47)], (122, 34), (122, 48))]
EU_CASES = [("A", [], (492, 461), (504, 461)), ("C", [], (306, 492), (306, 504))]   # verify/eu1024 sites A and C


@again
def sp_game(ctx, tag, city, env):
    # the bridge type window is modal: answered by BRIDGEPICK_AUTO, as in the session runs (else the test line blocks)
    e = dict(M.ENV, SC3NETMOD_BRIDGEPICK_AUTO="3")
    e.update(env)
    g = T.Game(ctx, tag, city=city, env=e)
    if not ctx.check(g.wait(lambda st: st.get("city"), 600, "city loaded"), "%s: %s loaded (%s)" % (tag, city, env or "defaults")):
        return None
    g.aim_city = city                    # roadover_drive aims with this city's terrain heights
    F.lab(g)
    time.sleep(5)
    if "pause depth 0" not in F.tool(ctx, g, [os.path.join(TOOLS, "sc3pause.py")]):
        F.rd(ctx, g, "key", "0x50")
        time.sleep(1)
    F.tool(ctx, g, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    return g


def sp_bridge(ctx, g, name, pdrags, p0, p1):
    """single player: pipes (net 5 through the manager slot), then a Force bridge road through the same slot (every mod
    wrapper runs, as verify/eu1024 drove it). Returns (pipes before, pipes after, put-back lines, built line)"""
    for q0, q1 in pdrags:
        g.ctl("road 5 %d %d %d %d" % (q0 + q1))
        g.wait_log(r"TEST> road net 5 %d,%d\.\.%d,%d" % (q0 + q1), 20, "pipe")
    time.sleep(2)
    bx = F.box_of(p0, p1, 4)
    pb = pipes(ctx, g, bx, name + "_before")
    F.rd(ctx, g, "tool", "road")
    nf = len(fbpm_lines(g))
    ml = [force_mode(ctx, g)]
    ctx.check(ml and ml[-1].endswith("2"), "%s: Force bridge mode 2 set before the drag (%s)" % (name, ml[-1:]))
    g.ctl("road 1 %d %d %d %d" % (p0 + p1))
    m = g.wait_log(r"TEST> road net 1 %d,%d\.\.%d,%d[^\r\n]*" % (p0 + p1), 60, "forced road")
    time.sleep(4)
    pa = pipes(ctx, g, bx, name + "_after")
    ls = fbpm_lines(g)[nf:]
    ctx.say("  %s %s: %s\n    %s" % (g.tag, name, m.group(0) if m else "no road line", "\n    ".join(ls)))
    return pb, pa, ls, m.group(0) if m else ""


def t_sp(ctx):
    """single player, Roadless Paradise: the fbpipe_B layout (and the same along z) with FBPIPEHOLD2 off, then on"""
    res = {}
    for hold in ("0", "1"):
        env = {"SC3NETMOD_FBPIPEHOLD2": "0"} if hold == "0" else {}
        g = sp_game(ctx, "S" + hold, CITY, env)
        if not g:
            return
        on = F.netmod_lines(g, r"FBPIPEHOLD2")
        ctx.say("  %s" % on[-1:])
        for ax, pdrags, p0, p1 in SP_CASES:
            pb, pa, ls, built = sp_bridge(ctx, g, "sp%s_%s" % (hold, ax), pdrags, p0, p1)
            cb, ca = {(r[0], r[1]) for r in pb}, {(r[0], r[1]) for r in pa}
            backs = [l for l in ls if "old piece is back" in l]
            res[(hold, ax)] = (sorted(cb - ca), pa)
            ctx.say("  HOLD2=%s %s: %d pipe cells before, %d after, lost %s, put back %d (NOT %d)" % (hold, ax, len(cb), len(ca), sorted(cb - ca),
                    len(backs), sum(1 for l in backs if "(NOT)" in l)))
            ctx.check("ret 1" in built or "commit call 1" in built, "sp HOLD2=%s %s: the forced bridge was built (%s)" % (hold, ax, built[-60:]))
            if hold == "1":
                ctx.check(cb == ca and not any("(NOT)" in l for l in backs),
                          "sp HOLD2=1 %s: no pipe cell lost (%d cells), every put-back took (%d lines)" % (ax, len(ca), len(backs)))
        g.kill()
        ctx.started.remove(g)
        ctx.gap()
    lost_off = res.get(("0", "x"), ([], []))[0] + res.get(("0", "z"), ([], []))[0]
    ctx.check(lost_off, "sp: with FBPIPEHOLD2=0 the same drags lose pipe cells (%s): the switch is the cause" % lost_off)


def t_burst(ctx):
    """a road drag posted while the game does not run (process suspended for the length of the posts, as a starved game
    thread sees it): with Escape posted right behind it, and without. Shows what a late Escape does to a finished drag"""
    import ctypes
    nt = ctypes.windll.ntdll
    g = sp_game(ctx, "Q", CITY, {})
    if not g:
        return
    for _ in range(2):
        F.rd(ctx, g, "cam", "107,48", "2")
    got = {}
    for name, z, esc, freeze in (("control, no freeze, Escape after 2 s", 44, True, False), ("freeze, Escape behind the drag", 48, True, True),
                                 ("freeze, no Escape", 52, False, True)):
        F.rd(ctx, g, "tool", "road")
        time.sleep(1)
        h = ctypes.windll.kernel32.OpenProcess(0x0800, False, g.pid)      # PROCESS_SUSPEND_RESUME, this driver's own game
        if freeze:
            nt.NtSuspendProcess(h)
        try:
            F.rd(ctx, g, "drag", "102,%d" % z, "112,%d" % z)
            if esc:
                F.rd(ctx, g, "key", "0x1B")
        finally:
            if freeze:
                nt.NtResumeProcess(h)
            ctypes.windll.kernel32.CloseHandle(h)
        time.sleep(8)
        got[name] = len(F.cells(ctx, g, (102, z, 112, z), "burst_%d" % z))
        ctx.say("  %s: %d road piece(s) of 11" % (name, got[name]))
        F.rd(ctx, g, "key", "0x1B")
        time.sleep(1)
    v = list(got.values())
    ctx.check(v[0] == 11, "burst: the control drag builds (%d of 11)" % v[0])
    ctx.say("burst result: %s" % got)


def _maps(g):
    """the MODMAPS lines (process map of the crime / pollution layers against the city file's) of every load of the session"""
    with open(os.path.join(g.inst, "sc3mp.log"), errors="replace") as f:
        return [ln.split("MODMAPS ", 1)[1].strip() for ln in f if "process map" in ln]


def t_rep(ctx):
    """MPTREES_REP sessions (default 8): host, join, start, 6 boundaries, no command; stops at the first hash mismatch"""
    n = int(os.environ.get("MPTREES_REP", "8"))
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="1", SC3NETMOD_BRIDGEPICK_AUTO="1")
    for i in range(1, n + 1):
        a = T.host_up(ctx, env=env, city=CITY)
        if not ctx.check(a, "rep %d of %d: host up" % (i, n)):
            break
        F.lab(a)
        ctx.gap()
        b = T.guest_up(ctx, "B", "Beto", env=env, city=CITY)
        if not ctx.check(b, "rep %d of %d: guest up" % (i, n)):
            break
        F.lab(b)
        b.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 120, "welcomed")
        if i % 2 and "pause depth 0" not in F.tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):   # every other session: host
            F.rd(ctx, a, "key", "0x50")                                                             # unpauses before START
            time.sleep(1)
        a.ctl("start")
        up = lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF")   # noqa: E731
        a.wait(up, 240, "A running")
        b.wait(up, 90, "B running")
        a.wait(lambda s: int(s.get("hash_ok") or 0) + int(s.get("hash_bad") or 0) >= 6, 240, "6 hashes compared")
        st = a.status()
        ok = int(st.get("hash_bad") or 0) == 0 and int(st.get("resyncs") or 0) == 0 and int(st.get("hash_ok") or 0) >= 6
        for g in (a, b):
            for ln in _maps(g):
                ctx.say("  %s MODMAPS %s" % (g.tag, ln))
        ctx.check(ok, "rep %d of %d: every hash equal (ok %s, bad %s, resyncs %s; %s)" % (
            i, n, st.get("hash_ok"), st.get("hash_bad"), st.get("resyncs"), (st.get("mismatch") or "no mismatch")[:160]))
        for g in (a, b):
            g.kill()
        if not ok:
            break
        ctx.gap()


# ---- the 30 s limit of the sc3resize installs (ARMWAIT)
DELAY_JS = r"""
(function () {           // the main thread sleeps once, right before it loads the first SIM*.DLL of the game
  let done = false;
  Interceptor.attach(Process.getModuleByName('KERNELBASE.dll').getExportByName('LoadLibraryExW'), { onEnter(a) {
    if (done || a[0].isNull()) return;
    const n = a[0].readUtf16String();
    if (!/(^|[\\/])SIM[A-Z]+[.]DLL$/i.test(n)) return;
    done = true; send('DELAY ' + n + ' by %d s'); Thread.sleep(%d);
  } });
})();
"""
SPOOF_JS = r"""
let on = true;
const f = Process.getModuleByName('sc3resize.dll').getExportByName('sc3resize_armed');
Interceptor.attach(f, { onEnter(a) { this.i = a[0].toInt32(); }, onLeave(r) { if (on && this.i === 5) r.replace(ptr(2)); } });
rpc.exports = { off() { on = false; } };
"""
SIM_BLOCKS = ("RELOCATE", "ROADOVER", "ZONEDEMO", "NEWREWARD", "LMLOCK", "LMBUFF")


@again
def late_game(ctx, tag, env=None, delay=0, ini=None, city=CITY, wait=True):
    def mutate(dst):
        if ini:
            with open(os.path.join(dst, "sc3mp.ini"), "a") as f:
                f.write("\n[mp]\n" + ini + "\n")
    keep = mplan.BIND_JS
    if delay:
        mplan.BIND_JS = keep + DELAY_JS % (delay, delay)
    try:
        g = T.Game(ctx, tag, city=city, env=dict(M.ENV, SC3NETMOD_BRIDGEPICK_AUTO="1", **(env or {})), inst=ctx.clone(tag, mutate))
    finally:
        mplan.BIND_JS = keep
    if wait and not ctx.check(g.wait(lambda st: st.get("city"), 600, "city loaded"), "%s: city loaded (delay %d s, %s)" % (tag, delay, env or "default limit")):
        return None
    return g


def rz_lines(g, pat):
    with open(os.path.join(g.inst, "sc3resize.log"), errors="replace") as f:
        return [ln.split("] ", 1)[-1].strip() for ln in f if re.search(pat, ln)]


def gave_up(g):
    return sorted({ln.split(">")[0].split("] ")[-1] for ln in rz_lines(g, r"> .*not loaded: off|SIMUI\.DLL never loaded")})


def armed(ctx, g):
    """{block: value} of the SC3RESIZE_ARMED_ lines this game sends in HELLO"""
    p = os.path.join(g.inst, "sc3mp_manifest_%d.txt" % g.pid)
    g.ctl("manifest")
    t0 = time.time()
    while time.time() - t0 < 60 and not os.path.exists(p):
        time.sleep(0.3)
    time.sleep(0.5)
    with open(p, errors="replace") as f:
        return dict(re.findall(r"SC3RESIZE_ARMED_(\w+)=(\w+)", f.read()))


def settle(ctx, g):
    t0 = time.time()
    while True:
        a = armed(ctx, g)
        if "starting" not in a.values() or time.time() - t0 > 60:
            return a
        os.remove(os.path.join(g.inst, "sc3mp_manifest_%d.txt" % g.pid))
        time.sleep(1)


def refused(ctx, g, port, name):
    g.ctl("join 127.0.0.1 %d %s" % (port, name))
    st = g.wait(lambda s: s.get("state") == "ERROR", 90, "refused") or {}
    ctx.say("  %s refused: %s | %s" % (g.tag, st.get("error_en"), st.get("error")))
    return (st.get("error_en") or "").strip()


def welcomed(g, port, name):
    g.ctl("join 127.0.0.1 %d %s" % (port, name))
    return g.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 90, "welcomed")


def play(ctx, a, b, n):
    """start, until n hashes were compared: the host's status"""
    a.ctl("start")
    up = lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF")   # noqa: E731
    a.wait(up, 240, "A running")
    b.wait(up, 240, "B running")
    a.wait(lambda s: int(s.get("hash_ok") or 0) + int(s.get("hash_bad") or 0) >= n, 400, "%d hashes compared" % n)
    st = a.status()
    ctx.say("  hash_ok %s hash_bad %s resyncs %s epoch %s %s" % tuple(st.get(k) for k in ("hash_ok", "hash_bad", "resyncs", "epoch", "mismatch")))
    return st


def t_late(ctx):
    """the game's DLLs come 35 s late: old limit (SC3RESIZE_ARMWAIT=30) and new one, single player and session"""
    port = ctx.a.port
    c = late_game(ctx, "C")
    base = settle(ctx, c)
    ctx.say("control armed: %s" % base)
    ctx.check(set(base) == set(SIM_BLOCKS) and base["LMBUFF"] == "1" and not gave_up(c) and not rz_lines(c, "arms late"),
              "late: control start: 6 armed lines, LMBUFF on, no block gave up, none late (%s)" % base)
    c.kill()
    ctx.gap()
    o = late_game(ctx, "O", {"SC3RESIZE_ARMWAIT": "30"}, 35)
    ao, go = settle(ctx, o), gave_up(o)
    ctx.check("LMBUFF" in go and ao["LMBUFF"] == "0", "late: old limit, single player: blocks that gave up %s, LMBUFF armed %s" % (go, ao["LMBUFF"]))
    a = late_game(ctx, "A")
    a.ctl("host %d Ana" % port)
    a.wait(lambda s: s.get("state") == "HOSTING_LOBBY", 30, "hosting")
    r = refused(ctx, o, port, "Lento")
    ctx.check(r.startswith("The host refused: ") and "switch SC3RESIZE_ARMED_LMBUFF differs (host 1, yours 0)" in r and "starting" not in r,
              "late: old limit, session: refused at the join, the reason names the block (%s)" % r)
    o.kill()
    ctx.gap()
    n = late_game(ctx, "N", None, 35)
    an, gn, ln = settle(ctx, n), gave_up(n), rz_lines(n, "arms late")
    for x in ln:
        ctx.say("  N %s" % x)
    ctx.check(an == base and not gn, "late: new limit, single player: same blocks armed as the control, none gave up (%s, gave up %s)" % (an, gn))
    ctx.check(any("LMBUFF arms late" in x for x in ln) and all(float(re.search(r"after ([0-9.]+) s", x).group(1)) >= 30 for x in ln),
              "late: new limit: %d block(s) logged that they armed after 30 s, with the seconds" % len(ln))
    sp = n.session.create_script(SPOOF_JS)
    sp.load()
    r = refused(ctx, n, port, "Lento")
    ctx.check("your game is still starting, try again" in r and "differs" not in r, "late: a guest whose block has not settled is told it is still starting (%s)" % r)
    sp.exports_sync.off()
    ctx.check(welcomed(n, port, "Lento"), "late: the same guest joins once settled")
    st = play(ctx, a, n, 6)
    ctx.check(int(st.get("hash_bad") or 0) == 0 and int(st.get("resyncs") or 0) == 0 and int(st.get("hash_ok") or 0) >= 6,
              "late: new limit, session with the late guest: every hash equal, no resync (ok %s, bad %s)" % (st.get("hash_ok"), st.get("hash_bad")))
    n.kill()
    a.kill()
    ctx.gap()
    # what the old limit did to a session: a slow HOST (its city file carries tables without the rows, the guest adds them
    # at every load), the join check told to skip the lines on both PCs
    ini = "ignore_env=" + ",".join("SC3RESIZE_ARMED_" + x for x in SIM_BLOCKS)
    o = late_game(ctx, "O", {"SC3RESIZE_ARMWAIT": "30"}, 35, ini)
    ctx.check("LMBUFF" in gave_up(o), "late: old limit, slow host: gave up %s" % gave_up(o))
    o.ctl("host %d Lento" % port)
    o.wait(lambda s: s.get("state") == "HOSTING_LOBBY", 30, "hosting")
    b = late_game(ctx, "B", None, 0, ini)
    ctx.check(welcomed(b, port, "Beto"), "late: old limit, slow host, join check skipped on purpose: the guest gets in")
    st = play(ctx, o, b, 3)
    for g in (o, b):
        for ln in _maps(g):
            ctx.say("  %s MODMAPS %s" % (g.tag, ln))
    ctx.check(int(st.get("hash_bad") or 0) > 0, "late: that session is out of sync (ok %s, bad %s, resyncs %s): the limit is the cause" % (
        st.get("hash_ok"), st.get("hash_bad"), st.get("resyncs")))
    b.kill()
    o.kill()
    ctx.gap()
    # the same slow host with the new limit
    n = late_game(ctx, "N", None, 35)
    n.ctl("host %d Lento" % port)
    n.wait(lambda s: s.get("state") == "HOSTING_LOBBY", 30, "hosting")
    b = late_game(ctx, "B")
    ctx.check(welcomed(b, port, "Beto"), "late: new limit, slow host: the guest joins")
    st = play(ctx, n, b, 6)
    ctx.check(int(st.get("hash_bad") or 0) == 0 and int(st.get("resyncs") or 0) == 0 and int(st.get("hash_ok") or 0) >= 6,
              "late: new limit, slow host: every hash equal, no resync (ok %s, bad %s)" % (st.get("hash_ok"), st.get("hash_bad")))
    b.kill()
    n.kill()
    ctx.gap()
    # the host's own list was built while one of its blocks was still starting: read again at the next HELLO
    a = late_game(ctx, "A")
    sp = a.session.create_script(SPOOF_JS)
    sp.load()
    a.ctl("host %d Ana" % port)
    a.wait(lambda s: s.get("state") == "HOSTING_LOBBY", 30, "hosting")
    b = late_game(ctx, "B")
    r = refused(ctx, b, port, "Beto")
    ctx.check("the host's game is still starting, try again" in r and "differs" not in r, "late: a host that has not settled says so (%s)" % r)
    sp.exports_sync.off()
    ctx.check(welcomed(b, port, "Beto"), "late: the same guest joins once the host settled, without hosting again")


HIDE_JS = r"""
const S = Process.getModuleByName('sc3resize.dll'), e = S.base.add(S.size);
let n = 0;               // sc3resize's install threads never see SIMRCI.DLL: ZONEDEMO and PLACEHINTS keep waiting
Interceptor.attach(Process.getModuleByName('KERNELBASE.dll').getExportByName('GetModuleHandleA'), {
  onEnter(a) { this.h = !a[0].isNull() && this.returnAddress.compare(S.base) >= 0 && this.returnAddress.compare(e) < 0 && a[0].readAnsiString() === '@HIDE@'; },
  onLeave(r) { if (this.h) { n++; r.replace(ptr(0)); } } });
rpc.exports = { n() { return n; } };
"""


def t_close(ctx):
    """the game closes while installs still wait: as fast as a game with nothing waiting"""
    import ctypes
    import sc3io
    res = {}
    for tag, hide in (("K", False), ("H", True)):
        keep = mplan.BIND_JS
        if True:                  # the same hook in both games, the control hides a name nobody waits for; loaded before the first install thread runs: sc3resize.dll is a static import's child
            mplan.BIND_JS = keep + "\nsetTimeout(function w() { if (!Process.findModuleByName('sc3resize.dll')) return setTimeout(w, 1); (function () {" + \
                HIDE_JS.replace("@HIDE@", "SIMRCI.DLL" if hide else "NOBODY.DLL").replace("rpc.exports = { n() { return n; } };", "setInterval(() => send('HIDDEN ' + n), 30000);") + "})(); }, 0);"
        try:
            g = T.Game(ctx, tag, city=None, env=dict(M.ENV), inst=ctx.clone(tag))
        finally:
            mplan.BIND_JS = keep
        t0 = time.time()
        ok = follow(g, lambda: at_menu(g.pid) or time.sleep(0.25), "main menu")       # the menu itself is up: the intro screen before it loads the sprites and closes only after that
        ctx.say("  %s: main menu up %s after %.1f s" % (tag, ok, time.time() - t0))
        waiting = not rz_lines(g, r"ZONEDEMO> (on|SIMRCI)")
        h = sc3io.game_hwnd(g.pid)
        t0 = time.time()
        ctypes.windll.user32.PostMessageA(h, 0x0010, 0, 0)       # WM_CLOSE: the game asks "Salir ... OK / Cancelar" (CLOSEX)
        while time.time() - t0 < 60 and not rz_lines(g, r"CLOSEX> WM_CLOSE: main menu"):
            time.sleep(0.1)
        time.sleep(3)
        for _ in range(4):                                       # Enter = OK; the clock starts at the answer that closed it
            t0 = time.time()
            sc3io.key(h, 0x0D)
            while time.time() - t0 < 15 and _alive(g.pid):
                time.sleep(0.05)
            if not _alive(g.pid):
                break
        res[tag] = (bool(ok), waiting, time.time() - t0, _alive(g.pid))
        ctx.say("  %s: menu %s, ZONEDEMO still waiting %s, closed after %.1f s, alive %s" % ((tag,) + res[tag]))
        if _alive(g.pid):
            g.kill()
        ctx.gap()
    ctx.check(res["K"][0] and not res["K"][1] and not res["K"][3], "close: control game closes (%.1f s)" % res["K"][2])
    ctx.check(res["H"][0] and res["H"][1] and not res["H"][3] and res["H"][2] < res["K"][2] + 3,
              "close: a game with installs still waiting closes as fast (%.1f s against %.1f s)" % (res["H"][2], res["K"][2]))


def at_menu(pid):
    """the visible main menu: pMainMenuWin 0x004faa3c, vtable 0x004d2c20, visible bit +0xa0 (the test of sc3resize's CLOSEX)"""
    import ctypes
    k = ctypes.WinDLL("kernel32")
    k.OpenProcess.restype = ctypes.c_void_p
    h = k.OpenProcess(0x0010, False, pid)          # VM_READ
    if not h:
        return False

    def rd(a):
        v = ctypes.c_ulong()
        ok = k.ReadProcessMemory(ctypes.c_void_p(h), ctypes.c_void_p(a), ctypes.byref(v), 4, None)
        return v.value if ok else 0
    w = rd(0x004faa3c)
    r = bool(w and rd(w) == 0x004d2c20 and rd(w + 0xa0) & 1)
    k.CloseHandle(ctypes.c_void_p(h))
    return r


def _alive(pid):
    import ctypes
    k = ctypes.windll.kernel32
    h = k.OpenProcess(0x00100000, False, pid)      # SYNCHRONIZE
    if not h:
        return False
    r = k.WaitForSingleObject(h, 0) != 0
    k.CloseHandle(h)
    return r


def t_menu(ctx):
    """a start whose city file another process holds: does the game stay in the main menu?"""
    import ctypes
    from ctypes import wintypes
    k = ctypes.windll.kernel32
    k.CreateFileW.restype = wintypes.HANDLE
    p = os.path.join(ctx.tree, "Cities", "mptrees_held.sc3")
    shutil.copyfile(os.path.join(ctx.tree, "Cities", CITY), p)          # this test's own file, no hard link
    got = []
    for share, name in ((0, "no sharing"), (1, "read sharing")):
        h = k.CreateFileW(p, 0x80000000, share, None, 3, 0, None)
        g = late_game(ctx, "M", None, 0, None, os.path.basename(p), wait=False)
        st = g.wait(lambda s: s.get("city"), 90 if not share else 600, "city loaded" if share else "held city loaded")
        got.append(bool(st))
        ctx.say("  at the main menu: %s" % at_menu(g.pid))
        ctx.say("MENU TEST: city file held with %s: city loaded %s" % (name, bool(st)))
        k.CloseHandle(wintypes.HANDLE(h))
        g.kill()
        ctx.gap()
    ctx.check(got == [False, True], "menu: a city file held with no sharing does not load, one held with read sharing does (%s)" % got)
    os.remove(p)


# ---- ROADOVER: network drags over zoned buildings (sc3resize, on again in the full mod set)
RO_CITY = "Berlin, Germany.sc3"


def zoned(g, bx):
    """the zoned buildings of a box, from sc3mp's test line findzoned (one column a call: it stops at 12 buildings):
    [(type, x0, z0, x1, z1, zone)]"""
    k0, n = len(g.log()), bx[2] - bx[0] + 1
    for x in range(bx[0], bx[2] + 1):
        g.ctl("findzoned %d %d %d %d" % (x, bx[1], x, bx[3]))
    t0 = time.time()
    while time.time() - t0 < 60 and g.log()[k0:].count("TEST> findzoned [") < n:
        time.sleep(0.3)
    return sorted(tuple(map(int, m)) for m in re.findall(
        r"TEST> zoned building type (\d+) cells \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] zone (\d+)", g.log()[k0:]))


def ro_lines(g):
    return [l for l in rz_lines(g, r"ROADOVER> ") if " drag over " not in l or "not built" in l]


PAUSED = {"SC3_FORCE_PAUSED": "1"}      # the driver's own session is on the game since the spawn: no attach while paused
RO_FARM, RO_FRAN = "Farmsville.sc3", "Frankfurt, Germany.sc3"
RO_RIVER = ((7, 45), (24, 45))           # Frankfurt: houses on the bank, 6 cells of water
RO_SACR, RO_RIVER2 = "Sacramento, CA.sc3", ((148, 53), (148, 74))      # flat banks, 6 cells of water, houses inland
RO_HILL = ((192, 67), (192, 79))         # Frankfurt: a hill with houses on it
RO_TOOLS = {"road": "road", "avenue": "road", "boulevard": "road", "rail": "rail", "highway": "hway", "power": "0x10005001"}
RO_ROWS = {"avenue": 2, "boulevard": 3, "highway": 2}


def undo_lines(g):
    try:
        with open(os.path.join(g.inst, "sc3undo.log"), errors="replace") as f:
            return [ln.split("] ", 1)[-1].strip() for ln in f if re.search(r"UNDO> entry \d+ .*refunded", ln)]
    except OSError:
        return []


MODAL_JS = """rpc.exports = { rect() {      // the focus window (GZGraphicD+0x6cdb8 -> sink +0x30 -> +0x30), its screen rect +0x14
  const f = Process.getModuleByName('GZGraphicD.dll').base.add(0x6cdb8).readPointer().add(0x30).readPointer().add(0x30).readPointer();
  return f.isNull() ? null : [0, 4, 8, 12].map(o => f.add(0x14 + o).readS32()); } };"""


def dismiss(ctx, g, tries=4):
    """answer the open modal window: Enter (= Yes) first, then a posted click on its check button: the engineer's report
    ignores Enter and Escape. -> tries used"""
    import sc3io
    sc = g.session.create_script(MODAL_JS)
    sc.load()
    n = 0
    for _ in range(tries):
        q = sc.exports_sync.rect()
        if not q:
            break
        ctx.say("  %s: modal window %s" % (g.tag, q))
        sc3io.key(sc3io.game_hwnd(g.pid), 0x0D)
        time.sleep(1.5)
        if not sc.exports_sync.rect():
            n += 1
            break
        sc3io.click(sc3io.game_hwnd(g.pid), q[2] - 27, q[3] - 22)        # one button: the check
        time.sleep(0.8)
        if sc.exports_sync.rect():
            sc3io.click(sc3io.game_hwnd(g.pid), q[2] - 83, q[3] - 20)    # No / Si: Si
        n += 1
        time.sleep(1.5)
    left = sc.exports_sync.rect()
    sc.unload()
    if left:
        ctx.say("  %s: a modal window is still open: %s" % (g.tag, left))
    return n


def no_trees(rows):
    """fb_probe alt rows without the tree marker (major type 5): the stock drag build 0x10014a23 clears the plant on its first
    two cells (vt+0x3c, +0x74, +0x48) before it asks or refuses anything"""
    return ["".join(" " if c == "5" and k >= 6 and (k - 6) % 4 == 2 else c for k, c in enumerate(r)) for r in rows]


def ro_state(ctx, g, bx, tag):
    return zoned(g, bx), F.cells(ctx, g, bx, tag), F.heights(ctx, g, bx, tag)


def wait_new(fn, n0, timeout=60):
    t0 = time.time()
    while time.time() - t0 < timeout and len(fn()) <= n0:
        time.sleep(0.5)
    time.sleep(2)
    return fn()[n0:]


def ro_case(ctx, g, name, kind, p0, p1, stays=False, tabs=0, force=0, enter=0, houses_stay=False, pic=False, river=False, direct=False):
    """one real tool drag over zoned buildings, checked, then one undo, checked. direct: the exact cells go to the manager's
    drag build (sc3mp test line `road`: slot +0xf0 with the cells marked valid, as the tool's Apply leaves them), for hills and
    banks where a posted drag cannot be aimed"""
    bx = F.box_of(p0, p1, 4)
    line = [(p0[0] + (k if p1[0] != p0[0] else 0), p0[1] + (k if p1[1] != p0[1] else 0)) for k in range(max(p1[0] - p0[0], p1[1] - p0[1]) + 1)]
    z0, c0, h0 = ro_state(ctx, g, bx, name + "_0")
    under = [b for b in z0 if any(b[1] <= x <= b[3] and b[2] <= z <= b[4] for x, z in line)]
    ctx.check(under, "%s: %d zoned building(s) under the drag line" % (name, len(under)))
    mid = line[len(line) // 2]
    if river or force == 1:              # long lines: 6 cells lower on the screen, clear of the Calles panel
        mid = (mid[0] - 6, mid[1] - 6)
    F.rd(ctx, g, "cam", "%d,%d" % mid, env=PAUSED)
    F.rd(ctx, g, "tool", RO_TOOLS[kind], env=PAUSED)
    for _ in range(tabs):
        F.rd(ctx, g, "key", "0x09", env=PAUSED)
    if force:
        k0 = len(F.netmod_lines(g, r"F(9|10) -> (force span )?mode"))
        F.rd(ctx, g, "key", "0x%x" % (0x78 if force == 1 else 0x79), env=PAUSED)
        ml = wait_new(lambda: F.netmod_lines(g, r"F(9|10) -> (force span )?mode"), k0)
        ctx.check(ml and ml[-1].endswith(str(force)), "%s: force mode %d on (%s)" % (name, force, ml[-1:]))
    n0, f0, u0 = len(ro_lines(g)), len(F.netmod_lines(g, r"forcetunnel: |forcebridge: ")), len(undo_lines(g))
    if direct:
        g.ctl("road 1 %d %d %d %d" % (p0 + p1))
    else:
        F.rd(ctx, g, "drag", "%d,%d" % p0, "%d,%d" % p1, env=PAUSED)
    if enter:
        time.sleep(4)
        dismiss(ctx, g)
    ls = wait_new(lambda: ro_lines(g), n0, 20 if (force or stays) else 60)
    fl = F.netmod_lines(g, r"forcetunnel: |forcebridge: ")[f0:]
    ctx.say("  %s: %s | %s" % (name, ls, fl[-6:]))
    if pic:
        im = F.frame(ctx, g, name)
        if im:
            im.save(os.path.join(ctx.a.out, "ro_%s.jpg" % name), quality=88)
    dismiss(ctx, g)
    F.rd(ctx, g, "key", "0x1B", env=PAUSED)
    z1, c1, h1 = ro_state(ctx, g, bx, name + "_1")
    gone = [b for b in z0 if b not in z1]
    new = {c for c in c1 if c1[c] != c0.get(c)}
    if stays:          # "refused": the stock builder said no after it shaped the ground, which stock leaves so (FORCE_BRIDGE.md)
        mo = [re.search(r"funds (\d+) -> (\d+)", l) for l in ls]
        ctx.check(z1 == z0 and c1 == c0 and (stays == "refused" or no_trees(h1) == no_trees(h0)) and not any("removed)" in l for l in ls)
                  and any("not built" in l for l in ls) and all(x and x[1] == x[2] for x in mo),
                  "%s: nothing built, nothing charged, every building and piece stays (%d buildings)" % (name, len(z0)))
        return ls, fl, z0, z1
    if houses_stay:
        ctx.check(z1 == z0 and new, "%s: the tunnel is built (%d new pieces) and every building above it stays (%d)" % (name, len(new), len(z0)))
    else:
        ctx.check(gone and set(under) <= set(gone), "%s: the %d building(s) under the line are gone (%d in all)" % (name, len(under), len(gone)))
        built = [c for c in line if "%d,%d" % c in new]
        ctx.check(len(built) == len(line), "%s: a piece on each of the %d cells of the line (%d new pieces in the box)" % (name, len(line), len(new)))
    m = [re.search(r"network (\d+) \+ bulldozing (\d+); funds (\d+) -> (\d+)", l) for l in ls]
    m = [tuple(map(int, x.groups())) for x in m if x]
    if not force and not houses_stay:
        ctx.check(m and all((a - b >= n + e if river else a - b == n + e) and e > 0 for n, e, a, b in m), "%s: charged the drag + the bulldozing (%s)" % (name, m))
    if direct:                          # sc3undo records tool drags only: this case's undo is in the session test
        return ls, fl, z0, z1
    g.ctl("undo")
    ul = wait_new(lambda: undo_lines(g), u0)
    z2, c2, h2 = ro_state(ctx, g, bx, name + "_2")
    ctx.check(z2 == z0 and c2 == c0 and h2 == h0, "%s: ONE undo: every building, piece and height as before (%s)" % (name, ul[-1:]))
    if m and ul:
        paid = m[0][2] - m[-1][3]
        ctx.check("$%d refunded" % paid in ul[-1], "%s: the undo refunded all of it ($%d)" % (name, paid))
    return ls, fl, z0, z1


def ro_game(ctx, tag, city, env):
    g = sp_game(ctx, tag, city, dict({"SC3RESIZE_ROADMENU_MODE": "0", "SC3NETMOD_BRIDGEPICK_AUTO": "1",
                                      "SC3RESIZE_FRAMEDUMP": os.path.join(os.path.abspath(ctx.a.out), "dump_%s_" % tag)}, **env))
    if g:
        F.rd(ctx, g, "key", "0x50")         # paused: the sim must not touch the lots between two looks
        time.sleep(2)
    return g


def t_ro(ctx):
    """ROADOVER in single player, all mods: each tool over the same houses, then Force bridge / tunnel and a river"""
    g = ro_game(ctx, "RF", RO_FARM, {})
    if not g:
        return
    ctx.check(rz_lines(g, r"ROADOVER> on: "), "ro: ROADOVER is on in the full mod set (%s)" % rz_lines(g, r"ROADOVER> on: ")[-1:])
    a, b = (111, 30), (111, 37)
    if os.environ.get("RO_ONLY"):            # lab runs: the Frankfurt cases alone
        g.kill()
        ctx.started.remove(g)
        return t_ro_frankfurt(ctx)
    ro_case(ctx, g, "road", "road", a, b, pic=True)
    ro_case(ctx, g, "rail", "rail", a, b)
    ro_case(ctx, g, "highway", "highway", a, b, pic=True)
    ro_case(ctx, g, "power", "power", a, b)
    ro_case(ctx, g, "avenue", "avenue", a, b, tabs=1)
    ro_case(ctx, g, "boulevard", "boulevard", a, b, tabs=1)
    F.rd(ctx, g, "tool", "road", env=PAUSED)
    F.rd(ctx, g, "key", "0x09", env=PAUSED)        # back to Road
    ro_case(ctx, g, "forcebridge_road", "road", (131, 48), (144, 48), stays=True, force=2, enter=1)
    g.kill()
    ctx.started.remove(g)
    ctx.gap()
    g = ro_game(ctx, "RO", RO_FARM, {"SC3RESIZE_PLOPOVER": "0"})
    if g:
        z0 = zoned(g, F.box_of(a, b, 4))
        F.rd(ctx, g, "cam", "111,33", env=PAUSED)
        F.rd(ctx, g, "tool", "road", env=PAUSED)
        F.rd(ctx, g, "drag", "111,30", "111,37", env=PAUSED)
        time.sleep(5)
        ctx.check(zoned(g, F.box_of(a, b, 4)) == z0 and z0, "ro: with Construir sobre zonas off the same drag leaves all %d buildings" % len(z0))
        g.kill()
        ctx.started.remove(g)
        ctx.gap()
    t_ro_frankfurt(ctx)


def t_ro_frankfurt(ctx):
    for auto in ("1", "-1"):
        g = ro_game(ctx, "RC" if auto == "1" else "RN", RO_FRAN, {"SC3NETMOD_BRIDGEPICK_AUTO": auto})
        if not g:
            return
        if auto == "1":
            ro_case(ctx, g, "river_refused", "road", *RO_RIVER, stays="refused", direct=True, enter=1)
            ro_case(ctx, g, "forcetunnel_road", "road", *RO_HILL, direct=True, force=1, enter=1, houses_stay=True, pic=True)
        else:
            ro_case(ctx, g, "river_no", "road", *RO_RIVER, stays=True, direct=True)
        g.kill()
        ctx.started.remove(g)
        ctx.gap()
    g = ro_game(ctx, "RS", RO_SACR, {})
    if g:
        ro_case(ctx, g, "river_yes", "road", *RO_RIVER2, pic=True, river=True)
        g.kill()
        ctx.started.remove(g)
        ctx.gap()


def ro2(ctx, a, b, bx, tag):
    return {g.tag: ro_state(ctx, g, bx, tag) for g in (a, b)}


def t_romp(ctx):
    """ROADOVER in a two-player session (Frankfurt): both players drag over zoned buildings, one undo each, then days and saves"""
    d = os.path.abspath(ctx.a.out)
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE="0", SC3NETMOD_BRIDGEPICK_AUTO="1")
    a = T.host_up(ctx, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_")), city=RO_FRAN)
    if not ctx.check(a, "romp: host A is hosting"):
        return
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_")), city=RO_FRAN)
    if not ctx.check(b and b.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 90, "welcomed"), "romp: B welcomed"):
        return
    for g in (a, b):
        F.lab(g)
        g.aim_city = RO_FRAN
        ctx.check(armed(ctx, g).get("ROADOVER") == "1", "romp: %s sends SC3RESIZE_ARMED_ROADOVER=1" % g.tag)
    if "pause depth 0" not in F.tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):
        F.rd(ctx, a, "key", "0x50")
        time.sleep(1)
    F.tool(ctx, a, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    a.ctl("start")
    up = lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF")   # noqa: E731
    ctx.check(a.wait(up, 240, "A running") and b.wait(up, 90, "B running"), "romp: A and B RUNNING")
    time.sleep(4)
    pause_both(ctx, a, (a, b), "romp")
    flat = ((74, 27), (81, 27))
    cases = [("A", "road", "road") + flat + (0, 0, ""), ("B", "rail", "rail") + flat + (0, 0, ""),
             ("A", "highway", "highway") + flat + (0, 0, ""), ("B", "power", "power") + flat + (0, 0, ""),
             ("B", "avenue", "avenue") + flat + (1, 0, ""),
             ("A", "fbridge", "road", (51, 138), (51, 151), 0, 2, "stays"),
             ("A", "river", "road") + RO_RIVER + (0, 2, "keep"), ("A", "ftunnel", "road") + RO_HILL + (0, 1, "")]
    if os.environ.get("RO_ONLY"):            # lab runs
        cases = [c for c in cases if c[1] in os.environ["RO_ONLY"].split(",")]
    for tag, name, kind, p0, p1, tabs, force, mode in cases:
        g = {"A": a, "B": b}[tag]
        bx = F.box_of(p0, p1, 4)
        s0 = ro2(ctx, a, b, bx, "mp_%s_0" % name)
        ctx.check(s0["A"] == s0["B"] and s0["A"][0], "romp %s: before: %d zoned buildings, pieces and heights equal on both games" % (name, len(s0["A"][0])))
        F.rd(ctx, g, "cam", "%d,%d" % ((p0[0] + p1[0]) // 2, (p0[1] + p1[1]) // 2), env=PAUSED)
        F.rd(ctx, g, "tool", RO_TOOLS[kind], env=PAUSED)
        for _ in range(tabs):
            F.rd(ctx, g, "key", "0x09", env=PAUSED)
        for k in range(3 if force else 0):
            k0 = len(F.netmod_lines(g, r"F(9|10) -> (force span )?mode"))
            F.rd(ctx, g, "key", "0x%x" % (0x78 if force == 1 else 0x79), env=PAUSED)
            ml = wait_new(lambda: F.netmod_lines(g, r"F(9|10) -> (force span )?mode"), k0)
            if ml and ml[-1].endswith(str(force)):
                break
        n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
        r0 = {x.tag: len(ro_lines(x)) for x in (a, b)}
        rec0 = int(g.status().get("cmds_recorded", "0"))
        if name in ("fbridge", "river", "ftunnel"):
            g.ctl("road 1 %d %d %d %d" % (p0 + p1))          # exact cells, see ro_case's direct
        else:
            F.rd(ctx, g, "drag", "%d,%d" % p0, "%d,%d" % p1, env=PAUSED)
        t0 = time.time()
        while time.time() - t0 < 30 and int(g.status().get("cmds_recorded", "0")) <= rec0:
            time.sleep(0.5)
        if mode == "stays":
            time.sleep(6)
            la, lb = [F.strip_seq(F.applies(x)[n0[x.tag]:]) for x in (a, b)]
        else:
            la, lb = wait_applies(ctx, a, b, n0, 1, name)
        ls = {x.tag: ro_lines(x)[r0[x.tag]:] for x in (a, b)}
        ctx.say("  %s APPLY %s | %s" % (name, [l[:260] for l in la], ls["A"]))
        dismiss(ctx, g)                                          # the reason on the drawing PC: its window holds the clock
        F.rd(ctx, g, "key", "0x1B", env=PAUSED)
        s1 = ro2(ctx, a, b, bx, "mp_%s_1" % name)
        gone = len(set(s0["A"][0]) - set(s1["A"][0]))
        if mode == "stays":
            ctx.check(la == lb and s1["A"] == s1["B"] and s1["A"][:2] == s0["A"][:2] and no_trees(s1["A"][2]) == no_trees(s0["A"][2]), "romp %s: refused, every building, piece and height stays on both games (%d buildings)" % (name, len(s0["A"][0])))
            continue
        ctx.check(la == lb and la and s1["A"] == s1["B"] and s1["A"][1] != s0["A"][1],
                  "romp %s: %s's drag built the same on both games (%d buildings gone, pieces and heights equal)" % (name, tag, gone))
        ctx.check(gone == 0 if name == "ftunnel" else (gone > 0 and ls["A"] == ls["B"]),
                  "romp %s: %s" % (name, "every building above the tunnel stays" if name == "ftunnel" else "the same buildings and the same price on both games (%d)" % gone))
        if mode != "keep":
            n0 = {x.tag: len(F.applies(x)) for x in (a, b)}
            g.ctl("undo")
            la, lb = wait_applies(ctx, a, b, n0, 1, name + " undo")
            s2 = ro2(ctx, a, b, bx, "mp_%s_2" % name)
            ctx.check(la == lb and any("undid entry" in l for l in la) and s2["A"] == s2["B"] == s0["A"],
                      "romp %s: ONE undo by %s: every building, piece and height as before, on both games" % (name, tag))
    for g in (a, b):
        dismiss(ctx, g)
    resume(ctx, a, (a, b))
    pa, pb = os.path.join(d, "romp_A.sc3"), os.path.join(d, "romp_B.sc3")
    for p_ in (pa, pb):
        if os.path.exists(p_):
            os.remove(p_)
    k = M.tday(a.status()) + 15
    a.ctl("saveat %d %s" % (k, pa))
    b.ctl("saveat %d %s" % (k, pb))
    a.ctl("speed 3")
    ctx.check(M.run_script(ctx, {"A": a, "B": b}, [], k, 900), "romp: ran to boundary %d" % k)
    ok = a.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "A saved") and b.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "B saved")
    ctx.check(ok, "romp: both saved at %d" % k)
    time.sleep(2)
    M.final_checks(ctx, a, b, k, "romp")
    res = M.compare_saves(ctx, pa, pb, "romp")
    ctx.check(res and res[0], "romp: saves at boundary %d equal" % k)


def t_eu(ctx):
    """Europolis 1024: verify/eu1024 sites A (pipes across) and C (pipe under the whole road) still build, no pipe lost"""
    g = sp_game(ctx, "E", "Europolis 1024.sc3", {"SC3NETMOD_BRIDGEPICK_AUTO": "1"})   # 2 types fit there: row 3 = No
    if not g:
        return
    for site, pdrags, p0, p1 in EU_CASES:
        pb, pa, ls, built = sp_bridge(ctx, g, "eu_" + site, pdrags, p0, p1)
        cb, ca = {(r[0], r[1]) for r in pb}, {(r[0], r[1]) for r in pa}
        ok = [l for l in ls if "bridge built over" in l]
        ctx.check(ok and cb == ca and not any("(NOT)" in l for l in ls),
                  "eu1024 site %s: built over pipes (%s), %d pipe cells before and after, none lost" % (site, ok[-1][23:110] if ok else "no build line", len(cb)))


def t_rows(ctx, mode):
    """Avenue (2 rows) / Boulevard (3 rows): forced bridges over paired pipe lines in a session, one undo, saves equal"""
    d, n, kind = os.path.abspath(ctx.a.out), mode + 1, ("", "avenue", "boulevard")[mode]
    env = dict(M.ENV, SC3RESIZE_ROADMENU_MODE=str(mode), SC3NETMOD_BRIDGEPICK_AUTO="1")
    a = T.host_up(ctx, env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_A_")), city=CITY)
    if not ctx.check(a, "%s: host A is hosting" % kind):
        return
    F.lab(a)
    ctx.gap()
    b = T.guest_up(ctx, "B", "Beto", env=dict(env, SC3RESIZE_FRAMEDUMP=os.path.join(d, "dump_B_")), city=CITY)
    if not ctx.check(b and b.wait(lambda s: s.get("state") == "JOINING" and s.get("my_id", "-1") != "-1", 90, "welcomed"), "%s: B welcomed" % kind):
        return
    F.lab(b)
    if "pause depth 0" not in F.tool(ctx, a, [os.path.join(TOOLS, "sc3pause.py")]):
        F.rd(ctx, a, "key", "0x50")
        time.sleep(1)
    F.tool(ctx, a, [os.path.join(TOOLS, "set_funds.py"), "3000000"])
    a.ctl("start")
    up = lambda s: s.get("state") == "RUNNING" and s.get("turn_state") not in (None, "OFF")   # noqa: E731
    ctx.check(a.wait(up, 240, "A running") and b.wait(up, 90, "B running"), "%s: A and B RUNNING" % kind)
    time.sleep(4)
    xs, zs = (101, 102, 112, 113), (35, 36, 46, 47)
    run = [("A", kind + "_x", (100, 42), (114, 42), [((x, 37), (x, 47)) for x in xs]),
           ("B", kind + "_z", (122, 34), (122, 48), [((117, z), (128, z)) for z in zs])]
    undo = [("B", kind + "_undo_x", (100, 53), (114, 53), [((x, 49), (x, 58)) for x in xs]),
            ("A", kind + "_undo_z", (138, 34), (138, 48), [((133, z), (143, z)) for z in zs])]
    bridges_over_pipes(ctx, a, b, run, undo, r"netrows: %d of %d rows built, force 2" % (n, n), n, pic="4_%s_over_pipes_both_games" % kind, margin=5)
    pa, pb = os.path.join(d, kind + "_A.sc3"), os.path.join(d, kind + "_B.sc3")
    for p_ in (pa, pb):
        if os.path.exists(p_):
            os.remove(p_)
    k = M.tday(a.status()) + 12
    a.ctl("saveat %d %s" % (k, pa))
    b.ctl("saveat %d %s" % (k, pb))
    a.ctl("speed 3")
    ctx.check(M.run_script(ctx, {"A": a, "B": b}, [], k, 900), "%s: ran to boundary %d" % (kind, k))
    ok = a.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "A saved") and b.wait(lambda s: s.get("turn_state") == "STOPPED", 180, "B saved")
    ctx.check(ok, "%s: both saved at %d" % (kind, k))
    time.sleep(2)
    M.final_checks(ctx, a, b, k, kind)
    res = M.compare_saves(ctx, pa, pb, kind)
    ctx.check(res and res[0], "%s: saves at boundary %d equal" % (kind, k))


def tree_without_mix(ctx):
    """a hard-linked second tree without the tree_mix package: its records taken out of the two overlay containers (fresh
    files) and its pixel DATs unlinked, i.e. the reverse of verify/treemix/install_overlay.py"""
    import shutil
    sys.path.insert(0, NETMOD)
    import netpack as NP
    import netpack_florasets as FLO
    import ixf_insert
    t2 = os.path.join(os.path.dirname(ctx.tree), "tree_nomix")
    done = os.path.join(t2, "nomix.done")
    if os.path.exists(done):                    # the loader is rebuilt with the mods: keep it equal to the tree's
        shutil.copy2(os.path.join(ctx.tree, "Apps", "sc3mods.dll"), os.path.join(t2, "Apps", "sc3mods.dll"))
        return t2
    if not os.path.isdir(t2):
        import subprocess
        subprocess.run([sys.executable, "-B", os.path.join(NETMOD, "link_tree.py"), ctx.tree, t2], check=True, capture_output=True)
    for f in ("SC3U.exe", "sc3mods.dll"):       # link_tree skips the loader
        p = os.path.join(t2, "Apps", f)
        if os.path.exists(p):
            os.remove(p)
        shutil.copy2(os.path.join(ctx.tree, "Apps", f), p)
    ents = FLO.compile_entries(NP, NP.Stock(t2, None), NP.load_manifest(os.path.join(NETMOD, "examples", "tree_mix")))
    ov = os.path.join(t2, "mods", "netmod", "overlay")
    drop = {"Apps/Res/Occupant/OccupantAttribs_Korea.IXF": {(FLO.FLORA_GROUP, nid, FLO.FLORA_TYPE) for e in ents for nid, _ in e["exemplars"]},
            "Apps/Res/Sprites/CSAttrib_Korea.IXF": {tuple(t[:3]) for e in ents for t in e["tables"]}}
    for rel, keys in drop.items():
        p = os.path.join(ov, rel.replace("/", os.sep))
        recs, data = NP.ixf_parse.parse(p)
        keep = [(r["group"], r["instance"], r["type"], bytes(data[r["offset"]:r["offset"] + r["size"]])) for r in recs
                if (r["group"], r["instance"], r["type"]) not in keys]
        ctx.say("nomix: %s: %d records, %d taken out" % (rel, len(recs), len(recs) - len(keep)))
        os.remove(p)                            # a link: never written through
        with open(p, "wb") as f:
            f.write(ixf_insert.new_container(keep))
    for e in ents:
        if e["pix_group"] is not None:
            os.remove(os.path.join(ov, (FLO.PIX_FILE % e["pix_group"]).replace("/", os.sep)))
    open(done, "w").write("ok")
    return t2


def t_nopack(ctx):
    """a guest whose install has no tree_mix package (TREEMIX left on) joins a host that has it"""
    t2 = tree_without_mix(ctx)
    a = T.host_up(ctx, env=dict(M.ENV), city=CITY)
    if not ctx.check(a, "nopack: host A is hosting"):
        return
    a.ctl("trees %s %s" % (JUNGLE, DESERT))
    ctx.gap()
    keep, ctx.tree = ctx.tree, t2
    try:
        b = T.guest_up(ctx, "B", "SinPaquete", env=dict(M.ENV), city=CITY)
    finally:
        ctx.tree = keep
    st = b and b.wait(lambda s: s.get("state") == "ERROR", 90, "refused")
    ctx.say("guest state %s: %s" % ((st or (b and b.status()) or {}).get("state"), (st or {}).get("error_en")))
    ctx.say("guest's window: %s" % (st or {}).get("error"))
    cl = treemix_lines(b, r"tree_mix copies") if b else []
    ctx.check(cl and "NOT installed" in cl[-1], "nopack: the guest's game has no tree_mix copies (%s)" % cl[-1:])
    ctx.check(st and st.get("error_en", "").strip() == "The host refused: switch SC3NETMOD_TREEMIX_ACTIVE differs (host 1, yours 0)",
              "nopack: the guest is refused at the join, the reason names the tree package switch (%s)" % (st or {}).get("error_en"))
    ctx.check(a.status().get("state") == "HOSTING_LOBBY", "nopack: the host is still hosting (%s)" % a.status().get("state"))


WATER_SITES = [("pair", 548, (549, 550)), ("single", 742, (743,))]   # bridge x0 (row z 530), private pipe line(s), flat land at 29


def water(ctx, g, cells_, tag):
    x0, x1 = min(c[0] for c in cells_), max(c[0] for c in cells_)
    z0, z1 = min(c[1] for c in cells_), max(c[1] for c in cells_)
    out = F.tool(ctx, g, [os.path.join(NETMOD, "fb_probe.py"), "water", "%d,%d" % (x0, z0), "%d,%d" % (x1, z1)])
    m = re.search(r"^WATER (.*)$", out, re.M)
    r = json.loads(m.group(1)) if m else None
    ctx.say("  water %s: %s" % (tag, r))
    return r


def t_water(ctx):
    """does water flow through re-seated pipes: a private pipe line with a police station at its far end, not connected
    (dry); the forced bridge over it; then its near end joined to a fed main (verify/pw1024 repro city: tower, pipe row
    z 520): the station must become watered, and the only way there is under the bridge's approach"""
    g = sp_game(ctx, "W", "mptrees_water.sc3", {"SC3NETMOD_BRIDGEPICK_AUTO": "1"})
    if not g:
        return
    g.ctl("speed 3")
    spots = {}
    for name, x0, lines in WATER_SITES:
        for x in lines:
            g.ctl("road 5 %d 524 %d 545" % (x, x))
            g.wait_log(r"TEST> road net 5 %d,524\.\.%d,545" % (x, x), 30, "pipe")
        st = (lines[-1] + 2, 542)
        g.ctl("tool SIMGEOM.DLL 970f 10006201 %d %d" % st)
        time.sleep(6)
        spots[name] = [(st[0], st[1]), (st[0] + 3, st[1] + 3)]
    time.sleep(40)
    for name, x0, lines in WATER_SITES:
        r = water(ctx, g, spots[name], name + " before")
        ctx.check(r and r["buildings"] > 0 and not r["watered"], "water %s: the station stands at the far end and is dry (line not connected)" % name)
        pb, pa, ls, built = sp_bridge(ctx, g, "water_" + name, [], (x0, 530), (x0 + 14, 530))
        cb, ca = {(r_[0], r_[1]) for r_ in pb}, {(r_[0], r_[1]) for r_ in pa}
        ctx.check("commit call 1" in built and cb and cb == ca and any("re-seated" in l for l in ls),
                  "water %s: forced bridge built over the line, %d pipe cells before and after (%s)" % (name, len(ca), [l for l in ls if "bridge built" in l][-1:]))
    time.sleep(40)
    for name, x0, lines in WATER_SITES:
        r = water(ctx, g, spots[name], name + " bridge built, not connected")
        ctx.check(r and r["buildings"] > 0 and not r["watered"], "water %s: still dry with the bridge built and the line not connected" % name)
        g.ctl("road 5 %d 520 %d 524" % (lines[0], lines[0]))
        g.wait_log(r"TEST> road net 5 %d,520\.\.%d,524" % (lines[0], lines[0]), 30, "connection")
    t0, res = time.time(), {}
    while time.time() - t0 < 150 and not (len(res) == len(WATER_SITES) and all(r and r["watered"] for r in res.values())):
        time.sleep(15)
        res = {name: water(ctx, g, spots[name], name + " connected") for name, _, _ in WATER_SITES}
    for name, x0, lines in WATER_SITES:
        r = res.get(name)
        ctx.check(r and r["buildings"] > 0 and r["watered"] > 0,
                  "water %s: connected at the near end, water passes under the bridge and reaches the station (%s)" % (name, r))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--shots", default=None)
    ap.add_argument("--port", type=int, default=30340)
    ap.add_argument("tests", nargs="*", default=["all"])
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    a.shots = a.shots or os.path.join(a.out, "shots")
    ctx = T.Ctx(a, "mptrees")
    orig = ctx.check

    def check(ok, what):   # one numbered progress line per check
        r = orig(ok, what)
        print("[%d/?] %s %s" % (len(ctx.checks), what[:150], "PASS" if ok else "FAIL"), flush=True)
        return r
    ctx.check = check
    games = []
    init0, kill0 = mplan.LoopbackGame.__init__, mplan.LoopbackGame.kill

    def init(self, *x, **k):
        guard()
        c = k.get("city")
        if c and not os.path.exists(os.path.join(ctx.tree, "Cities", c)):
            raise Guard("STOP: no city file %s in %s" % (c, ctx.tree))      # else the game waits in an error box (f1, f2 W)
        init0(self, *x, **k)
        games.append(self)

    def kill(self):
        if self.p.poll() not in (None, 0) and self.tag not in ("K", "H") and not getattr(self, "_kept", False):
            CRASHES.append("%s pid %d code %s" % (self.tag, self.pid, self.p.poll()))
        try:
            self.session.detach()        # before the kill: frida removes that game's agent itself
        except Exception:
            pass
        dead = getattr(self, "_kept", False)
        self._kept = True
        kill0(self)
        if dead:                         # killed before: the log of this tag belongs to a later game by now
            return
        dst = os.path.join(os.path.abspath(a.out), "logs", "%02d_%s_%d" % (games.index(self) if self in games else 99, self.tag, self.pid))
        for n in ("sc3mp.log", "sc3resize.log", "sc3netmod.log", "sc3perf.log", "sc3simrun.log"):      # the next start of this tag overwrites them
            src = os.path.join(self.inst, n)
            if os.path.exists(src):
                os.makedirs(dst, exist_ok=True)
                shutil.copy2(src, dst)
        try:                             # a start slower than the 30 s limit leaves LMBUFF off: the known desync cause, named here
            with open(os.path.join(dst, "sc3resize.log"), errors="replace") as f:
                lm = [ln.strip() for ln in f if re.search(r"LMBUFF> (on|off|SIM)", ln)]
        except OSError:
            lm = []
        print("start %s pid %d: %s" % (self.tag, self.pid, lm[-1][:110] if lm else "no LMBUFF line"), flush=True)
    mplan.LoopbackGame.__init__, mplan.LoopbackGame.kill = init, kill
    frida_setup(ctx)
    p = os.path.join(ctx.tree, "Cities", CITY)
    if os.stat(p).st_nlink > 1:          # the trees hard-link it: another session's game may hold it while ours opens it
        shutil.copyfile(p, p + ".own")
        os.replace(p + ".own", p)
        ctx.say("%s is this tree's own copy now" % CITY)
    try:
        for t in a.tests:
            {"all": t_all, "sp": t_sp, "eu": t_eu, "avenue": lambda c: t_rows(c, 1), "boulevard": lambda c: t_rows(c, 2),
             "nopack": t_nopack, "burst": t_burst, "rep": t_rep, "late": t_late, "close": t_close, "menu": t_menu, "water": t_water, "ro": t_ro, "romp": t_romp, "starts": t_starts}[t](ctx)
            for g in list(ctx.started):
                g.kill()
            ctx.started.clear()
            time.sleep(3)
    except Exception as e:
        import traceback
        ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
    finally:
        ok = ctx.finish()
        n = sum(1 for c in ctx.checks if c[0])
        for g in games:              # the games are gone: end the sessions, then frida's helper, so the folders unlock
            try:
                g.session.detach()
            except Exception:
                pass
        import frida
        n1 = len(_fdirs())
        frida.shutdown()
        time.sleep(2)
        print("frida: %d game(s), %d attach(es), %d tool queries on shared sessions; folders in %s: %d before the clean-up, %d after"
              % (len(games), ATTACHES["real"], ATTACHES["shared"], TMPD, n1, purge()), flush=True)
        print("FREEZES: %d of %d starts %s" % (len(FREEZES), len(games), FREEZES), flush=True)
        print("starts: %d, crashed while loading: %d %s" % (len(games), len(CRASHES), CRASHES), flush=True)
        print("mptrees: %d of %d checks pass -> %s" % (n, len(ctx.checks), "PASS" if ok else "FAIL"), flush=True)


if __name__ == "__main__":
    main()
