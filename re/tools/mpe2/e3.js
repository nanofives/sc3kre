// e3.js - experiment E3 (stream mpe2, 2026-12-03): one map action applied through the game's own tool path while the
// clock is held and the sim queue is drained, in pinned twin games. Appended to twin.js by twin.py --actions. Uses
// twin.js globals (log, exe, getCity, post, rp, vfn, who, simTid, gameTid, clock, d0, cfg).
//
// Steps (cfg.e3.steps, run in order on the game thread inside one clock hold):
//   zone     {cmd, rect:[x0,z0,x1,z1]}  post the zone tool's menu command {0x025F0A91, cmd} (MenuItem.INI, e.g.
//            0x10003101 Res Low), wait until the city view installs the tool (SwitchHandler SIMSPR 0x10048a2d) and
//            its vt+0x48 is the zone tool Apply SIMRCI 0x1000b7d0, then call Apply(rect6). Apply itself does what a
//            mouse-up does: CanZone (zone iface vt+0x84), SimHiddenPause, PlaceZone (vt+0x88), SimHiddenUnpause
//            [CONFIRMED @ SIMRCI 0x1000b7d0].
//   bulldoze {cmd, rect}             the same with the Demolish command (0x10002006) and the bulldozer tool, vtable
//            SIMGEOM 0x10029458, Apply +0x48 = 0x10008ee8: demolition layer vt+0x48 check then vt+0x58 Demolish
//            (om, rect6, 0, 1, 0, &cost, bounds) [CONFIRMED @ SIMGEOM 0x10008ee8].
//   road     {net, cells:[[x,z],..], cost}  network manager vt+0xf0 FUN_10014a23, the call the road tool's drag
//            sends (nb_drive.py build: the cells are marked in the drag highlighter, which vt+0xf0 filters on).
//   probe    {}                     no write: dumps surface occupancy, zone byte and network cells (for picking cells)
// rect6 = {x0<<8, z0<<8, 0x7fffffff, x1<<8, z1<<8, 0x7fffffff} (place_direct.py, FUN_10008d25/0x100093f9).
//
// Journal (cfg.e3.journal): from the first step until the next stop, every call to occupant Insert / Remove (SIMGEOM
// 0x1000df50 / 0x1000e2c0), zone cell / rect set (SIMRCI 0x10032a96 / 0x10032afa), budget Withdraw / Deposit
// (SIMMISC 0x10008946 / 0x100089a8) and network rect retile (SIMNTWRK 0x100151f1), with thread, occupant class and
// cell rect. Record (cfg.e3.record): the arguments that reached the tool Apply / vt+0xf0, as (tool, settings, cells),
// sent to the driver, which hands them to the other game as its steps (replay).
'use strict';

const E3 = { hits: {}, tool: null, toolAt: 0, si: 0, phase: 0, t0: 0, results: [], journal: [], jOn: false, rec: [], recOn: false,
             probe: null, mgr: null, replay: null, installed: false };
const E3_ZONE_APPLY = 0xb7d0, E3_BULL_APPLY = 0x8ee8, E3_BULL_VT = 0x29458, E3_ZONE_VT = 0x4c06c;

function e3mod(n) { return Process.findModuleByName(n); }
function e3rect(r) {
  const b = Memory.alloc(24);
  [r[0] << 8, r[1] << 8, 0x7fffffff, r[2] << 8, r[3] << 8, 0x7fffffff].forEach((v, i) => b.add(4 * i).writeS32(v));
  return b;
}
function e3rect6(v) { const b = Memory.alloc(24); v.forEach((x, i) => b.add(4 * i).writeS32(x)); return b; }
function e3readRect(p) { const o = []; for (let i = 0; i < 6; i++) o.push(p.add(4 * i).readS32()); return o; }
function e3occInfo(occ) {
  const r = { vt: '' };
  try { r.vt = modOf(occ.readPointer()); } catch (e) { return r; }
  try {
    const b = Memory.alloc(24);
    for (let i = 0; i < 6; i++) b.add(4 * i).writeS32(0x7fffffff);
    new NativeFunction(rp(rp(occ).add(0xd0)), 'void', ['pointer', 'pointer'], 'thiscall')(occ, b);   // read: steal ok
    r.rect = e3readRect(b);
  } catch (e) {}
  try {
    const at = new NativeFunction(rp(rp(occ).add(0x80)), 'pointer', ['pointer'], 'thiscall')(occ);
    const key = new NativeFunction(rp(rp(at).add(0x14)), 'pointer', ['pointer'], 'thiscall')(at);
    r.key = [key.readU32() >>> 0, key.add(4).readU32() >>> 0, key.add(8).readU32() >>> 0].map(x => x.toString(16));
  } catch (e) {}
  return r;
}
function e3j(kind, tid, data) {
  E3.hits[kind] = (E3.hits[kind] || 0) + 1;
  if (!E3.jOn || E3.journal.length >= 50000) return;
  const day = clock ? clock.add(0x4c).readU32() - d0 : -1;
  E3.journal.push([kind, who(tid), day].concat(data));
}

