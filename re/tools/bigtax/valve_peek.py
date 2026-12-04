#!/usr/bin/env python3
r"""valve_peek.py - every valve of the valve layer, read from outside (ReadProcessMemory, stream bigtax 2026-12-04).

Valve layer frame = (budget + 0x30), budget = *(city + 0xc4) (tax_inputs.py). Its valve map at +0x18 is an SGI
_Rb_tree (header pointer; header +8 = leftmost; node +0x10 key = valve id, +0x14 value = valve object), walked the
way SIMRCI sc3_valvelayer_end_of_month 0x1002efe8 walks it. cISC3Valve fields (re/analysis/PORTS_AIRPORTS.md 1.2):
+0xc supply, +0x10 demand, +0x24 max, +0x28 min, +0x2c value, +0x3c cap.
  py -3.12 valve_peek.py --pid N [--ids 3000,3001,5000,5001,8000,8001,7000]
"""
import argparse
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import popslow_meter  # noqa: E402


def peek(m, ids=None):
    if not m.clock and not m.resolve():
        return None
    b = m.u(m.city + 0xc4)
    vl = m.u(b + 0x30)
    head = m.u(vl + 0x18)
    out = {"day": m.u(m.clock + 0x4c)}
    seen, stack = set(), [m.u(head + 4)]
    while stack and len(seen) < 500:
        x = stack.pop()
        if not x or x == head or x in seen:
            continue
        seen.add(x)
        stack += [m.u(x + 8), m.u(x + 0xc)]
        vid, v = m.u(x + 0x10), m.u(x + 0x14)
        if ids and vid not in ids:
            continue
        sup, dem = struct.unpack("<ii", m.rd(v + 0xc, 8))
        mx, mn, val = struct.unpack("<iii", m.rd(v + 0x24, 12))
        cap = struct.unpack("<i", m.rd(v + 0x3c, 4))[0]
        out[str(vid)] = {"supply": sup, "demand": dem, "max": mx, "min": mn, "value": val, "cap": cap}
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    ap.add_argument("--ids", default="3000,3001,5000,5001,8000,8001,7000")
    a = ap.parse_args()
    ids = {int(x) for x in a.ids.split(",")} if a.ids else None
    print(json.dumps(peek(popslow_meter.Meter(a.pid), ids)))
