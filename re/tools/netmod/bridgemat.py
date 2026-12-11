#!/usr/bin/env python3
r"""bridgemat.py - material / colour variants of the stock road bridges (stream bridgemat, round 2026-12-06 part 4).

Owner 2026-12-07: special bridges made by reusing and adapting the game's art; the first kind after the one-piece avenue
bridge is MATERIAL variants (the red long suspension in grey steel or green, the stone-tower suspension with concrete
or brick towers, the iron arch in painted steel, ...).

Method: every frame of every piece of one bridge family (both axes, 4 views x 5 zooms, both layers) is recoloured BY
MATERIAL REGION, not tinted: each opaque pixel is classed by its own colour (hue / saturation / value of the stock 5/6/5
pixel) as one of the family's materials (painted steel, brick, rust-brown iron, cream stone, blue-grey steel, the lane
paint, the asphalt). Only the regions a variant names change; a region's new colour keeps the pixel's own brightness
(the game's shading: lit and shaded faces, the per-view lighting of the slot) and, for masonry, its texture at reduced
contrast. Nothing moves, so the frames keep their sizes and anchors (SPRITE_MODDING.md rule 1).

A variant is one netpack package (`examples/bridge_mat_<name>`): a NEW id for every piece of the family's two Bridges
records (base = the stock piece, so cost, traffic, crossings, Collapse and saves are the stock piece's), the family's
two stock records deleted and the same records rebuilt on the new ids inserted in their place (same axis, same minLen:
the builder still picks the family by span, BRIDGE_TYPES.md 2, and only the look changes). Two variants of one family
cannot be installed together: netpack refuses a stock record deleted twice. The one-piece forms (SPB, BRIDGE_TYPES.md
5) of every deck piece come from spbridge_art.build_piece on the stock frames, recoloured with the same region rule,
and are tied to the material piece by `spb <one-piece id> <material id> <mask> <axis>` lines (sc3netmod SPB keys its
table by the look the cell holds).

Ids (grant 31200..31999, NETPACK.md 11): variant k owns the block 31200 + 100 k. Slot j < 40 = the j-th piece of
FAMILY_PIECES[family]; slot 40 + 3 i + (mask - 1) = the one-piece form of the i-th entry of
spbridge_art.art_pieces() that belongs to the family (ramps included: their slots are reserved until spbridge2's ramp
forms land). Slots never move: a save restores an id whatever its base is now.

    py -3.12 bridgemat.py list
    py -3.12 bridgemat.py build <variant>|all [--out <examples dir>] [--zooms 0-4] [--spb-art <dir of spbridge_art.py>]
    py -3.12 bridgemat.py regions <family> <out.png>          # false-colour region map (zoom 3, every piece)
    py -3.12 bridgemat.py preview <variant> <out.png> [--zoom 3]   # stock vs variant, every piece, 4 views
    py -3.12 bridgemat.py sheet <out.png> [--zoom 3]          # offline bridge layouts, stock + every variant
Game art: art/ is built from the game's frames, never committed or shipped (.gitignore).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402
import netart  # noqa: E402

ID0 = 31200                        # grant 31200..31999 (orchestrator, round 12-06 part 4)
BLOCK = 100
ONEPIECE_SLOT0 = 40

# every piece of the family's two Bridges records (spbridge_art.FAMILIES), in id-slot order: NEVER reorder
FAMILY_PIECES = {
    "plain": [18051, 88, 87, 18050, 11271, 11265],
    "suspension": [18051, 88, 11268, 11269, 83, 82, 81, 18050, 11271, 11270, 11272, 11275, 11274, 11273],
    "arch": [18052, 18069, 18067, 18065, 18063, 18061, 18059, 18057,
             18053, 18070, 18058, 18060, 18062, 18064, 18066, 18068],
    "long": [16067, 11266, 11304, 11303, 11302, 11301, 11300, 16070, 16048, 16053, 16052, 16051, 16050, 16049],
}
# stock record index in ROAD_GRND_Bridges.txt per family and axis (BRIDGE_TYPES.md 1)
STOCK_RECORD = {"long": (0, 1), "suspension": (2, 3), "arch": (4, 5), "plain": (6, 7)}
FAMILY_NAME = {"long": ("long suspension bridge", "puente colgante largo"),
               "suspension": ("suspension bridge", "puente colgante"),
               "arch": ("arch bridge", "puente de arco"), "plain": ("girder bridge", "puente de vigas")}


# ------------------------------------------------------------------------------------------------- regions

def hsv(a):
    """uint8 RGB(A) array -> (h degrees, s, v) float arrays."""
    rgb = a[..., :3].astype(np.float32) / 255.0
    mx = rgb.max(-1)
    mn = rgb.min(-1)
    d = mx - mn
    s = np.where(mx > 0, d / np.maximum(mx, 1e-6), 0.0)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    dd = np.maximum(d, 1e-6)
    h = np.where(mx == r, ((g - b) / dd) % 6, np.where(mx == g, (b - r) / dd + 2, (r - g) / dd + 4)) * 60.0
    h = np.where(d > 0, h, 0.0)
    return h, s, mx


REGIONS = ("red", "brick", "rust", "stone", "steel", "paint", "grey")
REGION_DBG = {"red": (255, 0, 0), "brick": (255, 140, 0), "rust": (140, 60, 0), "stone": (255, 255, 160),
              "steel": (0, 160, 255), "paint": (255, 255, 0), "grey": (90, 90, 90)}


def classify(a, family, z=3):
    """-> {region: bool mask} over the opaque pixels of an RGBA frame of zoom z. The thresholds were set on the region
    maps of every stock piece of the family (`bridgemat.py regions`). Masonry and iron are areas: a candidate pixel
    counts only where enough of its neighbours are candidates too (density filter, radius 2 at zooms 3 / 4, 1 below),
    so the warm-grey specks of a railing or a cable never take the brick or rust colour."""
    h, s, v = hsv(a)
    op = a[..., 3] > 0
    reddish = (h >= 330) | (h <= 14)
    warm = ((h > 0) & (h < 40)) | (h >= 345)
    rad = 2 if z >= 3 else 1

    def dense(c, frac):
        return c & (_box_blur(c.astype(np.float32), op, rad) >= frac)

    out = {}
    out["paint"] = op & (h >= 38) & (h <= 70) & (s >= 0.30) & (v >= 0.45)
    if family == "long":
        out["red"] = op & reddish & (s >= 0.28)
    else:
        out["red"] = np.zeros_like(op)
    rest = op & ~out["paint"] & ~out["red"]
    if family == "arch":
        stone_c = rest & warm & (v >= 0.55) & (s < 0.30)
        area = _box_blur(stone_c.astype(np.float32), op, rad + 1) >= 0.25
        out["stone"] = rest & area & (v >= 0.40) & (s < 0.40)
        rest &= ~out["stone"]
        out["rust"] = rest & ((warm & ((s >= 0.45) | ((s >= 0.30) & (v < 0.78)) | ((s >= 0.10) & (v < 0.72)))) |
                              ((h >= 38) & (h <= 70) & (s >= 0.25) & (v < 0.45))) & ~(area & (v >= 0.60))
        rest &= ~out["rust"]
        out["brick"] = np.zeros_like(op)
    else:
        # shaded brick faces are mauve: hue 300..355, saturation 0.08..0.18, value under 0.45 (11275 zoom 4)
        shade = ((h >= 295) | (h < 40)) & (s >= 0.07) & (v < 0.45)
        cand = dense(rest & ((warm & (s >= 0.16)) | shade), 0.40)
        # the masonry AREA: grey stone and mortar pixels between the bricks belong to it too; cables, railings and
        # cast iron in front of it are blue-grey (steel) and stay out
        area = _box_blur(cand.astype(np.float32), op, rad + 1) >= 0.30
        blue = (h >= 170) & (h <= 290) & (s >= 0.10)
        out["brick"] = cand | (rest & area & ~blue & (v >= 0.18))
        rest &= ~out["brick"]
        out["stone"] = rest & warm & (s >= 0.06) & (v >= 0.5)
        out["rust"] = np.zeros_like(op)
        rest &= ~out["stone"]
    out["steel"] = rest & (h >= 170) & (h <= 290) & (s >= 0.06)
    out["grey"] = rest & ~out["steel"]
    return out


# ------------------------------------------------------------------------------------------------- transforms

def _box_blur(x, m, r=1):
    """mean of x over the masked pixels in a (2r+1)^2 box (pixels outside m do not count)."""
    xm = np.where(m, x, 0.0)
    w = m.astype(np.float32)
    k = 2 * r + 1
    pad = lambda t: np.pad(t, r, mode="constant")
    xs, ws = pad(xm), pad(w)
    acc = np.zeros_like(x, dtype=np.float32)
    wacc = np.zeros_like(x, dtype=np.float32)
    H, W = x.shape
    for dy in range(k):
        for dx in range(k):
            acc += xs[dy:dy + H, dx:dx + W]
            wacc += ws[dy:dy + H, dx:dx + W]
    return np.where(wacc > 0, acc / np.maximum(wacc, 1e-6), x)


def apply_transform(a, m, t):
    """recolour the pixels of mask m of RGBA uint8 frame a with transform t (dict), in place.
    kinds:
      tone: out = colour * f(v), f(v) = gain * (smooth * blur(v) + (1 - smooth) * v) + lift; keeps the brightness
            (shading) of every pixel, `smooth` lowers the texture contrast (brick -> concrete)
      hue:  HSV with the hue set to `h`, saturation x `s`, value x `v` (+ `lift`)
    """
    if not m.any():
        return
    h, s, v = hsv(a)
    if t["kind"] == "tone":
        vv = v
        if t.get("smooth"):
            vv = t["smooth"] * _box_blur(v, m, t.get("radius", 1)) + (1 - t["smooth"]) * v
        lum = np.clip(vv * t.get("gain", 1.0) + t.get("lift", 0.0), 0, 1)
        col = np.array(t["colour"], np.float32) / 255.0
        rgb = lum[..., None] * col[None, None, :]
        new = np.clip(rgb * 255.0 + 0.5, 0, 255).astype(np.uint8)
    else:
        hh = np.full_like(h, t["h"]) if "h" in t else (h + t.get("dh", 0.0)) % 360
        ss = np.clip(s * t.get("s", 1.0) + t.get("ds", 0.0), 0, 1)
        vv = np.clip(v * t.get("v", 1.0) + t.get("lift", 0.0), 0, 1)
        c = vv * ss
        hp = hh / 60.0
        x = c * (1 - np.abs(hp % 2 - 1))
        z = np.zeros_like(c)
        sel = [(hp < 1), (hp < 2), (hp < 3), (hp < 4), (hp < 5), (hp >= 5)]
        rgbs = [(c, x, z), (x, c, z), (z, c, x), (z, x, c), (x, z, c), (c, z, x)]
        r = np.select(sel, [t_[0] for t_ in rgbs])
        g = np.select(sel, [t_[1] for t_ in rgbs])
        b = np.select(sel, [t_[2] for t_ in rgbs])
        mm = vv - c
        new = np.clip(np.stack([r + mm, g + mm, b + mm], -1) * 255.0 + 0.5, 0, 255).astype(np.uint8)
    a[..., :3] = np.where(m[..., None], new, a[..., :3])
    # never land on the colour key (magenta in 5/6/5): nudge green up where it would
    key = m & (a[..., 0] >= 248) & (a[..., 1] <= 3) & (a[..., 2] >= 248)
    a[..., 1] = np.where(key, 8, a[..., 1])


# ------------------------------------------------------------------------------------------------- variants

# region -> transform; pieces: optional per-piece overrides {pid: {region: transform}}
VARIANTS = [
    {"key": "long_grey", "slot": 0, "family": "long",
     "name": ("Long suspension bridge, grey steel", "Puente colgante largo de acero gris"),
     "regions": {"red": {"kind": "tone", "colour": (184, 190, 198), "gain": 0.98, "lift": 0.05}}},
    {"key": "long_green", "slot": 1, "family": "long",
     "name": ("Long suspension bridge, green steel", "Puente colgante largo de acero verde"),
     "regions": {"red": {"kind": "hue", "h": 134, "s": 0.66, "v": 0.66}}},
    {"key": "susp_concrete", "slot": 2, "family": "suspension",
     "name": ("Suspension bridge, concrete towers", "Puente colgante con torres de hormigon"),
     "regions": {"brick": {"kind": "tone", "colour": (226, 222, 212), "gain": 0.95, "lift": 0.10, "smooth": 0.65}}},
    {"key": "susp_redbrick", "slot": 3, "family": "suspension",
     "name": ("Suspension bridge, red brick towers", "Puente colgante con torres de ladrillo rojo"),
     "regions": {"brick": {"kind": "tone", "colour": (214, 104, 80), "gain": 0.92}}},
    {"key": "arch_steel", "slot": 4, "family": "arch",
     "name": ("Arch bridge, painted steel", "Puente de arco de acero pintado"),
     "regions": {"rust": {"kind": "tone", "colour": (168, 180, 196), "gain": 1.40, "lift": 0.10}}},
    {"key": "arch_green", "slot": 5, "family": "arch",
     "name": ("Arch bridge, green iron", "Puente de arco de hierro verde"),
     "regions": {"rust": {"kind": "hue", "h": 150, "s": 0.55, "v": 1.05}}},
]
VBY = {v["key"]: v for v in VARIANTS}


def recolour(img, family, variant, pid=None, z=3):
    a = np.array(img.convert("RGBA"))
    regs = classify(a, family, z)
    todo = dict(variant["regions"])
    todo.update(variant.get("pieces", {}).get(pid, {}))
    for reg, t in todo.items():
        apply_transform(a, regs[reg], t)
    return Image.fromarray(a, "RGBA")


def region_map(img, family, z=3):
    a = np.array(img.convert("RGBA"))
    regs = classify(a, family, z)
    out = np.zeros_like(a)
    for r in REGIONS:
        out[regs[r], :3] = REGION_DBG[r]
        out[regs[r], 3] = 255
    return Image.fromarray(out, "RGBA")


# ------------------------------------------------------------------------------------------------- ids

def piece_id(variant, pid):
    return ID0 + BLOCK * variant["slot"] + FAMILY_PIECES[variant["family"]].index(pid)


def onepiece_entries(family):
    """-> [(index in art_pieces, pid, axis)] of the family's pieces that have one-piece forms (layer 1)."""
    import spbridge_art
    fam_set = set(FAMILY_PIECES[family])
    return [(i, pid, axis) for i, (pid, axis, _f) in enumerate(spbridge_art.art_pieces()) if pid in fam_set]


