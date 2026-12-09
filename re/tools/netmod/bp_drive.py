#!/usr/bin/env python3
r"""bp_drive.py - game calls for the bridgepick tests (stream bridgepick, round 2026-12-09). sc3io + Frida, no cursor.

SC3_PID picks the instance. Calls run on the game thread from a DispatchMessageA hook on a private posted message
(nb_drive.py's pattern), Frida exceptions 'propagate' for every call that makes the game do something.

  py bp_drive.py water X0,Z0 X1,Z1         # water flag per cell (SIMNTWRK FUN_10016d69, the bridge walk's own test,
                                           # called by FUN_1000122a at 0x100012eb): rows of '~' water / '.' dry
  py bp_drive.py runs X0,Z0 X1,Z1 [--axis x|z]   # water runs inside the box with 3+ dry cells on both sides: len, line, a..b
  py bp_drive.py build NET X0,Z0 X1,Z1 [--wait S]
                                           # manager vtable slot +0xf0 (the Road / Rail drag's commit, every mod wrapper
                                           # on the slot runs) with the straight line X0,Z0..X1,Z1 marked valid (0x23) in
                                           # the drag highlighter, as nb_drive.py build --slot, but the questions are
                                           # NOT answered: the game (or the bridgepick window) asks. Returns when the
                                           # commit returns (a modal window keeps it open: answer it with posted clicks).
  py bp_drive.py cells X0,Z0 X1,Z1         # piece id.state per surface cell (nb_drive.py cells)
  py bp_drive.py funds                     # the city's funds (city vt+0x15c budget, vt+0x10 GetTotalFunds)
  (build ... --answer: answer the questions Yes without a window, as nb_drive.py build --slot)
"""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import nb_drive as NB  # noqa: E402

JS_EXTRA = r"""
function bp_mgr() {
  var c = city(), offs = [0x140, 0x144];
  for (var i = 0; i < 2; i++) {
    var o = vfn(c, offs[i], 'pointer', [])(c);
    if (!o.isNull() && o.readPointer().equals(ntw.add(0x2c7bc))) return o;
  }
  return null;
}
function bp_isofind(j) {
  /* the city view window (outer vtable SIMSPR+0x67894, sc3resize rz_find_cityview) from the GZ root
     (*(*(*(GZGraphicD+0x6cdb8)+0x30)+0x38)), then a pointer walk from it to the cISC3CityViewIso (vtable SIMSPR+0x63390) */
  var spr = Process.getModuleByName('SIMSPR.DLL').base, gd = Process.getModuleByName('GZGraphicD.dll').base;
  var want = spr.add(0x63390), outer = spr.add(0x67894);
  var root = gd.add(0x6cdb8).readPointer().add(0x30).readPointer().add(0x38).readPointer();
  var views = [], seen = {};
  function kids(w, d) {
    if (d > 6 || views.length) return;
    var head = w.add(0x34).readPointer();
    for (var n = head.readPointer(), k = 0; !n.equals(head) && k < 400; n = n.readPointer(), k++) {
      var c = n.add(8).readPointer();
      try { if (c.sub(4).readPointer().equals(outer)) { views.push(c.sub(4)); return; } } catch (e) {}
      try { kids(c, d + 1); } catch (e) {}
    }
  }
  kids(root, 0);
  if (!views.length) return {err: 'no city view window'};
  var found = null;
  function walkp(p, d) {
    if (found || d > 3) return;
    var key = p.toString(); if (seen[key]) return; seen[key] = 1;
    for (var o = 0; o < 0x600 && !found; o += 4) {
      var q;
      try { q = p.add(o).readPointer(); if (q.isNull() || (q.toUInt32() & 3)) continue; if (q.readPointer().equals(want)) { found = q; return; } } catch (e) { continue; }
      walkp(q, d + 1);
    }
  }
  walkp(views[0], 0);
  return {view: '' + views[0], iso: found ? '' + found : null};
}
function bp_funds(j) {
  /* stream bridgeprice: cISC3City vt+0x15c BudgetLayer -> cISC3BudgetLayer vt+0x10 GetTotalFunds (getters) */
  var c = city(), b = vfn(c, 0x15c, 'pointer', [])(c);
  if (b.isNull()) return {err: 'no budget'};
  return {funds: '' + vfn(b, 0x10, 'int64', [])(b)};
}
function bp_water(j) {
  var m = bp_mgr(); if (!m) return {err: 'no network manager'};
  var f = new NativeFunction(ntw.add(0x16d69), 'uint8', ['pointer', 'pointer'], 'thiscall');
  var cell = Memory.alloc(12), rows = [];
  for (var z = j.z0; z <= j.z1; z++) {
    var s = '';
    for (var x = j.x0; x <= j.x1; x++) {
      cell.writeS32(x << 8); cell.add(4).writeS32(z << 8); cell.add(8).writeS32(0);
      s += (f(m, cell) & 0xff) ? '~' : '.';
    }
    rows.push(s);
  }
  return {rows: rows};
}
"""


