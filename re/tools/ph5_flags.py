import frida, sys, json
JS = r"""
var st = Process.getModuleByName('SimTransit.dll').base;
var T = st.add(0x1fdb8).readPointer(); var W = T.add(0x14).readS32(), H = T.add(0x18).readS32();
var rows = T.add(0x5c).readPointer().add(0xc).readPointer();
function f(x,z){ return rows.add(x*4).readPointer().add(z*2).readU16(); }
var cand=[], rs=[];
for (var x=1;x<W-1;x++) for (var z=1;z<H-1;z++) {
  var c=f(x,z);
  if ((c&0x3c)==0x3c) rs.push([x,z]);
  if (c & 0x1d) continue;               // free-ish cell: no road/rail/subway/station
  var r=0,s=0, n=[[x-1,z],[x+1,z],[x,z-1],[x,z+1]];
  for (var i=0;i<4;i++){ var g=f(n[i][0],n[i][1]); if(!(g&0x10)&&(g&4)) r=1; if(!(g&0x10)&&(g&8)) s=1; }
  if (r&&s) cand.push([x,z]);
}
send({W:W,H:H,rs:rs.slice(0,40),nrs:rs.length,cand:cand.slice(0,60),ncand:cand.length});
"""
s = frida.attach(int(sys.argv[1])); sc = s.create_script(JS); out=[]
sc.on("message", lambda m,d: out.append(m.get("payload", m))); sc.load()
import time; time.sleep(1); print(json.dumps(out)); sc.unload(); s.detach()
