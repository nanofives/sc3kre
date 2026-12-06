#!/usr/bin/env python3
r"""stylepack.py - stylesets (round 2026-12-06): write an added building style for sc3netmod (mods\styles\<name>.ini).

A style groups buildings that are already installed (bldimport, bat_growables, netpack growables, stock ids); it does
not install art. The game side reads every <game>\mods\styles\*.ini at start (sc3netmod_stylesets.c, format below).

  py -3.12 re/tools/styles/stylepack.py from-bldimport <folder> --game <tree> [--style "Brick Lane"] [--meta style.json]
        every models.json entry whose "style" is that style (default: every style named in the folder, one ini each),
        ids from <folder>\sc3build\ids.json (bldimport build must have run), zone from the entry's class / kind
  py -3.12 re/tools/styles/stylepack.py ids --game <tree> --name "My style" --res 38000-38003 --com 38006 [--civic ..]
        a style from id lists
  py -3.12 re/tools/styles/stylepack.py list --game <tree>         the installed styles and what each lists
  py -3.12 re/tools/styles/stylepack.py remove --game <tree> --name "My style"

--meta: a JSON file {"name": {"*": "Brick Lane", "es": "Calle de ladrillo", ...}, "author": "...", "description":
"..." or {"*": "...", "es": "..."}, "icon": "<png/bmp>", "default": 1, "id": "0x..."} merged into the [Style] section. An icon is converted to a
32x32 24-bit BMP next to the ini (the Styles window draws it). With no icon given, from-bldimport takes the zoom-3 front
frame of the style's first model.

Style ini (UTF-8):
  [Style]  Name=  Name.<es|en|de|fr|it|nl|sv>=  Icon=<bmp next to the ini>  Default=1|0  Id=0x<hex>  Author=  Description=  Description.<lang>=
           Source=<tool> (who wrote it: "stylepack" = a package style, "editor" = made in the game's Styles window;
           the editor never overwrites a package style and this tool never overwrites an editor one)
  [Residential] [Commercial] [Industrial] [Other] [Civic] [Rewards]   Ids=<list: 38000-38003, 38006>
"""
import argparse
import json
import os
import re
import sys

LANGS = ("es", "en", "de", "fr", "it", "nl", "sv")
ZONE_OF_KIND = {"airport": "Other", "seaport": "Other", "civic": "Civic", "reward": "Rewards", "landmark": "Other"}


def zone_of_class(c):
    c = int(c)
    if 3100 <= c <= 4700:
        return "Residential"
    if 5100 <= c <= 6700:
        return "Commercial"
    if 8100 <= c <= 9300:
        return "Industrial"
    return "Other"


def slug(name):
    s = re.sub(r"[^A-Za-z0-9]+", "_", name).strip("_").lower()
    return s or "style"


def fnv(name):
    h = 0x811C9DC5
    for c in name.lower().encode("cp1252", "replace"):
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


def ranges(ids):
    ids = sorted(set(ids))
    out, i = [], 0
    while i < len(ids):
        j = i
        while j + 1 < len(ids) and ids[j + 1] == ids[j] + 1:
            j += 1
        out.append(str(ids[i]) if i == j else "%d-%d" % (ids[i], ids[j]))
        i = j + 1
    return ", ".join(out)


def parse_ids(text):
    out = []
    for a, b in re.findall(r"(\d+)\s*(?:-\s*(\d+))?", text or ""):
        out += range(int(a), int(b or a) + 1)
    return out


def styles_dir(game):
    return os.path.join(game, "mods", "styles")


def read_ini(path):
    sec, d = None, {}
    for line in open(path, "rb").read().decode("utf-8-sig", "replace").splitlines():
        line = line.strip()
        if not line or line[0] in ";#":
            continue
        if line.startswith("["):
            sec = line.strip("[]")
            d.setdefault(sec, {})
            continue
        if "=" in line and sec:
            k, v = (s.strip() for s in line.split("=", 1))
            d[sec][k] = v
    return d


