// step.js - the day-locked turn engine (stream mpstep, 2026-12-03). Appended after re/tools/mpe1/twin.js and
// re/tools/mpe2/e3.js by lockstep.py; uses their globals (log, clock, d0, sched, simTid, gameTid, resumeFn, getCity,
// doSave, post, modOf, E3, e3kick, e3State) and adds its own listeners, so twin.js and e3.js stay unchanged.
//
// A turn is L game days. At a turn boundary (day k = d0 + T*L, tick_day 0x1000aa4d onLeave on the clock thread):
//   hold    clock pause count +0x54 += 1, accumulator +0x5c = ms/day +0x60, so the catch-up loop ends after its
//           subtract and the clock callbacks skip until resume [CONFIRMED @ SIMCITY 0x1000a885, twin.js holdClock].
//   drain   the sim runs behind the clock: sc3_simthread_run_command 0x10001675 executes queued commands on the sim
//           thread (loop FUN_100014dc: pop vt+0x68, throttle FUN_1000155b, hidden-pause wait FUN_100015fb, run).
//           The engine pushes (from the game thread, never under the clock lock) a MARKER command (code 0x4d505354, not a case of the switch: the default branch
//           returns and the loop goes on, it exits only on code 2) through the queue's own push (queue sched+0x14,
//           vt+0x0c, the call FUN_1000155b uses for command 0). The queue is FIFO with one consumer, so when the
//           marker runs, every command queued before the hold has finished. Drained = the marker finished AND the
//           queue count (vt+0x70) is 0 at a run_command exit on the sim thread (nothing in flight: the only popper is
//           that thread). No polling, no time window.
//   msgs    with cfg.step.msgSync: wait until the game thread has dispatched the messages the sim posted (marker
//           message through the same queue, see stOnGzsvc); the hash and the commands come after it.
//   hash    with cfg.step.hash and mphash.js loaded after this file (it sets ST.hashFn): the state hash of day k,
//           taken here, held and drained, and sent with the report.
//   report  send {t:'turn', k}. With the barrier (cfg.step.window 0) the game waits for the controller's go(k).
//           With a window W > 0 the controller grants turns ahead; the game holds only at a boundary past its
//           grant, or one with commands / a save / the stop.
//   work    on the game thread (PeekMessage onLeave, twin.js gameTid): save (twin doSave) if asked, then the turn's
//           commands through e3.js (thread timer, so the tools' calls are outside any Frida callback), then a
//           second marker drain (cfg.step.drainAfter), then resume (sc3_simclock_resume 0x1000a145).
// Free mode (cfg.step.mode 'free'): no holds, only the per-day clock and sim timings (the free-running baseline).
// Turbo (cfg.step.msPerDay > 0): clock +0x60 = that many ms per day after the speed message, so days run as fast as
// the sim allows (the throttle FUN_1000155b still pauses the clock at 4 waiting commands).
'use strict';

const ST = {
  cfg: { mode: 'turn', L: 1, window: 0, msPerDay: 0, periodMs: 0, credit: false, hash: false, markFrom: 'game', msgSync: false, drainAfter: true, saveAt: {}, cmds: {}, stopK: 365, verbose: false },
  next: 0, grant: 0, state: 'run', k: -1, cur: null, turns: [], days: [], d5: [], qpcFreq: 0, marker: 0, markerDone: 0,
  simUs: 0, simBusy: 0, cmdCount: {}, cmdUs: {}, simEnterAt: 0, saveReq: null, cmdQ: null, applyAt: 0, msSet: false,
  periodSet: false, sc: null, item: null, rel: 0, stopDone: false, hookedSc: false, hookedGz: false, msgMarker: 0, lastReleaseUs: 0, err: [], hashFn: null
};
const MARKER = 0x4d505354;

