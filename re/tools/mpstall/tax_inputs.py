#!/usr/bin/env python3
r"""tax_inputs.py - the inputs of the monthly property tax SIMMISC 0x100090a7, read from outside (stream mpstall).
tax(zone) = ftol((rate * n / 100) * max(avg, floor) * factor)   [re/analysis/LAND_VALUE.md, CONFIRMED @ 0x100090a7]
  budget = city vt+0x15c = *(city + 0xc4); avg = byte (budget+0x20 interface) + 0xa4 (= land value layer +0xc0);
  n = valve layer (budget+0x30) +0x40/+0x44/+0x48 (R/C/I); rate = byte budget + 0x8c + zone*0x88;
  factor = float SIMMISC 0x1004949c/a0/a4, floor = byte SIMMISC 0x100494a8.
  py -3.12 tax_inputs.py --pid N
"""
import argparse, json, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import popslow_meter, sc3pause  # noqa: E402

ap = argparse.ArgumentParser(); ap.add_argument("--pid", type=int, required=True); a = ap.parse_args()
m = popslow_meter.Meter(a.pid); m.resolve()
misc = sc3pause._modules(m.h)["simmisc.dll"]
b = m.u(m.city + 0xc4)
lvi = m.u(b + 0x20); valve = m.u(b + 0x30)
avg = m.rd(lvi + 0xa4, 1)[0]
n = struct.unpack("<III", m.rd(valve + 0x40, 12))
rates = [m.rd(b + 0x8c + 0x88 * z, 1)[0] for z in range(3)]
fac = struct.unpack("<fff", m.rd(misc + 0x4949c, 12)); flo = m.rd(misc + 0x494a8, 1)[0]
tax = [int((rates[z] * n[z] // 100) * max(avg, flo if n[z] else avg) * fac[z]) for z in range(3)]
print(json.dumps({"day": m.u(m.clock + 0x4c), "avg": avg, "floor": flo, "n": n, "rates": rates,
                  "factors": [round(f, 5) for f in fac], "tax_month": tax}))
