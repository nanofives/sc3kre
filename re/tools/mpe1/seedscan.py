"""seedscan.py - static inventory of time / RNG sources in every SC3U module (original/modules + SC3U.exe).

For each module: cRZRandom::Seed bodies (27-byte pattern), and every call through the IAT to a time or RNG import
(timeGetTime, GetTickCount, QueryPerformanceCounter, GetSystemTime*, GetLocalTime, time, clock, rand, srand,
_ftime, GetSystemTimeAsFileTime). Prints one line per call site with the enclosing Seed match flag.
    py -3.12 seedscan.py [--json out.json]
"""
import sys, os, re, json, pefile
MAIN = os.environ.get("SC3_MAIN", os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")))
SEED = re.compile(rb"\x8b\x44\x24\x04\x56\x83\xf8\xff\x8b\xf1\x75\x06\xff\x15(....)\x89\x06\x89\x46\x04\x5e\xc2\x04\x00", re.S)
WATCH = {"timegettime", "gettickcount", "queryperformancecounter", "getsystemtime", "getlocaltime", "time", "clock",
         "rand", "srand", "_ftime", "getsystemtimeasfiletime", "_time64", "_ftime64"}
mods = [os.path.join(MAIN, "original", "SC3U.exe")] + sorted(
    os.path.join(MAIN, "original", "modules", f) for f in os.listdir(os.path.join(MAIN, "original", "modules"))
    if f.lower().endswith(".dll"))
out = {}
for path in mods:
    name = os.path.basename(path)
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    iat = {}
    for d in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        for imp in d.imports:
            nm = (imp.name or b"").decode(errors="replace")
            if nm.lower() in WATCH:
                iat[imp.address] = "%s!%s" % (d.dll.decode().lower(), nm)
    seeds = [base + m.start() for m in SEED.finditer(img)]
    sites = []
    for addr, nm in iat.items():
        pat = re.escape(b"\xff\x15" + addr.to_bytes(4, "little"))       # call [iat]
        for m in re.finditer(pat, img):
            va = base + m.start()
            inseed = any(s <= va < s + 27 for s in seeds)
            sites.append((va, nm, inseed))
        pat2 = re.escape(b"\x8b") + b"[\x05\x0d\x15\x1d\x2d\x35\x3d]" + re.escape(addr.to_bytes(4, "little"))  # mov reg,[iat]
        for m in re.finditer(pat2, img):
            sites.append((base + m.start(), nm + " (mov reg,[iat])", False))
    sites.sort()
    out[name] = {"base": base, "seeds": seeds, "imports": sorted(set(iat.values())), "sites": sites}
    print("== %s base %08x  Seed bodies: %s  imports: %s" % (name, base, " ".join("%08x" % s for s in seeds) or "-",
                                                             ", ".join(sorted(set(iat.values()))) or "-"))
    for va, nm, inseed in sites:
        if not inseed:
            print("   %08x  %s" % (va, nm))
if len(sys.argv) > 2 and sys.argv[1] == "--json":
    json.dump(out, open(sys.argv[2], "w"), indent=1)
