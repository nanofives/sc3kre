// twin.js - E1 twin-run agent (stream mpe1, 2026-12-02). Loaded by twin.py into a game it SPAWNED (Frida spawn, so
// every hook is in place before the first sim DLL maps). One game per script.
//
// What it does, all addresses [CONFIRMED] in re/analysis/MULTIPLAYER_PLAN.md 1.2/1.3 and verify/mpe1/RESULTS.md:
//  - Seed hooks: every module's cRZRandom::Seed (27-byte body, found by pattern as each module maps). Records every call
//    by call site (the ctor's caller when Seed is reached through the ctor). With cfg.pin it REPLACES the seed argument,
//    whatever it was (-1 = timeGetTime, an elapsed-time value, timeGetTime>>1, ...), by fnv1a(module:site#n) ^ base,
//    n = how many times that site seeded so far. Order across sites does not matter, only order within one site.
//  - Day stop: SIMCITY tick_day 0x1000aa4d. d0 = clock+0x4c at the first call. In onLeave, when +0x4c == d0+days: clock
//    pause count +0x54 += 1 and accumulator +0x5c = ms/day +0x60, so the catch-up loop at 0x1000a8ce..0x1000a8de exits
//    after its subtract (acc 0) and the next clock callbacks skip (cmp [esi+0x54],0 at 0x1000a885).
//  - Holds for injected events (cfg.events): the same hold at day d0+k, the game thread posts the event message, waits
//    holdMs, then sc3_simclock_resume 0x1000a145 (fastcall clock) releases the clock.
//  - Game thread (the thread that pumps PeekMessageA/DispatchMessageA): once a city is loaded, posts resume
//    0xc2a35d80 while the user pause city+0x140 > 0 and speed 0xc2684065(cfg.speed) [SIMCITY 0x10002fa6]; saves on
//    request through the game's Save command (CLSID 0x410438DD, sc3autosave game_save recipe, city vt+0x21c/0x220).
//  - Optional time trace: counts callers of the time / rand imports on the clock thread inside and outside tick_day.
'use strict';

let cfg = { pin: false, base: 0x5eed1202, days: 60, speed: 3, settleMs: 8000, events: [], traceTime: false,
            disasters: -1, holdMs: 1500, eventDays: [], stops: null, fixB8: false };
const T0 = Date.now();
function log(s) { send({ t: 'log', ms: Date.now() - T0, s: s }); }

// ------------------------------------------------------------------ FPU state (mpe2, E2): x87 control word + MXCSR
// of the CALLING thread: mov eax,[esp+4] / fnstcw [eax] / stmxcsr [eax+4] / ret. Read inside hooks on the sim (clock)
// thread and on the game thread. Frida's interceptor does not set either register.
let fpuFn = null, fpuBuf = null, fpuCode = null;   // all kept global: a GC'd code page = access violation
const fpuLog = [];
function fpu(where) {
  try {
    if (!fpuFn) {
      const code = fpuCode = Memory.alloc(Process.pageSize);
      code.writeByteArray([0x8b, 0x44, 0x24, 0x04, 0xd9, 0x38, 0x0f, 0xae, 0x58, 0x04, 0xc3]);
      Memory.protect(code, Process.pageSize, 'rwx');
      fpuFn = new NativeFunction(code, 'void', ['pointer'], 'mscdecl', { exceptions: 'propagate' });
      fpuBuf = Memory.alloc(16);
    }
    fpuBuf.writeU32(0xffff); fpuBuf.add(4).writeU32(0xffffffff);
    fpuFn(fpuBuf);
    const r = { where: where, cw: '0x' + fpuBuf.readU16().toString(16), mxcsr: '0x' + (fpuBuf.add(4).readU32() >>> 0).toString(16) };
    if (fpuLog.length < 200) fpuLog.push(r);
    return r;
  } catch (e) { return { where: where, err: '' + e }; }
}

