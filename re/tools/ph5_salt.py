import frida, sys, json, time
JS = r"""
var exe = Process.getModuleByName('SC3U.exe').base;
var c = exe.add(0xfa86c).readPointer().add(0x48).readPointer();
var p = new NativeFunction(c.readPointer().add(0x16c).readPointer(), 'pointer', ['pointer'], {abi:'thiscall', exceptions:'propagate'})(c);
var sh = p.sub(8).readU8() & 31, rows = p.sub(4).readPointer().add(0xc).readPointer();
var N = parseInt(%N%), out = [], cnt = 0;
for (var x = 0; x < N; x += 2) for (var z = 0; z < N; z += 2) {
  var v = rows.add((x >>> sh) * 4).readPointer().add((z >>> sh) * 4).readU32();
  if ((v >>> 30) & 1) { cnt++; if (cnt % 40 == 0) out.push([x, z]); }
}
send({shift: sh, salt2x2: cnt, sample: out.slice(0, 60)});
"""
s = frida.attach(int(sys.argv[1])); o = []
sc = s.create_script(JS.replace("%N%", sys.argv[2])); sc.on("message", lambda m, d: o.append(m.get("payload", m))); sc.load()
time.sleep(1); print(json.dumps(o)); sc.unload(); s.detach()
