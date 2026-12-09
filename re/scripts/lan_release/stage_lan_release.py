#!/usr/bin/env python3
r"""stage_lan_release.py - build the LAN dev-build folder for the mini-server (owner request 2026-10-20: "upload
everything to the server", modelled on TD5RE's td5re-files / td5re_update.ps1).

The folder is a complete, playable SimCity 3000 Unlimited install plus the mods, laid out as a player PC keeps it:
  Apps\                      stock game files (SIMSPR.DLL / GZGraphicD.dll from original\modules: the dev PC's copies
                             are patched on disk, see STOCK_INSTALL.md) + the mod DLLs + sc3mods.dll (the loader) +
                             perf.ini + menu_bg.bmp. SC3U.exe is the STOCK anchor here; the updater patches the local
                             copy on each PC to import sc3mods.dll (2026-10-27, replaces the version.dll proxy).
  Cities\ Buildings\ Scripts\ the game's own folders
  mods\netmod\overlay|tables  the installed netpack packages (sc3netmod serves them; nothing under Apps\ is replaced)
  mods\styles\               the package building styles (<name>.ini + its Icon), read by sc3netmod STYLESETS. Not
                             _defaults.ini (the player's ticks) nor styles made in the Styles window (Source=editor)
  (no launcher file)         the updater creates "SimCity 3000 (mods).lnk" -> Apps\SC3U.exe on each PC
  sc3_update.ps1, update.bat the updater (copies of the files beside this script)
  sc3mods_patch.ps1          adds the sc3mods.dll import to this PC's SC3U.exe; the updater runs it, -Restore undoes it
  sc3mods_patch.sh           the same for Linux / macOS (Wine), run by hand: sh sc3mods_patch.sh [--restore]
  manifest.json              {path, size, sha256, seed, own}: seed files are downloaded only when missing (per-PC
                             prefs); own = our file (mods, loader, scripts, packages, community bundle), which the
                             updater never leaves alone for a third-party mod (agrilan 2026-12-02)

Files are hard-linked from the sources when they share a volume (no extra disk), copied otherwise.
Never stage into a git checkout or the game folders (they are game files; the LAN server is private).

  py -3.12 stage_lan_release.py --game <stock tree with packages installed> --bins <built mods dir>
                                --stock-modules <original\modules> --menu-bg <menu_bg.bmp> --out <folder> [--label X]
"""
import argparse
import datetime
import hashlib
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

GAME_DIRS = ["Apps", "Cities", "Buildings", "Scripts"]
# SC3U.exe is NOT shipped at the root since 2026-10-26 (owner): it is a copy of Apps\SC3U.exe that cannot run there
# (no game DLLs beside it: "missing UV.dll"). The updater makes a "SimCity 3000 (mods)" shortcut to Apps\SC3U.exe instead.
GAME_ROOT_FILES = ["GameuxInstallHelper.dll", "Support.ico", "icon.ico", "EULA.txt", "README.TXT"]
# dev-PC leftovers inside Apps (RE dumps, harness configs, the untouched originals kept beside patched DLLs)
APPS_SKIP = {"sc3u_stkdmp.txt", "sc3portable.ini", "gzgraphicd.dll.shipped", "simspr.dll.shipped",
             "sc3resize.ini"}   # task uiscale: the player's Preferencias choice (per PC); shipped, an update would reset it
APPS_STOCK_FROM_ORIGINAL = ["SIMSPR.DLL", "GZGraphicD.dll"]
# per-PC state the game or a mod writes: shipped once, never overwritten by the updater
SEED = {"apps/sc3.cfg", "apps/sc3net.cfg", "apps/sc3u.ini",
        "apps/sc3u.exe",               # 2026-10-27: SC3U.exe is seeded so the updater never overwrites a locally
                                       # patched exe (sc3_update runs sc3mods_patch.ps1 to add the sc3mods import on
                                       # each PC). The server copy stays the stock anchor; no modified exe is hosted.
        "cities/europolis 1024.sc3"}   # owner 2026-10-23: the 1024 test city, in the stage source's Cities. Seed so a save over it survives updates
