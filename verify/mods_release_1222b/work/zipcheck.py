"""zipcheck.py - rel1222b: sc3mods_2026-12-22b.zip against the 12-18 zip (names, CRC + size, order) and against
stage/release_1222b (byte compare). No extras entries, no ledger/packs/bldimport."""
import json, zipfile
OLD, NEW = "stage/sc3mods_2026-12-22.zip", "stage/sc3mods_2026-12-22b.zip"
a, b = zipfile.ZipFile(OLD), zipfile.ZipFile(NEW)
print("testzip:", b.testzip())
ia = {i.filename: i for i in a.infolist()}; ib = {i.filename: i for i in b.infolist()}
add = [n for n in ib if n not in ia]; rem = [n for n in ia if n not in ib]
chg = [n for n in ib if n in ia and (ia[n].CRC, ia[n].file_size) != (ib[n].CRC, ib[n].file_size)]
print(f"{NEW}: {len(ib)} entries vs {OLD} {len(ia)}: {len(add)} added, {len(chg)} changed, {len(rem)} removed")
for n in chg: print("  changed", n, ia[n].file_size, "->", ib[n].file_size)
print("  same order:", [i.filename for i in a.infolist()] == [i.filename for i in b.infolist()])
print("  extras/ entries:", sum(n.startswith("extras/") for n in ib))
print("  ledger/packs/bldimport state entries:", sum(("ledger" in n.lower() or n.startswith("packs/") or "state.json" in n) for n in ib))
man = {f["path"] for f in json.load(open("stage/release_1222b/manifest.json"))["files"]}
same = 0; diff = []; nostage = 0
for n in ib:
    if n in man:
        if open("stage/release_1222b/" + n, "rb").read() == b.read(n): same += 1
        else: diff.append(n)
    else: nostage += 1
print(f"  byte-equal to the stage: {same}, different: {len(diff)} {diff}, not in the stage: {nostage}")
print("  Apps/sc3resize.dll == stage:", open("stage/release_1222b/Apps/sc3resize.dll","rb").read() == b.read("Apps/sc3resize.dll"))
print("  Apps/sc3mods.dll == stage:", open("stage/release_1222b/Apps/sc3mods.dll","rb").read() == b.read("Apps/sc3mods.dll"))