// ------------------------------------------------------------------ seeds
const SEED_PAT = '8b 44 24 04 56 83 f8 ff 8b f1 75 06 ff 15 ?? ?? ?? ?? 89 06 89 46 04 5e c2 04 00';
const seedSites = {};          // key -> {n, first:[...], tids:{}}
let seedCalls = 0;
const hooked = {};
function fnv1a(str) {
  let h = 0x811c9dc5;
  for (let i = 0; i < str.length; i++) { h ^= str.charCodeAt(i); h = Math.imul(h, 0x01000193) >>> 0; }
  return h >>> 0;
}
function modOf(p) {
  const m = Process.findModuleByAddress(p);
  return m ? m.name + '+0x' + p.sub(m.base).toString(16) : p.toString();
}
function hookSeeds(m) {
  if (hooked[m.name.toLowerCase()]) return;
  hooked[m.name.toLowerCase()] = true;
  let found = [];
  for (const r of m.enumerateRanges('r-x')) {
    try { found = found.concat(Memory.scanSync(r.base, r.size, SEED_PAT)); } catch (e) {}
  }
  for (const f of found) {
    const seed = f.address;
    const mname = m.name;
    Interceptor.attach(seed, {
      onEnter(args) {
        // reached through cRZRandom::cRZRandom (push esi / push arg / call Seed / and [esi+8],0): take the ctor's caller
        let site = this.returnAddress;
        if (site.readU32() === 0x00086683) site = this.context.esp.add(12).readPointer();
        const key = modOf(site);
        let s = seedSites[key];
        if (!s) s = seedSites[key] = { n: 0, first: [], tids: {}, seedmod: mname };
        const orig = args[0].toUInt32();
        if (s.first.length < 3) s.first.push(orig >>> 0);
        s.tids[this.threadId] = (s.tids[this.threadId] || 0) + 1;
        seedCalls++;
        if (cfg.pin) {
          let v = (fnv1a(key + '#' + s.n) ^ cfg.base) >>> 0;
          if (v === 0xffffffff) v = 0x12345678;
          args[0] = ptr(v);
        }
        s.n++;
      }
    });
    log('SEED hook ' + mname + ' Seed at ' + modOf(seed));
  }
  if (!found.length) log('SEED none in ' + m.name);
}

// ------------------------------------------------------------------ static RNGs (mpquake, 2026-12-03)
// Every sim DLL has global cRZRandom objects built by a static initializer: push -1 / mov ecx, G / call ctor / ret
// (SIMGEOM 0x1000428d -> G 0x100308c0, SIMDSTR 0x10004ff3 -> 0x1003a710, SIMRCI 0x10039a5c -> 0x100587d0, STRTSIM 20 of
// them, ...). The initializer runs when the DLL initializes, BEFORE the module observer installs the Seed hook, so its
// Seed(-1) = timeGetTime() is never pinned (mpquake q5: no DLL initializer site in the seed-site list; SIMGEOM
// 0x100308c0's first 2-way draw at load differs between pinned twins). With cfg.pin the state words +0 and +4 (what Seed
// writes, 0x1001614e: mov [esi],eax / mov [esi+4],eax) are set to fnv1a("<module>+<init offset>#static") ^ base.
// If the initializer has not run yet when this fires, its later Seed call goes through the pinned Seed hook instead.
const STATIC_INIT_PAT = '6a ff b9 ?? ?? ?? ?? e8 ?? ?? ?? ?? c3';
const RZ_CTOR_BYTES = [0x56, 0x8b, 0xf1, 0xff, 0x74, 0x24, 0x08, 0xe8, 0x0a, 0x00, 0x00, 0x00, 0x83, 0x66, 0x08, 0x00, 0x8b, 0xc6, 0x5e, 0xc2, 0x04, 0x00];
const staticPins = [];
const staticDone = {};
function pinStatics(m) {
  if (!cfg.pin || cfg.pinStatic === false || staticDone[m.name.toLowerCase()]) return;
  staticDone[m.name.toLowerCase()] = true;
  let found = [];
  for (const r of m.enumerateRanges('r-x')) {
    try { found = found.concat(Memory.scanSync(r.base, r.size, STATIC_INIT_PAT)); } catch (e) {}
  }
  let n = 0;
  for (const f of found) {
    try {
      const a = f.address;
      const tgt = a.add(12).add(a.add(8).readS32());
      const tb = new Uint8Array(tgt.readByteArray(RZ_CTOR_BYTES.length));
      if (!RZ_CTOR_BYTES.every((b, i) => tb[i] === b)) continue;
      const g = ptr(a.add(3).readU32());
      const key = modOf(a) + '#static';
      let v = (fnv1a(key) ^ cfg.base) >>> 0;
      if (v === 0xffffffff) v = 0x12345678;
      const was = g.readU32() >>> 0;
      g.writeU32(v); g.add(4).writeU32(v);
      staticPins.push([key, modOf(g), was, v]);
      n++;
    } catch (e) { log('SEED static ' + m.name + ' ' + e); }
  }
  if (n) log('SEED static ' + m.name + ': ' + n + ' global cRZRandom pinned');
}