OPTIONAL_BINS = ["sc3natworld.bin"]   # NATWORLD colours (natworld_pack.py), copied when present in --bins
MOD_BINS = ["sc3resize.dll", "sc3bigcity.dll", "sc3overscroll.dll", "sc3simrun.dll", "sc3perf.dll",
            "sc3netmod.dll", "sc3undo.dll", "sc3autosave.dll", "sc3landfill.dll", "sc3dataview.dll", "sc3restore.dll",
            "sc3mp.dll",   # lanmp 2026-12-04: multiplayer (sc3mp*.c), in the loader's default list since mpnet
            "sc3mods.dll"]   # sc3mods.dll = the mod loader (sc3mods.c). 2026-10-27: it replaces the version.dll proxy
            # (flagged Program:Win32/Contebrew.A!ml as a system-DLL-named sideloader). It has its own name and no
            # forwarders; SC3U.exe loads it because sc3mods_patch.ps1 adds an import for it to the exe (run per PC by
            # sc3_update). "Stock" = run sc3mods_patch.ps1 -Restore, or set SC3MODS_OFF=1. See verify/importldr/RESULTS.md.
NETMOD_PARTS = ["overlay", "tables"]          # not ledger.json (dev-PC paths) nor packs (sources, reinstall only)


def package_styles(game):
    r"""bricklane 2026-12-07: -> [file names] in <game>\mods\styles to ship: each <name>.ini that is not per-PC state
    (_defaults.ini and any file starting with _) and not made in the Styles window (Source=editor, the player's own),
    plus the Icon= file it names when that file is there. Same keys as sc3netmod_stylesets.c ss_load_one."""
    d = os.path.join(game, "mods", "styles")
    if not os.path.isdir(d):
        return []
    out = []
    for f in sorted(os.listdir(d), key=str.lower):
        if not f.lower().endswith(".ini") or f.startswith("_") or not os.path.isfile(os.path.join(d, f)):
            continue
        keys = {}
        with open(os.path.join(d, f), encoding="utf-8-sig", errors="replace") as fh:
            for ln in fh:
                k, eq, v = ln.partition("=")
                if eq and not ln.lstrip().startswith(";"):
                    keys.setdefault(k.strip().lower(), v.strip())
        if keys.get("source", "").lower() == "editor":
            continue
        out.append(f)
        icon = keys.get("icon", "")
        if icon and os.path.basename(icon) == icon and os.path.isfile(os.path.join(d, icon)) and icon not in out:
            out.append(icon)
    return out


def place(src, dst, copy=False):
    """hard link when possible; copy=True for files a game run writes (prefs) and for original/modules (anchored refs)"""
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst):
        os.remove(dst)
    if copy:
        shutil.copy2(src, dst)
        return
    try:
        os.link(src, dst)
    except OSError:
        shutil.copy2(src, dst)


