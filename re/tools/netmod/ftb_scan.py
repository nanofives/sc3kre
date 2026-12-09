#!/usr/bin/env python3
r"""ftb_scan.py - stream ftberlin (2026-12-09): occupants and heights per cell, to find flat ground with trees.

SC3_PID = your game.

  py ftb_scan.py scan X0,Z0 X1,Z1 OUT.json   # per cell: 4 corner altitudes (DirtBag vt+0x48), water table (vt+0x50),
                                              # IsWater (vt+0x54), and for each of the 3 layers the network manager
                                              # tests (manager +0x3c/+0x40/+0x44, vt+0x78) the occupant type (vt+0x54),
                                              # FUN_1001a93d id and the vtable's module offset
  py ftb_scan.py sites OUT.json [LEN]         # straight runs of LEN (10) cells on flat dry ground whose cells hold
                                              # only trees (type 5) or nothing, at least half of them trees
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import nb_drive  # noqa: E402
import ft_drive  # noqa: E402

EXTRA = r"""
function scan(j) {
  if (!MGR) return {error: 'manager not known yet'};
  var dirt = MGR.add(0x30).readPointer(), b = Memory.alloc(4), occp = Memory.alloc(4), pt = Memory.alloc(12);
  var alt = vfn(dirt, 0x48, 'void', ['uint32', 'uint32', 'pointer']), wat = vfn(dirt, 0x50, 'void', ['uint32', 'uint32', 'pointer']);
  var isw = vfn(dirt, 0x54, 'uint8', ['uint32', 'uint32']);
  var nx = vfn(dirt, 0xa8, 'uint32', [])(dirt), nz = vfn(dirt, 0xac, 'uint32', [])(dirt);
  var idf = new NativeFunction(ntw.add(0x1a93d), 'uint32', ['pointer'], 'stdcall');
  var lay = [], at = [];
  for (var L = 0; L < 3; L++) { var l = MGR.add(0x3c + 4 * L).readPointer(); lay.push(l); at.push(l.isNull() ? null : vfn(l, 0x78, 'uint8', ['pointer', 'pointer'])); }
  j.x1 = Math.min(j.x1, nx - 1); j.z1 = Math.min(j.z1, nz - 1);
  var cells = [];
  for (var z = j.z0; z <= j.z1; z++) for (var x = j.x0; x <= j.x1; x++) {
    var c = {x: x, z: z, h: [], w: isw(dirt, x, z), o: []};
    for (var k = 0; k < 4; k++) { b.writeU8(0); alt(dirt, x + (k & 1), z + (k >> 1), b); c.h.push(b.readU8()); }
    b.writeU8(0); wat(dirt, x, z, b); c.wt = b.readU8();
    for (var L2 = 0; L2 < 3; L2++) {
      if (!at[L2]) continue;
      pt.writeS32(x << 8); pt.add(4).writeS32(z << 8); pt.add(8).writeS32(0); occp.writePointer(ptr(0));
      if (!at[L2](lay[L2], pt, occp)) continue;
      var o = occp.readPointer(); if (o.isNull()) continue;
      var t = vfn(o, 0x54, 'uint8', [])(o);
      c.o.push([L2, t, idf(o) >>> 0, modname(o.readPointer())]);
      vfn(o, 8, 'uint32', [])(o);
    }
    cells.push(c);
  }
  return {nx: nx, nz: nz, lay: lay.map(function (l) { return l.isNull() ? null : modname(l.readPointer()); }), cells: cells};
}
"""


def js():
    s = ft_drive.js()
    a = "  if (j.kind === 'heights') return heights(j);"
    assert s.count(a) == 1
    s = s.replace(a, a + "\n  if (j.kind === 'scan') return scan(j);")
    return s.replace("var ISO = null;", EXTRA + "var ISO = null;")


def sites(path, ln=10):
    d = json.load(open(path))
    cell = {(c["x"], c["z"]): c for c in d["cells"]}

    def kind(c):
        if c is None or c["w"] or len(set(c["h"])) != 1:
            return None
        if not c["o"]:
            return "e"
        if all(o[1] == 5 for o in c["o"]):
            return "t"
        return None
    out = []
    for (x, z), c in cell.items():
        for dx, dz in ((1, 0), (0, 1)):
            run = [cell.get((x + i * dx, z + i * dz)) for i in range(ln)]
            ks = [kind(r) for r in run]
            if None in ks or ks.count("t") < ln // 2:
                continue
            hs = {r["h"][0] for r in run}
            if len(hs) != 1:
                continue
            out.append((ks.count("t"), x, z, dx, dz, run[0]["h"][0], run[0]["wt"]))
    out.sort(reverse=True)
    for t, x, z, dx, dz, h, wt in out[:60]:
        print("trees %2d  %3d,%3d -> %3d,%3d  ground %d water %d" % (t, x, z, x + (ln - 1) * dx, z + (ln - 1) * dz, h, wt))
    print(len(out), "runs")


def main(argv):
    if argv[1] == "sites":
        return sites(argv[2], int(argv[3]) if len(argv) > 3 else 10)
    if not os.environ.get("SC3_PID", "").strip().isdigit():
        raise SystemExit("set SC3_PID to the pid of YOUR game; refusing to guess")
    nb_drive.JS = js()
    s = nb_drive.Session()
    s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})      # empty retile: the handler hook learns the manager
    (x0, z0), (x1, z1) = nb_drive.xy(argv[2]), nb_drive.xy(argv[3])
    x0, x1, z0, z1 = min(x0, x1), max(x0, x1), min(z0, z1), max(z0, z1)
    boxes = [(bx, bz) for bz in range(z0, z1 + 1, 32) for bx in range(x0, x1 + 1, 32)]
    r = None
    for k, (bx, bz) in enumerate(boxes):   # 32 x 32 per job: a 256 x 32 job never returned (2026-12-09)
        for tries in range(3):   # the game sometimes stops dispatching the job message for minutes: reattach, retry
            try:
                q = s.job({"kind": "scan", "x0": bx, "z0": bz, "x1": min(bx + 31, x1), "z1": min(bz + 31, z1)}, timeout=60)
                break
            except SystemExit as e:
                print("[%d/%d] box %d,%d: %s, retry" % (k + 1, len(boxes), bx, bz, e), flush=True)
                try:
                    s.close()
                except Exception:
                    pass
                s = nb_drive.Session()
                s.job({"kind": "post4", "w": [0x637C0DAB, 0, 0, 0]})
        else:
            raise SystemExit("box %d,%d failed 3 times" % (bx, bz))
        if "error" in q:
            raise SystemExit(q["error"])
        if r is None:
            r = q
        else:
            r["cells"] += q["cells"]
        print("[%d/%d] box %d,%d: %d cells" % (k + 1, len(boxes), bx, bz, len(q["cells"])), flush=True)
    json.dump(r, open(argv[4], "w"))
    print("cells", len(r.get("cells", [])), "layers", r.get("lay"), r.get("error", ""))
    s.close()


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
