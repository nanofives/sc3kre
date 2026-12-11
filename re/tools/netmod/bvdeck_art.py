#!/usr/bin/env python3
r"""bvdeck_art.py - the flat boulevard's markings and median on the one-piece bridge decks (stream bvdeck, round
2026-12-11, owner items 3 and 4).

Owner 2026-12-11: "all these pieces have 2 lanes and lanes without markings, is not matching the flat 3 road avenue
regular" and "3 road avenue on uphill should have trees anyway". The one-piece deck forms (spbridge_art, masks 1 / 2 /
3) draw the AVENUE's cross-section on every row: a solid median-side line at 0.16 of the cell on each row and plain
asphalt between two lines on the middle row. The flat boulevard (package boulevard) draws, per carriageway, a DASHED
divider at 0.12 of the outer row 20700 from its median side (the third lane's), and the middle row 20701 a grass median
between solid lines with two trees in layer 1. This module takes those from the boulevard's own frames:

  outer(img, LT, pid, axis, z, r, side, hfn, land)  outer row of three, `side` (A / B) open towards the middle row:
      the deck's own solid line on the open side (EDGE_LINE band) becomes lane asphalt (the deck's own, taken further
      in), then every pixel where 20700, seen at the same deck point, is white in its divider band takes the white of
      the land line (lanelines.white): same footprint, same dash phase (the land's dashes are world-phased).
  middle(img, LT, pid, axis, z, r, hfn, land)  the middle row: the deck's two median lines go (lane asphalt), then every
      deck-surface pixel whose 20701 point is NOT lane asphalt (the two solid lines, the grass) takes 20701's pixel.
  trees(...) 20701's layer 1 (the median trees), each tree raised by the deck height under its foot. Not used since
      decknotree (2026-12-11, owner: no trees on avenues on bridges): TREES = [False], the deck median is grass only.

Sampling: a deck pixel shows the deck point (lu, lv) of slot r at height e (spbridge_art.deck_point). The land piece's
frame f = (r + k) & 3 shows its local point rot_back((lu, lv), k) at the same tile position (su, sv) at height 0, so
the land pixel is the deck pixel's screen point moved down by e * W / 64 (and by the anchor difference). k turns the
land piece so its median side lies on the deck's open side: 20700 has its median edge at v = 0 of slot 0, 20701 runs
along u; x decks (along u) take k = 0 (side A) / 2 (side B), z decks (along v) k = 1 (A) / 3 (B).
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
import spbridge_art as S  # noqa: E402

LAND_DIR = os.path.join(HERE, "examples", "avenue_bridge", "art")   # 20700 (boulevard outer), 20701 (middle): copies
OUTER_FROM, MIDDLE_FROM = 29, 11204                                  # their manifests' art.from (default anchors)
DIV_BAND = (0.02, 0.22)            # cell fraction from the median edge: 20700's third-lane divider (measured ~0.12)
MID_BAND = (0.13, 0.87)            # middle row: where the median lines and grass come from 20701
MID_ERASE = 0.09                   # the deck's own median lines (c0 +- MEDIAN_D) are erased this far around them

_LAND = {}


def land(pid):
    """-> {(layer, z, r): (RGBA array, (L, T))} of the boulevard piece copy (20700 / 20701)."""
    if pid in _LAND:
        return _LAND[pid]
    d = os.path.join(LAND_DIR, str(pid))
    p = os.path.join(d, "anchors.json")
    anc = {k: tuple(v) for k, v in json.load(open(p)).items() if not k.startswith("_")} if os.path.isfile(p) else {}
    frm = OUTER_FROM if pid == 20700 else MIDDLE_FROM
    out = {}
    for layer in (0, 1):
        st = None
        for z in range(5):
            for r in range(4):
                n = netart.frame_name(z, r, layer)
                f = os.path.join(d, n)
                if not os.path.isfile(f):
                    continue
                if n in anc:
                    LT = anc[n]
                else:
                    if st is None:
                        st = netart.stock_frames(frm, layer)
                    LT = st[(z, r)][1]
                out[(layer, z, r)] = (np.array(Image.open(f).convert("RGBA")).astype(int), tuple(LT))
    _LAND[pid] = out
    return out


def turn(axis, side):
    """k: the land piece turned k quarter turns puts its median side on the deck's `side` (see the docstring)."""
    if axis == "x":
        return 0 if side == "A" else 2
    return 1 if side == "A" else 3


