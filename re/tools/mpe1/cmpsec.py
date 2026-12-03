"""cmpsec.py A.sc3 B.sc3 [--json out.json] - E1 save comparison, record by record and section by section.

Prints every IXF record and every city-payload section (type, group, instance, class name from city_parse.KNOWN_CLASS)
that differs: size each side, differing byte count, first differing offset, and the differing byte runs (merged when
closer than 8 bytes; at most 12 runs shown). Ends with totals: records, sections, sections differing, bytes differing.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.abspath(os.path.join(HERE, ".."))
sys.path.insert(0, TOOLS)
import ixf_parse  # noqa: E402
import city_parse as CP  # noqa: E402


def load(p):
    recs, d = ixf_parse.parse(p)
    out = {}
    for r in recs:
        body = d[r["offset"]:r["offset"] + r["size"]]
        key = (r["type"], r.get("group"), r.get("instance"))
        if CP.is_compressed_payload(body):
            dec, _ = CP.parse_payload(body)
            out[key] = ("pay", dec)
        else:
            out[key] = ("raw", body)
    return out


def runs(x, y, gap=8):
    n = min(len(x), len(y))
    diff = [i for i in range(n) if x[i] != y[i]]
    rs, cur = [], None
    for i in diff:
        if cur and i - cur[1] <= gap:
            cur[1] = i
        else:
            cur = [i, i]; rs.append(cur)
    return diff, rs


def compare(fa, fb):
    A, B = load(fa), load(fb)
    res = {"records": len(A), "diff_records": [], "sections": 0, "diff_sections": [], "bytes": 0}
    for k in sorted(set(A) | set(B), key=str):
        if k not in A or k not in B:
            res["diff_records"].append({"key": "%08x:%s:%s" % k, "only": "A" if k in A else "B"}); continue
        (ka, da), (kb, db) = A[k], B[k]
        if ka == "pay":
            _, ea = CP.parse_sections(da); _, eb = CP.parse_sections(db)
            sa = {(e["type"], e["group"], e["instance"]): da[e["abs"]:e["abs"] + e["size"]] for e in ea}
            sb = {(e["type"], e["group"], e["instance"]): db[e["abs"]:e["abs"] + e["size"]] for e in eb}
            res["sections"] += len(set(sa) | set(sb))
            for s in sorted(set(sa) | set(sb)):
                x, y = sa.get(s), sb.get(s)
                if x == y:
                    continue
                if x is None or y is None:
                    res["diff_sections"].append({"sec": "%08x:%08x:%d" % s, "only": "A" if y is None else "B"}); continue
                d, rs = runs(x, y)
                nd = len(d) + abs(len(x) - len(y))
                res["bytes"] += nd
                res["diff_sections"].append({"sec": "%08x:%08x:%d" % s, "cls": CP.KNOWN_CLASS.get(s[1], ""),
                                             "size": [len(x), len(y)], "ndiff": nd, "first": d[0] if d else None,
                                             "runs": [[r0, r1, x[r0:r1 + 1].hex(), y[r0:r1 + 1].hex()] for r0, r1 in rs[:12]],
                                             "nruns": len(rs)})
        elif da != db:
            d, rs = runs(da, db)
            res["bytes"] += len(d) + abs(len(da) - len(db))
            res["diff_records"].append({"key": "%08x:%s:%s" % k, "size": [len(da), len(db)], "ndiff": len(d),
                                        "runs": [[r0, r1, da[r0:r1 + 1].hex(), db[r0:r1 + 1].hex()] for r0, r1 in rs[:12]]})
    return res


def main():
    fa, fb = sys.argv[1], sys.argv[2]
    if open(fa, "rb").read() == open(fb, "rb").read():
        print("IDENTICAL (byte for byte, %d bytes)" % os.path.getsize(fa))
        res = {"identical": True}
    else:
        res = compare(fa, fb)
        for r in res["diff_records"]:
            print("RECORD %s %s" % (r["key"], r.get("only") and "only in " + r["only"] or
                                    "size %s, %d bytes differ" % (r["size"], r["ndiff"])))
        for s in res["diff_sections"]:
            if "only" in s:
                print("SECTION %s only in %s" % (s["sec"], s["only"])); continue
            print("SECTION %s %-18s size %d/%d  %6d bytes differ in %d runs, first +0x%x"
                  % (s["sec"], s["cls"], s["size"][0], s["size"][1], s["ndiff"], s["nruns"], s["first"] or 0))
            for r0, r1, hx, hy in s["runs"][:4]:
                print("     +0x%05x..+0x%05x  A %s  B %s" % (r0, r1, hx[:48], hy[:48]))
        print("TOTAL %d records, %d sections, %d sections differ, %d records differ (raw), %d bytes differ"
              % (res["records"], res["sections"], len(res["diff_sections"]), len(res["diff_records"]), res["bytes"]))
    if len(sys.argv) > 4 and sys.argv[3] == "--json":
        json.dump(res, open(sys.argv[4], "w"), indent=1)


if __name__ == "__main__":
    main()
