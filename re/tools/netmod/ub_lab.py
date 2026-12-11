#!/usr/bin/env python3
r"""ub_lab.py - roads / rail under bridge decks: the inventory lab (task underbridge2, round 2026-12-09).

SC3_PID = your game (sc3dev run). No cursor, no focus: every call runs on the game thread from nb_drive.py's
DispatchMessageA job hook, Frida exceptions 'propagate' on game actions.

  py -3.12 ub_lab.py plan OUT.json [--looks deco|stock|one] [--profiles level,up1,up2,up3,valley] [--axes x,z]
                                   [--nets road,rail] [--multirow]
  py -3.12 ub_lab.py run PLAN.json RESULTS.json [--log <sc3netmod.log>] [--funds-floor N]
  py -3.12 ub_lab.py table RESULTS.json [--md]      # the inventory table

A case = one forced bridge (Force bridge mode 2, manager slot +0xf0 with the full drag line, the cost question answered
Yes) on terrain shaped for the case (vertex setter SIMNTWRK FUN_1001a581, the setter fb_forced uses), then, in mode 0,
cross drags of the OTHER net (road or rail) through chosen span cells (a deck cell and a column cell when the layout has
one), also through slot +0xf0 with the full 7-cell line. Each cross is classified from the cells after the drag:
  pass      the span cell holds a crossing piece (bridge_underpass) and both sides of the cross line hold the network
  stops     the span cell keeps its deck / column piece (the cross line is cut there: two dead ends)
  refused   nothing of the cross line was built (the sc3netmod.log REFUSED line gives the reason)
The full line is handed to +0xf0 as nb_drive.py build --slot does; a player's tool path stops at a deck the UNDER block
does not know (slot +0x158 FUN_10014939), so "stops" there means the near side only. Same verdict: no crossing.

Profiles (heights in altitude units; L = the base land height of the block):
  level   both ends L, ground under the span L          (deck = L - 2: drop 2 at the crossing)
  up1     lower end L, higher end and span ground L + 1 (drop 3)
  up2     ... L + 2 (drop 4), up3 ... L + 3 (drop 5)
  valley  both ends L, span ground L - 2                (drop 0)

Money (stream zcross, 2026-12-09): every bridge and cross drag is charged, and a city that runs short refuses with no
dialog in the lab (the drag commit FUN_10014a23 returns 0 at 0x10014b5b when funds < the drag cost; FUN_1000122a takes
the no-funds branch 0x1000150a, message 0x2e0, which nb_drive's build answers). Before each case the lab tops the city's
funds up to --funds-floor (default 250000, 0 = off) with the budget's Deposit (city vt+0x15c, budget vt+0x18, as sc3undo
refunds) and records funds before / after, the deposit and the messages each build was asked (nb_drive's own list).
A bridge refused for money reads "NOT built (no funds)" (the 0x2e0 message, or funds below the drag's own cost
BRIDGE_COST, which the commit refuses before any builder runs), a cross drag "nofunds".
"""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import nb_drive  # noqa: E402