OW_ID0 = 43300                     # stream bvdeck: grant 43000..44499, block 43300 + 100 slot (NETPACK.md 11)
OW_VERSION = "0.2.1"               # 0.2.1: stream decknotree, no trees on the boulevard middle deck


def ow_id(variant, k, kind):
    import spbridge_art
    return OW_ID0 + BLOCK * variant["slot"] + 5 * k + spbridge_art.OW_KINDS.index(kind)


def onepiece_id(variant, k, mask):
    """k = position in onepiece_entries(family)."""
    return ID0 + BLOCK * variant["slot"] + ONEPIECE_SLOT0 + 3 * k + (mask - 1)


# ------------------------------------------------------------------------------------------------- build

def _frames(pid, zooms):
    f0 = {k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] in zooms}
    f1 = {k: v for k, v in netart.stock_frames(pid, 1).items() if k[0] in zooms}
    return f0, f1


def records(variant):
    """-> [(stock index, stock record, the record on the variant's ids)] (manifest form) for the family's x and z
    records."""
    import netpack_bridges as NB
    recs = NB.parse_bridges(_stock_bridges())
    out = []
    for n in STOCK_RECORD[variant["family"]]:
        d = NB.rec_to_manifest(recs[n])
        for k in NB.LIST_NAMES:
            d[k] = [[piece_id(variant, p), st] for p, st in d[k]]
        out.append((n, NB.rec_to_manifest(recs[n]), d))
    return out


