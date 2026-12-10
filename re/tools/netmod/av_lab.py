#!/usr/bin/env python3
r"""av_lab.py - avenue / boulevard rows under bridge decks: lab helpers (stream avunder, round 2026-12-10 follow-up).

SC3_PID = your game (sc3dev run). No cursor, no focus: game calls run on the game thread through ub_lab.py's Lab (nb_drive's
DispatchMessageA job hook, Frida exceptions 'propagate' on game actions). The rows that cross the bridge are dragged with
the real Road panel (posted messages: verify/avunder/work/avdrag.sh, bridgeends2's method), so the panel's row plan
(sc3_force_span_rows) and the row count (AVUNDER's drop choice) are exercised.

  py -3.12 av_lab.py bridge X0,Z0 AXIS LEN [--profile level|valley|up1|up2] [--net road|rail] [--rows N] [--funds N]
                         [--base L] [--terrain-only]   (L default 86; Roadless Paradise's land is 82: the Road panel
                         drags map pixels with the save's heights, so a block for them uses --base 82)
        terrain of the block as ub_lab (L = 86, the lab city's own height), then a forced bridge (Force bridge mode 2,
        manager slot +0xf0, the cost question answered Yes) from X0,Z0 along AXIS (x|z) over LEN cells (rows: parallel
        lines, the batch path; the panel is the reference for avenue bridges)
  py -3.12 av_lab.py cross X0,Z0 AXIS LEN ROWS [--net road|rail] [--force]
        the Road panel's own sequence for an Avenue (ROWS 2) / Boulevard (3) drag without forcing (sc3resize
        rdm_build94): sc3_force_bridge_batch(1), sc3_force_span_rows (the row plan), one slot +0xf0 build per row
        (rows at +1 across the axis), sc3_force_bridge_batch(0). Prints the plan answer, each row's return, the cells.
        --force: Force bridge on (mode 2) and sc3_force_span_batch around the rows too (a one-piece avenue / boulevard
        bridge, as the panel builds it)
  py -3.12 av_lab.py cells X0,Z0,X1,Z1 [--json OUT]           piece.state grid (z rows, x columns)
  py -3.12 av_lab.py funds [N]                                 top the funds up to N (default 250000)
  py -3.12 av_lab.py sheet OUT.jpg X,Z [--zoom 3]              4 views (rotations 0..3) around X,Z, one JPEG ~1400 px
        (the game must run with SC3RESIZE_FRAMEDUMP=<prefix>; the BMP dumps are deleted)
"""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import ub_lab  # noqa: E402

# the panel also calls sc3_force_span_batch (forcetunnel's export) around a multi-row drag (sc3resize rdm_build94: bf(1)
# before bb(1)); ub_lab's batch path calls sc3_force_bridge_batch only (underbridge3 RESULTS 5.1: row 2 then never reached
# fb_prepare)
ub_lab.EXTRA += r"""
function spanbatch(j) {
  new NativeFunction(nmod().getExportByName('sc3_force_span_batch'), 'void', ['int'], {exceptions: 'propagate'})(j.b);
  return {ok: 1};
}
"""
ub_lab.DISPATCH += "\n  if (j.kind === 'spanbatch') return spanbatch(j);"


def pt(s):
    return tuple(int(v) for v in s.split(","))


def opt(a, k, d=None):
    return a[a.index(k) + 1] if k in a else d


def cmd_bridge(a):
    x0, z0 = pt(a[2])
    axis, n = a[3], int(a[4])
    prof = opt(a, "--profile", "level")
    net = 1 if opt(a, "--net", "road") == "road" else 2
    rows = int(opt(a, "--rows", "1"))
    lab = ub_lab.Lab()
    try:
        lab.job({"kind": "funds", "top": int(opt(a, "--funds", "250000"))})
        # ub_lab's terrain() takes a case: block (a, b) with the line at b + 5 (x) / a + 5 (z)
        blk = [x0, z0 - 5] if axis == "x" else [x0 - 5, z0]
        c = {"block": blk, "len": n, "profile": prof, "axis": axis, "rows": rows}
        lab.job({"kind": "setv", "v": [list(v) for v in ub_lab.terrain(c, int(opt(a, "--base", str(ub_lab.BASE_L))))]},
                timeout=120)
        if "--terrain-only" in a:
            print("terrain set")
            return
        lines = ub_lab.bridge_cells(c)
        lab.job({"kind": "mode", "m": 2})
        out = []
        if rows > 1:                         # the panel's sequence (sc3resize rdm_build94)
            lab.job({"kind": "spanbatch", "b": 1})
            lab.job({"kind": "batch", "b": 1})
            print("rows plan %s" % lab.job({"kind": "rows", "net": net, "rows": [[list(p) for p in ln] for ln in lines]}))
        for ln in lines:
            r = lab.job({"kind": "build", "net": net, "cost": ub_lab.BRIDGE_COST, "slot": True,
                         "cells": [[x, z, 0] for x, z in ln]}, timeout=300)
            out.append(r.get("ret"))
        if rows > 1:
            lab.job({"kind": "batch", "b": 0})
            lab.job({"kind": "spanbatch", "b": 0})
        lab.job({"kind": "mode", "m": 0})
        cells = ub_lab.read_cells(lab, [p for ln in lines for p in ln])
        print("bridge ret %s" % out)
        for q in cells:
            print("  (%d,%d) %s.%s alt %s" % (q["x"], q["z"], q.get("id"), q.get("st"), q.get("alt")))
    finally:
        lab.job({"kind": "mode", "m": 0})
        lab.close()


