"""lmbuff_bt_probe.py - read-only Frida probe (child lmbuff): the call stack of the valve per-building apply SIMRCI 0x1002f5af
for one agent type (default 14311 Small Park), as module+offset. Game running (not paused).

  py -3.12 lmbuff_bt_probe.py PID SECONDS [TYPE]
"""
import sys, time
import frida

JS = r"""
var m = Process.getModuleByName('SIMRCI.DLL'); var B = m.base.sub(0x10000000); var n = 0;
function nm(p){ var mm = Process.findModuleByAddress(p); return mm ? mm.name + '+0x' + p.sub(mm.base).toString(16) : p.toString(); }
Interceptor.attach(B.add(0x1002f5af), { onEnter: function(args){
    var at = this.context.ecx.add(0xc).readU32(); if (at != %TYPE% || n++ > 2) return;
    send(Thread.backtrace(this.context, Backtracer.ACCURATE).slice(0, 8).map(nm).join(' <- ')); } });
"""


def main(a):
    pid, secs, t = int(a[0]), float(a[1]), (a[2] if len(a) > 2 else "14311")
    s = frida.attach(pid)
    sc = s.create_script(JS.replace("%TYPE%", t))
    sc.on("message", lambda m, d: print(m.get("payload", m)))
    sc.load(); time.sleep(secs); sc.unload(); s.detach()


if __name__ == "__main__":
    main(sys.argv[1:])
