"""lmbuff_valve_probe.py - read-only Frida probe (child lmbuff, round 2026-12-01b): what one agent type adds to the
valves each month, and the month's valve totals.

Based on ports_valve_probe.py. Hooks SIMRCI 0x1002f5af (per-building valve effects; agent type at ecx+0xc) and logs
every AddToSupply 0x10042de6 / AddToDemand 0x10042df2 made while it runs for the chosen type, plus the valve recompute
0x10042e89 (id, supply, demand, cap, value) for 3000/3001/5000/5001/8000/8001. Interceptor reads only, no game calls.
The game must be running (not paused) when it attaches.

  py -3.12 lmbuff_valve_probe.py PID SECONDS OUT.json [--type 18002]
"""
import argparse, json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sc3pause  # noqa: E402
import frida  # noqa: E402

JS = r"""
var m = Process.getModuleByName('SIMRCI.DLL'); var B = m.base.sub(0x10000000);
function A(r){ return B.add(r); }
var IDS = {3000:1,3001:1,5000:1,5001:1,8000:1,8001:1};
var LO = %LO%, HI = %HI%;
Interceptor.attach(A(0x10042e89), {
  onEnter: function(){ var t=this.context.ecx; this.t=t; var id=t.add(8).readU32(); this.id=id; if(!IDS[id]) return;
    this.rec={k:'valve',id:id,supply:t.add(0xc).readS32(),demand:t.add(0x10).readS32(),cap:t.add(0x3c).readU8()}; },
  onLeave: function(){ if(this.rec){ this.rec.value=this.t.add(0x2c).readS32(); send(this.rec);} } });
var cur = null;
Interceptor.attach(A(0x1002f5af), { onEnter: function(){ var at=this.context.ecx.add(0xc).readU32();
    this.set = (at>=LO && at<=HI); if(this.set){ cur={at:at,adds:[]}; } },
  onLeave: function(){ if(this.set){ send({k:'bld',at:cur.at,adds:cur.adds}); cur=null; } } });
Interceptor.attach(A(0x10042de6), { onEnter: function(args){ if(cur){ cur.adds.push(['supply', this.context.ecx.add(8).readU32(), args[0].toInt32()]); } } });
Interceptor.attach(A(0x10042df2), { onEnter: function(args){ if(cur){ cur.adds.push(['demand', this.context.ecx.add(8).readU32(), args[0].toInt32()]); } } });
send({k:'ready', base: B.toString()});
"""


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("pid", type=int); ap.add_argument("secs", type=float); ap.add_argument("out")
    ap.add_argument("--type", default="18002", help="a type id or LO:HI")
    a = ap.parse_args(argv)
    sc3pause.require_running(a.pid)
    sess = frida.attach(a.pid)
    recs = []

    def on(msg, data):
        recs.append(msg["payload"] if msg["type"] == "send" else {"k": "err", "m": str(msg)})
    lo, hi = (a.type.split(":") + [a.type])[:2]
    sc = sess.create_script(JS.replace("%LO%", str(int(lo))).replace("%HI%", str(int(hi))))
    sc.on("message", on)
    sc.load()
    t0 = time.time()
    while time.time() - t0 < a.secs:
        time.sleep(1)
    sc.unload(); sess.detach()
    json.dump(recs, open(a.out, "w"))
    blds = [r for r in recs if r.get("k") == "bld"]
    print(len(recs), "records,", len(blds), "building passes of type", a.type, "->", a.out)
    for b in blds[:3]:
        print("  adds", b["adds"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