def cmd_cross(a):
    x0, z0 = pt(a[2])
    axis, n, rows = a[3], int(a[4]), int(a[5])
    net = 1 if opt(a, "--net", "road") == "road" else 2
    lines = []
    for r in range(rows):
        lines.append([(x0 + r, z0 + k) for k in range(n)] if axis == "z" else [(x0 + k, z0 + r) for k in range(n)])
    lab = ub_lab.Lab()
    try:
        force = "--force" in a
        lab.job({"kind": "funds", "top": 250000})
        lab.job({"kind": "mode", "m": 2 if force else 0})
        lab.job({"kind": "spanbatch", "b": 1})
        lab.job({"kind": "batch", "b": 1})
        plan = lab.job({"kind": "rows", "net": net, "rows": [[list(p) for p in ln] for ln in lines]})
        rets = []
        if plan.get("r"):
            for ln in lines:
                r = lab.job({"kind": "build", "net": net, "cost": ub_lab.BRIDGE_COST if force else 10 * n, "slot": True,
                             "cells": [[x, z, 0] for x, z in ln]}, timeout=300)
                rets.append(r.get("ret"))
        lab.job({"kind": "batch", "b": 0})
        lab.job({"kind": "spanbatch", "b": 0})
        lab.job({"kind": "mode", "m": 0})
        print("plan %s, rows built %s, asked %s" % (plan.get("r"), rets, lab.job({"kind": "asked"})["asked"]))
    finally:
        lab.close()


def cmd_cells(a):
    x0, z0, x1, z1 = pt(a[2])
    lab = ub_lab.Lab()
    try:
        pts = [(x, z) for z in range(z0, z1 + 1) for x in range(x0, x1 + 1)]
        got = {}
        for k in range(0, len(pts), 400):
            for q in ub_lab.read_cells(lab, pts[k:k + 400]):
                got[(q["x"], q["z"])] = q
    finally:
        lab.close()
    print("      " + "".join("%11d" % x for x in range(x0, x1 + 1)))
    for z in range(z0, z1 + 1):
        row = []
        for x in range(x0, x1 + 1):
            q = got.get((x, z), {})
            row.append("%11s" % ("%s.%s" % (q.get("id"), q.get("st")) if q.get("id") not in (None, -1, 0) else "."))
        print("%5d " % z + "".join(row))
    if "--json" in a:
        json.dump({"%d,%d" % k: [v.get("id"), v.get("st"), v.get("alt")] for k, v in got.items()},
                  open(opt(a, "--json"), "w"), indent=0, sort_keys=True)


def cmd_funds(a):
    lab = ub_lab.Lab()
    try:
        print(lab.job({"kind": "funds", "top": int(a[2]) if len(a) > 2 else 250000}))
    finally:
        lab.close()


def cmd_sheet(a):
    import rb_lab
    from PIL import Image
    out = a[2]
    x, z = pt(a[3])
    zoom = int(opt(a, "--zoom", "3"))
    pre = os.environ.get("SC3RESIZE_FRAMEDUMP")
    if not pre:
        raise SystemExit("set SC3RESIZE_FRAMEDUMP (the prefix the game runs with)")
    ims = []
    for r in range(4):
        rb_lab.cam(x, z, zoom, r)
        if r == 0:                                        # the first move can land before the camera settles
            time.sleep(0.8)
            rb_lab.cam(x, z, zoom, r)
        time.sleep(1.2)
        tag = "avlab_r%d" % r
        bmp = pre + tag + ".bmp"
        if os.path.exists(bmp):
            os.remove(bmp)
        open(pre + "req", "w").write(tag + "\n")
        for _ in range(150):
            if os.path.exists(bmp) and not os.path.exists(pre + "req"):
                break
            time.sleep(0.1)
        time.sleep(0.3)
        im = Image.open(bmp).convert("RGB")
        im.load()
        os.remove(bmp)
        w, h = im.size                                    # the city view: crop the HUD strip at the bottom
        ims.append(im.crop((0, 0, w, int(h * 0.86))))
    w, h = ims[0].size
    sh = Image.new("RGB", (2 * w + 4, 2 * h + 4), (0, 0, 0))
    for r, im in enumerate(ims):
        sh.paste(im, ((r % 2) * (w + 4), (r // 2) * (h + 4)))
    sh.thumbnail((1400, 1400))
    sh.save(out, quality=88)
    rb_lab.cam(x, z, zoom, 0)
    print("sheet", out)


def main(a):
    if len(a) < 2 or a[1] not in ("bridge", "cross", "cells", "funds", "sheet"):
        print(__doc__)
        return 2
    if not os.environ.get("SC3_PID", "").strip().isdigit():
        raise SystemExit("set SC3_PID")
    {"bridge": cmd_bridge, "cross": cmd_cross, "cells": cmd_cells, "funds": cmd_funds, "sheet": cmd_sheet}[a[1]](a)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
