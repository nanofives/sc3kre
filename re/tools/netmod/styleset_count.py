r"""styleset_count.py - round 2026-12-06 stylesets: which style (stock or added) the buildings of a save have, per zone.

  py -3.12 styleset_count.py <save.sc3> [--game <tree>]                 counts + the stylepick record (v2 boxes)
  py -3.12 styleset_count.py <before.sc3> <after.sc3> [--game <tree>]   the same for the buildings of <after> that are
                                                                         not on that cell with that key in <before>

Style of an occupant key {0x207EDC0E, 0x57E, id}, as sc3netmod_stylepick.c / sc3netmod_stylesets.c sort them:
  an id listed in <game>\mods\styles\<name>.ini         that added style (first by file name when listed twice)
  400000..465535 / 1500000..1565535 / 2600000..2665535 European / Asian / North American copy (style_mix)
  else below 12000                                       base (draws in the city's own building set)
  else                                                   an added building in no style
Zone from the LandUse of the first BUILDFAM family that lists the id (R 3100..4700, C 5100..6700, I 8100..9300).
The stylepick record {0x0525A6B9, 0x4525A6E2, 0x5354594C}: magic, set, mode, then (stylesets) "SSE2", stock boxes,
count, the added styles' keys.
"""
import argparse
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import occupant_layer  # noqa: E402

MODES = {0: "picked style only", 1: "all three", 2: "NA+EU", 3: "NA+Asia", 4: "EU+Asia", 5: "boxes"}
SETS = {0: "North American", 0xE523F3FB: "European", 0x6523F3D5: "Asian"}
STOCK_KEYS = {0x53534E41: "NA", 0x53534555: "EU", 0x53534153: "Asia"}
ZONES = ("R", "C", "I", "other")


def fnv(name):
    h = 0x811C9DC5
    for c in name.lower().encode("cp1252"):
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


def load_styles(game):
    """-> [(file, name, key, {id: zone section})] in file-name order (sc3netmod's bit order)."""
    d = os.path.join(game, "mods", "styles")
    out = []
    if not os.path.isdir(d):
        return out
    for f in sorted((x for x in os.listdir(d) if x.lower().endswith(".ini") and not x.startswith("_")), key=str.lower):
        text = open(os.path.join(d, f), "rb").read().decode("utf-8-sig", "replace")
        sec, name, key, ids = "", os.path.splitext(f)[0], None, {}
        for line in text.splitlines():
            line = line.strip()
            if not line or line[0] in ";#":
                continue
            if line.startswith("["):
                sec = line.strip("[]").lower()
                continue
            if "=" not in line:
                continue
            k, v = (s.strip() for s in line.split("=", 1))
            if sec == "style" and k.lower() == "name":
                name = v
            elif sec == "style" and k.lower() == "id":
                key = int(v, 0)
            elif sec in ("residential", "commercial", "industrial", "other"):
                for a, b in re.findall(r"(\d+)\s*(?:-\s*(\d+))?", v):
                    for i in range(int(a), int(b or a) + 1):
                        ids.setdefault(i, sec)
        out.append((f, name, key if key else fnv(f), ids))
    return out


CLASS_OF = {}


def zones_of(game):
    zone = {}
    for rel in (("mods", "netmod", "overlay", "Apps", "Res", "BUILDFAM.IXF"), ("Apps", "Res", "BUILDFAM.IXF")):
        p = os.path.join(game, *rel)
        if not os.path.exists(p):
            continue
        raw = open(p, "rb").read()
        for m in re.finditer(rb"LandUse:\s*(\d+)(.*?)(?=LandUse:|\Z)", raw, re.S):
            lu = int(m.group(1))
            z = "R" if 3100 <= lu <= 4700 else "C" if 5100 <= lu <= 6700 else "I" if 8100 <= lu <= 9300 else "other"
            for k in re.finditer(rb"Key:\s*1406,545184782,(\d+),", m.group(2)):
                zone.setdefault(int(k.group(1)), z)
                CLASS_OF.setdefault(int(k.group(1)), lu)
        break
    return zone


