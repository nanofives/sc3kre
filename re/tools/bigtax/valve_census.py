#!/usr/bin/env python3
r"""valve_census.py - who feeds the property tax counts n R/C/I, per game month (stream bigtax, 2026-12-04).

Read-only Frida (CModule counters, nothing in the game is written). The tax n = valve layer +0x40/+0x44/+0x48, last
month's sum of footprint x supply over the buildings the valve manipulator SIMRCI 0x1002f5af accepted
(re/analysis/LAND_VALUE.md section 9, [CONFIRMED @ SIMRCI 0x1002f5af, 0x1002efe8]). Hooks (SIMRCI image VAs, rebased):

  0x1002f5af  entry: calls per manipulator (one manipulator per agent type, ecx)
  0x1002f65b  `cmp esi, 1`: esi = the building's 0xe0faadc7 vt+0x4c state (1 = counted, else jne 0x1002f874 = skipped)
  0x1002f6ba  after valve vt+0x20: eax = valve id of the effect row, [ebp-0x24] = supply (short), [ebp-0x1c] = footprint
  0x1002efe8  valve layer end of month (ecx = layer frame): the month's accumulators +0x4c/+0x50/+0x54 before the rotation

Per month it prints one JSON line: day, n accumulators, LV average byte, and per agent-type manipulator the calls,
state histogram and the valve ids / supply x footprint its rows carried. A zone building's class = the manipulator's rows
(3000 R, 5000 C, 8000 I).

  py -3.12 valve_census.py --pid N --months 8 [--log out.jsonl]
"""
import argparse
import json
import os
import struct
import sys
import time

import frida

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import popslow_meter  # noqa: E402
import sc3pause  # noqa: E402

NSLOT = 512
CM = r"""
#include <gum/guminterceptor.h>
typedef unsigned int u32;
typedef int s32;
#define NSLOT 512
/* slot i: st[16*i + 0] manip, +1 calls, +2 gate seen, +3..+10 state 0..7, +11 state other, +12 valve mask,
   +13 sum3000, +14 sum5000, +15 sum8000 */
extern volatile u32 st[NSLOT * 16];
extern volatile u32 cur[4];
static u32 slot(u32 m) {
  u32 h = ((m >> 4) * 2654435761u) % NSLOT, k;
  for (k = 0; k < NSLOT; k++) {
    u32 i = (h + k) % NSLOT;
    if (st[16 * i] == m) return i;
    if (st[16 * i] == 0) { st[16 * i] = m; return i; }
  }
  return NSLOT - 1;
}
void on_entry(GumInvocationContext *ic) { u32 i = slot((u32)ic->cpu_context->ecx); st[16 * i + 1]++; }
void on_gate(GumInvocationContext *ic) {
  u32 i = slot((u32)ic->cpu_context->ebx), s = (u32)ic->cpu_context->esi;
  st[16 * i + 2]++;
  if (s < 8) st[16 * i + 3 + s]++; else st[16 * i + 11]++;
}
void on_row(GumInvocationContext *ic) {
  u32 i = slot((u32)ic->cpu_context->ebx), v = (u32)ic->cpu_context->eax, ebp = (u32)ic->cpu_context->ebp;
  s32 sup = *(short *)(ebp - 0x24); s32 area = *(s32 *)(ebp - 0x1c);
  if (v == 3000) { st[16 * i + 12] |= 1; st[16 * i + 13] += (u32)(sup * area); }
  else if (v == 5000) { st[16 * i + 12] |= 2; st[16 * i + 14] += (u32)(sup * area); }
  else if (v == 8000) { st[16 * i + 12] |= 4; st[16 * i + 15] += (u32)(sup * area); }
  else if (v == 7000) st[16 * i + 12] |= 8;
  else if (v == 3001) st[16 * i + 12] |= 16;
  else if (v == 5001) st[16 * i + 12] |= 32;
  else if (v == 8001) st[16 * i + 12] |= 64;
}
"""