let qpcFn = null, qpcBuf = null;
function us() {                                            // QueryPerformanceCounter in microseconds
  if (!qpcFn) {
    const k32 = Process.getModuleByName('kernel32.dll');
    qpcFn = new NativeFunction(k32.getExportByName('QueryPerformanceCounter'), 'int', ['pointer']);
    const f = Memory.alloc(8);
    new NativeFunction(k32.getExportByName('QueryPerformanceFrequency'), 'int', ['pointer'])(f);
    ST.qpcFreq = f.readU64().toNumber();
    qpcBuf = Memory.alloc(8);
  }
  qpcFn(qpcBuf);
  return Math.floor(qpcBuf.readU64().toNumber() * 1e6 / ST.qpcFreq);
}

function stHold(k) {
  clock.add(0x54).writeU32(clock.add(0x54).readU32() + 1);
  clock.add(0x5c).writeU32(clock.add(0x60).readU32());
}
function stQueue() {
  const q = sched.add(0x14).readPointer();
  return new NativeFunction(q.readPointer().add(0x70).readPointer(), 'uint32', ['pointer'], 'thiscall', { exceptions: 'propagate' })(q);
}
function stPushMarker(why) {
  if (!sched) { ST.err.push('marker with no sched (' + why + ')'); return false; }
  const q = sched.add(0x14).readPointer();
  if (!ST.item) ST.item = Memory.alloc(16);
  ST.marker++;
  ST.item.writeU32(MARKER); ST.item.add(4).writeU32(ST.marker); ST.item.add(8).writeU32(0); ST.item.add(12).writeU32(0);
  new NativeFunction(q.readPointer().add(0x0c).readPointer(), 'uint32', ['pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' })(q, ST.item);
  return true;
}
function stRelease(where) {
  const t = ST.cur;
  if (ST.cfg.credit && t) {
    // credit: the time spent held counts toward the next day, as if the clock had kept running (free play pacing).
    // Capped below one turn, so the next boundary is still reached by ticking days one by one. The callback adds
    // elapsed time only while the pause count is 0 (0x1000a885), and resume sets +0x58 = now (0x1000a145).
    const ms = clock.add(0x60).readU32();
    const add = Math.min(Math.floor((us() - t.hold) / 1000), ST.cfg.L * ms - 1);
    clock.add(0x5c).writeU32(clock.add(0x5c).readU32() + add);
    t.credit = add;
  }
  const r = resumeFn(clock);
  const now = us();
  if (t) { t.rel = now; t.relWhere = where; t.pause = clock.add(0x54).readU32(); ST.turns.push(t); }
  ST.lastReleaseUs = now; ST.rel++;
  ST.cur = null; ST.state = 'run';
  if (!r) ST.err.push('resume returned 0 at k ' + (t ? t.k : -1));
}
function stNeedsHold(k) {
  const c = ST.cfg;
  if (c.mode === 'free') return k === c.stopK;
  if (k === c.stopK) return true;
  if (c.window === 0) return true;                        // barrier: every boundary
  return k > ST.grant || !!c.cmds[k] || !!c.saveAt[k];
}
// after the drain: what to do without the controller (barrier games wait for go)
function stAfterDrain() {
  if (ST.cfg.msgSync) { ST.state = 'msgpost'; return; }   // the game thread posts the message marker (stGameTick)
  stReport();
}
// Message sync (mphash month-start race, re/sessions/STATUS_mphash.md): the sim posts messages for the game thread
// (monthly command 7 -> sc3_city_sim_calendar_notification 0x100054e7 -> message 0xc2a3fd82 through the message
// server's queued post vt+0x10; the land-value layer handles it on the GAME thread, GZServiceD+0x39d7). A drained sim
// queue does not mean those were handled. So after the drain the game thread posts MSGMARK through the same queued
// post (twin.js post(), vt+0x10) and the boundary goes on only once sc3_gzsvc_send_message (GZServiceD 0x10003922,
// the dispatch that holds +0x39d7) delivers it on the game thread [UNCERTAIN: FIFO order of that queue is inferred
// from the design, the run shows it if the hashes stop differing on the 1st of a month].
const MSGMARK = 0x4d50534d;
function stOnGzsvc(m) {
  if (ST.hookedGz) return;
  ST.hookedGz = true;
  Interceptor.attach(m.base.add(0x3922), {
    onEnter(args) {
      let id = 0, n = 0;
      try { id = args[0].readU32(); n = args[0].add(4).readU32(); } catch (e) { return; }
      if (id !== MSGMARK) return;
      if (this.threadId !== gameTid) ST.err.push('message marker dispatched on tid ' + this.threadId);
      if (n === ST.msgMarker && ST.state === 'msgwait') ST.state = 'msgdone';
    }
  });
  log('STEP hook GZServiceD send_message ' + modOf(m.base.add(0x3922)));
}
function stReport() {
  const t = ST.cur, c = ST.cfg;
  if (ST.hashFn && c.hash) {                              // mphash (re/tools/mphash/mphash.js): held + drained, any thread
    const t0 = us();
    try { t.hash = ST.hashFn(t.k); } catch (e) { t.hash = 'threw ' + e; }
    t.hashed = us(); t.hashUs = t.hashed - t0;
  }
  send({ t: 'turn', k: t.k, hold: t.hold, drained: t.drained, simUs: ST.simUs, hash: t.hash || null, hashUs: t.hashUs || 0 });
  if (c.mode === 'free' || t.k === c.stopK) { ST.state = 'stopped'; send({ t: 'stopped', k: t.k, day: d0 + t.k }); return; }
  if (c.window === 0 || t.k > ST.grant) { ST.state = 'wait'; return; }
  stGo(t.k, 'self');
}
function stGo(k, by) {
  const t = ST.cur;
  t.go = us(); t.goBy = by;
  const c = ST.cfg;
  if (!c.cmds[k] && !c.saveAt[k] && !ST.saveReq) { stRelease(by); return; }
  ST.state = 'work';
}

