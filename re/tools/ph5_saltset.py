"""LAB ONLY: set the SIMECO salt bit (bit 30) in memory on a cell box, to test the hint against salt water. Not saved
unless the city is saved (it is never saved in this lab). py saltset.py PID X0 Z0 X1 Z1"""
import frida, sys, json, time
JS = r"""
var exe = Process.getModuleByName('SC3U.exe').base;
var c = exe.add(0xfa86c).readPointer().add(0x48).readPointer();
var p = new NativeFunction(c.readPointer().add(0x16c).readPointer(), 'pointer', ['pointer'], {abi:'thiscall', exceptions:'propagate'})(c);
var sh = p.sub(8).readU8() & 31, rows = p.sub(4).readPointer().add(0xc).readPointer(), n = 0;
for (var x = %X0%; x <= %X1%; x += 2) for (var z = %Z0%; z <= %Z1%; z += 2) {
  var a = rows.add((x >>> sh) * 4).readPointer().add((z >>> sh) * 4);
  a.writeU32((a.readU32() | 0x40000000) >>> 0); n++;
}
send({set: n});
"""
a = sys.argv
js = JS.replace("%X0%", a[2]).replace("%Z0%", a[3]).replace("%X1%", a[4]).replace("%Z1%", a[5])
s = frida.attach(int(a[1])); o = []
sc = s.create_script(js); sc.on("message", lambda m, d: o.append(m.get("payload", m))); sc.load()
time.sleep(1); print(json.dumps(o)); sc.unload(); s.detach()