def _stock_bridges():
    from netmod import paths as P
    return open(os.path.join(P.Game(netart._ROOT).tiling, "ROAD_GRND_Bridges.txt"), "rb").read()


def build(variant, out_root, zooms=range(5), art=True):
    import spbridge_art
    fam = variant["family"]
    pack = os.path.join(out_root, "bridge_mat_" + variant["key"])
    os.makedirs(pack, exist_ok=True)
    en, es = variant["name"]
    variants, lines = [], []
    ow_variants, ow_lines, ow_lanes = [], [], []                  # stream bvdeck
    for pid in FAMILY_PIECES[fam]:
        vid = piece_id(variant, pid)
        d = os.path.join(pack, "art", str(vid))
        if art:
            os.makedirs(d, exist_ok=True)
            for layer in (0, 1):
                for (z, r), (img, _lt) in netart.stock_frames(pid, layer).items():
                    if z in zooms:
                        recolour(img, fam, variant, pid, z).save(os.path.join(d, netart.frame_name(z, r, layer)))
        variants.append({"id": vid, "base": pid, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                         "trblkatt": "copy_base", "art": {"from": pid, "png_dir": "art/%d" % vid}})
    for k, (_i, pid, axis) in enumerate(onepiece_entries(fam)):
        if pid in getattr(spbridge_art, "STOCK_RAMPS", set()):
            continue                         # slots reserved: spbridge2's ramp forms, then build() includes them
        f0, f1 = _frames(pid, zooms)
        look = piece_id(variant, pid)
        built = {}
        for mask in (1, 2, 3):
            vid = onepiece_id(variant, k, mask)
            d = os.path.join(pack, "art", str(vid))
            if art:
                os.makedirs(d, exist_ok=True)
                fr = spbridge_art.build_piece(pid, axis, mask, f0, f1)
                fr = {kk: (recolour(img, fam, variant, pid, kk[1]), lt) for kk, (img, lt) in fr.items()}
                built[mask] = fr
                for (layer, z, r), (img, _lt) in fr.items():
                    img.save(os.path.join(d, netart.frame_name(z, r, layer)))
            variants.append({"id": vid, "base": pid, "network": "ROAD",
                             "name": {"*": en + ", one piece with its twin", "ENGLISH": es + ", unido al de al lado"},
                             "trblkatt": "copy_base", "art": {"from": pid, "png_dir": "art/%d" % vid}})
            lines.append("spb %d %d %d %s" % (vid, look, mask, axis))
        # stream bvdeck: the one-way forms (spbridge_art.OW_KINDS), from the recoloured forms above (the boulevard's
        # grass and trees keep their own colours), ids OW_ID0 + BLOCK * slot + 5 k + kind, lanes owlanes.py
        if built:
            forms = spbridge_art.ow_forms(pid, axis, built, f0, f1)
            for kind in ("bvoA", "bvoB", "bvm"):
                d = os.path.join(pack, "art", str(ow_id(variant, k, kind)))
                os.makedirs(d, exist_ok=True)
                for fn in os.listdir(d):
                    if fn.endswith(".png"):
                        os.remove(os.path.join(d, fn))
                for (layer, z, r), (img, _lt) in forms[kind].items():
                    img.save(os.path.join(d, netart.frame_name(z, r, layer)))
                spbridge_art.write_anchors(d, forms[kind])
        for kind in spbridge_art.OW_KINDS:
            vid = ow_id(variant, k, kind)
            src = {"avA": onepiece_id(variant, k, 1), "avB": onepiece_id(variant, k, 2)}.get(kind, vid)
            ow_variants.append({"id": vid, "base": pid, "network": "ROAD",
                                "name": {"*": en + ", one piece, one way", "ENGLISH": es + ", unido, sentido único"},
                                "trblkatt": "copy_base", "art": {"from": pid, "png_dir": "art/%d" % src}})
            ow_lines.append("spb %d %d %d %s" % (vid, look, spbridge_art.OW_MASK[kind], axis))
            ow_lanes.append(spbridge_art.ow_lane_entry(pack, pid, axis, kind, vid))
        print("%s: %d (%s) one-piece forms %d..%d" % (variant["key"], pid, axis, onepiece_id(variant, k, 1),
                                                        onepiece_id(variant, k, 3)), flush=True)
    bridges = []
    for n, stock_rec, rec in records(variant):
        bridges.append({"op": "delete", "network": "ROAD", "record": n, "expect": stock_rec})
        bridges.append({"op": "insert", "network": "ROAD", "at": n, "record": rec})
    fen, fes = FAMILY_NAME[fam]
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": "bridge_mat_" + variant["key"],
        "version": "0.1.0",
        "author": "netmod (stream bridgemat, round 2026-12-06 part 4)",
        "description": "%s: every new %s is built with this look (the game still picks the family by span: "
                       "BRIDGE_TYPES.md 2). The family's two stock Bridges records are replaced by the same records on "
                       "new pieces whose art is the stock art recoloured by material region (bridgemat.py). Pieces "
                       "behave and save as the stock pieces: a game without the package loads the stock bridge. "
                       "Bridges built before the install keep their look. One variant per family at a time (netpack "
                       "refuses a stock record deleted twice). With bridge_onepiece's SPB block, parallel bridges of this "
                       "look draw as one bridge (its one-piece forms are in this package). Art built by "
                       "`py -3.12 bridgemat.py build %s` from the game's frames (not shipped)." % (en, fen, variant["key"]),
        "variants": sorted(variants, key=lambda v: v["id"]) + ow_variants,
        "bridges": bridges,
        "onepiece_lines": lines + ow_lines,
        "lanes": ow_lanes,
    }
    man["version"] = OW_VERSION                                      # stream bvdeck
    man["author"] += "; stream bvdeck (round 2026-12-11)"
    man["description"] += (" 0.2.0 (stream bvdeck): one-way forms %d.. (avenue rows, boulevard outer rows with the flat "
                           "boulevard's dashed divider, boulevard middle with its median), 2 lanes each way on an avenue "
                           "bridge and 3 on a boulevard bridge whose land ends convert one-way; others keep the forms above."
                           % (OW_ID0 + BLOCK * variant["slot"]))
    man["description"] += " 0.2.1 (stream decknotree, round 2026-12-11, owner: \"don't put trees on avenues on bridges\"): the boulevard middle deck forms are grass only, no trees (the slope cells on land before a bridge keep theirs)."
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("%s: %d variants, %d spb lines -> %s" % (variant["key"], len(variants), len(lines), pack), flush=True)
    return pack


