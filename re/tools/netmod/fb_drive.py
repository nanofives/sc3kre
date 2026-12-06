#!/usr/bin/env python3
r"""fb_drive.py - game actions the forcebridge tests need beyond nb_drive.py (task forcebridge, 2026-12-06).

SC3_PID picks the instance. No cursor, no focus: the calls run on the game thread from a DispatchMessageA hook on a
private posted message (the nb_drive.py pattern), with Frida exceptions 'propagate'.

  py fb_drive.py demolish X0,Z0 X1,Z1     # the bulldozer's own call: demolition layer (city vt+0x194) vt+0x58(surface
                                          # occupant manager city vt+0x11c, rect6, filter 0, priv 1, free 0, &cost, box)
                                          # (SIMGEOM 0x100134fb, re/analysis/MP_COMMANDS.md "demolish", proven there)
"""
import json
import os
import sys
import time
import ctypes

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import sc3io  # noqa: E402
import sc3pause  # noqa: E402

WM_JOB = 0x8000 + 0x5C9

JS = r"""
var exe = Process.getModuleByName('SC3U.exe').base;
var jobs = [], results = [];
function vfn(obj, off, ret, args) {
  return new NativeFunction(obj.readPointer().add(off).readPointer(), ret, ['pointer'].concat(args),
                            {abi: 'thiscall', exceptions: 'propagate'});
}
function city() { return exe.add(0x4fa86c - 0x400000).readPointer().add(0x48).readPointer(); }
function rect6(v) { var b = Memory.alloc(24); v.forEach(function (x, i) { b.add(4 * i).writeS32(x); }); return b; }
function run(j) {
  if (j.kind === 'demolish') {
    var c = city(), dl = vfn(c, 0x194, 'pointer', [])(c), om = vfn(c, 0x11c, 'pointer', [])(c);
    var cost = Memory.alloc(4), box = Memory.alloc(64);
    cost.writeS32(0);
    for (var b = 0; b < 16; b++) box.add(4 * b).writeU32(0x7fffffff);
    var r = rect6([j.x0 << 8, j.z0 << 8, 0x7fffffff, j.x1 << 8, j.z1 << 8, 0x7fffffff]);
    var f = vfn(dl, 0x58, 'uint8', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32', 'pointer', 'pointer']);
    return {ret: f(dl, om, r, 0, 1, 0, cost, box) & 0xff, cost: cost.readS32()};
  }
  return {error: 'unknown job'};
}
function drain() {
  while (jobs.length) { var j = jobs.shift(); try { results.push(run(j)); } catch (e) { results.push({error: '' + e}); } }
}
Interceptor.attach(Process.getModuleByName('USER32.dll').getExportByName('DispatchMessageA'), {
  onEnter: function (args) { if (args[0].add(4).readU32() === %WM% && jobs.length) drain(); }
});
rpc.exports = {
  queue: function (j) { jobs.push(j); return jobs.length; },
  results: function () { var r = results; results = []; return r; },
};
""".replace("%WM%", str(WM_JOB))


def xy(s):
    a, b = s.split(",")
    return int(a), int(b)


def main(argv):
    if len(argv) < 4 or argv[1] != "demolish":
        print(__doc__)
        return 2
    import frida
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "fb_drive")
    s = frida.attach(pid)
    sc = s.create_script(JS)
    sc.load()
    (x0, z0), (x1, z1) = xy(argv[2]), xy(argv[3])
    sc.exports_sync.queue({"kind": "demolish", "x0": min(x0, x1), "z0": min(z0, z1), "x1": max(x0, x1),
                           "z1": max(z0, z1)})
    hwnd = sc3io.game_hwnd()
    r = None
    for _ in range(300):
        ctypes.windll.user32.PostMessageA(hwnd, WM_JOB, 0, 0)
        time.sleep(0.2)
        got = sc.exports_sync.results()
        if got:
            r = got[0]
            break
    sc.unload()
    s.detach()
    print(json.dumps(r))
    return 0 if r and not r.get("error") else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
