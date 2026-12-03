"""mktree.py - build a test tree that is byte-identical to the LIVING-PC E2 tree (stream mpe2, 2026-12-03).

    py -3.12 mktree.py --game <game folder> --bundle <mpe2_bundle> --out <new tree folder> [--copy]

Reads <bundle>/tree_manifest.json (path, size, sha256 of every file of the LIVING-PC test tree) and places each file
at <out>/<path>, taken from <bundle>/files/<path> when the bundle carries it, else from <game>/<path>. A file is placed
only when its SHA-256 matches the manifest. Hard links by default (same volume, no extra disk), copies with --copy and
always for the files the game may write (Apps/SC3.cfg, Apps/SC3Net.cfg, Apps/SC3U.ini). Nothing is ever written
inside <game>. Files of <game> that are not in the manifest (the player's mod DLLs in Apps, community DLLs, extra
saves) are left out on purpose: the game maps every DLL in its Apps folder.

Prints progress, then every mismatch / missing file, and writes <out>/mktree.json. A mismatch under Apps/, Buildings/,
Scripts/ or the test save is CRITICAL (the stock game reads those). Anything else (mods/, community/, tools/, root
files, other saves) is only read by mods, which are off in E2, and is listed as a note. Exit 0 = no critical mismatch,
1 = at least one.
"""
import argparse
import hashlib
import json
import os
import shutil
import sys

WRITABLE = {"apps/sc3.cfg", "apps/sc3net.cfg", "apps/sc3u.ini"}
CRITICAL = ("apps/", "buildings/", "scripts/", "cities/frankfurt, germany.sc3")


def crit_path(rel, strict):
    """--strict (mods on): everything is critical except saves other than the test save (the session sends the city)"""
    r = rel.lower()
    if strict:
        return not (r.startswith("cities/") and not r.startswith(CRITICAL[3]))
    return r.startswith(CRITICAL)


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", required=True)
    ap.add_argument("--bundle", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--copy", action="store_true")
    ap.add_argument("--strict", action="store_true", help="every mismatch is critical except other saves (mods on: mplan 2026-12-03)")
    a = ap.parse_args()
    game, bundle, out = (os.path.abspath(x) for x in (a.game, a.bundle, a.out))
    if out == game:
        print("refusing: --out is the game folder"); return 2
    for sub in ("Apps", "Cities", "Buildings", "Scripts"):
        b = os.path.join(game, sub)
        if os.path.commonpath([b.lower(), out.lower()]) == b.lower():
            print("refusing: --out inside the game's %s folder" % sub); return 2
    man = json.load(open(os.path.join(bundle, "tree_manifest.json"), encoding="utf-8"))
    files = man["files"]
    if os.path.exists(out) and os.listdir(out):
        print("refusing: %s exists and is not empty" % out); return 2
    res = {"placed": 0, "from_bundle": 0, "linked": 0, "copied": 0, "missing": [], "different": []}
    n = len(files)
    for i, f in enumerate(files):
        rel = f["path"]
        src_b = os.path.join(bundle, "files", rel)
        src = src_b if os.path.exists(src_b) else os.path.join(game, rel)
        if not os.path.exists(src):
            res["missing"].append(rel); continue
        if os.path.getsize(src) != f["size"] or sha(src) != f["sha256"]:
            res["different"].append({"path": rel, "size": os.path.getsize(src), "want": f["size"]}); continue
        dst = os.path.join(out, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if a.copy or rel.lower() in WRITABLE or src == src_b:
            shutil.copy2(src, dst); res["copied"] += 1
        else:
            try:
                os.link(src, dst); res["linked"] += 1
            except OSError:
                shutil.copy2(src, dst); res["copied"] += 1
        res["placed"] += 1
        res["from_bundle"] += src == src_b
        if (i + 1) % 500 == 0 or i + 1 == n:
            print("[%d/%d] files checked, %d placed" % (i + 1, n, res["placed"]), flush=True)
    for d in man.get("dirs", []):                        # empty folders the game expects
        os.makedirs(os.path.join(out, d), exist_ok=True)
    json.dump(res, open(os.path.join(out, "mktree.json"), "w"), indent=1)
    print("placed %d of %d (%d linked, %d copied, %d from the bundle)" % (res["placed"], n, res["linked"], res["copied"],
                                                                         res["from_bundle"]))
    crit = 0
    for r in res["missing"]:
        c = crit_path(r, a.strict); crit += c
        print("%s MISSING   %s" % ("CRITICAL" if c else "note    ", r))
    for r in res["different"]:
        c = crit_path(r["path"], a.strict); crit += c
        print("%s DIFFERENT %s (size %d, manifest %d)" % ("CRITICAL" if c else "note    ", r["path"], r["size"], r["want"]))
    res["critical"] = crit
    json.dump(res, open(os.path.join(out, "mktree.json"), "w"), indent=1)
    print("critical mismatches: %d" % crit)
    return 0 if not crit else 1


if __name__ == "__main__":
    sys.exit(main())
