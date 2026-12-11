#!/usr/bin/env python3
r"""widetun_paint.py - art for the WIDE avenue / boulevard road tunnel portal (stream avtunnel2, round 2026-12-10).

Owner 2026-12-10: "you need to work on avenue tunnels, they should be wider and have a dedicated texture". Stream
avtunnel (tunnel_twin 1.0) only blanked the stock portal's side wing, so an Avenue still showed two narrow arches.
This script draws one wide portal across the rows: a sandstone headwall with ONE wide opening framed in grey stone,
the lit tunnel mouth (lamps along the side walls, glow fading into the dark), the lanes, lane lines and the median
running into it, and stepped retaining walls on the two outer sides. Same box height, footprint and palette as the
stock portal 64 / 63 (the stock frames are sampled for the wall, top and road textures at build time; no game pixels
are stored in the repo).

How it is drawn: a small ray caster in the engine's own projection (netart.py: x = (u + v) W / 2,
y = (v - u) W / 4 - e W / 64, e in zoom-3 pixels, slot r = slot 0 turned r x 90 degrees). The model is ONE run of
N portal cells side by side (N = 2: Avenue, N = 3: Boulevard) in the slot-0 frame of portal 64: road along u (u = 0
is the approach edge, the tunnel runs into +u), the cells along v. Every pixel of a cell's frame is the closest
surface of the whole run along that pixel's view ray, kept only when that surface lies in the cell. So each pixel of
the composite belongs to exactly one cell and the cells join without a seam in any draw order.

Variants (sc3netmod block TWT picks them per cell from the neighbours on both face sides; see sc3netmod_twt.c):
    pair a / b : the two cells of an Avenue (run of 2): the median at the inner edge
    wide a / b : the outer cells of a Boulevard (run of 3 or more)
    middle     : the inner cells of a run of 3 or more (the wide median in the cell's middle)
For portal 64, "a" = the neighbour on the +v side (slot-0 frame) = cell 0 of the run, "b" = the last cell. Portal 63's
frames are portal 64's turned one slot (63 slot r = 64 slot r + 1, same sizes and anchors, measured) and its first
front slot's face lies on 64's -v side, so 63 a = the last cell, 63 b = cell 0.

    py -3.12 re/tools/netmod/widetun_paint.py build <package dir>          # art/<id>/[l1_]z<z>_r<r>.png + anchors.json
    py -3.12 re/tools/netmod/widetun_paint.py sheet <out.png> [--zoom Z] [--style single|divider]
                                                                           # offline composites, 4 views x 2 axes
    --look stock (default, tunnel_twin 2.1: stock textures, grain, palette) | clean (the 2.0 render, for comparison)
"""
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import netart  # noqa: E402
import lanelines  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

ZOOMS, ROTS = 5, 4
SS = 4                                      # supersamples per pixel side

# ------------------------------------------------------------------------------------------------ the model
# All in the slot-0 frame of portal 64, tile units for u / v, zoom-3 pixels for e (8 per altitude unit).
# Measured on stock 64 slot 0: box top e 31.5 over u 0.5 .. 1.0 and v 0 .. 1 (four corners unprojected, max error
# 0.5 px at zoom 4); the arch stands on the u = 0.5 line. These are kept, so the wide portal sits in the stock mass.
UF = 0.45            # headwall front face
UB = 0.56            # headwall back face (the box top behind it)
H_TOP = 31.5         # box top = stock
COPE_OUT = 0.03      # coping overhang in front of the headwall
WING_T = 0.075       # retaining wall thickness
WING_STEPS = ((0.31, UF, 24.0), (0.18, 0.31, 15.5), (0.05, 0.18, 7.5))   # (u0, u1, top) stepped wing wall
MED_H = 3.0          # raised median kerb height
BAR_H = 7.0          # median barrier height (Boulevard middle)

# Two looks. "clean" = tunnel_twin 2.0 (stream avtunnel2): parapet above the box, thin flat ring, ashlar courses,
# bright lamps and glow. "stock" = tunnel_twin 2.1 (stream tunart, owner 2026-12-11: "tunnel texture looks good but
# i feel it has lost a little bit of the feel of the original sc3 textures"): the stock portal's proportions (headwall
# top at the box top + a ledge, the ring's outer crown near the box top, opening crown ~ 2/3 of the box: stock 64
# slot 0 at zoom 4, crown of the mouth e ~ 20..22, ring crown ~ 31), a thick ring standing in front of the wall, and
# every surface textured from the stock frames of the same zoom (see Look), then quantised to the stock palette.
GEOM = {
    "clean": dict(H_WALL=39.0, H_COPE=2.0, COPE_OUT=0.03, A_END=0.13, H_OPEN=27.0, E_SPRING=10.0, BAND_V=0.085, BAND_E=4.0,
                  RING_OUT=0.0),
    "stock21": dict(H_WALL=33.0, H_COPE=1.5, COPE_OUT=0.03, A_END=0.22, H_OPEN=24.0, E_SPRING=8.0, BAND_V=0.16,
                    BAND_E=7.5, RING_OUT=0.035, STRIP=False),
    # tunnel_twin 2.2 (stream tunstrip, owner 2026-12-11): the 2.1 look without the light grey ledge: the headwall ends
    # at the box top and the game's light strip is painted on the top surface (stock 64: a cream line along v at
    # u 0.56 .. 0.61, 0.06 .. 0.11 behind the front edge, v 0.075 .. 0.925 of the cell)
    "stock": dict(H_WALL=31.5, H_COPE=0.0, COPE_OUT=0.0, A_END=0.22, H_OPEN=24.0, E_SPRING=8.0, BAND_V=0.16,
                  BAND_E=7.5, RING_OUT=0.035, STRIP=True),
}
STOCK_LOOKS = ("stock", "stock21")
STRIP_U0, STRIP_U1 = 0.06, 0.11     # strip distance behind the headwall front edge (stock 64: 0.56..0.61 over 0.5)
STRIP_V_END = 0.075                 # the strip stops this far from each end of the run
LOOK = None


def use_look(look):
    """switch the module's geometry to one look (globals, read by scene / masks / render_cell)"""
    global LOOK
    if look not in GEOM:
        raise SystemExit("unknown look %r (stock | clean)" % look)
    LOOK = look
    globals().update(GEOM[look])
    globals().setdefault("STRIP", False)
    globals()["STRIP"] = GEOM[look].get("STRIP", False)


use_look("stock")


def _opening_mask(v, e, N, a=None, h=None, es=None, grow_v=0.0, grow_e=0.0):
    """inside the wide opening (facade coordinates v across, e up): a basket arch over the whole run, vertical
    jambs up to the springing line es, a half ellipse up to the crown h. grow_* = the ring's outer edge."""
    a = A_END if a is None else a
    h = H_OPEN if h is None else h
    es = E_SPRING if es is None else es
    c = N / 2.0
    hw = c - a + grow_v
    rise = h - es + grow_e
    x = (v - c) / hw
    y = np.clip(e - es, 0, None) / rise
    return (np.abs(x) < 1.0) & (e >= -1.0) & ((e < es) | (x * x + y * y < 1.0))


def _ring_mask(v, e, N, style="single"):
    om = _opening_mask if style == "single" else _divider_mask
    return _opening_mask(v, e, N, grow_v=BAND_V, grow_e=BAND_E) & ~om(v, e, N)