// ------------------------------------------------------------------ clock
let tier1 = 0, tier2 = 0; const simCmds = [];
let sched = null, simBusy = 0, drainOk = 0, saveDrainOk = 0, saveWaitAt = 0, nativeSave = null;
let clock = null, d0 = -1, simTid = -1, inDay = 0, dayCalls = 0, stopped = false, held = 0;
let pendingEvent = null;       // {msg:[a,b,c,d], day}
const stopsDone = [];          // mpe2: stop days reached (cfg.stops)
let pendingRelease = false;
const dayLog = [];
let resumeFn = null;
// sim command queue length: FUN_1000155b reads it as (*(sched+0x14))->vt+0x70 [SIMCITY 0x1000155b]
function simQueue() {
  if (!sched) return -1;
  const q = sched.add(0x14).readPointer();
  return new NativeFunction(q.readPointer().add(0x70).readPointer(), 'uint32', ['pointer'], 'thiscall', { exceptions: 'propagate' })(q);
}
function holdClock(why) {
  // inside tick_day's onLeave: the clock lock +0x6c is held by this thread (outer callback 0x1000a854 entered it)
  clock.add(0x54).writeU32(clock.add(0x54).readU32() + 1);
  clock.add(0x5c).writeU32(clock.add(0x60).readU32());
  held++;
  log('HOLD ' + why + ' day ' + clock.add(0x4c).readU32() + ' pausecount ' + clock.add(0x54).readU32());
}
function hookClock(m) {
  const tick = m.base.add(0xaa4d);
  resumeFn = new NativeFunction(m.base.add(0xa145), 'uint8', ['pointer'], 'fastcall', { exceptions: 'propagate' });
  Interceptor.attach(tick, {
    onEnter(args) {
      if (!clock) {
        clock = this.context.ecx; simTid = this.threadId;
        d0 = clock.add(0x4c).readU32();
        log('CLOCK ' + clock + ' tid ' + simTid + ' d0 ' + d0 + ' speed ' + clock.add(0x50).readU32() +
            ' ms/day ' + clock.add(0x60).readU32() + ' tier1 ' + clock.add(0x68).readU32());
        send({ t: 'clock', d0: d0, tid: simTid });
        log('FPU ' + JSON.stringify(fpu('clock first tick_day')));
      }
      if (this.threadId !== simTid) log('WARN tick_day on tid ' + this.threadId);
      inDay = 1; dayCalls++;
    },
    onLeave() {
      inDay = 0;
      const day = clock.add(0x4c).readU32(), k = day - d0;
      if (k <= 3 || k % 10 === 0) log('DAY +' + k);
      const isStop = cfg.stops ? cfg.stops.indexOf(k) >= 0 && stopsDone.indexOf(k) < 0 : (k === cfg.days && !stopped);
      if (isStop) {
        stopsDone.push(k);
        if (typeof e3stopJournal === 'function') e3stopJournal();
        if (!cfg.stops || k === cfg.stops[cfg.stops.length - 1]) stopped = true;
        holdClock('stop');
        log('FPU ' + JSON.stringify(fpu('clock stop +' + k)));
        for (const o of dstrObjs) {
          try { log('DSTR at stop obj ' + o + ' +0xb8 = 0x' + (o.add(0xb8).readU32() >>> 0).toString(16) + ' +0xa4 = ' + o.add(0xa4).readU8()); } catch (e) {}
        }
        send({ t: 'stopped', day: day, k: k });
        return;
      }
      for (const e of cfg.events) {
        if (e.day === k && !e.done) {
          e.done = true;
          holdClock('event ' + e.name);
          pendingEvent = e;
        }
      }
    }
  });
  log('CLOCK hook tick_day at ' + modOf(tick));
  // tier counters + sim-thread command log (sc3_simthread_run_command 0x10001675, command code = *arg0)
  Interceptor.attach(m.base.add(0xa915), { onEnter() { tier1++; } });
  Interceptor.attach(m.base.add(0xa9b1), { onEnter() { tier2++; } });
  Interceptor.attach(m.base.add(0x1675), {
    onEnter(args) {
      sched = this.context.ecx; simBusy++;
      if (cfg.traceTime) {
        let c = -1; try { c = args[0].readU32(); } catch (e) {}
        const day = clock ? clock.add(0x4c).readU32() - d0 : -1;
        if (simCmds.length < 200000) simCmds.push([c, day, tier1, tier2, who(this.threadId)]);
      }
    },
    onLeave() { simBusy--; }
  });
  if (cfg.traceTime) {
    for (const [off, nm] of [[0xa0ec, 'clock_pause'], [0xa145, 'clock_resume']]) {
      Interceptor.attach(m.base.add(off), { onEnter() {
        const k = nm + ' ' + who(this.threadId) + ' from ' + modOf(this.returnAddress);
        bump(k);
        if (diag[k] <= 2) { try { log('BT ' + k + ': ' + Thread.backtrace(this.context, Backtracer.FUZZY).slice(0, 10).map(modOf).join(' < ')); } catch (e) {} }
      } });
    }
  }
}

