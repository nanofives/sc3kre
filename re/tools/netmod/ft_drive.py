#!/usr/bin/env python3
r"""ft_drive.py - test driver for FORCETUNNEL (round 2026-12-06). nb_drive.py's Frida session and jobs, plus:

SC3_PID picks the instance (this tool only touches that pid).

  py ft_drive.py heights X0,Z0 X1,Z1       # vertex altitudes (DirtBag vt+0x48) and water cells over a box
  py ft_drive.py build NETTYPE X0,Z0 X1,Z1 [--cost N] [--real]
                                            # like nb_drive build, but through manager vt+0xf0 (so the sc3netmod slot
                                            # wrappers run). The Engineer's Report question is answered Yes in-process;
                                            # --real leaves the real dialog up (answer it with posted input).
  py ft_drive.py mode N                     # sc3_force_span_set(N) in sc3netmod.dll
  py ft_drive.py cells|center|shot ...      # as nb_drive.py
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import nb_drive  # noqa: E402

EXTRA = r"""
function heights(j) {
  if (!MGR) return {error: 'manager not known yet'};
  var dirt = MGR.add(0x30).readPointer(), b = Memory.alloc(4), rows = [], water = [];
  var alt = vfn(dirt, 0x48, 'void', ['uint32', 'uint32', 'pointer']), isw = vfn(dirt, 0x54, 'uint8', ['uint32', 'uint32']);
  var nx = vfn(dirt, 0xa8, 'uint32', [])(dirt), nz = vfn(dirt, 0xac, 'uint32', [])(dirt);
  j.x1 = Math.min(j.x1, nx - 1); j.z1 = Math.min(j.z1, nz - 1);
  for (var z = j.z0; z <= j.z1 + 1; z++) {
    var r = [];
    for (var x = j.x0; x <= j.x1 + 1; x++) { b.writeU8(0); alt(dirt, x, z, b); r.push(b.readU8()); }
    rows.push(r);
  }
  for (var z2 = j.z0; z2 <= j.z1; z2++) for (var x2 = j.x0; x2 <= j.x1; x2++) if (isw(dirt, x2, z2)) water.push([x2, z2]);
  return {x0: j.x0, z0: j.z0, nx: nx, nz: nz, rows: rows, water: water};
}
function setmode(j) {
  var f = new NativeFunction(Process.getModuleByName('sc3netmod.dll').getExportByName('sc3_force_span_set'), 'void', ['int']);
  var g = new NativeFunction(Process.getModuleByName('sc3netmod.dll').getExportByName('sc3_force_span_get'), 'int', []);
  f(j.mode);
  return {mode: g()};
}
"""


def js():
    s = nb_drive.JS
    a = "var f = new NativeFunction(ntw.add(0x14a23),"
    assert s.count(a) == 1
    s = s.replace(a, "var f = new NativeFunction(MGR.readPointer().add(0xf0).readPointer(),")
    a = "return (msg === 0x28b || msg === 0x2d2) ? 1 : 0;"
    assert s.count(a) == 1
    s = s.replace(a, "return (msg === 0x28b || msg === 0x2d2 || msg === 0x253 || msg === 0x284) ? 1 : 0;")
    a = "  Memory.protect(slot, 4, 'rw-');\n  slot.writePointer(cb);"
    assert s.count(a) == 1
    s = s.replace(a, "  Memory.protect(slot, 4, 'rw-');\n  if (!j.real) slot.writePointer(cb);")
    a = "  if (j.kind === 'build') return build(j);"
    assert s.count(a) == 1
    s = s.replace(a, a + "\n  if (j.kind === 'heights') return heights(j);\n  if (j.kind === 'mode') return setmode(j);")
    return s.replace("var ISO = null;", EXTRA + "var ISO = null;")


def main(argv):
    if not os.environ.get("SC3_PID", "").strip().isdigit():
        raise SystemExit("set SC3_PID to the pid of YOUR game; refusing to guess")
    cmd = argv[1] if len(argv) > 1 else ""
    if cmd not in ("heights", "build", "mode"):
        return nb_drive.main(argv)
    nb_drive.JS = js()
    s = nb_drive.Session()
    if cmd == "mode":
        print(json.dumps(s.job({"kind": "mode", "mode": int(argv[2])})))
    else:
        s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})      # empty retile: the handler hook learns the manager
        if cmd == "heights":
            (x0, z0), (x1, z1) = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            r = s.job({"kind": "heights", "x0": min(x0, x1), "z0": min(z0, z1), "x1": max(x0, x1), "z1": max(z0, z1)})
            if "rows" in r:
                print("      " + " ".join("%3d" % (r["x0"] + i) for i in range(len(r["rows"][0]))))
                for k, row in enumerate(r["rows"]):
                    print("%5d " % (r["z0"] + k) + " ".join("%3d" % v for v in row))
                print("water cells:", r["water"])
            else:
                print(json.dumps(r))
        else:
            net = int(argv[2])
            cells = nb_drive.line(nb_drive.xy(argv[3]), nb_drive.xy(argv[4]))
            cost = int(argv[argv.index("--cost") + 1]) if "--cost" in argv else 10 * len(cells)
            r = s.job(timeout=600, j={"kind": "build", "net": net, "cost": cost, "cells": [[x, z, 0] for x, z in cells],
                                     "trace": [], "real": "--real" in argv})
            print(json.dumps(r))
    s.close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