def _divider_mask(v, e, N):
    """style 'divider': one opening per row pair, a pier on the avenue median line (offline alternative)"""
    m = _opening_mask(v, e, N)
    for c in _median_lines(N):
        m &= ~(np.abs(v - c) < 0.09)
    return m


def _median_lines(N):
    return [1.0] if N == 2 else [N / 2.0]


# floor profile across the run (v); measured on the approach pieces (avenue_lanes 11204, boulevard 20700 / 20701 at
# zoom 4, see verify/avtunnel2/RESULTS.md): sidewalk 0..0.13, edge line 0.16, avenue lane dashes 0.5, avenue median
# kerb from 0.87 (+ mirror); boulevard dashes 0.52 / 0.89, solid line 1.24, median 1.28 .. 1.72.
def floor_plan(N):
    if N == 2:
        return dict(walk=[(0.0, 0.13), (1.87, 2.0)], solid=[(0.15, 0.18), (0.82, 0.85), (1.15, 1.18), (1.82, 1.85)],
                    dash=[0.5, 1.5], median=[(0.87, 1.13)], barrier=[])
    return dict(walk=[(0.0, 0.13), (N - 0.13, N)], solid=[(0.15, 0.18), (N - 0.18, N - 0.15), (1.22, 1.25),
                                                         (N - 1.25, N - 1.22)],
                dash=[0.52, 0.89, N - 0.89, N - 0.52], median=[(1.27, N - 1.27)], barrier=[(N / 2 - 0.03, N / 2 + 0.03)])


# ------------------------------------------------------------------------------------------- stock textures

class Tex:
    """Colours read from stock frames of the same zoom: walls / top from portal 64 slot 0, road from road 29."""

    def __init__(self):
        self.p64 = netart.stock_frames(64, 0)
        self.r29 = netart.stock_frames(29, 0)
        self.cache = {}

    def _frame(self, fr, z, r=0):
        k = (id(fr), z, r)
        if k not in self.cache:
            im, (L, T) = fr[(z, r)]
            self.cache[k] = (np.asarray(im.convert("RGBA")).astype(np.float32), L, T)
        return self.cache[k]

    def _sample(self, fr, z, u, v, e, r=0):
        a, L, T = self._frame(fr, z, r)
        x, y = netart.project(z, u, v, e)
        X = np.clip(np.floor(x + L).astype(int), 0, a.shape[1] - 1)
        Y = np.clip(np.floor(y + T).astype(int), 0, a.shape[0] - 1)
        c = a[Y, X]
        return c[..., :3], c[..., 3]

    def wall(self, z, s, e):
        """vertical sandstone in the stock portal's colours (measured on 64 slot 0 round the arch: 164..180 red),
        ashlar courses 6 px high with staggered joints, a fixed per-block shade and a fine per-point grain"""
        course = np.floor(e / 6.0)
        blk = np.floor(s / 0.25 + 0.5 * course)
        h = np.sin(blk * 12.9898 + course * 78.233) * 43758.5453
        bshade = 0.95 + 0.08 * (h - np.floor(h))
        g = np.sin(np.floor(s * (8 << z)) * 3.1 + np.floor(e * (1 << z) / 8.0) * 7.7) * 9631.7
        grain = 0.97 + 0.06 * (g - np.floor(g))
        c = SAND[None, :] * (bshade * grain)[:, None]
        joint = (np.mod(e, 6.0) < 0.6) | (np.mod(s / 0.25 + 0.5 * course, 1.0) < 0.035)
        return np.where(joint[:, None], c * 0.86, c)

    def top(self, z, u, v):
        # the stock top laid 1:1 (its u 0.5 .. 1 over ours UB .. 1, v per cell), so it reads as the stock box
        uu = 0.52 + 0.46 * np.clip((u - UB) / (1.0 - UB), 0, 1)
        vv = 0.03 + 0.94 * np.mod(v, 1.0)
        c, a = self._sample(self.p64, z, uu, vv, np.full_like(uu, H_TOP))
        return c

    def top_profile(self, z):
        """-> (us, colours per u, strip colour): stock 64 slot 0's top at zoom z, u 0.5 .. 1, median over v 0.25 .. 0.75
        with the stock strip rows (u 0.55 .. 0.625) bridged; the strip colour is read at zoom 4 (lit pixels of the
        strip)"""
        k = ("topprof", z)
        if k not in self.cache:
            us = np.linspace(0.5, 1.0, 51)
            vs = np.linspace(0.25, 0.75, 11)
            U, V = np.meshgrid(us, vs)
            c, a = self._sample(self.p64, z, U, V, np.full_like(U, H_TOP))
            prof = np.median(c, axis=0)
            bad = (us >= 0.545) & (us <= 0.625)
            for ch in range(3):
                prof[bad, ch] = np.interp(us[bad], us[~bad], prof[~bad, ch])
            U, V = np.meshgrid(np.linspace(0.565, 0.605, 9), np.linspace(0.2, 0.8, 25))
            c, a = self._sample(self.p64, 4, U, V, np.full_like(U, H_TOP))
            c = c.reshape(-1, 3)
            lit = c[c.mean(-1) > 185]
            self.cache[k] = (us, prof, lit.mean(0) if len(lit) else np.array([213.0, 210.0, 180.0]))
        return self.cache[k]

    def road(self, z, u, vp):
        """road 29 at across-position vp (0..1 of its own profile) and along-position u"""
        c, a = self._sample(self.r29, z, np.mod(u, 1.0) * 0.96 + 0.02, vp, np.zeros_like(u))
        return c


def _paint_white(tex, z):
    a, L, T = tex._frame(tex.r29, z)
    s = a[..., :3].sum(-1) * (a[..., 3] > 128)
    i = np.unravel_index(np.argmax(s), s.shape)
    return a[i][:3]


def _side_columns(a, L, T, z, u0, u1):
    """the stock side wedge of 64 slot 0 at zoom z: per screen column between u0 and u1 of its top edge (v = 1,
    e = H_TOP), the opaque pixels below that edge, top to bottom (RGB float arrays)"""
    out = []
    xa = int(math.floor(netart.project(z, u0, 1.0, H_TOP)[0] + L))
    xb = int(math.floor(netart.project(z, u1, 1.0, H_TOP)[0] + L))
    W = 8 << z
    for X in range(xa, min(xb, a.shape[1] - 1) + 1):
        u = (X + 0.5 - L) * 2.0 / W - 1.0
        y = netart.project(z, u, 1.0, H_TOP)[1] + T
        Y = int(math.floor(y)) + 1
        col = []
        while Y < a.shape[0] and a[Y, X, 3] > 0:
            col.append(a[Y, X, :3])
            Y += 1
        if len(col) >= 2:
            out.append(np.array(col, np.float32))
    return out