EXTRA = r"""
var NMOD = null;
function nmod() { if (!NMOD) NMOD = Process.getModuleByName('sc3netmod.dll'); return NMOD; }
function netmgr2() {
  var c = city(), r = null;
  [0x140, 0x144].forEach(function (off) { if (r) return; try { var o = vfn(c, off, 'pointer', [])(c);
    if (!o.isNull() && o.readPointer().equals(ntw.add(0x2c7bc))) r = o; } catch (e) {} });
  return r;
}
var HOLD = null, HOLDORIG = null, ASKED = [];
function hold(on) {
  /* the bridge question 0x28b / 0x2d2 answered Yes, every other message (the refusals 0x285 the mods post after the drag)
     answered 0 without a dialog, for the whole lab session (no modal window can block the job hook) */
  var slot = MGR.readPointer().add(0x140);
  if (on && !HOLD) {
    HOLDORIG = slot.readPointer();
    HOLD = new NativeCallback(function (self, msg, cost) {
      ASKED.push([msg, cost]); return (msg === 0x28b || msg === 0x2d2) ? 1 : 0;
    }, 'uint8', ['pointer', 'uint32', 'int32'], 'thiscall');
    Memory.protect(slot, 4, 'rw-'); slot.writePointer(HOLD); Memory.protect(slot, 4, 'r--');
  } else if (!on && HOLD) {
    Memory.protect(slot, 4, 'rw-'); slot.writePointer(HOLDORIG); Memory.protect(slot, 4, 'r--');
    HOLD = null;
  }
  return {held: !!HOLD};
}
function swap(j) {
  /* underbridge3: replace the surface occupant of cells with piece id.state at altitude alt (the calls fbx_make uses:
     manager vt+0x48 new occupant {0xc14f8955, id, st}, old vt+0x74, layer vt+0x48 remove, new vt+0xec position, layer
     vt+0x3c insert, manager+0x34 vt+0x3c notify). j.c = [[x, z, id, st, alt], ...] */
  var out = [], lay = MGR.add(0x3c).readPointer(), note = MGR.add(0x34).readPointer();
  var mk = new NativeFunction(MGR.readPointer().add(0x48).readPointer(), 'uint8', ['pointer', 'pointer', 'uint32', 'uint32', 'uint32'], {abi: 'thiscall', exceptions: 'propagate'});
  var get = new NativeFunction(lay.readPointer().add(0x78).readPointer(), 'uint8', ['pointer', 'pointer', 'pointer'], 'thiscall');
  j.c.forEach(function (q) {
    var cell = Memory.alloc(12), po = Memory.alloc(4), pn = Memory.alloc(4), r = {x: q[0], z: q[1]};
    cell.writeS32(q[0] << 8); cell.add(4).writeS32(q[1] << 8); cell.add(8).writeS32(0); po.writePointer(ptr(0)); pn.writePointer(ptr(0));
    if (!get(lay, cell, po) || po.readPointer().isNull()) { r.err = 'empty'; out.push(r); return; }
    var old = po.readPointer();
    if (!mk(MGR, pn, 0xc14f8955, q[2], q[3]) || pn.readPointer().isNull()) { r.err = 'make'; out.push(r); return; }
    var nw = pn.readPointer();
    vfn(old, 0x74, 'uint8', [], 1)(old);
    vfn(lay, 0x48, 'uint8', ['pointer'], 1)(lay, old);
    var pos = Memory.alloc(12); pos.writeS32(q[0] << 8); pos.add(4).writeS32(q[1] << 8); pos.add(8).writeS32(q[4] << 8);
    vfn(nw, 0xec, 'uint8', ['pointer'], 1)(nw, pos);
    r.ok = vfn(lay, 0x3c, 'uint8', ['pointer'], 1)(lay, nw);
    var f = Memory.alloc(4); f.writeU32(0);
    vfn(note, 0x3c, 'void', ['int32', 'int32', 'pointer'], 1)(note, q[0], q[1], f);
    vfn(nw, 8, 'uint32', [], 1)(nw); vfn(old, 8, 'uint32', [], 1)(old);
    out.push(r);
  });
  return {r: out};
}
function setv(j) {
  var f = new NativeFunction(ntw.add(0x1a581), 'void', ['pointer', 'int32', 'int32', 'uint32'], {abi: 'thiscall', exceptions: 'propagate'});
  for (var i = 0; i < j.v.length; i++) f(MGR, j.v[i][0], j.v[i][1], j.v[i][2]);
  return {n: j.v.length};
}
function getv(j) {
  var f = new NativeFunction(ntw.add(0x1a5b5), 'uint8', ['pointer', 'int32', 'int32', 'pointer'], 'thiscall');
  var b = Memory.alloc(4), out = [];
  for (var z = j.z0; z <= j.z1; z++) { var row = []; for (var x = j.x0; x <= j.x1; x++) { b.writeU32(0); row.push(f(MGR, x, z, b) ? b.readU8() : -1); } out.push(row); }
  return {v: out};
}
function cellsa(j) {
  var c = city(), om = vfn(c, 0x11c, 'pointer', [])(c), at = vfn(om, 0x7c, 'uint8', ['uint32', 'uint32', 'pointer']);
  var op = Memory.alloc(4), out = [];
  j.c.forEach(function (p) {
    op.writePointer(ptr(0));
    var r = {x: p[0], z: p[1], id: -1};
    if (at(om, p[0], p[1], op) && !op.readPointer().isNull()) {
      var o = op.readPointer(); r.cls = modname(o.readPointer());
      if (r.cls.indexOf('SIMNTWRK') === 0) {
        r.id = o.add(0x14).readU32() & 0xffff; r.st = o.add(0x10).readU32() >>> 30;
        try { r.alt = vfn(o, 0xc0, 'uint32', [])(o) & 0xff; } catch (e) {}
      } else r.id = 0;
    }
    out.push(r);
  });
  return {cells: out};
}
function mode(j) {
  new NativeFunction(nmod().getExportByName('sc3_force_span_set'), 'void', ['int'], {exceptions: 'propagate'})(j.m);
  return {mode: new NativeFunction(nmod().getExportByName('sc3_force_span_get'), 'int', [])()};
}
function batch(j) {
  new NativeFunction(nmod().getExportByName('sc3_force_bridge_batch'), 'void', ['int'], {exceptions: 'propagate'})(j.b);
  return {ok: 1};
}
function rows(j) {   /* sc3_force_span_rows(mgr, net, nrows, pts, rb, re, cell_cost): the road panel's pre-pass */
  var n = 0; j.rows.forEach(function (r) { n += r.length; });
  var pts = Memory.alloc(12 * n), rb = Memory.alloc(4 * j.rows.length), re = Memory.alloc(4 * j.rows.length), k = 0;
  j.rows.forEach(function (r, i) {
    rb.add(4 * i).writeS32(k);
    r.forEach(function (c) { pts.add(12 * k).writeS32(c[0] << 8); pts.add(12 * k + 4).writeS32(c[1] << 8); pts.add(12 * k + 8).writeS32(0); k++; });
    re.add(4 * i).writeS32(k);
  });
  var f = new NativeFunction(nmod().getExportByName('sc3_force_span_rows'), 'int', ['pointer', 'int', 'int', 'pointer', 'pointer', 'pointer', 'int32'], {exceptions: 'propagate'});
  return {r: f(MGR, j.net, j.rows.length, pts, rb, re, 10)};
}
function asked() { var a = ASKED; ASKED = []; return {asked: a}; }
function budget() { var c = city(); return vfn(c, 0x15c, 'pointer', [])(c); }
function funds(j) {   /* cISC3BudgetLayer vt+0x10 GetTotalFunds; j.top > 0: Deposit vt+0x18(uint32) up to j.top first */
  var b = budget(), f, dep = 0;
  if (b.isNull()) return {funds: null};
  f = vfn(b, 0x10, 'int64', [])(b).valueOf();
  if (j.top > 0 && f < j.top) {
    dep = j.top - f;
    new NativeFunction(b.readPointer().add(0x18).readPointer(), 'void', ['pointer', 'uint32'], {abi: 'thiscall', exceptions: 'propagate'})(b, dep);
    f = vfn(b, 0x10, 'int64', [])(b).valueOf();
  }
  return {funds: f, deposit: dep};
}
"""