// ------------------------------------------------------------------ time trace (optional)
const timeCallers = {};
function traceTime() {
  const names = [['winmm.dll', 'timeGetTime'], ['kernel32.dll', 'QueryPerformanceCounter'], ['kernel32.dll', 'GetTickCount'],
                 ['kernel32.dll', 'GetLocalTime'], ['kernel32.dll', 'GetSystemTimeAsFileTime'], ['kernel32.dll', 'GetSystemTime'],
                 ['msvcrt.dll', 'time'], ['msvcrt.dll', '_ftime'], ['msvcrt.dll', 'rand'], ['msvcrt.dll', 'clock']];
  for (const [dll, fn] of names) {
    let a = null;
    try { a = Process.getModuleByName(dll).findExportByName(fn); } catch (e) {}
    if (!a) { log('TRACE no ' + dll + '!' + fn); continue; }
    const tag = fn;
    Interceptor.attach(a, {
      onEnter() {
        const tid = this.threadId;
        let where;
        if (tid === simTid) where = inDay ? 'day' : 'clockthread';
        else if (tid === gameTid) where = 'game';
        else if (tag === 'rand') where = 'tid' + tid;
        else return;
        if (tag !== 'rand' && where === 'game') return;   // game-thread time reads are the frame loop
        const key = where + ' ' + tag + ' ' + modOf(this.returnAddress);
        timeCallers[key] = (timeCallers[key] || 0) + 1;
      }
    });
  }
  log('TRACE on');
}

