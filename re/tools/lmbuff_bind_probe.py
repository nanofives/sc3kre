"""lmbuff_bind_probe.py - Frida probe (child lmbuff): where a landmark building's sim agent type is bound.
In SIMCITY sc3_simcity_simulate_group 0x1000e93f (thiscall(agentType, obj, group)) for agent types 18000..18045:
QI obj for cISC3Occupant (0xc14f8955, vt+0), read the occupant's exemplar type (occupant vt+0x88), the object and
occupant pointers, and the offsets inside the first 0x200 bytes of obj and of the occupant that hold the agentType
pointer. Calls: QI and two getters (read-only). Game running.

  py -3.12 lmbuff_bind_probe.py PID SECONDS
"""
import sys, time
import frida

JS = r"""
var m = Process.getModuleByName('SIMCITY.DLL'); var B = m.base.sub(0x10000000); var seen = {};
function th(p, slot, ret, args){ return new NativeFunction(p.readPointer().add(slot).readPointer(), ret, ['pointer'].concat(args), 'thiscall'); }
function scan(p, v){ var o = []; for (var i = 0; i < 0x200; i += 4) { try { if (p.add(i).readPointer().equals(v)) o.push('0x' + i.toString(16)); } catch(e) { break; } } return o; }
Interceptor.attach(B.add(0x1000e93f), { onEnter: function(args){
    try {
      var at = this.context.ecx; var t = th(at, 0x10, 'uint32', [])(at);
      if (t < 18000 || t > 18045 || seen[t]) return; seen[t] = 1;
      var obj = args[0]; var out = Memory.alloc(4); out.writePointer(ptr(0));
      var ok = th(obj, 0, 'uint8', ['uint32', 'pointer'])(obj, 0xc14f8955, out);
      var occ = out.readPointer(); var et = -1;
      if (ok && !occ.isNull()) et = th(occ, 0x88, 'uint32', [])(occ);
      var attr = occ.isNull() ? ptr(0) : occ.add(4).readPointer();
      send({attr30: attr.isNull() ? '' : attr.add(0x30).readPointer().toString(), attr_in: attr.isNull() ? [] : scan(attr, at), agent_type: t, agent: at.toString(), obj: obj.toString(), occ: occ.toString(), exemplar_type: et,
            in_obj: scan(obj, at), in_occ: occ.isNull() ? [] : scan(occ, at), obj_vt: obj.readPointer().toString(),
            occ_vt: occ.isNull() ? '' : occ.readPointer().toString()});
      if (ok && !occ.isNull()) th(occ, 8, 'uint32', [])(occ);   /* Release the QI reference */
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