DISPATCH = r"""
  if (j.kind === 'init') { if (!MGR) MGR = netmgr2(); return {mgr: '' + MGR}; }
  if (j.kind === 'hold') return hold(j.on);
  if (j.kind === 'setv') return setv(j);
  if (j.kind === 'swap') return swap(j);
  if (j.kind === 'getv') return getv(j);
  if (j.kind === 'cellsa') return cellsa(j);
  if (j.kind === 'mode') return mode(j);
  if (j.kind === 'batch') return batch(j);
  if (j.kind === 'rows') return rows(j);
  if (j.kind === 'asked') return asked();
  if (j.kind === 'funds') return funds(j);
"""


def lab_js():
    s = nb_drive.JS.replace("function run(j) {", EXTRA + "\nfunction run(j) {" + DISPATCH, 1)
    assert DISPATCH in s
    return s


class Lab(nb_drive.Session):
    def __init__(self):
        import frida
        import sc3io
        import sc3pause
        sc3pause.require_running(sc3io.game_pid(), "ub_lab")
        self.s = frida.attach(sc3io.game_pid())
        self.sc = self.s.create_script(lab_js())
        errs = []
        self.sc.on("message", lambda m, d: errs.append(m) if m.get("type") == "error" else print("frida:", m))
        self.sc.load()
        if errs:
            raise SystemExit("script error: %r" % errs)
        self.hwnd = sc3io.game_hwnd()
        r = self.job({"kind": "init"})
        if not r.get("mgr") or r["mgr"] in ("null", "0x0"):
            raise SystemExit("network manager not found: %r" % r)
        self.job({"kind": "hold", "on": True})

    def close(self):
        try:
            self.job({"kind": "hold", "on": False})
        finally:
            super().close()


