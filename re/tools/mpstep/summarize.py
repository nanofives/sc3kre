"""summarize.py OUT [--ref60 SHA] - one table row per run under OUT (matrix.sh / lockstep.py summary.json files):
days per real second (game A and B; *_sim_d_s = from the sim's own command-5 completions, the only valid one for
turbo; A_d_s = from tick_day, the clock), mean ms per turn in each phase, controller RPC ms, A = B save, and whether the
+60 save equals a reference SHA-256 (default: E2's pinned stock +60 save, verify/mpe2/RESULTS.md)."""
import glob
import hashlib
import json
import os
import sys

REF60 = "a58b5fc022516ff373221e7ead1e71f4995da3b44629ad1d5a6fa7e516d64c7a"


def sha(p):
    return hashlib.sha256(open(p, "rb").read()).hexdigest() if os.path.exists(p) else None


def main():
    out = sys.argv[1]
    ref = sys.argv[sys.argv.index("--ref60") + 1] if "--ref60" in sys.argv else REF60
    rows = []
    for s in sorted(glob.glob(os.path.join(out, "*", "summary.json")), key=os.path.getmtime):
        d = os.path.dirname(s)
        j = json.load(open(s))
        a = j["args"]
        g = j["games"]
        ha, hb = sha(os.path.join(d, "A", "twin.sc3")), sha(os.path.join(d, "B", "twin.sc3"))
        ra, rb = (g.get(n, {}).get("rate") or {} for n in "AB")
        sa, sb = (g.get(n, {}).get("rate_sim") or {} for n in "AB")
        ph = g.get("A", {}).get("phases", {})
        rows.append({
            "run": os.path.basename(d), "mode": a["mode"], "turn": a["turn"], "window": a["window"], "speed": a["speed"],
            "period": a.get("period", 0), "msday": a.get("ms_per_day", 0), "credit": a.get("credit", False), "days": a["days"],
            "A_sim_d_s": sa.get("days_per_s"), "B_sim_d_s": sb.get("days_per_s"),
            "A_d_s": ra.get("days_per_s"), "B_d_s": rb.get("days_per_s"), "A_ms_day": ra.get("ms_per_day"),
            "sim_ms_day": ra.get("sim_ms_per_day"),
            "run_ms": ph.get("run", {}).get("mean"), "mark_ms": ph.get("mark", {}).get("mean"), "drain_ms": ph.get("drain", {}).get("mean"),
            "wait_ms": ph.get("wait", {}).get("mean"), "work_ms": ph.get("work", {}).get("mean"), "turn_ms": ph.get("total", {}).get("mean"),
            "rpc_ms": (j.get("rpc_ms") or {}).get("mean"),
            "hash_eq": (j.get("hash") or {}).get("equal_boundaries"), "hash_diff": (j.get("hash") or {}).get("n_mismatch"),
            "A_eq_B": (ha == hb) if ha and hb else None,
            "eq_ref60": (ha == ref) if a["days"] == 60 and ha else None,
            "sha_A": ha[:16] if ha else None, "err": (g.get("A", {}).get("err") or [])[:2]})
    cols = ["run", "A_sim_d_s", "B_sim_d_s", "A_d_s", "B_d_s", "A_ms_day", "sim_ms_day", "run_ms", "mark_ms", "drain_ms", "wait_ms", "work_ms", "turn_ms",
            "rpc_ms", "hash_eq", "hash_diff", "A_eq_B", "eq_ref60", "sha_A"]
    print("| " + " | ".join(cols) + " |")
    print("|" + "---|" * len(cols))
    for r in rows:
        print("| " + " | ".join("" if r[c] is None else str(r[c]) for c in cols) + " |")
    json.dump(rows, open(os.path.join(out, "table.json"), "w"), indent=1)
    for r in rows:
        if r["err"]:
            print(r["run"], "errors", r["err"])


if __name__ == "__main__":
    main()
