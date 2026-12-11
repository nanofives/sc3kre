#!/usr/bin/env python3
r"""deco_art.py - decorated road bridges from the game's own building / landmark art (stream bridgedeco, round
2026-12-06 part 4).

Owner 2026-12-07: "puentes decorados": bridges with lamps, statues, obelisks and towers taken from the game's building
and prop art. Nothing here is drawn by hand: every decoration pixel is a pixel of a stock building frame, every deck,
railing and pier pixel a pixel of a stock bridge frame (recoloured where a package says so, bridgemat's region rule).

How a decoration is cut out of a building frame (occart.frames: any occupant, BUILDING_ART.md 1):
  A decoration ITEM is a stack of vertical cylinders standing on a point of the source lot (lot coordinates of that
  frame's slot, cell units). A pixel (x, y) relative to the frame's registration point shows the line
      u + v = X = 2x / W,   e = 16 (v - u) - Y,   Y = 64 y / W          (NET_ART.md 2; e in zoom-3 px)
  It belongs to the item when that line passes through one of the cylinders (horizontal distance <= radius and
  height inside the cylinder's band where it does) and the pixel passes the cylinder's colour filter (grass and lot
  paving behind a thin figure are refused by colour). Items are taken from a slot where they stand at a back corner of
  their lot, so what lies behind them on screen is outside the lot (transparent), not ground.
  The item's FOOT is the projection of its base point. Placed on a bridge cell at a point (u, v) of the deck at the
  deck height e (spbridge_art.fit_deck: 55 zoom-3 px on the flat decks), the foot lands on that point's projection.
  Scale: an item drawn at k = 1 ("half") takes the source frame of zoom z - 1 for target zoom z (native art of the
  building at half size: the zoom-4 target gets the native zoom-3 frame); zoom 0 takes zoom 0 halved (box filter).
  Building frames have no own zoom 4: occart returns zoom 3 doubled, as the engine draws them (BUILDING_ART.md 2).
Draw order: a bridge piece frame has two layers (NET_ART.md 8.2): layer 0 the whole piece, layer 1 the part in FRONT
  of the cars. An item on the side whose edge is in front in that slot (spbridge_art.edge_is_front) is drawn into
  both layers; an item on the back side into layer 0 only. Items stand in the middle of a cell edge (u = 0.5), so
  their screen x stays inside the cell's horizontal clip (SIMSPR 0x1000be25, BUILDING_ART.md 2).

    py -3.12 deco_art.py candidates <out.png>             # contact sheet: every candidate, its source and the cut
    py -3.12 deco_art.py build [<name>|all]               # art/ + manifest.json of each package
    py -3.12 deco_art.py sheet <name> <out.png> [--zoom 3] [--rows 1]   # stock bridge vs decorated, 4 views
Game art: art/ is built from the game's frames, never committed or shipped (.gitignore).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402
import netart  # noqa: E402
import occart  # noqa: E402


# ------------------------------------------------------------------------------------------------- filters

def f_none(a):
    return np.ones(a.shape[:2], bool)


def f_not_green(a):
    """refuse grass: green clearly above red and blue."""
    r, g, b = a[..., 0].astype(int), a[..., 1].astype(int), a[..., 2].astype(int)
    return ~((g > r + 10) & (g > b + 4))


FILTERS = {"none": f_none, "not_green": f_not_green}


# ------------------------------------------------------------------------------------------------- items

# Every candidate, with its source. base = (u, v) of the item's foot in the lot coordinates of slot `slot` (cells);
# cyl = [(radius cells, e_lo, e_hi zoom-3 px, filter)]; foot_e = height of the foot in the source (the lot surface);
# facing: "any" = the same image in every target slot (an item that looks alike from every side: pole, globe, obelisk),
# "turn" = target slot r takes source slot (slot + r + turn) & 3 (a figure that has a front).
ITEMS = {
    "globe_lamp": {"src": 8086, "what": "street lamp with a globe, Bus Stop (8086), slot 1 left corner",
                   "slot": 1, "base": (0.09, 0.09), "foot_e": 2.0, "facing": "any",
                   "cyl": [(0.05, 0.0, 30.0, "not_green")]},
    "pole_lamp": {"src": 4037, "what": "tall light pole, This One Has Lights (4037), slot 0 top corner",
                  "slot": 0, "base": (0.98, 0.24), "foot_e": 0.0, "facing": "any",
                  "cyl": [(0.06, 0.0, 16.0, "none"), (0.15, 16.0, 60.0, "none")]},
    "statue": {"src": 219, "what": "bronze statue on a round plinth, Historic Statue (219)",
               "slot": 0, "base": (0.5, 0.5), "foot_e": 0.0, "facing": "turn",
               "cyl": [(0.36, 0.0, 22.0, "not_green"), (0.30, 22.0, 120.0, "not_green")]},
    "obelisk": {"src": 9620, "what": "obelisk, Washington Monument (9620), centre of its 2x2 lot",
                "slot": 0, "base": (1.0, 1.0), "foot_e": 0.0, "facing": "any",
                "cyl": [(0.22, 0.0, 200.0, "not_green")]},
    "clock_tower": {"src": 9543, "what": "clock tower, Big Ben (9543), 1x1",
                    "slot": 0, "base": (0.5, 0.5), "foot_e": 0.0, "facing": "turn",
                    "cyl": [(0.5, 0.0, 220.0, "not_green")]},
}


def lot_n(oid):
    fp = occart.info(oid)["footprint"]
    return int(fp[0])


def rot_lot(u, v, steps, n):
    for _ in range(steps % 4):
        u, v = v, n - u
    return u, v


def item_mask(item, img, LT, zs, slot):
    """-> bool mask of the item's pixels in a source frame (zoom zs, slot `slot`), and the foot pixel (fx, fy)."""
    n = lot_n(item["src"])
    Ws = netart.TILE_W[zs]
    u0, v0 = rot_lot(item["base"][0], item["base"][1], (slot - item["slot"]) & 3, n)
    a = np.array(img.convert("RGBA"))
    h, w = a.shape[:2]
    L, T = LT
    X = (2.0 * (np.arange(w) + 0.5 - L) / Ws)[None, :].repeat(h, 0)
    Y = (64.0 * (np.arange(h) + 0.5 - T) / Ws)[:, None].repeat(w, 1)
    X0, d0 = u0 + v0, v0 - u0
    m = np.zeros((h, w), bool)
    for rho, elo, ehi, flt in item["cyl"]:
        aa = X - X0
        q = 2.0 * rho * rho - aa * aa
        ok = q >= 0
        dl = np.sqrt(np.where(ok, q, 0.0))
        e_front = 16.0 * (d0 + dl) - Y
        e_back = 16.0 * (d0 - dl) - Y
        hit = ok & (e_front >= elo) & (e_back <= ehi)
        m |= hit & FILTERS[flt](a)
    m &= a[..., 3] > 0
    fx = X0 * Ws / 2.0 + L
    fy = (16.0 * d0 - item["foot_e"]) * Ws / 64.0 + T
    return m, (fx, fy)