def _js():
    js = NB.JS
    a = "  if (j.kind === 'build') return build(j);"
    assert a in js
    js = js.replace(a, a + "\n  if (j.kind === 'water') return bp_water(j);\n  if (j.kind === 'isofind') return bp_isofind(j);"
                    "\n  if (j.kind === 'funds') return bp_funds(j);")
    b = "  slot.writePointer(cb);"
    assert b in js
    js = js.replace(b, "  if (!j.realask) slot.writePointer(cb);")
    return js.replace("function drain() {", JS_EXTRA + "\nfunction drain() {")


class Session(NB.Session):
    def __init__(self):
        import frida
        NB.sc3pause.require_running(NB.sc3io.game_pid(), "bp_drive")
        self.s = frida.attach(NB.sc3io.game_pid())
        self.sc = self.s.create_script(_js())
        errs = []
        self.sc.on("message", lambda m, d: errs.append(m) if m.get("type") == "error" else print(m))
        self.sc.load()
        if errs:
            raise SystemExit("script error: %r" % errs)
        self.hwnd = NB.sc3io.game_hwnd()


def main(argv):
    if not os.environ.get("SC3_PID", "").strip().isdigit():
        raise SystemExit("set SC3_PID to the pid of YOUR game")
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd = argv[1]
    if cmd in ("water", "runs"):
        x0, z0 = NB.xy(argv[2])
        x1, z1 = NB.xy(argv[3])
        s = Session()
        r = s.job({"kind": "water", "x0": x0, "z0": z0, "x1": x1, "z1": z1}, timeout=900)
        s.close()
        rows = r.get("rows") if isinstance(r, dict) else None
        if not rows:
            print(r)
            return 1
        if cmd == "water":
            for k, row in enumerate(rows):
                print("%4d %s" % (z0 + k, row))
            return 0
        import re
        axis = argv[argv.index("--axis") + 1] if "--axis" in argv else "x"
        out = []
        lines = rows if axis == "x" else ["".join(r_[c] for r_ in rows) for c in range(len(rows[0]))]
        for k, row in enumerate(lines):
            for m in re.finditer(r"~+", row):
                a, b = m.start(), m.end() - 1
                if a >= 3 and b <= len(row) - 4 and row[a - 3:a] == "..." and row[b + 1:b + 4] == "...":
                    if axis == "x":
                        out.append((b - a + 1, "z", z0 + k, x0 + a, x0 + b))
                    else:
                        out.append((b - a + 1, "x", x0 + k, z0 + a, z0 + b))
        for o in sorted(out):
            print("%3d cells  %s=%d  %d..%d" % o)
        return 0
    if cmd == "build":
        net = int(argv[2])
        cells = NB.line(NB.xy(argv[3]), NB.xy(argv[4]))
        s = Session()
        s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})
        r = s.job(timeout=int(argv[argv.index("--wait") + 1]) if "--wait" in argv else 300,
                  j={"kind": "build", "net": net, "cost": 10 * len(cells), "cells": [[x, z, 0] for x, z in cells],
                     "slot": True, "realask": "--answer" not in argv})
        s.close()
        print(json.dumps(r))
        return 0
    if cmd == "isofind":
        s = Session()
        r = s.job({"kind": "isofind"}, timeout=120)
        s.close()
        print(r)
        if r.get("iso"):
            NB.iso_cache(r["iso"])
        return 0
    if cmd == "funds":                       # stream bridgeprice: the city's funds (budget vt+0x10)
        s = Session()
        r = s.job({"kind": "funds"}, timeout=120)
        s.close()
        print(r)
        return 0
    if cmd == "cells":
        return NB.main(["nb_drive.py", "cells"] + argv[2:])
    raise SystemExit("unknown command %s" % cmd)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
