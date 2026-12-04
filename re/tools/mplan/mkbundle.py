"""mkbundle.py - pack what the guest PC needs for the first LAN session (stream mplan, 2026-12-03).

    py -3.12 re/tools/mplan/mkbundle.py --tree dev/mplan/tree --inst dev/mplan/inst --out stage/mplan_bundle \
        --base stage/release/manifest.json [--extra-from verify/mpe2/e2_pa/mktree.json]

Model: re/tools/mpe2/mkbundle.py (bundle v2). Writes <out>/ and <out>.zip (zip root = the bundle contents):
  tree_manifest.json  path, size, SHA-256 of every file of the host's test tree (build leftovers, logs, run output out)
  files/              tree files the guest's player install cannot supply as-is: every tree file whose (path, SHA-256)
                      is not in --base (the LAN release manifest the tree was linked from: the dev-built loader, the
                      patched SC3U.exe, configs), the cfg / ini files, the test save, and the files --extra-from (a
                      mktree.json the guest PC wrote earlier) lists as missing or different there
  inst/               the host's mods folder: every mod DLL incl. sc3mp.dll and sc3winonly.dll, sc3lang/, any *.ini
  tools/              mplan/mplan.py, sc3mp/{mptest,mpturn_test,fakepeer}.py, mpe1/cmpsec.py, mpe2/mktree.py,
                      city_parse / ixf_parse / qfs, sc3io.py, mpui_drive.py (posted input only)
  README.md, run_guest.ps1, bundle_sha256.json
Nothing machine-specific is written into the tools; paths are derived from __file__ and the arguments.
"""
import argparse
import hashlib
import json
import os
import shutil
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
SKIP_DIR = {"httpcache", "multiplayer"}
SKIP_EXT = {".exp", ".lib", ".log", ".tmp", ".graphs", ".pdb", ".obj", ".orig"}
ALWAYS = ["Apps/sc3mods.dll", "Apps/SC3U.exe", "Apps/SC3.cfg", "Apps/SC3Net.cfg", "Apps/SC3U.ini"]
TOOL_FILES = ["mplan/mplan.py", "mplan/mplan_cmp.py", "sc3mp/mptest.py", "sc3mp/mpturn_test.py", "sc3mp/fakepeer.py", "mpe1/cmpsec.py",
              "mpe2/mktree.py", "city_parse.py", "ixf_parse.py", "qfs.py", "sc3io.py", "mpui_drive.py"]


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def manifest(tree):
    files, dirs = [], []
    for root, ds, fs in os.walk(tree):
        rel_root = os.path.relpath(root, tree).replace(os.sep, "/")
        ds[:] = [d for d in ds if d.lower() not in SKIP_DIR and not d.lower().startswith("obj_")]
        if not fs and not ds and rel_root != ".":
            dirs.append(rel_root)
        for f in fs:
            if os.path.splitext(f)[1].lower() in SKIP_EXT or f.lower().startswith("rz_") or f == "mktree.json":
                continue
            p = os.path.join(root, f)
            rel = os.path.relpath(p, tree).replace(os.sep, "/")
            files.append({"path": rel, "size": os.path.getsize(p), "sha256": sha(p)})
    files.sort(key=lambda x: x["path"].lower())
    return {"files": files, "dirs": sorted(dirs)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--base", required=True, help="manifest.json of the LAN release the tree was linked from")
    ap.add_argument("--city", default="Frankfurt, Germany.sc3")
    ap.add_argument("--extra-from", default="", help="a mktree.json from the guest PC (its missing + different files)")
    a = ap.parse_args()
    tree, inst, out = (os.path.abspath(x) for x in (a.tree, a.inst, a.out))
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(out)
    print("[1/6] manifest of the host tree", flush=True)
    man = manifest(tree)
    base = json.load(open(a.base, encoding="utf-8"))
    man["source"] = "host test tree, linked from LAN release %s" % base.get("label")
    json.dump(man, open(os.path.join(out, "tree_manifest.json"), "w", encoding="utf-8"), indent=0)
    print("      %d files, %d empty dirs, %.1f MB" % (len(man["files"]), len(man["dirs"]),
                                                    sum(f["size"] for f in man["files"]) / 1e6), flush=True)
    print("[2/6] files/", flush=True)
    known = {(f["path"].lower(), f["sha256"]) for f in base["files"]}
    notbase = [f["path"] for f in man["files"] if (f["path"].lower(), f["sha256"]) not in known]
    print("      %d tree files not in release %s as-is: %s" % (len(notbase), base.get("label"), ", ".join(notbase[:12])), flush=True)
    extra = []
    if a.extra_from:
        mj = json.load(open(a.extra_from, encoding="utf-8"))
        extra = list(mj.get("missing", [])) + [d["path"] for d in mj.get("different", [])]
        print("      + %d files the guest PC lacked or had in another version (%s)" % (len(extra), os.path.basename(a.extra_from)), flush=True)
    in_tree = {f["path"].lower(): f["path"] for f in man["files"]}
    want = sorted({in_tree[p.lower()] for p in ALWAYS + ["Cities/" + a.city] + notbase + extra if p.lower() in in_tree})
    for rel in want:
        dst = os.path.join(out, "files", rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(tree, rel), dst)
    print("      %d files carried" % len(want), flush=True)
    print("[3/6] inst/", flush=True)
    n = 0
    for root, ds, fs in os.walk(inst):
        ds[:] = [d for d in ds if not d.lower().startswith("obj_")]
        rel_root = os.path.relpath(root, inst)
        if rel_root != "." and not rel_root.lower().startswith("sc3lang"):
            continue
        for f in fs:
            if os.path.splitext(f)[1].lower() in SKIP_EXT or f.lower().startswith("sc3mp_"):
                continue
            dst = os.path.join(out, "inst", rel_root, f)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(os.path.join(root, f), dst)
            n += 1
    print("      %d files: %s" % (n, ", ".join(sorted(f for f in os.listdir(os.path.join(out, "inst")) if f.lower().endswith(".dll")))), flush=True)
    print("[4/6] tools/", flush=True)
    for rel in TOOL_FILES:
        dst = os.path.join(out, "tools", rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(TOOLS, rel), dst)
    print("[5/6] README.md + run_guest.ps1", flush=True)
    shutil.copy2(os.path.join(HERE, "BUNDLE_README.md"), os.path.join(out, "README.md"))
    shutil.copy2(os.path.join(HERE, "run_guest.ps1"), os.path.join(out, "run_guest.ps1"))
    sums = {}
    for root, _, fs in os.walk(out):
        for f in fs:
            p = os.path.join(root, f)
            sums[os.path.relpath(p, out).replace(os.sep, "/")] = sha(p)
    json.dump(sums, open(os.path.join(out, "bundle_sha256.json"), "w"), indent=1)
    print("[6/6] zip", flush=True)
    zp = out + ".zip"
    if os.path.exists(zp):
        os.remove(zp)
    with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
        for root, _, fs in os.walk(out):
            for f in fs:
                p = os.path.join(root, f)
                z.write(p, os.path.relpath(p, out))
    print("bundle %s (%d files), zip %s %.1f MB sha256 %s" % (out, len(sums), zp, os.path.getsize(zp) / 1e6, sha(zp)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
