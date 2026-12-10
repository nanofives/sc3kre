"""add_bridgepick.py STAGE PICS - copy the Bridge window's pictures (bridgepick_thumbs.py output) into
STAGE/mods/netmod/bridgepick and add them to STAGE/manifest.json with the stager's rules (seed false, own true: shipped
by us, sc3_update -Prune keeps them). stage_lan_release.py ships only mods/netmod/{overlay,tables} and bridgeprice.ini,
so without this step a LAN PC and the zip get no pictures (pendtests finding 1). Count, bytes and order as the stager."""
import hashlib, json, os, shutil, sys
stage, pics = sys.argv[1], sys.argv[2]
d = os.path.join(stage, "mods", "netmod", "bridgepick")
os.makedirs(d, exist_ok=True)
man = json.load(open(os.path.join(stage, "manifest.json"), encoding="utf-8"))
have = {f["path"].lower() for f in man["files"]}
n = 0
for f in sorted(os.listdir(pics)):
    if not f.lower().endswith(".bmp"):
        continue
    dst = os.path.join(d, f)
    shutil.copy2(os.path.join(pics, f), dst)
    rel = "mods/netmod/bridgepick/" + f
    if rel.lower() in have:
        sys.exit("already listed: " + rel)
    man["files"].append({"path": rel, "size": os.path.getsize(dst), "sha256": hashlib.sha256(open(dst, "rb").read()).hexdigest(),
                         "seed": False, "own": True})
    n += 1
man["files"].sort(key=lambda e: e["path"].lower())
man["count"] = len(man["files"]); man["bytes"] = sum(e["size"] for e in man["files"])
with open(os.path.join(stage, "manifest.json"), "w", encoding="utf-8", newline="\n") as fh:
    json.dump(man, fh, indent=1)
print("added %d picture(s): %d files, %.1f MB, own %d" % (n, man["count"], man["bytes"] / 1e6, sum(e["own"] for e in man["files"])))
