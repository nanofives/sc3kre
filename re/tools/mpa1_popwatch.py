#!/usr/bin/env python3
r"""mpa1_popwatch.py - find who writes a neighbour's population (mgr + side*0x54 + 0x78) with a hardware write
watchpoint on every thread (Frida), and log the caller of the offer side-pick FUN_1001701e (mpa1, 2026-12-02).

mgr comes from FUN_100169bf / FUN_1001701e's ecx (the deals manager); the watchpoint is armed on side --side.
Each hit logs pc (module+offset), the old / new value, a backtrace, then re-arms (up to --hits).
  py -3.12 re/tools/mpa1_popwatch.py --secs 400 --out verify/mpa1/popwatch.jsonl
"""
import argparse, json, os, sys, time
import frida
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sc3pause  # noqa: E402

JS = r"""
var mm = Process.getModuleByName('SIMMISC.DLL').base;
var mgr = null, armed = false, hits = 0, MAXH = %d, SIDE = %d, addr = null, last = 0;
function rel(p) { var m = Process.findModuleByAddress(p); return m ? m.name + '+0x' + p.sub(m.base).toString(16) : p.toString(); }
function arm() {
  Process.enumerateThreads().forEach(function (t) { try { t.setHardwareWatchpoint(0, addr, 4, 'w'); } catch (e) {} });
  armed = true;
}
function disarm() {
  Process.enumerateThreads().forEach(function (t) { try { t.unsetHardwareWatchpoint(0); } catch (e) {} });
  armed = false;
}
Process.setExceptionHandler(function (ex) {
  if (!armed || !addr || (ex.type !== 'single-step' && ex.type !== 'breakpoint')) return false;   // never swallow others
  var v = addr.readU32();
  var bt = Thread.backtrace(ex.context, Backtracer.FUZZY).slice(0, 8).map(rel);
  send({ev: 'write', type: ex.type, pc: rel(ex.address), val: v, old: last, bt: bt,
        regs: {eax: ex.context.eax.toString(), ecx: ex.context.ecx.toString(), esi: ex.context.esi.toString()}});
  last = v; hits++;
  disarm();
  if (hits < MAXH) setTimeout(arm, 50);
  return true;
});
var pickseen = {};
Interceptor.attach(mm.add(0x1701e), { onEnter: function (a) {
    if (!mgr) { mgr = this.context.ecx; addr = mgr.add(SIDE * 0x54 + 0x78); last = addr.readU32();
                send({ev: 'mgr', mgr: mgr.toString(), pop: last}); arm(); }
    var c = rel(this.returnAddress); pickseen[c] = (pickseen[c] || 0) + 1;
    if (pickseen[c] <= 2) send({ev: 'pickcaller', caller: c, bt: Thread.backtrace(this.context, Backtracer.FUZZY).slice(0, 6).map(rel)}); } });
rpc.exports.pops = function () { if (!mgr) return null; var o = []; for (var i = 0; i < 4; i++) o.push(mgr.add(i * 0x54 + 0x78).readU32()); return o; };
rpc.exports.stop = function () { disarm(); return hits; };
"""


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--secs", type=float, default=400)
    ap.add_argument("--side", type=int, default=0)
    ap.add_argument("--hits", type=int, default=6)
    ap.add_argument("--out", required=True)
    a = ap.parse_args(argv)
    pid = int(os.environ["SC3_PID"])
    sc3pause.require_running(pid)
    import popslow_meter
    meter = popslow_meter.Meter(pid)
    fh = open(a.out, "a", encoding="utf-8")

    def log(d):
        d["t"] = round(time.time(), 1)
        try:
            s = meter.sample(); d["day"] = s and s.get("days")
        except Exception:   # noqa: BLE001
            pass
        line = json.dumps(d); print(line, flush=True); fh.write(line + "\n"); fh.flush()

    sess = frida.attach(pid)
    sc = sess.create_script(JS % (a.hits, a.side))
    sc.on("message", lambda m, _d: log(m["payload"]) if m["type"] == "send" else log({"ev": "err", "m": str(m)[:600]}))
    sc.load()
    t0 = time.time(); last = 0
    try:
        while time.time() - t0 < a.secs:
            time.sleep(1)
            if time.time() - last >= 60:
                last = time.time(); log({"ev": "pops", "pops": sc.exports_sync.pops()})
    finally:
        log({"ev": "end", "hits": sc.exports_sync.stop(), "pops": sc.exports_sync.pops()})
        sess.detach()


if __name__ == "__main__":
    main(sys.argv[1:])
