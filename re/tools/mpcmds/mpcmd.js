// mpcmd.js - multiplayer command recorder / replayer (stream mpcmds, round 2026-12-03). Appended to re/tools/mpe1/twin.js
// by re/tools/mpcmds/mpcmds.py; uses twin.js globals (log, exe, getCity, post, rp, vfn, who, modOf, clock, d0, cfg,
// simQueue, simBusy, gameTid). Record format and the table of command classes: re/analysis/MP_COMMANDS.md.
//
// Principle (MP_COMMANDS.md section 2): a command is recorded at the INNERMOST commit call a player action makes, after
// the tool's own checks (CanZone, CheckBudget, CanPlace, the drag filter), with the arguments that call received. The
// replay makes the same call with the same arguments, inside the same bracket the tool used, on a game whose state is
// the same (clock held at a day boundary, sim queue drained: E1/E3). So the replay needs no UI tool, no camera and no
// cursor, and refusals never reach the record (a refused action made no commit call).
//
// Recording: hooks on the commit entries below, game thread only, top level only (a commit reached from inside another
// recorded commit, e.g. a demolish inside a zone placement, is part of the outer command). Records are kept all the
// time once the city runs, tagged with the day offset k (clock+0x4c - d0) and a sequence number.
// Replay: cfg events {day, action:true, steps:[...]} (driver) or rpc mcApply(cmds) (mpstep), applied by a thread timer
// on the game thread outside any Frida callback (mpe2 finding: calls made inside a hook callback do not fire hooks).
'use strict';

const MC = { recs: [], seq: 0, depth: {}, jOn: false, journal: [], hits: {}, results: [], replayByDay: {}, pend: [],
             ui: { tool: null, phase: 0, t0: 0 }, netAsk: null, netAnswers: null, evDone: {}, jUntilTick: false };
// twin.js calls E3.replay / e3OnModule / e3kick / e3stopJournal / e3report: keep those names
const E3 = MC;

function mcMod(n) { return Process.findModuleByName(n); }
function mcRd6(p) { const o = []; for (let i = 0; i < 6; i++) o.push(p.add(4 * i).readS32()); return o; }
function mcWr6(v) { const b = Memory.alloc(24); v.forEach((x, i) => b.add(4 * i).writeS32(x)); return b; }
function mcCellRect(r) { return mcWr6([r[0] << 8, r[1] << 8, 0x7fffffff, r[2] << 8, r[3] << 8, 0x7fffffff]); }
function mcDay() { return clock ? clock.add(0x4c).readU32() - d0 : -1; }
function mcCity() { return getCity(); }
function mcCityObj(off) { const c = mcCity(); return vfn(c, off, 'pointer', [])(c); }
function mcOmIndex(om) {                                   // which occupant manager: surface / underground 1 / 2
  for (const [i, off] of [[0, 0x11c], [1, 0x120], [2, 0x124]]) { try { if (mcCityObj(off).equals(om)) return i; } catch (e) {} }
  return -1;
}
function mcOmByIndex(i) { return mcCityObj([0x11c, 0x120, 0x124][i]); }
function mcZoneIface() {                                   // city vt+0x14c: primary (vtable 0x1004d274) or iface (0x1004d1e0)
  const zl = mcCityObj(0x14c), rci = mcMod('SIMRCI.DLL');
  return zl.readPointer().equals(rci.base.add(0x4d274)) ? zl.add(0x10) : zl;
}

// ------------------------------------------------------------------ journal (the check: same writes, same order)
function mcOccInfo(occ) {
  const r = {};
  try { r.vt = modOf(occ.readPointer()); } catch (e) { return r; }
  try {
    const b = Memory.alloc(24);
    for (let i = 0; i < 6; i++) b.add(4 * i).writeS32(0x7fffffff);
    new NativeFunction(rp(rp(occ).add(0xd0)), 'void', ['pointer', 'pointer'], 'thiscall')(occ, b);
    r.rect = mcRd6(b).map(v => v === 0x7fffffff ? null : v >> 8);
  } catch (e) {}
  try {
    const at = new NativeFunction(rp(rp(occ).add(0x80)), 'pointer', ['pointer'], 'thiscall')(occ);
    const key = new NativeFunction(rp(rp(at).add(0x14)), 'pointer', ['pointer'], 'thiscall')(at);
    r.key = [key.readU32() >>> 0, key.add(4).readU32() >>> 0, key.add(8).readU32() >>> 0].map(x => x.toString(16));
  } catch (e) {}
  return r;
}
function mcJ(kind, tid, data) {
  MC.hits[kind] = (MC.hits[kind] || 0) + 1;
  if (!MC.jOn || MC.journal.length >= 60000) return;
  MC.journal.push([kind, who(tid), mcDay()].concat(data));
}

