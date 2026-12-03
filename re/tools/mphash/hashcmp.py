"""hashcmp.py RUN_DIR [--games A,B] - compare the per-day desync hashes of a twin run (twin.py --agent mphash.js).

Reads <RUN_DIR>/<X>/report.json -> mphash.days (one entry per hashed day: k, where = sim | stop | step | rpc, h,
per-record crc) and prints: days hashed per game, days equal, the first day the hashes differ and the records
(save keys) whose CRC differs on that day, and cost (median / max ms per hash, per-layer top 5).
Exit 0 = every common day equal, 1 = a difference, 2 = no data.
"""
import argparse
import json
import os
import statistics
import sys


def load(run, g):
    r = json.load(open(os.path.join(run, g, "report.json"), encoding="utf-8"))["mphash"]
    days = {}
    for d in r["days"]:
        days.setdefault((d["k"], d["where"]), d)
    return r, days


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--games", default="A,B")
    ap.add_argument("--json")
    a = ap.parse_args()
    names = a.games.split(",")
    try:
        R = {g: load(a.run, g) for g in names}
    except (OSError, KeyError) as e:
        print("no data: %r" % e); return 2
    keys = R[names[0]][0]["keys"]
    out = {"games": {}, "first_diff": None}
    for g in names:
        r, days = R[g]
        us = [d["us"] for d in days.values() if d["where"] == "sim"]
        out["games"][g] = {"days": len(days), "err": r["err"], "firstDay": r["firstDay"], "masks": r["masks"],
                           "ms_median": statistics.median(us) / 1000 if us else None,
                           "ms_max": max(us) / 1000 if us else None, "bytes": next(iter(days.values()))["bytes"]}
        print("%s: %d hashes, err %d, ms per day median %.2f max %.2f, %d bytes, cmd5/day check %s, masks %s" % (
            g, len(days), r["err"], out["games"][g]["ms_median"] or -1, out["games"][g]["ms_max"] or -1,
            out["games"][g]["bytes"], r["firstDay"], r["masks"]))
    base = R[names[0]][1]
    common = sorted(set.intersection(*[set(R[g][1]) for g in names]))
    eq = 0
    for key in common:
        hs = [R[g][1][key]["h"] for g in names]
        if all(h == hs[0] for h in hs):
            eq += 1
            continue
        if out["first_diff"] is None:
            d0 = R[names[0]][1][key]
            diff = []
            for i, c in enumerate(d0["crc"]):
                if any(i >= len(R[g][1][key]["crc"]) or R[g][1][key]["crc"][i] != c for g in names[1:]):
                    diff.append(keys[i] if i < len(keys) else str(i))
            out["first_diff"] = {"k": key[0], "where": key[1], "hashes": hs, "records": diff}
    print("common hashed days %d, equal %d" % (len(common), eq))
    if out["first_diff"]:
        f = out["first_diff"]
        print("FIRST DIFFERENT: day +%d (%s) %s, records differing (%d): %s" % (
            f["k"], f["where"], " / ".join(f["hashes"]), len(f["records"]), " ".join(f["records"])))
        last_eq = [k for k in common if k[0] < f["k"] and all(R[g][1][k]["h"] == R[names[0]][1][k]["h"] for g in names)]
        out["last_equal"] = last_eq[-1][0] if last_eq else None
        print("last equal day before it: %s" % out["last_equal"])
    else:
        print("ALL EQUAL")
    # per-layer cost (first game, sim hashes): sum of the per-record layer times
    d = [x for x in base.values() if x["where"] == "sim"]
    if d:
        tot = {}
        for x in d:
            for i, u in enumerate(x["lus"]):
                if u:
                    tot[keys[i]] = tot.get(keys[i], 0) + u
        top = sorted(tot.items(), key=lambda t: -t[1])[:6]
        out["layer_ms"] = {k: v / len(d) / 1000 for k, v in top}
        print("mean ms per hash by layer (first record of the layer): " + ", ".join("%s %.2f" % (k, v / len(d) / 1000) for k, v in top))
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1)
    return 1 if out["first_diff"] else 0


if __name__ == "__main__":
    sys.exit(main())
