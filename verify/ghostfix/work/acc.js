(function(){
var t = wcv().add(0x228).readPointer(), chk = vfn(t, 0x50, 'uint8', ['pointer'], 1);
var st = Process.getModuleByName('SimTransit.dll').base, tl = st.add(0x1fdb8).readPointer(), rows = tl.add(0x5c).readPointer().add(0xc).readPointer();
function f(x,z){ return rows.add(x*4).readPointer().add(z*2).readU16(); }
var save = Memory.alloc(12); Memory.copy(save, t.add(0x40), 12);
var p = Memory.alloc(12), out = [];
for (var x = CX-8; x <= CX+8 && out.length < 10; x++) for (var z = CZ-8; z <= CZ+8 && out.length < 10; z++) {
  p.writeS32(x<<8); p.add(4).writeS32(z<<8); p.add(8).writeS32(t.add(0x48).readS32());
  Memory.copy(t.add(0x40), p, 12); t.add(0x38).writeU8(0); t.add(0x39).writeU8(0); t.add(0x3a).writeU8(0);
  chk(t, t.add(0x40));
  if (t.add(0x38).readU8() || t.add(0x39).readU8() || t.add(0x3a).readU8()) continue;
  var links = 0, n = [[x-1,z],[x+1,z],[x,z-1],[x,z+1]];
  for (var i=0;i<4;i++){ var v=f(n[i][0],n[i][1]); if(!(v&0x10)&&(v&1)) links++; }
  if (links === WANT) out.push([x,z]);
}
Memory.copy(t.add(0x40), save, 12);
return out;
})()