function e3OnModule(m) {
  const n = m.name.toLowerCase();
  if (n === 'simspr.dll') {
    Interceptor.attach(m.base.add(0x48a2d), {              // cISC3WinCityView::SwitchHandler(long id, handler*)
      onEnter(args) {
        const h = args[1];
        if (h.isNull()) return;
        E3.tool = h; E3.toolAt = Date.now();
        let vt = ''; try { vt = modOf(h.readPointer()); } catch (e) {}
        if (cfg.e3 && cfg.e3.verbose) log('E3 SwitchHandler id ' + args[0].toInt32() + ' handler ' + h + ' vt ' + vt);
      }
    });
  }
  if (n === 'simgeom.dll') {
    Interceptor.attach(m.base.add(0xdf50), { onEnter(a) { E3.hits['raw occ+'] = (E3.hits['raw occ+'] || 0) + 1; if (E3.jOn) e3j('occ+', this.threadId, [e3occInfo(a[0])]); } });
    Interceptor.attach(m.base.add(0xe2c0), { onEnter(a) { E3.hits['raw occ-'] = (E3.hits['raw occ-'] || 0) + 1; if (E3.jOn) e3j('occ-', this.threadId, [e3occInfo(a[0])]); } });
    Interceptor.attach(m.base.add(E3_BULL_APPLY), { onEnter(a) {
      if (E3.recOn) E3.rec.push({ tool: 'bulldoze', vt: modOf(this.context.ecx.readPointer()), rect: e3readRect(a[0]) });
    } });
  }
  if (n === 'simrci.dll') {
    Interceptor.attach(m.base.add(0x32a96), { onEnter(a) {
      if (E3.jOn) { let v = -1; try { v = a[2].readU8(); } catch (e) {} e3j('zone', this.threadId, [a[0].toInt32(), a[1].toInt32(), v]); }
    } });
    Interceptor.attach(m.base.add(0x32afa), { onEnter(a) {
      if (E3.jOn) { let v = -1; try { v = a[4].readU8(); } catch (e) {} e3j('zonerect', this.threadId, [a[0].toInt32(), a[1].toInt32(), a[2].toInt32(), a[3].toInt32(), v]); }
    } });
    Interceptor.attach(m.base.add(E3_ZONE_APPLY), { onEnter(a) {
      if (E3.recOn) { const t = this.context.ecx; E3.rec.push({ tool: 'zone', vt: modOf(t.readPointer()), zt: t.add(0x124).readU32(), rect: e3readRect(a[0]) }); }
    } });
  }
  if (n === 'simmisc.dll') {
    Interceptor.attach(m.base.add(0x8946), { onEnter(a) { if (E3.jOn) e3j('withdraw', this.threadId, [a[0].toUInt32()]); } });
    Interceptor.attach(m.base.add(0x89a8), { onEnter(a) { if (E3.jOn) e3j('deposit', this.threadId, [a[0].toUInt32()]); } });
  }
  if (n === 'simntwrk.dll') {
    Interceptor.attach(m.base.add(0x151f1), { onEnter(a) {
      if (E3.jOn) { let b = []; try { b = e3readRect(a[0]); } catch (e) {} e3j('retile', this.threadId, [b, a[1].toUInt32()]); }
    } });
    Interceptor.attach(m.base.add(0x14a23), { onEnter(a) {
      E3.mgr = this.context.ecx;
      if (!E3.recOn) return;
      // FUN_10014a23(layer, -, netType, cost, box, cells (x<<8, z<<8, y), count, -)
      const n2 = a[6].toUInt32(), p = a[5], cells = [];
      try { for (let k = 0; k < n2 && k < 4000; k++) cells.push([p.add(12 * k).readS32() >> 8, p.add(12 * k + 4).readS32() >> 8, p.add(12 * k + 8).readS32()]); } catch (e) {}
      E3.rec.push({ tool: 'road', net: a[2].toUInt32(), cost: a[3].toUInt32(), cells: cells });
    } });
  }
}