// ------------------------------------------------------------------ command classes
// rec(args, ctx) -> record fields (or null = do not record); apply(cmd) -> result object. `at` = module + RVA of the
// commit entry that is hooked for recording and called for replay.
const MC_CLASSES = {
  // PlaceZone: zone layer interface vt+0x88 (zoneType, rect6*, int *cost, bool) [CONFIRMED @ SIMRCI 0x1003591f], what the
  // zone tool Apply 0x1000b7d0 calls after CanZone (vt+0x84) and CheckBudget, inside city vt+0x21c / +0x220. Every zone
  // type and DeZone (type 0) go through it.
  zone: {
    mod: 'SIMRCI.DLL', rva: 0x3591f, nargs: 4,
    rec(a) { return { zt: a[0].toUInt32(), rect: mcRd6(a[1]), flag: a[3].toUInt32() & 0xff }; },
    apply(c) {
      const city = mcCity(), zi = mcZoneIface(), cost = Memory.alloc(4); cost.writeU32(0);
      vfn(city, 0x21c, 'uint32', [])(city);
      let r;
      try { r = vfn(zi, 0x88, 'uint8', ['uint32', 'pointer', 'pointer', 'uint32'])(zi, c.zt, mcWr6(c.rect), cost, c.flag) & 0xff; }
      finally { vfn(city, 0x220, 'uint32', [])(city); }
      return { ret: r, cost: cost.readS32() };
    }
  },
  // Demolish: demolition layer (city vt+0x194) vt+0x58 (occupant manager, rect6*, filter, priv, free, int *cost, box*)
  // [RELOCATE.md 2; bulldozer Apply SIMGEOM 0x10008ee8 calls it as (tool+0x88, rect6, 0, 1, 0, &cost, bounds)].
  demolish: {
    mod: 'SIMGEOM.DLL', rva: 0x134fb, nargs: 7,
    rec(a) { return { om: mcOmIndex(a[0]), rect: mcRd6(a[1]), filter: a[2].toUInt32(), priv: a[3].toUInt32() & 0xff, free: a[4].toUInt32() & 0xff }; },
    apply(c) {
      const dl = mcCityObj(0x194), cost = Memory.alloc(4), box = Memory.alloc(24); cost.writeU32(0);
      const f = vfn(dl, 0x58, 'uint8', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32', 'pointer', 'pointer']);
      const r = f(dl, mcOmByIndex(c.om), mcWr6(c.rect), c.filter, c.priv, c.free, cost, box) & 0xff;
      return { ret: r, cost: cost.readS32() };
    }
  },
  // Network drag commit: network manager vt+0xf0 FUN_10014a23 (layer, a1, netType, cost, box*, cells{x<<8,z<<8,y}*,
  // count, a7) [mpe2 E3]. It keeps only the cells the drag highlighter marks (SIMSPR grid low nibble 1, answer code
  // object+0x2c, nb_drive.py), so the record carries each cell's highlight nibble and the code; bridge questions
  // (manager vt+0x140 FUN_10006018(msg, cost), modal) are recorded with the answer given and answered the same on replay.
  net: {
    mod: 'SIMNTWRK.DLL', rva: 0x14a23, nargs: 8,
    rec(a, ctx) {
      const n = a[6].toUInt32(), p = a[5], cells = [];
      for (let k = 0; k < n && k < 8000; k++) cells.push([p.add(12 * k).readS32() >> 8, p.add(12 * k + 4).readS32() >> 8, p.add(12 * k + 8).readS32()]);
      const h = mcHighlighter(), hl = [];
      for (const c of cells) { try { hl.push(h.rows.add(4 * c[0]).readPointer().add(c[1]).readU8() & 0x0f); } catch (e) { hl.push(-1); } }
      MC.netAsk = [];
      return { net: a[2].toUInt32(), cost: a[3].toUInt32(), a1: a[1].toUInt32(), a7: a[7].toUInt32(), cells: cells, hl: hl, hcode: h.g.add(0x2c).readU32(), asks: MC.netAsk };
    },
    apply(c) { return mcNetApply(c); }
  },
  // Building placement: SIMGEOM 0x10006ba6 sc3_geom_place_footprint_region(this = building layer (city vt+0x138),
  // coord{x<<8,z<<8,y}*, key{type,group,instance}*, bounds_out*, cost*, free, kind, doPlace) [CONFIRMED @ 0x10006b02:
  // Place = (coord, key, bounds, cost, free, 0, 1)]. CanPlace calls the same body with doPlace 0: only doPlace 1 is a
  // commit, so only that is recorded. Place does the funds test, site check and commit 0x10007760 itself (RELOCATE.md 1).
  building: {
    mod: 'SIMGEOM.DLL', rva: 0x6ba6, nargs: 7,
    rec(a, ctx) {
      if ((a[6].toUInt32() & 0xff) !== 1) return null;
      const co = a[0], k = a[1];
      return { coord: [co.readS32(), co.add(4).readS32(), co.add(8).readS32()],
               key: [k.readU32() >>> 0, k.add(4).readU32() >>> 0, k.add(8).readU32() >>> 0],
               free: a[4].toUInt32() & 0xff, kind: a[5].toUInt32(), layerVt: modOf(ctx.ecx.readPointer()),
               layerIsCity138: ctx.ecx.equals(mcCityObj(0x138)) };
    },
    apply(c) {
      const bl = mcCityObj(0x138), co = Memory.alloc(12), k = Memory.alloc(12), b = Memory.alloc(24), cost = Memory.alloc(4);
      c.coord.forEach((v, i) => co.add(4 * i).writeS32(v)); c.key.forEach((v, i) => k.add(4 * i).writeU32(v));
      for (let i = 0; i < 6; i++) b.add(4 * i).writeS32(0x7fffffff);
      cost.writeU32(0);
      const f = new NativeFunction(mcMod('SIMGEOM.DLL').base.add(0x6ba6), 'uint8',
        ['pointer', 'pointer', 'pointer', 'pointer', 'pointer', 'uint32', 'uint32', 'uint32'], 'thiscall', { exceptions: 'propagate' });
      const r = f(bl, co, k, b, cost, c.free, c.kind, 1) & 0xff;
      return { ret: r, cost: cost.readS32(), bounds: mcRd6(b) };
    }
  },
  // Terrain-tool clearing: demolition layer vt+0x5c SIMGEOM 0x1001392a (index, rect6*, a2, bool a3, int *cost) - the
  // raise / lower / level tools call it before the DirtBag write as (tool+0x124 or +0x13c, outBounds, 1, 0, &cost)
  // [CONFIRMED @ SIMDIRT 0x10001a5d]. Index meaning [UNCERTAIN] (1..3, from WinCityView vt+0x94); recorded raw.
  demolish_t: {
    mod: 'SIMGEOM.DLL', rva: 0x1392a, nargs: 5,
    rec(a) { return { idx: a[0].toUInt32(), rect: mcRd6(a[1]), a2: a[2].toUInt32(), a3: a[3].toUInt32() & 0xff }; },
    apply(c) {
      const dl = mcCityObj(0x194), cost = Memory.alloc(4); cost.writeU32(0);
      const r = vfn(dl, 0x5c, 'uint8', ['uint32', 'pointer', 'uint32', 'uint32', 'pointer'])(dl, c.idx, mcWr6(c.rect), c.a2, c.a3, cost) & 0xff;
      return { ret: r, cost: cost.readS32() };
    }
  },
  // DirtBag (city vt+0x13c) terrain writes, CodeView names via the community header + 0xc shift (vtname.py):
  // +0x118 RaiseTerrain 0x1000bc90, +0x11c LowerTerrain 0x1000c130, +0x130 PlaceWater 0x1000d040
  // (const bounds&, bounds& out, ulong& cost, uchar), +0x120 LevelTerrain 0x1000c5d0 (const bounds&, uchar h, bounds& out,
  // ulong& cost, uchar). The tools call them after Can* + demolish_t with the Can* output in `out` [CONFIRMED @ SIMDIRT
  // 0x10001a5d raise commit]; `out` is passed in as recorded.
  raise: mcDirtClass(0xbc90, 0x118, false),
  lower: mcDirtClass(0xc130, 0x11c, false),
  water: mcDirtClass(0xd040, 0x130, false),
  level: mcDirtClass(0xc5d0, 0x120, true),
  // Single zone cell write at top level: zone primary +0x3c 0x10032a96 (x, z, BYTE *v) [CONFIRMED, sc3undo.c]. The water
  // tool writes the margin cells with it directly (agent report, SIMDIRT 0x10003220). Nested ones (PlaceZone, network
  // writer) belong to their outer command.
  zonecell: {
    mod: 'SIMRCI.DLL', rva: 0x32a96, nargs: 3,
    rec(a) { return { x: a[0].toInt32(), z: a[1].toInt32(), v: a[2].readU8() }; },
    apply(c) {
      const zl = mcCityObj(0x14c), rci = mcMod('SIMRCI.DLL'), v = Memory.alloc(4); v.writeU8(c.v);
      const prim = zl.readPointer().equals(rci.base.add(0x4d274)) ? zl : zl.sub(0x10);
      new NativeFunction(rci.base.add(0x32a96), 'void', ['pointer', 'int32', 'int32', 'pointer'], 'thiscall', { exceptions: 'propagate' })(prim, c.x, c.z, v);
      return { ret: 1 };
    }
  },
  // Funds moved at top level on the game thread (a tool or mod that charges outside its commit call): budget layer
  // (city vt+0x15c) Withdraw +0x14 0x10008946 / Deposit +0x18 0x100089a8 (ulong) [CV names].
  withdraw: { mod: 'SIMMISC.DLL', rva: 0x8946, nargs: 1, rec(a) { return { amount: a[0].toUInt32() }; },
              apply(c) { const b = mcCityObj(0x15c); return { ret: vfn(b, 0x14, 'uint8', ['uint32'])(b, c.amount) & 0xff }; } },
  deposit:  { mod: 'SIMMISC.DLL', rva: 0x89a8, nargs: 1, rec(a) { return { amount: a[0].toUInt32() }; },
              apply(c) { const b = mcCityObj(0x15c); vfn(b, 0x18, 'void', ['uint32'])(b, c.amount); return { ret: 1 }; } },
  // Trees: flora layer (city vt+0x148) vt+0x58 (coord3*) after vt+0x54 (coord3*, &cost) [CONFIRMED @ SIMGEOM 0x1000b47d].
  // The implementation is in a module resolved at run time (dyn): the hook goes on whatever the flora layer's vt+0x58 is.
  trees: {
    dyn() { const f = mcCityObj(0x148); return rp(rp(f).add(0x58)); }, nargs: 1,
    rec(a) { return { coord: [a[0].readS32(), a[0].add(4).readS32(), a[0].add(8).readS32()] }; },
    apply(c) {
      const f = mcCityObj(0x148), co = Memory.alloc(12); c.coord.forEach((v, i) => co.add(4 * i).writeS32(v));
      return { ret: vfn(f, 0x58, 'uint8', ['pointer'])(f, co) & 0xff };
    }
  },
};
// ---- non-tool commands (budget window, ordinances, petitions, City Properties, menu messages) ----
// Department ids made by SIMADV (agent report: 0x02922a5d, 0x42922a6c, 0xa2963983, 0x62963928, 0x8290f605,
// 0xc290f609; which is which [UNCERTAIN]). A department record carries its id, found by budget vt+0x38.
const MC_DEPTS = [0x02922a5d, 0x42922a6c, 0xa2963983, 0x62963928, 0x8290f605, 0xc290f609];
function mcDept(id) {
  const b = mcCityObj(0x15c), out = Memory.alloc(4); out.writePointer(NULL);
  const ok = vfn(b, 0x38, 'uint8', ['uint32', 'pointer'])(b, id, out) & 0xff;
  return ok ? out.readPointer() : NULL;
}
function mcDeptId(p) { for (const id of MC_DEPTS) { try { if (mcDept(id).equals(p)) return id; } catch (e) {} } return -1; }
Object.assign(MC_CLASSES, {
  // Ordinance on / off: ordinance layer (city vt+0x158) vt+0x1c SetOrdinance(id, bool) SIMMISC 0x1001aa77; the
  // ordinance window calls it with the row's id (SIMUI 0x1000162d). It posts {0xc2c09554, id, on, 0} itself.
  ordinance: { mod: 'SIMMISC.DLL', rva: 0x1aa77, nargs: 2,
    rec(a) { return { id: a[0].toUInt32(), on: a[1].toUInt32() & 0xff }; },
    apply(c) { const o = mcCityObj(0x158); return { ret: vfn(o, 0x1c, 'uint8', ['uint32', 'uint32'])(o, c.id, c.on) & 0xff }; } },
  // Department funding %: cISC3DepartmentBudget vt+0x20 SetFundingPercentage(u8) SIMADV 0x1000c792 (budget window
  // SIMMISC 0x10020ed8). The record names the department by id (budget vt+0x38 GetDepartmentBudget).
  // The 6 departments do not share one vt+0x20 body (p2: the call on 0xa2963983 never reached SIMADV 0x1000c792), so
  // the hooks go on every distinct vt+0x20 target of the departments that exist (dyn, at the first event / rpc mcdyn).
  funding: { dynList() { const t = {}; for (const id of MC_DEPTS) { try { const d = mcDept(id); if (!d.isNull()) t[rp(rp(d).add(0x20)).toString()] = 1; } catch (e) {} }
                         return Object.keys(t).map(x => ptr(x)); }, nargs: 1,
    rec(a, ctx) { return { dept: mcDeptId(ctx.ecx), pct: a[0].toUInt32() & 0xff }; },
    apply(c) { const d = mcDept(c.dept); if (d.isNull()) return { error: 'no dept ' + c.dept };
               return { ret: vfn(d, 0x20, 'uint8', ['uint32'])(d, c.pct) & 0xff }; } },
  // Bond: budget vt+0x5c IssueBond(ulong) SIMMISC 0x10009150 (budget window SIMMISC 0x10025dee cmd 0x3a).
  bond: { mod: 'SIMMISC.DLL', rva: 0x9150, nargs: 1,
    rec(a) { return { amount: a[0].toUInt32() }; },
    apply(c) { const b = mcCityObj(0x15c); return { ret: vfn(b, 0x5c, 'uint8', ['uint32'])(b, c.amount) & 0xff }; } },
  // Tax rate: there is no setter. The budget window's handler SIMMISC 0x10023f42 (win, -, ctrl 0x96..0x98, rate)
  // writes byte budget+0x8c+k*0x88 = rate (k = ctrl-0x96) and calls valve(*(budget+0x88+k*0x88)) vt+0x6c(
  // (float) budget vt+0x50 GetValveModifier(rate)) [CONFIRMED @ SIMMISC 0x10023f42]. Recorded at the handler (only
  // when the rate changes, as the handler only acts then); replayed as those two writes, without the window.
  tax: { mod: 'SIMMISC.DLL', rva: 0x23f42, nargs: 3,
    rec(a, ctx) {
      const ctrl = a[1].toUInt32(), rate = a[2].toUInt32() & 0xff;
      if (ctrl < 0x96 || ctrl > 0x98) return null;
      const bud = ctx.ecx.add(0x14).readPointer();
      if (bud.add(0x8c + (ctrl - 0x96) * 0x88).readU8() === rate) return null;
      return { k: ctrl - 0x96, rate: rate, budIsCity15c: bud.equals(mcCityObj(0x15c)) };
    },
    apply(c) { return mcTaxApply(c.k, c.rate); } },
  // Petition answer (ordinance / deal / reward / business-deal petitions, neighbour deal offers): petitioner manager
  // (city vt+0x1b4) vt+0x24 PetitionerButtonPressed(id, answer) SIMADV 0x1002096a (SIMUI 0x10007c7a, answer 1 = yes).
  petition: { mod: 'SIMADV.DLL', rva: 0x2096a, nargs: 2,
    rec(a) { return { id: a[0].toUInt32(), answer: a[1].toUInt32() }; },
    apply(c) { const p = mcCityObj(0x1b4); return { ret: vfn(p, 0x24, 'uint8', ['uint32', 'uint32'])(p, c.id, c.answer) & 0xff }; } },
  // City Properties flags: city vt+0x94 SetAutoBudgetEnabled(u8) SIMCITY 0x10007cc9, vt+0x9c SetDisastersEnabled(u8)
  // 0x10007d10 (posts {0x373d8ce, en, 0, 0} itself) [CV]. Names / description / style: static only (section 3).
  autobudget: { mod: 'SIMCITY.DLL', rva: 0x7cc9, nargs: 1, rec(a) { return { on: a[0].toUInt32() & 0xff }; },
    apply(c) { const city = mcCity(); vfn(city, 0x94, 'void', ['uint32'])(city, c.on); return { ret: 1 }; } },
  disasters_on: { mod: 'SIMCITY.DLL', rva: 0x7d10, nargs: 1, rec(a) { return { on: a[0].toUInt32() & 0xff }; },
    apply(c) { const city = mcCity(); vfn(city, 0x9c, 'void', ['uint32'])(city, c.on); return { ret: 1 }; } },
  // Posted game messages that are player commands: GZ message server MessagePost (vt+0x10) GZServiceD 0x10003f2a
  // (msg[4]*, bool). Only the ids in MC_MSG are recorded: disasters + parade {0x6373D4E2, type} (SC3U
  // cSC3Cmd*Disaster::Execute 0x00411ed8..0x004125c2), dispatch police / fire / plane {id, x, z} (ExecuteOnMouseUp
  // 0x0041284e / 0x004126be / 0x004129de), Emergency Warning {0x8373D754} (0x00412b23), speed {0xc2684065, s}.
  msg: { mod: 'GZServiceD.dll', rva: 0x3f2a, nargs: 2,
    rec(a) {
      const id = a[0].readU32() >>> 0;
      if (!MC_MSG[id]) return null;
      return { what: MC_MSG[id], m: [id, a[0].add(4).readU32() >>> 0, a[0].add(8).readU32() >>> 0, a[0].add(12).readU32() >>> 0], sync: a[1].toUInt32() & 0xff };
    },
    apply(c) { return { ret: post(c.m[0], c.m[1], c.m[2], c.m[3]) ? 1 : 0 }; } },
});
const MC_MSG = { 0x6373D4E2: 'disaster', 0x0373d622: 'dispatch police', 0x4373d6a0: 'dispatch fire', 0x45356db9: 'dispatch plane',
                 0x8373D754: 'emergency warning', 0xc2684065: 'speed', 0xc2a35d7e: 'pause', 0xc2a35d80: 'resume' };
function mcTaxApply(k, rate) {
  const bud = mcCityObj(0x15c);
  bud.add(0x8c + k * 0x88).writeU8(rate);
  const mod = vfn(bud, 0x50, 'float', ['uint32'])(bud, rate);
  const valve = bud.add(0x88 + k * 0x88).readPointer();
  vfn(valve, 0x6c, 'void', ['float'])(valve, mod);
  return { ret: 1, modifier: mod };
}
function mcDirtClass(rva, slot, level) {
  return {
    mod: 'SIMDIRT.DLL', rva: rva, nargs: level ? 5 : 4,
    rec(a) {
      return level ? { bounds: mcRd6(a[0]), h: a[1].toUInt32() & 0xff, out: mcRd6(a[2]), flag: a[4].toUInt32() & 0xff }
                   : { bounds: mcRd6(a[0]), out: mcRd6(a[1]), flag: a[3].toUInt32() & 0xff };
    },
    apply(c) {
      const db = mcCityObj(0x13c), cost = Memory.alloc(4); cost.writeU32(0);
      const r = level ? vfn(db, slot, 'uint8', ['pointer', 'uint32', 'pointer', 'pointer', 'uint32'])(db, mcWr6(c.bounds), c.h, mcWr6(c.out), cost, c.flag)
                      : vfn(db, slot, 'uint8', ['pointer', 'pointer', 'pointer', 'uint32'])(db, mcWr6(c.bounds), mcWr6(c.out), cost, c.flag);
      return { ret: r & 0xff, cost: cost.readS32() };
    }
  };
}
// dyn classes: hooked once a city exists (rpc mcdyn, or the first event)
function mcHookDyn() {
  for (const k of Object.keys(MC_CLASSES)) {
    const C = MC_CLASSES[k];
    if ((!C.dyn && !C.dynList) || C.hooked) continue;
    try {
      const ats = C.dynList ? C.dynList() : [C.dyn()];
      C.hooked = true; C.at = ats;
      for (const at of ats) mcHookAt(k, at);
    } catch (e) { log('MC dyn ' + k + ' failed ' + e); }
  }
}

function mcHighlighter() {
  const ntw = mcMod('SIMNTWRK.DLL');
  const g0 = new NativeFunction(ntw.base.add(0x21b37), 'pointer', [], 'mscdecl', { exceptions: 'propagate' })();
  const g = vfn(g0, 0x8c, 'pointer', [])(g0);
  return { g: g, rows: g.add(0x6c).readPointer().add(0xc).readPointer().add(0xc).readPointer() };
}
let mcNetMgr = null;
function mcNetManager() {
  if (mcNetMgr) return mcNetMgr;
  const ntw = mcMod('SIMNTWRK.DLL'), city = mcCity();
  for (const off of [0x140, 0x144]) {
    try { const o = vfn(city, off, 'pointer', [])(city); if (!o.isNull() && o.readPointer().equals(ntw.base.add(0x2c7bc))) { mcNetMgr = o; return o; } } catch (e) {}
  }
  return null;
}
function mcNetApply(c) {
  const ntw = mcMod('SIMNTWRK.DLL'), MGR = mcNetManager();
  if (!MGR) return { error: 'no network manager' };
  const n = c.cells.length, buf = Memory.alloc(12 * Math.max(n, 1)), box = Memory.alloc(24);
  for (let k = 0; k < n; k++) { buf.add(12 * k).writeS32(c.cells[k][0] << 8); buf.add(12 * k + 4).writeS32(c.cells[k][1] << 8); buf.add(12 * k + 8).writeS32(c.cells[k][2] || 0); }
  for (let b = 0; b < 6; b++) box.add(4 * b).writeU32(0x7fffffff);
  const f = new NativeFunction(ntw.base.add(0x14a23), 'uint8', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32', 'pointer', 'pointer', 'uint32', 'uint32'],
                               'thiscall', { exceptions: 'propagate' });
  const h = mcHighlighter(), g = h.g, saved = [], code = g.add(0x2c).readU32();
  g.add(0x2c).writeU32(c.hcode);
  for (let k = 0; k < n; k++) {
    const a = h.rows.add(4 * c.cells[k][0]).readPointer().add(c.cells[k][1]);
    saved.push([a, a.readU8()]);
    const v = c.hl ? c.hl[k] : 1;
    if (v >= 0) a.writeU8((a.readU8() & 0xf0) | v);
  }
  // bridge questions: answer from the record, in order (the dialog is modal; nb_drive.py patches the same slot)
  const answers = (c.asks || []).slice(), asked = [];
  const slot = MGR.readPointer().add(0x140), orig = slot.readPointer();
  const cb = new NativeCallback(function (self, msg, cost) {
    // replay: the recorded answer; player-side 'call' (proof driver): c.autoAnswer stands in for the dialog click,
    // and is recorded as the stock hook on 0x10006018 would have (the patched slot means that hook is not reached)
    const ans = answers.length ? answers.shift()[2] : (MC.replaying ? 0 : (c.autoAnswer || 0));
    if (!MC.replaying && MC.netAsk) MC.netAsk.push([msg, cost, ans]);
    asked.push([msg, cost, ans]); return ans;
  }, 'uint8', ['pointer', 'uint32', 'int32'], 'thiscall');
  Memory.protect(slot, 4, 'rw-'); slot.writePointer(cb);
  let r;
  try { r = f(MGR, MGR.add(0x3c).readPointer(), c.a1 || 0, c.net, c.cost, box, buf, n, c.a7 || 0); }
  finally {
    slot.writePointer(orig); Memory.protect(slot, 4, 'r--');
    const hb = [0x7fffffff, 0x7fffffff, 0x7fffffff, -0x80000000, -0x80000000, 0x7fffffff];
    for (let k = saved.length - 1; k >= 0; k--) saved[k][0].writeU8((saved[k][1] & 0x0f) | 0x10);
    g.add(0x2c).writeU32(code);
    for (let k = 0; k < n; k++) {
      hb[0] = Math.min(hb[0], c.cells[k][0] << 8); hb[1] = Math.min(hb[1], c.cells[k][1] << 8);
      hb[3] = Math.max(hb[3], c.cells[k][0] << 8); hb[4] = Math.max(hb[4], c.cells[k][1] << 8);
    }
    if (n) vfn(g, 0x58, 'void', ['pointer'])(g, mcWr6(hb));
  }
  return { ret: r & 0xff, box: mcRd6(box), asked: asked };
}

// generic recorder hook for one class
function mcHookClass(name, m) { mcHookAt(name, m.base.add(MC_CLASSES[name].rva)); }
function mcHookAt(name, at) {
  const C = MC_CLASSES[name];
  Interceptor.attach(at, {
    onEnter(a) {
      const tid = this.threadId;
      const d = MC.depth[tid] || 0;
      MC.depth[tid] = d + 1;
      this.mcTop = d === 0;
      MC.hits['enter ' + name] = (MC.hits['enter ' + name] || 0) + 1;
      if (!this.mcTop || tid !== gameTid || !mcCity() || MC.replaying) return;
      let f = null;
      try { f = C.rec(a, this.context); } catch (e) { f = { recError: '' + e }; }
      if (!f) return;
      this.mcRec = Object.assign({ seq: MC.seq++, day: mcDay(), cls: name }, f);
      MC.recs.push(this.mcRec);
    },
    onLeave(rv) {
      const tid = this.threadId;
      MC.depth[tid] = (MC.depth[tid] || 1) - 1;
      if (this.mcRec) { this.mcRec.ret = rv.toUInt32() & 0xff; if (name === 'net') MC.netAsk = null; }
    }
  });
  log('MC hook ' + name + ' at ' + modOf(at));
}

// ------------------------------------------------------------------ module hooks (twin.js calls e3OnModule)
function e3OnModule(m) {
  const n = m.name.toLowerCase();
  for (const k of Object.keys(MC_CLASSES)) {
    if (MC_CLASSES[k].mod && MC_CLASSES[k].mod.toLowerCase() === n && !MC_CLASSES[k].hooked) { MC_CLASSES[k].hooked = true; mcHookClass(k, m); }
  }
  if (n === 'simspr.dll') {
    Interceptor.attach(m.base.add(0x48a2d), { onEnter(args) { if (!args[1].isNull()) { MC.ui.tool = args[1]; } } });   // SwitchHandler
  }
  if (n === 'simgeom.dll') {
    Interceptor.attach(m.base.add(0xdf50), { onEnter(a) { if (MC.jOn) mcJ('occ+', this.threadId, [mcOccInfo(a[0])]); } });
    Interceptor.attach(m.base.add(0xe2c0), { onEnter(a) { if (MC.jOn) mcJ('occ-', this.threadId, [mcOccInfo(a[0])]); } });
  }
  if (n === 'simrci.dll') {
    Interceptor.attach(m.base.add(0x32a96), { onEnter(a) { if (MC.jOn) { let v = -1; try { v = a[2].readU8(); } catch (e) {} mcJ('zone', this.threadId, [a[0].toInt32(), a[1].toInt32(), v]); } } });
    Interceptor.attach(m.base.add(0x32afa), { onEnter(a) { if (MC.jOn) { let v = -1; try { v = a[4].readU8(); } catch (e) {} mcJ('zonerect', this.threadId, [a[0].toInt32(), a[1].toInt32(), a[2].toInt32(), a[3].toInt32(), v]); } } });
  }
  if (n === 'simmisc.dll') {
    Interceptor.attach(m.base.add(0x8946), { onEnter(a) { if (MC.jOn) mcJ('withdraw', this.threadId, [a[0].toUInt32()]); } });
    Interceptor.attach(m.base.add(0x89a8), { onEnter(a) { if (MC.jOn) mcJ('deposit', this.threadId, [a[0].toUInt32()]); } });
  }
  if (n === 'simntwrk.dll') {
    Interceptor.attach(m.base.add(0x151f1), { onEnter(a) { if (MC.jOn) { let b = []; try { b = mcRd6(a[0]); } catch (e) {} mcJ('retile', this.threadId, [b, a[1].toUInt32()]); } } });
    // bridge question during a recorded net commit: keep (msg, cost, answer)
    Interceptor.attach(m.base.add(0x6018), {
      onEnter(a) { this.q = [a[0].toUInt32(), a[1].toInt32()]; },
      onLeave(rv) { if (MC.netAsk && !MC.replaying) MC.netAsk.push([this.q[0], this.q[1], rv.toUInt32() & 0xff]); }
    });
  }
  if (n === 'simdirt.dll') {                                // terrain writes (sc3undo.c: DirtBag +0x84 / +0x80 / +0x88)
    Interceptor.attach(m.base.add(0x5df0), { onEnter(a) { if (MC.jOn) mcJ('alt', this.threadId, [a[0].toInt32(), a[1].toInt32(), a[2].toUInt32() & 0xff]); } });
    Interceptor.attach(m.base.add(0x5f20), { onEnter(a) { if (MC.jOn) mcJ('altrect', this.threadId, [a[0].toInt32(), a[1].toInt32(), a[2].toInt32(), a[3].toInt32(), a[4].toUInt32() & 0xff]); } });
    Interceptor.attach(m.base.add(0x60d0), { onEnter(a) { if (MC.jOn) mcJ('watertable', this.threadId, [a[0].toInt32(), a[1].toInt32(), a[2].toInt32(), a[3].toInt32(), a[4].toUInt32() & 0xff]); } });
  }
  if (typeof mcOnModuleMore === 'function') mcOnModuleMore(m);
}

// ------------------------------------------------------------------ UI steps (the "player" side of a proof)
// A proof drives game A through the same path a player's click takes (menu command -> tool installed by the city view ->
// tool Apply), with the recorder on; game B gets only the records. Kinds: ui-tool {cmd, apply, rect|rect6, clear}
// (menu command posted, wait until the city view's handler has vt+0x48 == apply, clear +0x38..+0x3a as the mouse-up
// does, call Apply), cmd {c} (apply a record directly), msg {id,a,b,c}, look {rect}.
function mcUiTool(st) {
  const now = Date.now(), U = MC.ui;
  const m = mcMod(st.mod), applyAt = m.base.add(st.apply);
  if (U.phase === 0) { U.tool = null; post(0x025F0A91, st.cmd, 0, 0); U.phase = 1; U.t0 = now; return null; }
  let ok = false;
  try { ok = U.tool && rp(rp(U.tool).add(0x48)).equals(applyAt); } catch (e) {}
  if (!ok) { if (now - U.t0 > 10000) { U.phase = 0; return { error: 'tool never installed', vt: U.tool ? modOf(rp(U.tool)) : null }; } return null; }
  const t = U.tool;
  if (st.set) for (const [off, sz, v] of st.set) { if (sz === 1) t.add(off).writeU8(v); else if (sz === 2) t.add(off).writeU16(v); else t.add(off).writeU32(v); }
  t.add(0x38).writeU8(0); t.add(0x39).writeU8(0); t.add(0x3a).writeU8(0);
  if (st.shoreScan) {                                     // Marina: find a coast cell the shoreline CanPlace accepts
    const site = mcShoreSite(t, st.shoreScan);
    log('MC shore site ' + JSON.stringify(site));
    if (site.error) { U.phase = 0; return { error: site.error }; }
    st.coord = [site.x, site.z]; st.site = site;
  }
  const arg = st.rect6 ? mcWr6(st.rect6) : st.rect ? mcCellRect(st.rect) : st.coord ? mcWr6([st.coord[0] << 8, st.coord[1] << 8, 0x7fffffff, 0, 0, 0]) : ptr(0);
  let argp = arg;
  if (st.argAt) {                                          // level tool: Apply reads the rect from tool+0x40.. (agent report)
    for (let i = 0; i < 6; i++) t.add(st.argAt + 4 * i).writeS32(arg.add(4 * i).readS32());
    argp = t.add(st.argAt);
  }
  let r = -1;
  try { r = new NativeFunction(applyAt, 'uint8', ['pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' })(t, argp) & 0xff; }
  catch (e) { U.phase = 0; return { error: '' + e }; }
  U.phase = 0;
  return { ret: r, vt: modOf(t.readPointer()), cost: t.add(0x34).readS32(), refused: t.add(0x38).readU8(), nofunds: t.add(0x39).readU8() };
}
function mcLook(r) {
  const city = mcCity(), om = vfn(city, 0x11c, 'pointer', [])(city), zi = mcZoneIface();
  const at = new NativeFunction(rp(rp(om).add(0x7c)), 'uint8', ['pointer', 'uint32', 'uint32', 'pointer'], 'thiscall');
  const zget = new NativeFunction(rp(rp(zi).add(0x34)), 'uint8', ['pointer', 'int32', 'int32', 'pointer'], 'thiscall');
  const op = Memory.alloc(4), zb = Memory.alloc(4), rows = [];
  for (let z = r[1]; z <= r[3]; z++) {
    let s = '';
    for (let x = r[0]; x <= r[2]; x++) {
      op.writePointer(NULL); let c = '.';
      if (at(om, x, z, op) && !op.readPointer().isNull()) {
        const vt = modOf(op.readPointer().readPointer());
        c = vt.indexOf('SIMNTWRK') === 0 ? 'n' : vt.indexOf('SIMGEOM') === 0 ? 'b' : 'o';
      }
      zb.writeU32(0); let zv = 0; try { zget(zi, x, z, zb); zv = zb.readU8(); } catch (e) {}
      if (c === '.' && zv) c = zv < 10 ? String(zv) : String.fromCharCode(55 + zv);
      s += c;
    }
    rows.push(s);
  }
  return rows;
}
function mcApplyRecord(c) {
  const C = MC_CLASSES[c.cls];
  if (!C) return { error: 'unknown class ' + c.cls };
  MC.replaying = true;
  try { return C.apply(c); } finally { MC.replaying = false; }
}
// one step; returns a result object when finished, null while waiting
function mcStep(st) {
  if (st.kind === 'look') { const rows = mcLook(st.rect); log('MC look ' + (st.tag || '') + ' ' + rows.join('|')); return { rows: rows }; }
  if (st.kind === 'msg') { post(st.id, st.a || 0, st.b || 0, st.c || 0); return { posted: true }; }
  if (st.kind === 'cmd') return mcApplyRecord(st.c);
  // 'call': the same commit call made as the player-side action (recorder on), for classes with no UI path driven here
  if (st.kind === 'call') {
    const C = MC_CLASSES[st.c.cls];
    if (!C) return { error: 'unknown class ' + st.c.cls };
    if (!st.rec) return C.apply(st.c);
    // a class whose apply does not pass its own record point (tax: recorded at the window handler): record it here
    MC.replaying = true;
    let r; try { r = C.apply(st.c); } finally { MC.replaying = false; }
    MC.recs.push(Object.assign({ seq: MC.seq++, day: mcDay() }, st.c, { ret: r.ret, synthetic: true }));
    return r;
  }
  if (st.kind === 'ui-tool') return mcUiTool(st);
  if (st.kind === 'js') return mcJsStep(st);
  if (st.kind === 'bridge') {                              // player-side road drag over the first crossing found
    const cr = mcFindCrossing(st.maxw || 5, st.fromZ);
    log('MC crossing ' + JSON.stringify(cr));
    if (!cr) return { error: 'no crossing' };
    const c = { cls: 'net', net: st.net || 1, cost: st.cost || 10 * cr.cells.length, a1: 0, a7: 0, hcode: 35, cells: cr.cells,
                hl: cr.cells.map(() => 1), asks: [], autoAnswer: st.answer === undefined ? 1 : st.answer };
    return Object.assign({ crossing: cr }, mcNetApply(c));
  }
  if (st.kind === 'petq') {                                // petitioner manager vt+0x14 GetPetitionerQueueSize (header order)
    const p = mcCityObj(0x1b4);
    return { queue: vfn(p, 0x14, 'uint32', [])(p) };
  }
  if (typeof mcStepMore === 'function') { const r = mcStepMore(st); if (r !== undefined) return r; }
  return { error: 'unknown step kind ' + st.kind };
}
function mcJsStep(st) { return { error: 'no js steps' }; }
// ---- probes for the optional proofs (read-only game calls) ----
function mcIsWater(db, x, z) { return vfn(db, 0x54, 'uint8', ['uint32', 'uint32'])(db, x, z) & 0xff; }   // DirtBag IsWater [CV]
// first straight east-west crossing: land, 2..maxw water cells, land, on one row; returns the road cells over it
function mcFindCrossing(maxw, from) {
  const city = mcCity(), db = mcCityObj(0x13c), om = vfn(city, 0x11c, 'pointer', [])(city);
  const nx = vfn(city, 0xcc, 'uint32', [])(city), nz = vfn(city, 0xd0, 'uint32', [])(city);
  const at = new NativeFunction(rp(rp(om).add(0x7c)), 'uint8', ['pointer', 'uint32', 'uint32', 'pointer'], 'thiscall');
  const op = Memory.alloc(4);
  const empty = (x, z) => { op.writePointer(NULL); return !(at(om, x, z, op) && !op.readPointer().isNull()); };
  for (let z = (from || 4); z < nz - 4; z += 3) {
    for (let x = 2; x < nx - maxw - 4; x++) {
      if (mcIsWater(db, x, z) || !mcIsWater(db, x + 1, z) || !empty(x, z) || !empty(x - 1, z)) continue;
      let w = 1; while (w <= maxw && mcIsWater(db, x + 1 + w, z)) w++;
      if (w < 2 || w > maxw) continue;
      const xe = x + 1 + w;
      if (!empty(xe, z) || !empty(xe + 1, z)) continue;
      const cells = []; for (let k = x - 1; k <= xe + 1; k++) cells.push([k, z, 0]);
      return { z: z, x0: x - 1, x1: xe + 1, water: w, cells: cells };
    }
  }
  return null;
}
// land cells next to water where the shoreline CanPlace (building layer +0x28) passes with the installed tool's key
function mcShoreSite(tool, maxTries) {
  const city = mcCity(), db = mcCityObj(0x13c), bl = mcCityObj(0x138);
  const nx = vfn(city, 0xcc, 'uint32', [])(city), nz = vfn(city, 0xd0, 'uint32', [])(city);
  const can = vfn(bl, 0x28, 'uint8', ['pointer', 'pointer', 'pointer', 'pointer']);
  const co = Memory.alloc(12), b = Memory.alloc(24), cost = Memory.alloc(4);
  let tries = 0;
  for (let z = 2; z < nz - 2; z++) for (let x = 2; x < nx - 2; x++) {
    if (mcIsWater(db, x, z)) continue;
    if (!(mcIsWater(db, x + 1, z) || mcIsWater(db, x - 1, z) || mcIsWater(db, x, z + 1) || mcIsWater(db, x, z - 1))) continue;
    if (++tries > (maxTries || 4000)) return { error: 'no site in ' + tries };
    co.writeS32(x << 8); co.add(4).writeS32(z << 8); co.add(8).writeS32(0x7fffffff);
    for (let i = 0; i < 6; i++) b.add(4 * i).writeS32(0x7fffffff);
    cost.writeU32(0);
    if (can(bl, co, tool.add(0x108), b, cost) & 0xff) return { x: x, z: z, tries: tries, cost: cost.readS32() };
  }
  return { error: 'no site' };
}

// ------------------------------------------------------------------ event runner (twin.js gameTick -> e3kick(ev))
// ev.steps (script, game A) or MC.replayByDay[ev.day] (replay: the records of that day as 'cmd' steps). Runs one step per
// timer tick on the game thread. When done: send {t:'mcdone', day, recs: the records made while the steps ran}.
function e3kick(ev) {
  if (!ev._mc) ev._mc = { state: 0, si: 0, timer: 0, cb: null, recFrom: 0 };
  const S = ev._mc;
  if (S.state === 2) return true;
  if (S.state === 0) {
    let steps = ev.steps;
    if (ev.replay) {
      const r = MC.replayByDay[ev.day];
      if (!r) return false;                                // wait for the record of that day (the clock stays held)
      steps = r.map(c => ({ kind: 'cmd', c: c }));
    }
    S.steps = steps || [];
    mcHookDyn();
    S.state = 1; S.recFrom = MC.recs.length;
    MC.jOn = !!(cfg.mc && cfg.mc.journal); MC.jUntilTick = true;
    if (MC.jOn) mcJ('event', gameTid, [ev.day, S.steps.length]);
    const u = Process.getModuleByName('user32.dll');
    const setTimer = new NativeFunction(u.getExportByName('SetTimer'), 'uint32', ['pointer', 'uint32', 'uint32', 'pointer'], 'stdcall');
    const killTimer = new NativeFunction(u.getExportByName('KillTimer'), 'int32', ['pointer', 'uint32'], 'stdcall');
    S.cb = new NativeCallback(function () {
      if (S.state !== 1) return;
      try {
        while (S.si < S.steps.length) {
          const st = S.steps[S.si];
          let r;
          try { r = mcStep(st); } catch (e) { r = { error: '' + e + ' ' + e.stack }; MC.ui.phase = 0; }
          if (r === null) return;                          // waiting (tool install)
          MC.results.push(Object.assign({ day: ev.day, step: S.si, kind: st.kind, cls: st.c ? st.c.cls : st.cls }, r));
          log('MC step ' + S.si + ' ' + st.kind + (st.c ? ' ' + st.c.cls : '') + ' -> ' + JSON.stringify(r).slice(0, 400));
          S.si++;
        }
      } catch (e) { log('MC timer threw ' + e + ' ' + e.stack); }
      S.state = 2; killTimer(NULL, S.timer);
      const recs = MC.recs.slice(S.recFrom);
      log('MC event day ' + ev.day + ' done, ' + S.steps.length + ' step(s), ' + recs.length + ' record(s)');
      send({ t: 'mcdone', k: ev.day, day: ev.day, recs: recs, replay: !!ev.replay });
    }, 'void', ['pointer', 'uint32', 'uint32', 'uint32'], 'stdcall');
    S.timer = setTimer(NULL, 0, 20, S.cb);
  }
  return false;
}
function e3stopJournal() { if (MC.jOn) { MC.jOn = false; log('MC journal closed, ' + MC.journal.length + ' entries'); } }
function e3report() { return { hits: MC.hits, results: MC.results, recs: MC.recs, journal: MC.journal }; }
// the journal of an event runs until the end of the next game day (deferred retiles, the day's own writes)
function mcHookDayEnd(m) {
  Interceptor.attach(m.base.add(0xaa4d), { onLeave() { if (MC.jUntilTick && MC.jOn && !pendingEvent) { MC.jUntilTick = false; mcJ('dayend', this.threadId, []); MC.jOn = false; log('MC journal paused at day end, ' + MC.journal.length + ' entries'); } } });
}
(function () {
  const sc = Process.findModuleByName('SIMCITY.DLL');
  if (sc) mcHookDayEnd(sc);
  else Process.attachModuleObserver({ onAdded(m) { if (m.name.toLowerCase() === 'simcity.dll') mcHookDayEnd(m); } });
})();
rpc.exports.mcreplay = function (day, cmds) { MC.replayByDay[day] = cmds; log('MC replay day ' + day + ': ' + cmds.length + ' record(s)'); return true; };
rpc.exports.mcrecs = function () { return MC.recs; };
rpc.exports.mcdyn = function () { mcHookDyn(); return true; };
