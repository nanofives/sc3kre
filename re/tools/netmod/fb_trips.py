#!/usr/bin/env python3
r"""fb_trips.py - read-only: how do the router's trips go through one cell? (task forcebridge round 2, 2026-12-06)

Frida on SC3_PID, SimTransit.dll, the hooks of avxroad_trips.py:
  FUN_100070d0  route one trip (thiscall); return low byte 1 = arrived [CONFIRMED @ 0x100070d0]
  FUN_10006edd  the density deposit, once per path node of an ARRIVED trip, inside route_trip on the same thread;
                stack args (x, z, amount, mask) [CONFIRMED @ 0x10006edd]
For each arrived trip whose path holds the cell X,Z: the cells before and after it. A step is "along z" when both
neighbours differ from X,Z in z only, "along x" in x only, "turn" when one is along x and the other along z, "end"
when the trip starts or ends there. Masks seen at the cell are counted too.

  py -3.12 fb_trips.py X,Z --secs 300 --out run.json
"""
import argparse
import json
import os
import sys
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import sc3io  # noqa: E402
import sc3pause  # noqa: E402

JS = r"""
var TR = Process.getModuleByName('SimTransit.dll').base;
function A(va) { return TR.add(va - 0x10000000); }
var CX = %CX%, CZ = %CZ%, cur = {}, trips = 0, arrived = 0, through = 0, kinds = {}, masks = {}, samples = [];
Interceptor.attach(A(0x100070d0), {
  onEnter: function () { cur[this.threadId] = []; },
  onLeave: function (ret) {
    var p = cur[this.threadId]; delete cur[this.threadId];
    trips++;
    if ((ret.toInt32() & 0xff) === 0 || !p) return;
    arrived++;
    for (var i = 0; i < p.length; i++) {
      if (p[i][0] !== CX || p[i][1] !== CZ) continue;
      through++;
      masks[p[i][2]] = (masks[p[i][2]] || 0) + 1;
      var a = i > 0 ? p[i - 1] : null, b = i + 1 < p.length ? p[i + 1] : null, k;
      function ax(n) { return n === null ? 'end' : (n[0] === CX && n[1] !== CZ ? 'z' : (n[1] === CZ && n[0] !== CX ? 'x' : 'other')); }
      var A1 = ax(a), B1 = ax(b);
      if (A1 === 'end' || B1 === 'end') k = 'end';
      else if (A1 === B1) k = 'along ' + A1;
      else k = 'turn ' + A1 + '-' + B1;
      kinds[k] = (kinds[k] || 0) + 1;
      if (samples.length < 20) samples.push([a, p[i], b]);
    }
  }
});
Interceptor.attach(A(0x10006edd), {
  onEnter: function (a) {
    var p = cur[this.threadId]; if (!p) return;
    var x = a[0].toInt32(), z = a[1].toInt32(), m = a[3].toInt32();
    if (!p.length || p[p.length - 1][0] !== x || p[p.length - 1][1] !== z) p.push([x, z, m]);
  }
});
rpc.exports = { stats: function () { return {trips: trips, arrived: arrived, through: through, kinds: kinds, masks: masks,
                                             samples: samples}; } };
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cell")
    ap.add_argument("--secs", type=float, default=300)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    cx, cz = (int(v) for v in a.cell.split(","))
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "fb_trips")
    s = frida.attach(pid)
    sc = s.create_script(JS.replace("%CX%", str(cx)).replace("%CZ%", str(cz)))
    sc.load()
    t0 = time.time()
    n = 0
    while time.time() - t0 < a.secs:
        time.sleep(min(30, a.secs - (time.time() - t0)))
        st = sc.exports_sync.stats()
        n += 1
        print("[%d] %.0f s: trips %d arrived %d through (%d,%d) %d %s" % (n, time.time() - t0, st["trips"], st["arrived"],
              cx, cz, st["through"], json.dumps(st["kinds"])), flush=True)
    st = sc.exports_sync.stats()
    s.detach()
    st["cell"] = [cx, cz]
    st["secs"] = time.time() - t0
    json.dump(st, open(a.out, "w"), indent=1)
    print("wrote %s" % a.out)


if __name__ == "__main__":
    main()