function e3netmgr() {
  if (E3.mgr) return E3.mgr;
  const ntw = e3mod('SIMNTWRK.DLL'), city = getCity();
  for (const off of [0x140, 0x144]) {                       // TransitLayer / TrafficLayer: take the one whose vtable is the manager's
    try {
      const o = vfn(city, off, 'pointer', [])(city);
      if (!o.isNull() && o.readPointer().equals(ntw.base.add(0x2c7bc))) { E3.mgr = o; log('E3 network manager = city vt+0x' + off.toString(16) + ' ' + o); return o; }
    } catch (e) {}
  }
  return null;
}

function e3road(st) {
  // nb_drive.py build(), minus its bridge-dialog answer (the cells chosen here are on land)
  const ntw = e3mod('SIMNTWRK.DLL'), MGR = e3netmgr();
  if (!MGR) return { error: 'no network manager' };
  const cells = st.cells, n = cells.length, buf = Memory.alloc(12 * n), box = Memory.alloc(24);
  for (let k = 0; k < n; k++) { buf.add(12 * k).writeS32(cells[k][0] << 8); buf.add(12 * k + 4).writeS32(cells[k][1] << 8); buf.add(12 * k + 8).writeS32(cells[k][2] || 0); }
  for (let b = 0; b < 6; b++) box.add(4 * b).writeU32(0x7fffffff);
  const f = new NativeFunction(ntw.base.add(0x14a23), 'uint8', ['pointer', 'pointer', 'pointer', 'uint32', 'uint32', 'pointer', 'pointer', 'uint32', 'pointer'],
                               'thiscall', { exceptions: 'propagate' });
  const g0 = new NativeFunction(ntw.base.add(0x21b37), 'pointer', [], 'mscdecl', { exceptions: 'propagate' })();
  const g = vfn(g0, 0x8c, 'pointer', [])(g0);
  const rows = g.add(0x6c).readPointer().add(0xc).readPointer().add(0xc).readPointer();
  const saved = [], code = g.add(0x2c).readU32();
  g.add(0x2c).writeU32(0x23);
  for (let k = 0; k < n; k++) {
    const a = rows.add(4 * cells[k][0]).readPointer().add(cells[k][1]);
    saved.push([a, a.readU8()]);
    a.writeU8((a.readU8() & 0xf0) | 1);
  }
  let r;
  try { r = f(MGR, MGR.add(0x3c).readPointer(), ptr(0), st.net, st.cost, box, buf, n, ptr(0)); }
  finally {
    const hb = [0x7fffffff, 0x7fffffff, 0x7fffffff, -0x80000000, -0x80000000, 0x7fffffff];
    for (let k = saved.length - 1; k >= 0; k--) saved[k][0].writeU8((saved[k][1] & 0x0f) | 0x10);
    g.add(0x2c).writeU32(code);
    for (let k = 0; k < n; k++) {
      hb[0] = Math.min(hb[0], cells[k][0] << 8); hb[1] = Math.min(hb[1], cells[k][1] << 8);
      hb[3] = Math.max(hb[3], cells[k][0] << 8); hb[4] = Math.max(hb[4], cells[k][1] << 8);
    }
    const hbox = Memory.alloc(24);
    for (let b = 0; b < 6; b++) hbox.add(4 * b).writeS32(hb[b]);
    vfn(g, 0x58, 'void', ['pointer'])(g, hbox);
  }
  return { ret: r & 0xff, box: e3readRect(box) };
}

