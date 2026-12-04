"""mplan_cmp.py - compare the host's and the guest's side of one mplan.py run (stream mplan2, 2026-12-04).

    py -3.12 mplan_cmp.py <host out dir> <guest out dir> <test> [--json <result.json>]

Reads <test>_host.json / <test>_guest.json (and third_D_guest.sc3, the third player's save, for "third"):
  saves      cmpsec.py on each host / guest save pair: byte-identical, or only the camera record 620edfce differs
  applied    the APPLY lines (undo, modcmd): equal entry for entry
  probes     the probe tables after every undo step / the modcmd cells: equal
  gameover   both fired on the same city day
Prints one "[N/M] name PASS|FAIL detail" line per check and exits 1 on any FAIL.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CMPSEC = os.path.join(HERE, "..", "mpe1", "cmpsec.py")


def cmp_saves(p1, p2):
    if not (os.path.exists(p1) and os.path.exists(p2)):
        return False, "save missing (%s %s)" % (os.path.exists(p1), os.path.exists(p2))
    with open(p1, "rb") as f1, open(p2, "rb") as f2:
        if f1.read() == f2.read():
            return True, "byte-identical, %d bytes" % os.path.getsize(p1)
    r = subprocess.run([sys.executable, CMPSEC, p1, p2], capture_output=True, text=True, timeout=600)
    lines = [l for l in r.stdout.splitlines() if l.startswith("RECORD ") or l.startswith("SECTION ")]
    only_cam = bool(lines) and all(l.startswith("RECORD 620edfce:") for l in lines)
    return only_cam, ("only the camera record 620edfce differs" if only_cam else "differ: " + " | ".join(lines[:8]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("host_out")
    ap.add_argument("guest_out")
    ap.add_argument("test")
    ap.add_argument("--json", default="")
    a = ap.parse_args()
    h = json.load(open(os.path.join(a.host_out, "%s_host.json" % a.test), encoding="utf-8"))
    g = json.load(open(os.path.join(a.guest_out, "%s_guest.json" % a.test), encoding="utf-8"))
    checks = [("host result", h.get("result") == "PASS", h.get("result")), ("guest result", g.get("result") == "PASS", g.get("result"))]
    hs = os.path.join(a.host_out, "%s_host.sc3" % a.test)
    gs = os.path.join(a.guest_out, "%s_guest.sc3" % a.test)
    if os.path.exists(hs) or os.path.exists(gs):
        ok, why = cmp_saves(hs, gs)
        checks.append(("saves host = guest", ok, why))
    ds = os.path.join(a.guest_out, "third_D_guest.sc3")
    if a.test == "third":
        ok, why = cmp_saves(hs, ds)
        checks.append(("saves host = third player", ok, why))
    if "applied" in h or "applied" in g:
        ha, ga = h.get("applied", []), g.get("applied", [])
        diff = next((i for i, (x, y) in enumerate(zip(ha, ga)) if x != y), None)
        ok = ha == ga
        checks.append(("APPLY lines equal", ok, "%d / %d%s" % (len(ha), len(ga), "" if ok else ", first difference at %s" % diff)))
    if "probes" in h or "probes" in g:
        hp, gp = h.get("probes", {}), g.get("probes", {})
        bad = [k for k in sorted(set(hp) | set(gp)) if hp.get(k) != gp.get(k)]
        checks.append(("undo probes equal after every step", not bad, "%d steps%s" % (len(hp), "" if not bad else ", differ: %s" % bad)))
    if "cells" in h or "cells" in g:
        checks.append(("touched cells equal", h.get("cells") == g.get("cells"), str(h.get("cells"))[:200]))
    if a.test == "gameover":
        hf, gf = h.get("fired") or {}, g.get("fired") or {}
        checks.append(("fired on the same city day", bool(hf.get("gameover_day")) and hf.get("gameover_day") == gf.get("gameover_day"),
                       "host %s (+%s) / guest %s (+%s)" % (hf.get("gameover_day"), hf.get("gameover_k"), gf.get("gameover_day"), gf.get("gameover_k"))))
    n = len(checks)
    for i, (name, ok, why) in enumerate(checks, 1):
        print("[%d/%d] %s %s %s" % (i, n, name, "PASS" if ok else "FAIL", why), flush=True)
    allok = all(c[1] for c in checks)
    if a.json:
        json.dump({"test": a.test, "result": "PASS" if allok else "FAIL", "checks": [[c[0], c[1], c[2]] for c in checks]},
                  open(a.json, "w", encoding="utf-8"), indent=1)
    sys.exit(0 if allok else 1)


if __name__ == "__main__":
    main()