JS = r"""
var rci = Process.getModuleByName('SIMRCI.DLL').base;
var NS = %d;
var st = Memory.alloc(NS * 16 * 4), cur = Memory.alloc(16);
var cm = new CModule(%s, { st: st, cur: cur });
Interceptor.attach(rci.add(0x2f5af), cm.on_entry);
Interceptor.attach(rci.add(0x2f65b), cm.on_gate);
Interceptor.attach(rci.add(0x2f6ba), cm.on_row);
Interceptor.attach(rci.add(0x2efe8), { onEnter: function () {
  var l = this.context.ecx;
  var acc = [l.add(0x4c).readS32(), l.add(0x50).readS32(), l.add(0x54).readS32()];
  var buf = st.readByteArray(NS * 16 * 4);
  st.writeByteArray(new ArrayBuffer(NS * 16 * 4));
  send({ t: 'month', acc: acc }, buf);
}});
send({ t: 'ready', simrci: rci.toString() });
""" % (NSLOT, json.dumps(CM))


def lv_avg(m):
    """LV average byte = (budget+0x20 iface)+0xa4 (= land value layer +0xc0), budget = *(city+0xc4) [tax_inputs.py]."""
    try:
        b = m.u(m.city + 0xc4)
        return m.rd(m.u(b + 0x20) + 0xa4, 1)[0]
    except Exception:
        return None


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    ap.add_argument("--months", type=int, default=8)
    ap.add_argument("--timeout", type=float, default=3600)
    ap.add_argument("--log")
    a = ap.parse_args(argv)
    sc3pause.require_running(a.pid, "valve_census")
    m = popslow_meter.Meter(a.pid)
    m.resolve()
    out = open(a.log, "a", encoding="utf-8") if a.log else None
    msgs = []

    def on_msg(msg, data):
        if msg["type"] == "send":
            msgs.append((msg["payload"], data))
        else:
            print("frida:", msg, flush=True)

    sess = frida.attach(a.pid)
    sc = sess.create_script(JS)
    sc.on("message", on_msg)
    sc.load()
    t0 = time.time()
    months = 0
    while months <= a.months and time.time() - t0 < a.timeout:
        time.sleep(0.5)
        while msgs:
            p, data = msgs.pop(0)
            if p["t"] != "month":
                print(json.dumps(p), flush=True)
                continue
            months += 1
            u = struct.unpack("<%dI" % (NSLOT * 16), data)
            types = []
            tot = {"R": [0, 0, 0, 0], "C": [0, 0, 0, 0], "I": [0, 0, 0, 0], "other": [0, 0, 0, 0]}
            for i in range(NSLOT):
                r = u[16 * i:16 * i + 16]
                if not r[0] or not r[1]:
                    continue
                mask = r[12]
                cls = "R" if mask & 1 else "C" if mask & 2 else "I" if mask & 4 else "other"
                d = {"manip": "0x%x" % r[0], "cls": cls, "calls": r[1], "gate": r[2],
                     "states": {str(s): r[3 + s] for s in range(8) if r[3 + s]}, "st_other": r[11], "mask": mask,
                     "sum": [struct.unpack("<i", struct.pack("<I", x))[0] for x in r[13:16]]}
                types.append(d)
                t = tot[cls]
                t[0] += r[1]
                t[1] += r[4]            # state 1 = counted
                t[2] += r[2] - r[4]     # gate seen, state != 1 = skipped
                t[3] += r[1] - r[2]     # no zone interface (no gate)
            rec = {"t": round(time.time() - t0, 1), "day": m.u(m.clock + 0x4c) if m.clock else None,
                   "acc": p["acc"], "lv_avg": lv_avg(m),
                   "classes": {k: dict(zip(("calls", "standing", "skipped", "noiface"), v)) for k, v in tot.items()},
                   "types": sorted(types, key=lambda d: -d["calls"])}
            line = json.dumps(rec)
            print(json.dumps({k: rec[k] for k in ("t", "day", "acc", "lv_avg", "classes")}), flush=True)
            if out:
                out.write(line + "\n")
                out.flush()
    try:
        sc.unload()
        sess.detach()
    except Exception:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
