"""mpstyles_test.py - stylesets (round 2026-12-06): the style boxes in a multiplayer session.

  py -3.12 re/tools/sc3mp/mpstyles_test.py --tree <dev\\stylesets\\tree> --inst <dev\\stylesets\\inst> --out <verify\\stylesets\\mp> <test> [...]

tests:
  boxes     host + guest, all mods on (SC3MODS_LOCKSTEP=1). The host sets City Properties with a box set through the same
            calls the dialog's OK makes (sc3mp test line "scheme cur boxes <mask>", sc3netmod_styles_pending_mask, then
            SetCityScheme from sc3mp); the session records it with the style keys and applies it on both PCs: "props"
            reports the same boxes in both games, the APPLY lines match.
  editrefuse  in a running session, a posted Duplicate click on the host's Styles window is refused and writes nothing
  mismatch  a guest whose added styles differ (SC3NETMOD_STYLESETS=0: none loaded) is refused, and the reason names the
            style file, not only the switch.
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

MASK = os.environ.get("MPSTYLES_MASK", "D")   # NA + Asia + the first added style


def props(g):
    m = re.findall(r"TEST> props:[^\r\n]*boxes ([0-9A-F]{8})", g.log())
    return m[-1] if m else None


def t_boxes(ctx):
    """City Properties with a box set from the host: recorded with keys, the same boxes in both games"""
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    MT.run_script(ctx, {"A": a, "B": b}, [("A", 2, "scheme cur boxes %s" % MASK)], 6, 180)
    time.sleep(3)
    for g in (a, b):
        g.ctl("props")
    time.sleep(4)
    pa, pb = props(a), props(b)
    ctx.say("props A boxes %s, B boxes %s" % (pa, pb))
    want = "%08X" % int(MASK, 16)
    ctx.check(pa == want and pb == want, "both games have boxes %s (A %s, B %s)" % (want, pa, pb))
    ra = re.findall(r"CMD> City Properties style recorded[^\r\n]*", a.log())
    ctx.say("A recorded: %s" % ra)
    ctx.check(ra and "style box key(s)" in ra[-1] and not ra[-1].endswith(" -1 style box key(s)"), "the record carries the style keys")
    for t, g in (("A", a), ("B", b)):
        ap = re.findall(r"CMD> City Properties style boxes:[^\r\n]*", g.log())
        ctx.say("%s apply: %s" % (t, ap))
        ctx.check(ap and "mask %s" % want in ap[-1] and "not installed" not in ap[-1], "%s applied the boxes from the keys" % t)


def t_mismatch(ctx):
    """a guest without the host's added style is refused, the reason names the style file"""
    a = T.host_up(ctx, env=MT.ENV, city=MT.CITY)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    env = dict(MT.ENV)
    env["SC3NETMOD_STYLESETS"] = "0"
    b = T.guest_up(ctx, "B", "SinEstilo", env=env, city=MT.CITY)
    st = b and b.wait(lambda st: st.get("state") == "ERROR", 60, "refused")
    err = (st or {}).get("error_en", "")
    ctx.say("B refused: %s" % err)
    ctx.say("B's window (game language): %s" % (st or {}).get("error"))
    ctx.check(st and "building style" in err and ".ini" in err, "B refused, the reason names the building style")
    ctx.check(a.wait_log(r"MISMATCH> yhost\t[^\r\n]+", 5, "host log"), "host logged the missing style")


def t_editrefuse(ctx):
    """in a running session the Styles window refuses edits (Duplicate posted on the host's window)"""
    import subprocess
    a, b = MT.session_up(ctx)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    open(os.path.join(a.inst, "styles_open.req"), "w").write("x")
    ctx.check(wait_file_log(a, "sc3resize.log", r"STYLES> window shown", 20), "A: Styles window open in the session")
    env = dict(os.environ)
    env["SC3_PID"] = str(a.pid)
    io = os.path.join(HERE, "..", "sc3io_cli.py")
    for verb in ("move", "click"):
        subprocess.run([sys.executable, io, verb, "532", "270"], env=env, capture_output=True)   # Duplicar
    ctx.check(wait_file_log(a, "sc3resize.log", r"STYLES> edit refused: multiplayer session running", 10), "A: Duplicate refused")
    made = [f for f in os.listdir(os.path.join(ctx.tree, "mods", "styles")) if f.startswith("mine_")]
    ctx.check(not made, "no style file written (%s)" % made)


def wait_file_log(g, leaf, rx, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        try:
            m = re.search(rx, open(os.path.join(g.inst, leaf), encoding="latin-1").read())
        except OSError:
            m = None
        if m:
            g.ctx.say("%s: %s" % (g.tag, m.group(0)))
            return m
        time.sleep(0.5)
    g.ctx.say("%s: TIMEOUT waiting for %s in %s" % (g.tag, rx, leaf))
    return None


TESTS = {"boxes": t_boxes, "mismatch": t_mismatch, "editrefuse": t_editrefuse}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30322)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    MT.ENV["SC3RESIZE_CIVDLG"] = "0"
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