def item_image(item, zt, rt, k, turn=0):
    """-> (RGBA image, foot (fx, fy)) of the item for target zoom zt, target slot rt, scale 1 / 2**k."""
    if item["facing"] == "any":
        slot = item["slot"]
    else:
        slot = (item["slot"] + rt + turn) & 3
    zs = zt - k
    down = 1
    if zs < 0:
        down = 2 ** (-zs)
        zs = 0
    fr = occart.frames(item["src"], 0)
    img, LT = fr[(zs, slot)]
    m, (fx, fy) = item_mask(item, img, LT, zs, slot)
    a = np.array(img.convert("RGBA"))
    a[~m] = 0
    out = Image.fromarray(a)
    if down > 1:
        w, h = out.size
        out = _down(out, down)
        fx, fy = fx / down, fy / down
    return out, (fx, fy)


def _down(img, f):
    """box-filter downscale with premultiplied alpha, then the game's alpha cut at 128 (SPRITE_MODDING.md rule 2)."""
    a = np.array(img).astype(float)
    h, w = a.shape[:2]
    H, Wd = (h + f - 1) // f, (w + f - 1) // f
    pad = np.zeros((H * f, Wd * f, 4))
    pad[:h, :w] = a
    al = pad[..., 3:4] / 255.0
    rgb = (pad[..., :3] * al).reshape(H, f, Wd, f, 3).mean((1, 3))
    A = al.reshape(H, f, Wd, f, 1).mean((1, 3))
    rgb = np.where(A > 0, rgb / np.maximum(A, 1e-6), 0)
    out = np.zeros((H, Wd, 4), np.uint8)
    out[..., :3] = np.clip(rgb, 0, 255).astype(np.uint8)
    out[..., 3] = np.where(A[..., 0] >= 0.5, 255, 0)
    return Image.fromarray(out)


# ------------------------------------------------------------------------------------------------- candidates sheet

def _bg(im, colour=(70, 96, 70, 255)):
    b = Image.new("RGBA", im.size, colour)
    b.alpha_composite(im.convert("RGBA"))
    return b


