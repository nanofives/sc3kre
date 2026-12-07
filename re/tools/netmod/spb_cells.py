#!/usr/bin/env python3
r"""spb_cells.py - read the cells of the spbridge lab rows (fb_probe.py line) into one JSON: {"x,z": "piece.state"}.
SC3_PID = the game.  py -3.12 spb_cells.py OUT.json X0,Z0 X1,Z1 [...]   (each pair = one straight line)"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
out, cells = sys.argv[1], {}
for i in range(2, len(sys.argv), 2):
    r = subprocess.run([sys.executable, "-B", os.path.join(HERE, "fb_probe.py"), "line", sys.argv[i], sys.argv[i + 1]],
                       capture_output=True, text=True)
    for ln in r.stdout.splitlines():
        if ln.startswith("{"):
            d = json.loads(ln)
            if d.get("piece") is not None:
                cells["%d,%d" % (d["x"], d["z"])] = "%s.%s" % (d["piece"], d["state"])
json.dump(cells, open(out, "w"), indent=0, sort_keys=True)
print("%d cells -> %s" % (len(cells), out))
