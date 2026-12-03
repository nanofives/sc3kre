"""sitemap.py report.json [report2.json ...] - seed call sites from twin.js reports, mapped to the enclosing function.

Site = return address of the call into cRZRandom::Seed or into the ctor that calls it ("MODULE+0xRVA"). The enclosing
function comes from the module's Ghidra export (re/ghidra_export_<module>/functions/<addr>_<name>.c, "(N bytes)").
Prints: site, function, calls per report, threads, first original seed values (0xffffffff = timeGetTime path).
"""
import json
import os
import re
import sys

MAIN = os.environ.get("SC3_MAIN", os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")))
EXPORT = {"sc3u.exe": "ghidra_export", "simtransit.dll": "ghidra_export_simtransit", "simvariables.dll": "ghidra_export_simvariables"}
_idx = {}


def index(mod):
    m = mod.lower()
    if m in _idx:
        return _idx[m]
    d = EXPORT.get(m, "ghidra_export_" + m.rsplit(".", 1)[0])
    fd = os.path.join(MAIN, "re", d, "functions")
    out = []
    if os.path.isdir(fd):
        for f in os.listdir(fd):
            mm = re.match(r"([0-9a-f]{8})_(.*)\.c$", f)
            if not mm:
                continue
            with open(os.path.join(fd, f), encoding="utf-8", errors="replace") as fh:
                sz = re.search(r"\((\d+) bytes\)", fh.readline())
            out.append((int(mm.group(1), 16), int(sz.group(1)) if sz else 0, mm.group(2)))
    _idx[m] = out
    return out


def func(site):
    mod, off = site.split("+")
    base = 0x00400000 if mod.lower() == "sc3u.exe" else (0x12000000 if mod.lower() == "simbabld.dll" else 0x10000000)
    va = base + int(off, 16)
    for a, s, n in index(mod):
        if a <= va < a + s:
            return va, "%s 0x%08x" % (n, a)
    return va, "?"


def main():
    reps = [json.load(open(p)) for p in sys.argv[1:]]
    keys = sorted(set().union(*[r["seeds"].keys() for r in reps]))
    rows = []
    for k in keys:
        va, fn = func(k)
        ns = [r["seeds"].get(k, {}).get("n", 0) for r in reps]
        first = next((r["seeds"][k]["first"] for r in reps if k in r["seeds"]), [])
        tids = set()
        for r in reps:
            tids |= set(r["seeds"].get(k, {}).get("tids", {}).keys())
        rows.append((k, va, fn, ns, first, len(tids)))
    for k, va, fn, ns, first, nt in sorted(rows, key=lambda x: x[0]):
        print("%-24s 0x%08x %-55s n=%-14s thr=%d first=%s" % (k, va, fn[:55], ns, nt, [hex(x) for x in first[:2]]))
    print("%d sites" % len(rows))


if __name__ == "__main__":
    main()