USED_K = {"globe_lamp": 0, "pole_lamp": 0, "statue": 2, "obelisk": 1, "clock_tower": 2}
# looked at and not used (source thumbnails on the candidates sheet), with the reason
CONSIDERED = [
    (9538, "Trafalgar Square: Nelson's column and lamp posts (5x5)", "column too thin at bridge scale; the lamps are "
     "2-3 px posts"),
    (9526, "Place de la Concorde: obelisk, balustrades, rostral lamps (5x5)", "balustrades are lot fences on the "
     "ground plane, not a railing; the obelisk = Washington Monument's look at 1/4"),
    (9558, "Brandenburg Gate (3x3)", "a gate ACROSS the road needs a road through its own lot art: the lot ground "
     "(its own road) cannot be cut from the columns by geometry"),
    (9528, "Arc de Triomphe (3x3)", "same as the gate: one mass across the road, its lot ground is inside the arch"),
    (9537, "Tower of London: corner turrets (5x5)", "turrets stand inside the wall mass: no clean slot"),
    (9584, "Holsten Tor: twin conical towers (5x5)", "the towers are joined by the gate block, trees around the foot"),
    (9507, "Coit Tower (2x2)", "trees and terrace around the foot"),
]


def candidates(out, z=3):
    """per item: the source frame with the cut outlined, the cut at full size, the cut at the scale the packages use,
    and that item standing on a stock deck cell 88 (slot 0, side B) for scale; then the landmarks looked at and not
    used."""
    rows = []
    for name, it in ITEMS.items():
        fr = occart.frames(it["src"], 0)
        img, LT = fr[(z, it["slot"])]
        m, foot = item_mask(it, img, LT, z, it["slot"])
        src = _bg(img)
        a = np.array(src)
        edge = m & ~(np.roll(m, 1, 0) & np.roll(m, -1, 0) & np.roll(m, 1, 1) & np.roll(m, -1, 1))
        a[edge] = (255, 40, 200, 255)
        src = Image.fromarray(a)
        k = USED_K.get(name, 1)
        full, _ = item_image(it, z, 0, 0)
        used, _ = item_image(it, z, 0, k)
        deck = place_on_stock(88, "x", [(0.5, 0.94, it, k, 0)], z, 0)
        rows.append(("%s (scale 1/%d): %s" % (name, 2 ** k, it["what"]),
                     [src, _bg(full), _bg(used), _bg(deck, (40, 70, 110, 255))]))
    for oid, what, why in CONSIDERED:
        fr = occart.frames(oid, 0)
        rows.append(("not used: %d %s. %s" % (oid, what, why), [_bg(fr[(2, r)][0]) for r in range(4)]))
    _rows_sheet(rows, out)


def _rows_sheet(rows, out, scale=1):
    cw = max(sum(im.width * scale + 8 for im in r) for _, r in rows) + 8
    hs = [max(im.height for im in r) * scale + 20 for _, r in rows]
    img = Image.new("RGB", (max(cw, 420), sum(hs) + 4), (24, 24, 30))
    d = ImageDraw.Draw(img)
    y = 2
    for (lab, r), h in zip(rows, hs):
        d.text((4, y), lab, fill=(255, 255, 255))
        x = 4
        for im in r:
            im2 = im.resize((im.width * scale, im.height * scale), Image.NEAREST) if scale > 1 else im
            img.paste(im2.convert("RGB"), (x, y + 16))
            x += im2.width + 8
        y += h
    img.save(out)
    print("sheet ->", out, img.size)


# ------------------------------------------------------------------------------------------------- placing items

def _canvas_for(img, LT, extra_top, extra_side=0):
    w, h = img.size
    cv = Image.new("RGBA", (w + 2 * extra_side, h + extra_top))
    cv.alpha_composite(img.convert("RGBA"), (extra_side, extra_top))
    return cv, (LT[0] + extra_side, LT[1] + extra_top)


def _crop(cv, org):
    bb = cv.getbbox()
    if bb is None:
        return cv, org
    return cv.crop(bb), (int(org[0] - bb[0]), int(org[1] - bb[1]))


def paste_item(cv, org, z, u, v, e, item, k, r, turn):
    """paste the item with its foot on the point (u, v) (slot-r tile coords) at height e of a canvas whose
    registration point is `org`."""
    W = netart.TILE_W[z]
    im, (fx, fy) = item_image(item, z, r, k, turn)
    x = (u + v) * W / 2.0 + org[0]
    y = (v - u) * W / 4.0 - e * W / 64.0 + org[1]
    cv.alpha_composite(im, (int(round(x - fx)), int(round(y - fy))))


