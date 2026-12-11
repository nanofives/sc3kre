"""zipcheck.py - rel1211: sc3mods_2026-12-11.zip against the 12-10 zip without its extras/ (names, CRC + size, order of
the old entries) and against stage/release_1211 (byte compare, known exceptions listed), and the two extras zips against
stage/bridge_looks_1211 and stage/extras_1211 (byte compare; together they hold every extras file once, the looks README
in both). Also: no ledger / packs / bldimport state, every zip under 2 GiB."""
import json, os, zipfile
OLD, NEW = "stage/sc3mods_2026-12-10.zip", "stage/sc3mods_2026-12-11.zip"
X = ["stage/sc3mods_2026-12-11_extras_1.zip", "stage/sc3mods_2026-12-11_extras_2.zip"]
a, b = zipfile.ZipFile(OLD), zipfile.ZipFile(NEW)
ia = {i.filename: i for i in a.infolist() if not i.filename.startswith("extras/")}; ib = {i.filename: i for i in b.infolist()}
add = [n for n in ib if n not in ia]; rem = [n for n in ia if n not in ib]
chg = [n for n in ib if n in ia and (ia[n].CRC, ia[n].file_size) != (ib[n].CRC, ib[n].file_size)]
print(f"{NEW}: {len(ib)} entries. Against {OLD} without extras/ ({len(ia)} entries): {len(add)} added, {len(chg)} changed, {len(rem)} removed")
print("  extras/ entries in the main zip:", sum(n.startswith("extras/") for n in ib))
oldorder = [n for n in ia if n in ib]; neworder = [i.filename for i in b.infolist() if i.filename in ia]
print("  old entries keep their order:", oldorder == neworder)
man = {f["path"]: f for f in json.load(open("stage/release_1211/manifest.json"))["files"]}
same = 0; diffs = []
for n in ib:
    if n in man:
        if open("stage/release_1211/" + n, "rb").read() == b.read(n): same += 1
        else: diffs.append(n)
print(f"  entries also in the stage: {same} byte-equal, {len(diffs)} differ {diffs}")
bad = [n for n in ib if any(k in n.lower() for k in ("ledger.json", "/packs/", "bldimport/"))]
print("  ledger / packs / bldimport entries:", len(bad))
print("  bridgeprice.ini:", "mods/netmod/bridgeprice.ini" in ib, "| bridgepick pictures:", sum(1 for x in ib if x.startswith("mods/netmod/bridgepick/")))
print("  README.txt header:", b.read("README.txt").decode("utf-8").split(chr(10))[1])
seen = {}
for zp in X:
    z = zipfile.ZipFile(zp); eq = ne = 0; looks = set()
    for i in z.infolist():
        n = i.filename
        seen.setdefault(n, []).append(zp)
        if n == "extras/bridge_looks/README.txt":
            ok = z.read(n) == open("verify/mods_release_1211/extras_readme.txt", "rb").read()
        elif n == "extras/avenue_underpass_more/README.txt":
            ok = z.read(n) == open("verify/mods_release_1211/extras_aumore_readme.txt", "rb").read()
        elif n.startswith("extras/bridge_looks/"):
            looks.add(n.split("/")[2]); ok = z.read(n) == open("stage/bridge_looks_1211/" + n[len("extras/bridge_looks/"):], "rb").read()
        elif n.startswith("extras/avenue_underpass_more/"):
            looks.add("avenue_underpass_more"); ok = z.read(n) == open("stage/extras_1211/avenue_underpass_more/" + n[len("extras/avenue_underpass_more/"):], "rb").read()
        else:
            ok = False; print("  unexpected entry", n)
        eq += ok; ne += not ok
    print(f"{zp}: {len(z.infolist())} entries, {eq} byte-equal to their source, {ne} differ, folders {sorted(looks)}, "
          f"size {os.path.getsize(zp):,} = {os.path.getsize(zp) / 2**30:.3f} GiB")
dup = [n for n, v in seen.items() if len(v) > 1]
src = sum(len(fs) for _, _, fs in os.walk("stage/bridge_looks_1211")) + sum(len(fs) for _, _, fs in os.walk("stage/extras_1211/avenue_underpass_more"))
print(f"extras zips together: {len(seen)} distinct entries, in both: {dup}; source files {src} + 2 READMEs")
print(f"main size {os.path.getsize(NEW):,} = {os.path.getsize(NEW) / 2**30:.3f} GiB")
print("  changed outside extras:")
for n in chg: print("    M", n, ia[n].file_size, "->", ib[n].file_size)
print("  added:")
for n in add: print("    A", n, ib[n].file_size)
