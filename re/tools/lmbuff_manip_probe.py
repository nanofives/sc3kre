"""lmbuff_manip_probe.py - read-only Frida probe (child lmbuff): which agent types the valve layer is asked for a
manipulator (SIMRCI cISC3CityLayer::GetManipulator 0x1002f218, type = agent type vt+0x10), and which types the valve
agent is set to before a building's effects (0x1002f4ed, arg = type). Attach right after launch, before the city loads.

  py -3.12 lmbuff_manip_probe.py PID SECONDS OUT.json
"""
import json, sys, time
import frida

JS = r"""
function hook(){
  var m = Process.findModuleByName('SIMRCI.DLL'); if (!m) return false;
  var B = m.base.sub(0x10000000);
  Interceptor.attach(B.add(0x1002f218), { onEnter: function(args){
      var at = args[0]; var t = -1;
      try { var f = new NativeFunction(at.readPointer().add(0x10).readPointer(), 'uint32', ['pointer'], 'thiscall'); t = f(at); } catch(e) {}
      this.t = t; this.out = args[1]; },
    onLeave: function(r){ var got = 0; try { got = this.out.readPointer().isNull() ? 0 : 1; } catch(e) {}
      send({k:'manip', type:this.t, ret:r.toInt32() & 0xff, got:got}); } });
  Interceptor.attach(B.add(0x1002f4ed), { onEnter: function(args){ send({k:'agent', type:args[0].toInt32()}); } });
  send({k:'ready', base:B.toString()}); return true;
}
var iv = setInterval(function(){ if (hook()) clearInterval(iv); }, 20);
"""


def main(argv):
    pid, secs, out = int(argv[0]), float(argv[1]), argv[2]
    s = frida.attach(pid)
    recs = []
    sc = s.create_script(JS)
    sc.on("message", lambda m, d: recs.append(m["payload"] if m["type"] == "send" else {"k": "err", "m": str(m)}))
    sc.load()
    time.sleep(secs)
    sc.unload(); s.detach()
    json.dump(recs, open(out, "w"))
    man = {}
    for r in recs:
        if r.get("k") == "manip":
            man[r["type"]] = (r["ret"], r["got"])
    ag = sorted({r["type"] for r in recs if r.get("k") == "agent"})
    print("manipulator asked for %d type(s); buff types: %s" % (len(man), sorted((t, v) for t, v in man.items() if 18100 < t < 18200)))
    print("landmark types asked: %s" % sorted((t, v) for t, v in man.items() if 18000 <= t <= 18045))
    print("agent set to %d type(s); buff types %s" % (len(ag), [t for t in ag if 18100 < t < 18200]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