def decorate_frame(img, LT, z, r, axis, placements, layer, hfn):
    """placements: [(u, v, item, k, turn)] in LOCAL slot-0 coords of the piece; returns (img, LT) with the items
    drawn (layer 0: all, back side first; layer 1: front side only)."""
    import spbridge_art as SA
    cv, org = _canvas_for(img, LT, 640 >> (4 - z), 8 << z)
    todo = []
    for pl in placements:
        u, v, item, k, turn = pl[:5]
        de = pl[5] if len(pl) > 5 else 0.0
        side = _side_of(axis, u, v)
        front = SA.edge_is_front(axis, side, r) if side else True
        if layer == 1 and not front:
            continue
        su, sv = netart.rot_uv(u, v, r)
        todo.append((sv - su, de, su, sv, float(hfn(np.array(u), np.array(v))) + de, item, k, turn))
    for d, de, su, sv, e, item, k, turn in sorted(todo, key=lambda t: (t[0], t[1])):     # back to front, stacks up
        paste_item(cv, org, z, su, sv, e, item, k, r, turn)
    return _crop(cv, org)


def _side_of(axis, u, v):
    if axis == "x":
        return "A" if v < 0.5 else "B"
    return "A" if u < 0.5 else "B"


def place_on_stock(pid, axis, placements, z, r):
    import spbridge_art as SA
    hfn = SA.deck_height_fn(pid, axis)
    f0 = netart.stock_frames(pid, 0)
    f1 = netart.stock_frames(pid, 1)
    a, la = decorate_frame(f0[(z, r)][0], f0[(z, r)][1], z, r, axis, placements, 0, hfn)
    if (z, r) in f1:
        b, lb = decorate_frame(f1[(z, r)][0], f1[(z, r)][1], z, r, axis, placements, 1, hfn)
        cv = Image.new("RGBA", (max(a.width, b.width) + 40, max(a.height, b.height) + 40))
        ox, oy = 20 + max(la[0], lb[0]), 20 + max(la[1], lb[1])
        cv.alpha_composite(a, (ox - la[0], oy - la[1]))
        cv.alpha_composite(b, (ox - lb[0], oy - lb[1]))
        return cv.crop(cv.getbbox())
    return a


# ------------------------------------------------------------------------------------------------- packages

ID0 = 32000                        # grant 32000..32799 (orchestrator, round 12-06 part 4)
BLOCK = 200                        # package k owns ID0 + BLOCK * k .. + 199
FORM0 = 40                         # slot of the first one-piece form inside a block: FORM0 + 3 * piece index + mask - 1
STOCK_RECORD = {"long": (0, 1), "suspension": (2, 3), "arch": (4, 5), "plain": (6, 7)}
MIN_LEN = {"long": 18, "suspension": 10, "arch": 6, "plain": 1}

# railings -> a pale stone balustrade colour: bridgemat's `steel` region of the plain pieces (shared with the
# suspension family: 88 / 87 / 18051 / 11271 / 11265 / 18050), tone keeps every pixel's brightness (the shading).
STONE = {"steel": {"kind": "tone", "colour": (222, 206, 172), "gain": 1.05, "lift": 0.06}}
CONCRETE = {"brick": {"kind": "tone", "colour": (214, 210, 196), "gain": 0.95, "lift": 0.10, "smooth": 0.65}}

A_V, B_V = 0.06, 0.94              # across the deck: where a railing item stands (the railing plane is 0.08 in)


def both_sides(axis, item, k, along=0.5, a=A_V, b=B_V, turn_b=2):
    """-> placements of one item on both railings at `along` (the deck's own axis coordinate)."""
    if axis == "x":
        return [(along, a, item, k, 0), (along, b, item, k, turn_b)]
    return [(a, along, item, k, 0), (b, along, item, k, turn_b)]


# Package slot order and piece slot order NEVER change (ids follow them; a save restores an id whatever its base is).
# piece: (slot, base, axis, recolour, placements)
def _pk_lamps():
    L = ITEMS["pole_lamp"]
    return [
        (0, 87, "x", CONCRETE, both_sides("x", L, 0)),
        (1, 11265, "z", CONCRETE, both_sides("z", L, 0)),
        (2, 18051, "x", CONCRETE, []),
        (3, 18050, "z", CONCRETE, []),
    ]


def _pk_towers():
    G, T = ITEMS["globe_lamp"], ITEMS["clock_tower"]
    return [
        (0, 88, "x", STONE, []),
        (1, 11271, "z", STONE, []),
        (2, 87, "x", STONE, both_sides("x", G, 0)),
        (3, 11265, "z", STONE, both_sides("z", G, 0)),
        (4, 18051, "x", STONE, both_sides("x", T, 2, along=0.70, a=0.02, b=0.98)),
        (5, 18050, "z", STONE, both_sides("z", T, 2, along=0.30, a=0.02, b=0.98)),
    ]


