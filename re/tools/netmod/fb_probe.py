#!/usr/bin/env python3
r"""fb_probe.py - read-only terrain and surface probe for the forcebridge tests (task forcebridge, 2026-12-06).

SC3_PID picks the instance. Reads only: no game action, no cursor.

  py fb_probe.py alt X0,Z0 X1,Z1     # vertex altitude per cell corner (x, z) over the box, '~' marks IsWater cells
  py fb_probe.py line X0,Z0 X1,Z1    # one straight line: x, z, water, alt(x,z), surface occupant class / piece id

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
rpc.exports = {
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
    if len(argv) < 4 or argv[1] not in ("alt", "line"):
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
