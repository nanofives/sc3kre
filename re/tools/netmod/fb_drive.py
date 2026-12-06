#!/usr/bin/env python3
r"""fb_drive.py - game actions the forcebridge tests need beyond nb_drive.py (task forcebridge, 2026-12-06).

SC3_PID picks the instance. No cursor, no focus: the calls run on the game thread from a DispatchMessageA hook on a
private posted message (the nb_drive.py pattern), with Frida exceptions 'propagate'.

  py fb_drive.py demolish X0,Z0 X1,Z1     # the bulldozer's own call: demolition layer (city vt+0x194) vt+0x58(surface
                                          # occupant manager city vt+0x11c, rect6, filter 0, priv 1, free 0, &cost, box)
                                          # (SIMGEOM 0x100134fb, re/analysis/MP_COMMANDS.md "demolish", proven there);
                                          # --pipes / --subway: the underground occupant managers city vt+0x120 / +0x124
  py fb_drive.py dezone X0,Z0 X1,Z1       # the zone tool's own call with zone type 0 (DeZone): SIMRCI zone iface vt+0x88
                                          # inside city vt+0x21c / +0x220 (re/analysis/MP_COMMANDS.md "zone", proven there)
  py fb_drive.py gzdrag PX0,PY0 PX1,PY1 [--real-ask]   # --real-ask: leave the game's dialogs to the game (FB_SHOT=<png>
                                          # dumps a frame while one is up, then a posted click on
                                          # its OK, FB_OK=x,y, default 500,354, closes it).
                                          # a left drag in client pixels as the engine's own GZ events (window manager
                                          # SC3U 0x004703a7 -> vt+0x64, {type, x, y, flags}: 11 move, 7 down, 11 moves
                                          # with 0x10, 9 up; the sc3undo SC3UNDO_TEST drag), so the held tool's Apply runs
                                          # as for a player drag. Straight: a pixel slope of +-1/2 follows one cell axis.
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
    var c = city(), dl = vfn(c, 0x194, 'pointer', [])(c), om = vfn(c, j.om || 0x11c, 'pointer', [])(c);
    var cost = Memory.alloc(4), box = Memory.alloc(64);
    cost.writeS32(0);
    for (var b = 0; b < 16; b++) box.add(4 * b).writeU32(0x7fffffff);
    var r = rect6([j.x0 << 8, j.z0 << 8, 0x7fffffff, j.x1 << 8, j.z1 << 8, 0x7fffffff]);
    var f = vfn(dl, 0x58, 'uint8', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32', 'pointer', 'pointer']);
    return {ret: f(dl, om, r, 0, 1, 0, cost, box) & 0xff, cost: cost.readS32()};
  }
  if (j.kind === 'dezone') {   /* zone iface vt+0x88(zt 0 = DeZone, rect6, &cost, flag) inside city vt+0x21c / +0x220 */
    var c2 = city(), zl = vfn(c2, 0x14c, 'pointer', [])(c2);
    var rci = Process.getModuleByName('SIMRCI.DLL').base;
    var zi = zl.readPointer().equals(rci.add(0x4d274)) ? zl.add(0x10) : zl;
    var cost2 = Memory.alloc(4); cost2.writeU32(0);
    var r2 = rect6([j.x0 << 8, j.z0 << 8, 0x7fffffff, j.x1 << 8, j.z1 << 8, 0x7fffffff]), rv;
    vfn(c2, 0x21c, 'uint32', [])(c2);
    try { rv = vfn(zi, 0x88, 'uint8', ['uint32', 'pointer', 'pointer', 'uint32'])(zi, 0, r2, cost2, 1) & 0xff; }
    finally { vfn(c2, 0x220, 'uint32', [])(c2); }
    return {ret: rv, cost: cost2.readS32()};
  }
  if (j.kind === 'gz') {
    var wm = new NativeFunction(exe.add(0x703A7), 'pointer', [], {abi: 'mscdecl', exceptions: 'propagate'})();
    var ev = Memory.alloc(16);
    ev.writeU32(j.t); ev.add(4).writeS32(j.x); ev.add(8).writeS32(j.y); ev.add(12).writeU32(j.f);
    var asked = [], slot = null, orig = null;
    if (j.t === 9 && !j.real) {   /* the mouse-up runs the tool's Apply: answer the bridge cost question (vt+0x140) Yes, as nb_drive */
      slot = Process.getModuleByName('SIMNTWRK.DLL').base.add(0x2c7bc + 0x140); orig = slot.readPointer();
      var cb = new NativeCallback(function (self, msg, cost) {
        asked.push([msg, cost]); return (msg === 0x28b || msg === 0x2d2) ? 1 : 0;
      }, 'uint8', ['pointer', 'uint32', 'int32'], 'thiscall');
      Memory.protect(slot, 4, 'rw-'); slot.writePointer(cb);
    }
    try { vfn(wm, 0x64, 'int', ['pointer'])(wm, ev); }
    finally { if (slot) { slot.writePointer(orig); Memory.protect(slot, 4, 'r--'); } }
    return {ok: 1, asked: asked};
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


def run_jobs(sc, hwnd, jobs, gap=0.0):
    out = []
    for j in jobs:
        sc.exports_sync.queue(j)
        r = None
        for _ in range(300):
            ctypes.windll.user32.PostMessageA(hwnd, WM_JOB, 0, 0)
            time.sleep(0.05)
            got = sc.exports_sync.results()
            if got:
                r = got[0]
                break
        out.append(r)
        if gap:
            time.sleep(gap)
    return out


def main(argv):
    if len(argv) < 4 or argv[1] not in ("demolish", "dezone", "gzdrag"):
        print(__doc__)
        return 2
    import frida
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "fb_drive")
    s = frida.attach(pid)
    sc = s.create_script(JS)
    sc.load()
    hwnd = sc3io.game_hwnd()
    (x0, z0), (x1, z1) = xy(argv[2]), xy(argv[3])
    if argv[1] in ("demolish", "dezone"):
        jobs = [{"kind": argv[1], "x0": min(x0, x1), "z0": min(z0, z1), "x1": max(x0, x1), "z1": max(z0, z1),
                 "om": {"--pipes": 0x120, "--subway": 0x124}.get(argv[4] if len(argv) > 4 else "", 0x11c)}]
        r = run_jobs(sc, hwnd, jobs)[0]
    else:
        jobs = [{"kind": "gz", "t": 11, "x": x0, "y": z0, "f": 0}, {"kind": "gz", "t": 7, "x": x0, "y": z0, "f": 0x10}]
        for k in range(1, 7):
            jobs.append({"kind": "gz", "t": 11, "x": x0 + (x1 - x0) * k // 6, "y": z0 + (z1 - z0) * k // 6, "f": 0x10})
        jobs.append({"kind": "gz", "t": 9, "x": x1, "y": z1, "f": 0, "real": "--real-ask" in argv})
        if "--real-ask" in argv:      # the game's own dialog stays up (modal): frame-dump it, then close it with Enter
            import subprocess
            rs = run_jobs(sc, hwnd, jobs[:-1], gap=0.12)
            sc.exports_sync.queue(jobs[-1])
            ctypes.windll.user32.PostMessageA(hwnd, WM_JOB, 0, 0)
            time.sleep(3)
            if os.environ.get("FB_SHOT"):
                subprocess.run([sys.executable, os.path.join(HERE, "np_drive.py"), "shot", os.environ["FB_SHOT"]])
            ok = [int(v) for v in os.environ.get("FB_OK", "500,354").split(",")]
            for _ in range(20):           # close first: the script's RPC waits while the job sits in the modal loop
                sc3io.click(hwnd, ok[0], ok[1])   # posted click on the dialog's OK (Enter does not close it)
                time.sleep(1.0)
                got = sc.exports_sync.results()
                if got:
                    rs.append(got[0])
                    break
        else:
            rs = run_jobs(sc, hwnd, jobs, gap=0.12)
        r = {"steps": len(rs), "ok": all(x and x.get("ok") for x in rs), "asked": (rs[-1] or {}).get("asked"),
             "errors": [x for x in rs if not x or x.get("error")]}
    sc.unload()
    s.detach()
    print(json.dumps(r))
    return 0 if r and not r.get("error") and not r.get("errors") else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