# ------------------------------------------------------------------------------------------------- the plan

# span lengths per look band of the release Bridges records (FUN_1000122a: first record with the axis and minLen <= span)
SPANS = {"band1": 5, "band6": 7, "band10": 11, "band18": 19}
LOOKS = {
    "deco": [("obelisks", "band1"), ("statues", "band6"), ("towers", "band10"), ("lamps", "band18")],
    "stock": [("plain", "band1"), ("arch", "band6"), ("suspension", "band10"), ("long", "band18")],
}
PROFILES = ["level", "up1", "up2", "up3", "valley"]
BASE_L = 86


def profile_heights(profile, L):
    """(lower end, higher end, span ground)"""
    if profile == "level":
        return L, L, L
    if profile.startswith("up"):
        k = int(profile[2:])
        return L, L + k, L + k
    if profile == "valley":
        return L, L, L - 2
    raise ValueError(profile)


def make_plan(looks, profiles, axes, nets, multirow):
    cases = []
    # x-axis blocks: 32 wide (x), 11 deep (z), 5 per row; z-axis blocks: transposed, below z = 100
    slots = {"x": [(6 + 32 * j, 6 + 11 * i) for i in range(8) for j in range(5)],
             "z": [(6 + 11 * i, 96 + 32 * j) for j in range(3) for i in range(16)]}
    used = {"x": 0, "z": 0}
    for axis in axes:
        for look, band in looks:
            for prof in profiles:
                for net in nets:
                    a, b = slots[axis][used[axis]]
                    used[axis] += 1
                    span = SPANS[band]
                    n = span + 8
                    cases.append({"id": "%s-%s-%s-%s" % (look, prof, axis, net), "look": look, "band": band, "span": span,
                                  "profile": prof, "axis": axis, "net": net, "block": [a, b], "len": n, "rows": 1})
    if multirow:
        # avenue bridges (2 rows) on level ground, x axis, road bridge with a road / rail under both rows
        extra = [(100 + 0, 96 + 12 * i) for i in range(8)]
        k = 0
        for look, band in looks:
            for net in nets:
                a, b = extra[k]
                k += 1
                span = SPANS[band]
                cases.append({"id": "%s-avenue-x-%s" % (look, net), "look": look, "band": band, "span": span,
                              "profile": "level", "axis": "x", "net": net, "block": [a, b], "len": span + 8, "rows": 2})
    return {"base_L": BASE_L, "cases": cases}


def bridge_cells(c):
    """the bridge drag line(s): axis x = x from block a .. a+len-1 at z = block b + 5 (+1 per extra row)"""
    a, b = c["block"]
    out = []
    for r in range(c["rows"]):
        if c["axis"] == "x":
            out.append([(a + k, b + 5 + r) for k in range(c["len"])])
        else:
            out.append([(a + 5 + r, b + k) for k in range(c["len"])])
    return out


