#!/usr/bin/env python3
r"""ft_r2.py - forcetunnel round 2 driver (2026-12-06): real Road-tool drags, sc3undo checks, aiming, zoom.

SC3_PID = your game. One Frida session per command, attached while the sim runs (nb_drive pattern: the jobs run on
the game thread from a DispatchMessageA hook). Never attach while paused: `undo` pauses itself after attaching.

  py ft_r2.py zoom [Z]                  # view GetZoomAndRotation, or SetZoomAndRotation(Z, same rotation)
  py ft_r2.py px X,Z                    # client pixel whose PerformPick (view vt+0x8c) is cell X,Z (terrain heights
                                        # included), searched around the iso estimate
  py ft_r2.py drag NET X0,Z0 X1,Z1 [--real]
                                        # pick the tool (Road 0x10004001, Rail 0x10004101; sc3undo test command, needs
                                        # SC3UNDO_TEST=1) and drag from cell to cell with POSTED window messages (engine
                                        # GZ events stop reaching the view while the Road panel is shown), aimed from the
                                        # cells the tool lights, so the tool's Apply runs as for a player. The Engineer's
                                        # Report is answered Yes in-process unless --real (then a posted click on Yes /
                                        # OK, FT_OK=1, closes it after FT_SHOT dumps it). Close any dialog left open
                                        # first: a modal dialog blocks every later drag.
  py ft_r2.py rows NET X0,Z0 X1,Z1 N OX,OZ [--real]
                                        # what roadmenu does for an Avenue / Boulevard: sc3_force_span_batch(1), one
                                        # manager vt+0xf0 commit per row (row k shifted by k*(OX,OZ)), batch(0)
  py ft_r2.py undo NET X0,Z0 X1,Z1 OUTDIR
                                        # pause, sc3undo test save 0, forced drag, save 1, Undo, save 2, Redo, save 3,
                                        # unpause; then cmp_saves.py OUTDIR 0 2 1 3. Needs SC3UNDO_TEST=1 at launch.
"""
import ctypes
import glob
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import ft_drive  # noqa: E402
import nb_drive  # noqa: E402
import sc3io  # noqa: E402

WM_UNDO = 0x8000 + 0x5d0
TOOL = {1: 0x10004001, 2: 0x10004101}
YES, OK = (445, 357), (500, 352)

