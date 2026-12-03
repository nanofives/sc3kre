"""cmpdump.py SAVE.sc3 DUMPDIR [--json out.json] - compare the hash sink's record bytes with the save's sections.

mphash.js with cfg.mphash.dumpStop writes every record the fake segment received to DUMPDIR/<n>_<type>_<group>_<inst>.bin,
right before twin.js saves the same state through the game's Save command. This prints, for every record, whether
the save has a section (or a raw IXF record) with the same key and the same bytes, and lists the save sections the
hash never saw. That is the coverage proof: a record equal byte for byte is the same data the save holds.

Masked fields (the petition ticker id, SIMDSTR obj+0xb8) are zeros in the dump, so those records differ at exactly
the masked offsets; they are reported with the differing byte count.
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "mpe1"))
import cmpsec  # noqa: E402  (re/tools/mpe1: IXF + city payload section loader)
import city_parse as CP  # noqa: E402,F401


def save_sections(path):
    out = {}
    for k, (kind, d) in cmpsec.load(path).items():
        if kind == "pay":
            _, ents = CP.parse_sections(d)
            for e in ents:
                out.setdefault((e["type"], e["group"], e["instance"]), []).append(d[e["abs"]:e["abs"] + e["size"]])
        else:
            out.setdefault(k, []).append(d)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("save")
    ap.add_argument("dump")
    ap.add_argument("--json")
    a = ap.parse_args()
    S = save_sections(a.save)
    seen = set()
    rows = []
    for fn in sorted(os.listdir(a.dump)):
        m = re.match(r"(\d+)_([0-9a-f]{8})_([0-9a-f]{8})_([0-9a-f]+)\.bin$", fn)
        if not m:
            continue
        key = (int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16))
        b = open(os.path.join(a.dump, fn), "rb").read()
        cand = S.get(key, [])
        st, nd = "NO SECTION", None
        for c in cand:
            if c == b:
                st, nd = "EQUAL", 0; break
        else:
            if cand:
                c = cand[0]
                nd = sum(1 for x, y in zip(b, c) if x != y) + abs(len(b) - len(c))
                st = "DIFF %d B (dump %d, save %d)" % (nd, len(b), len(c))
        seen.add(key)
        rows.append({"n": int(m.group(1)), "key": "%08x:%08x:%x" % key, "size": len(b), "status": st})
        print("%3s %-28s %9d  %s" % (m.group(1), "%08x:%08x:%x" % key, len(b), st))
    missing = sorted(k for k in S if k not in seen)
    tot = sum(len(x) for k in missing for x in S[k])
    print("save sections the hash did not see: %d (%d bytes)" % (len(missing), tot))
    for k in missing:
        print("   %08x:%08x:%x  %d" % (k + (sum(len(x) for x in S[k]),)))
    eq = sum(1 for r in rows if r["status"] == "EQUAL")
    print("records %d, equal %d, differ %d, no section %d" % (len(rows), eq,
          sum(1 for r in rows if r["status"].startswith("DIFF")), sum(1 for r in rows if r["status"] == "NO SECTION")))
    if a.json:
        json.dump({"rows": rows, "missing": ["%08x:%08x:%x" % k for k in missing]}, open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()
