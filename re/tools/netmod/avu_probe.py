#!/usr/bin/env python3
r"""avu_probe.py - which Avenue / Boulevard positions pass under a bridge (stream mpunder, round 2026-12-11).

SC3_PID = your game. Read only: asks sc3netmod's export sc3_under_row_ok (the Road panel's red-row question: dry, quiet,
no ground moved, no dialog) on the game thread through nb_drive.py's DispatchMessageA job hook. Safe in a session (the
export reads cells and vertex heights only).

  py -3.12 avu_probe.py rows AXIS FIXED0 FROM TO ROWS [--scan A..B]
      AXIS z: rows run along z (x = FIXED0 + r, r < ROWS) from z FROM to z TO; --scan moves FIXED0 over A..B and prints
      every start where every row answers 1. AXIS x: the same along x.
      Prints one line per start: "x0 <v>: rows <answers> deck cells <n> -> PASS|no".
  py -3.12 avu_probe.py cells X0,Z0,X1,Z1 OUT.json
      every cell's surface piece (network pieces "id.state", other occupants "occ", empty cells left out) and every
      vertex height of the box (x0..x1+1, z0..z1+1), one attach: {"cells": {"x,z": ...}, "alt": [[...] per z]}.
      SC3_FORCE_PAUSED=1 to read a paused game (reads only, no camera job).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import nb_drive  # noqa: E402
import ub_lab  # noqa: E402   (its JS helpers: netmgr2, cellsa, getv; nothing of it is hooked here)

EXTRA = r"""
function underok(j) {   /* sc3_under_row_ok(mgr NULL, net, pts, n, deckmask) per row */
  var f = new NativeFunction(Process.getModuleByName('sc3netmod.dll').getExportByName('sc3_under_row_ok'), 'int',
                             ['pointer', 'int', 'pointer', 'int', 'pointer'], {exceptions: 'propagate'});
  var out = [];
  j.rows.forEach(function (r) {
    var n = r.length, pts = Memory.alloc(12 * n), dm = Memory.alloc(n + 4), d = 0;
    r.forEach(function (c, i) { pts.add(12 * i).writeS32(c[0] << 8); pts.add(12 * i + 4).writeS32(c[1] << 8); pts.add(12 * i + 8).writeS32(0); });
    var ok = f(ptr(0), j.net, pts, n, dm);
    for (var i = 0; i < n; i++) if (dm.add(i).readU8()) d++;
    out.push([ok, d]);
  });
  return {r: out};
}
"""
DISPATCH = ("\n  if (j.kind === 'underok') return underok(j);"
            "\n  if (j.kind === 'init') { if (!MGR) MGR = netmgr2(); return {mgr: '' + MGR}; }"
            "\n  if (j.kind === 'cellsa') return cellsa(j);"
            "\n  if (j.kind === 'getv') return getv(j);")


class Probe(nb_drive.Session):
    def __init__(self):
        import frida
        import sc3io
        import sc3pause
        sc3pause.require_running(sc3io.game_pid(), "avu_probe")
        self.s = frida.attach(sc3io.game_pid())
        js = nb_drive.JS.replace("function run(j) {", ub_lab.EXTRA + EXTRA + "\nfunction run(j) {" + DISPATCH, 1)
        self.sc = self.s.create_script(js)
        errs = []
        self.sc.on("message", lambda m, d: errs.append(m) if m.get("type") == "error" else None)
        self.sc.load()
        if errs:
            raise SystemExit("script error: %r" % errs)
        self.hwnd = sc3io.game_hwnd()


def lines(axis, f0, a, b, nrows):
    out = []
    for r in range(nrows):
        out.append([(f0 + r, k) if axis == "z" else (k, f0 + r) for k in range(a, b + 1)])
    return out


def cmd_cells(argv):
    import json
    x0, z0, x1, z1 = (int(v) for v in argv[2].split(","))
    p = Probe()
    try:
        r = p.job({"kind": "init"})
        if not r.get("mgr") or r["mgr"] in ("null", "0x0"):
            raise SystemExit("network manager not found: %r" % r)
        pts = [[x, z] for z in range(z0, z1 + 1) for x in range(x0, x1 + 1)]
        cells = {}
        for k in range(0, len(pts), 400):
            for q in p.job({"kind": "cellsa", "c": pts[k:k + 400]})["cells"]:
                if q.get("id", -1) == -1:
                    continue
                cells["%d,%d" % (q["x"], q["z"])] = "%s.%s" % (q["id"], q.get("st")) if q["id"] else "occ:" + q.get("cls", "")
        alt = p.job({"kind": "getv", "x0": x0, "z0": z0, "x1": x1 + 1, "z1": z1 + 1})["v"]
    finally:
        p.close()
    json.dump({"cells": cells, "alt": alt}, open(argv[3], "w"), indent=0, sort_keys=True)
    print("%d occupied cells, %d vertex rows -> %s" % (len(cells), len(alt), argv[3]))
    return 0


def main(argv):
    if len(argv) >= 4 and argv[1] == "cells":
        return cmd_cells(argv)
    if len(argv) < 7 or argv[1] != "rows":
        print(__doc__)
        return 2
    axis, f0, a, b, nrows = argv[2], int(argv[3]), int(argv[4]), int(argv[5]), int(argv[6])
    starts = [f0]
    if "--scan" in argv:
        s0, s1 = argv[argv.index("--scan") + 1].split("..")
        starts = list(range(int(s0), int(s1) + 1))
    p = Probe()
    try:
        for s in starts:
            r = p.job({"kind": "underok", "net": 1, "rows": [[list(c) for c in ln] for ln in lines(axis, s, a, b, nrows)]})["r"]
            ok = all(x[0] for x in r)
            print("%s0 %d: rows %s deck cells %s -> %s" % ("x" if axis == "z" else "z", s, [x[0] for x in r],
                                                         [x[1] for x in r], "PASS" if ok else "no"), flush=True)
    finally:
        p.close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
