#!/usr/bin/env python3
r"""caphint_drive.py - posted-input driver for the CAPHINT checks (child capacityhint 2026-12-05). No cursor, no focus.

SC3_PID = the game. The tool is armed by the game's own call, on the game thread (a Frida hook on USER32!DispatchMessageA
for a private WM_APP message, as place_direct.py): building layer (city vt+0x138) vt+0x54 DoPlaceBuildingTool(key*,
one-shot 0, free 0), the call sc3resize GHOSTPLACE uses. Then posted WM_MOUSEMOVEs make the tool preview and post its
cost label, and SC3RESIZE_FRAMEDUMP dumps the frame.

  py -3.12 caphint_drive.py tool INST            arm the building tool for key {0x207EDC0E, 0x57E, INST} (hex)
  py -3.12 caphint_drive.py hover X Y            posted moves around client X, Y (virtual), ends on X, Y
  py -3.12 caphint_drive.py key VK               posted key (0x1B Escape)
  py -3.12 caphint_drive.py shot OUT.png         sc3resize frame dump (SC3RESIZE_FRAMEDUMP must be set for the game)
  py -3.12 caphint_drive.py all OUTDIR TAG X Y   every kind below in turn: arm, hover, shot OUTDIR/TAG_<name>.png
"""
import os
import sys
import time

import frida

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sc3io  # noqa: E402
import sc3pause  # noqa: E402

WM_GO = 0x8000 + 0x5C7
KINDS = [("hospital", 0xD1), ("school", 0x1F94), ("college", 0xD6), ("library", 0xF5), ("museum", 0xD4),
         ("police", 0xD2), ("fire", 0xD3), ("jail", 0x1F41), ("coal", 0xCF), ("pump", 0xDC), ("tower", 0xEB),
         ("desal", 0xFA), ("treatment", 0xF4), ("incinerator", 0x2713), ("wte", 0x272D), ("recycling", 0x2714)]

JS = r"""
var exe = Process.getModuleByName('SC3U.exe').base, simcity = Process.getModuleByName('SIMCITY.DLL').base, job = null;
function vfn(obj, off, ret, args) {
  return new NativeFunction(obj.readPointer().add(off).readPointer(), ret, ['pointer'].concat(args),
                            {abi: 'thiscall', exceptions: 'propagate'});
}
Interceptor.attach(Process.getModuleByName('USER32.dll').getExportByName('DispatchMessageA'), {
  onEnter: function (args) {
    if (args[0].add(4).readU32() !== %WM% || job === null) return;
    var j = job; job = null;
    try {
      var c = exe.add(0xfa86c).readPointer().add(0x48).readPointer();
      if (!c.readPointer().equals(simcity.add(0x13260))) throw new Error('no city');
      var bl = vfn(c, 0x138, 'pointer', [])(c);
      var key = Memory.alloc(12); key.writeU32(0x207EDC0E); key.add(4).writeU32(0x57E); key.add(8).writeU32(j);
      vfn(bl, 0x54, 'uint8', ['pointer', 'uint8', 'uint8'])(bl, key, 0, 0);
      send({ok: j});
    } catch (e) { send({err: '' + e}); }
  }
});
rpc.exports = { arm: function (i) { job = i; } };
"""


def arm(h, inst):
    pid = sc3io.game_pid()
    sc3pause.require_running(pid, "arm a tool")
    sess = frida.attach(pid)
    got = []
    sc = sess.create_script(JS.replace("%WM%", str(WM_GO)))
    sc.on("message", lambda m, d: got.append(m.get("payload", m)))
    sc.load()
    sc.exports_sync.arm(inst)
    sc3io._post(h, WM_GO, 0, 0)
    for _ in range(50):
        if got:
            break
        time.sleep(0.1)
    sc.unload()
    sess.detach()
    print("arm 0x%x" % inst, got)
    return got and "ok" in got[0]


def hover(h, x, y):
    for dx, dy in ((-24, -16), (-12, -8), (0, 0)):
        sc3io._post(h, 0x200, 0, sc3io._lp(x + dx, y + dy))
        time.sleep(0.25)
    time.sleep(0.6)


def shot(out):
    pre = os.environ["SC3RESIZE_FRAMEDUMP"]
    tag = os.path.splitext(os.path.basename(out))[0]
    bmp = pre + tag + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    open(pre + "req", "w").write(tag + "\n")
    for _ in range(100):
        if os.path.exists(bmp) and not os.path.exists(pre + "req"):
            break
        time.sleep(0.1)
    time.sleep(0.3)
    from PIL import Image
    Image.open(bmp).save(out)
    os.remove(bmp)
    print("shot", out)


def main(a):
    h = sc3io.game_hwnd(sc3io.game_pid())
    v = a[1]
    if v == "tool":
        arm(h, int(a[2], 16))
    elif v == "hover":
        hover(h, int(a[2]), int(a[3]))
    elif v == "key":
        sc3io.key(h, int(a[2], 0))
        time.sleep(0.5)
    elif v == "shot":
        shot(a[2])
    elif v == "all":
        outdir, tag, x, y = a[2], a[3], int(a[4]), int(a[5])
        only = set(a[6].split(",")) if len(a) > 6 else None
        for name, inst in KINDS:
            if only and name not in only:
                continue
            arm(h, inst)
            time.sleep(0.5)
            hover(h, x, y)
            shot(os.path.join(outdir, "%s_%s.png" % (tag, name)))
        sc3io.key(h, 0x1B)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