def sample(lp, z, f, su, sv, e=None, layer=0):
    """land piece frames lp, frame f: the pixel at tile point (su, sv) at height e (0 = ground) -> (rgba, ok)."""
    a, LT = lp[(layer, z, f)]
    W = netart.TILE_W[z]
    x = np.floor((su + sv) * W / 2.0 + LT[0]).astype(int)
    y = np.floor((sv - su) * W / 4.0 + LT[1]).astype(int)
    if e is not None:
        y = y - np.floor(e * W / 64.0).astype(int)
    ok = (x >= 0) & (x < a.shape[1]) & (y >= 0) & (y < a.shape[0])
    xi, yi = np.clip(x, 0, a.shape[1] - 1), np.clip(y, 0, a.shape[0] - 1)
    px = a[yi, xi]
    ok &= px[..., 3] > 0
    return px, ok


def _deck(img, LT, axis, z, r, hfn):
    a = np.array(img.convert("RGBA"))
    h, w = a.shape[:2]
    X, Y = S.grid((w, h), LT, z)
    lu, lv = S.deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    su, sv = netart.rot_uv(lu, lv, r)
    return a, lu, lv, c, al, su, sv


def _erase_band(out, ai, c, al, LT, z, r, hfn, axis, lo, hi, step):
    """deck surface pixels (low saturation) with c in [lo, hi] -> the deck's own asphalt `step` across."""
    oi = out.astype(int)
    mx, mn = oi[:, :, :3].max(2), oi[:, :, :3].min(2)
    band = (al > -0.03) & (al < 1.03) & (c >= lo) & (c <= hi) & (oi[:, :, 3] > 0) & (mx - mn < 36)
    ys, xs = np.nonzero(band)
    if len(ys):
        def away(cv_, k):
            return cv_ + step * (1.0 + 0.1 * (k - 1))
        S._fill_asphalt(out, ai, ys, xs, c[ys, xs], al[ys, xs], LT, z, r, hfn, axis, away)
    return len(ys)


def outer(img, LT, pid, axis, z, r, side, hfn):
    """layer 0 of the mask 1 / 2 form (markings painted) -> the boulevard outer row's (open `side` = median side)."""
    import lanelines as LL
    a, lu, lv, c, al, su, sv = _deck(img, LT, axis, z, r, hfn)
    ai = a.astype(int)
    out = a.copy()
    d = c if side == "A" else 1.0 - c                       # distance from the open (median) edge
    sgn = 1.0 if side == "A" else -1.0
    # the deck's solid line on the open side (stock edge line or the one lane_paint drew) -> lane asphalt from further in
    n_er = _erase_band(out, ai, d if side == "A" else d, al, LT, z, r, hfn, axis, S.EDGE_LINE[0], S.EDGE_LINE[1], 0) \
        if False else 0
    oi = out.astype(int)
    mx, mn = oi[:, :, :3].max(2), oi[:, :, :3].min(2)
    band = (al > -0.03) & (al < 1.03) & (d >= S.EDGE_LINE[0]) & (d <= S.EDGE_LINE[1]) & (oi[:, :, 3] > 0) & (mx - mn < 36)
    ys, xs = np.nonzero(band)
    if len(ys):
        def away(cv_, k, sgn=sgn):
            return cv_ + sgn * (S.EDGE_SHIFT + 0.012 * (k - 1))
        S._fill_asphalt(out, ai, ys, xs, c[ys, xs], al[ys, xs], LT, z, r, hfn, axis, away)
        n_er = len(ys)
    # the land divider: 20700 seen at the same deck point (turned so its median side is ours)
    lp = land(20700)
    k = turn(axis, side)
    f = (r + k) & 3
    px, ok = sample(lp, z, f, su, sv)
    white = ok & S._whiteish(px) & (d >= DIV_BAND[0]) & (d <= DIV_BAND[1]) & (al > -0.02) & (al < 1.02)
    surf = S._asphalt(out.astype(int)) | S._whiteish(out.astype(int))
    ys, xs = np.nonzero(white & surf)
    for y, x in zip(ys, xs):
        out[y, x] = LL.white(z, float(lu[y, x]), float(lv[y, x]))
    return Image.fromarray(out, "RGBA"), (n_er, len(ys))


def middle(img, LT, pid, axis, z, r, hfn):
    """layer 0 of the mask 3 form -> the boulevard middle row's: 20701's median lines and grass on the deck."""
    a, lu, lv, c, al, su, sv = _deck(img, LT, axis, z, r, hfn)
    ai = a.astype(int)
    out = a.copy()
    n_er = 0
    c0 = 0.49
    for cl in (c0 - S.MEDIAN_D, c0 + S.MEDIAN_D):           # the deck's own median lines -> lane asphalt
        step = -0.12 if cl < 0.5 else 0.12
        oi = out.astype(int)
        mx, mn = oi[:, :, :3].max(2), oi[:, :, :3].min(2)
        band = (al > -0.03) & (al < 1.03) & (np.abs(c - cl) <= MID_ERASE / 2) & (oi[:, :, 3] > 0) & (mx - mn < 36)
        ys, xs = np.nonzero(band)
        if len(ys):
            def away(cv_, k, step=step):
                return cv_ + step * (1.0 + 0.1 * (k - 1))
            S._fill_asphalt(out, ai, ys, xs, c[ys, xs], al[ys, xs], LT, z, r, hfn, axis, away)
            n_er += len(ys)
    lp = land(20701)
    k = turn(axis, "A")
    f = (r + k) & 3
    px, ok = sample(lp, z, f, su, sv)
    oi = out.astype(int)
    surf = S._asphalt(oi) | S._whiteish(oi)
    take = ok & ~S._asphalt(px) & surf & (c >= MID_BAND[0]) & (c <= MID_BAND[1]) & (al > -0.01) & (al < 1.01)
    out[take] = px[take].astype(np.uint8)
    return Image.fromarray(out, "RGBA"), (n_er, int(take.sum()))