class Look:
    """Stock-look materials, all read from stock frames at build time (no game pixels in the repo):
    - side(e): the stock portal's side face (64 slot 0, plane v = 1, u 0.56 .. 0.96) averaged per height: the shaded
      wall colour with the stock's own vertical light gradient
    - lit: the stock front face's sandstone right of the ring (plane u = 0.5, v 0.80 .. 0.97, e 24 .. 30)
    - grain[z]: that side face at zoom z divided by its 5 x 5 box blur (the stock's pixel grain and streaks without
      its gradient), tiled mirrored at one stock texel per screen pixel
    - ring light / body: the low-saturation greys of the stock ring (plane u = 0.45, e 6 .. 31), upper quarter and
      10..60 % of the luminance order
    - navy: the stock tunnel mouth (pixels with blue > red + 12 and luminance < 100)
    - palette[z]: every colour of stock 64 / 63 (both layers, 4 slots), road 29, avenue 11204 and highway 73 at zoom z;
      the finished frame is mapped to the nearest of them (the stock 8-bit grain and banding)
    Colours come from zoom 4 (the same art, largest); grain and palette from each zoom's own frames."""

    REF_Z = 4

    def __init__(self, tex):
        self.tex = tex
        self._grain, self._pal = {}, {}
        a, L, T = tex._frame(tex.p64, self.REF_Z, 0)
        z = self.REF_Z
        W = 8 << z

        def samp(u, v, e):
            x, y = netart.project(z, u, v, e)
            X = np.clip(np.floor(x + L).astype(int), 0, a.shape[1] - 1)
            Y = np.clip(np.floor(y + T).astype(int), 0, a.shape[0] - 1)
            return a[Y, X]

        # the stock side face (plane v = 1 in slot 0) is a sloped wedge under the box top's right edge: read it per
        # screen column, from the top edge down, as a profile over the fraction of the column's height
        cols = _side_columns(a, L, T, z, 0.52, 0.80)
        bins = 16
        acc = np.zeros((bins, 3))
        cnt = np.zeros(bins)
        for col in cols:
            f = np.minimum((np.arange(len(col)) + 0.5) / len(col) * bins, bins - 1).astype(int)
            np.add.at(acc, f, col)
            np.add.at(cnt, f, 1)
        rows = acc / np.maximum(cnt, 1)[:, None]
        k = np.ones(3) / 3.0
        rows = np.stack([np.convolve(np.pad(rows[:, c], 1, mode="edge"), k, "valid") for c in range(3)], -1)
        # fraction 0 = top edge (e = H_TOP), 1 = foot (e = 0)
        self.side_e = H_TOP * (1.0 - (np.arange(bins) + 0.5) / bins)[::-1]
        self.side_rows = rows[::-1]
        V, E = np.meshgrid(np.linspace(0.80, 0.97, 12), np.linspace(24.0, 30.0, 12))
        lt = samp(np.full_like(V, 0.5), V, E)
        self.lit = lt[lt[..., 3] > 0][:, :3].mean(0)
        # ring: the frame's pixels above the e = 6 line of the front plane (u = 0.45; the road in front and the
        # mouth's floor are below it), left of the side wedge, low saturation, not yellow-brown
        Hh, Ww = a.shape[:2]
        YY, XX = np.mgrid[0:Hh, 0:Ww]
        vv = (XX + 0.5 - L) * 2.0 / W - 0.45
        ylim = netart.project(z, 0.45, 0.0, 6.0)[1] + vv * W / 4.0 + T
        xr = netart.project(z, 0.45, 1.0, 0.0)[0] + L
        sel = (a[..., 3] > 0) & (YY < ylim) & (XX < xr) & (vv > 0)
        rg = a[sel][:, :3]
        lum = rg.mean(-1)
        sat = rg.max(-1) - rg.min(-1)
        rg = rg[(sat < 45) & (lum >= 95) & (lum <= 205) & (rg[:, 2] >= rg[:, 0] - 6)]
        order = rg[np.argsort(rg.mean(-1))]
        n = len(order)
        self.ring_light = order[int(n * 0.75):].mean(0)
        self.ring_body = order[int(n * 0.10):int(n * 0.60)].mean(0)
        px = a[a[..., 3] > 0][:, :3]
        nv = px[(px[:, 2] > px[:, 0] + 12) & (px.mean(-1) < 100)]
        self.navy = nv.mean(0)
        self.white_cache = {}

    def side(self, e):
        return np.stack([np.interp(e, self.side_e, self.side_rows[:, c]) for c in range(3)], -1)

    def side_gain(self, e):
        """the stock side face's vertical light profile as a gain around 1 (used, halved, on the lit faces)"""
        l = self.side_rows.mean(-1)
        return np.interp(e, self.side_e, l / l.mean())

    def grain(self, z):
        if z in self._grain:
            return self._grain[z]
        a, L, T = self.tex._frame(self.tex.p64, z, 0)
        cols = _side_columns(a, L, T, z, 0.52, 0.74)
        ne = min(len(c) for c in cols) if cols else 0
        nu = len(cols)
        if ne < 2 or nu < 2:
            self._grain[z] = np.ones((2, 2))
            return self._grain[z]
        lum = np.stack([c[:ne].mean(-1) for c in cols], 1)          # rows down the face, columns along it
        if nu < 5 or ne < 5:
            g = np.ones_like(lum)
        else:
            p = np.pad(lum, 2, mode="reflect")
            blur = sum(p[i:i + ne, j:j + nu] for i in range(5) for j in range(5)) / 25.0
            g = np.clip(lum / np.maximum(blur, 1.0), 0.86, 1.14)
        self._grain[z] = g
        return g

    def grain_at(self, z, s, e, amp=1.0):
        """grain gain at surface coords (s across in tile units, e up in zoom-3 px), one stock texel per pixel"""
        g = self.grain(z)
        ne, nu = g.shape
        W = 8 << z

        def mirror(i, n):
            k = np.mod(i, 2 * n)
            return np.where(k < n, k, 2 * n - 1 - k)

        i = mirror(np.floor(s * W / 2.0).astype(int), nu)
        j = mirror(np.floor(-e * W / 64.0).astype(int), ne)
        return 1.0 + amp * (g[j, i] - 1.0)

    def palette(self, z):
        if z in self._pal:
            return self._pal[z]
        cols = []
        for pid, layers in ((64, (0, 1)), (63, (0, 1)), (29, (0,)), (11204, (0,)), (73, (0,))):
            for layer in layers:
                fr = netart.stock_frames(pid, layer)
                for r in range(ROTS):
                    if (z, r) not in fr:
                        continue
                    a = np.asarray(fr[(z, r)][0].convert("RGBA"))
                    cols.append(a[a[..., 3] > 0][:, :3])
        pal = np.unique(np.concatenate(cols), axis=0).astype(np.float32)
        self._pal[z] = pal
        return pal

    def quantise(self, z, rgb):
        """nearest stock-palette colour per pixel (RGB distance, luminance weighted as 0.3 / 0.59 / 0.11 x 3)"""
        pal = self.palette(z)
        w = np.array([0.9, 1.77, 0.33], np.float32)
        flat = rgb.reshape(-1, 3).astype(np.float32)
        out = np.empty_like(flat)
        for i in range(0, len(flat), 8192):
            d = (((flat[i:i + 8192, None, :] - pal[None, :, :]) ** 2) * w).sum(-1)
            out[i:i + 8192] = pal[np.argmin(d, 1)]
        return out.reshape(rgb.shape)


SAND = np.array([178.0, 164.0, 128.0])
STONE = np.array([128.0, 134.0, 132.0])
STONE_D = np.array([92.0, 100.0, 106.0])
STONE_L = np.array([168.0, 172.0, 166.0])
DARK = np.array([30.0, 34.0, 46.0])
LAMP = np.array([255.0, 226.0, 140.0])
GLOW = np.array([210.0, 170.0, 100.0])


