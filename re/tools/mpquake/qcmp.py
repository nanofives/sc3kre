"""qcmp.py RUN_DIR - compare the quake.js RNG logs of games A and B (mpquake, round 2026-12-03).

RNG objects are heap pointers, different per process, so each object gets a canonical name:
(module of the RNG copy, first caller, n-th object with that pair in first-use order). Threads: 'game', 'clock',
'sim' (the thread with the most sim-module draws), other tids kept as 'tid'. For each canonical object the per-object
sequence of (thread, caller, arg, result) is compared. Prints, per object, the first index that differs and the
draws around it, then the objects sorted by the sim command count at their first difference.
Also compares the earthquake tile-effect lists (x, z, mode) and the fire-start counts.
"""
import collections
import json
import os
import sys


def jl(path):
    if not os.path.exists(path):
        return []
    return [json.loads(l) for l in open(path, encoding="utf-8") if l.strip()]


def load(path):
    """path = a game folder. Streamed logs (q_rng/q_tile/q_fire.jsonl) win over an xreport.json that holds them."""
    xp = os.path.join(path, "xreport.json")
    x = json.load(open(xp)) if os.path.exists(xp) else {}
    if os.path.exists(os.path.join(path, "q_rng.jsonl")):
        x["rngLog"] = jl(os.path.join(path, "q_rng.jsonl"))
        x["tileLog"] = jl(os.path.join(path, "q_tile.jsonl"))
        x["fireLog"] = jl(os.path.join(path, "q_fire.jsonl"))
    L = x["rngLog"]
    tidc = collections.Counter(r[2] for r in L if r[2].startswith("tid"))
    sim = tidc.most_common(1)[0][0] if tidc else None
    def w(t):
        return "sim" if t == sim else ("tid" if t.startswith("tid") else t)
    first = {}
    order = []
    for r in L:
        if r[0] not in first:
            first[r[0]] = (r[1], r[3])
            order.append(r[0])
    seen = collections.Counter()
    canon = {}
    for o in order:
        k = first[o]
        canon[o] = "%s %s #%d" % (k[0], k[1], seen[k])
        seen[k] += 1
    seqs = collections.defaultdict(list)
    for i, r in enumerate(L):
        seqs[canon[r[0]]].append((w(r[2]), r[3], r[4], r[5], r[6], r[7], r[8], r[9], i))
    return x, seqs, sim


def key(e):
    """(thread, caller, arg, result): [ebp+4] is left out, it is garbage for callers without an ebp frame."""
    return (e[0], e[1], e[3], e[4])


def main():
    run = sys.argv[1]
    XA, A, simA = load(os.path.join(run, "A"))
    XB, B, simB = load(os.path.join(run, "B"))
    print("sim threads: A %s, B %s" % (simA, simB))
    diffs = []
    for k in sorted(set(A) | set(B)):
        a, b = A.get(k, []), B.get(k, [])
        n = min(len(a), len(b))
        i = next((j for j in range(n) if key(a[j]) != key(b[j])), None)
        if i is None and len(a) == len(b):
            continue
        if i is None:
            i = n
        ea = a[i] if i < len(a) else None
        eb = b[i] if i < len(b) else None
        cmdk = min(e[7] for e in (ea, eb) if e)
        diffs.append((cmdk, k, i, len(a), len(b), a, b))
    print("%d objects, %d differ" % (len(set(A) | set(B)), len(diffs)))
    for cmdk, k, i, la, lb, a, b in sorted(diffs, key=lambda d: d[0]):
        thr = collections.Counter(e[0] for e in a)
        print("\n== %s  first diff at draw %d (A %d draws, B %d)  threads A %s" % (k, i, la, lb, dict(thr)))
        for j in range(max(0, i - 3), i + 4):
            ea = a[j] if j < len(a) else None
            eb = b[j] if j < len(b) else None
            mark = "  " if ea and eb and key(ea) == key(eb) else "!!"
            print("  %s %4d A %s" % (mark, j, ea))
            print("  %s %4d B %s" % (mark, j, eb))
    ta, tb = XA["tileLog"], XB["tileLog"]
    ka = [(t[1], t[2], t[3]) for t in ta]
    kb = [(t[1], t[2], t[3]) for t in tb]
    i = next((j for j in range(min(len(ka), len(kb))) if ka[j] != kb[j]), None)
    print("\ntile effects: A %d, B %d, first diff %s" % (len(ka), len(kb), i))
    if i is not None:
        print("  A", ta[max(0, i - 2):i + 3])
        print("  B", tb[max(0, i - 2):i + 3])
    print("fire starts: A %d, B %d" % (len(XA["fireLog"]), len(XB["fireLog"])))


if __name__ == "__main__":
    main()