def span_pos(c, i):
    """span cell i (0 = first span cell) on row 0 -> (x, z)"""
    a, b = c["block"]
    return (a + 4 + i, b + 5) if c["axis"] == "x" else (a + 5, b + 4 + i)


def cross_line(c, pos):
    """7 cells across the bridge through span cell pos (covers every row of a multi-row bridge)"""
    x, z = pos
    lo, hi = -3, 3 + (c["rows"] - 1)
    return [(x, z + k) for k in range(lo, hi + 1)] if c["axis"] == "x" else [(x + k, z) for k in range(lo, hi + 1)]


def terrain(c, L):
    """vertex heights for the block: (x, z, h) list"""
    lo_e, hi_e, ground = profile_heights(c["profile"], L)
    a, b = c["block"]
    n = c["len"]
    v = []
    # block area: along 0..n (vertices), across b-0..b+10 -> vertex lines b .. b+11
    for k in range(-1, n + 2):
        for t in range(0, 12):
            if k <= 4:
                h = lo_e                        # the lower end's approach cells (drag positions 0..3, vertices 0..4)
            elif k >= n - 4:
                h = hi_e                        # the higher end's approach (positions n-4 .. n-1, vertices n-4 .. n)
            else:
                h = ground                      # the span (its first and last cell slope from the ends)
            x, z = (a + k, b + t) if c["axis"] == "x" else (a + t, b + k)
            v.append((x, z, h))
    return v


# ------------------------------------------------------------------------------------------------- the run

def log_tail(path, pos):
    if not path or not os.path.exists(path):
        return pos, []
    with open(path, "rb") as f:
        f.seek(pos)
        data = f.read()
    return pos + len(data), [l for l in data.decode("latin-1").splitlines() if l.strip()]


def read_cells(lab, pts):
    return lab.job({"kind": "cellsa", "c": [list(p) for p in pts]})["cells"]


NOFUNDS = 0x2e0      # the stock "not enough funds" message (FUN_1000122a 0x10001515)
BRIDGE_COST = 100000  # the forced bridge drag's own cost (FUN_10014a23 arg 4: refused at 0x10014b5b above the funds)
CROSS_COST = 1000


