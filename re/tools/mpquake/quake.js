// quake.js - mpquake (round 2026-12-03): why earthquakes diverge. Rides on re/tools/mpe1/twin.js
// (twin.py --agent re/tools/mpquake/quake.js). Uses twin.js globals: cfg, log, modOf, who, clock, d0, tier1, simCmds.
//
// What it logs, per game:
//  - every call to every module's cRZRandom::RandomUint32Uniform (123-byte body, no relocations, SIMDSTR copy
//    0x10022ba1 = SC3U 0x00473e1c [CV-COPY]; all other cRZRandom draws on the LCG state +0 go through it, e.g.
//    RandomSint32RangeUniform 0x10022c1c calls it). Per RNG object: count + rolling hash for the whole run, and the
//    first qcfg.maxRng calls inside the log window as [module of the copy, who, caller, up, arg, result, day, tier1].
//    'up' = [ebp+4] at entry = the caller's own return address when the caller has an ebp frame.
//  - sc3_dstr_track_apply_tile_effect 0x1000414f (x, z, mode) and the occupant flags it read (vt+0x48 result is not
//    reachable from a hook, so the cell list is the record) and fire starts FUN_10005e59 (occupant).
//  - CRT rand() callers from SIMDSTR by thread.
// Log window: everything from load (qcfg.all, default). all=false: from the injected event to day +winDays.
'use strict';