function e3probe(r) {
  const city = getCity(), om = vfn(city, 0x11c, 'pointer', [])(city);
  const nx = vfn(city, 0xcc, 'uint32', [])(city), nz = vfn(city, 0xd0, 'uint32', [])(city);
  const x0 = r ? r[0] : 0, z0 = r ? r[1] : 0, x1 = r ? r[2] : nx - 1, z1 = r ? r[3] : nz - 1;
  const zl = vfn(city, 0x14c, 'pointer', [])(city);
  const at = new NativeFunction(rp(rp(om).add(0x7c)), 'uint8', ['pointer', 'uint32', 'uint32', 'pointer'], 'thiscall');
  const zget = new NativeFunction(rp(rp(zl).add(0x34)), 'uint8', ['pointer', 'int32', 'int32', 'pointer'], 'thiscall');
  const op = Memory.alloc(4), zb = Memory.alloc(4);
  const rows = [];
  for (let z = z0; z <= z1; z++) {
    let s = '';
    for (let x = x0; x <= x1; x++) {
      op.writePointer(NULL);
      let c = '.';
      if (at(om, x, z, op) && !op.readPointer().isNull()) {
        const vt = modOf(op.readPointer().readPointer());
        c = vt.indexOf('SIMNTWRK') === 0 ? 'n' : vt.indexOf('SIMGEOM') === 0 ? 'b' : 'o';
        try { const f = new NativeFunction(rp(rp(op.readPointer()).add(0x48)), 'uint32', ['pointer'], 'thiscall')(op.readPointer()); if ((f & 0x404) === 0x404 && c !== 'n') c = 't'; } catch (e) {}
      }
      zb.writeU32(0);
      let zv = 0;
      try { zget(zl, x, z, zb); zv = zb.readU8(); } catch (e) {}
      if (c === '.' && zv) c = zv < 10 ? String(zv) : String.fromCharCode(55 + zv);
      s += c;
    }
    rows.push(s);
  }
  return { nx: nx, nz: nz, rows: rows };
}

// one step per call; returns true when the step finished (result pushed)
function e3step(st) {
  const now = Date.now();
  if (st.kind === 'probe') { E3.probe = e3probe(); E3.results.push({ kind: 'probe', nx: E3.probe.nx }); return true; }
  if (st.kind === 'canzone') {                              // read-only: CanZone (zone iface vt+0x84) per cell
    const city = getCity(), zl = vfn(city, 0x14c, 'pointer', [])(city), rci = e3mod('SIMRCI.DLL');
    // city vt+0x14c may hand back the layer's primary (vtable 0x1004d274) or its interface (0x1004d1e0) (zonedemo_probe)
    const iface = zl.readPointer().equals(rci.base.add(0x4d274)) ? zl.add(0x10) : zl;
    const f = new NativeFunction(rp(rp(iface).add(0x84)), 'uint8', ['pointer', 'uint32', 'pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' });
    const cost = Memory.alloc(4), rows = [];
    for (let z = st.rect[1]; z <= st.rect[3]; z++) {
      let line = '';
      for (let x = st.rect[0]; x <= st.rect[2]; x++) { cost.writeU32(0); line += (f(iface, st.zt || 1, e3rect([x, z, x, z]), cost) & 0xff) ? '1' : '0'; }
      rows.push(line);
    }
    let whole = -1; cost.writeU32(0); whole = f(iface, st.zt || 1, e3rect(st.rect), cost) & 0xff;
    E3.results.push({ kind: 'canzone', rect: st.rect, rows: rows, whole: whole, cost: cost.readS32() });
    log('E3 canzone ' + JSON.stringify(st.rect) + ' whole ' + whole + ' cost ' + cost.readS32() + ' ' + rows.join('|')); return true;
  }
  if (st.kind === 'look') {                                 // read-only: the probe encoding over one rect
    const p = e3probe(st.rect); E3.results.push({ kind: 'look', tag: st.tag || '', rect: st.rect, rows: p.rows });
    log('E3 look ' + (st.tag || '') + ' ' + JSON.stringify(st.rect) + ' ' + p.rows.join('|')); return true;
  }
  if (st.kind === 'road') {
    let r; try { r = e3road(st); } catch (e) { r = { error: '' + e + ' ' + e.stack }; }
    E3.results.push({ kind: 'road', r: r }); log('E3 road ' + JSON.stringify(r)); return true;
  }
  // zone / bulldoze through the tool
  const applyRva = st.kind === 'zone' ? E3_ZONE_APPLY : E3_BULL_APPLY;
  const mod = e3mod(st.kind === 'zone' ? 'SIMRCI.DLL' : 'SIMGEOM.DLL');
  if (E3.phase === 0) { E3.tool = null; post(0x025F0A91, st.cmd, 0, 0); E3.phase = 1; E3.t0 = now; log('E3 ' + st.kind + ' menu command 0x' + st.cmd.toString(16) + ' posted'); return false; }
  if (E3.phase === 1) {
    let ok = false;
    try { ok = E3.tool && rp(rp(E3.tool).add(0x48)).equals(mod.base.add(applyRva)); } catch (e) {}
    if (!ok) { if (now - E3.t0 > 10000) { E3.results.push({ kind: st.kind, error: 'tool never installed' }); E3.phase = 0; return true; } return false; }
    const t = E3.tool, rect = st.rect6 ? e3rect6(st.rect6) : e3rect(st.rect);
    let r = -1, extra = { before: [t.add(0x38).readU8(), t.add(0x39).readU8(), t.add(0x3a).readU8()] };
    // the tools' mouse-up clears the refusal / no-funds / third flag (+0x38..+0x3a, SIMRCI FUN_1003f5c8) right before
    // it calls Apply [CONFIRMED @ SIMRCI 0x1003f7ca]; the hover preview sets them, so a direct Apply must clear them too
    t.add(0x38).writeU8(0); t.add(0x39).writeU8(0); t.add(0x3a).writeU8(0);
    try {
      r = new NativeFunction(mod.base.add(applyRva), 'uint8', ['pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' })(t, rect);
      extra = { cost: t.add(0x34).readS32(), refused: t.add(0x38).readU8(), nofunds: t.add(0x39).readU8() };
      if (st.kind === 'zone') extra.zt = t.add(0x124).readU32();
    } catch (e) { extra.error = '' + e; }
    E3.results.push(Object.assign({ kind: st.kind, ret: r & 0xff, tool: '' + t, vt: modOf(t.readPointer()) }, extra));
    log('E3 ' + st.kind + ' Apply ' + JSON.stringify(E3.results[E3.results.length - 1]) + ' jOn ' + E3.jOn + ' hits ' + JSON.stringify(E3.hits));
    E3.phase = 0;
    return true;
  }
  return false;
}