function stOnSimcity(m) {
  if (ST.hookedSc) return;
  ST.hookedSc = true; ST.sc = m;
  Interceptor.attach(m.base.add(0xaa4d), {
    onLeave() {
      if (!clock) return;
      if (ST.cfg.msPerDay > 0 && started && !ST.msSet) {
        clock.add(0x60).writeU32(ST.cfg.msPerDay);
        ST.msSet = true;
        log('STEP turbo: ms/day +0x60 = ' + ST.cfg.msPerDay + ' (tier1 +0x68 stays ' + clock.add(0x68).readU32() + ')');
      }
      const k = clock.add(0x4c).readU32() - d0;
      const now = us();
      if (ST.days.length < 4000) ST.days.push([k, now, ST.simUs]);
      if (ST.state !== 'run') { ST.err.push('tick_day k ' + k + ' while ' + ST.state); return; }
      send({ t: 'day', k: k });
      if (k < ST.next) return;
      ST.next = k + ST.cfg.L;
      if (!stNeedsHold(k)) return;
      stHold(k);
      ST.cur = { k: k, hold: now, simAtHold: ST.simUs, start: ST.lastReleaseUs };
      if (ST.cfg.markFrom === 'clock' && sched) {
        // push here, on the clock thread inside the catch-up loop's lock +0x6c: the lock state in which tick_day's
        // own day callbacks queue commands 5..8 (mphash: all queued by one tick_day call) [CONFIRMED @ 0x1000a87e]
        ST.cur.mark = now; ST.markerDone = 0; ST.state = 'drain';
        stPushMarker('hold');
      } else ST.state = 'mark';                            // the game thread pushes the marker (outside the clock lock)
    }
  });
  Interceptor.attach(m.base.add(0x1675), {
    onEnter(args) {
      this.t = us(); this.code = -1;
      try { this.code = args[0].readU32(); this.id = args[0].add(4).readU32(); } catch (e) {}
      ST.simBusy++;
    },
    onLeave() {
      const d = us() - this.t;
      ST.simBusy--;
      if (this.code === 5 && ST.d5.length < 4000) ST.d5.push([ST.d5.length + 1, us(), ST.simUs + d]);   // day k's sim work done
      if (this.code !== MARKER) {
        ST.simUs += d;
        ST.cmdCount[this.code] = (ST.cmdCount[this.code] || 0) + 1;
        ST.cmdUs[this.code] = (ST.cmdUs[this.code] || 0) + d;
      } else if (this.id === ST.marker) ST.markerDone = ST.marker;
      if ((ST.state === 'drain' || ST.state === 'drain2') && ST.markerDone === ST.marker) {
        let q = -1; try { q = stQueue(); } catch (e) {}
        if (q !== 0) return;
        const t = ST.cur, now = us();
        if (ST.state === 'drain') { t.drained = now; t.simDrain = ST.simUs; stAfterDrain(); }
        else { t.drained2 = now; stRelease('drain2'); }
      }
    }
  });
  log('STEP hooks on SIMCITY tick_day / run_command');
}