def _pk_statues():
    S_, G = ITEMS["statue"], ITEMS["globe_lamp"]
    return [
        (0, 88, "x", STONE, both_sides("x", G, 0)),
        (1, 11271, "z", STONE, both_sides("z", G, 0)),
        (2, 87, "x", STONE, both_sides("x", S_, 2)),
        (3, 11265, "z", STONE, both_sides("z", S_, 2)),
        (4, 18051, "x", STONE, []),
        (5, 18050, "z", STONE, []),
    ]


def _pk_obelisks():
    O, G = ITEMS["obelisk"], ITEMS["globe_lamp"]
    return [
        (0, 88, "x", STONE, []),
        (1, 11271, "z", STONE, []),
        (2, 87, "x", STONE, both_sides("x", G, 0)),
        (3, 11265, "z", STONE, both_sides("z", G, 0)),
        (4, 18051, "x", STONE, both_sides("x", O, 1, along=0.62, a=0.0, b=1.0)),
        (5, 18050, "z", STONE, both_sides("z", O, 1, along=0.38, a=0.0, b=1.0)),
    ]


PACKAGES = {
    "bridge_deco_lamps": {"block": 0, "family": "long", "pieces": _pk_lamps,
                          "row": {"x": ("R", "D", ["D", "P", "D"], "D", "R")},
                          "name": ("Lamp-lined viaduct", "Viaducto con farolas")},
    "bridge_deco_towers": {"block": 1, "family": "suspension", "pieces": _pk_towers,
                           "row": {"x": ("R", "D", ["P", "D"], "D", "R")},
                           "name": ("Stone bridge with gate towers", "Puente de piedra con torres")},
    "bridge_deco_statues": {"block": 2, "family": "arch", "pieces": _pk_statues,
                            "row": {"x": ("R", "D", ["P", "D"], "D", "R")},
                            "name": ("Memorial bridge with statues", "Puente monumental con estatuas")},
    "bridge_deco_obelisks": {"block": 3, "family": "plain", "pieces": _pk_obelisks,
                             "row": {"x": ("R", "D", ["P", "D"], "D", "R")},
                             "name": ("Stone bridge with obelisks", "Puente de piedra con obeliscos")},
}
DECK = {"x": 88, "z": 11271}
PIER = {"x": 87, "z": 11265}
RAMP = {"x": 18051, "z": 18050}


OW_LANES = {}                      # stream bvdeck: package -> manifest lanes entries of its one-way forms


def piece_id(pack, slot):
    return ID0 + BLOCK * PACKAGES[pack]["block"] + slot


def form_id(pack, slot, mask):
    return ID0 + BLOCK * PACKAGES[pack]["block"] + FORM0 + 3 * slot + (mask - 1)


def _recolour(img, rec, pid, z):
    if not rec:
        return img
    import bridgemat as BM
    return BM.recolour(img, "suspension", {"regions": rec}, pid, z)


def piece_frames(base, axis, rec, placements, mask=0, zooms=range(5)):
    """-> {(layer, z, r): (img, LT)}: the stock frames of `base` (its one-piece form `mask` when mask > 0, built by
    spbridge_art on the stock frames), recoloured, with the placements of the sides that stay closed drawn on."""
    import spbridge_art as SA
    f0 = {k: v for k, v in netart.stock_frames(base, 0).items() if k[0] in zooms}
    f1 = {k: v for k, v in netart.stock_frames(base, 1).items() if k[0] in zooms}
    if mask:
        fr = SA.build_piece(base, axis, mask, f0, f1)
    else:
        fr = {(0, z, r): v for (z, r), v in f0.items()}
        fr.update({(1, z, r): v for (z, r), v in f1.items()})
    keep = [p for p in placements if not (mask & (1 if _side_of(axis, p[0], p[1]) == "A" else 2))]
    hfn = SA.deck_height_fn(base, axis)
    out = {}
    for (layer, z, r), (img, LT) in fr.items():
        img = _recolour(img, rec, base, z)
        if keep:
            img, LT = decorate_frame(img, LT, z, r, axis, keep, layer, hfn)
        out[(layer, z, r)] = (img, LT)
    return out


OW_ID0 = {0: 43920, 1: 43950, 2: 43980, 3: 44010}   # stream bvdeck: grant 43000..44499, per package block, 5 per slot


def ow_id(pack, slot, kind):
    import spbridge_art as SA
    return OW_ID0[PACKAGES[pack]["block"]] + 5 * slot + SA.OW_KINDS.index(kind)


