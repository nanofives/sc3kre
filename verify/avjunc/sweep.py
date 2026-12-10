#!/usr/bin/env python3
r"""avjunc copy of verify/orthfix/sweep.py (out = $SWEEP_OUT or verify/avjunc/sweep_run, log = dev/avjunc/inst).
xsect sweep (2026-11-14): build every junction case of the matrix on the flat sandbox, one 18x18 slot per case.

Game-thread calls only (nb_drive.Session: manager vt+0xf0 build, the call the Road/Rail/Highway tools make).
SC3_PID = the game (running, not paused). Run from MAIN.

  py -3.12 verify/xsect/sweep.py plan                 list cases + slots
  py -3.12 verify/xsect/sweep.py build [ID ...]       build cases (all when no id), write cases/<id>.json
  py -3.12 verify/xsect/sweep.py shots [ID ...]       close-up (zoom 4) + case view (zoom 3) per case
  py -3.12 verify/xsect/sweep.py rows                 overview shots of every slot row (zoom 1, 2 per row)
  py -3.12 verify/xsect/sweep.py rot ID ROT           one rotated close-up
  py -3.12 verify/orthfix/sweep.py final [ID ...]     orthfix: re-read every slot after the sweep -> final_cells.json

Kinds: R road, A avenue (2 roads side by side), B boulevard (3), DR diagonal road, DA diagonal avenue (2 joined
stairs), DB diagonal boulevard (3 joined stairs). Orthogonal kinds run along x for the first kind, along z for the
second; diagonals run +x+z (axis 0) for the first, -x+z (axis 1) for the second.
"""
import json
import os
import subprocess
import sys
import time

MAIN = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(MAIN, "re", "tools"))
sys.path.insert(0, os.path.join(MAIN, "re", "tools", "netmod"))
import nb_drive  # noqa: E402

OUT = os.environ.get("SWEEP_OUT") or os.path.join(MAIN, "verify", "avjunc", "sweep_run")
LOG = os.path.join(MAIN, "dev", "avjunc", "inst", "sc3netmod.log")
PY = sys.executable
RB = os.path.join(MAIN, "re", "tools", "netmod", "rb_lab.py")

LANES = {"R": [0], "A": [0, 1], "B": [-1, 0, 1], "DR": [0], "DA": [0, 1], "DB": [0, 1, 2]}
ORTH = {"R", "A", "B"}
ARM = int(os.environ.get("SWEEP_ARM", "6"))   # orthfix: longer arms for one-off checks (slot is 18 wide)
SLOT = 18
SKIP = set()        # grid starts 6 cells in from the map edge


# ------------------------------------------------------------------ geometry
def orth(kind, along, c, a, b):
    """drags of an orthogonal kind: along 'x' at row cz (lanes in +z) or along 'z' at column cx (lanes in +x)"""
    cx, cz = c
    out = []
    for o in LANES[kind]:
        if along == "x":
            out.append([(x, cz + o) for x in range(cx + a, cx + b + 1)])
        else:
            out.append([(cx + o, z) for z in range(cz + a, cz + b + 1)])
    return out


def stair_rows(x, z, k0, k1, s):
    """one diagonal road drag (avdb_lab.stair) covering rows k0..k1 from (x, z) as row 0"""
    cells = []
    for k in range(k0, k1 + 1):
        cells.append((x + s * k, z + k))
        cells.append((x + s * (k + 1), z + k))
    return cells


def diag(kind, axis, c, k0, k1, lanes=None):
    cx, cz = c
    s = -1 if axis else 1
    return [stair_rows(cx + s * d, cz, k0, k1, s) for d in (lanes if lanes is not None else LANES[kind])]


def arm(kind, slot_dir, c, a, b):
    """slot_dir 0 = first kind (x / axis 0), 1 = second kind (z / axis 1)"""
    if kind in ORTH:
        return orth(kind, "xz"[slot_dir], c, a, b)
    return diag(kind, slot_dir, c, a, b)


def lo_hi(kind):
    """lane extent of a kind, as an offset range perpendicular to its run (for joining arms onto a band)"""
    L = LANES[kind]
    return min(L), max(L)


