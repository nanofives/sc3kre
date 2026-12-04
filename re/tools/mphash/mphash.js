// mphash.js - desync hash agent (stream mphash, round 2026-12-03). Appended to re/tools/mpe1/twin.js by twin.py
// --agent re/tools/mphash/mphash.js --xcfg '{"mphash":{...}}'. Uses twin.js globals (log, cfg, getCity, clock, d0,
// simQueue, simBusy, modOf, doSave, rpc.exports).
//
// What it does:
//  - loads mphash.dll (cfg.mphash.dll) into the game. mph_hash(city, g1, g2, out) calls every city layer's
//    cISC3CityLayer::Save (vt+0x28) and the two city globals writers SIMCITY 0x100077c7 / 0x10007963 with a fake
//    cIGZDBSegment that hashes the fields instead of writing a file (mphash.c).
//  - day hash: SIMCITY sc3_simthread_run_command 0x10001675, on the sim thread. Command 5 is the day work
//    (sc3_simcity_iterate_registry(2)), 6 / 7 / 8 week / month / year, all queued by one tick_day call
//    [CONFIRMED @ 0x10001675, 0x1000aa4d]. The hash for day +k is taken at the ENTRY of the (k+1)-th command 5,
//    so it sees everything days 1..k queued and nothing of day k+1. No other sim thread runs (FUN_100014dc is the
//    only consumer), so the state is the same in every game whatever the wall clock did.
//  - stop hash: right before twin.js saves at a stop (same game thread call, the clock held, the queue checked
//    empty), so the stop hash and the save describe the same state; with cfg.mphash.dumpStop the record bytes go
//    to <save dir>/mphash_dump/ for a byte compare against the save's sections (cmpdump.py).
//  - masks (cfg.mphash.mask, default on): SIMDSTR 0x10008ecc = return address of the SetFieldUint32 of the
//    disaster layer obj+0xb8 (Save 0x10008de8, `push [edi+0xb4]` at 0x10008ebe, call at 0x10008ec6) and SIMADV
//    0x10024471 = the SetFieldUint32 of the petition's ticker id (FUN_10024430, `push [esi+8]` at 0x10024466).
//    Excluded groups (cfg.mphash.exclude, default ["0x620edfce"], SIMSPR camera record, orchestrator 12-03).
'use strict';

const MPH = { lib: null, fn: {}, out: null, n5: 0, days: [], keys: null, stopDone: {}, err: 0, maskAt: [], firstDay: [], pendingMasks: [], lv: [], lvbt: 0, cnt: Memory.alloc(16), months: 0, bigSince: false, waits: [], markSeq: 0, markOff: 0, gzHooked: false };
MPH.cnt.writeU32(0); MPH.cnt.add(4).writeU32(0); MPH.cnt.add(8).writeU32(0);   // +0 game-loop ticks, +4 land-value month handler runs
const MPH_MASKS = [['simdstr.dll', 0x8ecc], ['simadv.dll', 0x24471]];

