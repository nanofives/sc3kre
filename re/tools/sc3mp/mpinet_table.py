"""mpinet_table.py - latency.jsonl (mpinet_test.py) -> a markdown table (stream mpinet, 2026-12-05).

  py -3.12 re/tools/sc3mp/mpinet_table.py verify/mpinet/runs/latency.jsonl [--label-prefix x]
Takes the LAST line per label (a rerun replaces the earlier result).
"""
import json
import sys


def f(v, d=0):
    try:
        return ("%." + str(d) + "f") % float(v)
    except (TypeError, ValueError):
        return "-"


def main():
    path = sys.argv[1]
    rows = {}
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line:
            continue
        r = json.loads(line)
        rows[(r["test"], r.get("label") or r["time"])] = r
    print("| run | round trip / jitter / loss | input delay | measured ping | days/s | boundary waits A / B (sum, max ms) | stalls >=50 / >=250 ms (A+B) | own-command latency A / B (avg, max ms) | resync s | saves | result |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for (test, label), r in rows.items():
        a, b = r.get("A") or {}, r.get("B") or {}
        s50 = sum(int(x.get("stalls_50") or 0) for x in (a, b))
        s250 = sum(int(x.get("stalls_250") or 0) for x in (a, b))
        rtt = "%d ms / %d / %g%%" % (2 * r["delay_one_way"], r["jitter"], r["loss"])
        dl = "%s (%s)" % (r.get("delay_chosen", a.get("delay", "?")), r.get("delay_mode", r.get("delay_turns")))
        ping = r.get("ping_end_ms") or []
        ping = str(max(ping)) if ping else "-"
        print("| %s %s | %s | %s | %s | %s | %s, %s / %s, %s | %d / %d | %s, %s / %s, %s | %s | %s | %s |" % (
            test, label, rtt, dl, ping, f(r.get("days_per_s_turns"), 2),
            f(a.get("wait_ms_sum")), f(a.get("wait_ms_max")), f(b.get("wait_ms_sum")), f(b.get("wait_ms_max")), s50, s250,
            f(a.get("cmd_lat_avg")), f(a.get("cmd_lat_max")), f(b.get("cmd_lat_avg")), f(b.get("cmd_lat_max")),
            r.get("resync_s", "-"), "equal" if r.get("pass") else "?", "PASS" if r.get("pass") else "FAIL"))


if __name__ == "__main__":
    main()