// called by twin.js gameTick while the action event is pending and the sim queue is drained; true = all done
function e3run(ev) {
  const steps = (ev.replay ? E3.replay : ev.steps) || null;
  if (!steps) return false;                                 // replay: wait for the driver to hand over the record
  if (!E3.installed) {
    E3.installed = true;
    E3.jOn = !!(cfg.e3 && cfg.e3.journal); E3.recOn = !!(cfg.e3 && cfg.e3.record);
    log('E3 start, ' + steps.length + ' step(s), journal ' + E3.jOn + ' record ' + E3.recOn + (ev.replay ? ' (replay)' : ''));
  }
  while (E3.si < steps.length) {
    let done;
    try { done = e3step(steps[E3.si]); }
    catch (e) { E3.results.push({ kind: steps[E3.si].kind, error: '' + e }); log('E3 step ' + E3.si + ' threw ' + e); E3.phase = 0; done = true; }
    if (!done) return false;
    E3.si++;
  }
  E3.recOn = false;
  send({ t: 'e3done', rec: E3.rec, results: E3.results });
  return true;
}
// The steps must NOT run inside a Frida Interceptor callback: Frida does not fire other hooks for calls made from
// inside a callback on the same thread (measured: zone + bulldoze through the tools, 0 journal hits, mpe2 diag3).
// So gameTick (which runs in the PeekMessage hook's onLeave) only arms a thread timer once; the game's own message loop
// dispatches WM_TIMER to this NativeCallback on the game thread, outside any hook, and the steps run there.
let e3State = 0, e3Timer = 0, e3Cb = null, e3Kill = null;
function e3kick(ev) {
  if (e3State === 2) return true;
  if (e3State === 0) {
    e3State = 1;
    const u = Process.getModuleByName('user32.dll');
    const setTimer = new NativeFunction(u.getExportByName('SetTimer'), 'uint32', ['pointer', 'uint32', 'uint32', 'pointer'], 'stdcall');
    e3Kill = new NativeFunction(u.getExportByName('KillTimer'), 'int32', ['pointer', 'uint32'], 'stdcall');
    e3Cb = new NativeCallback(function () {
      if (e3State !== 1) return;
      let done = false;
      try { done = e3run(ev); } catch (e) { log('E3 timer step threw ' + e + ' ' + e.stack); done = true; }
      if (done) { e3State = 2; e3Kill(NULL, e3Timer); log('E3 timer done, journal ' + E3.journal.length + ' entries so far'); }
    }, 'void', ['pointer', 'uint32', 'uint32', 'uint32'], 'stdcall');
    e3Timer = setTimer(NULL, 0, 20, e3Cb);
    log('E3 thread timer ' + e3Timer + ' armed on tid ' + Process.getCurrentThreadId());
  }
  return false;
}
function e3stopJournal() { if (E3.jOn) { E3.jOn = false; log('E3 journal closed, ' + E3.journal.length + ' entries, hook hits ' + JSON.stringify(E3.hits)); } }
function e3report() { return { hits: E3.hits, results: E3.results, rec: E3.rec, journal: E3.journal, probe: E3.probe }; }