def piece_frames_ow(base, axis, rec, placements, zooms=range(5)):
    """stream bvdeck: {kind: frames} of the boulevard one-way forms (bvoA / bvoB / bvm): the one-piece forms recoloured
    as piece_frames does, the boulevard markings / median laid on (spbridge_art.ow_forms), then the decorations of the
    sides that stay closed."""
    import spbridge_art as SA
    f0 = {k: v for k, v in netart.stock_frames(base, 0).items() if k[0] in zooms}
    f1 = {k: v for k, v in netart.stock_frames(base, 1).items() if k[0] in zooms}
    built = {m: {k: (_recolour(img, rec, base, k[1]), LT) for k, (img, LT) in SA.build_piece(base, axis, m, f0, f1).items()}
             for m in (1, 2, 3)}
    ow = SA.ow_forms(base, axis, built, f0, f1)
    hfn = SA.deck_height_fn(base, axis)
    out = {}
    for kind, mask in (("bvoA", 1), ("bvoB", 2), ("bvm", 3)):
        keep = [p for p in placements if not (mask & (1 if _side_of(axis, p[0], p[1]) == "A" else 2))]
        fr = {}
        for (layer, z, r), (img, LT) in ow[kind].items():
            if keep:
                img, LT = decorate_frame(img, LT, z, r, axis, keep, layer, hfn)
            fr[(layer, z, r)] = (img, LT)
        out[kind] = fr
    return out


def _save(d, frames):
    os.makedirs(d, exist_ok=True)
    anchors = {}
    for (layer, z, r), (img, LT) in sorted(frames.items()):
        name = netart.frame_name(z, r, layer)
        img.save(os.path.join(d, name))
        anchors[name] = [int(LT[0]), int(LT[1])]
    with open(os.path.join(d, "anchors.json"), "w", newline="\n") as fh:
        json.dump(anchors, fh, indent=1)


def build(pack_name, out_root=None, zooms=range(5), forms=True):
    P = PACKAGES[pack_name]
    pack = os.path.join(out_root or os.path.join(HERE, "examples"), pack_name)
    os.makedirs(pack, exist_ok=True)
    en, es = P["name"]
    variants, lines = [], []
    for slot, base, axis, rec, pl in P["pieces"]():
        vid = piece_id(pack_name, slot)
        _save(os.path.join(pack, "art", str(vid)), piece_frames(base, axis, rec, pl, 0, zooms))
        variants.append({"id": vid, "base": base, "network": "ROAD", "name": {"*": en, "ENGLISH": es},
                         "trblkatt": "copy_base", "art": {"from": base, "png_dir": "art/%d" % vid}})
        print("%s %d: base %d along %s, %d items" % (pack_name, vid, base, axis, len(pl)), flush=True)
        if not forms:
            continue
        for mask in (1, 2, 3):
            fid = form_id(pack_name, slot, mask)
            _save(os.path.join(pack, "art", str(fid)), piece_frames(base, axis, rec, pl, mask, zooms))
            variants.append({"id": fid, "base": base, "network": "ROAD",
                             "name": {"*": en + ", one piece with its twin", "ENGLISH": es + ", unido al de al lado"},
                             "trblkatt": "copy_base", "art": {"from": base, "png_dir": "art/%d" % fid}})
            lines.append("spb %d %d %d %s" % (fid, vid, mask, axis))
        import spbridge_art as SA                                  # stream bvdeck: the one-way forms
        ow = piece_frames_ow(base, axis, rec, pl, zooms)
        for kind in SA.OW_KINDS:
            oid = ow_id(pack_name, slot, kind)
            if kind in ow:
                _save(os.path.join(pack, "art", str(oid)), ow[kind])
            src = {"avA": form_id(pack_name, slot, 1), "avB": form_id(pack_name, slot, 2)}.get(kind, oid)
            variants.append({"id": oid, "base": base, "network": "ROAD",
                             "name": {"*": en + ", one piece, one way", "ENGLISH": es + ", unido, sentido único"},
                             "trblkatt": "copy_base", "art": {"from": base, "png_dir": "art/%d" % src}})
            lines.append("spb %d %d %d %s" % (oid, vid, SA.OW_MASK[kind], axis))
            OW_LANES.setdefault(pack_name, []).append(SA.ow_lane_entry(pack, base, axis, kind, oid))
    return pack, variants, lines


# ------------------------------------------------------------------------------------------------- previews

def ids_of(pack_name):
    """-> {(axis, kind): id}: kind D deck, P pier, R ramp; the stock piece when the package keeps it."""
    out = {}
    for slot, base, axis, rec, pl in PACKAGES[pack_name]["pieces"]():
        kind = "D" if base == DECK[axis] else "P" if base == PIER[axis] else "R"
        out[(axis, kind)] = piece_id(pack_name, slot)
    for axis in ("x", "z"):
        out.setdefault((axis, "D"), DECK[axis])
        out.setdefault((axis, "P"), PIER[axis])
        out.setdefault((axis, "R"), RAMP[axis])
    return out


