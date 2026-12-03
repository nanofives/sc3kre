"""mkbundle.py - pack what the second PC needs for E2 (stream mpe2, 2026-12-03).

    py -3.12 re/tools/mpe2/mkbundle.py --tree dev/mpe2/tree --inst dev/mpe2/inst --out stage/mpe2_bundle \
        [--city "Frankfurt, Germany.sc3"]

Writes <out>/ (and <out>.zip, the one-file form):
  tree_manifest.json   path, size, SHA-256 of every file of the test tree (build leftovers and run logs left out)
  files/               the tree files the other PC's player install does not have as-is: the dev-built loader
                       Apps/sc3mods.dll, the patched Apps/SC3U.exe, the game preferences Apps/SC3.cfg, SC3Net.cfg,
                       SC3U.ini, and the test save
  inst/sc3winonly.dll  the windowed stock control (SC3MODS_LIST=sc3winonly.dll)
  tools/               twin.py, twin.js, cmpsec.py (+ city_parse, ixf_parse, qfs), mktree.py
  living/              this PC's saves (A, B at each stop) and host.json, for the compare on the other PC
  README.md, run_pa.ps1
Paths are derived from this file and the arguments; nothing machine-specific is written into the bundle's tools.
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
SKIP_DIR = {"httpcache"}
SKIP_EXT = {".exp", ".lib", ".log", ".tmp", ".graphs", ".pdb", ".obj", ".orig"}
OVERRIDE = ["Apps/sc3mods.dll", "Apps/SC3U.exe", "Apps/SC3.cfg", "Apps/SC3Net.cfg", "Apps/SC3U.ini"]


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
            if os.path.splitext(f)[1].lower() in SKIP_EXT:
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
    ap.add_argument("--city", default="Frankfurt, Germany.sc3")
    ap.add_argument("--living", default="", help="this PC's twin.py run folder: its saves + host.json go to living/")
    ap.add_argument("--extra-from", default="", help="a mktree.json from the other PC: its missing + different files "
                    "are added to files/ so that tree comes out identical (bundle v2, 2026-12-03)")
    a = ap.parse_args()
    tree, inst, out = (os.path.abspath(x) for x in (a.tree, a.inst, a.out))
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(out)
    print("[1/5] manifest of %s" % tree, flush=True)
    man = manifest(tree)
    man["source"] = "LIVING-PC dev/mpe2/tree (hard-linked from stage/release, label in stage/release/manifest.json)"
    json.dump(man, open(os.path.join(out, "tree_manifest.json"), "w", encoding="utf-8"), indent=0)
    print("      %d files, %d empty dirs, %.1f MB" % (len(man["files"]), len(man["dirs"]),
                                                    sum(f["size"] for f in man["files"]) / 1e6), flush=True)
    print("[2/5] files/", flush=True)
    extra = []
    if a.extra_from:
        mj = json.load(open(a.extra_from, encoding="utf-8"))
        extra = list(mj.get("missing", [])) + [d["path"] for d in mj.get("different", [])]
        print("      + %d files the other PC lacks or has in another version" % len(extra), flush=True)
    for rel in sorted(set(OVERRIDE + ["Cities/" + a.city] + extra)):
        dst = os.path.join(out, "files", rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(tree, rel), dst)
    print("[3/5] inst/ + tools/", flush=True)
    os.makedirs(os.path.join(out, "inst"))
    shutil.copy2(os.path.join(inst, "sc3winonly.dll"), os.path.join(out, "inst"))
    for rel in ["mpe1/twin.py", "mpe1/twin.js", "mpe1/cmpsec.py", "mpe2/mktree.py", "mpe2/e3.py", "mpe2/e3.js",
                "city_parse.py", "ixf_parse.py", "qfs.py"]:
        src = os.path.join(TOOLS, rel)
        if not os.path.exists(src):
            continue
        dst = os.path.join(out, "tools", rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)
    if a.living:
        lv = os.path.abspath(a.living)
        for root, _, fs in os.walk(lv):
            for f in fs:
                if f in ("twin.sc3", "host.json", "run.json"):
                    p = os.path.join(root, f)
                    dst = os.path.join(out, "living", os.path.relpath(p, lv))
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    shutil.copy2(p, dst)
    print("[4/5] README.md + run_pa.ps1", flush=True)
    for f in ("BUNDLE_README.md", "run_pa.ps1"):
        shutil.copy2(os.path.join(HERE, f), os.path.join(out, "README.md" if f == "BUNDLE_README.md" else f))
    sums = {}
    for root, _, fs in os.walk(out):
        for f in fs:
            p = os.path.join(root, f)
            sums[os.path.relpath(p, out).replace(os.sep, "/")] = sha(p)
    json.dump(sums, open(os.path.join(out, "bundle_sha256.json"), "w"), indent=1)
    print("[5/5] zip", flush=True)
    zp = out + ".zip"
    if os.path.exists(zp):
        os.remove(zp)
    with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
        for root, _, fs in os.walk(out):
            for f in fs:
                p = os.path.join(root, f)
                z.write(p, os.path.relpath(p, out))          # zip root = the bundle contents (v2)
    print("bundle %s (%d files), zip %s %.1f MB sha256 %s" % (out, len(sums), zp, os.path.getsize(zp) / 1e6, sha(zp)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
