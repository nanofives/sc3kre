#!/usr/bin/env python3
r"""avbridge_trips.py - read-only: whole paths of the trips that touch a box (stream roadmenu round 3, 2026-12-06).

Same hooks as avdiamond_trips.py (SimTransit.dll, Ghidra VAs):
  FUN_100070d0  route one trip (thiscall); return low byte 1 = arrived [CONFIRMED @ 0x100070d0]
  FUN_10006edd  the density deposit, once per node while an ARRIVED trip's path is popped, same thread; stack args
                (x, z, amount, mask) [CONFIRMED @ 0x10006edd]
Keeps, for up to --keep arrived trips whose deposit sequence touches the box, the whole sequence (all cells, popped
order = destination first, measured on one-way halves in avslope / avdiamond), plus a count of every arrived trip and
of the ones touching the box.

  py -3.12 avbridge_trips.py --box X0,Z0,X1,Z1 --secs 120 --out paths.json [--keep 2000]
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
var B = %BOX%, KEEP = %KEEP%, cur = {}, trips = 0, arrived = 0, touch = 0, kept = [];
function inb(x, z) { return x >= B[0] && x <= B[2] && z >= B[1] && z <= B[3]; }
Interceptor.attach(A(0x100070d0), {
  onEnter: function () { cur[this.threadId] = []; },
  onLeave: function (ret) {
    var p = cur[this.threadId]; delete cur[this.threadId];
    trips++;
    if ((ret.toInt32() & 0xff) === 0 || !p) return;
    arrived++;
    for (var i = 0; i < p.length; i++) if (inb(p[i][0], p[i][1])) { touch++; if (kept.length < KEEP) kept.push(p); break; }
  }
});
Interceptor.attach(A(0x10006edd), {
  onEnter: function (a) {
    var p = cur[this.threadId]; if (!p) return;
    var x = a[0].toInt32(), z = a[1].toInt32(), l = p[p.length - 1];
    if (!l || l[0] !== x || l[1] !== z) p.push([x, z]);
  }
});
rpc.exports = { stats: function () { return {trips: trips, arrived: arrived, touch: touch, kept: kept}; } };
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--box", required=True)
    ap.add_argument("--secs", type=float, default=120)
    ap.add_argument("--keep", type=int, default=2000)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    box = [int(v) for v in a.box.split(",")]
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "avbridge_trips")
    s = frida.attach(pid)
    sc = s.create_script(JS.replace("%BOX%", json.dumps(box)).replace("%KEEP%", str(a.keep)))
    sc.on("message", lambda m, d: print(m, flush=True))
    sc.load()
    t0 = time.time()
    n = 0
    while time.time() - t0 < a.secs:
        time.sleep(min(30, a.secs - (time.time() - t0)))
        st = sc.exports_sync.stats()
        n += 1
        print("[%d] %.0f s: trips %d arrived %d touching the box %d kept %d" % (
            n, time.time() - t0, st["trips"], st["arrived"], st["touch"], len(st["kept"])), flush=True)
    st = sc.exports_sync.stats()
    s.detach()
    st["box"] = box
    st["secs"] = time.time() - t0
    json.dump(st, open(a.out, "w"))
    print("wrote %s" % a.out)


if __name__ == "__main__":
    main()
