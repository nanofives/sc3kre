"""turn-matrix reachability over the canonical fork-T (low half = lane turns), stock vs package"""
import sys, json, os
sys.path.insert(0, "."); sys.path.insert(0, "netmod")
from netmod import lanekit as LK
from netmod import hwfork_build as HB
g = LK.Game(None)
pkg = sys.argv[1]  # run from re/tools: py -3.12 <this> netmod/examples/highway_fork
DIRS = [(-1, 0), (0, -1), (1, 0), (0, 1)]
around = dict(HB.STOCK_AROUND)
for k in range(-6, 0):
    around[(0, k - 2)] = (73, 2); around[(1, k - 2)] = (73, 0)
for x in range(-8, 10):
    around.setdefault((x, 0), (15051, 2)); around.setdefault((x, 1), (15051, 0))
def stock_mask(p):
    m = g.masks(p); return m["road"] if m else 0
def layout(mod, nw=True, en=True):
    """the block's put set: Lm, Rm always; P0 + Cr + F0 when stem -> W is built (nw), else P0b; P1 + Cl + F1 when
    E -> stem is built (en), else P1b"""
    cells = {c: (stock_mask(p), s) for c, (p, s) in around.items()}
    for role, (p, s) in HB.STOCK_FOOT.items():
        cells[HB.CELL[role]] = (stock_mask(p), s)
    if mod:
        roles = ["Lm", "Rm"] + (["P0", "Cr", "F0"] if nw else ["P0b"]) + (["P1", "Cl", "F1"] if en else ["P1b"])
        for r in roles:
            pid = HB.ID0 + HB.ROLE_NO[r]
            spec = json.load(open(os.path.join(pkg, "hwfk_%d.lanes.json" % pid)))
            from netmod import hwlanes as HL
            masks, _ = HL.compile_check(spec)
            cells[HB.CELL[r]] = (masks["road"], 0)
    return cells
def reach(cells, start, side):
    seen, todo, outs = set(), [(start, side)], set()
    while todo:
        c, d = todo.pop()
        if (c, d) in seen or c not in cells: continue
        seen.add((c, d))
        m, s = cells[c]
        for k, on in enumerate(LK.connect_query(m, True, d, s)):
            if on:
                n = (c[0] + DIRS[k][0], c[1] + DIRS[k][1])
                outs.add((n, k))
                todo.append((n, (k + 2) % 4))
    return outs
starts = {"W": ((-6, 0), 0), "E": ((8, 1), 2), "N": ((1, -7), 1)}
goals = {"W": ((-7, 1), 0), "E": ((9, 0), 2), "N": ((0, -8), 1)}
for name, args in (("stock", (False,)), ("package, both crossings", (True,)), ("package, E->stem only", (True, False, True)),
                   ("package, stem->W only", (True, True, False)), ("package, through only", (True, False, False))):
    cells = layout(*args)
    res = []
    for a, st in starts.items():
        o = reach(cells, *st)
        for b, gl in goals.items():
            if a != b:
                res.append("%s->%s %s" % (a, b, "yes" if gl in o else "NO"))
    print(name + ":", ", ".join(res))
