"""zipcheck.py - sc3mods_2026-12-09.zip against the 12-08b zip (names, CRC + size, order of the old entries), against the
stage (every non-extras entry that the stage also has, byte compare; the known exceptions listed), and the extras
entries against stage/bridge_looks_1209 (byte compare). Also: no ledger / packs / bldimport state."""
import json, zipfile, zlib
OLD, NEW = "stage/sc3mods_2026-12-08b.zip", "stage/sc3mods_2026-12-09.zip"
a, b = zipfile.ZipFile(OLD), zipfile.ZipFile(NEW)
ia = {i.filename: i for i in a.infolist()}; ib = {i.filename: i for i in b.infolist()}
add = [n for n in ib if n not in ia]; rem = [n for n in ia if n not in ib]
chg = [n for n in ib if n in ia and (ia[n].CRC, ia[n].file_size) != (ib[n].CRC, ib[n].file_size)]
print(f"{NEW} vs {OLD}: {len(ib)} vs {len(ia)} entries, {len(add)} added, {len(chg)} changed, {len(rem)} removed")
ex_add = [n for n in add if n.startswith("extras/")]; ex_chg = [n for n in chg if n.startswith("extras/")]
print(f"  outside extras/: {len(add) - len(ex_add)} added, {len(chg) - len(ex_chg)} changed")
print(f"  extras/: {len(ex_add)} added, {len(ex_chg)} changed")
oldorder = [i.filename for i in a.infolist() if i.filename in ib]
neworder = [i.filename for i in b.infolist() if i.filename in ia]
print("  old entries keep their order:", oldorder == neworder)
man = {f["path"]: f for f in json.load(open("stage/release_1209/manifest.json"))["files"]}
same = diff = 0; diffs = []
for n, i in ib.items():
    if n.startswith("extras/") or n not in man:
        continue
    if open("stage/release_1209/" + n, "rb").read() == b.read(n):
        same += 1
    else:
        diff += 1; diffs.append(n)
print(f"  entries also in the stage: {same} byte-equal, {diff} differ {diffs}")
eq = ne = 0
for n in ib:
    if n.startswith("extras/bridge_looks/") and not n.endswith("README.txt"):
        src = "stage/bridge_looks_1209/" + n[len("extras/bridge_looks/"):]
        if open(src, "rb").read() == b.read(n): eq += 1
        else: ne += 1
print(f"  extras look files: {eq} byte-equal to stage/bridge_looks_1209, {ne} differ")
rd = b.read("extras/bridge_looks/README.txt") == open("verify/mods_release_1209/extras_readme.txt", "rb").read()
print("  extras README = extras_readme.txt:", rd)
bad = [n for n in ib if any(k in n.lower() for k in ("ledger.json", "/packs/", "bldimport/"))]
print("  ledger / packs / bldimport entries:", len(bad), bad[:3])
for n in ("mods/netmod/bridgeprice.ini",) + tuple(sorted(x for x in ib if x.startswith("mods/netmod/bridgepick/"))):
    pass
print("  bridgeprice.ini in zip:", "mods/netmod/bridgeprice.ini" in ib, "| bridgepick pictures:", sum(1 for x in ib if x.startswith("mods/netmod/bridgepick/")))
print("  changed outside extras:")
for n in chg:
    if not n.startswith("extras/"): print("    M", n, ia[n].file_size, "->", ib[n].file_size)
print("  added outside extras:")
for n in add:
    if not n.startswith("extras/"): print("    A", n, ib[n].file_size)