# ------------------------------------------------------------------------------------------------- pictures

def _row(ims, pad=6):
    w = sum(i.width + pad for i in ims)
    h = max(i.height for i in ims)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    x = 0
    for i in ims:
        out.alpha_composite(i.convert("RGBA"), (x, h - i.height))
        x += i.width + pad
    return out


def _stack(rows, bg=(58, 92, 140, 255), pad=6):
    W = max(r.width for r in rows) + 2 * pad
    H = sum(r.height + pad for r in rows) + pad
    out = Image.new("RGBA", (W, H), bg)
    y = pad
    for r in rows:
        out.alpha_composite(r, (pad, y))
        y += r.height + pad
    return out


def regions_sheet(family, out, z=3):
    rows = []
    for pid in FAMILY_PIECES[family]:
        ims = []
        for layer in (0, 1):
            fr = netart.stock_frames(pid, layer)
            for r in range(4):
                if (z, r) in fr:
                    ims += [fr[(z, r)][0], region_map(fr[(z, r)][0], family, z)]
        rows.append(_row(ims))
    _stack(rows).convert("RGB").save(out)


def preview(variant, out, z=3):
    rows = []
    for pid in FAMILY_PIECES[variant["family"]]:
        ims = []
        fr = netart.stock_frames(pid, 0)
        for r in range(4):
            ims.append(fr[(z, r)][0])
        for r in range(4):
            ims.append(recolour(fr[(z, r)][0], variant["family"], variant, pid, z))
        rows.append(_row(ims))
    _stack(rows).convert("RGB").save(out)