// ------------------------------------------------------------------ game thread
let gameTid = -1, exe = null, cityAt = 0, started = false, pendingSave = null, lastTick = 0, evPostedAt = 0;
let disSet = false;
function rp(p) { try { return p.readPointer(); } catch (e) { return NULL; } }
function getCity() {
  const app = rp(exe.add(0xfa86c));
  if (app.isNull()) return null;
  const city = rp(app.add(0x48));
  if (city.isNull()) return null;
  const sc = Process.findModuleByName('SIMCITY.DLL');
  if (!sc || !rp(city).equals(sc.base.add(0x13260))) return null;
  return city;
}
function msgService() {
  const fw = rp(exe.add(0xFAB74));
  if (fw.isNull()) return null;
  const out = Memory.alloc(4); out.writePointer(NULL);
  const getsvc = new NativeFunction(rp(rp(fw).add(0x10)), 'uint32', ['pointer', 'uint32', 'uint32', 'pointer'], 'thiscall',
                                    { exceptions: 'propagate' });
  getsvc(fw, 0x64063387, 0xC1085722, out);
  const srv = out.readPointer();
  const gz = Process.findModuleByName('GZServiceD.dll');
  if (srv.isNull() || !gz || !rp(srv).equals(gz.base.add(0x14618))) return null;
  return srv;
}
function post(id, a, b, c) {
  const srv = msgService();
  if (!srv) { log('POST no service'); return false; }
  const m = Memory.alloc(16);
  m.writeU32(id); m.add(4).writeU32(a >>> 0); m.add(8).writeU32((b || 0) >>> 0); m.add(12).writeU32((c || 0) >>> 0);
  const fn = new NativeFunction(rp(rp(srv).add(0x10)), 'uint32', ['pointer', 'pointer', 'uint32'], 'thiscall',
                                { exceptions: 'propagate' });
  fn(srv, m, 0);
  return true;
}
function vfn(obj, off, ret, args) {
  return new NativeFunction(rp(rp(obj).add(off)), ret, ['pointer'].concat(args), 'thiscall', { exceptions: 'propagate' });
}
let inSave = false, saveStep = '';
function doSave(path) {
  inSave = true;
  try { return doSave1(path); } catch (e) { throw new Error(e + ' (step ' + saveStep + ')'); } finally { inSave = false; }
}
function doSave1(path) {
  saveStep = 'city';
  const city = getCity();
  if (!city) return 'no city';
  const gnew = new NativeFunction(exe.add(0xB4890), 'pointer', ['uint32'], 'mscdecl', { exceptions: 'propagate' });
  const gdir = new NativeFunction(exe.add(0x84573), 'pointer', [], 'mscdecl', { exceptions: 'propagate' });
  const varCtor = new NativeFunction(exe.add(0x6ECC0), 'void', ['pointer'], 'thiscall', { exceptions: 'propagate' });
  const varStr = new NativeFunction(exe.add(0x6F896), 'void', ['pointer', 'pointer', 'uint32'], 'thiscall', { exceptions: 'propagate' });
  const dir = gdir();
  if (dir.isNull()) return 'no director';
  const out = Memory.alloc(4); out.writePointer(NULL);
  const ok1 = vfn(dir, 0x0c, 'uint32', ['uint32', 'uint32', 'pointer'])(dir, 0x410438DD, 0x006856F7, out) & 0xff;
  const cmd = out.readPointer();
  if (!ok1 || cmd.isNull()) return 'create failed';
  saveStep = 'pause';
  vfn(city, 0x21c, 'uint32', [])(city);                                  // as the menu save (SimHiddenPause)
  saveStep = 'args';
  const v = gnew(0x28);
  varCtor(v);
  const ps = Memory.allocAnsiString(path);
  varStr(v, ps, path.length);
  vfn(v, 0x04, 'uint32', [])(v);
  vfn(cmd, 0x0c, 'uint32', ['pointer'])(cmd, v);
  vfn(v, 0x08, 'uint32', [])(v);
  saveStep = 'execute';
  const ok = vfn(cmd, 0x2c, 'uint32', [])(cmd) & 0xff;
  saveStep = 'after';
  vfn(cmd, 0x08, 'uint32', [])(cmd);
  vfn(city, 0x220, 'uint32', [])(city);
  return ok ? 'ok' : 'command returned 0';
}
function prefsByte() {
  const app = rp(exe.add(0xfa86c));
  if (app.isNull()) return null;
  const prefs = rp(app.add(0x30 + 0xc8));                    // cISC3App at app+0x30, GetAppPreferences 0x004063bd
  if (prefs.isNull()) return null;
  return prefs.add(0x84 + 2);                                // SimPrefs 0x00408f91 = +0x84, bEnableDisasters +2 [CV]
}
function gameTick() {
  const now = Date.now();
  if (now - lastTick < 40) return;
  lastTick = now;
  if (cfg.disasters >= 0 && !disSet) {
    const p = prefsByte();
    if (p) { const was = p.readU8(); p.writeU8(cfg.disasters); disSet = true; log('PREFS bEnableDisasters ' + was + ' -> ' + cfg.disasters); }
  }
  const city = getCity();
  if (!city) { cityAt = 0; return; }
  if (!cityAt) { cityAt = now; log('CITY ' + city + ' user pause ' + city.add(0x140).readU32() + ' hidden ' + city.add(0x144).readU32()); log('FPU ' + JSON.stringify(fpu('game city loaded'))); }
  if (!started && now - cityAt > cfg.settleMs) {
    const up = city.add(0x140).readU32(), hid = city.add(0x144).readU32();
    if (hid) { if ((now / 1000 | 0) % 5 === 0) log('WAIT hidden pause ' + hid); return; }
    post(0xc2684065, cfg.speed);
    for (let i = 0; i < up; i++) post(0xc2a35d80, 0);
    started = true;
    log('START posted speed ' + cfg.speed + ' and ' + up + ' resume(s)');
    send({ t: 'started' });
  }
  if (pendingEvent) {
    if (!evPostedAt && (cfg.drain || pendingEvent.action)) {
      // lockstep rule under test: post only once the sim thread has drained its queue and is idle (2 ticks in a row)
      const ql = simQueue();
      if (ql === 0 && simBusy === 0) drainOk++; else drainOk = 0;
      if (drainOk < 2) return;
      if (drainOk === 2) log('DRAIN queue empty, sim idle, posting');
    }
    if (!evPostedAt && pendingEvent.action) {           // mpe2 E3: tool steps (e3.js), one per tick, inside the hold
      if (!e3kick(pendingEvent)) return;
      evPostedAt = now;
      log('EVENT ' + pendingEvent.name + ' steps done, queue ' + simQueue());
    } else if (!evPostedAt) {
      const e = pendingEvent;
      let ql = -2; try { ql = simQueue(); } catch (x) {}
      post(e.msg[0], e.msg[1], e.msg[2], e.msg[3]);
      evPostedAt = now;
      log('EVENT queue at post ' + ql + ' simBusy ' + simBusy);
      log('EVENT posted ' + e.name);
    } else if (now - evPostedAt > cfg.holdMs) {
      const r = resumeFn(clock);
      log('EVENT ' + pendingEvent.name + ' released, resume ' + r + ' pausecount ' + clock.add(0x54).readU32());
      held--;
      pendingEvent = null; evPostedAt = 0;
    }
  }
  if (pendingSave) {
    // mpmods: save only on a drained sim queue with the sim thread idle for 2 ticks (the rule events use). The sim runs
    // behind the clock (E1), so a save 2 s after the clock stop can catch one game mid-command: r4 (all mods,
    // lockstep) saved A and B at +180 with 11 sections different, then +365 was equal again apart from the ticker.
    // cfg.saveDrain = false keeps the old behaviour.
    if (cfg.saveDrain !== false && !nativeSave) {
      let ql = -2; try { ql = simQueue(); } catch (x) {}
      if (ql === 0 && simBusy === 0) saveDrainOk++; else { saveDrainOk = 0; if (!saveWaitAt) saveWaitAt = now; }
      if (saveDrainOk < 2) return;
      if (saveWaitAt) { log('SAVE waited ' + (now - saveWaitAt) + ' ms for an empty sim queue'); saveWaitAt = 0; }
      saveDrainOk = 0;
    }
    // mpmods: with sc3autosave loaded, the save runs natively from the game's own message loop (its export
    // sc3autosave_save_path posts the request). Called from here, inside a Frida hook, the game's Save failed about
    // half the time on 1024 cities ("system error", big2 / big5 / big6) while sc3autosave's own saves never did (as1).
    const asMod = Process.findModuleByName('sc3autosave.dll');
    const asSave = asMod ? asMod.findExportByName('sc3autosave_save_path') : null;
    const asState = asMod ? asMod.findExportByName('sc3autosave_save_state') : null;
    if (asSave && asState && !cfg.saveInHook) {
      const st = new NativeFunction(asState, 'int', [], 'mscdecl');
      if (!nativeSave) {
        const ok = new NativeFunction(asSave, 'int', ['pointer'], 'mscdecl')(Memory.allocAnsiString(pendingSave));
        if (!ok) { log('SAVE native request refused, saving in the hook'); }
        else { nativeSave = { path: pendingSave, t0: now }; return; }
      } else {
        const v = st();
        if (v === -1) return;
        const p = nativeSave.path, r = v === 1 ? 'ok' : v === 0 ? 'command returned 0' : 'threw 0x' + (v >>> 0).toString(16);
        log('SAVE ' + p + ' -> ' + r + ' (native, ' + (now - nativeSave.t0) + ' ms)');
        nativeSave = null; pendingSave = null;
        send({ t: 'saved', r: r, path: p });
        return;
      }
    }
    const p = pendingSave; pendingSave = null;
    let r;
    try { r = doSave(p); } catch (e) { r = 'threw ' + e; }
    log('SAVE ' + p + ' -> ' + r);
    log('FPU ' + JSON.stringify(fpu('game after save')));
    send({ t: 'saved', r: r, path: p });
  }
  if (pendingRelease) {                                  // mpe2 multi-stop: release the stop hold after the save
    pendingRelease = false;
    const r = resumeFn(clock);
    held--;
    log('RELEASE stop hold, resume ' + r + ' pausecount ' + clock.add(0x54).readU32());
    send({ t: 'released', day: clock.add(0x4c).readU32() });
  }
}
function hookGameThread() {
  const u32 = Process.getModuleByName('user32.dll');
  for (const fn of ['PeekMessageA', 'GetMessageA', 'PeekMessageW']) {
    const a = u32.findExportByName(fn);
    if (!a) continue;
    Interceptor.attach(a, {
      onLeave() {
        if (gameTid === -1) { gameTid = this.threadId; log('GAME thread ' + gameTid + ' via ' + fn); }
        if (this.threadId !== gameTid) return;
        try { gameTick(); } catch (e) { log('TICK threw ' + e + ' ' + e.stack); }
      }
    });
  }
}