// The clock's callback timer (cRZCallbackTimer at clock+0x20, started by sc3_simclock_start 0x10009d5a with
// StartPeriodic(1000, 0), vt+0x14) wakes the catch-up loop 0x1000a854 once per 1000 ms, so stock speed 4 runs about
// 6 days per wake and a released turn waits up to 1 s for the next wake. cRZCallbackTimer::SetPeriod 0x1000bf18
// (Stop vt+0x1c, then StartPeriodic(0, 0) keeps the new +0x14) changes that period; called from the game thread.
function stSetPeriod() {
  ST.periodSet = true;
  const tm = clock.add(0x20);
  const before = tm.add(0x14).readU32();
  const r = new NativeFunction(ST.sc.base.add(0xbf18), 'uint8', ['pointer', 'uint32'], 'thiscall', { exceptions: 'propagate' })(tm, ST.cfg.periodMs);
  log('STEP clock timer period ' + before + ' -> ' + tm.add(0x14).readU32() + ' ms (SetPeriod ' + (r & 0xff) + ', vtable ' + modOf(tm.readPointer()) + ')');
}

// game thread: save, commands, release
function stGameTick() {
  if (ST.state === 'msgpost') {
    ST.msgMarker++;
    ST.cur.msgPost = us();
    ST.state = 'msgwait';
    if (!post(MSGMARK, ST.msgMarker, 0, 0)) { ST.err.push('message marker post failed at k ' + ST.cur.k); ST.state = 'msgdone'; }
    return;
  }
  if (ST.state === 'msgdone') { ST.cur.msgDone = us(); stReport(); return; }
  if (ST.state === 'mark' && sched) {
    ST.markerDone = 0; ST.state = 'drain';
    ST.cur.mark = us();
    stPushMarker('hold');
    return;
  }
  if (ST.state === 'work') {
    const t = ST.cur, c = ST.cfg, k = t.k;
    const sp = ST.saveReq || c.saveAt[k];
    if (sp) {
      ST.saveReq = null;
      const t0 = us(); let r;
      try { r = doSave(sp); } catch (e) { r = 'threw ' + e; }
      t.save = us() - t0;
      send({ t: 'saved', k: k, r: r, path: sp });
      if (k === c.stopK) { ST.state = 'stopped'; return; }
    }
    const cmds = c.cmds[k];
    if (cmds && cmds.length) {
      if (typeof mcApplyRecord === 'function') {          // mpcmds agent: e3kick keeps its state on the event object
        ST.cmdEv = { name: 'turn ' + k, day: k, steps: cmds, action: true };
        ST.resFrom = MC.results.length;
      } else {                                            // e3.js: reset its one-shot state
        E3.si = 0; E3.phase = 0; E3.installed = false;
        if (typeof e3State !== 'undefined') e3State = 0;
        ST.resFrom = E3.results.length;
        ST.cmdEv = { name: 'turn ' + k, steps: cmds };
      }
      t.apply0 = us();
      ST.state = 'applying';
    } else { stRelease('work'); return; }
  }
  if (ST.state === 'applying') {
    if (!e3kick(ST.cmdEv)) return;
    const t = ST.cur;
    t.apply1 = us();
    t.results = E3.results.slice(ST.resFrom);
    send({ t: 'applied', k: t.k, results: t.results });
    if (ST.cfg.drainAfter) { ST.markerDone = 0; ST.state = 'drain2'; stPushMarker('after apply'); }
    else stRelease('applied');
  }
  if (ST.state === 'stopped' && ST.saveReq && ST.cur) {   // a late save at the stop
    const sp = ST.saveReq; ST.saveReq = null;
    let r; try { r = doSave(sp); } catch (e) { r = 'threw ' + e; }
    send({ t: 'saved', k: ST.cur.k, r: r, path: sp });
  }
}
function stHookGame() {
  const u32 = Process.getModuleByName('user32.dll');
  for (const fn of ['PeekMessageA', 'GetMessageA']) {
    Interceptor.attach(u32.getExportByName(fn), {
      onLeave() {
        if (this.threadId !== gameTid) return;
        if (!ST.periodSet && ST.cfg.periodMs > 0 && started && clock) stSetPeriod();
        if (ST.state === 'run') return;
        try { stGameTick(); } catch (e) { ST.err.push('gameTick ' + e + ' ' + e.stack); log('STEP gameTick threw ' + e + ' ' + e.stack); }
      }
    });
  }
}