def layout(family, axis):
    """-> [(piece, state)] of a short stock bridge of the family: A, B, one C list, D, E (BRIDGE_TYPES.md 2)."""
    import spbridge_art as SA
    a, b, c, d, e = (SA.RECORDS if axis == "x" else SA.RECORDS_Z)[family]
    return [a, b] + list(c) + [d, e]


def compose_bridge(cells, z, r, axis, rows=1):
    """offline: a straight bridge of `rows` parallel rows; cells = [(frames0, frames1, state)] along the axis, frames
    {(z, r): (img, LT)}. Cell k of row j sits at slot offset (k, j) (x axis) or (j, k) (z axis) turned by the view;
    layer 0 of every cell back to front, then layer 1 (the front structure, NET_ART.md 8.2)."""
    import spbridge_art as SA
    W = netart.TILE_W[z]
    items = []
    for j in range(rows):
        for k, (f0, f1, st) in enumerate(cells):
            du, dv = (k, j) if axis == "x" else (j, k)
            ru, rv = SA.rot_vec(du, dv, r)
            x, y = netart.project(z, ru, rv)
            slot = (st + r) & 3
            items.append((y, x, f0.get((z, slot)), f1.get((z, slot))))
    items.sort(key=lambda t: (t[0], -t[1]))
    boxes = []
    for y, x, a0, a1 in items:
        for fr in (a0, a1):
            if fr:
                img, LT = fr
                boxes.append((x - LT[0], y - LT[1], x - LT[0] + img.width, y - LT[1] + img.height))
    x0, y0 = min(b_[0] for b_ in boxes), min(b_[1] for b_ in boxes)
    x1, y1 = max(b_[2] for b_ in boxes), max(b_[3] for b_ in boxes)
    out = Image.new("RGBA", (int(x1 - x0) + 2, int(y1 - y0) + 2), (0, 0, 0, 0))
    for layer in (2, 3):
        for t in items:
            fr = t[layer]
            if fr:
                img, LT = fr
                out.alpha_composite(img.convert("RGBA"), (int(round(t[1] - LT[0] - x0)), int(round(t[0] - LT[1] - y0))))
    return out


