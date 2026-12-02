"""lmbuff_stockload_probe.py - Frida probe (child lmbuff): a city saved with LMBUFF, loaded with no mods (only the
windowed test DLL sc3winonly.dll) and nothing declared (SC3MODS_DECLARE=0), the way the bare stock exe reads it.

Spawns tree\\Apps\\SC3U.exe suspended, hooks SIMGEOM create-from-key 0x10003731 (the load's first try for every record,
0x100031c7) and logs the landmark keys (group 0x57E, the four Madison ones) with the result; hooks SIMADV 0x1000b32a (City Planner occupant inserted, where an undeclared type faults)
and counts the calls; then the process is left running SECONDS and stopped (its own PID).

  py -3.12 lmbuff_stockload_probe.py TREE INST CITY.sc3 SECONDS
"""
import os, subprocess, sys, time
import frida

JS = r"""
var want = {9619: 1, 9508: 1, 9561: 1, 9580: 1}; var cp = 0;
function th(p, slot){ return new NativeFunction(p.readPointer().add(slot).readPointer(), 'uint32', ['pointer'], 'thiscall'); }
var iv = setInterval(function(){
  var g = Process.findModuleByName('SIMGEOM.DLL'), a = Process.findModuleByName('SIMADV.DLL');
  if (!g || !a) return; clearInterval(iv);
  var G = g.base.sub(0x10000000), A = a.base.sub(0x10000000);
  Interceptor.attach(G.add(0x10003731), { onEnter: function(args){ var k = args[0];
      this.inst = k.add(8).readU32(); this.grp = k.add(4).readU32(); this.out = args[2]; },
    onLeave: function(r){ if (this.grp != 0x57e || !want[this.inst]) return;
      send({create_from_key: this.inst, ok: r.toInt32() & 0xff}); } });
  Interceptor.attach(A.add(0x1000b32a), { onEnter: function(){ cp++; } });
  setInterval(function(){ send({cityplanner_inserted: cp}); }, 5000);
  send({ready: 1});
}, 10);
"""


def main(a):
    tree, inst, city, secs = os.path.abspath(a[0]), os.path.abspath(a[1]), a[2], float(a[3])
    e = dict(os.environ)
    e.update({"SC3MODS_DIR": inst, "SC3MODS_LIST": "sc3winonly.dll", "SC3MODS_MULTI": "1", "SC3MODS_DECLARE": "0"})
    e.pop("SC3MODS_OFF", None)
    apps = os.path.join(tree, "Apps")
    pid = frida.spawn([os.path.join(apps, "SC3U.exe"), os.path.join(tree, "Cities", city)], env=e, cwd=apps)
    print("spawned pid", pid, flush=True)
    s = frida.attach(pid)
    last = {}

    def on(m, d):
        p = m.get("payload", m)
        if isinstance(p, dict) and "cityplanner_inserted" in p:
            last["cp"] = p["cityplanner_inserted"]
        else:
            print(p, flush=True)
    sc = s.create_script(JS); sc.on("message", on); sc.load()
    frida.resume(pid)
    time.sleep(secs)
    alive = subprocess.run(["tasklist", "/FI", "PID eq %d" % pid], capture_output=True, text=True).stdout.count("SC3U") > 0
    print("City Planner occupant-inserted calls: %s; process alive after %d s: %s" % (last.get("cp"), secs, alive), flush=True)
    try:
        sc.unload(); s.detach()
    except Exception:
        pass
    subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
