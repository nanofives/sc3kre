#!/usr/bin/env python3
r"""occart.py - frames of ANY stock occupant (buildings, landmarks, civic, parks, props), not only network pieces.

netart.stock_frames reads network pieces (exemplar type 0xE223741F). A building / landmark exemplar is
{0x207EDC0E, group, id} in Apps\Res\Occupant\*.IXF (BUILDING_ART.md 1); its prop 0x67 = {0x6301 or 0x6300, 0x6400, n}
names a `BIN\r` frame table in Sprites\CSATTRIB*.IXF (SPRITE_MODDING.md, "Finding WHICH records"), whose frames name
(group, instance) pixel / anchor records in any Sprites\*.DAT. Same frame rule as networks: frame k = zoom k // 4,
slot k % 4, frames 16..19 re-use zoom 3 with scale byte 2 (BUILDING_ART.md 2).

    py -3.12 occart.py info <id>                        # exemplar name, footprint, frame table
    py -3.12 occart.py sheet <out.png> <id,id,...> [--zoom 3] [--scale 1]    # 4 slots per id, labelled
Game art never goes in the public repo: write outputs under a gitignored path.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(HERE, "..", ".."))
from PIL import Image, ImageDraw  # noqa: E402

BLD_TYPE = 0x207EDC0E
CS_GROUP = 0x6400

_DB = {}


def _db(root=None):
    import ixf_parse
    import sprite_patch as SP
    from netmod import paths as P
    g = P.Game(root)
    if g.root in _DB:
        return _DB[g.root]
    occ = {}                  # id -> props (first file wins, sorted)
    for f in sorted(os.listdir(g.occupant), key=str.lower):
        if not f.lower().endswith(".ixf"):
            continue
        recs, d = ixf_parse.parse(os.path.join(g.occupant, f))
        for r in recs:
            if r["type"] != BLD_TYPE:
                continue
            b = d[r["offset"]:r["offset"] + r["size"]]
            try:
                props = SP.parse_tkb1(b)
            except Exception:  # noqa: BLE001 - a record that does not parse is skipped, as sprite_patch does
                continue
            occ.setdefault(r["instance"], dict(props, _file=f, _group=r["group"]))
    cs, pix = {}, {}
    for f in sorted(os.listdir(g.sprites), key=str.lower):
        fl = f.lower()
        if not (fl.endswith(".ixf") or fl.endswith(".dat")):
            continue
        try:
            recs, d = ixf_parse.parse(os.path.join(g.sprites, f))
        except Exception:  # noqa: BLE001 - not an IXF container (BMP, SII)
            continue
        for r in recs:
            p = d[r["offset"]:r["offset"] + r["size"]]
            if p[:4] == b"BIN\r" and r["group"] == CS_GROUP:
                cs.setdefault((r["type"], r["instance"]), p)
            elif r["type"] in (0, 1):
                pix.setdefault((r["group"], r["instance"], r["type"]), p)
    _DB[g.root] = (occ, cs, pix)
    return _DB[g.root]


def info(oid, root=None):
    occ, cs, _ = _db(root)
    p = occ.get(oid)
    if not p:
        return None
    sk = p.get(0x67)
    t = cs.get((sk[0], sk[2])) if sk else None
    n = struct.unpack_from("<H", t, 0x16)[0] if t else 0
    return {"id": oid, "name": p.get(0x64), "footprint": p.get(0x66), "agent": p.get(0x65), "file": p["_file"],
            "sprite_key": sk, "frames": n,
            "zooms": t[0x0C] if t else None, "rots": t[0x0D] if t else None,
            "anim": t[0x10] if t else None, "draw_flags": struct.unpack_from("<I", t, 0x12)[0] if t else None}


def frames(oid, layer=0, root=None):
    """-> {(z, r): (RGBA image, (L, T))}; zoom 4 frames that re-use zoom 3 (scale byte 2) are returned scaled x2
    (nearest), the way the engine draws them (SIMSPR 0x10001272)."""
    import qfs
    import sprite_render as sr
    occ, cs, pix = _db(root)
    p = occ[oid]
    sk = p[0x67]
    t = cs[(sk[0], sk[2])]
    n = struct.unpack_from("<H", t, 0x16)[0]
    nz, nr = t[0x0C], t[0x0D]
    per_layer = nz * nr
    out = {}
    for k in range(n):
        idx, g, inst, flag, _u1, _u2 = struct.unpack_from("<HIIBHH", t, 0x18 + k * 15)
        if idx // per_layer != layer:
            continue
        z, r = (idx % per_layer) // nr, idx % nr
        px = pix.get((g, inst, 0))
        an = pix.get((g, inst, 1))
        if px is None or an is None:
            continue
        kind, block, inf = qfs.decode_record(px)
        if kind != "qfs" or inf["format"] != 1:
            continue
        img = sr.span_to_image(block)
        a = sr.parse_anchor(an)
        L, T = a["spanL"], a["spanT"]
        if flag == 2:
            img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
            L, T = 2 * L, 2 * T
        out[(z, r)] = (img, (L, T))
    return out


def sheet(out, ids, z=3, scale=1, root=None, bg=(70, 96, 70, 255)):
    tiles = []
    for oid in ids:
        inf = info(oid, root)
        if not inf:
            continue
        fr = frames(oid, 0, root)
        row = [fr[(z, r)][0] for r in range(4) if (z, r) in fr]
        tiles.append(("%d %s %s" % (oid, inf["name"], tuple(inf["footprint"]) if inf["footprint"] else ""), row))
    cw = max(sum(im.width + 6 for im in row) for _, row in tiles) * scale + 8
    hs = [max(im.height for im in row) * scale + 18 for _, row in tiles]
    img = Image.new("RGBA", (max(cw, 300), sum(hs) + 4), (24, 24, 30, 255))
    d = ImageDraw.Draw(img)
    y = 2
    for (lab, row), h in zip(tiles, hs):
        d.text((4, y), lab, fill=(255, 255, 255, 255))
        x = 4
        for im in row:
            im2 = im.resize((im.width * scale, im.height * scale), Image.NEAREST) if scale != 1 else im
            b = Image.new("RGBA", im2.size, bg)
            b.alpha_composite(im2)
            img.paste(b, (x, y + 14))
            x += im2.width + 6 * scale
        y += h
    img.convert("RGB").save(out)
    print("sheet ->", out, img.size)


def main(a):
    if len(a) >= 3 and a[1] == "info":
        print(info(int(a[2], 0)))
        return 0
    if len(a) >= 4 and a[1] == "sheet":
        def opt(k, d):
            return a[a.index(k) + 1] if k in a else d
        sheet(a[2], [int(t, 0) for t in a[3].split(",")], int(opt("--zoom", 3)), int(opt("--scale", 1)))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