def _variant_frames(variant, pid, z):
    fam = variant["family"]
    f0 = {k: (recolour(v[0], fam, variant, pid, k[0]), v[1]) for k, v in netart.stock_frames(pid, 0).items() if k[0] == z}
    f1 = {k: (recolour(v[0], fam, variant, pid, k[0]), v[1]) for k, v in netart.stock_frames(pid, 1).items() if k[0] == z}
    return f0, f1


def sheet(out, z=2, views=(0, 1)):
    """offline overview: per family, the stock bridge then every variant of it, x axis, views 0 and 1."""
    rows = []
    for fam in ("long", "suspension", "arch"):
        lay = layout(fam, "x")
        looks = [None] + [v for v in VARIANTS if v["family"] == fam]
        for v in looks:
            cells = []
            for pid, st in lay:
                if v is None:
                    f0 = {k: x for k, x in netart.stock_frames(pid, 0).items() if k[0] == z}
                    f1 = {k: x for k, x in netart.stock_frames(pid, 1).items() if k[0] == z}
                else:
                    f0, f1 = _variant_frames(v, pid, z)
                cells.append((f0, f1, st))
            rows.append(_row([compose_bridge(cells, z, r, "x") for r in views], pad=24))
    _stack(rows, bg=(58, 92, 140, 255), pad=10).convert("RGB").save(out)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if "--spb-art" in argv:            # build the one-piece forms with another worktree's spbridge_art.py (import only)
        sys.path.insert(0, os.path.abspath(argv[argv.index("--spb-art") + 1]))
        sys.modules.pop("spbridge_art", None)
    cmd = argv[1]
    if "--game" in argv:
        netart.set_game(os.path.abspath(argv[argv.index("--game") + 1]))
    z = int(argv[argv.index("--zoom") + 1]) if "--zoom" in argv else 3
    if cmd == "list":
        for v in VARIANTS:
            print("%-14s %-10s ids %d..%d  %s" % (v["key"], v["family"], ID0 + BLOCK * v["slot"],
                                                  ID0 + BLOCK * v["slot"] + BLOCK - 1, v["name"][0]))
        return 0
    if cmd == "regions":
        regions_sheet(argv[2], argv[3], z)
        return 0
    if cmd == "sheet":
        sheet(argv[2], int(argv[argv.index("--zoom") + 1]) if "--zoom" in argv else 2)
        return 0
    if cmd == "preview":
        preview(VBY[argv[2]], argv[3], z)
        return 0
    if cmd == "build":
        out = os.path.abspath(argv[argv.index("--out") + 1]) if "--out" in argv else os.path.join(HERE, "examples")
        zooms = range(5)
        if "--zooms" in argv:
            a, b = argv[argv.index("--zooms") + 1].split("-")
            zooms = range(int(a), int(b) + 1)
        todo = VARIANTS if argv[2] == "all" else [VBY[argv[2]]]
        for v in todo:
            build(v, out, zooms, art="--no-art" not in argv)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