# --------------------------------------------------------------------------------------------- ray casting

class Prim:
    """kind 'h' (plane e = c, coords (u, v)), 'u' (plane u = c, coords (v, e)), 'v' (plane v = c, coords (u, e))"""

    def __init__(self, kind, c, mask, mat, normal):
        self.kind, self.c, self.mask, self.mat, self.normal = kind, c, mask, mat, normal


def _box(u0, u1, v0, v1, e0, e1, mat, faces="all", side_mat=None):
    """axis box as up to 6 prims (closest-hit makes back faces harmless)"""
    sm = side_mat or mat
    out = [Prim("h", e1, lambda u, v: (u >= u0) & (u <= u1) & (v >= v0) & (v <= v1), mat, (0, 0, 1))]
    for c, n in ((u0, (-1, 0, 0)), (u1, (1, 0, 0))):
        out.append(Prim("u", c, lambda v, e: (v >= v0) & (v <= v1) & (e >= e0) & (e <= e1), sm, n))
    for c, n in ((v0, (0, -1, 0)), (v1, (0, 1, 0))):
        out.append(Prim("v", c, lambda u, e: (u >= u0) & (u <= u1) & (e >= e0) & (e <= e1), sm, n))
    return out


def scene(N, style="single"):
    om = _opening_mask if style == "single" else _divider_mask
    P = []
    fp = floor_plan(N)
    # floor of the whole run (inside the tunnel too)
    P.append(Prim("h", 0.0, lambda u, v: (u >= 0) & (u <= 1) & (v >= 0) & (v <= N), "floor", (0, 0, 1)))
    # headwall: front face with the opening, back face above the box top, top, coping
    P.append(Prim("u", UF, lambda v, e: (v >= 0) & (v <= N) & (e >= 0) & (e <= H_WALL) & ~om(v, e, N), "facade",
                  (-1, 0, 0)))
    if H_COPE > 0:
        P.append(Prim("u", UF - COPE_OUT, lambda v, e: (v >= 0) & (v <= N) & (e >= H_WALL - H_COPE) & (e <= H_WALL),
                      "cope", (-1, 0, 0)))
    P.append(Prim("h", H_WALL, lambda u, v: (u >= UF - COPE_OUT) & (u <= UB) & (v >= 0) & (v <= N), "copetop",
                  (0, 0, 1)))
    if H_WALL > H_TOP:
        P.append(Prim("u", UB, lambda v, e: (v >= 0) & (v <= N) & (e >= H_TOP) & (e <= H_WALL), "facade", (1, 0, 0)))
    # box top behind the headwall, outer end walls, the back (buried in the hill: transparent from behind)
    P.append(Prim("h", H_TOP, lambda u, v: (u >= UB) & (u <= 1) & (v >= 0) & (v <= N), "top", (0, 0, 1)))
    for c, n in ((0.0, (0, -1, 0)), (float(N), (0, 1, 0))):
        P.append(Prim("v", c, lambda u, e: (u >= UF) & (u <= 1) & (e >= 0) & (e <= H_TOP), "endwall", n))
        if H_WALL > H_TOP:
            P.append(Prim("v", c, lambda u, e: (u >= UF - COPE_OUT) & (u <= UB) & (e >= H_TOP) & (e <= H_WALL),
                          "endwall", n))
    P.append(Prim("u", 1.0, lambda v, e: (v >= 0) & (v <= N) & (e >= 0) & (e <= H_TOP), "back", (1, 0, 0)))
    # the stone ring standing RING_OUT in front of the headwall (stock look; the stock ring is a deep barrel)
    u_in = UF - RING_OUT
    if RING_OUT > 0:
        P.append(Prim("u", u_in, lambda v, e: (v >= 0) & (v <= N) & _ring_mask(v, e, N, style), "ring", (-1, 0, 0)))
    # tunnel interior: side walls and ceiling of the opening from the headwall to the end of the cell (not from the
    # ring: a full-height wall in front of the headwall would stick out above the arch)
    u_in = UF
    P.append(Prim("v", A_END, lambda u, e: (u >= u_in) & (u <= 1) & (e >= 0) & (e <= H_OPEN), "inwall",
                  (0, 1, 0)))
    P.append(Prim("v", N - A_END, lambda u, e: (u >= u_in) & (u <= 1) & (e >= 0) & (e <= H_OPEN), "inwall",
                  (0, -1, 0)))
    P.append(Prim("h", H_OPEN, lambda u, v: (u >= u_in) & (u <= 1) & (v >= A_END) & (v <= N - A_END), "inceil",
                  (0, 0, -1)))
    if style != "single":
        for c in _median_lines(N):
            P.extend(_box(UF, 1.0, c - 0.09, c + 0.09, 0.0, H_OPEN, "inwall"))
    # stepped retaining walls on both outer edges, in front of the headwall
    for (v0, v1) in ((0.0, WING_T), (N - WING_T, float(N))):
        for (u0, u1, top) in WING_STEPS:
            P.extend(_box(u0, u1, v0, v1, 0.0, top, "wingtop", side_mat="wing"))
    # raised median (kerb) and the Boulevard's centre barrier, from the approach edge through the tunnel
    for (v0, v1) in fp["median"]:
        P.extend(_box(0.0, 1.0, v0, v1, 0.0, MED_H, "medtop", side_mat="medside"))
    for (v0, v1) in fp["barrier"]:
        P.extend(_box(0.0, 1.0, v0, v1, 0.0, BAR_H, "bartop", side_mat="barside"))
    return P


def _rays(z, r, k, xs, ys):
    """pixel centres (x, y relative to the cell's left vertex, slot r) -> model ray u = Au + Bu e, v = Av + Bv e"""
    W = float(8 << z)
    s = 2.0 * xs / W
    d0 = 4.0 * ys / W
    up, vp = (s - d0) / 2.0, (s + d0) / 2.0          # view coords at e = 0
    dup, dvp = -1.0 / 32.0, 1.0 / 32.0               # per unit e (towards the camera)
    for _ in range(r % 4):                           # inverse of netart.rot_uv: (u', v') -> (1 - v', u')
        up, vp = 1.0 - vp, up
        dup, dvp = -dvp, dup
    return up, dup, vp + k, dvp


