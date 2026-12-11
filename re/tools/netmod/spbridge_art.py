#!/usr/bin/env python3
r"""spbridge_art.py - art of the one-piece parallel road bridges (stream spbridge, round 2026-12-06 part 3).

Two (or three) stock road bridges built side by side, one per avenue / boulevard row, draw as separate bridges: each
row has its own railings, tower legs, arch trusses and cables on both of its sides. sc3netmod's SPB block
(sc3netmod_spbridge.c) writes a variant of each deck piece whose side towards a parallel twin is OPEN: the railing,
tower leg, truss and cables standing on that edge are taken out, and what they hid (the deck, the cross beams of a
tower) is drawn on, so the rows read as one deck. Everything that spans the cell (deck, cross beams, piers under the
deck) stays, and the twin's own cross beams continue it.

Geometry (re/analysis/NET_ART.md 2): a pixel (x, y) relative to the registration point shows some point of the line
    u + v = 2x / W,   e = 16 (2v - 2x / W) - 64 y / W         (slot coordinates, e in zoom-3 px, W = 8 << zoom)
so a pixel belongs to the SLAB of an edge (the cells within `t` of that edge, from the deck down by DECK_DROP up to
the sky) when that line passes through it. Deck height: every road deck piece's car lanes run at y = 1806 (lanekit
describe, 7.05 altitude units = 56.4 zoom-3 px); ramps from their lanes, linearly along the deck.

Per frame and layer (each layer has its own registration point):
  open edge in FRONT in that slot (its slab hides the deck behind it): slab pixels take the frame's own pixel
      `k * d` further in across the deck (k = 1..4, first source outside every slab; a transparent source stays
      transparent). Across the deck a deck piece repeats, and the shift is a pure screen translation at every height,
      so the deck, its lane paint and the cross beams continue under where the railing / leg stood.
  open edge at the BACK in that slot (nothing of this cell is behind it): slab pixels become transparent (the twin
      behind shows), except in the piece's beam bands (cross members in front of the edge), which are refilled as
      above.
Ramps, curb pieces and long suspension decks (0.2.0, stream spbridge2): ramp_open_frames, one source (the frame's own
lane asphalt), see re/analysis/BRIDGE_TYPES.md 5.1; long-family frames also go through despeckle / tower_deck_restore.
Variants: per base piece, mask 1 = local side A open (the edge v = 0 of a deck along u / u = 0 of a deck along v, in
slot 0), 2 = side B, 3 = both (the middle row of a boulevard). Which world side that is depends on the cell's state;
the SPB block picks (sc3netmod_spbridge.c, spb_local_side).

    py -3.12 spbridge_art.py build <package dir>          # art/<id>/, manifest variants + lines (ids 31000..)
    py -3.12 spbridge_art.py sheet <out.png> [--zoom 3]   # stock pair vs one-piece pair, every family, 4 views
    py -3.12 spbridge_art.py build <package dir> --net rail   # stream hwrail1: rail bridges (bridge_onepiece_rail)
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

ID0 = 31000                        # grant asked 2026-12-07 (stream spbridge): 31000..31199
DECK_E = 55.0                      # zoom-3 px: deck paint height (yellow line fit 54..55.5 at zooms 3 / 4); lanes: 1806/32 = 56.4
LANE_OFF = 1806 / 32.0 - DECK_E     # car lanes ride this far above the deck paint
DECK_DROP = 4.0                    # slab starts this far below the deck surface (railing foot, deck edge)

# Bridges records (ROAD_GRND_Bridges.txt, netcat tables): family -> axis -> pieces (A/E ramps, B/D, C span)
FAMILIES = {
    "plain": {"x": [18051, 88, 87], "z": [18050, 11271, 11265]},
    "suspension": {"x": [18051, 88, 11268, 11269, 83, 82, 81], "z": [18050, 11271, 11270, 11272, 11275, 11274, 11273]},
    "arch": {"x": [18052, 18069, 18067, 18065, 18063, 18061, 18059, 18057],
             "z": [18053, 18070, 18058, 18060, 18062, 18064, 18066, 18068]},
    "long": {"x": [16067, 11266, 11304, 11303, 11302, 11301, 11300],
             "z": [16070, 16048, 16053, 16052, 16051, 16050, 16049]},
}
# record layouts along x (A, B, C..., D, E as (piece, state)); along z the same with the z pieces
RECORDS = {
    "plain": ((18051, 2), (88, 0), [(87, 0), (88, 0)], (88, 0), (18051, 0)),
    "arch": ((18052, 2), (18069, 0), [(18067, 0), (18065, 0), (18063, 0), (18061, 0), (18059, 0), (18057, 0)],
             (18069, 0), (18052, 0)),
    "suspension": ((18051, 2), (88, 0), [(11268, 0), (11269, 0), (83, 0), (82, 0), (81, 0)], (88, 0), (18051, 0)),
    "long": ((16067, 2), (11266, 0), [(11304, 2), (11303, 2), (11302, 2), (11301, 2), (11300, 2), (11301, 0),
                                       (11302, 0), (11303, 0), (11304, 0)], (11266, 0), (16067, 0)),
}
RECORDS_Z = {
    "plain": ((18050, 2), (11271, 0), [(11271, 0), (11265, 0)], (11271, 0), (18050, 0)),
    "arch": ((18053, 2), (18070, 0), [(18058, 0), (18060, 0), (18062, 0), (18064, 0), (18066, 0), (18068, 0)],
             (18070, 0), (18053, 0)),
    "suspension": ((18050, 2), (11271, 0), [(11270, 0), (11272, 0), (11275, 0), (11274, 0), (11273, 0)], (11271, 0),
                   (18050, 0)),
    "long": ((16070, 2), (16048, 0), [(16053, 0), (16052, 0), (16051, 0), (16050, 0), (16049, 0), (16050, 2),
                                       (16051, 2), (16052, 2), (16053, 2)], (16048, 2), (16070, 0)),
}
SLAB_T = 0.16                      # slab depth across the deck (cell fraction)
SHIFT_D = 0.20                     # fill step across the deck (cell fraction)
BEAMS = {}                         # piece -> [(e0, e1)] zoom-3 px above the ground vertex: cross members (filled)


def piece_list():
    seen, out = set(), []
    for fam in ("plain", "suspension", "arch", "long"):
        for axis in ("x", "z"):
            for p in FAMILIES[fam][axis]:
                if p not in seen:
                    seen.add(p)
                    out.append((p, axis, fam))
    return out


def fam_of(pid):
    for fam in FAMILIES:
        for axis in ("x", "z"):
            if pid in FAMILIES[fam][axis]:
                return fam
    return None


def variant_id(index, mask):
    return ID0 + index * 3 + (mask - 1)


_LANE_E = {}


def deck_e(pid):
    """-> (e at the deck's u/v = 0 end, e at the = 1 end) along the deck axis, zoom-3 px; from the piece's car lanes."""
    if pid in _LANE_E:
        return _LANE_E[pid]
    import subprocess
    out = subprocess.run([sys.executable, "-B", "-m", "netmod.lanekit", "describe", str(pid)], cwd=os.path.join(HERE, ".."),
                         capture_output=True, text=True).stdout
    try:
        d = json.loads(out)
    except ValueError:
        _LANE_E[pid] = (DECK_E, DECK_E)
        return _LANE_E[pid]
    pts = []
    for ln in d.get("vehicle", {}).get("lanes", []):
        for p in (ln["from"], ln["to"]):
            if len(p) == 3:
                pts.append((p[0], p[2], p[1]))
            else:
                pts.append((p[0], p[1], 0))
    _LANE_E[pid] = pts
    return pts


_FIT = {}


def fit_deck(pid, axis, z=4):
    """-> (e0, k): deck height e = e0 + k * along (zoom-3 px), fitted on the stock frames: the deck's centre line
    (across = 0.5, along 0.1..0.9) projected into the four slots of zoom z must land on the yellow centre paint.
    Measured 2026-12-07: flat decks 55 + 0 (88, 11268, 83, 18063, 11302, 11271 ...); ramp 18051 0 + 16 u, 18050
    0 - 16 v (their lanes are relative to another altitude, so lanes cannot give it). None when no paint is found."""
    if pid in _FIT:
        return _FIT[pid]
    W = netart.TILE_W[z]
    f0 = netart.stock_frames(pid, 0)
    yl = []
    for r in range(4):
        if (z, r) not in f0:
            continue
        im, LT = f0[(z, r)]
        a = np.array(im.convert("RGBA")).astype(int)
        yl.append(((a[:, :, 0] > 150) & (a[:, :, 1] > 110) & (a[:, :, 2] < 90) & (a[:, :, 3] > 0), LT, r))
    al = np.linspace(0.1, 0.9, 60)
    best = (0, None)
    for e0 in np.arange(-40.0, 80.0, 1.0):
        for k in np.arange(-40.0, 41.0, 2.0):
            hits = 0
            lu, lv = (al, 0.5 + 0 * al) if axis == "x" else (0.5 + 0 * al, al)
            e = e0 + k * al
            for m, LT, r in yl:
                su, sv = netart.rot_uv(lu, lv, r)
                x = np.floor((su + sv) * W / 2 + LT[0]).astype(int)
                y = np.floor((sv - su) * W / 4 - e * W / 64 + LT[1]).astype(int)
                ok = (x >= 0) & (x < m.shape[1]) & (y >= 0) & (y < m.shape[0])
                hits += int(m[y[ok], x[ok]].sum())
            if hits > best[0]:
                best = (hits, (float(e0), float(k)))
    _FIT[pid] = best[1] if best[0] >= 40 else None
    return _FIT[pid]


def deck_height_fn(pid, axis):
    fit = fit_deck(pid, axis)
    if fit is not None:
        e0, k = fit
        if axis == "x":
            return lambda u, v: e0 + k * np.asarray(u, float)
        return lambda u, v: e0 + k * np.asarray(v, float)
    return deck_height_lanes(pid, axis)


def deck_height_lanes(pid, axis):
    """-> f(u, v) local slot-0 coords -> deck e (zoom-3 px). Lane frame: u = 1 - x/256, v = z/256 (NET_ART 11)."""
    pts = deck_e(pid)
    if isinstance(pts, tuple):
        return lambda u, v: np.full(np.shape(u), DECK_E)
    # height as a linear function of the along-deck coordinate
    if axis == "x":                                  # deck along u: lanes vary in lane-x
        a = [(1.0 - x / 256.0, y / 32.0 - LANE_OFF) for x, z, y in pts]
    else:
        a = [(z / 256.0, y / 32.0 - LANE_OFF) for x, z, y in pts]
    a.sort()
    s0, e0 = a[0]
    s1, e1 = a[-1]
    if abs(s1 - s0) < 1e-6:
        return lambda u, v: np.full(np.shape(u), e0)
    k = (e1 - e0) / (s1 - s0)
    if axis == "x":
        return lambda u, v: e0 + k * (u - s0)
    return lambda u, v: e0 + k * (v - s0)


def rot_back(u, v, r):
    """slot-r tile coords -> local slot-0 coords (inverse of netart.rot_uv)."""
    for _ in range(r % 4):
        u, v = 1.0 - v, u
    return u, v


def rot_vec(du, dv, r):
    for _ in range(r % 4):
        du, dv = dv, -du
    return du, dv


def side_edge(axis, side):
    """local slab of a side: (coordinate name, lo, hi) and the inward unit vector (du, dv)."""
    if axis == "x":
        return ("v", -0.06, SLAB_T, (0.0, 1.0)) if side == "A" else ("v", 1.0 - SLAB_T, 1.06, (0.0, -1.0))
    return ("u", -0.06, SLAB_T, (1.0, 0.0)) if side == "A" else ("u", 1.0 - SLAB_T, 1.06, (-1.0, 0.0))


def edge_is_front(axis, side, r):
    """is the side's edge one of the two front edges (v' = 1 SE, u' = 0 SW) in slot r?"""
    if axis == "x":
        m = (0.5, 0.0) if side == "A" else (0.5, 1.0)
    else:
        m = (0.0, 0.5) if side == "A" else (1.0, 0.5)
    u, v = netart.rot_uv(m[0], m[1], r)
    return v > 0.9 or u < 0.1


def line_on_plane(X, Y, r, coord, cval):
    """pixel lines (slot-r coords, arrays X = 2x/W, Y = 64y/W) meeting the local plane coord = cval -> (lu, lv, e)."""
    # (u', v') = (X - t, t); local = rot_back(u', v', r) is affine in t: solve at t = 0 and t = 1
    lu0, lv0 = rot_back(X, 0.0 * X, r)
    lu1, lv1 = rot_back(X - 1.0, 1.0 + 0.0 * X, r)
    c0, c1 = (lv0, lv1) if coord == "v" else (lu0, lu1)
    t = (cval - c0) / (c1 - c0)
    lu, lv = lu0 + (lu1 - lu0) * t, lv0 + (lv1 - lv0) * t
    e = 16.0 * (2.0 * t - X) - Y
    return lu, lv, e


def grid(size, LT, z):
    W = netart.TILE_W[z]
    w, h = size
    L, T = LT
    px = (np.arange(w) + 0.5 - L)[None, :].repeat(h, 0)
    py = (np.arange(h) + 0.5 - T)[:, None].repeat(w, 1)
    return 2.0 * px / W, 64.0 * py / W


_INSET = [0.08]                    # the current piece's railing plane, cell fraction in from its edge (fit_inset)


def side_plane(axis, side):
    coord, lo, hi, inward = side_edge(axis, side)
    return coord, (_INSET[0] if side == "A" else 1.0 - _INSET[0]), inward


def fit_inset(pid, axis, fr0, fr1, z=4):
    """the plane the side structures stand on, cell fraction in from the edge: layer 1 of slot r + 2 (that side seen
    from the front) put on a candidate plane and projected into slot r (the same side from behind) must land on pixels
    of the same colour. Median over the four slots. Measured 2026-12-07: 0.08 plain / suspension, 0.16 long, 0.18 arch."""
    W = netart.TILE_W[z]
    picks = []
    for r in range(4):
        if (z, r) not in fr0 or (z, (r + 2) & 3) not in fr1:
            continue
        front = [sd for sd in ("A", "B") if edge_is_front(axis, sd, r)][0]
        back = "B" if front == "A" else "A"
        im0, (L0, T0) = fr0[(z, r)]
        a0 = np.array(im0.convert("RGBA")).astype(int)
        im1, (L1, T1) = fr1[(z, (r + 2) & 3)]
        a1 = np.array(im1.convert("RGBA")).astype(int)
        ys, xs = np.nonzero(a1[:, :, 3] > 0)
        if not len(ys):
            continue
        coord = side_edge(axis, back)[0]
        best = None
        for d in np.arange(0.0, 0.26, 0.02):
            cval = d if back == "A" else 1.0 - d
            X, Y = 2.0 * (xs + 0.5 - L1) / W, 64.0 * (ys + 0.5 - T1) / W
            lu, lv, e = line_on_plane(X, Y, (r + 2) & 3, coord, cval)
            su, sv = netart.rot_uv(lu, lv, r)
            xi = np.floor((su + sv) * W / 2.0 + L0).astype(int)
            yi = np.floor((sv - su) * W / 4.0 - e * W / 64.0 + T0).astype(int)
            ok = (xi >= 0) & (xi < a0.shape[1]) & (yi >= 0) & (yi < a0.shape[0])
            if not ok.any():
                continue
            dst, src = a0[yi[ok], xi[ok]], a1[ys[ok], xs[ok]]
            op = dst[:, 3] > 0
            err = np.abs(dst[op, :3] - src[op, :3]).sum(1).mean() if op.any() else 999.0
            score = err + 300.0 * (1.0 - op.mean())
            if best is None or score < best[0]:
                best = (score, d)
        if best:
            picks.append(best[1])
    return float(np.median(picks)) if picks else 0.08


def near_mask(f0, f1, dilate=1):
    """layer-1 footprint (the front structure) in layer-0 pixel coords."""
    (im0, (L0, T0)), (im1, (L1, T1)) = f0, f1
    a1 = np.array(im1.convert("RGBA"))[:, :, 3] > 0
    m = np.zeros((im0.height, im0.width), bool)
    ys, xs = np.nonzero(a1)
    X = xs - L1 + L0
    Y = ys - T1 + T0
    ok = (X >= 0) & (X < im0.width) & (Y >= 0) & (Y < im0.height)
    m[Y[ok], X[ok]] = True
    return dil(m, dilate)


def dil(m, n):
    for _ in range(n):
        g = m.copy()
        g[1:, :] |= m[:-1, :]
        g[:-1, :] |= m[1:, :]
        g[:, 1:] |= m[:, :-1]
        g[:, :-1] |= m[:, 1:]
        m = g
    return m


KEEP_LEGS = {83, 11275, 18057, 18058}     # towers / pylons whose leg on the open side stays (a central pier)
# arch spans: the inner truss goes only up to this height above the deck (zoom-3 px); above it the arch tops and the
# lateral bracing stay, and with the twin's they read as one canopy across both decks
CAP = {p: float(os.environ.get("SPB_ARCH_CAP", "20")) for p in (18059, 18061, 18063, 18065, 18067,
                                                                 18060, 18062, 18064, 18066, 18068)}
CONSIST_TOL = 150                          # sum of |RGB| differences: same surface seen from two slots
_DEBUG = []


def side_pixels(fa0, fa1, fb0, z, ra, axis, side, hfn, pid):
    """layer-1 pixels of slot ra (where `side` is in front) that belong to the side's plane: put on the plane and
    projected into slot ra + 2 (the side from behind) they land on a pixel of the same colour; a cross member in layer
    1 lands elsewhere and fails. For KEEP_LEGS pieces the tall columns (legs, pylons) are left out.
    -> (xs, ys, along, e) of the pixels kept, in fa1's own pixel coords."""
    W = netart.TILE_W[z]
    im1, (L1, T1) = fa1
    a1 = np.array(im1.convert("RGBA")).astype(int)
    imb, (Lb, Tb) = fb0
    b = np.array(imb.convert("RGBA")).astype(int)
    ys, xs = np.nonzero(a1[:, :, 3] > 0)
    coord, cval, _ = side_plane(axis, side)
    X, Y = 2.0 * (xs + 0.5 - L1) / W, 64.0 * (ys + 0.5 - T1) / W
    lu, lv, e = line_on_plane(X, Y, ra, coord, cval)
    along = lu if coord == "v" else lv
    su, sv = netart.rot_uv(lu, lv, (ra + 2) & 3)
    xi = np.floor((su + sv) * W / 2.0 + Lb).astype(int)
    yi = np.floor((sv - su) * W / 4.0 - e * W / 64.0 + Tb).astype(int)
    inb = (xi >= 0) & (xi < b.shape[1]) & (yi >= 0) & (yi < b.shape[0])
    xc, yc = np.clip(xi, 0, b.shape[1] - 1), np.clip(yi, 0, b.shape[0] - 1)
    best = np.full(len(xs), 9999)
    for dy in (-1, 0, 1):                  # a pixel of slack: the two views are rasterised apart
        for dx in (-1, 0, 1):
            x2, y2 = np.clip(xc + dx, 0, b.shape[1] - 1), np.clip(yc + dy, 0, b.shape[0] - 1)
            d = np.abs(b[y2, x2, :3] - a1[ys, xs, :3]).sum(1)
            d = np.where(b[y2, x2, 3] > 0, d, 9999)
            best = np.minimum(best, d)
    ed = hfn(lu, lv)
    rail = (e >= ed - DECK_DROP) & (e <= ed + RAIL_E)
    keep = inb & ((best < CONSIST_TOL) | rail) & (e >= ed - DECK_DROP)
    if pid in CAP:
        keep &= e <= ed + CAP[pid]
    if pid in KEEP_LEGS:
        tall = keep & (e > ed + RAIL_E + 6)
        bins = np.zeros(60, bool)
        if tall.any():
            bins[np.clip(((along[tall] + 0.1) * 50).astype(int), 0, 59)] = True
            for _ in range(2):
                bins[1:] |= bins[:-1].copy()
                bins[:-1] |= bins[1:].copy()
        col = bins[np.clip(((along + 0.1) * 50).astype(int), 0, 59)]
        keep &= ~col
    _DEBUG.append((pid, z, ra, side, int(keep.sum()), len(xs)))
    return xs[keep], ys[keep], along[keep], e[keep]


def near_struct(f0, fa1, fb0, z, r, axis, side, hfn, pid, dilate=2):
    """the front side's structure in layer-0 coords of slot r."""
    (im0, (L0, T0)), (_, (L1, T1)) = f0, fa1
    xs, ys, _, _ = side_pixels(f0, fa1, fb0, z, r, axis, side, hfn, pid)
    m = np.zeros((im0.height, im0.width), bool)
    X, Y = xs - L1 + L0, ys - T1 + T0
    ok = (X >= 0) & (X < im0.width) & (Y >= 0) & (Y < im0.height)
    m[Y[ok], X[ok]] = True
    return dil(m, dilate)


def far_mask(f0, f1_back, z, r, axis, side, dilate=1, hfn=None, pid=0, fr0=None):
    """the side's structure as layer 1 of slot r + 2 shows it (from the front), moved to slot r, where that side is at
    the back: each kept layer-1 pixel (side_pixels) is put on the side's plane, then projected into slot r.
    -> (mask, e) in layer-0 coords."""
    (im0, (L0, T0)), (im1, (L1, T1)) = f0, f1_back
    W = netart.TILE_W[z]
    coord, cval, _ = side_plane(axis, side)
    if hfn is not None:
        xs, ys, _, _ = side_pixels(fr0[(z, (r + 2) & 3)], f1_back, f0, z, (r + 2) & 3, axis, side, hfn, pid)
    else:
        ys, xs = np.nonzero(np.array(im1.convert("RGBA"))[:, :, 3] > 0)
    h, w = im0.height, im0.width
    m = np.zeros((h, w), bool)
    em = np.full((h, w), -1e9)
    for oy in (0.25, 0.75):
        for ox in (0.25, 0.75):
            X = 2.0 * (xs + ox - L1) / W
            Y = 64.0 * (ys + oy - T1) / W
            lu, lv, e = line_on_plane(X, Y, (r + 2) & 3, coord, cval)
            su, sv = netart.rot_uv(lu, lv, r)
            x = (su + sv) * W / 2.0 + L0
            y = (sv - su) * W / 4.0 - e * W / 64.0 + T0
            xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
            ok = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
            m[yi[ok], xi[ok]] = True
            np.maximum.at(em, (yi[ok], xi[ok]), e[ok])
    m2 = dil(m, dilate)
    for _ in range(dilate):
        g = em.copy()
        g[1:, :] = np.maximum(g[1:, :], em[:-1, :])
        g[:-1, :] = np.maximum(g[:-1, :], em[1:, :])
        g[:, 1:] = np.maximum(g[:, 1:], em[:, :-1])
        g[:, :-1] = np.maximum(g[:, :-1], em[:, 1:])
        em = g
    return m2, em


BEAM_MIN = 20.0                    # zoom-3 px above the deck: lowest cross member refilled by the shift
RAIL_E = 12.0                      # zoom-3 px above the deck: up to here a back-side pixel is railing (no refill)


def shift_fill(a, want, blocked, sx, sy, kmax=5):
    """want pixels take a[P + k (sx, sy)], first k whose source is not blocked; a source off the sprite = transparent."""
    h, w = a.shape[:2]
    res = np.zeros((h, w, 4), np.uint8)
    ys, xs = np.nonzero(want)
    done = np.zeros(len(ys), bool)
    for k in range(1, kmax + 1):
        sxk = np.rint(xs + sx * k).astype(int)
        syk = np.rint(ys + sy * k).astype(int)
        inb = (sxk >= 0) & (sxk < w) & (syk >= 0) & (syk < h)
        sxc, syc = np.clip(sxk, 0, w - 1), np.clip(syk, 0, h - 1)
        take = ~done & inb & ~blocked[syc, sxc]
        res[ys[take], xs[take]] = a[syc[take], sxc[take]]
        done |= take | (~done & ~inb)
    return res


def opposite_fill(a, want, LT, z, r, axis, side, hfn, b, LTb, blocked_b):
    """deck-level pixels of `want` take the same deck point as the frame turned 180 degrees (slot r + 2) shows it:
    there this strip is at the back, in view, not behind the railing. Its pixel: the pixel's line meets the deck plane
    inside the cell at (lu, lv) -> that point in slot r + 2 -> its pixel in b (layer 0 of slot r + 2), when opaque and
    in no structure mask of that frame. The open edge's own railing foot is skipped (the point is held 0.05 inside).
    -> (pixels, which took one)."""
    W = netart.TILE_W[z]
    h, w = a.shape[:2]
    hb, wb = b.shape[:2]
    X, Y = grid((w, h), LT, z)
    res = np.zeros((h, w, 4), np.uint8)
    ok = np.zeros((h, w), bool)
    ys, xs = np.nonzero(want)
    if not len(ys):
        return res, ok
    Xs, Ys = X[ys, xs], Y[ys, xs]
    ed = np.full(len(ys), DECK_E)
    for _ in range(20):                    # a sloped deck (ramps): settle on the plane
        sv = (Xs + (Ys + ed) / 16.0) / 2.0
        su = Xs - sv
        lu, lv = rot_back(su, sv, r)
        ed = hfn(lu, lv)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv                 # along the deck: only the cell itself (no deck past its ends)
    inside = (al > -0.01) & (al < 1.01) & (c > -0.15) & (c < 1.15)              # across the deck: a line that meets the deck plane behind the OTHER
    lim_far = _INSET[0] + 0.04                 # side's railing does not show the deck (sky or that railing)
    inside &= (c > lim_far) if side == "B" else (c < 1.0 - lim_far)
    done = ~inside
    for back in DECK_CLAMP:                # the railing stands inside the edge: past it the deck is never in view
        lim = 1.0 - _INSET[0] - back
        # along the deck the end faces / end posts of the turned frame are skipped too (the deck repeats along it)
        cu, cv = ((np.clip(lu, 0.06, 0.94), np.clip(lv, 1.0 - lim, lim)) if axis == "x"
                  else (np.clip(lu, 1.0 - lim, lim), np.clip(lv, 0.06, 0.94)))
        e2 = hfn(cu, cv)
        tu, tv = netart.rot_uv(cu, cv, (r + 2) & 3)
        x = (tu + tv) * W / 2.0 + LTb[0]
        y = (tv - tu) * W / 4.0 - e2 * W / 64.0 + LTb[1]
        xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
        inb = (xi >= 0) & (xi < wb) & (yi >= 0) & (yi < hb)
        xc, yc = np.clip(xi, 0, wb - 1), np.clip(yi, 0, hb - 1)
        good = ~done & inb & ~blocked_b[yc, xc] & (b[yc, xc, 3] > 0)
        res[ys[good], xs[good]] = b[yc[good], xc[good]]
        ok[ys[good], xs[good]] = True
        done |= good
    return res, ok


DECK_CLAMP = (0.12, 0.18, 0.24)            # source held this far inside the railing plane, tried in turn
FAR_KEEP = 1.5                             # zoom-3 px: a back-side pixel at or below the deck + this stays (the ledge)


MIRROR_STEPS = (0.0, 0.03, 0.06, 0.09, 0.12, 0.16)


def rail_volume(size, LT, z, r, axis, side, hfn, lo=None):
    """pixels whose line meets the side's edge plane between the deck - DECK_DROP and the deck + RAIL_E, inside the
    cell along the deck: the railing (and what it hides) on that edge, posts at the cell ends included."""
    X, Y = grid(size, LT, z)
    coord, cval, _ = side_plane(axis, side)
    lu, lv, e = line_on_plane(X, Y, r, coord, cval)
    ed = hfn(lu, lv)
    along = lu if coord == "v" else lv
    lo = -DECK_DROP if lo is None else lo
    return (along > -0.04) & (along < 1.04) & (e >= ed + lo) & (e <= ed + RAIL_E)


def shade_match(a, LT, r, b, LTb, rb, z, axis, hfn, blk_a, blk_b):
    """per-channel gain that makes frame b's deck look like frame a's (the slots are lit differently): median ratio
    over deck points (across 0.1..0.9, along 0.15..0.85) seen in both frames."""
    W = netart.TILE_W[z]
    cs, als = np.meshgrid(np.linspace(0.1, 0.9, 33), np.linspace(0.15, 0.85, 33))
    cs, als = cs.ravel(), als.ravel()
    lu, lv = (als, cs) if axis == "x" else (cs, als)
    e = hfn(lu, lv)
    pts = []
    for arr, L, slot, blk in ((a, LT, r, blk_a), (b, LTb, rb, blk_b)):
        tu, tv = netart.rot_uv(lu, lv, slot)
        xi = np.floor((tu + tv) * W / 2.0 + L[0]).astype(int)
        yi = np.floor((tv - tu) * W / 4.0 - e * W / 64.0 + L[1]).astype(int)
        ok = (xi >= 0) & (xi < arr.shape[1]) & (yi >= 0) & (yi < arr.shape[0])
        xc, yc = np.clip(xi, 0, arr.shape[1] - 1), np.clip(yi, 0, arr.shape[0] - 1)
        ok &= (arr[yc, xc, 3] > 0) & ~blk[yc, xc]
        pts.append((ok, arr[yc, xc, :3].astype(float)))
    both = pts[0][0] & pts[1][0]
    if both.sum() < 20:
        return np.ones(3)
    g = np.median((pts[0][1][both] + 1.0) / (pts[1][1][both] + 1.0), axis=0)
    return np.clip(g, 0.7, 1.4)


def deck_point(X, Y, r, hfn):
    """pixel lines -> the point where they meet the deck plane, local coords (lu, lv)."""
    ed = np.full(np.shape(X), DECK_E)
    for _ in range(20):
        sv = (X + (Y + ed) / 16.0) / 2.0
        su = X - sv
        lu, lv = rot_back(su, sv, r)
        ed = hfn(lu, lv)
    return lu, lv


def edge_strip(size, LT, z, r, axis, side, hfn, width):
    """pixels whose line meets the deck plane in the strip between the side's edge and `width` in from its railing
    plane, inside the cell along the deck (the girder / railing foot strip)."""
    X, Y = grid(size, LT, z)
    lu, lv = deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    lim = _INSET[0] + width
    cs = (c >= -0.06) & (c <= lim) if side == "A" else (c >= 1.0 - lim) & (c <= 1.06)
    return cs & (al > -0.01) & (al < 1.01)


def self_deck_fill(a, want, LT, z, r, axis, side, hfn, blocked, inward=0.12):
    """deck-level pixels of `want` take this frame's own deck, `inward` past the side's railing plane at the same
    point along the deck (the deck repeats across a strip that wide, the girder strip has no deck to show)."""
    W = netart.TILE_W[z]
    h, w = a.shape[:2]
    X, Y = grid((w, h), LT, z)
    res = np.zeros((h, w, 4), np.uint8)
    ok = np.zeros((h, w), bool)
    ys, xs = np.nonzero(want)
    if not len(ys):
        return res, ok
    lu, lv = deck_point(X[ys, xs], Y[ys, xs], r, hfn)
    done = np.zeros(len(ys), bool)
    for extra in (0.0, 0.06, 0.12):
        lim = _INSET[0] + inward + extra
        if axis == "x":
            cu, cv = np.clip(lu, 0.06, 0.94), (np.maximum(lv, lim) if side == "A" else np.minimum(lv, 1.0 - lim))
        else:
            cu, cv = (np.maximum(lu, lim) if side == "A" else np.minimum(lu, 1.0 - lim)), np.clip(lv, 0.06, 0.94)
        e2 = hfn(cu, cv)
        tu, tv = netart.rot_uv(cu, cv, r)
        xi = np.floor((tu + tv) * W / 2.0 + LT[0]).astype(int)
        yi = np.floor((tv - tu) * W / 4.0 - e2 * W / 64.0 + LT[1]).astype(int)
        inb = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
        xc, yc = np.clip(xi, 0, w - 1), np.clip(yi, 0, h - 1)
        good = ~done & inb & ~blocked[yc, xc] & (a[yc, xc, 3] > 0)
        res[ys[good], xs[good]] = a[yc[good], xc[good]]
        ok[ys[good], xs[good]] = True
        done |= good
    return res, ok


ALONG_TRIES = (0.0, 0.12, -0.12, 0.25, -0.25, 0.38, -0.38)


def deck_fill(want, LT, z, r, axis, hfn, frames, crange):
    """pixels of `want` whose line meets the deck plane inside the cell take the deck's colour at that point, from the
    first source frame where it is in view: frames = [(rgba array, LT, slot, blocked mask)], tried at the point
    itself, then shifted along the deck (the deck repeats along its axis), the point's cross coordinate clamped to
    crange (the part of the deck any view shows). -> (pixels, which took one)."""
    W = netart.TILE_W[z]
    h, w = want.shape
    X, Y = grid((w, h), LT, z)
    res = np.zeros((h, w, 4), np.uint8)
    ok = np.zeros((h, w), bool)
    ys, xs = np.nonzero(want)
    if not len(ys):
        return res, ok
    lu, lv = deck_point(X[ys, xs], Y[ys, xs], r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    inside = (al > -0.01) & (al < 1.01) & (c > -0.15) & (c < 1.15)
    done = ~inside
    c0 = c
    for cstep, da in [(cs, d) for cs in (0.0, 0.06, 0.12) for d in ALONG_TRIES]:
        c = np.clip(c0, crange[0] + cstep, crange[1] - cstep)
        a2 = np.clip(al + da, 0.06, 0.94)
        cu, cv = (a2, c) if axis == "x" else (c, a2)
        e2 = hfn(cu, cv)
        for arr, LTs, slot, blk in frames:
            hs, ws = arr.shape[:2]
            tu, tv = netart.rot_uv(cu, cv, slot)
            xi = np.floor((tu + tv) * W / 2.0 + LTs[0]).astype(int)
            yi = np.floor((tv - tu) * W / 4.0 - e2 * W / 64.0 + LTs[1]).astype(int)
            inb = (xi >= 0) & (xi < ws) & (yi >= 0) & (yi < hs)
            xc, yc = np.clip(xi, 0, ws - 1), np.clip(yi, 0, hs - 1)
            good = ~done & inb & ~blk[yc, xc] & (arr[yc, xc, 3] > 0)
            res[ys[good], xs[good]] = arr[yc[good], xc[good]]
            ok[ys[good], xs[good]] = True
            done |= good
    return res, ok


def open_piece_frames(pid, axis, open_sides, fr0, fr1, z, r):
    """-> (layer-0 image, layer-1 image) for slot r of the variant with these local sides open."""
    W = netart.TILE_W[z]
    f0 = fr0[(z, r)]
    a0 = np.array(f0[0].convert("RGBA"))
    h, w = a0.shape[:2]
    have1 = (z, r) in fr1 and (z, (r + 2) & 3) in fr1
    if not have1:
        return f0[0], fr1.get((z, r), (None,))[0]
    hfn = deck_height_fn(pid, axis)
    front_side = [s for s in ("A", "B") if edge_is_front(axis, s, r)][0]
    back_side = "B" if front_side == "A" else "A"
    nm = near_struct(f0, fr1[(z, r)], fr0[(z, (r + 2) & 3)], z, r, axis, front_side, hfn, pid)
    if front_side in open_sides:
        rv = rail_volume((w, h), f0[1], z, r, axis, front_side, hfn) & (a0[:, :, 3] > 0)
        if pid in KEEP_LEGS:
            rv &= ~near_mask(f0, fr1[(z, r)], dilate=0) | nm
        nm |= rv
        nm |= edge_strip((w, h), f0[1], z, r, axis, front_side, hfn, 0.04) & (a0[:, :, 3] > 0)
    fm, fe = far_mask(f0, fr1[(z, (r + 2) & 3)], z, r, axis, back_side, hfn=hfn, pid=pid, fr0=fr0)
    X, Y = grid((w, h), f0[1], z)
    coord, cval, _ = side_plane(axis, back_side)
    lu, lv, _e = line_on_plane(X, Y, r, coord, cval)
    ed = hfn(lu, lv)
    fm &= fe >= ed - DECK_DROP                  # piers under the deck stay
    blocked = nm | fm
    out0 = a0.copy()
    out1 = np.array(fr1[(z, r)][0].convert("RGBA"))
    for side in open_sides:
        _, _, (du, dv) = side_plane(axis, side)
        du, dv = rot_vec(du, dv, r)
        sx = (du + dv) * W / 2.0 * SHIFT_D
        sy = (dv - du) * W / 4.0 * SHIFT_D
        if side == front_side:
            # the shift fill is for cross members (tower beams) only: pixels high above the deck on the open side's plane
            Xg, Yg = grid((w, h), f0[1], z)
            cn, cvn, _ = side_plane(axis, side)
            nlu, nlv, ne = line_on_plane(Xg, Yg, r, cn, cvn)
            high = ne > hfn(nlu, nlv) + BEAM_MIN
            res = shift_fill(a0, nm & high, blocked, sx, sy)
            fb = fr0[(z, (r + 2) & 3)]
            b0 = np.array(fb[0].convert("RGBA"))
            nb = near_mask(fb, fr1[(z, (r + 2) & 3)], dilate=2)
            nb |= far_mask(fb, fr1[(z, r)], z, (r + 2) & 3, axis, side, hfn=hfn, pid=pid, fr0=fr0)[0]
            # the deck under the removed structure: from the turned frame (there it is at the back), else along the deck
            lim = _INSET[0] + 0.12
            crange = (lim, 1.0 - lim)
            if side == "B":
                crange = (_INSET[0] + 0.04, 1.0 - lim)
            else:
                crange = (lim, 1.0 - _INSET[0] - 0.04)
            X, Y = grid((w, h), f0[1], z)
            dlu, dlv = deck_point(X, Y, r, hfn)
            dc = dlv if axis == "x" else dlu
            behind_far = (dc <= _INSET[0] + 0.04) if side == "B" else (dc >= 1.0 - _INSET[0] - 0.04)
            gain = shade_match(a0, f0[1], r, b0, fb[1], (r + 2) & 3, z, axis, hfn, blocked, nb)
            b0s = b0.copy()
            b0s[:, :, :3] = np.clip(b0[:, :, :3].astype(float) * gain, 0, 255).astype(np.uint8)
            mres, mok = deck_fill(nm & ~behind_far, f0[1], z, r, axis, hfn,
                                  [(a0, f0[1], r, blocked), (b0s, fb[1], (r + 2) & 3, nb)], crange)
            out0[nm] = res[nm]
            out0[mok] = mres[mok]
            if os.environ.get("SPB_DEBUG"):
                out0[nm & (res[:, :, 3] > 0)] = (255, 0, 0, 255)
                out0[nm & (res[:, :, 3] == 0)] = (0, 0, 255, 255)
                out0[mok] = (0, 255, 0, 255)
            out1[:] = 0
        else:
            # the back side's railing / girder tops above the deck plane (posts layer 1 does not hold)
            fm = fm | (rail_volume((w, h), f0[1], z, r, axis, side, hfn, lo=FAR_KEEP) & (a0[:, :, 3] > 0))
            fe = np.where(fe < -1e8, ed + FAR_KEEP + 1.0, fe)
            erase = fm & (fe >= ed + FAR_KEEP)
            refill = erase & (fe > ed + RAIL_E)
            res = shift_fill(a0, refill, blocked, sx, sy, kmax=2)
            out0[erase] = 0
            out0[refill] = res[refill]
            strip = edge_strip((w, h), f0[1], z, r, axis, side, hfn, 0.04)
            lim = _INSET[0] + 0.12
            dres, dok = deck_fill(strip, f0[1], z, r, axis, hfn, [(a0, f0[1], r, blocked)], (lim, 1.0 - lim))
            out0[dok] = dres[dok]
    return Image.fromarray(out0, "RGBA"), Image.fromarray(out1, "RGBA")


# ------------------------------------------------------------------------- ramps and curb-only pieces (spbridge2)
# The bridge-end ramps and the arch approach decks: a deck plane (flat or climbing along the axis) with a railing or a
# low curb / girder on each edge, nothing that spans the cell. Measured 2026-12-07 (stock frames, zoom 4, deck colour
# sampled across at along 0.3 / 0.5 / 0.7 in all 4 slots): every one of them has its edge structure at c 0..0.12 of the
# cell width, the white edge line at c 0.16, lane asphalt from c 0.20 to 0.44 (the yellow centre line at 0.48..0.52).
# So an open side is: the structure on that edge goes (the railing / post of layer 1 in front, the railing of the
# turned slot's layer 1 at the back, or the curb volume when the piece has no layer 1), and every pixel whose line
# meets the deck plane between that edge and RAMP_LIM takes the lane asphalt at RAMP_LIM, same point along the deck,
# from the frame itself (no lighting change, no second frame). Pixels removed whose line does not meet the deck inside
# the cell become transparent: what is behind is another cell.
RAMPS = {18051: "x", 18050: "z", 18052: "x", 18053: "z", 16067: "x", 16070: "z", 18069: "x", 18070: "z"}
# the long suspension deck pieces between its towers (11300 / 16049 are the towers): railings, hangers, the main cable
# and the red edge girder stand on the edges, nothing spans the deck. 0.1.0 cut them with open_piece_frames, whose deck
# fill mixes the frame itself, the turned frame (with a lighting gain) and shifts along the deck, a different source
# per patch: the light / dark blocks at zoom 4; and the far hangers / cable the turned slot's layer 1 does not project
# onto exactly stayed as red specks over the deck. They take the ramp path (one source, the frame's own lane asphalt;
# everything past an open back edge removed). Measured 2026-12-07: asphalt c 0.20..0.44 as on the ramps.
CLEAN_DECKS = {11266: "x", 11301: "x", 11302: "x", 11303: "x", 11304: "x",
               16048: "z", 16050: "z", 16051: "z", 16052: "z", 16053: "z"}
RAMP_LIM = 0.24                    # cell fraction from an open edge: lane asphalt from here in (white line at 0.16)
CURB_H = 10.0                      # zoom-3 px above the deck: the low curb / girder top of a piece without a layer 1
RAMP_AL = (-0.04, 1.04)            # along the deck: a deck point outside this is another cell's
RAMP_OVER = 0.12                   # across, past an open edge: still this cell's deck (see ramp_open_frames)


def ramp_open_frames(pid, axis, open_sides, fr0, fr1, z, r):
    """-> (layer-0 image, layer-1 image or None) for slot r of a ramp / curb-only piece with these local sides open."""
    W = netart.TILE_W[z]
    im0, LT = fr0[(z, r)]
    a0 = np.array(im0.convert("RGBA"))
    h, w = a0.shape[:2]
    hfn = deck_height_fn(pid, axis)
    X, Y = grid((w, h), LT, z)
    lu, lv = deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    opaque = a0[:, :, 3] > 0
    front = [s for s in ("A", "B") if edge_is_front(axis, s, r)][0]
    has1 = (z, r) in fr1 and (z, (r + 2) & 3) in fr1
    near = near_mask(fr0[(z, r)], fr1[(z, r)], dilate=1) if (z, r) in fr1 else np.zeros((h, w), bool)
    rem = np.zeros((h, w), bool)
    for s in open_sides:
        rem |= opaque & (al > RAMP_AL[0]) & (al < RAMP_AL[1]) & ((c <= RAMP_LIM) if s == "A" else (c >= 1.0 - RAMP_LIM))
        if s == front:
            rem |= (near if has1 else rail_volume((w, h), LT, z, r, axis, s, hfn) & opaque)
        elif has1:
            fm, _ = far_mask(fr0[(z, r)], fr1[(z, (r + 2) & 3)], z, r, axis, s, dilate=1)
            rem |= fm & opaque
        else:
            vol = rail_volume((w, h), LT, z, r, axis, s, hfn, lo=FAR_KEEP)
            cn, cv, _ = side_plane(axis, s)
            plu, plv, pe = line_on_plane(X, Y, r, cn, cv)
            rem |= vol & opaque & (pe <= hfn(plu, plv) + CURB_H)
        if s != front:
            # nothing of this cell stands beyond its back edge but that edge's railing / posts: a pixel whose line meets
            # the deck plane past it (inside the cell along the deck) is that structure (the post tops the turned
            # slot's layer 1 does not cover exactly)
            beyond = (c < -RAMP_OVER) if s == "A" else (c > 1.0 + RAMP_OVER)
            if pid in CLEAN_DECKS:                         # cables reach far past the cell along the deck too
                rem |= opaque & beyond & ~near
            else:
                rem |= opaque & beyond & (al > -0.6) & (al < 1.6) & ~near
    if front not in open_sides:
        rem &= ~near                                       # the closed front railing stays whole
    # an open side paints a little past its edge: the twin's deck is there (same asphalt), and in the slots where the
    # ramp climbs towards the viewer its deck is seen at a grazing angle, where a pixel of deck height moves c by 0.05
    # and more: without the margin the two rows showed a slit (the twin's abutment face, or the ground) between them
    c_lo = -RAMP_OVER if "A" in open_sides else -0.01
    c_hi = 1.0 + RAMP_OVER if "B" in open_sides else 1.01
    inside = (al > RAMP_AL[0]) & (al < RAMP_AL[1]) & (c > c_lo) & (c < c_hi)
    # lane pixels a fill may copy: no reddish / magenta pixel (hanger feet and lamp bases in the long suspension lanes:
    # the red specks), the yellow paint allowed
    ai = a0.astype(int)
    redd = _reddish(ai)
    # a removed pixel whose line meets the deck behind a CLOSED side's railing plane would show that railing / girder,
    # not the deck (a front cable crossing the far corner on screen): it takes the kept pixels next to it instead
    if "A" not in open_sides:
        c_lo = _INSET[0]
    if "B" not in open_sides:
        c_hi = 1.0 - _INSET[0]
    behind = inside & ~((c > c_lo) & (c < c_hi))
    inside &= ~behind
    # the row drawn later is the one whose open side is at the BACK (its twin is behind it): its deck is carried on
    # past that edge over transparent pixels of the sprite box, so it covers the twin's edge whatever the rounding
    over = np.zeros((h, w), bool)
    for s in open_sides:
        if s != front:
            over |= ~opaque & (al > RAMP_AL[0]) & (al < RAMP_AL[1]) & (
                ((c < 0.0) & (c > -RAMP_OVER)) if s == "A" else ((c > 1.0) & (c < 1.0 + RAMP_OVER)))
    out0 = a0.copy()
    out0[rem] = 0
    ys, xs = np.nonzero((rem & inside) | over)
    if len(ys):
        done = np.zeros(len(ys), bool)
        # the lane asphalt on the same side (c clamped to RAMP_LIM .. 0.44), else the far lane mirrored: in the slots
        # where the deck climbs towards the viewer it shows as a thin strip and the near lane is behind the railing
        # then any lane point across (the yellow centre line 0.44..0.56 skipped)
        tries = [(m, da, dc) for m in (False, True) for da in (0.0, 0.08, -0.08, 0.16, -0.16) for dc in (0.0, 0.04, 0.08, 0.12)]
        tries += [(cf, da, 0) for cf in (0.30, 0.70, 0.36, 0.64, 0.40, 0.60) for da in (0.0, 0.1, -0.1, 0.2, -0.2)]
        for mirror, da, dc in tries:
            if isinstance(mirror, float):
                cs = np.full(len(ys), mirror)
            else:
                cs = _reflect(c[ys, xs], RAMP_LIM + dc)
                if mirror:
                    cs = 1.0 - cs
            als = np.clip(al[ys, xs] + da, 0.06, 0.94)
            cu, cv = (als, cs) if axis == "x" else (cs, als)
            e2 = hfn(cu, cv)
            tu, tv = netart.rot_uv(cu, cv, r)
            xi = np.floor((tu + tv) * W / 2.0 + LT[0]).astype(int)
            yi = np.floor((tv - tu) * W / 4.0 - e2 * W / 64.0 + LT[1]).astype(int)
            inb = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
            xc, yc = np.clip(xi, 0, w - 1), np.clip(yi, 0, h - 1)
            good = ~done & inb & opaque[yc, xc] & ~rem[yc, xc] & ~near[yc, xc] & ~redd[yc, xc]
            out0[ys[good], xs[good]] = a0[yc[good], xc[good]]
            done |= good
        # last resort (a few pixels at the slot's grazing deck): the nearest painted / kept neighbour, 4-connected
        hole = np.zeros((h, w), bool)
        hole[ys[~done], xs[~done]] = True
        hole &= ~over                                      # an overhang pixel without a source stays transparent
        if os.environ.get("SPB_DEBUG"):
            out0[hole] = (255, 0, 255, 255)
        else:
            _grow(out0, hole, None)
    # removed front structure in front of the CLOSED back side: that side's railing / hangers / cable as the turned
    # slot's layer 1 shows them from the front, put on the side's plane (far_mask's projection, with colours)
    back = "B" if front == "A" else "A"
    if back not in open_sides and has1:
        bimg = back_image(fr0[(z, r)], fr1[(z, (r + 2) & 3)], z, r, axis, back)
        take = rem & ~((rem & inside) | over) & (bimg[:, :, 3] > 0)
        out0[take] = bimg[take]
    return _ramp_out(out0, fr1, z, r, front, open_sides)


def back_image(f0, f1_back, z, r, axis, side):
    """the side's structure (layer 1 of slot r + 2, where that side is in front) drawn in slot r's layer-0 pixel grid:
    each pixel put on the side's railing plane and projected (far_mask's mapping, 2 x 2 samples per pixel)."""
    (im0, (L0, T0)), (im1, (L1, T1)) = f0, f1_back
    W = netart.TILE_W[z]
    a1 = np.array(im1.convert("RGBA"))
    coord, cval, _ = side_plane(axis, side)
    ys, xs = np.nonzero(a1[:, :, 3] > 0)
    h, w = im0.height, im0.width
    out = np.zeros((h, w, 4), np.uint8)
    for oy in (0.25, 0.75):
        for ox in (0.25, 0.75):
            X = 2.0 * (xs + ox - L1) / W
            Y = 64.0 * (ys + oy - T1) / W
            lu, lv, e = line_on_plane(X, Y, (r + 2) & 3, coord, cval)
            su, sv = netart.rot_uv(lu, lv, r)
            xi = np.floor((su + sv) * W / 2.0 + L0).astype(int)
            yi = np.floor((sv - su) * W / 4.0 - e * W / 64.0 + T0).astype(int)
            ok = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
            out[yi[ok], xi[ok]] = a1[ys[ok], xs[ok]]
    return out


def _reflect(c, lim, band=None):
    """cross coordinate -> a lane point to copy: c itself between lim and 1 - lim, else mirrored about lim (1 - lim)
    back and forth inside a band that wide (default: up to c 0.42, short of the yellow centre line at 0.44), so the
    asphalt texture continues instead of one line stretched across."""
    if band is None:
        band = max(0.04, 0.42 - lim)
    c = np.asarray(c, float)
    out = c.copy()
    for side in (0, 1):
        m = (c < lim) if side == 0 else (c > 1.0 - lim)
        d = (lim - c[m]) if side == 0 else (c[m] - (1.0 - lim))
        t = np.mod(d, 2.0 * band)
        t = np.where(t > band, 2.0 * band - t, t)
        out[m] = (lim + t) if side == 0 else (1.0 - lim - t)
    return out


def _grow(out0, hole, src0, n=12):
    """hole pixels take a 4-connected neighbour's colour, repeatedly: from the src0 pixels (None: any opaque one)."""
    h, w = hole.shape
    hole = hole.copy()
    for _ in range(n):
        if not hole.any():
            break
        src = ((out0[:, :, 3] > 0) & ~hole) if src0 is None else (src0 & ~hole)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            yy, xx = np.nonzero(hole)
            y2, x2 = np.clip(yy + dy, 0, h - 1), np.clip(xx + dx, 0, w - 1)
            ok = src[y2, x2]
            out0[yy[ok], xx[ok]] = out0[y2[ok], x2[ok]]
            hole[yy[ok], xx[ok]] = False
            src[yy[ok], xx[ok]] = True
    if hole.any():
        out0[hole] = 0


def _ramp_out(out0, fr1, z, r, front, open_sides):
    out1 = None
    if (z, r) in fr1:
        out1 = np.array(fr1[(z, r)][0].convert("RGBA"))
        if front in open_sides:
            out1[:] = 0
        out1 = Image.fromarray(out1, "RGBA")
    return Image.fromarray(out0, "RGBA"), out1


LONG_TOWERS = {11300: "x", 16049: "z"}


def _reddish(ai):
    """red / magenta structure pixels (int RGBA array): red well above green and blue, green low (not the yellow paint)."""
    return (ai[:, :, 0] - np.maximum(ai[:, :, 1], ai[:, :, 2]) > 28) & (ai[:, :, 1] < 100)


def tower_deck_restore(pid, axis, img, f0, z, r, f1=None):
    """long suspension towers (open_piece_frames, one wide portal): a red pixel the cut left where the stock frame shows
    lane asphalt (deck point inside the cell, c 0.2 .. 0.8) gets the stock pixel back: nothing of the bridge stands in
    front of the lanes there (the portal beams continue at the open edges, outside that band)."""
    a = np.array(img.convert("RGBA"))
    s0 = np.array(f0[0].convert("RGBA"))
    ai, si = a.astype(int), s0.astype(int)
    hfn = deck_height_fn(pid, axis)
    X, Y = grid((a.shape[1], a.shape[0]), f0[1], z)
    lu, lv = deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    red = _reddish(ai) & (ai[:, :, 3] > 0)
    sg = (si[:, :, 3] > 0) & (np.abs(si[:, :, 0] - si[:, :, 1]) < 18) & (np.abs(si[:, :, 1] - si[:, :, 2]) < 24)
    m = red & sg & (c > 0.2) & (c < 0.8) & (al > 0.0) & (al < 1.0)
    a[m] = s0[m]
    # thin red lines lying over the lanes (hanger / cable remnants of the cut): red runs of at most 3 px both across
    # and down the screen, deck point inside the lanes, not part of the layer-1 front structure kept -> asphalt
    red = _reddish(a.astype(int)) & (a[:, :, 3] > 0)
    def run(m, ax):
        n = np.zeros(m.shape, int)
        for k in (-3, -2, -1, 1, 2, 3):
            n += np.roll(m, k, ax)
        return n
    thin = red & (run(red, 0) <= 2) & (run(red, 1) <= 4)
    lane = (c > 0.16) & (c < 0.84) & (al > 0.02) & (al < 0.98)
    if f1 is not None:
        thin &= ~near_mask(f0, f1, dilate=0)
    grey = (a[:, :, 3] > 0) & ~red
    _grow(a, thin & lane, grey)
    return Image.fromarray(a, "RGBA")


SPECK_MAX = 6                      # px: a reddish blob this small, ringed by asphalt, is a cut remnant (despeckle)


def despeckle(img):
    """small reddish blobs (<= SPECK_MAX px, 8-connected) whose 1-px ring is at least 70% grey asphalt take the asphalt
    next to them: remnants of hanger feet / tower legs the cut left on the deck (long suspension, red on grey)."""
    a = np.array(img.convert("RGBA"))
    ai = a.astype(int)
    R, G, B, A = ai[:, :, 0], ai[:, :, 1], ai[:, :, 2], ai[:, :, 3]
    red = _reddish(ai) & (A > 0)
    grey = (A > 0) & (np.abs(R - G) < 18) & (np.abs(G - B) < 24) & (R > 60) & (R < 160)
    h, w = red.shape
    seen = np.zeros((h, w), bool)
    fix = np.zeros((h, w), bool)
    for y0, x0 in zip(*np.nonzero(red)):
        if seen[y0, x0]:
            continue
        comp, stack = [], [(y0, x0)]
        seen[y0, x0] = True
        while stack and len(comp) <= SPECK_MAX:
            y, x = stack.pop()
            comp.append((y, x))
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy, xx = y + dy, x + dx
                    if 0 <= yy < h and 0 <= xx < w and red[yy, xx] and not seen[yy, xx]:
                        seen[yy, xx] = True
                        stack.append((yy, xx))
        if stack or len(comp) > SPECK_MAX:
            while stack:                       # mark the rest of a big blob seen
                y, x = stack.pop()
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        yy, xx = y + dy, x + dx
                        if 0 <= yy < h and 0 <= xx < w and red[yy, xx] and not seen[yy, xx]:
                            seen[yy, xx] = True
                            stack.append((yy, xx))
            continue
        cs = set(comp)
        ring = {(y + dy, x + dx) for y, x in comp for dy in (-1, 0, 1) for dx in (-1, 0, 1)} - cs
        ring = [(y, x) for y, x in ring if 0 <= y < h and 0 <= x < w]
        if ring and sum(grey[y, x] for y, x in ring) >= 0.7 * len(ring):
            for y, x in comp:
                fix[y, x] = True
    if fix.any():
        _grow(a, fix, grey & ~fix)
    return Image.fromarray(a, "RGBA")


# ------------------------------------------------------------------------- lane markings (stream bridgelanes, 0.3.0)
# Owner 2026-12-08: "veo que las lineas blancas que indican 2 carriles en una avenida no se estan pasando al puente".
# Measured 2026-12-08 (unwrapped top-down, zoom 4, all 4 slots; verify/bridgelanes/RESULTS.md 1): the land avenue half
# 21700 (avenue_lanes' 11204 art) and every stock road deck share one cross-section: solid white edge lines at c 0.16 /
# 0.84 (deck 0.15..0.17 / 0.81..0.84, land 0.16..0.18 / 0.83..0.85), the centre line at c 0.46..0.52 (7 of 128
# columns on both). The land half paints that centre line as white dashes (lanelines.py: 4 per cell, dash 0.375 of the
# 0.25 period, centred, zoom 2 and up; nothing below), the deck keeps the stock yellow one. So:
#   mask 1 / 2 (an avenue row, a boulevard outer row): the yellow centre line becomes the land's white dashes, same
#       footprint, same phase (dash_on of the along coordinate: symmetric in a cell, so any state and direction meets
#       the land road's dashes), same colours (lanelines.white). Both solid edge lines stay: on land the median side
#       has one too, and between the two rows' inner lines the deck is plain asphalt where the land has its median.
#   mask 3 (the middle row of a boulevard, two-way on the bridge: BVB moves the third lanes to its two stock slots):
#       the yellow line becomes the median, two solid white lines at c0 -+ MEDIAN_D, and its own edge lines at the two
#       open edges go (else the deck shows a second pair of lines between the second and third lanes).
# Only layer 0 (the deck); a pixel whose deck point is behind structure keeps its colour (the colour tests skip
# brick / rust / steel / red pixels).
# Stream bridgeends2 (round 2026-12-10, owner item 7: "the third lane and the median is not well-positioned"): 0.045 put
# the median lines at 0.455 / 0.545 of the middle row, so each direction's third lane (outer row 0..0.16 + middle row
# 0..0.455) was 0.615 of a cell wide, twice a lane, and the median a thin double line. The land boulevard middle 20701
# draws its median edge lines at 0.2 / 0.8 (verify/bridgelanes/RESULTS.md 1, grass 0.27..0.73): 0.30 puts the deck's
# lines there, the third lane 0.36 wide (land 0.32) and the median as wide as the land one (bridge_onepiece 0.4.0).
MEDIAN_D = 0.30                    # cell fraction: each median line's centre from the centre line's centre (mask 3)
LINE_W = 0.024                     # cell fraction: solid line width (the stock edge lines: 3 of 128 columns at zoom 4)
EDGE_LINE = (0.10, 0.225)          # cell fraction from an edge: a row's own solid edge line and its edge (mask 3 removes it)
EDGE_SHIFT = 0.14                  # ... taking the asphalt this much further in
EDGE_C = 0.16                      # cell fraction: a deck's solid edge line centre (measured 0.15..0.17)


def _strong_yellow(ai):
    R, G, B = ai[:, :, 0], ai[:, :, 1], ai[:, :, 2]
    return (ai[:, :, 3] > 0) & (R - B > 60) & (G >= 0.6 * R) & (G <= R + 5)


def _warm_line(ai):
    """the centre line's pixels and their anti-aliased edge (yellow blended into asphalt): warmer than the asphalt,
    green close to red (red / rust structure has green well below red)."""
    R, G, B = ai[:, :, 0], ai[:, :, 1], ai[:, :, 2]
    return (ai[:, :, 3] > 0) & (R - B > 14) & (G <= R + 6) & (G >= 0.72 * R)


def _asphalt(ai):
    R, G, B = ai[:, :, 0], ai[:, :, 1], ai[:, :, 2]
    mx = np.maximum(np.maximum(R, G), B)
    mn = np.minimum(np.minimum(R, G), B)
    return (ai[:, :, 3] > 0) & (mx < 150) & (mx - mn < 30) & ~((R - B > 14) & (G >= 0.72 * R))


def _whiteish(ai):
    R, G, B = ai[:, :, 0], ai[:, :, 1], ai[:, :, 2]
    mx = np.maximum(np.maximum(R, G), B)
    mn = np.minimum(np.minimum(R, G), B)
    return (ai[:, :, 3] > 0) & (mn >= 140) & (mx - mn < 36)


def _fill_asphalt(out, src_ai, ys, xs, c, al, LT, z, r, hfn, axis, away):
    """out[ys, xs] <- the frame's own lane asphalt `away(c, k)` across at the same point along the deck (k = 1..),
    else the nearest asphalt neighbour (4-connected grow)."""
    asp = _asphalt(src_ai)
    done = np.zeros(len(ys), bool)
    for k in range(1, 9):
        for da in (0.0, 0.04, -0.04):
            cs = away(c, k)
            als = np.clip(al + da, 0.02, 0.98)
            W = netart.TILE_W[z]
            cu, cv = (als, cs) if axis == "x" else (cs, als)
            e = hfn(cu, cv)
            tu, tv = netart.rot_uv(cu, cv, r)
            xr = np.floor((tu + tv) * W / 2.0 + LT[0]).astype(int)
            yr = np.floor((tv - tu) * W / 4.0 - e * W / 64.0 + LT[1]).astype(int)
            inb = (xr >= 0) & (xr < src_ai.shape[1]) & (yr >= 0) & (yr < src_ai.shape[0])
            xi, yi = np.clip(xr, 0, src_ai.shape[1] - 1), np.clip(yr, 0, src_ai.shape[0] - 1)
            good = ~done & inb & asp[yi, xi]
            out[ys[good], xs[good]] = src_ai[yi[good], xi[good]].astype(np.uint8)
            done |= good
    if (~done).any():
        hole = np.zeros(out.shape[:2], bool)
        hole[ys[~done], xs[~done]] = True
        _grow(out, hole, _asphalt(out.astype(int)) & ~hole)
    return done


def lane_paint(img, LT, pid, axis, z, r, mask):
    """layer-0 image of a one-piece form -> the same with the avenue / boulevard markings (see the block comment)."""
    import lanelines as LL
    a = np.array(img.convert("RGBA"))
    ai = a.astype(int)
    h, w = a.shape[:2]
    hfn = deck_height_fn(pid, axis)
    X, Y = grid((w, h), LT, z)
    lu, lv = deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    incell = (al > -0.03) & (al < 1.03)
    core = _strong_yellow(ai) & incell & (c > 0.36) & (c < 0.64)
    out = a.copy()
    n_dash = n_line = n_edge = 0
    if core.sum() >= 2:
        cc = c[core]
        lo, hi = float(np.percentile(cc, 2)), float(np.percentile(cc, 98))
        c0 = 0.5 * (lo + hi)
        m = 0.014
        foot = (_warm_line(ai) | core) & incell & (c >= lo - m) & (c <= hi + m)
        ys, xs = np.nonzero(foot)
        fc, fa = c[ys, xs], al[ys, xs]
        dash = np.zeros(len(ys), bool)
        if mask in (1, 2) and z >= LL.MIN_ZOOM:
            dash = np.array([LL.dash_on(float(t)) for t in fa], bool)
            for k in np.nonzero(dash)[0]:
                out[ys[k], xs[k]] = LL.white(z, float(lu[ys[k], xs[k]]), float(lv[ys[k], xs[k]]))
            n_dash = int(dash.sum())
        rest = ~dash
        if rest.any():
            # asphalt reflected about the line's near edge, a little further out each try
            def away(cv_, k, lo=lo, hi=hi, c0=c0):
                return np.where(cv_ <= c0, lo - m - (cv_ - (lo - m)).clip(0) - 0.012 * k,
                                hi + m + ((hi + m) - cv_).clip(0) + 0.012 * k)
            _fill_asphalt(out, ai, ys[rest], xs[rest], fc[rest], fa[rest], LT, z, r, hfn, axis, away)
    else:
        c0 = 0.49
    if mask in (1, 2) and z >= LL.MIN_ZOOM:
        # the open side's solid line (the land avenue's median edge line): the deck pieces keep the stock one, the ramp
        # / curb / long deck cut (ramp_open_frames) fills that strip with asphalt, so the line stopped at every ramp.
        # Painted where the strip holds no line (sampled along the cell at the line's centre: under 30% white)
        side = "A" if mask == 1 else "B"
        cl = EDGE_C if side == "A" else 1.0 - EDGE_C
        oi = out.astype(int)
        als = np.linspace(0.08, 0.92, 24)
        cu, cv = (als, np.full(24, cl)) if axis == "x" else (np.full(24, cl), als)
        e = hfn(cu, cv)
        W = netart.TILE_W[z]
        tu, tv = netart.rot_uv(cu, cv, r)
        xi = np.floor((tu + tv) * W / 2.0 + LT[0]).astype(int)
        yi = np.floor((tv - tu) * W / 4.0 - e * W / 64.0 + LT[1]).astype(int)
        ok = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
        wh = _whiteish(oi)
        hit = np.zeros(24, bool)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                hit |= ok & wh[np.clip(yi + dy, 0, h - 1), np.clip(xi + dx, 0, w - 1)]
        if ok.sum() >= 6 and hit[ok].mean() < 0.3:
            surf = _asphalt(oi)
            band = (np.abs(c - cl) <= LINE_W / 2.0) & (al > -0.02) & (al < 1.02) & surf
            ys, xs = np.nonzero(band)
            for y, x in zip(ys, xs):
                out[y, x] = LL.white(z, float(lu[y, x]), float(lv[y, x]))
            n_edge = -len(ys)
    if mask == 3:
        surf = _asphalt(out.astype(int)) | _whiteish(out.astype(int))
        # the two open edges' own solid lines go (asphalt from further in)
        for side in ("A", "B"):
            d = c if side == "A" else 1.0 - c
            oi = out.astype(int)
            mx, mn = oi[:, :, :3].max(2), oi[:, :, :3].min(2)
            # the whole band of deck surface (line, its anti-aliased edge, the asphalt around it: low saturation)
            # takes the asphalt EDGE_SHIFT further in at the same point along the deck, so the texture continues
            band = incell & (d >= EDGE_LINE[0]) & (d <= EDGE_LINE[1]) & (oi[:, :, 3] > 0) & (mx - mn < 36)
            ys, xs = np.nonzero(band)
            if len(ys):
                sgn = 1.0 if side == "A" else -1.0
                def away(cv_, k, sgn=sgn):
                    return cv_ + sgn * (EDGE_SHIFT + 0.012 * (k - 1))
                _fill_asphalt(out, ai, ys, xs, c[ys, xs], al[ys, xs], LT, z, r, hfn, axis, away)
                n_edge += len(ys)
        if z >= LL.MIN_ZOOM:
            oi = out.astype(int)
            surf = _asphalt(oi) | _whiteish(oi)
            for cl in (c0 - MEDIAN_D, c0 + MEDIAN_D):
                band = (np.abs(c - cl) <= LINE_W / 2.0) & (al > -0.02) & (al < 1.02) & surf
                ys, xs = np.nonzero(band)
                for y, x in zip(ys, xs):
                    out[y, x] = LL.white(z, float(lu[y, x]), float(lv[y, x]))
                n_line += len(ys)
    _LANE_LOG.append((pid, mask, z, r, n_dash, n_line, n_edge))
    return Image.fromarray(out, "RGBA")


_LANE_LOG = []
LANE_PAINT = [True]                # False: the 0.2.0 art (no markings step), for before / after comparisons


def build_piece(pid, axis, mask, frames0, frames1):
    """-> {(layer, z, r): (img, LT)} of the variant (mask 1 A, 2 B, 3 both)."""
    sides = [s for s, b in (("A", 1), ("B", 2)) if mask & b]
    _INSET[0] = fit_inset(pid, axis, frames0, frames1, z=max(z for z, _ in frames0)) if frames1 else 0.08
    out = {}
    for (z, r) in frames0:
        if pid in RAMPS or pid in CLEAN_DECKS:
            i0, i1 = ramp_open_frames(pid, axis, sides, frames0, frames1, z, r)
        else:
            i0, i1 = open_piece_frames(pid, axis, sides, frames0, frames1, z, r)
        if fam_of(pid) == "long":
            if pid in LONG_TOWERS:
                front = [sd for sd in ("A", "B") if edge_is_front(axis, sd, r)][0]
                i0 = tower_deck_restore(pid, axis, i0, frames0[(z, r)], z, r,
                                        None if front in sides else frames1.get((z, r)))
            i0 = despeckle(i0)
        if LANE_PAINT[0]:
            i0 = lane_paint(i0, frames0[(z, r)][1], pid, axis, z, r, mask)
        out[(0, z, r)] = (i0, frames0[(z, r)][1])
        if i1 is not None:
            out[(1, z, r)] = (i1, frames1[(z, r)][1])
    return out


# --------------------------------------------------------------------------------------------- package build

PACKAGE = "bridge_onepiece"
VERSION = "0.5.1"                  # 0.5.1: stream decknotree, no trees on the boulevard middle deck
NAME = {"*": "Bridge deck, one piece with its twin", "ENGLISH": "Tablero de puente unido al de al lado"}
OW_NAME = {"av": {"*": "Bridge deck, one piece, one way", "ENGLISH": "Tablero de puente unido, sentido único"},
           "bv": {"*": "Boulevard bridge deck, one piece", "ENGLISH": "Tablero de puente de bulevar unido"}}


# pieces without a layer 1 that still carry an edge curb / girder (the median a pair shows at its ends): the arch and
# long suspension ramps and the arch approach decks. Their slots follow the 40 of 0.1.0 (ids 31120..31137, spbridge2)
CURB_PIECES = [(18052, "x", "arch"), (18053, "z", "arch"), (18069, "x", "arch"), (18070, "z", "arch"),
               (16067, "x", "long"), (16070, "z", "long")]


def art_pieces():
    """-> [(piece, axis, family)] in id-slot order: the pieces with a layer 1 (0.1.0: 40 slots, the plain /
    suspension ramps 18051 / 18050 among them in slots 0 and 3), then CURB_PIECES (0.2.0). build_piece routes the
    ramps and curb pieces (RAMPS) to ramp_open_frames."""
    out = []
    for pid, axis, fam in piece_list():
        if netart.stock_frames(pid, 1):
            out.append((pid, axis, fam))
    return out + list(CURB_PIECES)         # the index here is the id slot: never renumber (saves hold the ids)


STOCK_RAMPS = set()                        # 0.1.0 kept 18051 / 18050 stock; 0.2.0 builds them (ramp_open_frames)


# stream bvdeck (round 2026-12-11): one-way forms. Per one-piece slot idx, 5 ids OW_ID0 + 5 idx + k, k = OW_KINDS index:
# avenue row with side A / B open (art = masks 1 / 2), boulevard outer row A / B (bvdeck_art.outer: the land's dashed
# third-lane divider), boulevard middle (bvdeck_art.middle / trees: 20701's median). Lanes: owlanes.py (2 lanes one way
# on avenue / outer rows, the middle's third lanes at z 14 / 241). Lines `spb <id> <look> <4..8> <axis>`; sc3netmod SPB
# writes them only where AVB / BVB accepted both ends in one-way mode. Grant 43000..44499 (NETPACK.md 11).
OW_ID0 = 43000
OW_KINDS = ("avA", "avB", "bvoA", "bvoB", "bvm")
OW_MASK = {"avA": 4, "avB": 5, "bvoA": 6, "bvoB": 7, "bvm": 8}
OW_PACKAGE_NOTE = (" 0.5.0 (stream bvdeck, round 2026-12-11): one-way forms 43000..43229, 5 per piece (avenue row A / "
                   "B, boulevard outer row A / B with the flat boulevard's dashed third-lane divider, boulevard middle "
                   "with its grass median and trees), lanes 2 each way on avenue rows, 3 on a boulevard (owlanes.py); "
                   "SPB writes them only on bridges whose land ends both convert one-way (AVB / BVB one-way mode), else "
                   "the forms above, unchanged.")
DNT_NOTE = " 0.5.1 (stream decknotree, round 2026-12-11, owner: \"don't put trees on avenues on bridges\"): the boulevard middle deck forms are grass only, no trees (the slope cells on land before a bridge keep theirs)."


def ow_variant_id(index, kind):
    return OW_ID0 + 5 * index + OW_KINDS.index(kind)


def ow_forms(pid, axis, base_forms, f0, f1, recolour=None):
    """-> {kind: frames} of the boulevard forms (bvoA / bvoB / bvm) from the built mask 1 / 2 / 3 forms (base_forms
    {mask: frames}, before any recolouring: bvdeck_art samples the deck's own asphalt and lines). recolour(img) is
    applied to the result (the material packages)."""
    import bvdeck_art as BD
    forms, _ = BD.bv_forms(pid, axis, f0, f1, base_forms=dict(base_forms))
    if recolour:
        forms = {k: {kk: (recolour(im, kk), LT) for kk, (im, LT) in fr.items()} for k, fr in forms.items()}
    return forms


def ow_lane_entry(pack, pid, axis, kind, vid):
    """-> the manifest `lanes` entry of a one-way form; the spec is shared by every piece of its group (deck / ramp,
    axis, kind, corner altitudes): one file ow_<axis>_<deck|ramp>_<kind>_<alt>.lanes.json in the package folder."""
    import owlanes
    sp = owlanes.spec(pid, axis, kind, 0)
    ramp = pid in owlanes.RAMPS_X or pid in owlanes.RAMPS_Z
    name = "ow_%s_%s_%s_%s.lanes.json" % (axis, "ramp" if ramp else "deck", kind,
                                          "_".join(str(a) for a in sp["alt"]).replace("-", "m"))
    sp["piece"] = 0
    sp["_comment"] = "bvdeck (owlanes.py): one-way one-piece form, %s %s, %s (piece set by the manifest entry)" % (
        "ramp" if ramp else "deck", axis, kind)
    path = os.path.join(pack, name)
    txt = json.dumps(sp, indent=1) + "\n"
    if not os.path.isfile(path) or open(path, encoding="utf-8").read() != txt:
        with open(path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(txt)
    return {"piece": vid, "spec": name}


def write_anchors(d, frames):
    """anchors.json for the frames whose anchor differs from the base piece's (layer 1 with trees: another size)."""
    anc = {}
    for (layer, z, r), (img, LT) in frames.items():
        if layer == 1 and LT is not None:
            anc[netart.frame_name(z, r, layer)] = [int(LT[0]), int(LT[1])]
    p = os.path.join(d, "anchors.json")
    if anc:
        anc["_"] = "bvdeck: layer 1 holds the median trees (bvdeck_art.trees), its own size and registration point"
        json.dump(anc, open(p, "w"), indent=1)
    elif os.path.isfile(p):
        os.remove(p)


def build(pack, only=None, zooms=range(5), ow=True):
    os.makedirs(pack, exist_ok=True)
    variants, lines = [], []
    ow_variants, ow_lines, ow_lanes = [], [], []
    pieces = art_pieces()
    for idx, (pid, axis, fam) in enumerate(pieces):
        if pid in STOCK_RAMPS:
            continue
        f0 = {k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] in zooms}
        f1 = {k: v for k, v in netart.stock_frames(pid, 1).items() if k[0] in zooms}
        built = {}
        for mask in (1, 2, 3):
            vid = variant_id(idx, mask)
            d = os.path.join(pack, "art", str(vid))
            if only is None or pid in only:
                os.makedirs(d, exist_ok=True)
                fr = build_piece(pid, axis, mask, f0, f1)
                built[mask] = fr
                for (layer, z, r), (img, _) in fr.items():
                    img.save(os.path.join(d, netart.frame_name(z, r, layer)))
                print("%d: %d (%s, %s) open %s, inset %.2f, %d frames" % (vid, pid, fam, axis, "A B AB".split()[mask - 1],
                                                                       _INSET[0], len(fr)), flush=True)
            variants.append({"id": vid, "base": pid, "network": "ROAD", "name": NAME, "trblkatt": "copy_base",
                             "art": {"from": pid, "png_dir": "art/%d" % vid}})
            lines.append("spb %d %d %d %s" % (vid, pid, mask, axis))
        if not ow:
            continue
        if built:                                                  # stream bvdeck: the boulevard forms' art
            forms = ow_forms(pid, axis, built, f0, f1)
            for kind in ("bvoA", "bvoB", "bvm"):
                vid = ow_variant_id(idx, kind)
                d = os.path.join(pack, "art", str(vid))
                os.makedirs(d, exist_ok=True)
                for fn in os.listdir(d):
                    if fn.endswith(".png"):
                        os.remove(os.path.join(d, fn))
                for (layer, z, r), (img, _) in forms[kind].items():
                    img.save(os.path.join(d, netart.frame_name(z, r, layer)))
                write_anchors(d, forms[kind])
                print("%d: %d (%s, %s) one-way %s, %d frames" % (vid, pid, fam, axis, kind, len(forms[kind])), flush=True)
        for kind in OW_KINDS:
            vid = ow_variant_id(idx, kind)
            src = {"avA": variant_id(idx, 1), "avB": variant_id(idx, 2)}.get(kind, vid)
            ow_variants.append({"id": vid, "base": pid, "network": "ROAD", "name": OW_NAME[kind[:2]],
                                "trblkatt": "copy_base", "art": {"from": pid, "png_dir": "art/%d" % src}})
            ow_lines.append("spb %d %d %d %s" % (vid, pid, OW_MASK[kind], axis))
            ow_lanes.append(ow_lane_entry(pack, pid, axis, kind, vid))
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": PACKAGE,
        "version": VERSION,
        "author": "netmod (streams spbridge, spbridge2 and bridgelanes, round 2026-12-06 parts 3 to 5; bridgeends2, round 2026-12-10)",
        "description": "Parallel road bridges drawn as one deck. sc3netmod's SPB block (sc3netmod_spbridge.c, "
                       "re/analysis/BRIDGE_TYPES.md 5) finds road bridges side by side with the same length and the "
                       "same piece in every row (an avenue or boulevard drawn across water or with Force bridge), and "
                       "writes on each deck cell the variant whose side towards its twin is open: no railing, tower "
                       "leg, truss or cables there, the deck drawn on to the edge. Plain, arch, suspension and long "
                       "suspension bridges, both axes, the bridge-end ramps and the arch approach decks included (0.2.0: "
                       "no median of inner railings or curbs at the ends); the suspension towers and arch-end pylons "
                       "keep their inner leg as a central pier, the arch spans keep their tops (one canopy). 0.3.0: the deck carries the "
                       "avenue's markings (the yellow centre line of each row becomes the land avenue's white dashes, "
                       "same footprint and phase; the inner solid line runs on over the ramps; the boulevard middle row "
                       "gets a two-line median and loses its own edge lines). 0.4.0 (stream bridgeends2): the median "
                       "lines sit where the land boulevard's do (0.2 / 0.8 of the middle row), so the third lane and the "
                       "median have the land widths. 3 variants "
                       "per piece "
                       "(side A open, side B open, both: the middle row of a boulevard), saved as the stock piece: a "
                       "game without the mod loads the stock bridges. Off: SC3NETMOD_SPB=0. Art built by "
                       "`py -3.12 spbridge_art.py build <this folder>` from the game's frames (not shipped).",
        "variants": variants + ow_variants,
        "onepiece_lines": lines + ow_lines,
    }
    if ow_lanes:
        man["lanes"] = ow_lanes
        man["description"] += OW_PACKAGE_NOTE + DNT_NOTE
        man["author"] += "; stream bvdeck (round 2026-12-11)"
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("%d variants, %d lines -> %s" % (len(variants), len(lines), pack))



# --------------------------------------------------------------------------------------------- rail (stream hwrail1)
# One-piece parallel RAIL bridges (round 2026-12-06 part 4, re/analysis/BRIDGE_TYPES.md 6). RAIL_GRND_Bridges.txt has
# one record per axis (59.2 / 16002 / [90 16002] / 16002 / 59.0 along x, 60.2 / 16003 / [16003 91] / 16003 / 60.0 along
# z), so every rail bridge is the same family: a ballast deck on two red truss girders, a trestle pier (90 / 91) every
# second cell, masonry abutments (59 / 60). No rail bridge piece has a layer 1: everything is in layer 0.
# Measured on the stock frames (zoom 4, all 4 slots agree): the deck surface is e = 58 zoom-3 px on 16002 / 90 / 16003 /
# 91 (the one height where the ballast spans the same cross band in every slot, 0.18..0.82 at the 2 / 98 percentiles),
# the ramps 0.5 + 16 u (59) and 0.5 - 16 v (60) (their lanes equal the road ramps' 18051 / 18050). The girders stand
# outside the ballast, and the deck stops about 0.06 of a cell short of the cell edge, so two stock rail bridges side by
# side show girder, gap, girder.
# An open side: every pixel whose line meets the deck plane between that edge and RAIL_LIM takes the ballast of the
# middle band between the two tracks (RAIL_SRC, mirrored back and forth so the texture continues) at the same point
# along the deck: the deck reaches the cell edge and the girder top goes. At the BACK in that slot the deck runs on
# RAIL_OVER past the edge and anything this cell draws further back (the girder top seen from the front) is cleared:
# the twin behind shows there. At the FRONT, what hangs below the deck past the edge (the girder truss, the pier) stays:
# the twin in front is drawn later and its deck covers it. Ids from RAIL_ID0, 3 per piece (mask 1 A, 2 B, 3 both) in
# RAIL_PIECES order; a slot never moves (saves hold the ids).

RAIL_ID0 = 32800                   # stream hwrail1 grant 32800..33599 (NETPACK.md 11)
RAIL_PIECES = [(59, "x"), (16002, "x"), (90, "x"), (60, "z"), (16003, "z"), (91, "z")]
RAIL_DECK = {16002: (58.0, 0.0), 90: (58.0, 0.0), 16003: (58.0, 0.0), 91: (58.0, 0.0), 59: (0.5, 16.0), 60: (0.5, -16.0)}
RAIL_LIM = 0.17                    # cell fraction from an open edge: girder + gap, refilled with ballast
RAIL_SRC = (0.43, 0.57)            # ballast between the two tracks (lanes at 80 / 175 of 256: track centres 0.31 / 0.68)
RAIL_OVER = 0.03                   # past an open BACK edge the deck runs on this far (covers the seam)
RAIL_PACKAGE = "bridge_onepiece_rail"
RAIL_VERSION = "0.1.0"
RAIL_NAME = {"*": "Rail bridge deck, one piece with its twin", "ENGLISH": "Tablero de puente ferroviario unido al de al lado"}


def rail_hfn(pid, axis):
    e0, k = RAIL_DECK[pid]
    if axis == "x":
        return lambda u, v: e0 + k * np.asarray(u, float)
    return lambda u, v: e0 + k * np.asarray(v, float)


def _rail_pad(im0, LT, z, hfn):
    """the stock frame on a canvas that holds the whole cell diamond at deck height (the stock rail frames are up to
    8 px narrower than the cell at zoom 4: the deck stops short of the cell edge, and the extended deck's corners would
    fall outside the frame box: holes at every cell joint of the seam) -> (RGBA array, (L, T))."""
    W = netart.TILE_W[z]
    L, T = LT
    es = [float(hfn(u, v)) for u in (0.0, 1.0) for v in (0.0, 1.0)]
    y_lo = -W / 4.0 - max(es) * W / 64.0 - 2          # registration-relative pixel rows the cell's deck spans
    y_hi = W / 4.0 - min(es) * W / 64.0 + 2
    pl = max(0, int(np.ceil(1 - L)))                   # image x of the registration point = L: need x_rel -1 .. W + 1
    pr = max(0, int(np.ceil(W + 1 - (im0.width - L))))
    pt = max(0, int(np.ceil(-y_lo - T)))
    pb = max(0, int(np.ceil(y_hi - (im0.height - T))))
    a = np.zeros((im0.height + pt + pb, im0.width + pl + pr, 4), np.uint8)
    a[pt:pt + im0.height, pl:pl + im0.width] = np.array(im0.convert("RGBA"))
    return a, (L + pl, T + pt)


def rail_open_frames(pid, axis, open_sides, fr0, z, r):
    """-> (layer-0 image, (L, T)) of slot r of a rail bridge piece with these local sides open (a larger canvas than the
    stock frame, cropped to its content: anchors.json carries the registration point)."""
    W = netart.TILE_W[z]
    im0, LT0 = fr0[(z, r)]
    hfn0 = rail_hfn(pid, axis)
    a0, LT = _rail_pad(im0, LT0, z, hfn0)
    h, w = a0.shape[:2]
    hfn = hfn0
    X, Y = grid((w, h), LT, z)
    lu, lv = deck_point(X, Y, r, hfn)
    c = lv if axis == "x" else lu
    al = lu if axis == "x" else lv
    opaque = a0[:, :, 3] > 0
    front = [s for s in ("A", "B") if edge_is_front(axis, s, r)][0]
    inal = (al > -0.02) & (al < 1.02)
    k = RAIL_DECK[pid][1]
    if k > 0:                                          # ramps: the high end stands 1.5 zoom-3 px below the deck (the
        inal = (al > -0.02) & (al < 1.08)              # stock art; fit above): carry the open band 0.08 further there
    elif k < 0:                                        # so the seam has no hole at the joint
        inal = (al > -0.08) & (al < 1.02)
    fill = np.zeros((h, w), bool)
    rem = np.zeros((h, w), bool)
    dist = np.zeros((h, w))
    for s in open_sides:
        d = c if s == "A" else 1.0 - c                 # inward from that edge
        lo = 0.0 if s == front else -RAIL_OVER
        f = inal & (d >= lo) & (d < RAIL_LIM)
        fill |= f
        dist[f] = d[f]
        if s != front:
            rem |= opaque & (d < -RAIL_OVER) & (al > -0.6) & (al < 1.6)
    out0 = a0.copy()
    out0[rem] = 0
    ys, xs = np.nonzero(fill)
    if len(ys):
        band = RAIL_SRC[1] - RAIL_SRC[0]
        t = np.mod(RAIL_LIM - dist[ys, xs], 2.0 * band)
        t = np.where(t > band, 2.0 * band - t, t)
        cs = RAIL_SRC[0] + t
        done = np.zeros(len(ys), bool)
        for da in (0.0, 0.06, -0.06, 0.12, -0.12, 0.2, -0.2, 0.3, -0.3):
            als = np.clip(al[ys, xs] + da, 0.03, 0.97)
            cu, cv = (als, cs) if axis == "x" else (cs, als)
            e2 = hfn(cu, cv)
            tu, tv = netart.rot_uv(cu, cv, r)
            xi = np.floor((tu + tv) * W / 2.0 + LT[0]).astype(int)
            yi = np.floor((tv - tu) * W / 4.0 - e2 * W / 64.0 + LT[1]).astype(int)
            inb = (xi >= 0) & (xi < w) & (yi >= 0) & (yi < h)
            xc, yc = np.clip(xi, 0, w - 1), np.clip(yi, 0, h - 1)
            good = ~done & inb & opaque[yc, xc] & ~fill[yc, xc] & ~rem[yc, xc]
            out0[ys[good], xs[good]] = a0[yc[good], xc[good]]
            done |= good
        hole = np.zeros((h, w), bool)
        hole[ys[~done], xs[~done]] = True
        if os.environ.get("SPB_DEBUG"):
            out0[hole] = (255, 0, 255, 255)
        else:
            _grow(out0, hole, None)
    ys, xs = np.nonzero(out0[:, :, 3] > 0)
    x0, y0 = int(xs.min()), int(ys.min())
    out0 = out0[y0:int(ys.max()) + 1, x0:int(xs.max()) + 1]
    return Image.fromarray(out0, "RGBA"), (LT[0] - x0, LT[1] - y0)


def rail_variant_id(index, mask):
    return RAIL_ID0 + index * 3 + (mask - 1)


def build_rail(pack, only=None, zooms=range(5)):
    """package bridge_onepiece_rail: art/<id>/ + manifest (RAIL variants, `spb` lines)."""
    os.makedirs(pack, exist_ok=True)
    variants, lines = [], []
    for idx, (pid, axis) in enumerate(RAIL_PIECES):
        f0 = {k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] in zooms}
        for mask in (1, 2, 3):
            vid = rail_variant_id(idx, mask)
            d = os.path.join(pack, "art", str(vid))
            if only is None or pid in only:
                os.makedirs(d, exist_ok=True)
                sides = [sd for sd, b in (("A", 1), ("B", 2)) if mask & b]
                n, anc = 0, {}
                for (zz, r) in sorted(f0):
                    img, lt = rail_open_frames(pid, axis, sides, f0, zz, r)
                    img.save(os.path.join(d, netart.frame_name(zz, r, 0)))
                    anc[netart.frame_name(zz, r, 0)] = [int(lt[0]), int(lt[1])]
                    n += 1
                with open(os.path.join(d, "anchors.json"), "w", newline="\n") as fh:
                    json.dump(anc, fh, indent=1, sort_keys=True)
                print("%d: %d (rail, %s) open %s, %d frames" % (vid, pid, axis, "A B AB".split()[mask - 1], n), flush=True)
            variants.append({"id": vid, "base": pid, "network": "RAIL", "name": RAIL_NAME, "trblkatt": "copy_base",
                             "art": {"from": pid, "png_dir": "art/%d" % vid}})
            lines.append("spb %d %d %d %s" % (vid, pid, mask, axis))
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": RAIL_PACKAGE,
        "version": RAIL_VERSION,
        "author": "netmod (stream hwrail1, round 2026-12-06 part 4)",
        "description": "Parallel rail bridges drawn as one deck. sc3netmod's SPB block (sc3netmod_spbridge.c, "
                       "re/analysis/BRIDGE_TYPES.md 6) finds rail bridges side by side with the same ends and the same "
                       "piece in every row (two or three rails dragged across water or with Force bridge), and writes on "
                       "each cell the variant whose side towards its twin is open: the girder there goes and the ballast "
                       "runs on to the edge, so the tracks share one deck with the girders on its outer edges only. "
                       "Abutments, decks and piers, both axes, 3 variants per piece (side A open, side B open, both: the "
                       "middle row of three), saved as the stock piece: a game without the mod loads the stock bridges. "
                       "Off: SC3NETMOD_SPB=0 (every network) or SC3NETMOD_SPB_RAIL=0 (rail only). Art built by "
                       "`py -3.12 spbridge_art.py build <this folder> --net rail` from the game's frames (not shipped).",
        "variants": variants + ow_variants,
        "onepiece_lines": lines + ow_lines,
    }
    if ow_lanes:
        man["lanes"] = ow_lanes
        man["description"] += OW_PACKAGE_NOTE
        man["author"] += "; stream bvdeck (round 2026-12-11)"
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("%d variants, %d lines -> %s" % (len(variants), len(lines), pack))


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] not in ("build",):
        print(__doc__)
        sys.exit(2)
    if "--game" in sys.argv:
        netart.set_game(os.path.abspath(sys.argv[sys.argv.index("--game") + 1]))
    only = None
    if "--only" in sys.argv:
        only = {int(t) for t in sys.argv[sys.argv.index("--only") + 1].split(",")}
    if "--net" in sys.argv and sys.argv[sys.argv.index("--net") + 1] == "rail":     # stream hwrail1
        build_rail(os.path.abspath(sys.argv[2]), only)
    else:
        build(os.path.abspath(sys.argv[2]), only)