def run_plan(plan, out, logp, floor=250000):
    lab = Lab()
    pos = os.path.getsize(logp) if logp and os.path.exists(logp) else 0
    L = plan["base_L"]
    results = []
    try:
        for c in plan["cases"]:
            t0 = time.time()
            fb = lab.job({"kind": "funds", "top": floor})
            lab.job({"kind": "setv", "v": [list(v) for v in terrain(c, L)]}, timeout=120)
            lines = bridge_cells(c)
            net_b = 1 if c.get("bridge", "road") == "road" else 2      # c["net"] = the network UNDER the bridge
            under = 1 if c["net"] == "road" else 2
            pre = None
            if c.get("order") == "b":      # order b: the network under first (mode 0), then the forced bridge over it
                i_b = c.get("cross_i", c["span"] // 2)
                cl_b = cross_line(c, span_pos(c, i_b))
                lab.job({"kind": "mode", "m": 0})
                lab.job({"kind": "build", "net": under, "cost": CROSS_COST, "slot": True,
                         "cells": [[x, z, 0] for x, z in cl_b]}, timeout=300)
                pre = (i_b, cl_b, read_cells(lab, cl_b))
            basked = []          # what the bridge build(s) asked: nb_drive answers vt+0x140 itself during a build
            lab.job({"kind": "mode", "m": 2})
            if c["rows"] > 1:
                lab.job({"kind": "batch", "b": 1})
                rr = lab.job({"kind": "rows", "net": net_b, "rows": [[list(p) for p in ln] for ln in lines]})
                built = []
                if rr.get("r"):
                    for ln in lines:
                        br = lab.job({"kind": "build", "net": net_b, "cost": BRIDGE_COST, "slot": True,
                                      "cells": [[x, z, 0] for x, z in ln]}, timeout=300)
                        built.append(br.get("ret"))
                        basked += br.get("asked") or []
                lab.job({"kind": "batch", "b": 0})
            else:
                br = lab.job({"kind": "build", "net": net_b, "cost": BRIDGE_COST, "slot": True,
                              "cells": [[x, z, 0] for x, z in lines[0]]}, timeout=300)
                built = [br.get("ret")]
                basked += br.get("asked") or []
            asked = lab.job({"kind": "asked"})["asked"]
            fa = lab.job({"kind": "funds", "top": 0})
            pos, blog = log_tail(logp, pos)
            span = [span_pos(c, i) for i in range(c["span"])]
            sc = read_cells(lab, span)
            res = {"case": c, "bridge_ret": built, "asked": asked, "bridge_asked": basked,
                   "funds": [fb.get("funds"), fa.get("funds")], "deposit": fb.get("deposit"),
                   "bridge_log": [l for l in blog if "forcebridge" in l or "spb" in l or "forcerows" in l
                                  or "bridgep" in l],
                   "span": [[s.get("id"), s.get("st"), s.get("alt")] for s in sc], "cross": []}
            res["bridge_ok"] = all(s.get("id", -1) > 0 for s in sc)
            res["no_funds"] = not res["bridge_ok"] and (any(a[0] == NOFUNDS for a in basked) or
                                                        (fb.get("funds") is not None and fb["funds"] < BRIDGE_COST))
            if pre:
                i_b, cl_b, before = pre
                after = read_cells(lab, cl_b)
                p = span_pos(c, i_b)
                gv = lab.job({"kind": "getv", "x0": p[0], "z0": p[1], "x1": p[0] + 1, "z1": p[1] + 1})["v"]
                res["cross"].append({"i": i_b, "kind": "orderb", "pos": p, "ret": None, "ground": gv,
                                     "before": [[q.get("id"), q.get("st"), q.get("alt")] for q in before],
                                     "after": [[q.get("id"), q.get("st"), q.get("alt")] for q in after],
                                     "log": [l for l in res["bridge_log"] if "under" in l or "REFUSED" in l]})
            elif res["bridge_ok"]:
                lab.job({"kind": "mode", "m": 0})
                # cross positions: first deck cell and first column cell of the layout, kept 2+ cells apart
                ids = [s.get("id") for s in sc]
                picks = []
                n = len(ids)
                order = sorted(range(n), key=lambda i: abs(i - (n - 1) / 2.0))     # interior cells first
                for want in ("deck", "column"):
                    for i in order:
                        if n >= 7 and (i < 1 or i > n - 2):
                            continue
                        if any(abs(i - j) < 2 for j, _ in picks):
                            continue
                        if (want == "column") == is_column(ids[i]):
                            picks.append((i, want))
                            break
                for i, kind in picks:
                    p = span_pos(c, i)
                    cl = cross_line(c, p)
                    before = read_cells(lab, cl)
                    gv = lab.job({"kind": "getv", "x0": p[0], "z0": p[1], "x1": p[0] + 1, "z1": p[1] + 1})["v"]
                    fc = lab.job({"kind": "funds", "top": 0}).get("funds")
                    r = lab.job({"kind": "build", "net": under, "cost": CROSS_COST, "slot": True,
                                 "cells": [[x, z, 0] for x, z in cl]}, timeout=300)
                    after = read_cells(lab, cl)
                    pos, clog = log_tail(logp, pos)
                    res["cross"].append({"i": i, "kind": kind, "pos": p, "ret": r.get("ret"), "ground": gv,
                                         "asked": r.get("asked") or [],
                                         "funds_short": fc is not None and fc < CROSS_COST,
                                         "before": [[q.get("id"), q.get("st"), q.get("alt")] for q in before],
                                         "after": [[q.get("id"), q.get("st"), q.get("alt")] for q in after],
                                         "log": [l for l in clog if "forcebridge" in l or "spb" in l]})
            results.append(res)
            print("[%d/%d] %s funds %s->%s bridge %s %.1fs %s" % (len(results), len(plan["cases"]), c["id"], fb.get("funds"),
                                                     fa.get("funds"), "built" if res["bridge_ok"] else
                                                     "NOT built (no funds)" if res["no_funds"]
                                                     else "NOT built", time.time() - t0,
                                                     " ".join("%s:%s" % (x["kind"], classify(res, x)) for x in res["cross"])),
                  flush=True)
            json.dump(results, open(out, "w"), indent=0)
    finally:
        lab.job({"kind": "mode", "m": 0})
        lab.close()
    return results


# ids that reach the ground (columns): stock piers / towers, the arch abutment piers and the long towers, rail piers,
# and every package variant of one (by base, filled from the tables when --tables is given)
COLUMN_IDS = {87, 11265, 83, 11275, 90, 91, 11300, 16049, 18057, 18067, 18058, 18068}


BASES = {}


def is_column(pid):
    return pid in COLUMN_IDS or BASES.get(pid) in COLUMN_IDS


def load_bases(tables_dir):
    base = {}
    if not tables_dir or not os.path.isdir(tables_dir):
        return base
    for fn in os.listdir(tables_dir):
        for line in open(os.path.join(tables_dir, fn), encoding="latin-1"):
            p = line.split()
            if len(p) == 2 and p[0].isdigit() and p[1].isdigit():
                base[int(p[0])] = int(p[1])
    return base


def classify(res, x):
    under_ids = set(range(30100, 30150)) | set(range(34000, 36000)) | set(range(40000, 43000))   # matunder: + 40000..42999
    mid = len(x["after"]) // 2 - (res["case"]["rows"] - 1) // 2
    c = res["case"]
    a = x["after"]
    # the span cell(s) of the cross: index 3 .. 3 + rows - 1 in the 7(+)-cell line
    cells = [a[3 + r][0] for r in range(c["rows"])]
    sides = [a[0][0], a[1][0], a[2][0], a[-1][0], a[-2][0], a[-3][0]]
    side_ok = all(v not in (-1, 0, None) for v in sides)
    any_side = any(v not in (-1, 0, None) for v in sides)
    refused = any("REFUSED" in l for l in x["log"])
    if x.get("ret") == 0 and not any_side and not refused and x.get("funds_short"):
        return "nofunds"
    if all(v in under_ids for v in cells) and side_ok:
        return "pass"
    if refused and not any_side:
        return "refused"
    if any(v in under_ids for v in cells):
        return "partial"
    if any_side:
        return "stops"
    return "nothing"


def table(results, md):
    rows = []
    for res in results:
        c = res["case"]
        crosses = {x["kind"]: x for x in res["cross"]}
        cols = []
        for kind in (("orderb", "column") if "orderb" in crosses else ("deck", "column")):
            x = crosses.get(kind)
            if not x:
                cols.append("-")
                continue
            v = classify(res, x)
            cell = x["after"][3]
            g = x["ground"]
            drop = (min(min(r) for r in g) - res["span"][x["i"]][2]) if res["span"][x["i"]][2] is not None else None
            why = ""
            for l in x["log"]:
                if "REFUSED" in l or "no crossing" in l or "not 2 or 3" in l:
                    why = l.split("forcebridge", 1)[-1].strip(": ")
                    break
            cols.append("%s (piece %s -> %s, drop %s)%s" % (v, res["span"][x["i"]][0], cell[0], drop,
                                                          ("; " + why[:90]) if why else ""))
        bl = "built" if res["bridge_ok"] else "NOT built: " + "; ".join(l.split("forcebridge", 1)[-1][:80]
                                                                      for l in res["bridge_log"] if "REFUSED" in l)
        span_ids = " ".join(str(s[0]) for s in res["span"])
        rows.append((c["id"], c["look"], c["profile"], c["axis"], c["net"], c["rows"], bl, span_ids, cols[0], cols[1]))
    if md:
        print("| case | look | ends | axis | under | rows | bridge | span pieces | at a deck cell | at a column cell |")
        print("|---|---|---|---|---|---|---|---|---|---|")
        for r in rows:
            print("| " + " | ".join(str(v) for v in r) + " |")
    else:
        for r in rows:
            print("\t".join(str(v) for v in r))


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd = argv[1]
    if cmd == "plan":
        looks = LOOKS["deco"]
        if "--looks" in argv:
            v = argv[argv.index("--looks") + 1]
            looks = LOOKS[v] if v in LOOKS else [(n.split(":")[0], n.split(":")[1]) for n in v.split(",")]
        prof = argv[argv.index("--profiles") + 1].split(",") if "--profiles" in argv else PROFILES
        axes = argv[argv.index("--axes") + 1].split(",") if "--axes" in argv else ["x", "z"]
        nets = argv[argv.index("--nets") + 1].split(",") if "--nets" in argv else ["road", "rail"]
        p = make_plan(looks, prof, axes, nets, "--multirow" in argv)
        if "--orderb" in argv:
            for c in p["cases"]:
                c["order"] = "b"
                c["id"] += "-b"
        if "--rail-bridges" in argv:      # rail bridges with a road under (the bridge is rail, the cross is road);
            # underbridge3: with --nets given, the networks under are kept (rail = rail under a rail deck)
            keep = "--nets" in argv
            seen = set()
            for c in p["cases"]:
                c["bridge"] = "rail"
                if not keep:
                    c["net"] = "road"
                c["id"] = c["id"].rsplit("-", 1)[0] + ("-%s" % c["net"] if keep else "") + "-railbridge"
            p["cases"] = [c for c in p["cases"] if not (c["id"] in seen or seen.add(c["id"]))]
        json.dump(p, open(argv[2], "w"), indent=1)
        print("%d cases -> %s" % (len(p["cases"]), argv[2]))
    elif cmd == "run":
        if not os.environ.get("SC3_PID", "").strip().isdigit():
            raise SystemExit("set SC3_PID")
        plan = json.load(open(argv[2]))
        if "--only" in argv:
            want = argv[argv.index("--only") + 1].split(",")
            plan["cases"] = [c for c in plan["cases"] if any(w in c["id"] for w in want)]
        logp = argv[argv.index("--log") + 1] if "--log" in argv else None
        BASES.update(load_bases(argv[argv.index("--tables") + 1] if "--tables" in argv else
                                os.path.join(os.environ.get("UB_TREE", ""), "mods", "netmod", "tables")))
        print("%d variant bases read" % len(BASES))
        floor = int(argv[argv.index("--funds-floor") + 1]) if "--funds-floor" in argv else 250000
        run_plan(plan, argv[3], logp, floor)
    elif cmd == "dump":            # dump PLAN.json OUT.json: piece / state / height of every bridge and cross cell
        plan = json.load(open(argv[2]))
        pts = []
        for c in plan["cases"]:
            for ln in bridge_cells(c):
                pts += ln
            for i in range(c["span"]):
                pts += cross_line(c, span_pos(c, i))
        pts = sorted(set(pts))
        lab = Lab()
        try:
            out = {}
            for k in range(0, len(pts), 400):
                for q in read_cells(lab, pts[k:k + 400]):
                    out["%d,%d" % (q["x"], q["z"])] = [q.get("id"), q.get("st"), q.get("alt")]
        finally:
            lab.close()
        json.dump(out, open(argv[3], "w"), indent=0, sort_keys=True)
        print("%d cells -> %s" % (len(out), argv[3]))
    elif cmd == "cmp":             # cmp A.json B.json
        A, B = json.load(open(argv[2])), json.load(open(argv[3]))
        d = [k for k in A if A[k] != B.get(k)]
        print("%d cells, %d differ" % (len(A), len(d)))
        for k in d[:40]:
            print(k, A[k], B.get(k))
    elif cmd == "table":
        table(json.load(open(argv[2])), "--md" in argv)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
