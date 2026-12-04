"""mpreload_test.py - loops the host's reload of its own save at the session start (stream mpreload, round 2026-12-03
phase 5, verify/mpreload/RESULTS.md). Real games on one PC, driven through sc3mp's control file like mptest.py.

  py -3.12 re/tools/sc3mp/mpreload_test.py --tree <dev\\mpreload\\tree> --inst <dev\\mpreload\\inst> --out <verify\\mpreload\\x> <test>
tests:
  inproc   one host game: host -> start (no guest) -> host reload -> leave, --n times in the same process (a fresh game
           after --per reloads or after a failed one), --idle seconds of running city before each start
  pair     the mpjoinfix shape: host A + guest B fresh games, start --wait s after B is welcomed, --n times
  load     one game, no session: the game's own Load of the city file (ctl "load"), --n times (control: no mp_det_begin)

Every reload result is one "[N/M] reload ok|FAILED" line. The log keeps every FAULTDIAG / LOAD threw line of the run.
Mods: --mods all12 (default: the 12 mod DLLs, SC3RESIZE_CIVDLG=0) or a SC3MODS_LIST. Only PIDs this script started stop.
"""
import argparse
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mptest as T  # noqa: E402

ALL12 = ("sc3autosave.dll;sc3bigcity.dll;sc3dataview.dll;sc3landfill.dll;sc3mp.dll;sc3netmod.dll;sc3overscroll.dll;"
         "sc3perf.dll;sc3resize.dll;sc3restore.dll;sc3simrun.dll;sc3undo.dll")
ENV = {"SC3MODS_LOCKSTEP": "0", "SC3MP_TEST": "1", "SC3MP_HASHDUMP": "", "SC3RESIZE_CIVDLG": "0"}
RX_RESULT = re.compile(r"START> host reload of its own save: (ok|FAILED)")
RX_LOADCTL = re.compile(r'CTL> load ".*": (ok|FAILED)')
RX_KEEP = re.compile(r"FAULTDIAG>|threw 0x|reload guard|FAILED|RELOAD>|LOAD>|DET> begin|LOADDROP")


class Tally:
    def __init__(self, ctx, n):
        self.ctx, self.n, self.i, self.ok, self.bad = ctx, n, 0, 0, 0

    def add(self, ok, extra=""):
        self.i += 1
        if ok:
            self.ok += 1
        else:
            self.bad += 1
        line = "[%d/%d] reload %s%s" % (self.i, self.n, "ok" if ok else "FAILED", extra)
        print(line, flush=True)
        self.ctx.say(line)


def keep_lines(ctx, g, since):
    txt = g.log()
    for ln in txt.splitlines()[since:]:
        if RX_KEEP.search(ln):
            ctx.say("  %s: %s" % (g.tag, ln))
    return len(txt.splitlines())


