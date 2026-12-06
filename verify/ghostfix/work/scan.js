(function(){
var st = Process.getModuleByName('SimTransit.dll').base, tl = st.add(0x1fdb8).readPointer();
var W = tl.add(0x14).readS32(), H = tl.add(0x18).readS32();
var rows = tl.add(0x5c).readPointer().add(0xc).readPointer();
function f(x,z){ return rows.add(x*4).readPointer().add(z*2).readU16(); }
var c = city(), om = vfn(c, 0x11c, 'pointer', [])(c), o = Memory.alloc(4), get = vfn(om, 0x7c, 'uint8', ['uint32','uint32','pointer']);
function occ(x,z){ o.writePointer(ptr(0)); return get(om,x,z,o) && !o.readPointer().isNull(); }
var out=[], cx=JX, cz=JZ;
for (var r=0;r<25 && out.length<12;r++) for (var x=cx-r;x<=cx+r;x++) for (var z=cz-r;z<=cz+r;z++) {
  if (Math.max(Math.abs(x-cx),Math.abs(z-cz))!==r || x<1||z<1||x>=W-1||z>=H-1) continue;
  if (occ(x,z)) continue;
  var n=[[x-1,z],[x+1,z],[x,z-1],[x,z+1]], road=0, fl=[];
  for (var i=0;i<4;i++){ var v=f(n[i][0],n[i][1]); fl.push(v.toString(16)); if(!(v&0x10)&&(v&1)) road++; }
  if (road && out.length<12) out.push([x,z,f(x,z).toString(16),fl.join(',')]);
}
return {W:W,H:H,cells:out};
})()