def record(raw, inst):
    pat = struct.pack("<II", 0x4525A6E2, inst)
    o = raw.find(pat)
    while o >= 0 and struct.unpack_from("<I", raw, o + 8)[0] != 0x0525A6B9:
        o = raw.find(pat, o + 1)
    if o < 0:
        return None
    off, size = struct.unpack_from("<II", raw, o + 12)
    return struct.unpack_from("<%dI" % (size // 4), raw, off)


def style_of(i, styles):
    for f, name, key, ids in styles:
        if i in ids:
            return name
    if 2600000 <= i < 2665536:
        return "NA copy"
    if 1500000 <= i < 1565536:
        return "Asian"
    if 400000 <= i < 465536:
        return "European"
    if i < 12000 or 36100 <= i <= 36121:      # BAT Slots draw a stock building until used (sc3netmod SS_STOCKISH)
        return "base"
    return "added, no style"


def buildings(p):
    c, s0, s1, cnt, ver, recs = occupant_layer.parse(p)
    return [r for r in recs if r["key"][0] == 0x207EDC0E and r["key"][1] == 0x57E]


def table(b, styles, zone):
    c = collections.Counter()
    for r in b:
        i = r["key"][2]
        c[(style_of(i, styles), zone.get(i, "other"))] += 1
    names = sorted({s for s, z in c})
    lines = []
    for s in names:
        row = [c[(s, z)] for z in ZONES]
        lines.append("    %-22s %6d   R %5d  C %5d  I %5d  other %4d" % (s, sum(row), *row))
    return "\n".join(lines)


def exemplars(game):
    """-> ({id: lot class prop 0x65}, {filler ids: prop 0xCA & 0x100}) over Apps and the netmod overlay Occupant files"""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    import batgrow as BG
    cls, fill = {}, set()
    for d in (os.path.join(game, "mods", "netmod", "overlay", "Apps", "Res", "Occupant"), os.path.join(game, "Apps", "Res", "Occupant")):
        if not os.path.isdir(d):
            continue
        for n in sorted(os.listdir(d), key=str.lower):
            if not n.lower().endswith(".ixf"):
                continue
            try:
                idx, order = BG.records(open(os.path.join(d, n), "rb").read())
            except Exception:       # noqa: BLE001
                continue
            for g, i, t in order:
                if t != 0x207EDC0E or g != 0x57E or i in cls:
                    continue
                p = idx[(g, i, t)]
                try:
                    lu, f = BG.tkb1_get(p, 0x65), BG.tkb1_get(p, 0xCA)
                except Exception:   # noqa: BLE001
                    continue
                cls[i] = lu[0] if lu else 0
                if f and f[0] & 0x100:
                    fill.add(i)
    return cls, fill


def by_class(b, styles, game):
    cls, fill = exemplars(game)
    c = collections.Counter()
    for r in b:
        i = r["key"][2]
        s = style_of(i, styles)
        if s == "base" and i in fill:
            s = "base filler"
        c[(cls.get(i, CLASS_OF.get(i, 0)), s)] += 1
    out = []
    for lu in sorted({k[0] for k in c}):
        row = ", ".join("%s %d" % (s, n) for (l, s), n in sorted(c.items()) if l == lu)
        out.append("    class %5d: %s" % (lu, row))
    return "\n".join(out)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("saves", nargs="+")
    ap.add_argument("--game")
    ap.add_argument("--by-class", action="store_true", help="new buildings per lot class, base split into buildings / fillers")
    a = ap.parse_args(argv)
    after = a.saves[-1]
    game = a.game or os.path.join(os.path.dirname(os.path.abspath(after)), "..")
    styles = load_styles(game)
    zone = zones_of(game)
    raw = open(after, "rb").read()
    sp = record(raw, 0x5354594C)
    print(os.path.basename(after))
    if not sp:
        print("  stylepick record: none")
    else:
        print("  stylepick record: style %08x (%s), mode %d (%s)" % (sp[1], SETS.get(sp[1], "?"), sp[2], MODES.get(sp[2], "?")))
        if len(sp) >= 6 and sp[3] == 0x32455353:
            keys = sp[6:6 + sp[5]]
            byk = {k: n for f, n, k, ids in styles}
            stock = [n for b, n in ((1, "NA"), (2, "EU"), (4, "Asia")) if sp[4] & b]
            print("  boxes: stock %s; added %s" % ("+".join(stock) or "(none)",
                  ", ".join("%08x (%s)" % (k, byk.get(k, "NOT INSTALLED")) for k in keys) or "(none)"))
        else:
            print("  boxes: no v2 block (a save from before stylesets)")
    b = buildings(after)
    if len(a.saves) == 1:
        print("  buildings %d:\n%s" % (len(b), table(b, styles, zone)))
        return 0
    before = {(r["a"], r["b"]): r["key"][2] for r in buildings(a.saves[0])}
    new = [r for r in b if before.get((r["a"], r["b"])) != r["key"][2]]
    print("  buildings %d, new or rebuilt since %s: %d\n%s" % (len(b), os.path.basename(a.saves[0]), len(new),
                                                            table(new, styles, zone)))
    if a.by_class:
        print(by_class(new, styles, game))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
