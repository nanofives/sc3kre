#!/usr/bin/env python3
r"""twt_drive.py - test driver for the TWT block (stream avtunnel, round 2026-12-10). SC3_PID = your game.

  py twt_drive.py rows X0,Z0 X1,Z1 N OX,OZ [MODE]
        N side-by-side road rows, row k = the run shifted by k*(OX,OZ), each one manager vt+0xf0 commit inside
        sc3_force_span_batch(1) / (0) (what roadmenu's Avenue / Boulevard row loop does), with Force tunnel set to MODE
        (default 1) before EVERY row: the Roads panel unticks it after each forced build (roadpanel2), so ft_r2.py
        `rows` only forces row 1. MODE 0 = stock rows (the stock tunnel rule decides).
  py twt_drive.py portals X0,Z0 X1,Z1
        every road tunnel portal (63 / 64 and the TWT looks 33900..33905) in the box: id, state
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import ft_r2  # noqa: E402
import nb_drive  # noqa: E402

PORTALS = {63, 64} | set(range(33900, 33910))   # avtunnel2: +33906..33909


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2
    r2 = ft_r2.R2()
    a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
    if argv[1] == "rows":
        nrows, (ox, oz) = int(argv[4]), nb_drive.xy(argv[5])
        mode = int(argv[6]) if len(argv) > 6 else 1
        assert "error" not in r2.job({"kind": "batch", "b": 1})
        out = []
        try:
            for k in range(nrows):
                r2.job({"kind": "mode", "mode": mode})
                cells = nb_drive.line([a[0] + k * ox, a[1] + k * oz], [b[0] + k * ox, b[1] + k * oz])
                out.append(r2.s.job({"kind": "build", "net": 1, "cost": 10 * len(cells),
                                     "cells": [[x, z, 0] for x, z in cells], "trace": [], "real": False}, timeout=600))
        finally:
            r2.job({"kind": "batch", "b": 0})
            r2.job({"kind": "mode", "mode": 0})
        print(json.dumps(out))
    elif argv[1] == "portals":
        cells = r2.s.job({"kind": "cells", "x0": min(a[0], b[0]), "y0": min(a[1], b[1]),
                          "x1": max(a[0], b[0]), "y1": max(a[1], b[1])}, timeout=600)["cells"]
        for c in cells:
            if c.get("piece") in PORTALS:
                print("%d,%d %d.%d" % (c["x"], c["y"], c["piece"], c["state"]))
    r2.s.close() if hasattr(r2.s, "close") else None
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
