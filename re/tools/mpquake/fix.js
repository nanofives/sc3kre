// fix.js - mpquake (round 2026-12-03): the lockstep fix for disasters, as a Frida agent riding on twin.js
// (twin.py --agent re/tools/mpquake/fix.js). Uses twin.js globals: log, modOf, who, gameTid.
//
// Cause (verify/mpquake/RESULTS.md): when the sim thread removes occupants that touch network pieces (a quake, a fire,
// a tornado destroying a road), SIMGEOM's region notifiers (sc3_geom_enum_region_bbox_notify 0x100134fb,
// sc3_geom_region_enum_and_notify 0x1001364f) MessagePost (cIGZMessageServer vt+0x10) message 0x637C0DAB {rect}. The
// network manager's handler (sc3_ntwrk_mgr_message_handler SIMNTWRK 0x10013afe -> vt+0xb0 -> apply_tiling_rules /
// commit_tile_changes) then runs on the GAME thread whenever its frame loop drains the queue (GZServiceD OnTick from
// SC3U+0x5d9c5), and inserts / removes network occupants while the sim thread keeps reading and changing the same
// cells. Which retiles land before which sim reads depends on wall time.
//
// Fix: replace MessagePost. A 0x637C0DAB posted from any thread other than the game thread is delivered at once with
// MessageSend (vt+0x0c, synchronous, on the posting thread), so the retile happens at the same point of the sim
// command in every game. Everything else is passed to the original MessagePost unchanged.
// Loaded only when asked (--agent); --xcfg '{"fixNet": false}' / '{"fixOrder": false}' turn a part off. Counts are in fixReport() (xreport.json "fix").
'use strict';

