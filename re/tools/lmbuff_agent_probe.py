"""lmbuff_agent_probe.py - read-only Frida probe (child lmbuff): for landmark occupants, the type their exemplar gives
(occupant +4 = attrib, attrib +8) against the agent type the simulation runs them under (SIMCITY sc3_simcity_simulate_group
0x1000e93f: thiscall(agentType, occupant, group); agentType vt+0x10 = its type id). Game running.

  py -3.12 lmbuff_agent_probe.py PID SECONDS
"""
import sys, time
import frida

JS = r"""
var m = Process.getModuleByName('SIMCITY.DLL'); var B = m.base.sub(0x10000000); var seen = {};
Interceptor.attach(B.add(0x1000e93f), { onEnter: function(args){
    try {
      var at = this.context.ecx;
      var f = new NativeFunction(at.readPointer().add(0x10).readPointer(), 'uint32', ['pointer'], 'thiscall');
      var a = f(at); var k = a + '/' + args[1].toInt32();
      if (seen[k]) return; seen[k] = 1;
      send({agent_type: a, group: args[1].toInt32()});
    } catch (e) { send({err: '' + e}); }
  } });
"""


def main(a):
    pid, secs = int(a[0]), float(a[1])
    s = frida.attach(pid)
    sc = s.create_script(JS)
    sc.on("message", lambda m, d: print(m.get("payload", m)))
    sc.load(); time.sleep(secs); sc.unload(); s.detach()


if __name__ == "__main__":
    main(sys.argv[1:])
