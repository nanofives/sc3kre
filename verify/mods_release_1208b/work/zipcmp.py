"""zipcmp.py OLD.zip NEW.zip STAGE - entry compare (names, order, CRC + size) and the new zip's Apps/sc3resize.dll vs the stage."""
import hashlib, sys, zipfile
a = zipfile.ZipFile(sys.argv[1]); b = zipfile.ZipFile(sys.argv[2])
ia = {i.filename: i for i in a.infolist()}; ib = {i.filename: i for i in b.infolist()}
add = [n for n in ib if n not in ia]; rem = [n for n in ia if n not in ib]
chg = [n for n in ib if n in ia and (ia[n].CRC, ia[n].file_size) != (ib[n].CRC, ib[n].file_size)]
print(f"{sys.argv[2]} vs {sys.argv[1]}: {len(ib)} vs {len(ia)} entries, {len(add)} added, {len(chg)} changed, {len(rem)} removed")
for n in chg: print("  M", n, ia[n].file_size, "->", ib[n].file_size)
print("same order:", [i.filename for i in a.infolist()] == [i.filename for i in b.infolist()])
ex = [n for n in ib if n.startswith("extras/")]
print("extras entries:", len(ex), "all byte-equal (CRC+size):", all((ia[n].CRC, ia[n].file_size) == (ib[n].CRC, ib[n].file_size) for n in ex))
st = open(sys.argv[3] + "/Apps/sc3resize.dll", "rb").read()
print("Apps/sc3resize.dll == stage:", b.read("Apps/sc3resize.dll") == st, hashlib.sha256(st).hexdigest())
print("testzip:", b.testzip())
print("ledger/packs/bldimport entries:", sum(1 for n in ib if "ledger.json" in n or "/packs/" in n or "bldimport/" in n.lower() and "state" in n.lower()))