const FIX_SYNC_TYPES = [0x637c0dab];
const fixStats = { posted: {}, synced: {} };
let fixInstalled = false, fixOrigPost = null, fixSend = null, fixCb = null;
function fixInstall(gz) {
  if (fixInstalled) return;
  const vt = gz.base.add(0x14618);                        // cGZMessageServer vtable (twin.js msgService check)
  const postAddr = vt.add(0x10).readPointer(), sendAddr = vt.add(0x0c).readPointer();
  fixOrigPost = new NativeFunction(postAddr, 'uint8', ['pointer', 'pointer', 'uint8'], 'thiscall', { exceptions: 'propagate' });
  fixSend = new NativeFunction(sendAddr, 'uint8', ['pointer', 'pointer'], 'thiscall', { exceptions: 'propagate' });
  fixCb = new NativeCallback(function (self, msg, flag) {
    let t = 0;
    try { t = msg.readU32() >>> 0; } catch (e) {}
    if (cfg.fixNet !== false && FIX_SYNC_TYPES.indexOf(t) >= 0) {
      const w = who(Process.getCurrentThreadId());
      const k = '0x' + t.toString(16) + ' ' + w.replace(/^tid\d+/, 'tid');
      if (w !== 'game') {
        fixStats.synced[k] = (fixStats.synced[k] || 0) + 1;
        return fixSend(self, msg);
      }
      fixStats.posted[k] = (fixStats.posted[k] || 0) + 1;
    }
    return fixOrigPost(self, msg, flag);
  }, 'uint8', ['pointer', 'pointer', 'uint8'], 'thiscall');
  Interceptor.replace(postAddr, fixCb);                  // fixOrigPost (made on postAddr before the replace) reaches
                                                         // the original when called from inside the replacement
  fixInstalled = true;
  log('FIX MessagePost ' + modOf(postAddr) + ' replaced: 0x637c0dab from non-game threads -> MessageSend ' + modOf(sendAddr));
}
// ---- fix 2: disaster instances tick in heap-address order.
// SIMDSTR keeps its instances in two std::set<cISC3DisasterInstance*> (layer +0x14 and +0x20), ordered by the pointer
// value (insert FUN_10006d6e compares *key < node+0x10 unsigned [CONFIRMED @ 0x10006d6e]). The clock callbacks
// FUN_1000990e (set +0x20, instance vt+0x1c(1)) and FUN_100099a9 (set +0x14, vt+0x1c(0)) tick them in that order, so two
// games with the same state tick their fires in a different order (verify/mpquake q10: second fire tick (175,150) in A,
// (36,117) in B), and the instances share RNGs and spread into each other's cells.
// Fix: number every instance when it enters the set (FUN_10007fc9, the type-0 path of DisasterInstanceChange) and make
// both loops walk the instances in that order (see fixInstallOrder). During a loop the layer defers set changes (flag
// +0xc9, list +0xcc, applied by FUN_10008b49 after the loop).
const fixSeq = new Map();
let fixSeqN = 0, fixSeqMissing = 0, fixLoops = 0, fixPermuted = 0;
function fixInstallOrder(m) {
  Interceptor.attach(m.base.add(0x7fc9), { onEnter(a) { fixSeq.set(a[0].toString(), ++fixSeqN); } });
  // The game's own loops stay (a JS replacement of them crashed the sim thread, q12: their ticks can throw to the
  // thread loop's catch). Right before each walk the instance pointers stored in the tree nodes (+0x10) are permuted so
  // the in-order walk visits them in creation order. Right after the walk, before FUN_10008b49 applies the deferred
  // changes (which search the tree by pointer), the original values are written back. Nothing changes the tree
  // structure during the walk (the layer defers changes while +0xc9 is set).
  const stash = {};
  function pre(setOff) {
    return function () {
      if (cfg.fixOrder === false) { stash[this.threadId] = null; return; }
      const L = this.context.esi.add(8).readPointer();
      const header = L.add(setOff).readPointer();
      const nodes = [], vals = [];
      let n = header.add(8).readPointer(), guard = 0;
      while (!n.equals(header) && guard++ < 100000) {
        nodes.push(n); vals.push(n.add(0x10).readPointer());
        const r = n.add(0xc).readPointer();
        if (!r.isNull()) { n = r; let l; while (!(l = n.add(8).readPointer()).isNull()) n = l; }
        else { let y = n.add(4).readPointer(); while (n.equals(y.add(0xc).readPointer())) { n = y; y = y.add(4).readPointer(); } if (!n.add(0xc).readPointer().equals(y)) n = y; }
      }
      for (const v of vals) { const k = v.toString(); if (!fixSeq.has(k)) fixSeq.set(k, 1e9 + (++fixSeqMissing)); }
      const sorted = vals.slice().sort((a, b) => fixSeq.get(a.toString()) - fixSeq.get(b.toString()));
      let moved = 0;
      for (let i = 0; i < nodes.length; i++) if (!sorted[i].equals(vals[i])) { nodes[i].add(0x10).writePointer(sorted[i]); moved++; }
      stash[this.threadId] = moved ? { nodes: nodes, vals: vals } : null;
      fixLoops++; if (moved) fixPermuted++;
    };
  }
  function post() {
    const st = stash[this.threadId];
    if (!st) return;
    for (let i = 0; i < st.nodes.length; i++) st.nodes[i].add(0x10).writePointer(st.vals[i]);
    stash[this.threadId] = null;
  }
  Interceptor.attach(m.base.add(0x9960), pre(0x20));     // FUN_1000990e: set +0x20, vt+0x1c(1)
  Interceptor.attach(m.base.add(0x998f), post);
  Interceptor.attach(m.base.add(0x99df), pre(0x14));     // FUN_100099a9: set +0x14, vt+0x1c(0)
  Interceptor.attach(m.base.add(0x9a0e), post);
  log('FIX disaster instance loops 0x1000990e / 0x100099a9: walk in creation order (node values permuted, restored)');
}
let fixExc = 0;
Process.setExceptionHandler(d => {
  if (fixExc++ < 20) {
    let bt = '';
    try { bt = Thread.backtrace(d.context, Backtracer.FUZZY).slice(0, 12).map(modOf).join(' < '); } catch (e) {}
    log('FIX EXC ' + d.type + ' at ' + modOf(d.address) + ' ' + JSON.stringify(d.memory || {}) + ' tid ' + Process.getCurrentThreadId() + ' bt ' + bt);
  }
  return false;
});
const fixDone = {};
function fixOnModule(m) {
  const n = m.name.toLowerCase();
  if (fixDone[n]) return;
  fixDone[n] = true;
  if (n === 'gzserviced.dll') fixInstall(m);
  if (n === 'simdstr.dll') fixInstallOrder(m);
}
function fixReport() { return { installed: fixInstalled, stats: fixStats, seqN: fixSeqN, seqMissing: fixSeqMissing, loops: fixLoops, permuted: fixPermuted }; }

// own module observer (twin.py --agent): runs for the modules already mapped and every later one
for (const m of Process.enumerateModules()) { try { fixOnModule(m); } catch (e) { log('FIX mod ' + m.name + ' ' + e); } }
Process.attachModuleObserver({ onAdded(m) { try { fixOnModule(m); } catch (e) { log('FIX mod ' + m.name + ' ' + e); } } });