def trees(axis, z, r, hfn, base=None):
    """-> (RGBA image, (L, T)) of 20701's layer 1 at slot r turned for the deck, each tree raised by the deck height
    under its foot, composed over `base` (the form's own layer 1, (img, LT)) when given; None when no tree shows."""
    lp = land(20701)
    k = turn(axis, "A")
    f = (r + k) & 3
    if (1, z, f) not in lp:
        return base
    a, LT1 = lp[(1, z, f)]
    W = netart.TILE_W[z]
    al_ = a[:, :, 3] > 0
    if not al_.any():
        return base
    # trees = connected columns of opaque pixels: split by empty screen columns
    cols = np.nonzero(al_.any(0))[0]
    groups, g = [], [cols[0]]
    for x in cols[1:]:
        if x == g[-1] + 1:
            g.append(x)
        else:
            groups.append(g)
            g = [x]
    groups.append(g)
    pieces = []
    for g in groups:
        x0, x1 = g[0], g[-1] + 1
        sub = np.zeros_like(a)
        sub[:, x0:x1] = a[:, x0:x1]
        ys = np.nonzero((sub[:, :, 3] > 0).any(1))[0]
        foot_y = ys[-1]
        foot_x = 0.5 * (x0 + x1)
        # the foot's ground point: tile coords at e = 0 -> local point of the deck slot r
        X = 2.0 * (foot_x + 0.5 - LT1[0]) / W
        Y = 64.0 * (foot_y + 0.5 - LT1[1]) / W
        # ground: Y = 16 (sv - su), X = su + sv
        sv_ = (X + Y / 16.0) / 2.0
        su_ = X - sv_
        lu, lv = S.rot_back(np.array([su_]), np.array([sv_]), r)
        e = float(hfn(lu, lv)[0])
        pieces.append((sub, int(round(e * W / 64.0))))
    # compose: canvas holding every raised tree (and the base layer 1)
    h, w = a.shape[:2]
    lift = max(p[1] for p in pieces)
    items = [(p[0], LT1[0], LT1[1] + p[1]) for p in pieces]         # (array, anchor L, anchor T) per item
    if base is not None and base[0] is not None:
        b = np.array(base[0].convert("RGBA")).astype(int)
        if (b[:, :, 3] > 0).any():
            items.insert(0, (b, base[1][0], base[1][1]))
    L = max(it[1] for it in items)
    T = max(it[2] for it in items)
    Wc = max(L - it[1] + it[0].shape[1] for it in items)
    Hc = max(T - it[2] + it[0].shape[0] for it in items)
    cv = Image.new("RGBA", (Wc, Hc), (0, 0, 0, 0))
    for arr, l, t in items:
        cv.alpha_composite(Image.fromarray(arr.astype(np.uint8), "RGBA"), (L - l, T - t))
    bb = cv.getbbox()
    if bb is None:
        return base
    cv = cv.crop(bb)
    return cv, (L - bb[0], T - bb[1])


# ------------------------------------------------------------------------------------------ forms and preview

TREES = [False]                    # owner 2026-12-11 "don't put trees on avenues on bridges": deck middle row = grass only
# pieces whose middle form gets grass but no trees (offline sheets 2026-12-10, zoom 3 / 4, 4 views): the towers (the
# trees stood between the legs, in front of the arches) and the arch spans and pylons (the trees grew into the trusses)
NO_TREES = {83, 11275, 11300, 16049, 18057, 18058, 18059, 18060, 18061, 18062, 18063, 18064, 18065, 18066, 18067, 18068}


