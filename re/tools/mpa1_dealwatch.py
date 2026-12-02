#!/usr/bin/env python3
r"""mpa1_dealwatch.py - log the neighbour-deal offer path and the 4 in-memory neighbour records (mpa1, 2026-12-02).

Attach (sim running, re/tools/sc3pause.py) to SC3_PID and log JSON lines:
  pick   FUN_1001701e(this, kind) -> side chosen for a new offer (low byte; 4 = none)        [SIMMISC]
  offer  sc3_neighbordeal_make_offer 0x100170e6(this, type) -> u8 result
  comp   sc3_neighbordeal_compute_offer 0x1001761c(this, side, type, p3) -> int
  popget FUN_100169bf(this, side) -> population, with the caller (module+offset), first 3 per caller
  recs   the 4 records at mgr + side*0x54 + 0x50: name/mayor (cRZString), population +0x78, +0x7c, land +0x80
Every --every seconds it also prints the records and the day counter.

  py -3.12 re/tools/mpa1_dealwatch.py --secs 600 --out verify/mpa1/<run>.jsonl
"""
import argparse, json, os, sys, time
import frida
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sc3pause  # noqa: E402

JS = r"""
var mm = Process.getModuleByName('SIMMISC.DLL').base;
var mgr = null;
function rel(p) { var m = Process.findModuleByAddress(p); return m ? m.name + '+0x' + p.sub(m.base).toString(16) : p.toString(); }
function rzs(p) {      // cRZString: vptr, then STLport string start/finish
  try { var s = p.add(4).readPointer(), f = p.add(8).readPointer(); var n = f.sub(s).toInt32();
        if (n < 0 || n > 200) return '?' + n; return s.readCString(n); } catch (e) { return '?err'; }
}
function recs() {
  if (!mgr) return null; var out = [];
  for (var i = 0; i < 4; i++) { var r = mgr.add(i * 0x54);
    out.push({side: i, name: rzs(r.add(0x50)), mayor: rzs(r.add(0x64)), pop: r.add(0x78).readU32(),
              cap: r.add(0x7c).readU32(), land: r.add(0x80).readU8(),
              counts: [0,1,2,3,4,5].map(function (k) { return r.add(0x84 + 4 * k).readU32(); })}); }
  return out;
}
var seen = {};
Interceptor.attach(mm.add(0x169bf), { onEnter: function (a) { mgr = this.context.ecx; this.side = a[0].toInt32() & 0xff;
    this.c = rel(this.returnAddress); },
  onLeave: function (r) { var k = this.c; seen[k] = (seen[k] || 0) + 1;
    if (seen[k] <= 3) send({ev: 'popget', side: this.side, pop: r.toUInt32(), caller: k, n: seen[k]}); } });
Interceptor.attach(mm.add(0x1701e), { onEnter: function (a) { mgr = this.context.ecx; this.k = a[0].toInt32() & 0xff; },
  onLeave: function (r) { send({ev: 'pick', kind: this.k, side: r.toInt32() & 0xff}); } });
Interceptor.attach(mm.add(0x170e6), { onEnter: function (a) { mgr = this.context.ecx; this.t = a[0].toInt32() & 0xff;
    this.c = rel(this.returnAddress); },
  onLeave: function (r) { send({ev: 'offer', type: this.t, ret: r.toInt32() & 0xff, caller: this.c}); } });
Interceptor.attach(mm.add(0x1761c), { onEnter: function (a) { mgr = this.context.ecx; this.s = a[0].toInt32() & 0xff;
    this.t = a[1].toInt32() & 0xff; this.c = rel(this.returnAddress); },
  onLeave: function (r) { send({ev: 'comp', side: this.s, type: this.t, ret: r.toInt32(), caller: this.c}); } });
rpc.exports.recs = recs;
rpc.exports.setmgr = function (p) { mgr = ptr(p); return recs(); };
"""


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--secs", type=float, default=600)
    ap.add_argument("--every", type=float, default=30)
    ap.add_argument("--out", required=True)
    a = ap.parse_args(argv)
    pid = int(os.environ["SC3_PID"])
    sc3pause.require_running(pid)
    import popslow_meter
    meter = popslow_meter.Meter(pid) if hasattr(popslow_meter, "Meter") else None
    fh = open(a.out, "a", encoding="utf-8")

    def log(d):
        d["t"] = round(time.time(), 1)
        if meter:
            try:
                s = meter.sample(); d["day"] = s and s.get("days")
            except Exception:   # noqa: BLE001
                pass
        line = json.dumps(d); print(line, flush=True); fh.write(line + "\n"); fh.flush()

    sess = frida.attach(pid)
    sc = sess.create_script(JS)
    sc.on("message", lambda m, _d: log(m["payload"]) if m["type"] == "send" else log({"ev": "err", "m": str(m)[:400]}))
    sc.load()
    t0 = time.time(); last = 0
    try:
        while time.time() - t0 < a.secs:
            time.sleep(1)
            if time.time() - last >= a.every:
                last = time.time(); log({"ev": "recs", "recs": sc.exports_sync.recs()})
    finally:
        log({"ev": "recs", "recs": sc.exports_sync.recs(), "final": True})
        sess.detach()


if __name__ == "__main__":
    main(sys.argv[1:])