EXTRA = r"""
function gzev(j) {
  var wm = new NativeFunction(exe.add(0x703A7), 'pointer', [], {abi: 'mscdecl', exceptions: 'propagate'})();
  var ev = Memory.alloc(16);
  ev.writeU32(j.t); ev.add(4).writeS32(j.x); ev.add(8).writeS32(j.y); ev.add(12).writeU32(j.f);
  var asked = [], slot = null, orig = null;
  if (j.t === 9 && !j.real) {   /* mouse-up = the tool's Apply: answer the Engineer's Report Yes (tunnel question) */
    slot = ntw.add(0x2c7bc + 0x140); orig = slot.readPointer();
    var cb = new NativeCallback(function (self, msg, cost) { asked.push([msg, cost]); return cost >= 1 ? 1 : 0; },
                                'uint8', ['pointer', 'uint32', 'int32'], 'thiscall');
    Memory.protect(slot, 4, 'rw-'); slot.writePointer(cb);
  }
  try { vfn(wm, 0x64, 'int', ['pointer'], 1)(wm, ev); }
  finally { if (slot) { slot.writePointer(orig); Memory.protect(slot, 4, 'r--'); } }
  return {ok: 1, asked: asked};
}
var ASKSLOT = null, ASKORIG = null, ASKED = [], ASKCB = null;
function askset(j) {   /* answer the Engineer's Report in-process (Yes to a cost question, OK to a refusal) until askreset */
  ASKSLOT = ntw.add(0x2c7bc + 0x140); ASKORIG = ASKSLOT.readPointer(); ASKED = [];
  ASKCB = new NativeCallback(function (self, msg, cost) { ASKED.push([msg, cost]); return cost >= 1 ? 1 : 0; },
                             'uint8', ['pointer', 'uint32', 'int32'], 'thiscall');
  Memory.protect(ASKSLOT, 4, 'rw-'); ASKSLOT.writePointer(ASKCB); return {ok: 1};
}
function askreset(j) { if (ASKSLOT) { ASKSLOT.writePointer(ASKORIG); Memory.protect(ASKSLOT, 4, 'r--'); } ASKSLOT = null; return {asked: ASKED}; }
function batch(j) {
  new NativeFunction(Process.getModuleByName('sc3netmod.dll').getExportByName('sc3_force_span_batch'), 'void', ['int'])(j.b);
  return {ok: 1};
}
function pick(v, x, y) {
  var c = Memory.alloc(16); c.writeS32(-1); c.add(4).writeS32(-1); c.add(8).writeS32(0);
  var r = vfn(v, 0x8c, 'uint8', ['int32', 'int32', 'pointer', 'uint8'])(v, x, y, c, 0);
  return r ? [c.readS32() >> 8, c.add(4).readS32() >> 8] : null;
}
function findpx(j) {
  var v = iso(j.iso), best = null, n = 0, sx = 0, sy = 0;
  for (var y = Math.max(0, j.ey - j.r); y <= Math.min(543, j.ey + j.r); y += 2)
    for (var x = Math.max(0, j.ex - j.r); x <= Math.min(703, j.ex + j.r); x += 2) {
      var p = pick(v, x, y);
      if (p && p[0] === j.x && p[1] === j.z) { n++; sx += x; sy += y; }
    }
  return n ? {x: Math.round(sx / n), y: Math.round(sy / n), n: n} : {error: 'cell not on screen'};
}
function hl(j) {   /* cells lit by the held tool's drag (the grid nb_drive build marks: low nibble 1) */
  var g0 = new NativeFunction(ntw.add(0x21b37), 'pointer', [])();
  var g = vfn(g0, 0x8c, 'pointer', [])(g0);
  var rows = g.add(0x6c).readPointer().add(0xc).readPointer().add(0xc).readPointer(), o = [], red = [];
  for (var x = j.x0; x <= j.x1; x++) { var r = rows.add(4 * x).readPointer();
    for (var z = j.z0; z <= j.z1; z++) { var v = r.add(z).readU8() & 0x0f; if (v === 1) o.push([x, z]); else if (v === 4) red.push([x, z]); } }
  return {cells: o, red: red};
}
function zoom(j) {
  var v = iso(j.iso), a = Memory.alloc(4), b = Memory.alloc(4);
  if (j.set !== undefined) {
    vfn(v, 0x68, 'void', ['pointer', 'pointer'])(v, a, b);
    vfn(v, 0x6c, 'void', ['int32', 'int32', 'uint8'], 1)(v, j.set, b.readS32(), 1);
  }
  vfn(v, 0x68, 'void', ['pointer', 'pointer'])(v, a, b);
  return {iso: '' + v, zoom: a.readS32(), rot: b.readS32()};
}
"""


def js():
    s = ft_drive.js().replace("var ISO = null;", "var ISO = null;" + EXTRA)
    a = "  if (j.kind === 'heights') return heights(j);"
    return s.replace(a, a + "\n  if (j.kind === 'gz') return gzev(j);\n  if (j.kind === 'findpx') return findpx(j);"
                           "\n  if (j.kind === 'zoom') return zoom(j);\n  if (j.kind === 'hl') return hl(j);"
                           "\n  if (j.kind === 'askset') return askset(j);\n  if (j.kind === 'askreset') return askreset(j);"
                           "\n  if (j.kind === 'batch') return batch(j);")


