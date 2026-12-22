#!/usr/bin/env python3
r"""fb_probe.py - read-only terrain and surface probe for the forcebridge tests (task forcebridge, 2026-12-06).

SC3_PID picks the instance. Reads only: no game action, no cursor.

  py fb_probe.py alt X0,Z0 X1,Z1     # vertex altitude per cell corner (x, z) over the box, '~' marks IsWater cells
  py fb_probe.py line X0,Z0 X1,Z1    # one straight line: x, z, water, alt(x,z), surface occupant class / piece id
  py fb_probe.py under X0,Z0 X1,Z1   # map of the network manager's pipe (+0x40, 'p') and subway (+0x44, 's') layers,
                                     # 'B' both: what validate 0x1000986f refuses to terraform over (round 3)
  py fb_probe.py pipes X0,Z0 X1,Z1   # one JSON line per pipe (+0x40) / subway (+0x44) piece: x, z, layer, piece id, state
                                     # (stream mptrees 2026-12-21: compare the pipe layer between two games)
  py fb_probe.py water X0,Z0 X1,Z1   # "WATER {...}" for the box: buildings (building cells), watered (water layer city vt+0x154,
                                     # SIMUTIL vtable 0x10022944, raster +0x68, what its own test 0x1000df02 reads, 1 bit
                                     # per cell as 0x1000b737), consumers (+0x6c, set at placement by 0x1000dff3)

Calls: city = [SC3U+0xFA86C]+0x48; DirtBag = city vt+0x13c; vt+0x48(x, z, &byte) vertex altitude, vt+0x54(x, z)
IsWater, vt+0xd8(x, z) in bounds (re/analysis/QUERY_ID.md, SIMNTWRK FUN_1001a5b5 / FUN_10016d69). Surface occupant:
city vt+0x11c occupant manager vt+0x7c(x, z, &obj) (nb_drive.py walk).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import sc3io  # noqa: E402
import sc3pause  # noqa: E402

JS = r"""
var exe = Process.getModuleByName('SC3U.exe').base;
function vfn(obj, off, ret, args) {
  return new NativeFunction(obj.readPointer().add(off).readPointer(), ret, ['pointer'].concat(args), 'thiscall');
}
function city() { return exe.add(0x4fa86c - 0x400000).readPointer().add(0x48).readPointer(); }
function modname(p) { var m = Process.findModuleByAddress(p); return m ? m.name + '+0x' + p.sub(m.base).toString(16) : '' + p; }
function netmgr() {          /* city vt+0x140 / +0x144 whose vtable is SIMNTWRK+0x2c7bc (mpcmd.js mcNetManager) */
  var c = city(), ntw = Process.getModuleByName('SIMNTWRK.DLL').base;
  var r = null;
  [0x140, 0x144].forEach(function (off) { if (r) return; try { var o = vfn(c, off, 'pointer', [])(c);
    if (!o.isNull() && o.readPointer().equals(ntw.add(0x2c7bc))) r = o; } catch (e) {} });
  return r;
}
rpc.exports = {
  under: function (x0, z0, x1, z1) {
    var m = netmgr(); if (!m) return null;
    var c = Memory.alloc(12), o = Memory.alloc(4), rows = [];
    for (var z = z0; z <= z1; z++) { var s = '';
      for (var x = x0; x <= x1; x++) { var ch = '.';
        [[0x40, 'p'], [0x44, 's']].forEach(function (L) { var lay = m.add(L[0]).readPointer();
          c.writeS32(x << 8); c.add(4).writeS32(z << 8); c.add(8).writeS32(0); o.writePointer(ptr(0));
          if (vfn(lay, 0x78, 'uint8', ['pointer', 'pointer'])(lay, c, o) && !o.readPointer().isNull()) {
            ch = ch === '.' ? L[1] : 'B'; vfn(o.readPointer(), 8, 'void', [])(o.readPointer()); } });
        s += ch; }
      rows.push(s); }
    return rows;
  },
  pipes: function (x0, z0, x1, z1) {   /* mptrees: piece id + state of each pipe / subway occupant */
    var m = netmgr(); if (!m) return null;
    var c = Memory.alloc(12), o = Memory.alloc(4), out = [];
    for (var z = z0; z <= z1; z++) for (var x = x0; x <= x1; x++)
      [[0x40, 'p'], [0x44, 's']].forEach(function (L) { var lay = m.add(L[0]).readPointer();
        c.writeS32(x << 8); c.add(4).writeS32(z << 8); c.add(8).writeS32(0); o.writePointer(ptr(0));
        if (vfn(lay, 0x78, 'uint8', ['pointer', 'pointer'])(lay, c, o) && !o.readPointer().isNull()) {
          var p = o.readPointer();
          out.push({x: x, z: z, L: L[1], piece: p.add(0x14).readU32() & 0xffff, state: p.add(0x10).readU32() >>> 30});
          vfn(p, 8, 'void', [])(p); } });
    return out;
  },
  water: function (x0, z0, x1, z1) {   /* mptrees */
    var c = city(), w = vfn(c, 0x154, 'pointer', [])(c);
    if (!w.readPointer().equals(Process.getModuleByName('SIMUTIL.DLL').base.add(0x22944))) return null;
    var n = w.add(8).readU16(), wet = w.add(0x68).readPointer(), cons = w.add(0x6c).readPointer();
    var om = vfn(c, 0x11c, 'pointer', [])(c), at = vfn(om, 0x7c, 'uint8', ['uint32', 'uint32', 'pointer']), op = Memory.alloc(4);
    function bit(p, x, z) { return (p.add(((n * z >> 5) + (x >> 5)) * 4).readU32() >>> (x & 31)) & 1; }
    var r = {width: n, buildings: 0, watered: 0, consumers: 0, types: {}};
    for (var z = z0; z <= z1; z++) for (var x = x0; x <= x1; x++) {
      op.writePointer(ptr(0));
      if (at(om, x, z, op) && !op.readPointer().isNull()) {
        var t = vfn(op.readPointer(), 0x54, 'uint8', [])(op.readPointer()); r.types[t] = (r.types[t] || 0) + 1;
        if (t === 1) r.buildings++; }
      r.watered += bit(wet, x, z); r.consumers += bit(cons, x, z); }
    return r;
  },
  probe: function (x0, z0, x1, z1) {
    var c = city(), db = vfn(c, 0x13c, 'pointer', [])(c);
    var alt = vfn(db, 0x48, 'uint8', ['int32', 'int32', 'pointer']), wet = vfn(db, 0x54, 'uint8', ['int32', 'int32']);
    var inb = vfn(db, 0xd8, 'uint8', ['int32', 'int32']);
    var om = vfn(c, 0x11c, 'pointer', [])(c), at = vfn(om, 0x7c, 'uint8', ['uint32', 'uint32', 'pointer']);
    var b = Memory.alloc(4), op = Memory.alloc(4), out = [];
    for (var z = z0; z <= z1; z++) for (var x = x0; x <= x1; x++) {
      var r = {x: x, z: z};
      if (!inb(db, x, z)) { r.out = 1; out.push(r); continue; }
      b.writeU8(0); alt(db, x, z, b); r.a = b.readU8(); r.w = wet(db, x, z);
      op.writePointer(ptr(0));
      if (at(om, x, z, op) && !op.readPointer().isNull()) {
        var o = op.readPointer(); r.cls = modname(o.readPointer());
        try { r.major = vfn(o, 0x54, 'uint8', [])(o); } catch (e) { r.major = -1; }
        if (r.cls.indexOf('SIMNTWRK') === 0) { r.piece = o.add(0x14).readU32() & 0xffff; r.state = o.add(0x10).readU32() >>> 30; }
      }
      out.push(r);
    }
    return out;
  }
};
"""


def xy(s):
    a, b = s.split(",")
    return int(a), int(b)


def main(argv):
    if len(argv) < 4 or argv[1] not in ("alt", "line", "under", "pipes", "water"):
        print(__doc__)
        return 2
    import frida
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "fb_probe")
    s = frida.attach(pid)
    sc = s.create_script(JS)
    sc.load()
    (x0, z0), (x1, z1) = xy(argv[2]), xy(argv[3])
    x0, x1 = min(x0, x1), max(x0, x1)
    z0, z1 = min(z0, z1), max(z0, z1)
    if argv[1] == "under":
        rows = sc.exports_sync.under(x0, z0, x1, z1)
        sc.unload()
        s.detach()
        if rows is None:
            print("network manager not found")
            return 1
        print("x %d..%d" % (x0, x1))
        for z, r in zip(range(z0, z1 + 1), rows):
            print("%5d %s" % (z, r))
        return 0
    if argv[1] == "water":
        out = sc.exports_sync.water(x0, z0, x1, z1)
        sc.unload()
        s.detach()
        print("WATER " + json.dumps(out))
        return 0
    if argv[1] == "pipes":
        out = sc.exports_sync.pipes(x0, z0, x1, z1)
        sc.unload()
        s.detach()
        for r in out or []:
            print(json.dumps(r))
        return 0 if out is not None else 1
    cells = sc.exports_sync.probe(x0, z0, x1, z1)
    sc.unload()
    s.detach()
    if argv[1] == "line":
        for r in cells:
            print(json.dumps(r))
        return 0
    by = {(r["x"], r["z"]): r for r in cells}
    print("      " + " ".join("%3d" % x for x in range(x0, x1 + 1)))
    for z in range(z0, z1 + 1):
        row = []
        for x in range(x0, x1 + 1):
            r = by[(x, z)]
            row.append("  ." if r.get("out") else ("%2d%s" % (r["a"] % 100, "~" if r["w"] else (str(r.get("major", "#"))[-1] if "cls" in r else " "))))
        print("%5d " % z + " ".join(row))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