def render_cell(N, k, z, r, style="single", tex=None, white=None):
    """-> (RGBA uint8 image, (L, T), classes) of cell k (0..N-1) of an N-run, zoom z, slot r. classes: per pixel
    0 none, 1 floor / interior, 2 walls (for layer 1)."""
    W = 8 << z
    top = int(math.ceil((H_WALL + 2) * W / 64.0 + W / 4.0)) + 2
    bot = int(math.ceil(W / 4.0)) + 2
    hgt = top + bot
    ys = (np.arange(hgt * SS) + 0.5) / SS - top
    xs = (np.arange(W * SS) + 0.5) / SS
    X, Y = np.meshgrid(xs, ys)
    Au, Bu, Av, Bv = _rays(z, r, k, X, Y)
    best = np.full(X.shape, -1e9)
    which = np.full(X.shape, -1, dtype=np.int32)
    P = scene(N, style)
    for i, p in enumerate(P):
        with np.errstate(divide="ignore", invalid="ignore"):
            if p.kind == "h":
                e = np.full(X.shape, float(p.c))
                ok = p.mask(Au + Bu * e, Av + Bv * e)
            elif p.kind == "u":
                if Bu == 0:
                    continue
                e = (p.c - Au) / Bu
                ok = p.mask(Av + Bv * e, e)
            else:
                if Bv == 0:
                    continue
                e = (p.c - Av) / Bv
                ok = p.mask(Au + Bu * e, e)
        ok &= np.isfinite(e) & (e > best + 1e-6)
        best = np.where(ok, e, best)
        which = np.where(ok, i, which)
    hit = which >= 0
    U, V = Au + Bu * best, Av + Bv * best
    # the cell that owns the surface (a plane on a cell edge belongs to the cell on its inner side)
    nv = np.zeros(X.shape)
    for i, p in enumerate(P):
        nv = np.where(which == i, p.normal[1], nv)
    owner = np.floor(np.clip(V - 1e-6 * nv, 0.0, N - 1e-9)).astype(int)
    mine = hit & (owner == k) & (U >= -1e-6) & (U <= 1 + 1e-6)
    rgb = np.zeros(X.shape + (3,), np.float32)
    cls = np.zeros(X.shape, np.int8)
    front = Bu < 0
    tex = tex or Tex()
    white = white if white is not None else _paint_white(tex, z)
    fp = floor_plan(N)
    look = _look_for(tex) if LOOK in STOCK_LOOKS else None
    drop = np.zeros(X.shape, bool)
    # view-space facing of each prim, for a simple screen-fixed shade (stock portals are lit the same in both
    # front slots: 64 slot 0 and slot 1 are mirror images)
    for i, p in enumerate(P):
        sel = mine & (which == i)
        if not sel.any():
            continue
        u, v, e = U[sel], V[sel], best[sel]
        nu, nvv = p.normal[0], p.normal[1]
        for _ in range(r % 4):
            nu, nvv = nvv, -nu
        shade = 1.0 if p.normal[2] else (1.04 if nu < 0 else 0.9)
        m = p.mat
        if LOOK in STOCK_LOOKS:
            c, cv, dr = _stock_mat(look, tex, z, p, u, v, e, front, N, fp, style)
            if dr is not None:
                d_ = np.zeros(X.shape, bool)
                d_[sel] = dr
                drop |= d_
            cls[sel] = cv
            rgb[sel] = c
            continue
        if m == "back":
            if front:
                c = np.tile(DARK, (len(u), 1))
                cls[sel] = 1
            else:
                drop[sel] = True                          # buried in the hill: the terrain shows (as stock)
                continue
        elif m == "floor":
            c = _floor(tex, z, u, v, N, fp, white)
            inside = u > UF
            depth = np.clip((u - UF) / (1.0 - UF), 0, 1)
            lit = np.where(inside, 0.62 - 0.4 * depth, 1.0)
            c = c * lit[:, None] + np.where(inside, 1, 0)[:, None] * GLOW * (0.12 * (1 - depth))[:, None]
            cls[sel] = 1
        elif m in ("facade", "endwall"):
            if m == "endwall" and not front:
                bur = np.zeros(X.shape, bool)
                bur[sel] = u > UB + 1e-6                  # behind the headwall: buried in the hill (as stock)
                drop |= bur
            s = v if p.kind == "u" else u
            c = tex.wall(z, s, e) * shade
            if m == "facade" and p.normal[0] < 0:
                c = _frame_band(c, v, e, N, style)
            cls[sel] = 2
        elif m in ("cope", "copetop"):
            c = np.tile(STONE_L if m == "copetop" else STONE, (len(u), 1)) * (1.0 if m == "copetop" else shade)
            c = c * (0.94 + 0.06 * (np.floor((v if True else u) / 0.18) % 2))[:, None]
            cls[sel] = 2
        elif m == "top":
            c = tex.top(z, u, v)
            cls[sel] = 2
        elif m == "inwall":
            depth = np.clip((u - UF) / (1.0 - UF), 0, 1)
            c = np.tile(np.array([96.0, 96.0, 104.0]), (len(u), 1)) * (0.75 - 0.5 * depth)[:, None]
            c = c + GLOW * (0.25 * (1 - depth))[:, None]
            lamp = (np.abs(e - (E_SPRING + 2.0)) < 1.6) & (np.mod((u - UF) / 0.1, 1.0) < 0.5)
            c[lamp] = LAMP * (1.0 - 0.35 * depth[lamp])[:, None]
            cls[sel] = 1
        elif m == "inceil":
            c = np.tile(DARK, (len(u), 1))
            cls[sel] = 1
        elif m in ("wing", "wingtop"):
            if m == "wing":
                s = u if p.kind == "v" else v
                c = tex.wall(z, s + 0.3, e) * shade
            else:
                c = np.tile(STONE_L, (len(u), 1))
            cls[sel] = 2
        elif m in ("medtop", "medside"):
            c = tex.road(z, u, np.full_like(u, 0.06)) * (0.9 if m == "medtop" else 0.72)
            c = _dim_inside(c, u)
            cls[sel] = 1
        elif m in ("bartop", "barside"):
            c = np.tile(np.array([176.0, 176.0, 168.0]), (len(u), 1)) * (1.0 if m == "bartop" else shade * 0.85)
            c = _dim_inside(c, u)
            cls[sel] = 1
        else:
            c = np.tile(np.array([255.0, 0.0, 0.0]), (len(u), 1))
        rgb[sel] = c
    mine &= ~drop
    # downsample: a pixel is opaque when at least half its samples are this cell's
    h, w = hgt, W
    cov = mine.reshape(h, SS, w, SS).mean(axis=(1, 3))
    acc = (rgb * mine[..., None]).reshape(h, SS, w, SS, 3).sum(axis=(1, 3))
    cnt = mine.reshape(h, SS, w, SS).sum(axis=(1, 3))
    col = acc / np.maximum(cnt, 1)[..., None]
    if look is not None:
        col = look.quantise(z, np.clip(col, 0, 255))
    cl = np.zeros((h, w), np.int8)
    for c_ in (1, 2):
        frac = ((cls == c_) & mine).reshape(h, SS, w, SS).mean(axis=(1, 3))
        cl = np.where((frac * 2 >= cov) & (cov > 0), c_, cl)
    alpha = np.where(cov >= 0.5, 255, 0).astype(np.uint8)
    img = np.dstack([np.clip(col, 0, 255).astype(np.uint8), alpha])
    return img, (0, top), np.where(alpha > 0, cl, 0)


_LOOKS = {}


def _look_for(tex):
    if id(tex) not in _LOOKS:
        _LOOKS[id(tex)] = Look(tex)
    return _LOOKS[id(tex)]


def _hash01(a, b, salt=0.0):
    h = np.sin(a * 12.9898 + b * 78.233 + salt * 37.719) * 43758.5453
    return h - np.floor(h)


