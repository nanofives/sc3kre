#!/usr/bin/env python3
r"""orthfix: diff a sweep run against the xsect baseline (verify/xsect/cases/<id>.json cells, final_cells.json).

  py -3.12 verify/orthfix/compare.py RUN_DIR [--json OUT] [--base OTHER_RUN_DIR]

Per case: cells at build (piece.state of every network cell in the slot) and after the whole sweep. A case is
'same' when both match the baseline exactly. Changed cases list the cells that differ (baseline -> run).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(os.path.dirname(HERE), "xsect")


def load_cases(d):
    out = {}
    cd = os.path.join(d, "cases")
    for fn in sorted(os.listdir(cd)):
        if fn.endswith(".json"):
            r = json.load(open(os.path.join(cd, fn)))
            out[r["id"]] = r
    return out


def diff(a, b):
    keys = sorted(set(a) | set(b), key=lambda k: tuple(int(v) for v in k.split(",")))
    return [(k, a.get(k), b.get(k)) for k in keys if a.get(k) != b.get(k)]


def main(argv):
    run = argv[1]
    base = BASE
    if "--base" in argv:                      # another run as the baseline (its cases/ and final_cells.json)
        base = argv[argv.index("--base") + 1]
    base_c, run_c = load_cases(base), load_cases(run)
    base_f = json.load(open(os.path.join(base, "final_cells.json")))
    run_f = json.load(open(os.path.join(run, "final_cells.json"))) if os.path.exists(os.path.join(run, "final_cells.json")) else {}
    verd = json.load(open(os.path.join(BASE, "verdicts.json")))
    rep = {}
    for cid in sorted(base_c):
        if cid not in run_c:
            rep[cid] = {"status": "not run"}
            continue
        d_build = diff(base_c[cid]["cells"], run_c[cid]["cells"])
        d_final = diff(base_f.get(cid, {}).get("final", {}), run_f.get(cid, {}).get("final", {})) if run_f else None
        st = "same" if not d_build and not d_final else "changed"
        rep[cid] = {"status": st, "name": base_c[cid]["name"], "verdict_before": verd.get(cid, {}).get("v"),
                    "build_diff": d_build, "final_diff": d_final}
    n = {k: sum(1 for r in rep.values() if r["status"] == k) for k in ("same", "changed", "not run")}
    print("cases: %d same, %d changed, %d not run (final cells %s)" % (n["same"], n["changed"], n["not run"],
                                                                         "compared" if run_f else "not read"))
    for cid, r in rep.items():
        if r["status"] != "changed":
            continue
        print("  %s %-22s before=%-8s build %d cell(s), final %s" % (cid, r["name"], r["verdict_before"],
              len(r["build_diff"]), "-" if r["final_diff"] is None else "%d cell(s)" % len(r["final_diff"])))
        for k, a, b in (r["build_diff"] or [])[:12]:
            print("      %-9s %-12s -> %s" % (k, "%s.%s" % tuple(a) if a else ".", "%s.%s" % tuple(b) if b else "."))
    if "--json" in argv:
        json.dump(rep, open(argv[argv.index("--json") + 1], "w"), indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
