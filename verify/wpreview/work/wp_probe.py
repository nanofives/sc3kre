r"""wp_probe.py - stream wpreview: the held Road tool's drag compute through the path vtable slot (roadmenu + FBWATER
wrappers run), for a list of drags; prints per row the red cells and the roadmenu / FBWATER log lines it produced.
  py wp_probe.py scan X0,Z0 X1,Z1 [X0,Z0 X1,Z1 ...]
  py wp_probe.py fmode N          (0 none, 1 tunnel, 2 bridge)
SC3_PID = the game. Needs the Road tool held (lb_probe.py tool 1)."""
import json, os, sys, time
M = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.join(M, "re", "tools", "netmod"))
sys.path.insert(0, os.path.join(M, "re", "tools"))
import lb_probe, ft_r2, nb_drive, sc3io  # noqa
LOGS = [os.path.join(M, "dev", "wpreview", "inst", n) for n in ("sc3resize.log", "sc3netmod.log")]

def logpos():
    return [os.path.getsize(f) if os.path.exists(f) else 0 for f in LOGS]

def lognew(pos):
    out = []
    for f, p in zip(LOGS, pos):
        with open(f, "rb") as h:
            h.seek(p); out += [l.decode("latin-1").rstrip() for l in h.read().splitlines()]
    return [l for l in out if "ROADMENU>" in l or "forcebridge water" in l or "WPREVIEW>" in l]

def main(a):
    ft_r2.js = lb_probe.js.__globals__["_R2JS"] and (lambda: lb_probe.js())
    lb_probe.ft_r2.js = lb_probe._R2JS
    nb_drive.JS = lb_probe.js()
    s = nb_drive.Session(); h = sc3io.game_hwnd()
    try:
        if a[1] == "fmode":
            print(s.job({"kind": "mode", "mode": int(a[2])})); return
        for px in ((350, 270), (356, 274)):
            sc3io._post(h, 0x200, 0, sc3io._lp(*px)); time.sleep(0.3)
        pairs = a[2:]
        for i in range(0, len(pairs), 2):
            p, q = nb_drive.xy(pairs[i]), nb_drive.xy(pairs[i + 1])
            pos = logpos()
            r = s.job({"kind": "lbcompute", "x0": p[0], "z0": p[1], "x1": q[0], "z1": q[1], "slot": True})
            time.sleep(0.3)
            rows = {}
            for x, z, k in r["points"]:
                key = z if p[1] == q[1] else x
                d = rows.setdefault(key, [0, []]); d[0] += 1
                if k != 0x23: d[1].append(x if p[1] == q[1] else z)
            desc = "  ".join("%s=%d:%s" % (k, v[0], ("red " + ",".join(map(str, v[1]))) if v[1] else "ok") for k, v in sorted(rows.items()))
            print("%s->%s ret %d | %s" % (pairs[i], pairs[i + 1], r["ret"], desc))
            for l in lognew(pos): print("     " + l.split("] ", 1)[-1][:260])
    finally:
        s.close()

if __name__ == "__main__":
    main(sys.argv)