def layout(pack_name, axis, n):
    """-> [(piece id, state)] for n water cells: FUN_1000122a's layout (BRIDGE_TYPES.md 2)."""
    A, B, C, D, E = PACKAGES[pack_name]["row"]["x"]
    ids = ids_of(pack_name)
    C = [(ids[(axis, c)], 0) for c in C]
    k = min(n // len(C), 0x100)
    ac = (n - k * len(C)) >> 1
    row = [(ids[(axis, B)], 0)] * ac + C * k
    row += [(ids[(axis, D)], 0)] * (n - len(row))
    return [(ids[(axis, A)], 2)] + row + [(ids[(axis, E)], 0)]


def base_of(pack_name, pid):
    for slot, base, axis, rec, pl in PACKAGES[pack_name]["pieces"]():
        if piece_id(pack_name, slot) == pid:
            return base
        for m in (1, 2, 3):
            if form_id(pack_name, slot, m) == pid:
                return base
    return pid


def compose_row(pack_name, pack, row, z, r, axis, rows=1, onepiece=None):
    """offline picture of `rows` parallel bridges (spb_preview.compose, ramps lifted); onepiece = bridge_onepiece's
    folder: the rows use the one-piece forms (ours for our pieces, bridge_onepiece's for stock decks)."""
    import spb_preview as SP
    cl = []
    for j in range(rows):
        world = (1 if j > 0 else 0) | (2 if j < rows - 1 else 0)
        for i, (pid, st) in enumerate(row):
            at = [len(row) - 1 - i, j] if axis == "x" else [rows - 1 - j, i]
            base = base_of(pack_name, pid)
            e = SP.ramp_lift(base, axis) if i in (0, len(row) - 1) else 0.0
            show = pid
            if rows > 1 and onepiece:
                m = SP.local_mask(axis, st, world)
                if m:
                    if pid >= ID0:
                        slot = pid - ID0 - BLOCK * PACKAGES[pack_name]["block"]
                        show = form_id(pack_name, slot, m)
                    else:
                        d = SP.variant_dir(onepiece, pid, m)
                        show = int(os.path.basename(d)) if d else pid
            if show >= ID0:
                c = {"at": at, "dir": os.path.join(pack, "art", str(show)), "slot": st, "like": base, "e": e}
            elif show >= 31000:
                c = {"at": at, "dir": os.path.join(onepiece, "art", str(show)), "slot": st, "like": base, "e": e}
            else:
                c = {"at": at, "piece": show, "slot": st, "e": e}
            cl.append(c)
    SP._frames = _frames_anch
    return SP.compose(cl, z, r)


_SRC = {}


def _frames_anch(c, layer=0):
    """spb_preview._frames that also reads layer 1's registration points from anchors.json (our frames are taller
    than the stock ones in both layers)."""
    import spb_preview as SP
    k = (c.get("piece", c.get("dir")), layer)
    if k not in _SRC:
        if "piece" in c:
            _SRC[k] = netart.stock_frames(c["piece"], layer)
        else:
            anc = {}
            p = os.path.join(c["dir"], "anchors.json")
            if os.path.isfile(p):
                anc = json.load(open(p))
            _SRC[k] = {}
            for zz in range(netart.ZOOMS):
                for r in range(netart.ROTS):
                    n = netart.frame_name(zz, r, layer)
                    f = os.path.join(c["dir"], n)
                    if os.path.isfile(f):
                        _SRC[k][(zz, r)] = (Image.open(f).convert("RGBA"), tuple(anc[n]) if n in anc else None)
    return _SRC[k]


def stock_row(fam, axis, n):
    import spb_preview as SP
    return SP.layout_row(fam, axis, n)


def sheet(pack_name, out, z=3, n=None, axis="x", rows=1, views=(0, 1, 2, 3), onepiece=None):
    P = PACKAGES[pack_name]
    fam = P["family"]
    n = n or {"long": 20, "suspension": 12, "arch": 8, "plain": 5}[fam]
    pack = os.path.join(HERE, "examples", pack_name)
    blocks = [[compose_row(pack_name, pack, stock_row(fam, axis, n), z, r, axis, rows, onepiece) for r in views],
              [compose_row(pack_name, pack, layout(pack_name, axis, n), z, r, axis, rows, onepiece) for r in views]]
    import viaduct_art as VA
    VA._grid(blocks, out)


def main(a):
    if len(a) < 2:
        print(__doc__)
        return 2

    def opt(k, d=None):
        return a[a.index(k) + 1] if k in a else d
    zooms = range(5)
    if opt("--zooms"):
        lo, hi = opt("--zooms").split("-")
        zooms = range(int(lo), int(hi) + 1)
    if a[1] == "candidates":
        candidates(a[2], int(opt("--zoom", 3)))
        return 0
    if a[1] == "build":
        names = list(PACKAGES) if len(a) < 3 or a[2] in ("all", "--zooms") else [a[2]]
        for nm in names:
            build_package(nm, zooms, forms="--noforms" not in a)
        return 0
    if a[1] == "sheet":
        sheet(a[2], a[3], int(opt("--zoom", 3)), int(opt("--span", 0)) or None, opt("--axis", "x"),
              int(opt("--rows", 1)), tuple(int(t) for t in opt("--views", "0,1,2,3").split(",")),
              os.path.abspath(opt("--onepiece", os.path.join(HERE, "examples", "bridge_onepiece"))))
        return 0
    print(__doc__)
    return 2


def build_package(pack_name, zooms=range(5), forms=True):
    """art + manifest.json; manifest written by write_manifest."""
    pack, variants, lines = build(pack_name, None, zooms, forms)
    write_manifest(pack_name, pack, variants, lines)


def write_manifest(pack_name, pack, variants, lines):
    import netpack_bridges as NB
    from netmod import paths as P_
    P = PACKAGES[pack_name]
    fam = P["family"]
    stock = NB.parse_bridges(open(os.path.join(P_.Game(netart._ROOT).tiling, "ROAD_GRND_Bridges.txt"), "rb").read())
    bridges = []
    for axis, n in zip(("x", "z"), STOCK_RECORD[fam]):
        A, B, C, D, E = P["row"]["x"]
        ids = ids_of(pack_name)
        rec = {"axis": 0 if axis == "x" else 1, "min_len": MIN_LEN[fam],
               "a": [[ids[(axis, A)], 2]], "b": [[ids[(axis, B)], 0]], "span": [[ids[(axis, c)], 0] for c in C],
               "d": [[ids[(axis, D)], 0]], "e": [[ids[(axis, E)], 0]]}
        bridges.append({"op": "delete", "network": "ROAD", "record": n, "expect": NB.rec_to_manifest(stock[n])})
        bridges.append({"op": "insert", "network": "ROAD", "at": n, "record": rec})
    en, es = P["name"]
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": pack_name,
        "version": "0.1.0",
        "author": "netmod (stream bridgedeco, round 2026-12-06 part 4)",
        "description": "%s: every new road bridge of the %s span band (%s) is built with this look. The game picks a "
                       "Bridges record by span (BRIDGE_TYPES.md 2), so the package replaces that family's two stock "
                       "records with records of the same axis and minLen on its own pieces. The decorations are cut "
                       "out of the game's building and landmark frames (deco_art.py). Pieces behave and save as their "
                       "stock base pieces: a game without the package loads the stock plain bridge pieces. Bridges "
                       "built before the install keep their look. One package per family: excludes bridge_mat_* of "
                       "the same family and bridge_viaduct (netpack refuses a stock record deleted twice). With "
                       "bridge_onepiece's SPB block, parallel bridges draw as one (forms for this package's pieces are "
                       "in it; stock deck cells use bridge_onepiece's own forms). Art built by "
                       "`py -3.12 deco_art.py build %s` from the game's frames (not shipped)."
                       % (en, fam, {"long": "18+ water cells", "suspension": "10..17", "arch": "6..9",
                                    "plain": "1..5"}[fam], pack_name),
        "variants": sorted(variants, key=lambda v: v["id"]),
        "bridges": bridges,
        "onepiece_lines": lines,
    }
    if OW_LANES.get(pack_name):                                    # stream bvdeck
        man["lanes"] = OW_LANES[pack_name]
        man["version"] = "0.2.1"                                  # 0.2.1: stream decknotree
        man["author"] += "; stream bvdeck (round 2026-12-11)"
        man["description"] += (" 0.2.0 (stream bvdeck): one-way forms %d.. (2 lanes each way on an avenue bridge, 3 on a "
                               "boulevard bridge, with the flat boulevard's markings and median) where the land ends "
                               "convert one-way." % OW_ID0[P["block"]])
        man["description"] += " 0.2.1 (stream decknotree, round 2026-12-11, owner: \"don't put trees on avenues on bridges\"): the boulevard middle deck forms are grass only, no trees (the slope cells on land before a bridge keep theirs)."
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("%s: %d variants, %d spb lines, %d bridge edits -> %s" % (pack_name, len(variants), len(lines),
                                                                    len(bridges), pack), flush=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