def _stock_mat(look, tex, z, p, u, v, e, front, N, fp, style):
    """stock-look colour of the points (u, v, e) on prim p -> (rgb, class, drop mask or None).
    Light as the stock portal: by face, not by screen side (64 slot 0 and slot 1 are mirror images): faces across
    the road (normal along u) take the lit sandstone, faces along the road (normal along v) the shaded side colour
    with the stock side face's own vertical gradient."""
    m = p.mat
    n = len(u)
    along_u = p.normal[0] != 0
    depth = np.clip((u - UF) / (1.0 - UF), 0, 1)
    if m == "back":
        if front:
            return np.tile(look.navy * 0.5, (n, 1)), 1, None
        return np.zeros((n, 3)), 1, np.ones(n, bool)              # buried in the hill: the terrain shows (as stock)
    if m == "floor":
        c = _floor_stock(look, tex, z, u, v, N, fp)
        inside = u > UF - RING_OUT
        f = 0.55 - 0.3 * depth
        dim = c * f[:, None] * 0.7 + look.navy[None, :] * (0.55 * f)[:, None]
        return np.where(inside[:, None], dim, c), 1, None
    if m in ("facade", "endwall", "wing"):
        dr = None
        if m == "endwall" and not front:
            dr = u > UB + 1e-6                                      # behind the headwall: buried (as stock)
        s_ = v if p.kind == "u" else u
        if m == "wing":
            s_ = s_ + 0.3
        if along_u:
            c = look.lit[None, :] * (1.0 + 0.5 * (look.side_gain(e) - 1.0))[:, None]
        else:
            c = look.side(e)
        c = c * look.grain_at(z, s_, e)[:, None]
        if m == "facade" and p.normal[0] < 0:
            # the light rim of the recessed surround just outside the ring (stock: a bright curved edge), the plinth
            rim = _opening_mask(v, e, N, grow_v=BAND_V + 0.035, grow_e=BAND_E + 1.4) & \
                ~_opening_mask(v, e, N, grow_v=BAND_V, grow_e=BAND_E)
            c = np.where(rim[:, None], np.minimum(c * 1.22, 235.0), c)
            if RING_OUT == 0:
                c = _ring_colour(look, z, v, e, N, c, style)
            c = np.where((e < 2.0)[:, None], c * 0.85, c)
        return c, 2, dr
    if m == "ring":
        return _ring_colour(look, z, v, e, N, np.zeros((n, 3)), style, gate=False), 2, None
    if m == "cope":
        return look.ring_body[None, :] * 1.05 * look.grain_at(z, v, e, 0.6)[:, None], 2, None
    if m in ("copetop", "top") and STRIP:
        return _strip_top(look, tex, z, u, v, N), 2, None
    if m == "wingtop" or (m == "copetop"):
        return look.ring_light[None, :] * look.grain_at(z, v + u, u * 32.0, 0.6)[:, None], 2, None
    if m == "top":
        return tex.top(z, u, v), 2, None
    if m == "inwall":
        c = look.navy[None, :] * (1.25 - 0.45 * depth)[:, None] * look.grain_at(z, u, e, 0.7)[:, None]
        # small, dim lamps along the side walls (2.0 had bright 3-px blocks + a warm glow)
        lamp = (np.abs(e - (E_SPRING + 1.5)) < 0.7) & (np.mod((u - UF) / 0.25, 1.0) < 0.14) & (u > UF)
        c[lamp] = c[lamp] * 0.55 + LAMP[None, :] * (0.42 * (1.0 - 0.5 * depth[lamp]))[:, None]
        return c, 1, None
    if m == "inceil":
        return np.tile(look.navy * 0.7, (n, 1)), 1, None
    if m in ("medtop", "medside"):
        c = tex.road(z, u, np.full_like(u, 0.06)) * (0.92 if m == "medtop" else 0.72)
        return _dim_inside_stock(look, c, u), 1, None
    if m in ("bartop", "barside"):
        c = np.tile(look.ring_light if m == "bartop" else look.ring_body, (n, 1))
        return _dim_inside_stock(look, c, u), 1, None
    return np.tile(np.array([255.0, 0.0, 0.0]), (n, 1)), 0, None


def _strip_top(look, tex, z, u, v, N):
    """the box top as one surface from the headwall front edge back (no ledge): the stock top's colour profile along
    u (median over v, the stock strip rows bridged), then the stock light strip along the whole run"""
    us, prof, scol = tex.top_profile(z)
    uu = 0.5 + 0.5 * np.clip((u - UF) / (1.0 - UF), 0, 1)
    c = np.stack([np.interp(uu, us, prof[:, k]) for k in range(3)], -1)
    on = (u >= UF + STRIP_U0) & (u <= UF + STRIP_U1) & (v >= STRIP_V_END) & (v <= N - STRIP_V_END)
    return np.where(on[:, None], scol[None, :], c)


def _dim_inside_stock(look, c, u):
    depth = np.clip((u - UF) / (1.0 - UF), 0, 1)
    f = 0.55 - 0.3 * depth
    dim = c * f[:, None] * 0.7 + look.navy[None, :] * (0.55 * f)[:, None]
    return np.where((u > UF - RING_OUT)[:, None], dim, c)


def _ring_colour(look, z, v, e, N, c, style, gate=True):
    """the stock ring, drawn wide: grey-blue voussoirs (the stock ring's body greys), a light inner rim, a darker
    outer edge, dark joints, every fourth block warmer (the stock ring has sand-tinted blocks), dark feet"""
    band = _ring_mask(v, e, N, style) if gate else np.ones(len(v), bool)
    cc = N / 2.0
    hw = cc - A_END
    rise = H_OPEN - E_SPRING
    arch = e >= E_SPRING
    x_in = (v - cc) / hw
    y_in = np.clip(e - E_SPRING, 0, None) / rise
    x_out = (v - cc) / (hw + BAND_V)
    y_out = np.clip(e - E_SPRING, 0, None) / (rise + BAND_E)
    r_in = np.sqrt(x_in ** 2 + y_in ** 2)
    r_out = np.sqrt(x_out ** 2 + y_out ** 2)
    rho_arch = np.clip((r_in - 1.0) / np.maximum((r_in - 1.0) + (1.0 - r_out), 1e-6), 0, 1)
    rho_jamb = np.clip((np.abs(v - cc) - hw) / BAND_V, 0, 1)
    rho = np.where(arch, rho_arch, rho_jamb)
    th = np.arctan2(y_in * rise / 32.0, (v - cc))                      # 0 .. pi, e scaled to tile units
    arc = math.pi * math.sqrt((hw ** 2 + (rise / 32.0) ** 2) / 2.0)
    nblk = max(7, int(round(arc / 0.2)) | 1)                          # odd: a keystone on the crown
    k = th / math.pi * nblk
    blk = np.where(arch, np.floor(k), 100 + np.floor(e / 4.5) + 50 * (v > cc))
    h = _hash01(blk, 3.0)
    body = look.ring_body[None, :] + (look.ring_light - look.ring_body)[None, :] * (0.28 * h)[:, None]
    warm = (h > 0.75)[:, None]
    body = np.where(warm, body * 0.7 + look.lit[None, :] * 0.3, body)
    key = arch & (np.abs(k - nblk / 2.0) < 0.5)
    body = np.where(key[:, None], look.ring_light[None, :], body)
    sc = np.where((rho < 0.2)[:, None], look.ring_light[None, :], body)
    sc = np.where((rho > 0.88)[:, None], sc * 0.82, sc)
    joint = np.where(arch, np.mod(k, 1.0) < 0.08, np.mod(e / 4.5, 1.0) < 0.12) & (rho >= 0.2)
    sc = np.where(joint[:, None], sc * 0.7, sc)
    sc = np.where((e < 3.0)[:, None], look.ring_body[None, :] * 0.6, sc)        # the dark feet of the stock ring
    sc = sc * look.grain_at(z, v, e, 0.8)[:, None]
    return np.where(band[:, None], sc, c)


