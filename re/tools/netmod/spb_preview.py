#!/usr/bin/env python3
r"""spb_preview.py - offline sheets of one-piece parallel road bridges (stream spbridge2, round 2026-12-06 part 4).

Lays out a stock bridge record (spbridge_art.RECORDS / RECORDS_Z, the stock layout rule of FUN_1000122a:
BRIDGE_TYPES.md 2) for 2 or 3 parallel rows, ramps included, and composes it with netart.preview: once with the stock
pieces and once with the package's variants (the mask SPB writes, sc3netmod_spbridge.c spb_local), every view at one
zoom. Rows of the sheet: stock on top, one-piece below; columns: the 4 views.

    py -3.12 spb_preview.py <package dir> <out.png> [--family plain|arch|suspension|long] [--axis x|z]
                            [--rows 2|3] [--span N] [--zoom Z] [--ends N]
--ends N keeps only the first N cells of each row (the ramp end, for close-ups). Default: every family, both axes.
--family rail (stream hwrail1): the rail record (RAIL_GRND_Bridges.txt) and package bridge_onepiece_rail.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
from PIL import Image  # noqa: E402
import netart  # noqa: E402
import spbridge_art as S  # noqa: E402

SPANS = {"plain": 4, "arch": 7, "suspension": 12, "long": 20, "rail": 6}
# stream hwrail1: the rail record per axis (A, B, C, D, E as (piece, state)), RAIL_GRND_Bridges.txt
RAIL_RECORDS = {"x": ((59, 2), (16002, 0), [(90, 0), (16002, 0)], (16002, 0), (59, 0)),
                "z": ((60, 2), (16003, 0), [(16003, 0), (91, 0)], (16003, 0), (60, 0))}


def ramp_lift(pid, axis):
    """zoom-3 px a ramp cell stands above the deck cells' registration (whole altitude units, 8 px each): its high
    end meets the deck (55). The registration vertex is the low corner of 18051 (fit 0..14) and the high corner of
    18050 (fit -2..-16), so 40 px and 56 px."""
    if pid in (59, 60):                            # stream hwrail1: the rail ramps (deck 0.5 +- 16 along, flat decks 58)
        e0, k = S.RAIL_DECK[pid]
        return round((58.0 - max(e0, e0 + k)) / 8.0) * 8.0
    fit = S.fit_deck(pid, axis)
    if not fit:
        return 40.0
    e0, k = fit
    return round((S.DECK_E - max(e0, e0 + k)) / 8.0) * 8.0

BG = (54, 88, 54, 255)


def compose(cells_, z, r, pad=8):
    """netart.preview for one zoom / view, with a per-cell height "e" (zoom-3 px) and layer 0 frames."""
    us = [c["at"][0] for c in cells_]
    vs = [c["at"][1] for c in cells_]
    cu, cv = (min(us) + max(us) + 1) / 2.0, (min(vs) + max(vs) + 1) / 2.0
    W = netart.TILE_W[z]
    placed = []
    for c in cells_:
        u, v = c["at"]
        du, dv = netart._rot_vec(u + 0.5 - cu, v + 0.5 - cv, r)
        placed.append((cu + du - 0.5, cv + dv - 0.5, c, (c.get("slot", 0) + r) % 4))
    placed.sort(key=lambda p: (p[1] - p[0], p[0] + p[1]))
    n = max(max(us) - min(us), max(vs) - min(vs)) + 3
    w = h = int(n * W + 2 * pad)
    img = Image.new("RGBA", (w, h), BG)
    for u2, v2, c, s in placed:
        X, Y = netart.project(z, u2 - min(us) + 1, v2 - min(vs) + 1, c.get("e", 0.0))
        for layer in (0, 1):                       # layer 1 (the front structure) is drawn again over layer 0
            fr = _frames(c, layer)
            if (z, s) not in fr:
                continue
            im, a = fr[(z, s)]
            if a is None:
                a = netart.stock_frames(c["like"], layer)[(z, s)][1]
            img.alpha_composite(im, (int(round(pad + X - a[0])), int(round(h // 2 + Y - a[1] - W / 2))))
    bb = netart._content_box(img, BG)
    if bb:
        img = img.crop((max(0, bb[0] - pad), max(0, bb[1] - pad), min(w, bb[2] + pad), min(h, bb[3] + pad)))
    return img


_SRC = {}


def _frames(c, layer=0):
    k = (c.get("piece", c.get("dir")), layer)
    if k not in _SRC:
        if "piece" in c:
            _SRC[k] = netart.stock_frames(c["piece"], layer)
        elif layer == 0:
            _SRC[k] = netart.load_dir(c["dir"])
        else:
            _SRC[k] = {}
            for zz in range(netart.ZOOMS):
                for r in range(netart.ROTS):
                    f = os.path.join(c["dir"], netart.frame_name(zz, r, 1))
                    if os.path.isfile(f):
                        _SRC[k][(zz, r)] = (Image.open(f).convert("RGBA"), None)
    return _SRC[k]


def layout_row(fam, axis, n):
    """-> [(piece, state)] ramp, B.., C x k, D.., ramp for n water cells (BRIDGE_TYPES.md 2, layout)."""
    A, B, C, D, E = RAIL_RECORDS[axis] if fam == "rail" else (S.RECORDS if axis == "x" else S.RECORDS_Z)[fam]
    k = n // len(C)
    ac = (n - k * len(C)) >> 1
    row = [B] * ac + list(C) * k
    row += [D] * (n - len(row))
    return [A] + row + [E]


def variant_dir(pack, pid, mask):
    if pid in dict(S.RAIL_PIECES):                 # stream hwrail1
        idx = [p for p, _ in S.RAIL_PIECES].index(pid)
        d = os.path.join(pack, "art", str(S.rail_variant_id(idx, mask)))
        return d if os.path.isdir(d) else None
    for idx, (p, axis, fam) in enumerate(S.art_pieces()):
        if p == pid:
            d = os.path.join(pack, "art", str(S.variant_id(idx, mask)))
            return d if os.path.isdir(d) else None
    return None


def local_mask(axis, st, world):
    lo, hi = world & 1, (world >> 1) & 1
    if st == 0:
        return (lo | hi << 1) if axis == "x" else (hi | lo << 1)
    if st == 2:
        return (hi | lo << 1) if axis == "x" else (lo | hi << 1)
    return 0


def cells(pack, fam, axis, rows, n, ends=None, onepiece=True):
    row = layout_row(fam, axis, n)
    if ends:
        row = row[:ends]
    out = []
    for j in range(rows):
        world = (1 if j > 0 else 0) | (2 if j < rows - 1 else 0)
        for i, (pid, st) in enumerate(row):
            # local u runs against world x (lane frame u = 1 - x / 256, NET_ART.md 11), v with world z
            at = [len(row) - 1 - i, j] if axis == "x" else [rows - 1 - j, i]
            e = ramp_lift(pid, axis) if i == 0 or (i == len(row) - 1 and not ends) else 0.0
            c = {"at": at, "piece": pid, "slot": st, "e": e}
            if onepiece and pack:
                m = local_mask(axis, st, world)
                d = variant_dir(pack, pid, m) if m else None
                if d:
                    c = {"at": at, "dir": d, "slot": st, "like": pid, "e": e}
            out.append(c)
    return out


def sheet(pack, out, fams, axes, rows, span, zoom, ends):
    blocks = []
    for fam in fams:
        for axis in axes:
            n = span or SPANS[fam]
            pair = []
            for one in (False, True):
                cl = cells(pack, fam, axis, rows, n, ends, one)
                pair.append([compose(cl, zoom, r) for r in range(4)])
            blocks.append(pair)
    cw = max(im.width for b in blocks for p in b for im in p)
    ch = max(im.height for b in blocks for p in b for im in p)
    img = Image.new("RGB", (4 * cw + 12, len(blocks) * (2 * ch + 4) + 8 * len(blocks)), (20, 20, 20))
    y = 0
    for b in blocks:
        for p in b:
            for r, im in enumerate(p):
                img.paste(im.convert("RGB"), (r * (cw + 4), y))
            y += ch + 2
        y += 10
    img.save(out)
    print("sheet ->", out, img.size)


def main(a):
    if len(a) < 3:
        print(__doc__)
        return 2

    def opt(k, d=None):
        return a[a.index(k) + 1] if k in a else d
    pack, out = os.path.abspath(a[1]), a[2]
    fams = [opt("--family")] if opt("--family") else ["plain", "arch", "suspension", "long"]
    axes = [opt("--axis")] if opt("--axis") else ["x", "z"]
    sheet(pack, out, fams, axes, int(opt("--rows", 2)), int(opt("--span", 0)) or None, int(opt("--zoom", 3)),
          int(opt("--ends", 0)) or None)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
