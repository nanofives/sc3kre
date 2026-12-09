import sys, os, glob
sys.path.insert(0, sys.argv[1])
import network_layer as nl
DIAG = {11223, 11224, 15052, 15106}
ROLES = [(-1,-1),(0,-1),(1,-1),(2,-1),(-1,0),(2,0),(-1,1),(0,1),(1,1),(2,1),(0,-2),(1,-2),(-2,0),(3,0)]
def T(a, c, k):
    for _ in range(k): a, c = -c - 1, a
    return a, c
seen = set()
tot = 0
for p in sorted(glob.glob(os.path.join(sys.argv[2], "**", "*.sc3"), recursive=True)):
    if p.lower() in seen: continue
    seen.add(p.lower())
    nets, h = nl.read_networks(p)
    g = {(t[0], t[1]): (t[4], t[3]) for t in nets.get(1, [])}
    for (x, y), (pid, st) in g.items():
        if pid != 15149: continue
        for k in range(4):
            # (x,y) as P0 at anchor
            dx, dz = T(0, 0, k); X0, Z0 = x - dx, y - dz
            def at(a, c):
                u, v = T(a, c, k); return g.get((X0 + u, Z0 + v))
            if not at(1, 0) or at(1, 0)[0] != 15149: continue
            ok = all(at(a, c) and at(a, c)[0] in DIAG for a, c in [(-1,0),(2,0),(0,-1),(1,-1),(-1,-1),(2,-1)])
            ok = ok and all(at(a, 1) for a in (-1, 0, 1, 2)) and at(0,-2) and at(1,-2)
            if not ok: continue
            tot += 1
            print(os.path.basename(p), "P0", (x, y), "k", k, " ".join("%s=%d.%d" % (r, *at(*r)) if at(*r) else "%s=-" % (r,) for r in ROLES))
print("total", tot)
