"""detalt_summary.py <sc3perf.log> [--skip N] [--last N] [--agent agent.log] | --rate <agent.log>... - mpmods: sc3perf TRAFFIC_DET A/B inside one game (traffic_det_alt=N).

sc3perf flips TRAFFIC_DET on and off every N seconds at a batch boundary and logs one DETALT line per window:
  DETALT> window k det=D S s: days d, trips t, routing R ms (x ms/trip), sim waited W ms, merge M ms
Prints a table per mode (det=0 synchronous TRAFFIC_MT, det=1 TRAFFIC_DET) over the windows after --skip (default 2,
the load and the first month), with medians and totals: game days per 100 s, ms routing per trip, sim-thread wait per
1000 trips, merge per 1000 trips. Windows with no trips are counted for days but listed apart.
--agent: take game days from twin.js's "DAY +k" lines (every 10 days, interpolated) instead of sc3perf's day counter,
which stays 0 under twin.js (its Frida hook sits on the same tick_day entry sc3perf's day hook patches). Both logs
count ms from process start (sc3perf at DLL load, twin.js at script load before resume).
"""
import re
import statistics
import sys

TS = re.compile(r"^\[\s*([\d.]+) ms\]")
DAYP = re.compile(r"^\s*(\d+) DAY \+(\d+)")
PAT = re.compile(r"DETALT> window (\d+) det=(\d) ([\d.]+) s: days (\d+), trips (\d+), routing (\d+) ms \(([\d.]+) ms/trip\), "
                 r"sim waited (\d+) ms, merge (\d+) ms")


def rate(agent, d0=30):
    """whole-game rate for a game with no DETALT windows (TRAFFIC_SMOOTH cannot switch in a game): game days per 100 s
    between twin.js's "DAY +d0" and its last DAY line"""
    marks = [(int(m.group(1)), int(m.group(2))) for m in (DAYP.match(l) for l in open(agent, encoding="latin-1")) if m]
    marks = [x for x in marks if x[1] >= d0]
    if len(marks) < 2:
        print("not enough DAY lines after +%d" % d0); return
    (t0, a), (t1, b) = marks[0], marks[-1]
    print("%s: days +%d..+%d in %.1f s = %.1f game days per 100 s" % (agent, a, b, (t1 - t0) / 1000.0, 100000.0 * (b - a) / (t1 - t0)))


def main():
    args = sys.argv[1:]
    if args and args[0] == "--rate":
        for a in args[1:]:
            rate(a)
        return
    skip = 2
    agent = None
    if "--agent" in args:
        i = args.index("--agent"); agent = args[i + 1]; del args[i:i + 2]
    marks = []
    if agent:
        for line in open(agent, encoding="latin-1"):
            m = DAYP.match(line)
            if m:
                marks.append((int(m.group(1)), int(m.group(2))))

    def day_at(t):
        if not marks or t <= marks[0][0]:
            return marks[0][1] if marks else 0
        for (t0, d0), (t1, d1) in zip(marks, marks[1:]):
            if t <= t1:
                return d0 + (d1 - d0) * (t - t0) / (t1 - t0)
        return marks[-1][1]
    if "--skip" in args:
        i = args.index("--skip"); skip = int(args[i + 1]); del args[i:i + 2]
    last = 10 ** 9   # --last N: ignore windows after N (the sim stopped, e.g. the +367 pause on Europolis 1024)
    if "--last" in args:
        i = args.index("--last"); last = int(args[i + 1]); del args[i:i + 2]
    rows = []
    for line in open(args[0], encoding="latin-1"):
        m = PAT.search(line)
        ts = TS.match(line)
        if m:
            k, det, sec, days, trips, rout, mpt, wait, merge = m.groups()
            rows.append(dict(k=int(k), det=int(det), s=float(sec), days=int(days), trips=int(trips), rout=int(rout),
                             wait=int(wait), merge=int(merge)))
            if agent and ts:
                t1 = float(ts.group(1)); t0 = t1 - 1000.0 * float(sec)
                rows[-1]["days"] = day_at(t1) - day_at(t0)
    rows = [r for r in rows if skip < r["k"] <= last]
    print("%d windows after skipping the first %d" % (len(rows), skip))
    print("%4s %4s %6s %5s %7s %8s %9s %8s %7s" % ("win", "det", "s", "days", "trips", "rout ms", "ms/trip", "wait ms", "merge"))
    for r in rows:
        print("%4d %4d %6.1f %5.1f %7d %8d %9.4f %8d %7d" % (r["k"], r["det"], r["s"], r["days"], r["trips"], r["rout"],
              r["rout"] / r["trips"] if r["trips"] else 0, r["wait"], r["merge"]))
    print()
    names = {0: "sync TRAFFIC_MT", 1: "TRAFFIC_DET", 2: "serial, traffic_mt off"}   # det= is the mode (traffic_det_alt_serial)
    for det in (0, 1, 2):
        rs = [r for r in rows if r["det"] == det]
        if not rs:
            continue
        sec = sum(r["s"] for r in rs); days = sum(r["days"] for r in rs); trips = sum(r["trips"] for r in rs)
        tr = [r for r in rs if r["trips"]]
        print("det=%d (%s): %d windows, %.0f s, %d days = %.1f days per 100 s (median window %.1f), %d trips" % (
            det, names[det], len(rs), sec, days, 100.0 * days / sec,
            statistics.median([100.0 * r["days"] / r["s"] for r in rs]), trips))
        if trips:
            print("        routing %.4f ms/trip (median window %.4f), sim waited %.1f ms per 1000 trips, merge %.2f ms per 1000 trips" % (
                sum(r["rout"] for r in rs) / trips, statistics.median([r["rout"] / r["trips"] for r in tr]),
                1000.0 * sum(r["wait"] for r in rs) / trips, 1000.0 * sum(r["merge"] for r in rs) / trips))


if __name__ == "__main__":
    main()