class R2:
    def __init__(self):
        nb_drive.JS = js()
        self.s = nb_drive.Session()
        self.h = sc3io.game_hwnd()
        self.s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})

    def job(self, j, timeout=120):
        if j.get("kind") in ("findpx", "zoom", "center"):
            j = dict(j, iso=nb_drive.iso_cache())
        r = self.s.job(j, timeout=timeout)
        if r.get("iso"):
            nb_drive.iso_cache(r["iso"])
        return r

    def px(self, x, z, r=200):
        info = self.job({"kind": "isoinfo"}, timeout=1800)
        cx, cz = info["centre"]
        z0 = self.job({"kind": "zoom"})["zoom"]
        # iso estimate (rotation 0): +x = (-w, +w/2), +z = (+w, +w/2) with w = 16 at zoom 2, doubling per zoom step
        w = 16 * (2 ** (z0 - 2)) if z0 >= 0 else 16
        ex, ey = 352 + w * ((z - cz) - (x - cx)), 272 + w // 2 * ((x - cx) + (z - cz))
        return self.job({"kind": "findpx", "x": x, "z": z, "ex": int(ex), "ey": int(ey), "r": r}, timeout=600)

    def drag(self, net, a, b, real=False):
        """Engine GZ drag from cell a to cell b with the held tool. Aim: iso step at zoom 2 rotation 0 (+1 x =
        (-16, +8) px, +1 z = (+16, +8) px, forcebridge R2-1) from the view centre, corrected from the cells the tool
        lights (terrain height moves a cell on screen). A wrong press is released where it started: a 1-cell drag,
        which force mode refuses as too short (nothing built)."""
        self.post_undo(10, TOOL[net])
        time.sleep(1.2)
        cx, cz = self.job({"kind": "isoinfo"}, timeout=1800)["centre"]
        box = {"x0": max(0, min(a[0], b[0]) - 8), "z0": max(0, min(a[1], b[1]) - 8),
               "x1": max(a[0], b[0]) + 8, "z1": max(a[1], b[1]) + 8}

        def est(x, z):
            return [352 - 16 * (x - cx) + 16 * (z - cz), 272 + 8 * (x - cx) + 8 * (z - cz)]

        def damp(v):                                       # relief packs cells closer on screen: half steps, <= 24 px
            v = v / 2.0
            return max(-24, min(24, v)) if abs(v) >= 1 else (1 if v > 0 else -1 if v < 0 else 0)

        def ev(t, p, f):               # posted window messages (the path roadmenu's tests use; GZ-direct events stop
            x, y = int(p[0]), int(p[1])  # reaching the view while the Road panel is shown)
            msg = {11: 0x200, 7: 0x201, 9: 0x202}[t]
            sc3io._post(self.h, msg, 1 if (f & 0x10 or t == 7) else 0, sc3io._lp(x, y))
            time.sleep(0.05)
            return {"ok": 1}

        def lit(all_rows=False):       # Avenue / Boulevard light extra rows: aim on the dragged row only
            c = [tuple(q) for q in self.s.job(dict(box, kind="hl"))["cells"]]
            if all_rows or a[0] == b[0] and a[1] == b[1]:
                return c
            return [q for q in c if (q[1] == a[1] if a[1] == b[1] else q[0] == a[0])]

        p0 = est(*a)
        # round 3: an aim miss is released as a 1-cell drag, which force mode refuses with a dialog posted after the
        # Apply; answer those in-process (askset) so no dialog is left open to block the next press
        self.s.job({"kind": "askset"})
        # FT_AIM_MODE=1 FT_FINAL_MODE=2: aim in force-tunnel mode (a miss is refused as too short) and switch to the
        # final mode only for the last mouse-up (force-bridge mode builds a 2-cell stub on every miss)
        aim_mode, final_mode = os.environ.get("FT_AIM_MODE"), os.environ.get("FT_FINAL_MODE")
        if aim_mode and final_mode:
            self.s.job({"kind": "mode", "mode": int(aim_mode)})
        for _ in range(16):
            ev(11, p0, 0); ev(7, p0, 0x10); ev(11, p0, 0x10)
            time.sleep(0.2)
            c = lit()
            if c == [tuple(a)]:
                break
            ev(9, p0, 0)                                   # release: 1 cell, refused as too short
            time.sleep(1.0)
            if not c:
                self.s.job({"kind": "askreset"})
                return {"error": "start", "lit": c}
            q = c[0] if len(c) == 1 else min(c, key=lambda t: abs(t[0] - a[0]) + abs(t[1] - a[1]))
            dx, dz = a[0] - q[0], a[1] - q[1]
            p0 = [p0[0] + damp(-16 * dx + 16 * dz), p0[1] + damp(8 * dx + 8 * dz)]
        else:
            self.s.job({"kind": "askreset"})
            return {"error": "start not reached"}
        p1 = est(*b)
        for _ in range(16):
            for k in range(1, 7):
                ev(11, [p0[0] + (p1[0] - p0[0]) * k / 6, p0[1] + (p1[1] - p0[1]) * k / 6], 0x10)
                time.sleep(0.08)
            time.sleep(0.2)
            c = lit()
            end = max(c, key=lambda q: abs(q[0] - a[0]) + abs(q[1] - a[1])) if c else tuple(a)
            if end == tuple(b):
                break
            dx, dz = b[0] - end[0], b[1] - end[1]
            p1 = [p1[0] + damp(-16 * dx + 16 * dz), p1[1] + damp(8 * dx + 8 * dz)]
        else:
            ev(11, p0, 0x10); ev(9, p0, 0)
            time.sleep(1.0)
            self.s.job({"kind": "askreset"})
            return {"error": "end not reached", "lit": c}
        info = {"px": [p0, p1], "lit": len(c)}
        if aim_mode and final_mode:
            self.s.job({"kind": "mode", "mode": int(final_mode)})
        aim = self.s.job({"kind": "askreset"})
        if aim.get("asked"):
            info["aim_dialogs"] = aim["asked"]
        if not real:
            self.s.job({"kind": "askset"})
            ev(9, p1, 0)
            time.sleep(4)
            info["up"] = self.s.job({"kind": "askreset"})
            return info
        ev(9, p1, 0)
        time.sleep(3)
        if os.environ.get("FT_SHOT"):
            subprocess.run([sys.executable, os.path.join(HERE, "ft_shot.py"), os.environ["FT_SHOT"], "1"])
        sc3io.click(self.h, *(OK if os.environ.get("FT_OK") else YES))
        time.sleep(3)
        info["up"] = "real dialog answered with a posted click"
        return info

    def post_undo(self, wp, lp=0):
        ctypes.windll.user32.PostMessageA(self.h, WM_UNDO, wp, lp)

    def usave(self, k, pid):
        d = os.path.join(os.environ["TEMP"], "sc3undo_%d" % pid)
        f = os.path.join(d, "test_%d.sc3" % k)
        self.post_undo(13, k)
        for _ in range(80):
            time.sleep(0.5)
            if os.path.exists(f) and os.path.getsize(f) > 1000:
                time.sleep(2)
                return f
        raise SystemExit("no test save %s" % f)

    def close(self):
        self.s.close()