// ------------------------------------------------------------------ ticker message ids (SC3U 0x00444b7c)
const tickerIds = [];
function hookTicker() {
  Interceptor.attach(exe.add(0x44b7c), {
    onLeave(ret) {
      const tid = this.threadId;
      const who = tid === gameTid ? 'game' : tid === simTid ? 'clock' : 'tid' + tid;
      const day = clock ? clock.add(0x4c).readU32() - d0 : -1;
      if (tickerIds.length < 2000) tickerIds.push([ret.toUInt32(), who, modOf(this.returnAddress), day]);
    }
  });
}

// ------------------------------------------------------------------ disaster instance changes (SIMDSTR 0x10007f3d)
const dstr = [];
const dstrObjs = [];
let dstrBt = 0;
const diag = {};
const fsmLog = [];
function who(tid) { return tid === gameTid ? 'game' : tid === simTid ? 'clock' : 'tid' + tid; }
function bump(k) { diag[k] = (diag[k] || 0) + 1; }
function hookDstr(m) {
  if (cfg.traceTime) {
    // CRT-rand shuffle (std::random_shuffle shape) and its caller, the target picker
    Interceptor.attach(m.base.add(0x1b95d), { onEnter() { bump('shuffle 0x1001b95d ' + who(this.threadId) + ' from ' + modOf(this.returnAddress)); } });
    Interceptor.attach(m.base.add(0x29fe), { onEnter() {      // sc3_dstr_disaster_tick_fsm, this = instance
      const o = this.context.ecx; let ph = -1, n = -1;
      try { ph = o.add(0x28b0).readU32(); n = o.add(0x28b4).readU32(); } catch (e) {}
      bump('fsm ' + who(this.threadId) + ' from ' + modOf(this.returnAddress));
      if (fsmLog.length < 20000) fsmLog.push([who(this.threadId), ph, n, tier1, simCmds.length]);
    } });
    Interceptor.attach(m.base.add(0x19cf6), { onEnter() { bump('select_targets 0x10019cf6 ' + who(this.threadId) + ' from ' + modOf(this.returnAddress)); } });
  }
  Interceptor.attach(m.base.add(0x7f3d), {
    onEnter(args) {
      if (cfg.traceTime && dstrBt < 4) {
        dstrBt++;
        try { log('DSTR bt ' + who(this.threadId) + ': ' + Thread.backtrace(this.context, Backtracer.FUZZY).slice(0, 14).map(modOf).join(' < ')); } catch (e) {}
      }
      this.mgr = this.context.ecx; this.inst = args[0]; this.type = args[1].toInt32();
      this.pre = this.mgr.add(0xb4).readU32();
      let vt = NULL, get = NULL;
      try { vt = this.inst.readPointer(); get = vt.add(0x34).readPointer(); } catch (e) {}
      this.vt = vt; this.get = get;
    },
    onLeave() {
      const post = this.mgr.add(0xb4).readU32();
      const day = clock ? clock.add(0x4c).readU32() - d0 : -1;
      const rec = { day: day, type: this.type, inst: this.inst.toString(), vt: modOf(this.vt), get: modOf(this.get),
                    pre: this.pre >>> 0, post: post >>> 0, tid: this.threadId === gameTid ? 'game' : this.threadId === simTid ? 'clock' : 'tid' + this.threadId };
      try { rec.instHex = this.inst.readByteArray(0x80) ? Array.from(new Uint8Array(this.inst.readByteArray(0x80))).map(b => ('0' + b.toString(16)).slice(-2)).join('') : ''; } catch (e) {}
      if (dstr.length < 500) dstr.push(rec);
      log('DSTR change t1 ' + tier1 + ' t2 ' + tier2 + ' day +' + day + ' type ' + this.type + ' inst ' + this.inst + ' vt ' + rec.vt + ' get ' + rec.get + ' b4 ' + rec.pre + ' -> ' + rec.post + ' ' + rec.tid);
    }
  });
  log('DSTR hook at ' + modOf(m.base.add(0x7f3d)));
  // disaster layer ctor 0x10007978: obj+0xb8 is not initialised there (0x10007a4a..0x10007a56 skip it), saved by
  // 0x10008ebe as [edi+0xb4] with edi = obj+4, and never read back by the load 0x100089c3 (it fills obj+0xd4/+0xd8)
  Interceptor.attach(m.base.add(0x7978), {
    onEnter() { this.obj = this.context.ecx; },          // __fastcall, obj in ecx
    onLeave() {
      const o = this.obj;
      try {
        log('DSTR layer ctor obj ' + o + ' +0xb8 = 0x' + (o.add(0xb8).readU32() >>> 0).toString(16) + ' +0xa4 = ' + o.add(0xa4).readU8());
        dstrObjs.push(o);
        if (cfg.fixB8) { o.add(0xb8).writeU32(0); log('DSTR fixB8: obj+0xb8 = 0 (E1 finding 2, uninitialised by the ctor)'); }
      } catch (e) { log('DSTR layer ctor read failed ' + e); }
    }
  });
}