function mphCfg() { return cfg.mphash || {}; }
function mphLoad() {
  if (MPH.lib) return true;
  const c = mphCfg();
  if (!c.dll) return false;
  MPH.lib = Module.load(c.dll);
  const f = (n, r, a) => new NativeFunction(MPH.lib.getExportByName(n), r, a, 'mscdecl', { exceptions: 'propagate' });
  MPH.fn.hash = f('mph_hash', 'int', ['pointer', 'pointer', 'pointer', 'pointer']);
  MPH.fn.mask = f('mph_mask', 'void', ['pointer']);
  MPH.fn.excl = f('mph_exclude', 'void', ['uint32']);
  MPH.fn.dump = f('mph_dump', 'void', ['pointer']);
  MPH.fn.recs = f('mph_records', 'int', ['pointer', 'int']);
  MPH.fn.report = f('mph_report', 'pointer', []);
  try { MPH.fn.fast = f('mph_fast', 'void', ['int']); } catch (e) { MPH.fn.fast = null; }
  try { const par = f('mph_par', 'void', ['int']); if (c.par !== undefined) { par(c.par ? 1 : 0); log('MPH par ' + (c.par ? 1 : 0)); } } catch (e) {}
  try { MPH.fn.probe = f('mph_probe', 'int', ['pointer', 'pointer', 'int']); } catch (e) { MPH.fn.probe = null; }
  if (MPH.fn.fast && c.fast !== undefined) { MPH.fn.fast(c.fast | 0); log('MPH fast mode ' + (c.fast | 0)); }
  try { MPH.fn.wait = f('mph_wait', 'int', ['pointer', 'int', 'pointer', 'int', 'uint32']); } catch (e) { MPH.fn.wait = null; log('MPH no mph_wait in this dll: no barrier'); }
  MPH.out = Memory.alloc(128);
  MPH.recBuf = Memory.alloc(256 * 36);
  for (const g of (c.exclude || ['0x620edfce'])) { MPH.fn.excl(parseInt(g, 16) >>> 0); log('MPH exclude group ' + g); }
  for (const a of MPH.pendingMasks) { MPH.fn.mask(a); MPH.maskAt.push(modOf(a)); log('MPH mask ' + modOf(a)); }
  log('MPH loaded ' + c.dll + ' at ' + MPH.lib.base);
  return true;
}
let mphTickHooked = false;
function mphHookTicks() {                         // game-loop tick counter for the barrier (MPH.cnt +0)
  if (mphTickHooked) return;
  const u32 = Process.findModuleByName('user32.dll');
  if (!u32) return;
  mphTickHooked = true;
  for (const fn of ['PeekMessageA', 'GetMessageA', 'PeekMessageW']) {
    const a = u32.findExportByName(fn);
    if (a) Interceptor.attach(a, { onLeave() { if (this.threadId === gameTid) MPH.cnt.writeU32(MPH.cnt.readU32() + 1); } });
  }
}
function mphOnModule(m) {
  const n = m.name.toLowerCase();
  const c = mphCfg();
  if (!c.dll) return;
  mphHookTicks();
  if (n === 'gzserviced.dll') mphOnGzsvc(m);
  if (c.mask !== false) {                         // applied when the DLL loads (first hash): no LoadLibrary here
    for (const [mod, off] of MPH_MASKS) {
      if (n !== mod) continue;
      const a = m.base.add(off);
      if (MPH.lib) { MPH.fn.mask(a); MPH.maskAt.push(modOf(a)); log('MPH mask ' + modOf(a)); } else MPH.pendingMasks.push(a);
    }
  }
  if (n === 'simrci.dll') {                       // land-value month handler (DoMessage 0xc2a3fd82 -> FUN_1001d69b)
    Interceptor.attach(m.base.add(0x1d69b), { onEnter() {
      MPH.cnt.add(4).writeU32(MPH.cnt.add(4).readU32() + 1);
      if (!c.diagLV) return;
      const rec = { tid: who(this.threadId), n5: MPH.n5, clk: clock ? clock.add(0x4c).readU32() - d0 : -1, ms: Date.now() - T0 };
      MPH.lv.push(rec);
      log('MPH LV handler ' + JSON.stringify(rec) + ' from ' + modOf(this.returnAddress));
    } });
  }
  if (n === 'simcity.dll') {
    MPH.g1 = m.base.add(0x77c7); MPH.g2 = m.base.add(0x7963);
    Interceptor.attach(m.base.add(0x1675), {
      onEnter(args) {
        let code = -1;
        try { code = args[0].readU32(); } catch (e) { return; }
        if (code === 7) MPH.months++;
        if (code === 7 || code === 8) MPH.bigSince = true;
        if (code !== 5) return;
        MPH.n5++;
        if (MPH.firstDay.length < 5 && clock) MPH.firstDay.push([MPH.n5, clock.add(0x4c).readU32() - d0]);
        if (c.every !== false && MPH.n5 >= 2) {
          const k = MPH.n5 - 1;
          let dir = null;
          if (c.dumpDays && c.dumpBase && c.dumpDays.indexOf(k) >= 0) {
            dir = c.dumpBase + '/' + Process.id + '/d' + k;
            mphMkdirs(dir);
          }
          if (c.barrier !== false) mphBarrier(k);
          mphHash(k, 'sim', dir);
          if (c.pokeDay && k === c.pokeDay) mphPoke(k);
        }
      }
    });
    log('MPH day hook at ' + modOf(m.base.add(0x1675)));
  }
}
// Barrier (month-start race, STATUS_mphash.md). The sim posts messages (calendar 0xc2a3fd82 & co.) that the game
// thread dispatches whenever its loop gets there, and some handlers write saved state (the land-value month handler
// SIMRCI 0x1001d69b). Before a sim-thread hash: post a marker message through the same message server (FIFO, like
// mpstep's msgSync, re/tools/mpstep/step.js) and wait until GZServiceD send_message +0x3922 dispatches it, so every
// message the sim posted before has been handled. The wait is native (mph_wait polls MPH.cnt+8, releasing the JS
// lock), capped at 2 s. cfg.mphash.barrier: 'day' (default, every hash), 'month' (only after a command 7/8), false.
const MPH_MARK = 0x4d504853;   // 'MPHS' (mpstep uses 0x4d50534d)
function mphOnGzsvc(m) {
  if (MPH.gzHooked) return;
  MPH.gzHooked = true;
  Interceptor.attach(m.base.add(0x3922), { onEnter(args) {
    let id = 0, n = 0;
    try { id = args[0].readU32() >>> 0; n = args[0].add(4).readU32(); } catch (e) { return; }
    if (id !== MPH_MARK) return;
    MPH.cnt.add(8).writeU32(n);
    if (this.threadId !== gameTid) MPH.markOff++;
  } });
  log('MPH marker hook GZServiceD+0x3922');
}
function mphBarrier(k) {
  const c = mphCfg();
  if (!MPH.lib) { try { mphLoad(); } catch (e) { return; } }
  if (!MPH.fn.wait || !MPH.gzHooked) return;
  if (c.barrier === 'month' && !MPH.bigSince) return;
  MPH.bigSince = false;
  const seq = ++MPH.markSeq;
  if (!post(MPH_MARK, seq, 0, 0)) { MPH.waits.push([k, -2]); return; }
  const waited = MPH.fn.wait(MPH.cnt.add(8), seq, NULL, 0, 2000);
  MPH.waits.push([k, waited]);
  if (waited < 0) log('MPH barrier TIMEOUT day +' + k);
}
function mphRecords(n) {
  const o = [];
  const k = MPH.fn.recs(MPH.recBuf, 256);
  for (let i = 0; i < k; i++) {
    const p = MPH.recBuf.add(36 * i);                // MphRec: t g i size crc fnv masked layer us
    const v = [];
    for (let j = 0; j < 9; j++) v.push(p.add(4 * j).readU32() >>> 0);
    o.push(v);
  }
  return o;
}
function mphMkdirs(dir) {
  const mk = new NativeFunction(Process.getModuleByName('kernel32.dll').getExportByName('CreateDirectoryA'), 'int', ['pointer', 'pointer']);
  const parts = dir.replace(/\\/g, '/').split('/');
  for (let i = 1; i <= parts.length; i++) { try { mk(Memory.allocAnsiString(parts.slice(0, i).join('/')), NULL); } catch (e) {} }
}
// mphash1024 poke test (mph_poketest): flip one byte the fast path reads in each of the three walked layers, hash with
// the fast and the stock path, restore. cfg.pokeTest = at the stop (twin.js doSave, game thread; not on --mods runs,
// which save natively), cfg.pokeDay = N right after the day +N sim-thread hash.
function mphPoke(k) {
  try {
    const pt = new NativeFunction(MPH.lib.getExportByName('mph_poketest'), 'int', ['pointer', 'pointer', 'pointer', 'pointer', 'int'], 'mscdecl', { exceptions: 'propagate' });
    const pb = Memory.alloc(8192);
    const pn = pt(getCity(), MPH.g1, MPH.g2, pb, 8192);
    MPH.poke = (pn > 0 ? pb.readCString() : String(pn));
    log('MPH POKE +' + k + ' ' + MPH.poke);
  } catch (e) { log('MPH poke failed ' + e); }
}
function hx(v) { return ('0000000' + (v >>> 0).toString(16)).slice(-8); }
function mphHash(k, where, dumpDir) {
  const city = getCity();
  if (!city) { MPH.err++; return null; }
  if (!MPH.lib) { try { mphLoad(); } catch (e) { MPH.err++; log('MPH load failed ' + e); return null; } }
  let rc;
  if (dumpDir) MPH.fn.dump(Memory.allocAnsiString(dumpDir));
  try { rc = MPH.fn.hash(city, MPH.g1, MPH.g2, MPH.out); } catch (e) { MPH.err++; log('MPH hash threw ' + e); return null; }
  if (dumpDir) MPH.fn.dump(NULL);
  const o = MPH.out;
  const r = { k: k, where: where, h: hx(o.add(4).readU32()) + hx(o.readU32()), us: o.add(24).readU32(),
              n: o.add(8).readU32(), bytes: o.add(12).readU32(), masked: o.add(16).readU32(), layers: o.add(20).readU32(),
              unexp: o.add(28).readU32(), rc: rc, cpu: o.add(32).readU32(), tscms: o.add(44).readU32(),
              fus: o.add(48).readU32(), focc: o.add(52).readU32(), fdiff: o.add(56).readU32() >>> 0, scpu: o.add(60).readU32(), wcpu: o.add(64).readU32() };
  if (clock) { r.clk = clock.add(0x4c).readU32() - d0; r.pause = clock.add(0x54).readU32(); }
  try { r.q = simQueue(); } catch (e) {}
  r.tid = Process.getCurrentThreadId(); r.ms = Date.now() - T0; r.n5 = MPH.n5;
  const recs = mphRecords(r.n);
  if (!MPH.keys) {
    MPH.keys = recs.map(x => hx(x[0]) + ':' + hx(x[1]) + ':' + x[2].toString(16) + ' L' + (x[7] === 0xffffffff ? 'g' : x[7]));
    log('MPH records ' + recs.length + ' (layers ' + r.layers + '): ' + MPH.keys.join(' '));
    log('MPH dll report ' + MPH.fn.report().readCString());
  }
  r.crc = recs.map(x => hx(x[4]));
  r.size = recs.map(x => x[3]);
  r.lus = recs.map(x => x[8]);
  r.mrec = recs.map(x => x[6]);
  if (MPH.days.length < 5000) MPH.days.push(r);
  if (mphCfg().probe && MPH.fn.probe && (k === 2 || k === 5)) { const pb = Memory.alloc(8192); const pn = MPH.fn.probe(city, pb, 8192); log('MPH PROBE +' + k + ' ' + (pn > 0 ? pb.readCString() : pn)); }
  if (mphCfg().reportEvery) log('MPH rep +' + k + ' ' + MPH.fn.report().readCString());
  if (k <= 3 || k % 10 === 0 || where !== 'sim') log('MPH +' + k + ' ' + where + ' ' + r.h + ' ' + (r.us / 1000).toFixed(2) + ' ms (cpu ' + (r.cpu / 1000).toFixed(2) + ') ' + r.n + ' rec ' + r.bytes + ' B masked ' + r.masked + (r.unexp ? ' UNEXPECTED ' + r.unexp : '') +
      (r.focc ? ' fast ' + r.focc + ' occ list ' + (r.fus / 1000).toFixed(2) + ' ms' : '') + (r.scpu ? ' slow cpu ' + (r.scpu / 1000).toFixed(2) + ' diff ' + r.fdiff.toString(16) : ''));
  if (r.scpu && r.fdiff) log('MPH FASTDIFF +' + k + ' ' + r.fdiff.toString(16));
  return r;
}
// stop hash right before the stop save (same game-thread call as the save, clock held)
const mphSaveOrig = doSave;
doSave = function (path) {
  try {
    const c = mphCfg();
    if (c.dll && clock) {
      const k = clock.add(0x4c).readU32() - d0;
      const q = simQueue();
      if (q !== 0 || simBusy !== 0) log('MPH WARN stop hash with queue ' + q + ' busy ' + simBusy);
      let dir = null;
      if (c.dumpStop) {
        dir = path.replace(/[\\/][^\\/]*$/, '') + '\\mphash_dump';
        try { new NativeFunction(Process.getModuleByName('kernel32.dll').getExportByName('CreateDirectoryA'), 'int', ['pointer', 'pointer'])(Memory.allocAnsiString(dir), NULL); } catch (e) {}
      }
      mphHash(k, 'stop', dir);
      if (c.pokeTest) mphPoke(k);
    }
  } catch (e) { log('MPH stop hash failed ' + e); }
  return mphSaveOrig(path);
};
// ride on twin.js: module observer + report
const mphOnModuleTwin = onModule;
onModule = function (m) { mphOnModuleTwin(m); try { mphOnModule(m); } catch (e) { log('MPH module ' + m.name + ' ' + e); } };
const mphReportTwin = rpc.exports.report;
rpc.exports.report = function () {
  const r = mphReportTwin();
  r.mphash = { poke: MPH.poke || null, keys: MPH.keys, days: MPH.days, n5: MPH.n5, err: MPH.err, masks: MPH.maskAt, firstDay: MPH.firstDay, lv: MPH.lv, waits: MPH.waits, markOff: MPH.markOff,
               dll: MPH.fn.report ? MPH.fn.report().readCString() : null };
  return r;
};
rpc.exports.mphash = function () { return mphHash(clock ? clock.add(0x4c).readU32() - d0 : -1, 'rpc'); };
// mpstep (re/tools/mpstep/step.js): append this file AFTER step.js; it fills ST.hashFn, which step.js calls at each
// turn boundary inside the hold on a drained queue. Returns the 16-hex-digit hash (or null if no city / load failed).
// Pass cfg.mphash.every = false there so the sim-thread per-day hash does not run as well.
function mphashStep(k) { const r = mphHash(k, 'step'); return r ? r.h : null; }
if (typeof ST !== 'undefined' && ST && !ST.hashFn) ST.hashFn = mphashStep;
// Load mphash.dll from init (called by the driver over RPC, on Frida's own thread, outside every hook). Loading it
// lazily inside the sim-thread hook deadlocked a 1024 + mods game at load (2026-12-03 v6: LoadLibrary needs the
// loader lock while the game thread, loading mod DLLs, waited for the JS lock in a module-observer callback).
const mphInitTwin = rpc.exports.init;
rpc.exports.init = function (c) {
  const r = mphInitTwin(c);
  try { if (mphCfg().dll) mphLoad(); } catch (e) { log('MPH load at init failed ' + e); }
  if (mphCfg().odsOff) {          // mpmods 12-03: sc3resize's OutputDebugStringA inside a hooked call -> Frida error
    for (const dll of ['kernelbase.dll', 'kernel32.dll']) {
      const a = Process.findModuleByName(dll) && Process.getModuleByName(dll).findExportByName('OutputDebugStringA');
      if (a) { MPH.ods = new NativeCallback(function (s) {}, 'void', ['pointer'], 'stdcall'); Interceptor.replace(a, MPH.ods); log('MPH OutputDebugStringA no-op in ' + dll); break; }
    }
  }
  return r;
};