Object.assign(rpc.exports, {
  stepinit(c) {
    Object.assign(ST.cfg, c);
    ST.next = ST.cfg.L; ST.grant = ST.cfg.window * ST.cfg.L;
    us();
    const onMod = (m) => { const n = m.name.toLowerCase(); if (n === 'simcity.dll') stOnSimcity(m); if (n === 'gzserviced.dll' && ST.cfg.msgSync) stOnGzsvc(m); };
    for (const m of Process.enumerateModules()) onMod(m);
    Process.attachModuleObserver({ onAdded(m) { onMod(m); } });
    stHookGame();
    log('STEP init ' + JSON.stringify({ mode: ST.cfg.mode, L: ST.cfg.L, window: ST.cfg.window, msPerDay: ST.cfg.msPerDay, periodMs: ST.cfg.periodMs,
        stopK: ST.cfg.stopK, cmdTurns: Object.keys(ST.cfg.cmds), saveAt: ST.cfg.saveAt }));
    return true;
  },
  // barrier: release boundary k (cmds for it were given in cfg or here); window: grant turns up to day g
  go(k, cmds) {
    if (cmds) ST.cfg.cmds[k] = cmds;
    if (ST.state !== 'wait' || !ST.cur || ST.cur.k !== k) return 'not waiting at ' + k + ' (state ' + ST.state + ' at ' + (ST.cur ? ST.cur.k : -1) + ')';
    stGo(k, 'go');
    return 'ok';
  },
  grant(g) {
    if (g > ST.grant) ST.grant = g;
    if (ST.state === 'wait' && ST.cur && ST.cur.k <= ST.grant) stGo(ST.cur.k, 'grant');
    return ST.grant;
  },
  stepsave(path) { ST.saveReq = path; return true; },
  stepstate() { return { state: ST.state, k: ST.cur ? ST.cur.k : -1, next: ST.next, grant: ST.grant, day: clock ? clock.add(0x4c).readU32() - d0 : -1,
                         pause: clock ? clock.add(0x54).readU32() : -1, marker: ST.marker, markerDone: ST.markerDone, simBusy: ST.simBusy,
                         err: ST.err.slice(0, 20) }; },
  stepreport() { return { turns: ST.turns, days: ST.days, d5: ST.d5, cmdCount: ST.cmdCount, cmdUs: ST.cmdUs, simUs: ST.simUs, err: ST.err,
                          releases: ST.rel, markers: ST.marker, cfg: ST.cfg, cur: ST.cur }; }
});