def _floor_stock(look, tex, z, u, v, N, fp):
    """road 29's asphalt and kerb, white lines in the avenue program's stock style (lanelines.py): solid edge lines and
    dashes of period 0.25 / 37.5 % on, centred, in highway 73's dash whites, none below zoom 2 (as stock)"""
    vl = np.mod(v, 1.0)
    c = tex.road(z, u, 0.26 + 0.2 * vl)
    for (a, b) in fp["walk"]:
        w = (v >= a) & (v <= b)
        if w.any():
            c[w] = tex.road(z, u[w], np.full(w.sum(), 0.06))
    if z < lanelines.MIN_ZOOM:
        return c
    if z not in look.white_cache:
        look.white_cache[z] = np.array([px[:3] for px in lanelines.white_palette(z)], np.float32)
    wp = look.white_cache[z]
    W = 8 << z
    idx = (np.floor(u * W).astype(np.int64) * 73856093 ^ np.floor(v * W).astype(np.int64) * 19349663) % len(wp)
    wcol = wp[idx]
    for (a, b) in fp["solid"]:
        w = (v >= a) & (v <= b)
        c[w] = wcol[w]
    on = np.abs(np.mod(u / lanelines.DASH_PERIOD, 1.0) - 0.5) < lanelines.DASH_ON / 2.0
    for d in fp["dash"]:
        w = (np.abs(v - d) < 0.014) & on
        c[w] = wcol[w]
    return c


def _dim_inside(c, u):
    depth = np.clip((u - UF) / (1.0 - UF), 0, 1)
    return c * np.where(u > UF, 0.62 - 0.4 * depth, 1.0)[:, None]


def _frame_band(c, v, e, N, style):
    """grey stone ring round the opening on the headwall front: voussoirs with radial joints, a light keystone,
    jamb stones in courses (the stock portal's ring, drawn wide)"""
    om = _opening_mask if style == "single" else _divider_mask
    outer = _opening_mask(v, e, N, grow_v=BAND_V, grow_e=BAND_E)
    band = outer & ~om(v, e, N)
    cc = N / 2.0
    hw = cc - A_END
    th = np.arctan2(np.clip(e - E_SPRING, 0, None) / (H_OPEN - E_SPRING), (v - cc) / hw)   # 0 .. pi over the arch
    nblk = 9 + 4 * (N - 2)
    k = th / np.pi * nblk
    arch = e >= E_SPRING
    joint = np.where(arch, np.mod(k, 1.0) < 0.1, np.mod(e / 4.5, 1.0) < 0.14)
    alt = np.where(arch, np.floor(k) % 2, np.floor(e / 4.5) % 2)
    sc = STONE[None, :] * (0.94 + 0.1 * alt)[:, None]
    key = arch & (np.abs(k - nblk / 2.0) < 0.5)
    sc = np.where(key[:, None], STONE_L[None, :], sc)
    sc = np.where(joint[:, None], STONE_D[None, :], sc)
    # inner edge of the ring a shade darker (the reveal in shadow)
    inner = _opening_mask(v, e, N, grow_v=BAND_V * 0.22, grow_e=BAND_E * 0.22) & band
    sc = np.where(inner[:, None], sc * 0.78, sc)
    c = np.where(band[:, None], sc, c)
    if style != "single":
        for m in _median_lines(N):
            pier = (np.abs(v - m) < 0.09 + BAND_V) & ~om(v, e, N) & (e < H_OPEN + BAND_E)
            c = np.where(pier[:, None], STONE[None, :] * 0.97, c)
    # plinth at the foot of the headwall
    c = np.where((e < 2.2)[:, None], c * 0.82, c)
    return c


def _floor(tex, z, u, v, N, fp, white):
    vl = np.mod(v, 1.0)
    # road 29 profile: sidewalk 0.03 .. 0.10, asphalt 0.26 .. 0.46 (away from its lines)
    c = tex.road(z, u, 0.26 + 0.2 * vl)
    for (a, b) in fp["walk"]:
        w = (v >= a) & (v <= b)
        if w.any():
            c[w] = tex.road(z, u[w], np.full(w.sum(), 0.06))
    for (a, b) in fp["solid"]:
        w = (v >= a) & (v <= b)
        c[w] = white
    for d in fp["dash"]:
        w = (np.abs(v - d) < 0.014) & (np.mod(u / 0.25, 1.0) < 0.5)
        c[w] = white
    return c


# --------------------------------------------------------------------------------------------- variants

# cell of the run per variant, for portal 64 (a = cell 0, b = last cell) and 63 (mirror: a = last, b = cell 0)
VARIANTS = (("pair_a", 2, 0), ("pair_b", 2, 1), ("mid", 3, 1), ("wide_a", 3, 0), ("wide_b", 3, 2))


def cell_for(portal, role):
    for name, N, k in VARIANTS:
        if name == role:
            if portal == 63 and role != "mid":
                k = N - 1 - k
            return N, k
    raise KeyError(role)


def frames_for(portal, role, style="single", zooms=range(ZOOMS), tex=None):
    """-> {(layer, z, slot): (img, (L, T))}"""
    N, k = cell_for(portal, role)
    tex = tex or Tex()
    out = {}
    for z in zooms:
        white = _paint_white(tex, z)
        for r in range(ROTS):
            r64 = (r + 1) % 4 if portal == 63 else r       # 63 slot r = 64 slot r + 1
            img, LT, cl = render_cell(N, k, z, r64, style, tex, white)
            front = r64 in (0, 1)
            if front:
                # layer 1 in the front slots = the walls near an OUTER end of the run (as the stock side wing,
                # drawn after the neighbours); nothing for the inner sides
                l1 = img.copy()
                W = 8 << z
                keep = (cl == 2)
                # outer-end test in screen space: the cell's pixels whose surface lies near v = 0 or v = N are the
                # end walls / wing walls; approximate by the class-2 pixels of the end cells only
                if not (k == 0 or k == N - 1):
                    keep[:] = False
                else:
                    keep &= _near_outer_end(N, k, z, r64, img.shape, LT)
                l1[..., 3] = np.where(keep, l1[..., 3], 0)
            else:
                l1 = img.copy()                            # back slots: a full copy (as stock)
            out[(0, z, r)] = _crop(img, LT)
            out[(1, z, r)] = _crop(l1, LT)
    return out