def make_icon(src, dst):
    from PIL import Image
    im = Image.open(src).convert("RGBA")
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    side = max(im.size)
    sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    sq.paste(im, ((side - im.width) // 2, (side - im.height) // 2))
    sq = sq.resize((32, 32), Image.LANCZOS)
    bg = Image.new("RGB", (32, 32), (0xD8, 0xE0, 0xF8))     # the game's light dialog blue
    bg.paste(sq, (0, 0), sq)
    bg.save(dst, format="BMP")


def write_style(game, name, zones, meta, source="stylepack", icon_src=None, force=False):
    d = styles_dir(game)
    os.makedirs(d, exist_ok=True)
    base = slug(meta.get("file") or name)
    path = os.path.join(d, base + ".ini")
    if os.path.exists(path) and not force:
        old = read_ini(path).get("Style", {})
        if old.get("Source", "stylepack") == "editor":
            raise SystemExit("%s was made in the game's Styles window (Source=editor): not overwritten (--force to replace)" % path)
    names = meta.get("name") or {}
    if isinstance(names, str):
        names = {"*": names}
    lines = ["; building style for sc3netmod (stylesets 2026-12-06), written by re/tools/styles/stylepack.py",
             "[Style]", "Name=%s" % names.get("*", name)]
    for lg in LANGS:
        if names.get(lg):
            lines.append("Name.%s=%s" % (lg, names[lg]))
    icon = meta.get("icon") or icon_src
    if icon and os.path.exists(icon):
        make_icon(icon, os.path.join(d, base + ".bmp"))
        lines.append("Icon=%s.bmp" % base)
    lines.append("Default=%d" % int(meta.get("default", 1)))
    key = int(str(meta["id"]), 0) if meta.get("id") else fnv(base + ".ini")
    lines.append("Id=0x%08X" % key)
    if meta.get("author"):
        lines.append("Author=%s" % meta["author"].replace("\n", " "))
    desc = meta.get("description") or {}
    if isinstance(desc, str):
        desc = {"*": desc}
    if desc.get("*"):
        lines.append("Description=%s" % desc["*"].replace("\n", " "))
    for lg in LANGS:                                   # Description.<lang>, as Name.<lang>
        if desc.get(lg):
            lines.append("Description.%s=%s" % (lg, desc[lg].replace("\n", " ")))
    lines.append("Source=%s" % source)
    n = 0
    for z in ("Residential", "Commercial", "Industrial", "Other", "Civic", "Rewards"):
        ids = zones.get(z) or []
        if ids:
            lines += ["", "[%s]" % z, "Ids=%s" % ranges(ids)]
            n += len(set(ids))
    with open(path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote %s: %d building(s), key %08X" % (path, n, key))
    return path


def cmd_from_bldimport(a):
    folder = a.folder
    models = json.load(open(os.path.join(folder, "models.json"), encoding="utf-8"))["models"]
    ids_path = os.path.join(folder, "sc3build", "ids.json")
    if not os.path.exists(ids_path):
        raise SystemExit("%s missing: run bldimport build first" % ids_path)
    ids = json.load(open(ids_path, encoding="utf-8"))
    meta = json.load(open(a.meta, encoding="utf-8")) if a.meta else {}
    want = a.style
    groups = {}
    for m in models:
        st = m.get("style") or "any"
        if st == "any" or not m.get("enabled", True) or (want and st != want):
            continue
        if m["file"] not in ids:
            print("skip %s: no id in ids.json (not built)" % m["file"])
            continue
        z = ZONE_OF_KIND.get(m.get("kind", "growable")) or zone_of_class(m.get("class", 0))
        g = groups.setdefault(st, {"zones": {}, "first": None})
        g["zones"].setdefault(z, []).append(ids[m["file"]])
        if g["first"] is None:
            g["first"] = os.path.join(folder, "sc3build", os.path.splitext(m["file"])[0], "z3_r0.png")
    if not groups:
        raise SystemExit("no models.json entry names a style%s" % (" %r" % want if want else ""))
    for st, g in groups.items():
        write_style(a.game, st, g["zones"], meta if (want or len(groups) == 1) else {}, icon_src=g["first"], force=a.force)


def cmd_ids(a):
    zones = {"Residential": parse_ids(a.res), "Commercial": parse_ids(a.com), "Industrial": parse_ids(a.ind),
             "Other": parse_ids(a.other), "Civic": parse_ids(a.civic), "Rewards": parse_ids(a.rewards)}
    meta = json.load(open(a.meta, encoding="utf-8")) if a.meta else {}
    write_style(a.game, a.name, zones, meta, force=a.force)


def cmd_list(a):
    d = styles_dir(a.game)
    if not os.path.isdir(d):
        print("no styles (%s missing)" % d)
        return
    for f in sorted(os.listdir(d), key=str.lower):
        if not f.lower().endswith(".ini") or f.startswith("_"):
            continue
        ini = read_ini(os.path.join(d, f))
        s = ini.get("Style", {})
        counts = ", ".join("%s %d" % (z, len(parse_ids(ini[z].get("Ids")))) for z in ini if z != "Style")
        print("%-28s %-24s %s  %s  [%s]" % (f, s.get("Name", "?"), s.get("Id", "(file name)"), s.get("Source", "?"), counts))


def cmd_remove(a):
    p = os.path.join(styles_dir(a.game), slug(a.name) + ".ini")
    if not os.path.exists(p):
        raise SystemExit("%s not found" % p)
    os.remove(p)
    bmp = os.path.splitext(p)[0] + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    print("removed %s" % p)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("from-bldimport")
    p.add_argument("folder")
    p.add_argument("--game", required=True)
    p.add_argument("--style")
    p.add_argument("--meta")
    p.add_argument("--force", action="store_true")
    p = sub.add_parser("ids")
    p.add_argument("--game", required=True)
    p.add_argument("--name", required=True)
    for k in ("res", "com", "ind", "other", "civic", "rewards"):
        p.add_argument("--" + k, default="")
    p.add_argument("--meta")
    p.add_argument("--force", action="store_true")
    p = sub.add_parser("list")
    p.add_argument("--game", required=True)
    p = sub.add_parser("remove")
    p.add_argument("--game", required=True)
    p.add_argument("--name", required=True)
    a = ap.parse_args(argv)
    {"from-bldimport": cmd_from_bldimport, "ids": cmd_ids, "list": cmd_list, "remove": cmd_remove}[a.cmd](a)


if __name__ == "__main__":
    main(sys.argv[1:])