def wait_count(g, rx, n, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        ms = rx.findall(g.log())
        if len(ms) >= n:
            return ms[n - 1]
        if not g.alive():
            return None
        time.sleep(0.25)
    return None


def run_city(ctx, g):
    """--speed N: the city runs at speed N (resume + speed) before the start, like a game left running in the lobby"""
    if ctx.a.speed:
        g.ctl("resume")
        g.ctl("speed %d" % ctx.a.speed)
    st = g.status()
    ctx.say("%s: before start pause %s day %s" % (g.tag, st.get("pause"), st.get("day")))


def t_inproc(ctx):
    a = ctx.a
    tal = Tally(ctx, a.n)
    k = 0
    while tal.i < a.n:
        k += 1
        g = T.Game(ctx, "%sA%d" % (a.tag, k), city=a.city, env=ENV)
        if not g.wait(lambda st: st.get("city"), 300, "city loaded"):
            ctx.check(False, "game %d did not load its city" % k)
            g.kill()
            return
        seen, done = 0, 0
        while done < a.per and tal.i < a.n:
            g.ctl("host %d Ana%s" % (a.port, a.tag))
            if not g.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting"):
                ctx.check(False, "not hosting")
                break
            run_city(ctx, g)
            time.sleep(a.idle)
            g.ctl("start")
            r = wait_count(g, RX_RESULT, done + 1, 120)
            seen = keep_lines(ctx, g, seen)
            if r is None:
                ctx.check(False, "no reload result (process alive %s)" % g.alive())
                break
            tal.add(r == "ok", " (game %d reload %d)" % (k, done + 1))
            done += 1
            if r != "ok":
                break
            g.wait(lambda st: st.get("state") == "RUNNING", 30, "running")
            time.sleep(a.run)
            g.ctl("leave")
            g.wait(lambda st: st.get("state") in ("IDLE", "ERROR"), 30, "left")
        ctx.lf.write(ctx.scrub("\n----- %s sc3mp.log (tail)\n%s\n" % (g.tag, "\n".join(g.log().splitlines()[-400:]))))
        g.kill()
        ctx.started.remove(g)
        time.sleep(3)
    ctx.check(True, "loop done")
    ctx.say("RESULT reloads %d, failed %d" % (tal.i, tal.bad))
    ctx.check(tal.bad == 0, "%d of %d reloads failed" % (tal.bad, tal.i))


def t_pair(ctx):
    a = ctx.a
    tal = Tally(ctx, a.n)
    for k in range(1, a.n + 1):
        A = T.host_up(ctx, "%sA%d" % (a.tag, k), env=ENV, city=a.city)
        if not A:
            ctx.check(False, "host up")
            return
        ctx.gap()
        B = T.guest_up(ctx, "%sB%d" % (a.tag, k), "Beto", env=ENV, city=a.city)
        if not B or not B.wait(lambda st: st.get("state") == "IN_LOBBY" or len(st.get("players_list", [])) >= 2, 60, "welcomed"):
            ctx.check(False, "guest up")
            return
        run_city(ctx, A)
        time.sleep(a.idle)
        A.ctl("start")
        r = wait_count(A, RX_RESULT, 1, 180)
        keep_lines(ctx, A, 0)
        tal.add(r == "ok", " (pair %d)" % k)
        for g in (A, B):
            if r != "ok":
                ctx.lf.write(ctx.scrub("\n----- %s sc3mp.log\n%s\n" % (g.tag, g.log())))
            g.kill()
            ctx.started.remove(g)
        time.sleep(3)
    ctx.say("RESULT reloads %d, failed %d" % (tal.i, tal.bad))
    ctx.check(tal.bad == 0, "%d of %d reloads failed" % (tal.bad, tal.i))


def t_load(ctx):
    a = ctx.a
    tal = Tally(ctx, a.n)
    k = 0
    path = os.path.join(ctx.tree, "Cities", a.city)
    while tal.i < a.n:
        k += 1
        g = T.Game(ctx, "%sL%d" % (a.tag, k), city=a.city, env=ENV)
        if not g.wait(lambda st: st.get("city"), 300, "city loaded"):
            ctx.check(False, "game %d did not load its city" % k)
            g.kill()
            return
        seen, done = 0, 0
        while done < a.per and tal.i < a.n:
            time.sleep(a.idle)
            g.ctl("load " + path)
            r = wait_count(g, RX_LOADCTL, done + 1, 120)
            seen = keep_lines(ctx, g, seen)
            if r is None:
                ctx.check(False, "no load result (process alive %s)" % g.alive())
                break
            tal.add(r == "ok", " (game %d load %d)" % (k, done + 1))
            done += 1
            if r != "ok":
                break
        g.kill()
        ctx.started.remove(g)
        time.sleep(3)
    ctx.say("RESULT loads %d, failed %d" % (tal.i, tal.bad))
    ctx.check(tal.bad == 0, "%d of %d loads failed" % (tal.bad, tal.i))


TESTS = {"inproc": t_inproc, "pair": t_pair, "load": t_load}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30361)
    ap.add_argument("--city", default="Frankfurt, Germany.sc3")
    ap.add_argument("--n", type=int, default=20, help="reloads in total")
    ap.add_argument("--per", type=int, default=10, help="reloads per game process (inproc, load)")
    ap.add_argument("--idle", type=float, default=5.0, help="seconds the city runs before each start / load")
    ap.add_argument("--run", type=float, default=3.0, help="seconds the session runs before leave (inproc)")
    ap.add_argument("--speed", type=int, default=0, help="resume + speed N before each start (0 = leave the city as it is)")
    ap.add_argument("--mods", default="all12")
    ap.add_argument("--tag", default="", help="prefix of the game tags / mods-folder copies (two loops side by side)")
    ap.add_argument("--env", action="append", default=[], help="K=V for every game (repeatable)")
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    ENV["SC3MODS_LIST"] = ALL12 if a.mods == "all12" else a.mods
    for kv in a.env:
        k, v = kv.split("=", 1)
        ENV[k] = v
    res = []
    for i, n in enumerate(a.tests, 1):
        ctx = T.Ctx(a, n)
        ctx.say("TEST %s: n %d per %d idle %.1f run %.1f mods %s env %s" % (n, a.n, a.per, a.idle, a.run, a.mods, a.env))
        try:
            TESTS[n](ctx)
        except Exception as e:
            import traceback
            ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
        ok = ctx.finish()
        res.append((n, ok))
        print("[%d/%d] %s %s" % (i, len(a.tests), n, "PASS" if ok else "FAIL"), flush=True)
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