# ------------------------------------------------------------------ the matrix
KINDS = ["R", "A", "B", "DA", "DB"]


def pair_cases():
    cases = []
    for i, k1 in enumerate(KINDS):
        for k2 in KINDS[i:]:
            shapes = ["cross", "T1", "L"] if k1 == k2 else ["cross", "T1", "T2", "L"]
            for sh in shapes:
                cases.append({"kinds": [k1, k2], "shape": sh, "group": "pairs_" + ("orth" if k1 in ORTH and k2 in ORTH
                              else "diag" if k1 not in ORTH and k2 not in ORTH else "mixed")})
    return cases


def drags_for(case, c):
    """list of (net, cells) for a case centred on c; first kind first"""
    sh = case["shape"]
    out = []
    if "kinds" in case:
        k1, k2 = case["kinds"]
        # orth x diag: the orth kind runs along x (dir 0), the diagonal is axis 0 (+x+z) -> different directions anyway.
        # diag x diag: first axis 0, second axis 1. orth x orth: first along x, second along z.
        d1, d2 = 0, 1
        if k1 in ORTH and k2 not in ORTH:
            d2 = 0
        if k1 not in ORTH and k2 in ORTH:
            d1, d2 = 0, 0       # orth kind along x, diag axis 0
        l1, h1 = lo_hi(k1)
        l2, h2 = lo_hi(k2)
        F = (-ARM, ARM)
        if sh == "cross":
            A1, A2 = F, F
        elif sh == "T1":        # first kind through, second kind stem on the + side, starting on the first band
            A1, A2 = F, (l1, ARM)
        elif sh == "T2":
            A1, A2 = (l2, ARM), F
        else:                   # L: first kind from - to the second band, second from the first band to +
            A1, A2 = (-ARM, h2), (l1, ARM)
        out += [(1, d) for d in arm(k1, d1, c, *A1)]
        out += [(1, d) for d in arm(k2, d2, c, *A2)]
        return out
    k = case["kind"]
    if sh == "end":
        return [(1, d) for d in arm(k, 0, c, -ARM, ARM)]
    if sh == "merge":
        full, part = case["full"], case["part"]
        if k in ORTH:
            return [(1, d) for o in full for d in [[(x, c[1] + o) for x in range(c[0] - ARM, c[0] + ARM + 1)]]] + \
                   [(1, d) for o in part for d in [[(x, c[1] + o) for x in range(c[0] - ARM, c[0] + 1)]]]
        return [(1, d) for d in diag(k, 0, c, -ARM, ARM, full)] + [(1, d) for d in diag(k, 0, c, -ARM, 0, part)]
    if sh in ("xrail", "xhwy"):
        net = 2 if sh == "xrail" else 4
        line = [(x, c[1]) for x in range(c[0] - ARM - 2, c[0] + ARM + 3)]
        if net == 4:            # the highway tool's two lanes on an x run: (x, z) then (x, z - 1)
            line = [q for x, z in line for q in ((x, z), (x, z - 1))]
        first = [(net, line)]
        if k in ORTH:
            return first + [(1, d) for d in orth(k, "z", c, -ARM, ARM)]
        return first + [(1, d) for d in diag(k, 0, c, -ARM, ARM)]
    raise SystemExit("unknown case %r" % case)


def extra_cases():
    cs = []
    for k in ["R", "A", "B", "DA", "DB"]:
        cs.append({"kind": k, "shape": "end", "group": "ends"})
    cs.append({"kind": "B", "shape": "merge", "full": [0, 1], "part": [-1], "label": "BtoA", "group": "merges"})
    cs.append({"kind": "A", "shape": "merge", "full": [0], "part": [1], "label": "AtoR", "group": "merges"})
    cs.append({"kind": "A", "shape": "merge", "full": [-1, 0, 1, 2], "part": [], "label": "AplusA", "group": "merges"})
    cs.append({"kind": "DB", "shape": "merge", "full": [0, 1], "part": [2], "label": "DBtoDA", "group": "merges"})
    cs.append({"kind": "DA", "shape": "merge", "full": [0], "part": [1], "label": "DAtoDR", "group": "merges"})
    for k in ["A", "B", "DA", "DB"]:
        cs.append({"kind": k, "shape": "xrail", "group": "rail_hwy"})
    for k in ["A", "B", "DA", "DB"]:
        cs.append({"kind": k, "shape": "xhwy", "group": "rail_hwy"})
    # stock baselines added after the first pass: a plain diagonal road over rail / highway (is the cut stock?)
    cs.append({"kind": "DR", "shape": "xrail", "group": "rail_hwy"})
    cs.append({"kind": "DR", "shape": "xhwy", "group": "rail_hwy"})
    cs.append({"kind": "R", "shape": "xrail", "group": "rail_hwy"})
    cs.append({"kind": "R", "shape": "xhwy", "group": "rail_hwy"})
    return cs


