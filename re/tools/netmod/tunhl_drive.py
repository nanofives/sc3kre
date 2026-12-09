#!/usr/bin/env python3
r"""tunhl_drive.py - checks for the tunhl stream (round 2026-12-09): the drag highlighter grid after forced
Avenue / Boulevard tunnels. ft_r2.py's Frida session (SC3_PID = your game), plus:

  py tunhl_drive.py hlraw X0,Z0 X1,Z1    # the SIMSPR drag highlighter byte of every cell of the box (low nibble = live,
                                         # high nibble = last drawn, SIMSPR 0x1004b779): counts + the non-zero cells
  py tunhl_drive.py view ZOOM ROT        # city view SetZoomAndRotation (vt+0x6c) to zoom ZOOM (1..4), rotation ROT (0..3)
"""
import json
import sys

import ft_r2
import nb_drive

EXTRA = r"""
function hlraw(j) {
  var g0 = new NativeFunction(ntw.add(0x21b37), 'pointer', [])();
  var g = vfn(g0, 0x8c, 'pointer', [])(g0);
  var rows = g.add(0x6c).readPointer().add(0xc).readPointer().add(0xc).readPointer(), nz = [], n = 0, stale = 0;
  for (var x = j.x0; x <= j.x1; x++) { var r = rows.add(4 * x).readPointer();
    for (var z = j.z0; z <= j.z1; z++) { var v = r.add(z).readU8(); n++;
      if (v) nz.push([x, z, v]); if ((v >> 4) !== (v & 15)) stale++; } }
  return {cells: n, nonzero: nz, stale: stale, dirty: [g.add(0x50).readS32() >> 8, g.add(0x54).readS32() >> 8,
          g.add(0x5c).readS32() >> 8, g.add(0x60).readS32() >> 8], empty: g.add(0x25).readU8()};
}
function view(j) {
  var v = iso(j.iso), a = Memory.alloc(4), b = Memory.alloc(4);
  vfn(v, 0x6c, 'void', ['int32', 'int32', 'uint8'], 1)(v, j.zoom, j.rot, 1);
  vfn(v, 0x68, 'void', ['pointer', 'pointer'])(v, a, b);
  return {iso: '' + v, zoom: a.readS32(), rot: b.readS32()};
}
"""


_base_js = ft_r2.js


def js():
    s = _base_js().replace("var ISO = null;", "var ISO = null;" + EXTRA)
    a = "  if (j.kind === 'heights') return heights(j);"
    return s.replace(a, a + "\n  if (j.kind === 'hlraw') return hlraw(j);\n  if (j.kind === 'view') return view(j);")


def main(argv):
    ft_r2.js = js                       # R2() loads ft_r2.js() into the session: ours adds hlraw / view
    r = ft_r2.R2()
    try:
        if argv[1] == "hlraw":
            a, b = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
            print(json.dumps(r.job({"kind": "hlraw", "x0": a[0], "z0": a[1], "x1": b[0], "z1": b[1]})))
        elif argv[1] == "view":
            print(json.dumps(r.job({"kind": "view", "zoom": int(argv[2]), "rot": int(argv[3]),
                                    "iso": nb_drive.iso_cache()})))
    finally:
        r.close()


if __name__ == "__main__":
    main(sys.argv)