def main(argv):
    cmd = argv[1]
    r2 = R2()
    try:
        if cmd == "zoom":
            print(json.dumps(r2.job({"kind": "zoom", **({"set": int(argv[2])} if len(argv) > 2 else {})})))
        elif cmd == "px":
            print(json.dumps(r2.px(*nb_drive.xy(argv[2]))))
        elif cmd == "drag":
            print(json.dumps(r2.drag(int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4]), "--real" in argv)))
        elif cmd == "rows":
            # rows NET X0,Z X1,Z ROWS SIDEX,SIDEZ [--real]: what roadmenu does for an avenue (one vt+0xf0 commit per row,
            # dragged row first, inside sc3_force_span_batch(1) / (0)), through manager vt+0xf0 (ft_drive build)
            net, a, b = int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4])
            nrows, (ox, oz) = int(argv[5]), nb_drive.xy(argv[6])
            assert "error" not in r2.job({"kind": "batch", "b": 1})
            out = []
            for k in range(nrows):
                cells = nb_drive.line([a[0] + k * ox, a[1] + k * oz], [b[0] + k * ox, b[1] + k * oz])
                j = {"kind": "build", "net": net, "cost": 10 * len(cells), "cells": [[x, z, 0] for x, z in cells],
                     "trace": [], "real": "--real" in argv and k == 0}
                if j["real"]:
                    r2.s.sc.exports_sync.queue(j)
                    ctypes.windll.user32.PostMessageA(r2.h, nb_drive.WM_JOB, 0, 0)
                    time.sleep(3)
                    if os.environ.get("FT_SHOT"):
                        subprocess.run([sys.executable, os.path.join(HERE, "ft_shot.py"), os.environ["FT_SHOT"], "1"])
                    sc3io.click(r2.h, *YES)
                    for _ in range(30):
                        time.sleep(1)
                        got = r2.s.sc.exports_sync.results()
                        if got:
                            out.append(got[0]); break
                else:
                    out.append(r2.s.job(j, timeout=600))
            r2.job({"kind": "batch", "b": 0})
            print(json.dumps(out))
        elif cmd == "undo":
            net, a, b, out = int(argv[2]), nb_drive.xy(argv[3]), nb_drive.xy(argv[4]), argv[5]
            os.makedirs(out, exist_ok=True)
            pid = sc3io.game_pid()
            sc3io.key(r2.h, 0x50)                               # pause (sc3resize P)
            time.sleep(3)
            steps = [("save", 0), ("drag", None), ("save", 1), ("undo", 1), ("save", 2), ("redo", 2), ("save", 3)]
            for what, k in steps:
                if what == "save":
                    shutil.copy(r2.usave(k, pid), os.path.join(out, "test_%d.sc3" % k))
                    print("[save] %d" % k, flush=True)
                elif what == "drag":
                    print("drag", json.dumps(r2.drag(net, a, b)), flush=True)
                    time.sleep(2)
                else:
                    r2.post_undo(k)
                    time.sleep(4)
                    print(what, flush=True)
            sc3io.key(r2.h, 0x50)
    finally:
        r2.close()


if __name__ == "__main__":
    main(sys.argv)
