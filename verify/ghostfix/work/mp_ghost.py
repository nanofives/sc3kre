"""mp_ghost.py - GHOSTPLACE in a two-game session (stream ghostplace, 2026-12-05; ghostfix: the style key is now the key
left of 1, scan code 0x29, posted by keys.py; Farmsville open ground).

Two games on one PC (mptest.py Game / Ctx, mpfeedback_test.py session_up and shot), windowed, posted input only. On A:
the Police button (the city view's DefOnHotKey 0x18 through lab.py, the button's own GetCommand: no look window), a
posted move over open ground (the ghost), the style key (scan 0x29, the next look) and TAB (a quarter turn), pictures, then a posted click that
places it. Then both games run on; the occupant on A and B must have the same key and rotation, the boundary hashes must
be equal and the host must have seen no mismatch. mpfeedback's pending placeholder is read with the "pend" line.

  py -3.12 verify/ghostplace/work/mp_ghost.py --tree <dev\\ghostplace\\tree> --inst <dev\\ghostplace\\inst> --out verify/ghostplace

Prints "[1/1] session_ghost PASS|FAIL". Pictures: <out>/owner_shots/fd_session_ghost_*.png (BMPs deleted).
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
WT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(WT, "re", "tools", "sc3mp"))
import mptest as T  # noqa: E402
import mpturn_test as MT  # noqa: E402
import mpfeedback_test as FB  # noqa: E402

CITY = "Farmsville.sc3"
TOP = (123, 158)     # open ground in Farmsville (mpfeedback FB_ZONE: no occupant, zone 0)
CAM = (124, 159, 3, 0)


def lab(pid, *args, timeout=120):
    e = dict(os.environ, LAB_PID=str(pid))
    r = subprocess.run([sys.executable, os.path.join(HERE, "lab.py")] + [str(x) for x in args], env=e,
                       capture_output=True, text=True, timeout=timeout)
    return (r.stdout or "") + (r.stderr or "")


def occ_at(pid, x, z):
    out = lab(pid, "occ", x, z, x, z)
    try:
        o = json.loads(out.strip().splitlines()[-1])[0]["occ"]
        return (o[0]["key"], o[0]["rot"]) if o else None
    except (ValueError, IndexError, KeyError):
        return None


def t_session_ghost(ctx):
    """a session: A shows the ghost, switches the look with the style key (scan 0x29) and the rotation with TAB, places it; B gets the same
    building (key and rotation); hashes equal"""
    a, b = FB.session_up(ctx, {}, pictures=True, city=CITY)
    if not (a and b) or a.status().get("state") != "RUNNING":
        return
    games = {"A": a, "B": b}
    FB.wait_day(ctx, games, 2, 300)
    ctx.say("A camera: " + lab(a.pid, "cam", *CAM).strip()[-80:])
    mark = len(a.log())
    ctx.say("A police button: " + lab(a.pid, "hotkey", "0x18").strip()[-80:])
    h = lab(a.pid, "hover", *TOP)
    ctx.say("A hover: " + h.strip().replace("\n", " | "))
    m = re.findall(r"at \((-?\d+),(-?\d+)\): tool previews \((\d+),(\d+)\)", h)
    if not ctx.check(m and (int(m[-1][2]), int(m[-1][3])) == TOP, "A's tool previews the top cell %s" % (TOP,)):
        return
    cx, cy = int(m[-1][0]), int(m[-1][1])
    FB.shot(ctx, a, "A1_ghost")
    subprocess.run([sys.executable, os.path.join(HERE, "keys.py"), "DC", "29"], env=dict(os.environ, LAB_PID=str(a.pid)))   # the style key
    time.sleep(0.5)
    lab(a.pid, "hover", *TOP)
    lab(a.pid, "key", "0x09")
    time.sleep(0.5)
    lab(a.pid, "hover", *TOP)
    FB.shot(ctx, a, "A2_q_tab")
    FB.shot(ctx, b, "B2_nothing")
    t = lab(a.pid, "tool")
    ctx.say("A tool before the click: " + t.strip()[-260:])
    km = re.search(r'"key": \["0x207edc0e", "(0x[0-9a-f]+)", "(0x[0-9a-f]+)"\]', t)
    if not ctx.check(km, "A's tool has a key"):
        return
    want = ["0x207edc0e", km.group(1), km.group(2)]
    lab(a.pid, "click", cx, cy)
    time.sleep(1.0)
    a.ctl("pend")
    pm = FB.wait_new(a, r"FB> (\d+) pending, \$(-?\d+) pending[^\r\n]*", mark, 10, "pending report")
    ctx.say("A pending right after the click: %s" % (pm.group(0) if pm else None))
    al = FB.log_after(a, mark)
    ctx.say("A lines since the button:\n" + "\n".join(re.findall(r"(?:CMD>|FB>|APPLY)[^\r\n]*", al)[:12]))
    FB.shot(ctx, a, "A3_placed_pending")
    d = MT.tday(a.status())
    FB.wait_day(ctx, games, d + 6, 300)
    lab(a.pid, "key", "0x1b")                       # Esc: the tool and its ghost go
    lab(b.pid, "cam", *CAM)                         # B's camera on the same spot (view only)
    time.sleep(1.0)
    FB.shot(ctx, a, "A4_applied")
    FB.shot(ctx, b, "B4_applied")
    oa, ob = occ_at(a.pid, *TOP), occ_at(b.pid, *TOP)
    ctx.say("occupant at %s: A %s, B %s" % (TOP, oa, ob))
    ctx.check(oa and oa[0] == want, "A built the look the ghost showed (%s)" % (want,))
    ctx.check(oa and ob and oa == ob, "B has the same building: key and rotation (%s / %s)" % (oa, ob))
    ctx.check(oa and oa[1] == 1, "rotation 1 (one TAB) on A (%s)" % (oa,))
    MT.final_checks(ctx, a, b, d + 6, "session_ghost")
    gl = re.findall(rb"GHOSTPLACE> [^\r\n]*", open(os.path.join(a.inst, "sc3resize.log"), "rb").read())
    ctx.say("A GHOSTPLACE lines:\n" + "\n".join(x.decode("latin-1") for x in gl[-8:]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30310)
    a = ap.parse_args()
    ctx = T.Ctx(a, "session_ghost")
    ctx.say("TEST session_ghost: %s" % t_session_ghost.__doc__)
    try:
        t_session_ghost(ctx)
    except Exception as e:
        ctx.check(False, "harness error: %r" % e)
    ok = ctx.finish()
    print("[1/1] session_ghost %s" % ("PASS" if ok else "FAIL"), flush=True)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
