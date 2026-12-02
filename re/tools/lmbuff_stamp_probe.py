"""lmbuff_stamp_probe.py - Frida probe (child lmbuff, round 2026-12-01b): what the crime and pollution stamps write for
landmark buildings. Attach right after launch: the stamps run when the layers replay every occupant (SimulationBegin).

Hooks SIMSERV crime stamp 0x10007d35 and SIMECO pollution stamp 0x100095e7 (thiscall(layer, mode, occupant)); for an
occupant whose type (vt+0x88, a getter) is 18000..18045 or a buff type 18111..18195 it follows the stamp's own map writes
(crime: the map object embedded at layer+0x94 (lea, SIMSERV 0x10007ee7); pollution: air at layer+0x58, water +0x74; get vt+0x34(x, z, &v), set vt+0x3c(x, z, &v))
and reports, per stamp, the number of cells written and the delta at the first cell (value after - value before).

  py -3.12 lmbuff_stamp_probe.py PID SECONDS OUT.json
  py -3.12 lmbuff_stamp_probe.py --spawn TREE INST CITY.sc3 SECONDS OUT.json [K=V ...]   start the game under Frida,
      suspended until the hooks are in (sc3wait.launch_game's environment), and stop it (its own PID) at the end
"""
import json, sys, time
import frida

JS = r"""
var cur = null, hooked = {}, last = {};
function th(p, slot){ return new NativeFunction(p.readPointer().add(slot).readPointer(), 'uint32', ['pointer'], 'thiscall'); }
function mapHooks(map, name){
  var vt = map.readPointer(); var g = vt.add(0x34).readPointer(), s = vt.add(0x3c).readPointer();
  var k = g.toString() + s.toString(); if (hooked[k]) return; hooked[k] = 1;
  Interceptor.attach(g, { onEnter: function(a){ this.c = cur; this.x = a[0].toInt32(); this.z = a[1].toInt32(); this.v = a[2]; this.m = this.context.ecx; },
    onLeave: function(){ if (this.c) last[this.m + ':' + this.x + ',' + this.z] = this.v.readS32(); } });
  Interceptor.attach(s, { onEnter: function(a){ if (!cur) return; var m = this.context.ecx.toString(), key = m + ':' + a[0].toInt32() + ',' + a[1].toInt32();
      var nm = cur.maps[m] || '?'; var e = cur.w[nm] = cur.w[nm] || {n: 0};
      var v = a[2].readS32(); e.n++; if (e.first === undefined && last[key] !== undefined) { e.first = v - last[key]; e.at = [a[0].toInt32(), a[1].toInt32()]; } } });
}
function stamp(mod, rva, maps){
  var m = Process.findModuleByName(mod); if (!m) return false; var B = m.base.sub(0x10000000);
  Interceptor.attach(B.add(rva), { onEnter: function(a){
      try {
        var occ = a[1]; var t = th(occ, 0x88)(occ);
        if (!((t >= 18000 && t <= 18045) || (t > 18100 && t < 18200))) return;
        var lay = this.context.ecx; var mm = {};
        for (var i = 0; i < maps.length; i++) { var mp = lay.add(maps[i][0]); mm[mp.toString()] = maps[i][1]; mapHooks(mp, maps[i][1]); }
        cur = {layer: mod, type: t, mode: a[0].toInt32(), maps: mm, w: {}};
        this.on = true;
      } catch (e) { send({err: mod + ' ' + e}); }
    }, onLeave: function(){ if (this.on && cur) { send({stamp: cur.layer, type: cur.type, mode: cur.mode, writes: cur.w}); cur = null; } } });
  return true;
}
var done = {};
var iv = setInterval(function(){
  if (!done.s) done.s = stamp('SIMSERV.DLL', 0x10007d35, [[0x94, 'crime']]);
  if (!done.e) done.e = stamp('SIMECO.DLL', 0x100095e7, [[0x58, 'air'], [0x74, 'water']]);
  if (done.s && done.e) { clearInterval(iv); send({ready: 1}); }
}, 20);
"""


def main(a):
    spawned = None
    if a[0] == "--spawn":
        import os
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import sc3wait
        tree, inst, city, secs, out = os.path.abspath(a[1]), os.path.abspath(a[2]), a[3], float(a[4]), a[5]
        e = dict(os.environ)
        e.update({"SC3MODS_DIR": inst, "SC3MODS_ANYLOAD": "1", "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0",
                  "SC3MODS_LIST": ";".join(m for m in sc3wait.MODS if os.path.exists(os.path.join(inst, m)))})
        e.pop("SC3MODS_OFF", None)
        for kv in a[6:]:
            k, v = kv.split("=", 1); e[k] = v
        apps = os.path.join(tree, "Apps")
        pid = frida.spawn([os.path.join(apps, "SC3U.exe"), os.path.join(tree, "Cities", city)], env=e, cwd=apps)
        spawned = pid
        print("spawned pid", pid, flush=True)
    else:
        pid, secs, out = int(a[0]), float(a[1]), a[2]
    s = frida.attach(pid)
    recs = []
    sc = s.create_script(JS)
    sc.on("message", lambda m, d: recs.append(m["payload"] if m["type"] == "send" else {"err": str(m)}))
    sc.load()
    if spawned:
        frida.resume(spawned)
    time.sleep(secs); sc.unload(); s.detach()
    if spawned:
        import subprocess
        subprocess.run(["taskkill", "/PID", str(spawned), "/F"], capture_output=True)
    json.dump(recs, open(out, "w"), indent=0)
    for r in recs:
        if "stamp" in r or "err" in r:
            print(r)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
