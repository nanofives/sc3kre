#!/usr/bin/env python3
r"""lb_probe.py - stream lowbank (2026-12-08): why a road / rail drag stops at the water's edge (low banks).

SC3_PID = your game, the Road (or Rail) tool held at least once (the drag compute's path object is learned from its first
call: hover the map once, or run `ft_r2.py drag`). Jobs run on the game thread (nb_drive pattern), Frida 'propagate'.

  py lb_probe.py tool NET                     # pick the Road (1) / Rail (2) tool (sc3undo test command, SC3UNDO_TEST=1)
  py lb_probe.py line X0,Z0 X1,Z1             # per cell of the straight line: IsWater (terrain vt+0x54), the 4 corner
                                              # heights (terrain vt+0x4c), the surface occupant id
  py lb_probe.py compute X0,Z0 X1,Z1 [--slot] # the path's drag compute (SIMNTWRK 0x1000488d; --slot: path vtable +0xc,
                                              # so roadmenu's wrapper runs) from cell to cell, traced: every cell pushed
                                              # (0x100047dd x, z, refused), the cell tests 0x10010731 / 0x100107d1, the
                                              # flat tests 0x10010874 / 0x100108a7, the water test 0x100109ce, the run
                                              # split 0x1000938b (points kept) and its straight-run checks 0x10008064;
                                              # then the point vector and each point's highlighter code (0x23 / 0x24)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ft_r2  # noqa: E402
import nb_drive  # noqa: E402

EXTRA = r"""
var LBPATH = null, LBTR = [], LBON = false;
var LBLIVE = false, LBLAST = null;
Interceptor.attach(ntw.add(0x488d), {
  onEnter: function (a) {
    LBPATH = this.context.ecx;
    if (LBLIVE) { LBTR = []; LBON = true;
      this.se = [a[0].readS32() >> 8, a[0].add(4).readS32() >> 8, a[1].readS32() >> 8, a[1].add(4).readS32() >> 8]; }
  },
  onLeave: function () { if (LBLIVE && this.se) { LBON = false; LBLAST = {se: this.se, trace: LBTR}; } }
});
function lblive(j) { LBLIVE = !!j.on; var r = LBLAST; if (!j.on) LBLAST = null; return {last: r}; }
function lbhook(off, name, nargs, cellarg) {
  Interceptor.attach(ntw.add(off), {
    onEnter: function (a) {
      if (!LBON) return;
      this.r = {f: name};
      if (cellarg) { var c = a[0]; this.r.x = c.readS32() >> 8; this.r.z = c.add(4).readS32() >> 8; }
      else { var v = []; for (var i = 0; i < nargs; i++) v.push(a[i].toInt32()); this.r.a = v; }
      if (name === 'split') this.p5 = a[4];
      this.ret = this.returnAddress.sub(ntw).toInt32();
    },
    onLeave: function (r) {
      if (!LBON || !this.r) return;
      this.r.r = r.toInt32() & 0xff; this.r.at = '0x' + (0x10000000 + this.ret).toString(16);
      if (this.p5) this.r.kept = this.p5.readS32();
      LBTR.push(this.r);
    }
  });
}
lbhook(0x47dd, 'push', 3, false);
var LBAPPR = false, LBAT = [];
function lbhook2(base, off, name, nargs) {
  Interceptor.attach(base.add(off), {
    onEnter: function (a) {
      if (!LBAPPR) return;
      if (name === 'approach') LBAT = [];
      var v = []; for (var i = 0; i < nargs; i++) v.push(a[i].toInt32());
      this.r = {f: name, a: v, at: '0x' + (this.returnAddress.toInt32() >>> 0).toString(16)};
      if (name === 'approach') { try { var pt = a[1]; this.r.pts = [pt.readS32() >> 8, pt.add(4).readS32() >> 8, pt.add(12).readS32() >> 8, pt.add(16).readS32() >> 8]; } catch (e) {} }
    },
    onLeave: function (r) { if (LBAPPR && this.r) { this.r.r = r.toInt32() & 0xff; LBAT.push(this.r); } }
  });
}
lbhook2(ntw, 0x77e7, 'approach', 7);
lbhook2(Process.getModuleByName('SIMDIRT.DLL').base, 0xadd0, 'canprep', 4);
lbhook2(ntw, 0x1a7f7, 'protected', 2);
function lbappr(j) { LBAPPR = !!j.on; var r = LBAT; if (!j.on) LBAT = []; return {trace: r}; }
lbhook(0x10731, 'cell', 2, false);
lbhook(0x107d1, 'cellslope', 3, false);
lbhook(0x10874, 'flat874', 0, true);
lbhook(0x108a7, 'flat8a7', 0, true);
lbhook(0x109ce, 'water', 0, true);
lbhook(0x108da, 'slope', 0, true);
lbhook(0x938b, 'split', 5, false);
lbhook(0x8064, 'straight', 9, false);
function lbterr() { return LBPATH.add(0x54).readPointer(); }
function lbline(j) {
  if (!LBPATH) return {error: 'no path yet: hold the Road tool and hover the map once'};
  var t = lbterr(), w = vfn(t, 0x54, 'uint8', ['int32', 'int32']), h = vfn(t, 0x4c, 'uint8', ['int32', 'int32', 'pointer']);
  var o = Memory.alloc(4), out = [], n = Math.max(Math.abs(j.x1 - j.x0), Math.abs(j.z1 - j.z0));
  var lay = LBPATH.add(0x3c).readPointer(), get = vfn(lay, 0x78, 'uint8', ['pointer', 'pointer']), cell = Memory.alloc(12), op = Memory.alloc(4);
  var idf = new NativeFunction(ntw.add(0x1a93d), 'uint32', ['pointer'], 'stdcall');
  for (var i = 0; i <= n; i++) {
    var x = j.x0 + (n ? Math.round((j.x1 - j.x0) * i / n) : 0), z = j.z0 + (n ? Math.round((j.z1 - j.z0) * i / n) : 0);
    var c = [];
    [[0, 0], [1, 0], [1, 1], [0, 1]].forEach(function (d) { o.writeU32(0); h(t, x + d[0], z + d[1], o); c.push(o.readU8()); });
    cell.writeS32(x << 8); cell.add(4).writeS32(z << 8); cell.add(8).writeS32(0); op.writePointer(ptr(0));
    var id = -1;
    if (get(lay, cell, op) && !op.readPointer().isNull()) { var ob = op.readPointer(); id = idf(ob) & 0xffff; vfn(ob, 8, 'void', [])(ob); }
    out.push({x: x, z: z, water: w(t, x, z) & 0xff, h: c, id: id});
  }
  return {cells: out};
}
function lbgrid(j) {   /* water flags per cell and vertex heights per vertex over a box, plus surface occupant presence */
  if (!LBPATH) return {error: 'no path yet'};
  var t = lbterr(), w = vfn(t, 0x54, 'uint8', ['int32', 'int32']), h = vfn(t, 0x4c, 'uint8', ['int32', 'int32', 'pointer']);
  var lay = LBPATH.add(0x3c).readPointer(), get = vfn(lay, 0x78, 'uint8', ['pointer', 'pointer']), cell = Memory.alloc(12), op = Memory.alloc(4);
  var o = Memory.alloc(4), wat = [], ht = [], occ = [];
  for (var z = j.z0; z <= j.z1 + 1; z++) {
    var hr = [], wr = '', orow = '';
    for (var x = j.x0; x <= j.x1 + 1; x++) {
      o.writeU32(0); h(t, x, z, o); hr.push(o.readU8());
      if (x <= j.x1 && z <= j.z1) {
        wr += (w(t, x, z) & 0xff) ? '1' : '0';
        cell.writeS32(x << 8); cell.add(4).writeS32(z << 8); cell.add(8).writeS32(0); op.writePointer(ptr(0));
        var c = '0';
        try {
          var hit = get(lay, cell, op) & 0xff, ob = op.readPointer();
          if (hit && !ob.isNull()) { c = (vfn(ob, 0x54, 'uint8', [])(ob) === 5) ? 't' : 'b'; vfn(ob, 8, 'void', [])(ob); }
        } catch (e) { c = '?'; }
        orow += c;
      }
    }
    ht.push(hr); if (z <= j.z1) { wat.push(wr); occ.push(orow); }
  }
  return {x0: j.x0, z0: j.z0, water: wat, h: ht, occ: occ};
}
function lbcompute(j) {
  if (!LBPATH) return {error: 'no path yet: hold the Road tool and hover the map once'};
  var fn = j.slot ? LBPATH.readPointer().add(0xc).readPointer() : ntw.add(0x488d);
  var f = new NativeFunction(fn, 'uint8', ['pointer', 'pointer', 'pointer', 'pointer', 'pointer'],
                             {abi: 'thiscall', exceptions: 'propagate'});
  var st = Memory.alloc(12), en = Memory.alloc(12), out = Memory.alloc(4), b = Memory.alloc(24);
  st.writeS32(j.x0 << 8); st.add(4).writeS32(j.z0 << 8); st.add(8).writeS32(0);
  en.writeS32(j.x1 << 8); en.add(4).writeS32(j.z1 << 8); en.add(8).writeS32(0);
  out.writePointer(ptr(0));
  for (var i = 0; i < 6; i++) b.add(4 * i).writeS32(0);
  LBTR = []; LBON = true;
  var r;
  try { r = f(LBPATH, st, en, out, b); } finally { LBON = false; }
  if (!out.readPointer().isNull()) vfn(out.readPointer(), 8, 'void', [])(out.readPointer());
  var hl = LBPATH.add(0x50).readPointer(), code = vfn(hl, 0x30, 'uint8', ['pointer', 'pointer']), k = Memory.alloc(4);
  var p = LBPATH.add(8).readPointer(), e = LBPATH.add(0xc).readPointer(), pts = [];
  for (; p.compare(e) < 0; p = p.add(12)) { k.writeU32(0); code(hl, p, k); pts.push([p.readS32() >> 8, p.add(4).readS32() >> 8, k.readU32()]); }
  return {ret: r & 0xff, points: pts, trace: LBTR,
          path: {p38: LBPATH.add(0x38).readU8(), p5c: LBPATH.add(0x5c).readS32(), p60: LBPATH.add(0x60).readS32(),
                 p64: LBPATH.add(0x64).readU8(), p65: LBPATH.add(0x65).readU8(), p68: LBPATH.add(0x68).readS32(),
                 p90: LBPATH.add(0x90).readS32(), p94: LBPATH.add(0x94).readS32()}};
}
"""


_R2JS = ft_r2.js


def js():
    s = _R2JS().replace("var ISO = null;", "var ISO = null;" + EXTRA)
    a = "  if (j.kind === 'heights') return heights(j);"
    return s.replace(a, a + "\n  if (j.kind === 'lbline') return lbline(j);\n  if (j.kind === 'lbcompute') return lbcompute(j);"
                           "\n  if (j.kind === 'lbgrid') return lbgrid(j);"
                           "\n  if (j.kind === 'lblive') return lblive(j);")


def main(argv):
    cmd = argv[1]
    ft_r2.js = js
    try:
        r2 = ft_r2.R2()
    finally:
        ft_r2.js = _R2JS
    try:
        if cmd == "tool":
            r2.post_undo(10, ft_r2.TOOL[int(argv[2])])
            print("tool %s picked" % argv[2])
        elif cmd in ("line", "compute"):
            a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            import time, sc3io
            for px in ((350, 270), (356, 274)):        # a hover makes the held tool's path run its compute once
                sc3io._post(r2.h, 0x200, 0, sc3io._lp(*px))
                time.sleep(0.3)
            j = {"kind": "lb" + cmd, "x0": a[0], "z0": a[1], "x1": b[0], "z1": b[1], "slot": "--slot" in argv}
            r = r2.s.job(j, timeout=120)
            if cmd == "line" or "error" in r:
                for c in r.get("cells", []):
                    print("(%d,%d) water %d h %s id %d" % (c["x"], c["z"], c["water"], c["h"], c["id"]))
                if "error" in r:
                    print(r["error"])
            else:
                print("ret %d path %s" % (r["ret"], json.dumps(r["path"])))
                print("points: " + " ".join("(%d,%d)%s" % (x, z, "" if k == 0x23 else "R" if k == 0x24 else "?%x" % k)
                                            for x, z, k in r["points"]))
                for t in r["trace"]:
                    print("  " + json.dumps(t))
        elif cmd == "tdrag":                    # tdrag NET X0,Z0 X1,Z1: a real posted drag (ft_r2), trace of its last compute
            a, b = nb_drive.xy(argv[3]), nb_drive.xy(argv[4])
            r2.s.job({"kind": "lblive", "on": 1})
            info = r2.drag(int(argv[2]), a, b)
            r = r2.s.job({"kind": "lblive", "on": 0})
            print("drag: %s" % json.dumps(info)[:300])
            last = r.get("last") or {}
            print("last compute %s" % last.get("se"))
            for t in last.get("trace", []):
                print("  " + json.dumps(t))
        elif cmd == "watch":                    # watch SECONDS: trace the last compute the game runs meanwhile
            import time
            r2.s.job({"kind": "lblive", "on": 1})
            time.sleep(float(argv[2]))
            r = r2.s.job({"kind": "lblive", "on": 0})
            last = r.get("last") or {}
            print("last compute %s" % last.get("se"))
            for t in last.get("trace", []):
                print("  " + json.dumps(t))
        elif cmd == "awatch":                   # awatch SECONDS: trace the last approach-road call FUN_100077e7 meanwhile
            import time
            r2.s.job({"kind": "lbappr", "on": 1})
            time.sleep(float(argv[2]))
            r = r2.s.job({"kind": "lbappr", "on": 0})
            for t in r.get("trace", []):
                print("  " + json.dumps(t))
        elif cmd == "grid":                     # grid X0,Z0 X1,Z1 OUT.json
            a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            import time, sc3io
            for px in ((350, 270), (356, 274)):
                sc3io._post(r2.h, 0x200, 0, sc3io._lp(*px))
                time.sleep(0.3)
            out = {"water": [], "h": [], "occ": [], "x0": a[0], "z0": a[1]}
            for z0 in range(a[1], b[1] + 1, 32):
                z1 = min(b[1], z0 + 31)
                r = r2.s.job({"kind": "lbgrid", "x0": a[0], "z0": z0, "x1": b[0], "z1": z1}, timeout=600)
                if "error" in r:
                    raise SystemExit(r["error"])
                out["water"] += r["water"]; out["occ"] += r["occ"]
                out["h"] += r["h"] if z1 == b[1] else r["h"][:-1]
                print("rows %d..%d" % (z0, z1), flush=True)
            json.dump(out, open(argv[4], "w"))
        elif cmd == "batch":                    # batch IN.json OUT.json: [[x0,z0,x1,z1], ...] stock compute each, red count
            todo = json.load(open(argv[2]))
            import time, sc3io
            for px in ((350, 270), (356, 274)):
                sc3io._post(r2.h, 0x200, 0, sc3io._lp(*px))
                time.sleep(0.3)
            res = []
            for i, (x0, z0, x1, z1) in enumerate(todo):
                r = r2.s.job({"kind": "lbcompute", "x0": x0, "z0": z0, "x1": x1, "z1": z1, "slot": False})
                red = [[x, z] for x, z, k in r["points"] if k != 0x23]
                res.append({"d": [x0, z0, x1, z1], "n": len(r["points"]), "red": red})
                if i % 20 == 0:
                    print("[%d/%d] %s red %d" % (i + 1, len(todo), [x0, z0, x1, z1], len(red)), flush=True)
            json.dump(res, open(argv[3], "w"))
        else:
            raise SystemExit(__doc__)
    finally:
        r2.close()


if __name__ == "__main__":
    main(sys.argv)