const qcfg = { maxRng: 1500000, winDays: 2, fix: '', all: true };   // all: log from load (window ignored)
const RNG_PAT = '55 8b ec 51 51 83 7d 08 00 57 8b f9 75 04 33 c0 eb 64 8b 07 53 56 89 45 fc 8b 45 fc ba 6d 4e c6 41 f7 e2 c1 e2 10 05 39 30 00 00 81 d2 ff ff 00 00';
// no-argument draw RandomUint32Uniform(void) (SIMGEOM 0x10016169 = SC3U 0x00473ddf [CV-COPY]): returns the raw LCG value,
// a second body in every module. Logged with arg = -1.
const RNG0_PAT = '55 8b ec 51 51 8b 01 89 45 fc 8b 45 fc ba 6d 4e c6 41 f7 e2 c1 e2 10 05 39 30 00 00 81 d2 ff ff 00 00 89 45 fc c1 e8 10';
const rngObjs = {};      // this -> {n, h, mods:{}, whos:{}}
// logs are streamed to twin.py (send t:'qchunk' every 500 ms, written to <game>/q_<kind>.jsonl) so a game that is
// killed or runs very long still leaves its data. rngN / tileN / fireN = rows logged so far.
let rngLog = [], tileLog = [], fireLog = [];
let rngN = 0, tileN = 0, fireN = 0;
const qdiag = {};
let rngSeq = 0, winOn = false, winEndDay = -1;
const rngHooked = {};
function qbump(k) { qdiag[k] = (qdiag[k] || 0) + 1; }
function qday() { return clock ? clock.add(0x4c).readU32() - d0 : -1; }
function inWin() {
  if (qcfg.all) return true;
  if (!winOn) return false;
  if (winEndDay >= 0 && qday() > winEndDay) { winOn = false; log('QUAKE window closed at day +' + qday() + ', rng log ' + rngN); return false; }
  return true;
}
function hookRng(m) {
  const key = m.name.toLowerCase();
  if (rngHooked[key]) return;
  rngHooked[key] = true;
  let found = [];
  for (const r of m.enumerateRanges('r-x')) {
    try { found = found.concat(Memory.scanSync(r.base, r.size, RNG_PAT)); } catch (e) {}
    try { found = found.concat(Memory.scanSync(r.base, r.size, RNG0_PAT).map(x => ({ address: x.address, noarg: true }))); } catch (e) {}
  }
  for (const f of found) {
    const noarg = !!f.noarg;
    const mname = m.name.replace(/\.dll$/i, '').replace(/\.exe$/i, '');
    Interceptor.attach(f.address, {
      onEnter(args) {
        this.o = this.context.ecx; this.arg = noarg ? 0xffffffff : args[0].toUInt32();
        this.ra = this.returnAddress;
        try { this.up = this.context.ebp.add(4).readPointer(); } catch (e) { this.up = NULL; }
      },
      onLeave(ret) {
        const k = this.o.toString();
        let s = rngObjs[k];
        if (!s) s = rngObjs[k] = { n: 0, h: 0x811c9dc5, mods: {}, whos: {} };
        const r = ret.toUInt32() >>> 0;
        s.n++;
        s.h = Math.imul(s.h ^ r, 0x01000193) >>> 0;
        s.h = Math.imul(s.h ^ this.arg, 0x01000193) >>> 0;
        const w = who(this.threadId);
        s.whos[w] = (s.whos[w] || 0) + 1;
        s.mods[mname] = (s.mods[mname] || 0) + 1;
        rngSeq++;
        if (rngN < qcfg.maxRng && inWin()) {
          rngN++;
          rngLog.push([k, mname, w, modOf(this.ra), modOf(this.up), this.arg, r, qday(), tier1, simCmds.length]);
        }
      }
    });
    log('QUAKE rng hook ' + m.name + ' at ' + modOf(f.address) + (noarg ? ' (no-arg)' : ''));
  }
}
function hookQuakeDstr(m) {
  Interceptor.attach(m.base.add(0x414f), {                 // sc3_dstr_track_apply_tile_effect(this, x, z, mode)
    onEnter(args) {
      if (tileN < 200000) { tileN++; tileLog.push([who(this.threadId), args[0].toInt32(), args[1].toInt32(), args[2].toUInt32() & 0xff, rngN, qday(), tier1]); }
    }
  });
  Interceptor.attach(m.base.add(0x5e59), {                 // FUN_10005e59(fire layer, occupant, 0): start a fire
    onEnter(args) {
      if (fireN < 20000) { fireN++; fireLog.push([who(this.threadId), modOf(this.returnAddress), rngN, qday(), tier1]); }
    }
  });
  const crt = Process.findModuleByName('msvcrt.dll');
  const rand = crt ? crt.findExportByName('rand') : null;
  if (rand) {
    Interceptor.attach(rand, { onEnter() {
      const ra = this.returnAddress;
      if (ra.compare(m.base) >= 0 && ra.compare(m.base.add(m.size)) < 0) qbump('rand ' + who(this.threadId) + ' ' + modOf(ra));
    } });
  }
  // fire instance tick sc3_dstr_fire_instance_tick 0x1000677c: after the flammability read (0x10006820: x [ebp-0xc],
  // z [ebp-8], byte [ebp-3] from fire layer +0x64 vt+0x34, state [esi+0x1c]) and the spread count (0x100068bb: eax)
  Interceptor.attach(m.base.add(0x6820), function () {
    const c = this.context; let r = null;
    try { r = ['flam', c.ebp.sub(0xc).readS32(), c.ebp.sub(8).readS32(), c.ebp.sub(3).readU8(), c.esi.add(0x1c).readU32(), c.esi.add(0x20).readU8()]; } catch (e) {}
    if (r && tileN < 400000) { tileN++; r.push(rngN, qday(), tier1, who(this.threadId)); tileLog.push(r); }
  });
  Interceptor.attach(m.base.add(0x68bb), function () {
    const c = this.context;
    if (tileN < 400000) { tileN++; tileLog.push(['spread', c.eax.toInt32(), c.ebp.sub(2).readU8(), rngN, qday(), tier1, who(this.threadId)]); }
  });
  // projectile landing -> sc3_dstr_fire_spread_step 0x10011e52 (via the message handler 0x10011b3f, messages
  // 0x425EC00B / 0x525EC00B / 0x625EC00B posted by SIMSPR sc3spr_entity_tick_projectile)
  Interceptor.attach(m.base.add(0x11e52), { onEnter(a) {
    qbump('spreadstep ' + who(this.threadId) + ' from ' + modOf(this.returnAddress));
    if (tileN < 400000) { tileN++; tileLog.push(['sstep', a[0].toInt32(), a[1].toInt32(), a[2].toUInt32() >>> 0, rngN, qday(), tier1, who(this.threadId)]); }
  } });
  // who changes disaster instances on the GAME thread (tornado / riot / UFO): ACCURATE backtrace, 3 per caller
  const instBt = {};
  Interceptor.attach(m.base.add(0x7f3d), { onEnter(a) {
    if (who(this.threadId) !== 'game') return;
    const k = 'type ' + a[1].toInt32() + ' from ' + modOf(this.returnAddress);
    instBt[k] = (instBt[k] || 0) + 1;
    qbump('game inst ' + k);
    if (instBt[k] <= 3) {
      try { log('QUAKE inst bt game ' + k + ': ' + Thread.backtrace(this.context, Backtracer.ACCURATE).slice(0, 16).map(modOf).join(' < ')); } catch (e) {}
    }
  } });
  log('QUAKE dstr hooks in ' + m.name);
}
// sim COMMAND thread (runs sc3_simthread_run_command SIMCITY 0x10001675; not twin.js's simTid, which is the clock
// thread). E1's time trace covered only the clock and game threads, so time reads on this thread were never seen.
let cmdTid = -1, timeHooked = false;
function hookCmdThreadTime(m) {
  Interceptor.attach(m.base.add(0x1675), { onEnter() { if (cmdTid === -1) { cmdTid = this.threadId; log('QUAKE sim command thread ' + cmdTid); } } });
  if (timeHooked) return;
  timeHooked = true;
  const names = [['winmm.dll', 'timeGetTime'], ['kernel32.dll', 'QueryPerformanceCounter'], ['kernel32.dll', 'GetTickCount'],
                 ['kernel32.dll', 'GetTickCount64'], ['kernel32.dll', 'GetSystemTimeAsFileTime'], ['kernel32.dll', 'GetLocalTime'],
                 ['kernel32.dll', 'GetSystemTime'], ['kernel32.dll', 'Sleep'], ['kernel32.dll', 'SwitchToThread'],
                 ['kernel32.dll', 'WaitForSingleObject'], ['msvcrt.dll', 'time'], ['msvcrt.dll', 'clock'], ['msvcrt.dll', '_ftime']];
  for (const [dll, fn] of names) {
    let a = null;
    try { a = Process.getModuleByName(dll).findExportByName(fn); } catch (e) {}
    if (!a) { log('QUAKE no ' + dll + '!' + fn); continue; }
    Interceptor.attach(a, { onEnter() {
      if (this.threadId !== cmdTid) return;
      qbump('cmdthread ' + fn + ' ' + modOf(this.returnAddress));
    } });
  }
}
// occupant journal: SIMGEOM Insert 0x1000df50 / Remove 0x1000e2c0 (e3.js journal hooks), with thread, occupant
// vtable and cell rect (vt+0xd0 GetRect), so the divergent cell's history is visible. Rows go out as kind 'occ'.
let occLog = [], occN = 0;
const occBt = {};
function qoccInfo(occ) {
  const r = [''];
  try { r[0] = modOf(occ.readPointer()); } catch (e) { return r; }
  try {
    const b = Memory.alloc(24);
    for (let i = 0; i < 6; i++) b.add(4 * i).writeS32(0x7fffffff);
    new NativeFunction(occ.readPointer().add(0xd0).readPointer(), 'void', ['pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' })(occ, b);
    for (let i = 0; i < 6; i++) r.push(b.add(4 * i).readS32());
  } catch (e) {}
  return r;
}
function hookOcc(m) {
  for (const [off, kind] of [[0xdf50, '+'], [0xe2c0, '-']]) {
    Interceptor.attach(m.base.add(off), { onEnter(a) {
      if (occN >= 600000) return;                        // from load: qday() is the CLOCK's day, which runs ahead of the sim
      occN++;
      occLog.push([kind, who(this.threadId), qoccInfo(a[0]), rngN, qday(), tier1, simCmds.length, modOf(this.returnAddress)]);
      const bk = kind + ' ' + who(this.threadId).replace(/^tid\d+/, 'tid') + ' ' + modOf(this.returnAddress);
      occBt[bk] = (occBt[bk] || 0) + 1;
      if (occBt[bk] <= 2) {
        try { log('QUAKE occ bt ' + bk + ': ' + Thread.backtrace(this.context, Backtracer.ACCURATE).slice(0, 16).map(modOf).join(' < ')); } catch (e) {}
      }
    } });
  }
  log('QUAKE occupant journal in ' + m.name);
}
const quakeDone = {};
function quakeOnModule(m) {
  if (quakeDone[m.name.toLowerCase()]) return;
  quakeDone[m.name.toLowerCase()] = true;
  if (m.name.toLowerCase() === 'simcity.dll') hookCmdThreadTime(m);
  if (m.name.toLowerCase() === 'simgeom.dll') hookOcc(m);
  if (cfg.quake) Object.assign(qcfg, cfg.quake);
  const n = m.name.toLowerCase();
  if (n.endsWith('.dll') && (n.startsWith('sim') || n.startsWith('strtsim') || n === 'audio.dll' || n === 'scenario.dll')) hookRng(m);
  if (n === 'sc3u.exe') hookRng(m);
  if (n === 'simdstr.dll') hookQuakeDstr(m);
}
// window: opened when twin.js holds the clock for the event (pendingEvent set in tick_day onLeave), via a poll
const qtimer = setInterval(() => {
  try {
    if (!winOn && winEndDay < 0 && typeof pendingEvent !== 'undefined' && pendingEvent) {
      winOn = true; winEndDay = qday() + qcfg.winDays;
      log('QUAKE window open at day +' + qday() + ' until +' + winEndDay + ', rng calls so far ' + rngSeq);
    }
  } catch (e) {}
}, 20);
function qflush() {
  if (!rngLog.length && !tileLog.length && !fireLog.length && !occLog.length) return;
  const c = { t: 'qchunk', rng: rngLog, tile: tileLog, fire: fireLog, occ: occLog };
  rngLog = []; tileLog = []; fireLog = []; occLog = [];
  send(c);
}
const qflushTimer = setInterval(() => { try { qflush(); } catch (e) {} }, 500);
function quakeReport() {
  qflush();
  return { rngObjs: rngObjs, diag: qdiag, rngSeq: rngSeq, rngN: rngN, tileN: tileN, fireN: fireN, occN: occN, cmdTid: cmdTid };
}

// own module observer (twin.py --agent): runs for the modules already mapped and every later one
for (const m of Process.enumerateModules()) { try { quakeOnModule(m); } catch (e) { log('QUAKE mod ' + m.name + ' ' + e); } }
Process.attachModuleObserver({ onAdded(m) { try { quakeOnModule(m); } catch (e) { log('QUAKE mod ' + m.name + ' ' + e); } } });
