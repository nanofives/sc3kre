#!/usr/bin/env python3
r"""budget_peek.py - the budget layer's year-to-date income / expense fields, read from outside (stream mpstall, 2026-12-04).
Offsets from SIMMISC cISC3BudgetLayer getters [CONFIRMED @ 0x10008a3e GetYTDIncome = property tax R/C/I +0xf0/+0x178/+0x200 (sc3_budget_layer_tick 0x10007d88, zone stride 0x88) + +0x400 +0x330 +0x4d0 +0x548 +0x398,
0x10008ced GetYTDExpenses = departments (map at +0x60, node +0x90) + +0x2c8 +0x468 +0x588, 0x10005204 funds +0x38].
  py -3.12 budget_peek.py --pid N
"""
import argparse, json, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import popslow_meter  # noqa: E402


def peek(m):
    if not m.clock and not m.resolve():
        return None
    lay = m.u(m.city + 0xc4)
    q = lambda off: struct.unpack("<q", m.rd(lay + off, 8))[0]
    out = {"day": m.u(m.clock + 0x4c), "funds": q(0x38)}
    for k, off in (("tax_r", 0xf0), ("tax_c", 0x178), ("tax_i", 0x200), ("inc_400", 0x400), ("inc_330", 0x330), ("inc_4d0", 0x4d0), ("inc_548", 0x548), ("inc_398", 0x398),
                   ("exp_2c8", 0x2c8), ("exp_468", 0x468), ("exp_588", 0x588)):
        out[k] = q(off)
    head = m.u(lay + 0x60)
    deps, n = [], 0
    # the department map is an SGI _Rb_tree (FUN_10008d54 walks it with _Rb_tree_base_iterator::_M_increment):
    # node +4 parent, +8 left, +0xc right, value from +0x10; header +4 = root. Full DFS from the root.
    seen, stack = set(), [m.u(head + 4)]
    while stack and n < 200:
        x = stack.pop()
        if not x or x == head or x in seen:
            continue
        seen.add(x)
        n += 1
        deps.append((m.u(x + 0x10), struct.unpack("<q", m.rd(x + 0x90, 8))[0]))
        stack += [m.u(x + 8), m.u(x + 0xc)]
    out["departments"] = sorted(deps)
    out["exp_departments"] = sum(v for _, v in deps)
    out["inc_total"] = sum(out[k] for k in out if k.startswith(("inc_", "tax_")))
    out["exp_total"] = out["exp_departments"] + out["exp_2c8"] + out["exp_468"] + out["exp_588"]
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    a = ap.parse_args()
    print(json.dumps(peek(popslow_meter.Meter(a.pid))))
