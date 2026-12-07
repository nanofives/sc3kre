#!/usr/bin/env python3
r"""zip_sync.py - build the next release zip's folder from the previous zip and a LAN stage (bricklane 2026-12-07).

Until 12-06b each release zip was made by hand: the previous zip's folder copied, then the stage's changed and new
files copied over it (verify/mods_release_1206b/RESULTS.md section 7, work/mkzip_1206b.py). This script is that step,
so a new kind of file in the stage (mods\styles, 2026-12-07) reaches the zip without a hand-made list.

  sync  --prev-zip <old.zip> --stage <stage folder> --dir <new zip folder> [--game <stage source>]
        The old zip's entries are extracted into --dir, then from the stage's manifest.json:
          changed  an entry whose stage copy differs is replaced (KEEP_ZIP entries are left as the zip has them).
                   FROM_SOURCE entries (the overlay SYS.PAK, which community_patch.ps1 edits in the staged tree) are
                   compared with and copied from --game, the stage source, so the zip keeps the uninstalled bundle;
                   without --game they stay as the old zip has them
          added    an "own" stage file not in the zip, under mods/ or directly in Apps/ (the mod DLLs, sheets, data),
                   or in Apps/sc3lang/ or Apps/sc3mods.d/. Not a file the community bundle copies into the game
                   (there is a community/<same path> in the stage: the zip ships the bundle, not its install)
          removed  an entry under mods/ that the stage no longer has (a package that was taken out)
        Prints each list. README.txt is the release maker's: edit it in --dir after sync.
  pack  --prev-zip <old.zip> --dir <new zip folder> --zip <new.zip>
        Writes the zip in the old zip's entry order; a new entry goes right after the last old entry of its folder
        (else after the last entry of the nearest parent folder, else at the end). testzip, size and SHA-256 printed.
"""
import argparse
import hashlib
import json
import os
import posixpath
import shutil
import sys
import zipfile

KEEP_ZIP = {"readme.txt", "player_guide.md"}       # zip-only texts, written by the release maker
ADD_DIRS = ("apps/sc3lang/", "apps/sc3mods.d/")
FROM_SOURCE = {"mods/netmod/overlay/apps/sys/sys.pak"}   # edited in the stage by community_patch.ps1 (release 11-10d on)


def sha256(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def addable(path, stage_paths):
    lo = path.lower()
    if "community/" + lo in stage_paths:
        return False
    if lo.startswith("mods/"):
        return True
    if lo.startswith("apps/") and "/" not in lo[5:]:
        return True
    return lo.startswith(ADD_DIRS)


def cmd_sync(a):
    out = os.path.abspath(a.dir)
    if os.path.exists(out) and os.listdir(out):
        sys.exit("refusing: %s is not empty" % out)
    os.makedirs(out, exist_ok=True)
    with zipfile.ZipFile(a.prev_zip) as z:
        names = [n for n in z.namelist() if not n.endswith("/")]
        z.extractall(out, names)
    man = json.load(open(os.path.join(a.stage, "manifest.json"), encoding="utf-8"))
    files = {f["path"]: f for f in man["files"]}
    lower = {p.lower() for p in files}
    zl = {n.lower(): n for n in names}
    changed, added, removed = [], [], []
    for n in names:
        f = files.get(n)
        if n.lower() in FROM_SOURCE:
            src = os.path.join(a.game, n) if a.game else None
            if src and os.path.isfile(src) and sha256(src) != sha256(os.path.join(out, n)):
                shutil.copy2(src, os.path.join(out, n))
                changed.append(n + "  (from --game)")
            elif not a.game:
                print("note: %s left as the old zip has it (no --game)" % n)
            continue
        if n.lower() in KEEP_ZIP or f is None:
            continue
        if sha256(os.path.join(out, n)) != f["sha256"]:
            shutil.copy2(os.path.join(a.stage, n), os.path.join(out, n))
            changed.append(n)
    for p, f in sorted(files.items(), key=lambda kv: kv[0].lower()):
        if f.get("own") and p.lower() not in zl and addable(p, lower):
            os.makedirs(os.path.dirname(os.path.join(out, p)), exist_ok=True)
            shutil.copy2(os.path.join(a.stage, p), os.path.join(out, p))
            added.append(p)
    for n in names:
        if n.lower().startswith("mods/") and n not in files:
            os.remove(os.path.join(out, n))
            removed.append(n)
    for label, lst in (("changed", changed), ("added", added), ("removed", removed)):
        print("%s %d" % (label, len(lst)))
        for n in lst:
            print("  " + n)
    return 0


def cmd_pack(a):
    with zipfile.ZipFile(a.prev_zip) as z:
        order = [n for n in z.namelist() if not n.endswith("/")]
    have = []
    for r, _d, fs in os.walk(a.dir):
        for f in fs:
            have.append(os.path.relpath(os.path.join(r, f), a.dir).replace(os.sep, "/"))
    hs = set(have)
    order = [n for n in order if n in hs]
    for n in sorted(hs - set(order), key=str.lower):
        d, idx = posixpath.dirname(n), []
        while True:
            idx = [i for i, o in enumerate(order) if posixpath.dirname(o) == d or (d and o.startswith(d + "/"))]
            if idx or not d:
                break
            d = posixpath.dirname(d)
        order.insert(max(idx) + 1 if idx else len(order), n)
    with zipfile.ZipFile(a.zip, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for n in order:
            z.write(os.path.join(a.dir, n), n)
    with zipfile.ZipFile(a.zip) as z:
        print("entries %d testzip %s" % (len(z.namelist()), z.testzip()))
    print("size %d sha256 %s" % (os.path.getsize(a.zip), sha256(a.zip).upper()))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    s = sp.add_parser("sync")
    s.add_argument("--prev-zip", required=True)
    s.add_argument("--stage", required=True)
    s.add_argument("--dir", required=True)
    s.add_argument("--game", default="", help="the stage source (stage_lan_release.py --game), for FROM_SOURCE files")
    p = sp.add_parser("pack")
    p.add_argument("--prev-zip", required=True)
    p.add_argument("--dir", required=True)
    p.add_argument("--zip", required=True)
    a = ap.parse_args()
    return cmd_sync(a) if a.cmd == "sync" else cmd_pack(a)


if __name__ == "__main__":
    sys.exit(main())