def sha256(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", required=True)
    ap.add_argument("--bins", required=True)
    ap.add_argument("--stock-modules", required=True)
    ap.add_argument("--menu-bg", required=True)
    ap.add_argument("--perf-ini", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--label", default="")
    ap.add_argument("--community", default="", help="a community_bundle.py folder: installed into the staged tree "
                    "with re/scripts/community_patch.ps1 (2026-11-06)")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    if os.path.exists(os.path.join(out, ".git")) or os.path.exists(os.path.join(out, "Apps", "SC3U.exe")) and \
            not os.path.exists(os.path.join(out, "manifest.json")):
        sys.exit("refusing: %s looks like a checkout or a live game folder, not a staging folder" % out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)

    for d in GAME_DIRS:
        base = os.path.join(a.game, d)
        for r, _ds, fs in os.walk(base):
            for f in fs:
                rel = os.path.relpath(os.path.join(r, f), a.game)
                if d == "Apps" and os.path.dirname(rel) == "Apps" and f.lower() in APPS_SKIP:
                    continue
                place(os.path.join(r, f), os.path.join(out, rel), copy=rel.replace("\\", "/").lower() in SEED)
    for f in GAME_ROOT_FILES:
        place(os.path.join(a.game, f), os.path.join(out, f))
    for f in APPS_STOCK_FROM_ORIGINAL:
        place(os.path.join(a.stock_modules, f), os.path.join(out, "Apps", f), copy=True)
    own = set()   # agrilan 2026-12-02: manifest "own" = shipped by us; the updater never keeps a player's copy of these

    def mark_own(dst):
        own.add(os.path.relpath(dst, out).replace("\\", "/").lower())

    for f in MOD_BINS:
        place(os.path.join(a.bins, f), os.path.join(out, "Apps", f))
        mark_own(os.path.join(out, "Apps", f))
    for f in OPTIONAL_BINS:   # 2026-11-06: data files the mods read beside their DLL
        if os.path.exists(os.path.join(a.bins, f)):
            place(os.path.join(a.bins, f), os.path.join(out, "Apps", f), copy=True)
            mark_own(os.path.join(out, "Apps", f))
    # modlang 2026-11-02: the mods' string tables, Apps\sc3lang\<code>.txt (read by sc3mods.dll), from the repo
    lang = os.path.normpath(os.path.join(HERE, "..", "..", "harness", "lang"))
    for f in sorted(os.listdir(lang)) if os.path.isdir(lang) else []:
        if f.lower().endswith(".txt"):
            place(os.path.join(lang, f), os.path.join(out, "Apps", "sc3lang", f), copy=True)
            mark_own(os.path.join(out, "Apps", "sc3lang", f))
    # menubtn 2026-12-06: the main-menu button sheets (our own art, re/tools/menubtn_render.py), Apps/menubtn_*.bmp
    art = os.path.normpath(os.path.join(HERE, "..", "..", "harness", "art"))
    for f in sorted(os.listdir(art)) if os.path.isdir(art) else []:
        if f.lower().startswith("menubtn_") and f.lower().endswith(".bmp"):
            place(os.path.join(art, f), os.path.join(out, "Apps", f), copy=True)
            mark_own(os.path.join(out, "Apps", f))
    # bridgeprice 2026-12-09: the bridge price factors sc3netmod BRIDGEPRICE reads (re/tools/netmod/bridgeprice_measure.py),
    # mods\netmod\bridgeprice.ini. Our own data, from the repo (no game art)
    bpr = os.path.normpath(os.path.join(HERE, "..", "..", "harness", "data", "bridgeprice.ini"))
    if os.path.isfile(bpr):
        place(bpr, os.path.join(out, "mods", "netmod", "bridgeprice.ini"), copy=True)
        mark_own(os.path.join(out, "mods", "netmod", "bridgeprice.ini"))
    place(a.menu_bg, os.path.join(out, "Apps", "menu_bg.bmp"))
    place(a.perf_ini, os.path.join(out, "Apps", "perf.ini"))
    mark_own(os.path.join(out, "Apps", "menu_bg.bmp"))
    mark_own(os.path.join(out, "Apps", "perf.ini"))
    for part in NETMOD_PARTS:
        base = os.path.join(a.game, "mods", "netmod", part)
        for r, _ds, fs in os.walk(base):
            for f in fs:
                rel = os.path.relpath(os.path.join(r, f), a.game)
                place(os.path.join(r, f), os.path.join(out, rel))
                mark_own(os.path.join(out, rel))
    # bricklane 2026-12-07: the package building styles (Brick Lane), mods\styles\<name>.ini + icon. sc3_update -Prune
    # only removes under mods\netmod, so a player's own styles and _defaults.ini there are never touched.
    for f in package_styles(a.game):
        place(os.path.join(a.game, "mods", "styles", f), os.path.join(out, "mods", "styles", f))
        mark_own(os.path.join(out, "mods", "styles", f))
    # overlaymerge 2026-11-21: the stock hashes sc3netmod OVMERGE merges other mods' edits with (netpack install writes
    # it beside overlay\). A source tree from before then has none: build it here from the source's stock Apps.
    ob = os.path.join(a.game, "mods", "netmod", "overlay_base.txt")
    if not os.path.isfile(ob) and os.path.isdir(os.path.join(a.game, "mods", "netmod", "overlay")):
        sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "tools", "netmod")))
        import overlay_base
        print(overlay_base.write_auto(a.game))
    if os.path.isfile(ob):
        place(ob, os.path.join(out, "mods", "netmod", "overlay_base.txt"))
        mark_own(os.path.join(out, "mods", "netmod", "overlay_base.txt"))
    for f in ("sc3_update.ps1", "update.bat"):
        shutil.copy2(os.path.join(HERE, f), os.path.join(out, f))
        mark_own(os.path.join(out, f))
    # sc3mods_patch.ps1 (one level up, re/scripts) adds the sc3mods.dll import to this PC's SC3U.exe. sc3_update runs
    # it after downloading; it also ships so a player can -Restore to stock by hand.
    shutil.copy2(os.path.join(HERE, "..", "sc3mods_patch.ps1"), os.path.join(out, "sc3mods_patch.ps1"))
    mark_own(os.path.join(out, "sc3mods_patch.ps1"))
    # 2026-11-14 lxpatch: the same patch for Linux / macOS (Wine, Lutris, CrossOver), POSIX sh. LF line endings are
    # required, so it is copied as bytes with CRLF turned back into LF if a checkout changed them.
    with open(os.path.join(HERE, "..", "sc3mods_patch.sh"), "rb") as _f:
        _sh = _f.read().replace(bytes([13, 10]), bytes([10]))
    with open(os.path.join(out, "sc3mods_patch.sh"), "wb") as _f:
        _f.write(_sh)
    mark_own(os.path.join(out, "sc3mods_patch.sh"))
    # 2026-11-10d: the Building Architect converter (re/scripts/bat_growables.ps1, verify/batconvert). It runs on the
    # player's PC against their own Apps\BARender\BAT.DAT, so it ships unrun: the staged overlay holds no converted
    # buildings.
    os.makedirs(os.path.join(out, "tools"), exist_ok=True)
    shutil.copy2(os.path.join(HERE, "..", "bat_growables.ps1"), os.path.join(out, "tools", "bat_growables.ps1"))
    mark_own(os.path.join(out, "tools", "bat_growables.ps1"))
    if a.community:
        # 2026-11-06: the community mods (Apache Flyover, Civic Deals, Extra Cheats) installed into the served tree the
        # way a player installs them, then their backups dropped (a LAN client gets a fresh tree from the manifest).
        cdir = os.path.join(out, "community")

        def snapshot():   # rel -> (size, mtime_ns): what community_patch.ps1 adds or rewrites counts as ours
            snap = {}
            for rr, _ds, fs in os.walk(out):
                for f in fs:
                    st = os.stat(os.path.join(rr, f))
                    snap[os.path.relpath(os.path.join(rr, f), out).replace("\\", "/").lower()] = (st.st_size, st.st_mtime_ns)
            return snap
        before = snapshot()
        shutil.copytree(a.community, cdir)
        shutil.copy2(os.path.join(HERE, "..", "community_patch.ps1"), os.path.join(cdir, "community_patch.ps1"))
        r = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                            os.path.join(cdir, "community_patch.ps1"), "-Game", out], capture_output=True, text=True)
        print(r.stdout.strip())
        if r.returncode:
            sys.exit("community_patch.ps1 failed: " + r.stderr.strip())
        for rr, _ds, fs in os.walk(out):
            for f in fs:
                if f.endswith(".community-orig"):
                    os.remove(os.path.join(rr, f))
        own.update(k for k, v in snapshot().items() if before.get(k) != v or k.startswith("community/"))
    # No launcher file since 2026-10-26: the mods load on a normal start once SC3U.exe is patched, and sc3_update.ps1
    # creates a "SimCity 3000 (mods)" shortcut to this PC's Apps\SC3U.exe (a .lnk holds absolute paths, so it cannot ship).

    files = []
    for r, _ds, fs in os.walk(out):
        for f in fs:
            p = os.path.join(r, f)
            rel = os.path.relpath(p, out).replace("\\", "/")
            if rel == "manifest.json":
                continue
            files.append({"path": rel, "size": os.path.getsize(p), "sha256": sha256(p),
                          "seed": rel.lower() in SEED, "own": rel.lower() in own})
    files.sort(key=lambda e: e["path"].lower())
    man = {"generated": datetime.datetime.now().astimezone().isoformat(timespec="seconds"), "label": a.label,
           "count": len(files), "bytes": sum(e["size"] for e in files), "files": files}
    with open(os.path.join(out, "manifest.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump(man, fh, indent=1)
    print("staged %s: %d files, %.1f MB (%d seed, %d own)" % (out, len(files), man["bytes"] / 1e6,
                                                          sum(e["seed"] for e in files), sum(e["own"] for e in files)))


if __name__ == "__main__":
    main()