def _near_outer_end(N, k, z, r, shape, LT):
    """pixels whose view ray's closest hit (any surface) lies within 0.3 of an outer run end"""
    W = 8 << z
    h = shape[0]
    ys = np.arange(h) + 0.5 - LT[1]
    xs = np.arange(W) + 0.5
    X, Y = np.meshgrid(xs, ys)
    Au, Bu, Av, Bv = _rays(z, r, k, X, Y)
    # sample the hit heights from a coarse re-cast (walls of interest are vertical planes / tops near the ends)
    best = np.full(X.shape, -1e9)
    vv = np.zeros(X.shape)
    for p in scene(N):
        with np.errstate(divide="ignore", invalid="ignore"):
            if p.kind == "h":
                e = np.full(X.shape, float(p.c))
                ok = p.mask(Au + Bu * e, Av + Bv * e)
            elif p.kind == "u":
                if Bu == 0:
                    continue
                e = (p.c - Au) / Bu
                ok = p.mask(Av + Bv * e, e)
            else:
                if Bv == 0:
                    continue
                e = (p.c - Av) / Bv
                ok = p.mask(Au + Bu * e, e)
        ok &= np.isfinite(e) & (e > best + 1e-6)
        best = np.where(ok, e, best)
        vv = np.where(ok, Av + Bv * e, vv)
    return (vv < 0.3) | (vv > N - 0.3)


def _crop(img, LT):
    a = img[..., 3]
    ys = np.where(a.any(1))[0]
    if not len(ys):
        return Image.new("RGBA", (img.shape[1], 1), (0, 0, 0, 0)), (LT[0], 0)
    y0, y1 = ys[0], ys[-1] + 1
    return Image.fromarray(img[y0:y1]), (LT[0], LT[1] - y0)


# ------------------------------------------------------------------------------------------------- build

def build(pack_dir, style="single"):
    """`twt <portal> <pair_a> <pair_b> <mid> <wide_a> <wide_b>` lines -> art/<id>/ (layer 0 + layer 1, anchors.json)"""
    man = json.load(open(os.path.join(pack_dir, "manifest.json"), encoding="utf-8"))
    vdir = {v["id"]: v["art"]["png_dir"] for v in man["variants"]}
    tex = Tex()
    n = 0
    for ln in man.get("tunnel_twin_lines", []):
        tok = [int(t) for t in ln.split()[1:]]
        base, ids = tok[0], tok[1:]
        if base not in (63, 64) or len(ids) != 5:
            raise SystemExit("bad line %r (want twt <63|64> pair_a pair_b mid wide_a wide_b)" % ln)
        for vid, role in zip(ids, ("pair_a", "pair_b", "mid", "wide_a", "wide_b")):
            out = os.path.join(pack_dir, vdir[vid])
            os.makedirs(out, exist_ok=True)
            for f in os.listdir(out):
                if f.endswith(".png") or f == "anchors.json":
                    os.remove(os.path.join(out, f))
            anc = {"_note": "widetun_paint.py %s %s %s look %s" % (base, role, style, LOOK)}
            for (layer, z, r), (im, LT) in sorted(frames_for(base, role, style, tex=tex).items()):
                name = netart.frame_name(z, r, layer)
                im.save(os.path.join(out, name))
                anc[name] = [int(LT[0]), int(LT[1])]
                n += 1
            json.dump(anc, open(os.path.join(out, "anchors.json"), "w"), indent=1)
            print("  %d %s -> %s" % (vid, role, out), flush=True)
    print("widetun: %d frame(s) written under %s" % (n, os.path.join(pack_dir, "art")))


# ------------------------------------------------------------------------------------------ offline sheet

# world -> view: view 0 u' = -x, v' = z (NET_ART.md: +x SW, +z SE in view 0); each view turns 90 degrees
def _wv(dx, dz, view):
    du, dv = -dx, dz
    for _ in range(view % 4):
        du, dv = dv, -du
    return du, dv


FACE = {64: {0: (0, 1), 2: (0, -1)}, 63: {0: (1, 0), 2: (-1, 0)}}   # first front slot's face side (TWT)


def compose(portal, state, n, view, z, style="single", cache=None, stock=False, tex=None):
    """offline picture of n portals side by side (world), as TWT would pick them, drawn at the engine's draw points"""
    cache = {} if cache is None else cache
    W = 8 << z
    fx, fz = FACE[portal][state]
    cells = [(fx * i, fz * i) for i in range(n)]
    pics = []
    for (x, zz) in cells:
        has = lambda dx, dz: (x + dx, zz + dz) in cells   # noqa: E731
        m = (1 if has(fx, fz) else 0) | (2 if has(-fx, -fz) else 0)
        if stock or n == 1 or m == 0:
            role = None
        elif m == 3:
            role = "mid"
        else:
            nb = (fx, fz) if m == 1 else (-fx, -fz)
            longrun = has(2 * nb[0], 2 * nb[1])
            first = (m == 1)
            role = ("wide_" if longrun else "pair_") + ("a" if first else "b")
        slot = (state + view) & 3
        key = (portal, role, z, style, LOOK)
        if role and key not in cache:
            cache[key] = frames_for(portal, role, style, zooms=[z], tex=tex)
        # the cell square's min corner in view coords = its left vertex
        corners = [_wv(x + a, zz + b, view) for a in (0, 1) for b in (0, 1)]
        u0, v0 = min(c[0] for c in corners), min(c[1] for c in corners)
        for layer in (0, 1):
            if role:
                im, LT = cache[key][(layer, z, slot)]
            else:
                fr = netart.stock_frames(portal, layer)
                im, LT = fr[(z, slot)]
            pics.append((layer, v0 - u0, u0 + v0, im, LT))
    xs = [((p[2]) * W / 2.0) for p in pics]
    ys = [(p[1] * W / 4.0) for p in pics]
    size = (int(max(xs) - min(xs) + 2 * W + 20), int(max(ys) - min(ys) + 2 * W + 20))
    canvas = Image.new("RGBA", size, (58, 92, 56, 255))
    ox, oy = -min(xs) + 10 + W // 4, -min(ys) + 10 + W
    for layer in (0, 1):
        for (ly, d, s, im, LT) in sorted([p for p in pics if p[0] == layer], key=lambda p: (p[1], p[2])):
            canvas.alpha_composite(im, (int(ox + s * W / 2.0 - LT[0]), int(oy + d * W / 4.0 - LT[1])))
    return canvas


def sheet(out, zoom=4, style="single"):
    tex = Tex()
    cache = {}
    tiles = []
    for portal in (64, 63):
        for n in (2, 3):
            for view in range(4):
                for stock in (True, False):
                    im = compose(portal, 0, n, view, zoom, style, cache, stock, tex)
                    ImageDraw.Draw(im).text((3, 3), "%d x%d view %d %s" % (portal, n, view, "stock" if stock else style),
                                            fill=(255, 255, 255, 255))
                    tiles.append(im)
    cw = max(t.size[0] for t in tiles)
    ch = max(t.size[1] for t in tiles)
    cols = 8
    sh = Image.new("RGB", (cw * cols, ch * ((len(tiles) + cols - 1) // cols)), (40, 40, 40))
    for i, im in enumerate(tiles):
        sh.paste(im.convert("RGB"), ((i % cols) * cw, (i // cols) * ch))
    sh.save(out)
    print("sheet -> %s" % out)


def main(argv):
    style = argv[argv.index("--style") + 1] if "--style" in argv else "single"
    use_look(argv[argv.index("--look") + 1] if "--look" in argv else "stock")
    if len(argv) >= 3 and argv[1] == "build":
        build(argv[2], style)
    elif len(argv) >= 3 and argv[1] == "sheet":
        sheet(argv[2], int(argv[argv.index("--zoom") + 1]) if "--zoom" in argv else 4, style)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