def all_cases():
    cs = pair_cases() + extra_cases()
    slots = [(c, r) for r in range(10) for c in range(10) if (c, r) not in SKIP]
    for n, (case, (sc, sr)) in enumerate(zip(cs, slots), 1):
        case["id"] = "%02d" % n
        case["slot"] = [sc, sr]
        case["c"] = [6 + sc * SLOT + 9, 6 + sr * SLOT + 9]
        if "kinds" in case:
            case["name"] = "%s_%sx%s_%s" % (case["id"], case["kinds"][0], case["kinds"][1], case["shape"])
        elif case["shape"] == "merge":
            case["name"] = "%s_%s_merge" % (case["id"], case["label"])
        elif case["shape"] == "end":
            case["name"] = "%s_%s_end" % (case["id"], case["kind"])
        else:
            case["name"] = "%s_%sx%s_cross" % (case["id"], case["kind"], "rail" if case["shape"] == "xrail" else "hwy")
        # close-up target: the junction, or the end / the narrowing point
        cx, cz = case["c"]
        if case["shape"] == "end":
            case["focus"] = [cx + ARM, cz + ARM] if case["kind"] in ("DA", "DB") else [cx + ARM, cz]
        else:
            case["focus"] = [cx, cz]
    return cs


# ------------------------------------------------------------------ build + read back
NOISE = ("overlay:", "rampfirst:", "avflow:", "lanedensity:")


def log_tail(off):
    with open(LOG, "rb") as f:
        f.seek(off)
        data = f.read().decode("latin-1", "replace")
    return [l for l in data.splitlines() if l.strip() and not any(n in l for n in NOISE)]


def log_size():
    return os.path.getsize(LOG)


def snap(s, c, half=9):
    cx, cz = c
    cells = {}
    for z in range(cz - half, cz + half):
        r = s.job({"kind": "cells", "x0": cx - half, "y0": z, "x1": cx + half - 1, "y1": z})
        for q in r.get("cells", []):
            if "piece" in q:
                cells["%d,%d" % (q["x"], q["y"])] = [q["piece"], q["state"]]
    return cells


def grid_text(cells, c, half=9):
    cx, cz = c
    rows = ["      " + " ".join("%7d" % x for x in range(cx - half, cx + half))]
    for z in range(cz - half, cz + half):
        row = []
        for x in range(cx - half, cx + half):
            v = cells.get("%d,%d" % (x, z))
            row.append("%5d.%d" % (v[0], v[1]) if v else "      .")
        rows.append("%5d " % z + " ".join(row))
    return "\n".join(rows)