// ------------------------------------------------------------------ files the game opens (mpe2: which data the stock run reads)
const filesOpened = {};
function hookFiles() {
  const kb = Process.getModuleByName('kernelbase.dll');
  for (const [fn, wide] of [['CreateFileW', true], ['CreateFileA', false]]) {
    const a = kb.findExportByName(fn);
    if (!a) continue;
    Interceptor.attach(a, { onEnter(args) {
      let p = null;
      try { p = wide ? args[0].readUtf16String() : args[0].readAnsiString(); } catch (e) {}
      if (!p) return;
      const k = p.toLowerCase();
      if (filesOpened[k] === undefined) { if (Object.keys(filesOpened).length >= 20000) return; filesOpened[k] = 0; }
      filesOpened[k]++;
    } });
  }
}

// ------------------------------------------------------------------ setup
function onModule(m) {
  const n = m.name.toLowerCase();
  if (n.endsWith('.dll') && (n.startsWith('sim') || n.startsWith('strtsim') || n === 'audio.dll' || n === 'scenario.dll' ||
      n === 'simtransit.dll' || n === 'simvariables.dll')) { hookSeeds(m); pinStatics(m); }
  if (n === 'simcity.dll') hookClock(m);
  if (n === 'simdstr.dll') hookDstr(m);
  if (typeof e3OnModule === 'function') e3OnModule(m);
  if (n === 'msvcrt.dll' && cfg.traceTime && !traceOn) { traceOn = true; }
}
let traceOn = false;
rpc.exports = {
  init(c) {
    // mpmods: OutputDebugString raises 0x40010006 on the calling thread. When a mod logs (sc3resize's log function
    // calls OutputDebugStringA for every line, e.g. DLGSTAY when the save progress box shows) while twin.js's Save
    // call runs inside a Frida Interceptor callback, Frida turns that exception into "system error" and the Save is
    // aborted half way (big2 A +60, big5 B +60: each failing save has a DLGSTAY line at that moment, no clean save
    // has one). The mods only use it for a debugger; their file logs are unchanged. cfg.keepOds = true keeps it.
    if (!cfg.keepOds) {
      const nop = new NativeCallback(function (s) { }, 'void', ['pointer'], 'stdcall');
      for (const mn of ['kernelbase.dll', 'kernel32.dll']) {
        let mm = null; try { mm = Process.getModuleByName(mn); } catch (e) {}
        if (!mm) continue;
        for (const fn of ['OutputDebugStringA', 'OutputDebugStringW']) {
          const a = mm.findExportByName(fn);
          if (a) { try { Interceptor.replace(a, nop); } catch (e) { log('ODS replace ' + mn + '!' + fn + ' ' + e); } }
        }
      }
      log('ODS OutputDebugStringA/W are no-ops in this game (twin.js save calls run inside Frida callbacks)');
    }
    // mpmods: log (never handle) access violations, so a native fault inside a call (Save "system error") has an address
    let excN = 0;
    Process.setExceptionHandler(d => {
      if (!inSave || excN >= 40) return false;          // sc3resize probes memory under __try all the time: only in a save
      excN++;
      let bt = '';
      try { bt = Thread.backtrace(d.context, Backtracer.FUZZY).slice(0, 8).map(modOf).join(' < '); } catch (e) {}
      log('EXC #' + excN + ' ' + d.type + ' at ' + modOf(d.address) + ' ' + JSON.stringify(d.memory || {}) + ' tid ' +
          Process.getCurrentThreadId() + ' bt ' + bt);
      return false;
    });
    Object.assign(cfg, c);
    exe = Process.enumerateModules()[0].base;
    hookSeeds(Process.enumerateModules()[0]);                 // SC3U.exe's own copy 0x00473dc4
    for (const m of Process.enumerateModules()) onModule(m);
    Process.attachModuleObserver({ onAdded(m) { try { onModule(m); } catch (e) { log('MOD ' + m.name + ' ' + e); } } });
    hookGameThread();
    hookTicker();
    hookFiles();
    log('INIT pin=' + cfg.pin + ' days=' + cfg.days + ' stops=' + JSON.stringify(cfg.stops) + ' fixB8=' + cfg.fixB8 + ' speed=' + cfg.speed + ' events=' + JSON.stringify(cfg.events));
    return true;
  },
  trace() { if (cfg.traceTime) traceTime(); return true; },
  save(path) { pendingSave = path; return true; },
  release() { pendingRelease = true; return true; },
  e3replay(steps) { E3.replay = steps; log('E3 replay steps received: ' + JSON.stringify(steps)); return true; },
  xreport() {                                            // mpquake: reports of --agent files (quake.js, fix.js)
    const r = typeof quakeReport === 'function' ? quakeReport() : {};
    if (typeof fixReport === 'function') r.fix = fixReport();
    return r;
  },
  e3report() { return typeof e3report === 'function' ? e3report() : null; },
  modules() { return Process.enumerateModules().map(m => ({ name: m.name, base: m.base.toString(), size: m.size, path: m.path })); },
  state() {
    return { clock: clock ? clock.toString() : null, d0: d0, day: clock ? clock.add(0x4c).readU32() : -1,
             pause: clock ? clock.add(0x54).readU32() : -1, started: started, stopped: stopped, held: held,
             seedCalls: seedCalls, dayCalls: dayCalls, gameTid: gameTid, simTid: simTid };
  },
  report() { return { staticPins: staticPins, seeds: seedSites, time: timeCallers, seedCalls: seedCalls, dayCalls: dayCalls, ticker: tickerIds, dstr: dstr, fpu: fpuLog, stopsDone: stopsDone, files: filesOpened, diag: diag, simCmds: simCmds, tier1: tier1, tier2: tier2, fsm: fsmLog }; }
};