def bv_forms(pid, axis, f0, f1, base_forms=None):
    """-> {"bvoA": frames, "bvoB": frames, "bvm": frames}, frames = {(layer, z, r): (img, LT)}, from the one-piece
    forms of masks 1 / 2 / 3 (spbridge_art.build_piece, or `base_forms` {mask: frames} when already built)."""
    hfn = S.deck_height_fn(pid, axis)
    bf = base_forms or {}
    out = {}
    for kind, mask in (("bvoA", 1), ("bvoB", 2), ("bvm", 3)):
        fr = bf.get(mask) or S.build_piece(pid, axis, mask, f0, f1)
        bf[mask] = fr
        new = {}
        for (layer, z, r), (img, LT) in fr.items():
            if layer != 0:
                continue
            if kind == "bvm":
                im2, _ = middle(img, LT, pid, axis, z, r, hfn)
            else:
                im2, _ = outer(img, LT, pid, axis, z, r, "A" if mask == 1 else "B", hfn)
            new[(0, z, r)] = (im2, LT)
            l1 = fr.get((1, z, r))
            if kind == "bvm" and TREES[0] and pid not in NO_TREES and l1 is not None:
                t = trees(axis, z, r, hfn, base=l1)
                if t is not None:
                    new[(1, z, r)] = t
            elif l1 is not None:
                new[(1, z, r)] = l1
        out[kind] = new
    return out, bf


def local_mask(axis, st, world):
    lo, hi = world & 1, (world >> 1) & 1
    if st == 0:
        return (lo and 1 or 0) | (hi and 2 or 0) if axis == "x" else (hi and 1 or 0) | (lo and 2 or 0)
    return (hi and 1 or 0) | (lo and 2 or 0) if axis == "x" else (lo and 1 or 0) | (hi and 2 or 0)


def compose_rows(rows, z, r, axis):
    """rows = [[(frames, state, lift)] along the axis] for rows j = 0.. (j = -cross .. +cross) -> RGBA image.
    lift: zoom-3 px the cell's registration stands above the others (ramps, spb_preview.ramp_lift)."""
    W = netart.TILE_W[z]
    items = []
    for j, cells in enumerate(rows):
        for k, (fr, st, lift) in enumerate(cells):
            du, dv = (k, j) if axis == "x" else (j, k)
            ru, rv = S.rot_vec(du, dv, r)
            x, y = netart.project(z, ru, rv)
            y -= lift * W / 64.0
            slot = (st + r) & 3
            items.append((y, x, fr.get((0, z, slot)), fr.get((1, z, slot))))
    items.sort(key=lambda t: (t[0], -t[1]))
    boxes = []
    for y, x, a0, a1 in items:
        for f in (a0, a1):
            if f:
                img, LT = f
                boxes.append((x - LT[0], y - LT[1], x - LT[0] + img.width, y - LT[1] + img.height))
    x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
    x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
    out = Image.new("RGBA", (int(x1 - x0) + 2, int(y1 - y0) + 2), (52, 92, 52, 255))
    for layer in (2, 3):
        for t in items:
            f = t[layer]
            if f:
                img, LT = f
                out.alpha_composite(img.convert("RGBA"), (int(round(t[1] - LT[0] - x0)), int(round(t[0] - LT[1] - y0))))
    return out


def preview(out, fam, axis="x", z=3, views=(0, 1, 2, 3), new=True, span=None):
    """offline 3-row bridge of the family (old forms masks 2/3/1 or the new bvoB/bvm/bvoA), 4 views side by side."""
    lay = (S.RECORDS if axis == "x" else S.RECORDS_Z)[fam]
    cells = [lay[0], lay[1]] + list(lay[2])[: span or len(lay[2])] + [lay[3], lay[4]]
    cache = {}

    def frames_of(pid, st, j):
        world = {0: 2, 1: 3, 2: 1}[j]
        m = local_mask(axis, st, world)
        key = (pid, m)
        if key not in cache:
            f0 = {k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] == z}
            f1 = {k: v for k, v in netart.stock_frames(pid, 1).items() if k[0] == z}
            if new:
                forms, _ = bv_forms(pid, axis, f0, f1)
                fr = forms["bvm"] if m == 3 else forms["bvoA" if m == 1 else "bvoB"]
            else:
                fr = S.build_piece(pid, axis, m, f0, f1)
            cache[key] = fr
        return cache[key]
    ims = []
    for r in views:
        import spb_preview as SP
        rows = [[(frames_of(p, st, j), st, SP.ramp_lift(p, axis) if p in S.RAMPS and p not in (18069, 18070) else 0.0)
                 for p, st in cells] for j in range(3)]
        ims.append(compose_rows(rows, z, r, axis))
    W = sum(i.width for i in ims) + 10 * len(ims)
    H = max(i.height for i in ims)
    sh = Image.new("RGBA", (W, H), (52, 92, 52, 255))
    x = 0
    for i in ims:
        sh.alpha_composite(i, (x, 0))
        x += i.width + 10
    sh.save(out)
    return sh


if __name__ == "__main__":
    a = sys.argv[1:]
    if a and a[0] == "preview":
        preview(a[1], a[2], a[3] if len(a) > 3 else "x", int(a[4]) if len(a) > 4 else 3,
                new="--old" not in a, span=2)
    else:
        print(__doc__)