def build_case(s, case):
    os.makedirs(os.path.join(OUT, "cases"), exist_ok=True)
    c = case["c"]
    off = log_size()
    res = []
    for net, cells in drags_for(case, c):
        cost = (300 if net == 4 else 10) * len(cells)
        try:
            r = s.job(timeout=90, j={"kind": "build", "net": net, "cost": cost, "cells": [[x, z, 0] for x, z in cells]})
        except SystemExit as e:
            # the build ran in the game but no reply came back (case 45, 2026-11-14): new session, carry on
            print("    no reply for drag %s..%s: %s" % (cells[0], cells[-1], e), flush=True)
            try:
                s.close()
            except Exception:
                pass
            s = nb_drive.Session()
            s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})
            r = {"ret": None, "error": "no reply in 90 s"}
        res.append({"net": net, "n": len(cells), "from": cells[0], "to": cells[-1], "ret": r.get("ret"),
                    "err": r.get("error")})
        time.sleep(0.6)
    time.sleep(1.5)
    lines = log_tail(off)
    cells = snap(s, c)
    rec = dict(case, drags=res, log=lines, cells=cells)
    case["_s"] = s
    rec.pop("_s", None)
    json.dump(rec, open(os.path.join(OUT, "cases", case["id"] + ".json"), "w"), indent=1)
    open(os.path.join(OUT, "cases", case["id"] + "_grid.txt"), "w").write(grid_text(cells, c) + "\n\n" + "\n".join(lines) + "\n")
    print("[%s] %s drags=%s log=%d cells=%d" % (case["id"], case["name"], [d["ret"] for d in res], len(lines), len(cells)),
          flush=True)
    return rec


def cam(x, z, zoom, rot=0):
    r = subprocess.run([PY, RB, "cam", "%d,%d" % (x, z), str(zoom), str(rot)], capture_output=True, text=True,
                       env=dict(os.environ, SC3_LAB_DIR=OUT))
    return r.stdout.strip() + r.stderr.strip()[-300:]


def shot(path):
    subprocess.run([PY, RB, "shot", path], capture_output=True, text=True, env=dict(os.environ, SC3_LAB_DIR=OUT))


def pick(cs, ids):
    return [c for c in cs if not ids or c["id"] in ids or c["name"] in ids]


def main(argv):
    cs = all_cases()
    cmd = argv[1] if len(argv) > 1 else "plan"
    ids = argv[2:]
    raw = os.path.join(OUT, "raw")
    os.makedirs(raw, exist_ok=True)
    if cmd == "plan":
        for c in cs:
            print(c["id"], c["name"], c["group"], "slot", c["slot"], "centre", c["c"], "drags", len(drags_for(c, c["c"])))
        print(len(cs), "cases")
    elif cmd == "build":
        todo = pick(cs, ids)
        s = nb_drive.Session()
        s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})
        for n, c in enumerate(todo, 1):
            build_case(s, c)
            s = c.pop("_s", s)
            print("[%d/%d] %s BUILT" % (n, len(todo), c["name"]), flush=True)
        s.close()
    elif cmd == "shots":
        todo = pick(cs, ids)
        for n, c in enumerate(todo, 1):
            fx, fz = c["focus"]
            st4 = cam(fx, fz, 4)
            shot(os.path.join(raw, c["name"] + "_z4.png"))
            st3 = cam(c["c"][0], c["c"][1], 3)
            shot(os.path.join(raw, c["name"] + "_z3.png"))
            print("[%d/%d] %s SHOT  %s | %s" % (n, len(todo), c["name"], st4[:60], st3[:60]), flush=True)
    elif cmd == "final":            # orthfix: re-read every case's slot after the whole sweep -> final_cells.json
        s = nb_drive.Session()
        out = {}
        for n, c in enumerate(pick(cs, ids), 1):
            out[c["id"]] = {"final": snap(s, c["c"])}
            print("[%d/%d] %s READ" % (n, len(cs), c["name"]), flush=True)
        s.close()
        json.dump(out, open(os.path.join(OUT, "final_cells.json"), "w"), indent=0)
    elif cmd == "rows":
        for r in range(10):
            for half, cx in (("a", 45), ("b", 135)):
                cam(cx, 6 + r * SLOT + 9, 1)
                shot(os.path.join(raw, "row%d%s_z1.png" % (r, half)))
                print("[row %d%s] SHOT" % (r, half), flush=True)
    elif cmd == "rot":
        c = pick(cs, [ids[0]])[0]
        rot = int(ids[1])
        fx, fz = c["focus"]
        print(cam(fx, fz, 4, rot))
        shot(os.path.join(raw, "%s_z4_r%d.png" % (c["name"], rot)))
        print(cam(c["c"][0], c["c"][1], 3, rot))
        shot(os.path.join(raw, "%s_z3_r%d.png" % (c["name"], rot)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
