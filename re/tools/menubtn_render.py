#!/usr/bin/env python3
"""menubtn_render.py - renders NEW main-menu button sheets in the stock recipe (stream menubtn, 2026-12-06).

Everything here is our own art, drawn from numbers: no stock pixel is read. The recipe was measured on the stock
sheets with menubtn_art.py (MAIN.IXF 0x22729932..38), see verify/menubtn/RESULTS.md "Recipe":

  - a sheet of paper seen from above at a slant: square, yaw ~28 deg, vertical squash ~0.77 (Terreno: T->R (98,39),
    T->L (-52,77)), mild perspective;
  - paper over-exposed white with a blue cast (230..255, 240..255, 255), soft blue clouds down to (173,186,255), a faint
    grid (165,178,247), a heavy inset border (115,130,231) and a title block in the near corner;
  - a pre-rendered 3D prop standing on the paper, lit from the upper left;
  - 8 frames, a loop, the paper fluttering by about 2 px at the corners (corner extremes move 0..3 px);
  - transparent outside (the game keys magenta; the edge ring is blended with the picture behind at run time).

Output per button: an RGBA sheet of 4 x 2 frames (frame 0..3 top row, 4..7 bottom row, as tImageInfo::SetFrame
0x0043a252 reads it), written as a 32-bit BMP the mod loads at run time (straight alpha, bottom-up).

Usage:
  py -3.12 re/tools/menubtn_render.py render <outdir> [--ss 4]     -> menubtn_mp.bmp, menubtn_styles.bmp (+ PNG copies)
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

FW, FH = 150, 138          # frame size (stock frames are 91..281 wide; Terreno 155x122, Preferencias 157x135)
NFR = 8
LIGHT = np.array([-0.30, -0.60, 1.0])   # lights the left-facing (south) walls, as the stock props
LIGHT = LIGHT / np.linalg.norm(LIGHT)


# --------------------------------------------------------------------------------------------- rasterizer
class Canvas:
    def __init__(self, w, h, ss):
        self.ss = ss
        self.W, self.H = w * ss, h * ss
        self.col = np.zeros((self.H, self.W, 3), np.float32)
        self.z = np.full((self.H, self.W), np.inf, np.float32)

    def tri(self, P, UV, mat, shade):
        """P: 3x3 screen (x, y in output px, z depth), UV: 3x2, mat: (u, v) arrays -> Nx3 rgb, shade: scalar or
        callable(u, v) -> N factors."""
        s = self.ss
        x = P[:, 0] * s
        y = P[:, 1] * s
        area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
        if abs(area) < 1e-9:
            return
        x0 = max(int(math.floor(x.min())), 0)
        x1 = min(int(math.ceil(x.max())), self.W - 1)
        y0 = max(int(math.floor(y.min())), 0)
        y1 = min(int(math.ceil(y.max())), self.H - 1)
        if x0 > x1 or y0 > y1:
            return
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((x[1] - gx) * (y[2] - gy) - (x[2] - gx) * (y[1] - gy)) / area
        w1 = ((x[2] - gx) * (y[0] - gy) - (x[0] - gx) * (y[2] - gy)) / area
        w2 = 1.0 - w0 - w1
        inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        if not inside.any():
            return
        zz = w0 * P[0, 2] + w1 * P[1, 2] + w2 * P[2, 2]
        zbuf = self.z[y0:y1 + 1, x0:x1 + 1]
        m = inside & (zz < zbuf)
        if not m.any():
            return
        u = (w0 * UV[0, 0] + w1 * UV[1, 0] + w2 * UV[2, 0])[m]
        v = (w0 * UV[0, 1] + w1 * UV[1, 1] + w2 * UV[2, 1])[m]
        rgb = mat(u, v)
        f = shade(u, v) if callable(shade) else shade
        rgb = rgb * (np.asarray(f)[..., None] if np.ndim(f) else f)
        zbuf[m] = zz[m]
        self.col[y0:y1 + 1, x0:x1 + 1][m] = rgb

    def result(self):
        """-> RGBA uint8 (h, w, 4), straight alpha, box-filtered from the supersampled buffer."""
        s = self.ss
        cov = np.isfinite(self.z).astype(np.float32)
        pre = self.col * cov[..., None]
        h, w = self.H // s, self.W // s
        pre = pre.reshape(h, s, w, s, 3).mean((1, 3))
        a = cov.reshape(h, s, w, s).mean((1, 3))
        rgb = np.where(a[..., None] > 0, pre / np.maximum(a[..., None], 1e-6), 0)
        rgb = rgb + np.random.default_rng(7).normal(0, 2.2, rgb.shape)   # light grain: pre-renders are not flat fills
        out = np.dstack([np.clip(rgb, 0, 255), np.clip(a * 255, 0, 255)]).round().astype(np.uint8)
        return out


# --------------------------------------------------------------------------------------------- camera
class Camera:
    """Orthographic slant view plus mild perspective. World: paper in the XY plane, Z up, units = output px."""

    def __init__(self, yaw_deg=28.0, squash=0.77, persp=0.0016, cx=FW / 2, cy=FH / 2 + 6):
        self.yaw = math.radians(yaw_deg)
        self.se = squash                      # sin(elevation)
        self.ce = math.sqrt(1 - squash * squash)
        self.persp = persp
        self.cx, self.cy = cx, cy

    def project(self, X, Y, Z):
        c, s = math.cos(self.yaw), math.sin(self.yaw)
        xr = X * c + Y * s
        yr = -X * s + Y * c
        depth = yr * self.ce - Z * self.se
        sx = xr
        sy = -(yr * self.se + Z * self.ce)
        k = 1.0 / (1.0 + depth * self.persp)
        return np.stack([self.cx + sx * k, self.cy + sy * k, depth], -1)


# --------------------------------------------------------------------------------------------- materials
def tex_sampler(img):
    """img: HxWx3 float -> mat(u, v) with u, v in 0..1 (bilinear, clamped)."""
    h, w = img.shape[:2]

    def mat(u, v):
        fx = np.clip(u, 0, 1) * (w - 1)
        fy = np.clip(v, 0, 1) * (h - 1)
        x0 = np.floor(fx).astype(int)
        y0 = np.floor(fy).astype(int)
        x1 = np.minimum(x0 + 1, w - 1)
        y1 = np.minimum(y0 + 1, h - 1)
        ax = (fx - x0)[:, None]
        ay = (fy - y0)[:, None]
        return ((img[y0, x0] * (1 - ax) + img[y0, x1] * ax) * (1 - ay) +
                (img[y1, x0] * (1 - ax) + img[y1, x1] * ax) * ay)
    return mat


def flat(rgb):
    c = np.array(rgb, np.float32)
    return lambda u, v: np.broadcast_to(c, (len(u), 3)).copy()


def lambert(n, amb=0.58, dif=0.52):
    n = np.asarray(n, float)
    n = n / np.linalg.norm(n)
    return amb + dif * max(0.0, float(n @ LIGHT))


def smooth_noise(size, cells, seed):
    rng = np.random.default_rng(seed)
    g = rng.random((cells, cells)).astype(np.float32)
    im = Image.fromarray((g * 255).astype(np.uint8)).resize((size, size), Image.BICUBIC)
    return np.asarray(im, np.float32) / 255.0


# --------------------------------------------------------------------------------------------- paper
def paper_texture(size, seed, title_glyph, shadows, ao=None):
    """Blueprint paper: white with a blue cast, blue clouds, faint grid, heavy inset border, title block (our own glyph,
    not the stock stamp). shadows: list of polygons in 0..1 UV to darken (prop shadows)."""
    base = np.array([244, 248, 255], np.float32)
    cloud = np.array([166, 180, 255], np.float32)
    n = 0.55 * smooth_noise(size, 4, seed) + 0.45 * smooth_noise(size, 9, seed + 1)
    yy, xx = np.mgrid[0:size, 0:size] / float(size)
    t = np.clip((n - 0.34) * 2.0 + 0.22 * (xx + yy - 1.0), 0, 1) ** 1.1
    img = base[None, None, :] * (1 - t[..., None]) + cloud[None, None, :] * t[..., None]
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8))
    dr = ImageDraw.Draw(im)
    S = size
    grid = (166, 178, 248)
    lw = max(1, S // 130)
    for k in range(1, 8):
        p = int(S * (0.07 + 0.86 * k / 8))
        dr.line([(p, int(S * 0.07)), (p, int(S * 0.93))], fill=grid, width=lw)
        dr.line([(int(S * 0.07), p), (int(S * 0.93), p)], fill=grid, width=lw)
    bord = (92, 104, 222)
    b0 = int(S * 0.055)
    dr.rectangle([b0, b0, S - b0, S - b0], outline=bord, width=max(2, S // 45))
    b1 = int(S * 0.085)
    dr.rectangle([b1, b1, S - b1, S - b1], outline=(130, 142, 236), width=lw)
    # title block, near corner (u, v both high = the corner nearest the viewer, as the stock MAXIS block)
    tb = [int(S * 0.62), int(S * 0.76), S - b1, S - b1]
    dr.rectangle(tb, fill=(236, 242, 255), outline=bord, width=max(2, S // 90))
    dr.line([(tb[0], int(S * 0.85)), (tb[2], int(S * 0.85))], fill=(120, 132, 232), width=lw)
    title_glyph(dr, tb, S)
    im = im.filter(ImageFilter.GaussianBlur(S / 400))           # the stock print is soft, not crisp vector lines
    # brighter centre, blue-violet toward the edges (stock sheets: centre near white, rims (165..200, 175..210, 255))
    arr = np.asarray(im, np.float32)
    r = np.sqrt((xx - 0.5) ** 2 + (yy - 0.5) ** 2) / 0.7071
    edge = np.clip(r - 0.25, 0, 1)[..., None] ** 1.3
    arr = arr * (1 - 0.30 * edge) + np.array([150, 150, 245], np.float32) * (0.30 * edge)
    arr = arr + 10 * np.clip(0.45 - r, 0, 1)[..., None]
    im = Image.fromarray(arr.clip(0, 255).astype(np.uint8))
    if ao:                                                      # occlusion: a soft dark ring at every prop base
        sh = Image.new("L", (S, S), 0)
        sd = ImageDraw.Draw(sh)
        for poly in ao:
            sd.polygon([(u * S, v * S) for u, v in poly], fill=255)
        sh = sh.filter(ImageFilter.GaussianBlur(S / 60))
        a = np.asarray(sh, np.float32)[..., None] / 255.0 * 0.45
        arr = np.asarray(im, np.float32) * (1 - a) + np.array([30, 36, 90], np.float32) * a
        im = Image.fromarray(arr.clip(0, 255).astype(np.uint8))
    if shadows:
        sh = Image.new("L", (S, S), 0)
        sd = ImageDraw.Draw(sh)
        for poly in shadows:
            sd.polygon([(u * S, v * S) for u, v in poly], fill=255)
        sh = sh.filter(ImageFilter.GaussianBlur(S / 110))
        a = np.asarray(sh, np.float32)[..., None] / 255.0 * 0.38
        arr = np.asarray(im, np.float32) * (1 - a) + np.array([40, 50, 120], np.float32) * a
        im = Image.fromarray(arr.clip(0, 255).astype(np.uint8))
    return np.asarray(im, np.float32)


def paper_height(u, v, f, amp=2.6):
    """Flutter: a wave crossing the sheet diagonally, one loop over 8 frames, larger at the free corners."""
    ph = 2 * math.pi * f / NFR
    env = 0.35 + 0.65 * (np.abs(u - 0.5) + np.abs(v - 0.5))
    curl = 3.2 * (np.abs(2 * u - 1) ** 3 + np.abs(2 * v - 1) ** 3) + 2.4 * ((u + v - 1.0) ** 2)
    return curl + amp * env * np.sin(ph + 3.2 * (u - v)) + 1.2 * np.sin(ph + 1.0) * (u - 0.5)


def draw_paper(cv, cam, side, f, tex, n=22):
    mat = tex_sampler(tex)
    us = np.linspace(0, 1, n + 1)
    U, V = np.meshgrid(us, us)
    X = (U - 0.5) * side
    Y = (0.5 - V) * side                     # v grows toward the viewer
    Z = paper_height(U, V, f)
    P = cam.project(X, Y, Z)
    # per-vertex normal from the height field
    dzdu = np.gradient(Z, axis=1) / (side / n)
    dzdv = np.gradient(Z, axis=0) / (side / n)
    for j in range(n):
        for i in range(n):
            q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
            nz = np.array([-dzdu[j, i], dzdv[j, i], 1.0])
            sh = lambert(nz, amb=0.74, dif=0.34)
            for t in ((0, 1, 2), (0, 2, 3)):
                idx = [q[k] for k in t]
                PP = np.array([P[a, b] for a, b in idx])
                UV = np.array([[U[a, b], V[a, b]] for a, b in idx])
                cv.tri(PP, UV, mat, sh)
    # paper edge: a thin darker band along the two near edges (the thickness the stock sheets show)
    for edge in ("near_u", "near_v"):
        ts = np.linspace(0, 1, n + 1)
        if edge == "near_u":
            uu, vv = ts, np.ones_like(ts)
        else:
            uu, vv = np.ones_like(ts), ts
        X = (uu - 0.5) * side
        Y = (0.5 - vv) * side
        Z = paper_height(uu, vv, f)
        top = cam.project(X, Y, Z)
        bot = cam.project(X, Y, Z - 1.3)
        for k in range(n):
            PP1 = np.array([top[k], top[k + 1], bot[k + 1]])
            PP2 = np.array([top[k], bot[k + 1], bot[k]])
            UV = np.zeros((3, 2))
            c = flat((150, 160, 205))
            cv.tri(PP1, UV, c, 1.0)
            cv.tri(PP2, UV, c, 1.0)


# --------------------------------------------------------------------------------------------- props
class Prop:
    """Faces in prop-local coordinates (units = output px), placed at paper (u, v) and riding the paper's height."""

    def __init__(self):
        self.quads = []      # (4x3 points, material, uv 4x2 or None)
        self.foot = []       # (points in local XY + height) for shadows

    def quad(self, pts, mat, uv=None, glow=None, grad=None):
        self.quads.append((np.asarray(pts, float), mat, uv, glow if grad is None else ("grad", grad)))

    def scaled(self, k):
        q = Prop()
        q.quads = [(pts * k, m, uv, g) for pts, m, uv, g in self.quads]   # glow / ("grad", k) carried as is
        q.foot = [f * k for f in self.foot]
        return q

    def box(self, x, y, z, w, d, h, mats, shadow=True):
        """Axis box from (x, y, z) size w (X), d (Y), h (Z). mats: dict face -> material (top, front=-Y? see below).
        Faces: top, south (toward the viewer, -Y... the viewer is at +v = -Y), east (+X), west, north (hidden)."""
        X0, X1, Y0, Y1, Z0, Z1 = x, x + w, y, y + d, z, z + h
        uvq = [(0, 1), (1, 1), (1, 0), (0, 0)]
        get = lambda k: mats.get(k, mats.get("side"))
        self.quad([(X0, Y1, Z1), (X1, Y1, Z1), (X1, Y0, Z1), (X0, Y0, Z1)], get("top"), uvq)
        g = 0.30 if z < 0.5 else 0.12      # walls standing on the paper darken toward the base (occlusion)
        self.quad([(X0, Y0, Z0), (X1, Y0, Z0), (X1, Y0, Z1), (X0, Y0, Z1)], get("south"), uvq, grad=g)
        self.quad([(X1, Y0, Z0), (X1, Y1, Z0), (X1, Y1, Z1), (X1, Y0, Z1)], get("east"), uvq, grad=g)
        self.quad([(X0, Y1, Z0), (X0, Y0, Z0), (X0, Y0, Z1), (X0, Y1, Z1)], get("west"), uvq, grad=g)
        self.quad([(X1, Y1, Z0), (X0, Y1, Z0), (X0, Y1, Z1), (X1, Y1, Z1)], get("north"), uvq, grad=g)
        if shadow:
            self.foot.append(np.array([(X0, Y0, Z1), (X1, Y0, Z1), (X1, Y1, Z1), (X0, Y1, Z1),
                                       (X0, Y0, Z0), (X1, Y0, Z0), (X1, Y1, Z0), (X0, Y1, Z0)], float))

    def gable(self, x, y, z, w, d, h, mat_roof, mat_end, ridge_x=True):
        """Gable roof over the box footprint (x, y, w, d) at height z, ridge along X (or Y)."""
        X0, X1, Y0, Y1 = x, x + w, y, y + d
        if ridge_x:
            ym = (Y0 + Y1) / 2
            self.quad([(X0, Y0, z), (X1, Y0, z), (X1, ym, z + h), (X0, ym, z + h)], mat_roof)
            self.quad([(X1, Y1, z), (X0, Y1, z), (X0, ym, z + h), (X1, ym, z + h)], mat_roof)
            self.quad([(X1, Y0, z), (X1, Y1, z), (X1, ym, z + h), (X1, ym, z + h)], mat_end)
            self.quad([(X0, Y1, z), (X0, Y0, z), (X0, ym, z + h), (X0, ym, z + h)], mat_end)
        else:
            xm = (X0 + X1) / 2
            self.quad([(X1, Y0, z), (X1, Y1, z), (xm, Y1, z + h), (xm, Y0, z + h)], mat_roof)
            self.quad([(X0, Y1, z), (X0, Y0, z), (xm, Y0, z + h), (xm, Y1, z + h)], mat_roof)
            self.quad([(X0, Y0, z), (X1, Y0, z), (xm, Y0, z + h), (xm, Y0, z + h)], mat_end)
            self.quad([(X1, Y1, z), (X0, Y1, z), (xm, Y1, z + h), (xm, Y1, z + h)], mat_end)
        self.foot.append(np.array([(X0, Y0, z + h), (X1, Y0, z + h), (X1, Y1, z + h), (X0, Y1, z + h)], float))


def rot_z(pts, deg):
    if not deg:
        return pts
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    out = pts.copy()
    out[:, 0] = pts[:, 0] * c - pts[:, 1] * s
    out[:, 1] = pts[:, 0] * s + pts[:, 1] * c
    return out


def draw_prop(cv, cam, prop, ox, oy, oz, rot=0.0):
    for pts, mat, uv, glow in prop.quads:
        pts = rot_z(pts, rot)
        W = pts + np.array([ox, oy, oz])
        P = cam.project(W[:, 0], W[:, 1], W[:, 2])
        e1 = pts[1] - pts[0]
        e2 = pts[3] - pts[0]
        nrm = np.cross(e1, e2)
        if np.linalg.norm(nrm) < 1e-9:
            e2 = pts[2] - pts[0]
            nrm = np.cross(e1, e2)
        if isinstance(glow, tuple):          # wall: lambert times a vertical gradient (v = 1 at the base)
            base, k = lambert(nrm), glow[1]
            sh = (lambda b, kk: (lambda u, v: b * (1.06 - kk * v)))(base, k)
        else:
            sh = glow if glow is not None else lambert(nrm)
        UV = np.array(uv if uv is not None else [(0, 1), (1, 1), (1, 0), (0, 0)], float)
        cv.tri(P[[0, 1, 2]], UV[[0, 1, 2]], mat, sh)
        cv.tri(P[[0, 2, 3]], UV[[0, 2, 3]], mat, sh)


def prop_ao_uv(prop, ox, oy, side, rot=0.0, grow=1.6):
    """The footprint of every part that stands on the paper (base z < 0.5), grown by `grow` px, as UV polygons."""
    polys = []
    for pts in prop.foot:
        base = pts[pts[:, 2] < 0.5]
        if len(base) < 3:
            continue
        W = rot_z(base, rot)[:, :2] + np.array([ox, oy])
        c = W.mean(0)
        d = W - c
        n = np.linalg.norm(d, axis=1, keepdims=True)
        W = c + d * (1 + grow / np.maximum(n, 1e-6))
        hull = convex_hull(W)
        polys.append([((x / side) + 0.5, 0.5 - (y / side)) for x, y in hull])
    return polys


def prop_shadow_uv(prop, ox, oy, side, rot=0.0):
    """Shadow polygons on the paper (UV), cast along LIGHT from every footprint point, as convex hulls."""
    polys = []
    for pts in prop.foot:
        W = rot_z(pts, rot) + np.array([ox, oy, 0])
        t = W[:, 2] / LIGHT[2]
        sx = W[:, 0] - LIGHT[0] * t
        sy = W[:, 1] - LIGHT[1] * t
        pts2 = np.stack([sx, sy], -1)
        hull = convex_hull(pts2)
        polys.append([((x / side) + 0.5, 0.5 - (y / side)) for x, y in hull])
    return polys


def convex_hull(p):
    p = sorted(set(map(tuple, np.round(p, 4))))
    if len(p) < 3:
        return p

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for q in p:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], q) <= 0:
            lo.pop()
        lo.append(q)
    for q in reversed(p):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], q) <= 0:
            hi.pop()
        hi.append(q)
    return lo[:-1] + hi[:-1]


# --------------------------------------------------------------------------------------------- face textures
def tex_windows(w, h, wall, win, cols, rows, frame=None, margin=0.12, seed=0, lit=0.25):
    """A facade: wall colour, a grid of windows; some windows lit warm."""
    S = 4
    im = Image.new("RGB", (w * S, h * S), wall)
    dr = ImageDraw.Draw(im)
    rng = np.random.default_rng(seed)
    cw = (1 - 2 * margin) / cols
    rh = (1 - 2 * margin) / rows
    for r in range(rows):
        for c in range(cols):
            x0 = (margin + c * cw + cw * 0.18) * w * S
            x1 = (margin + (c + 1) * cw - cw * 0.18) * w * S
            y0 = (margin + r * rh + rh * 0.15) * h * S
            y1 = (margin + (r + 1) * rh - rh * 0.25) * h * S
            col = (255, 226, 150) if rng.random() < lit else win
            dr.rectangle([x0, y0, x1, y1], fill=col, outline=frame)
    return np.asarray(im.resize((w * 2, h * 2), Image.LANCZOS), np.float32)


def tex_screen(w, h, seed):
    """A CRT screen showing a tiny city map: green land, grey roads, a few blocks, blue glass edge."""
    S = 8
    im = Image.new("RGB", (w * S, h * S), (40, 120, 70))
    dr = ImageDraw.Draw(im)
    rng = np.random.default_rng(seed)
    W, H = w * S, h * S
    for k in range(1, 3):
        dr.rectangle([W * k / 3 - S * 0.6, 0, W * k / 3 + S * 0.6, H], fill=(150, 150, 150))
    dr.rectangle([0, H / 2 - S * 0.6, W, H / 2 + S * 0.6], fill=(150, 150, 150))
    pal = [(230, 230, 120), (120, 170, 240), (240, 140, 110), (90, 200, 110)]
    for _ in range(7):
        x = rng.uniform(0.05, 0.85) * W
        y = rng.uniform(0.05, 0.85) * H
        dr.rectangle([x, y, x + W * 0.1, y + H * 0.12], fill=pal[rng.integers(0, 4)])
    im = im.filter(ImageFilter.GaussianBlur(S * 0.4))
    arr = np.asarray(im, np.float32)
    yy, xx = np.mgrid[0:H, 0:W]
    vig = 1 - 0.35 * (((xx / W - 0.5) ** 2 + (yy / H - 0.5) ** 2) * 3)
    glare = np.clip(1.0 - ((xx / W) * 0.9 + (yy / H) * 1.3), 0, 1) ** 2 * 70
    arr = arr * vig[..., None] + 38 + glare[..., None]
    small = Image.fromarray(arr.clip(0, 255).astype(np.uint8)).resize((w * 2, h * 2), Image.LANCZOS)
    return np.asarray(small, np.float32)


def tex_glass(w, h, bands):
    S = 4
    im = Image.new("RGB", (w * S, h * S), (70, 130, 150))
    dr = ImageDraw.Draw(im)
    for k in range(bands):
        y = (k + 0.5) / bands * h * S
        dr.rectangle([0, y - S * 0.5, w * S, y + S * 0.5], fill=(200, 215, 210))
    for k in range(1, 4):
        x = k / 4 * w * S
        dr.line([(x, 0), (x, h * S)], fill=(50, 95, 110), width=S // 2)
    grad = np.linspace(1.25, 0.8, h * S)[:, None, None]
    arr = np.asarray(im, np.float32) * grad
    return np.asarray(Image.fromarray(arr.clip(0, 255).astype(np.uint8)).resize((w * 2, h * 2), Image.LANCZOS), np.float32)


# --------------------------------------------------------------------------------------------- the two buttons
def glyph_mp(dr, tb, S):
    """Title block glyph for Multiplayer: two small linked circles (our own mark)."""
    x0, y0, x1, y1 = tb
    cy = (y0 + int(S * 0.85)) / 2
    r = (int(S * 0.85) - y0) * 0.28
    for cx in (x0 + (x1 - x0) * 0.3, x0 + (x1 - x0) * 0.7):
        dr.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(92, 104, 222), width=max(2, S // 120))
    dr.line([(x0 + (x1 - x0) * 0.3 + r, cy), (x0 + (x1 - x0) * 0.7 - r, cy)], fill=(92, 104, 222), width=max(2, S // 120))
    for k in range(4):
        yy = int(S * 0.85) + (y1 - int(S * 0.85)) * (k + 1) / 5
        dr.line([(x0 + 6, yy), (x1 - 6, yy)], fill=(160, 170, 240), width=1)


def glyph_styles(dr, tb, S):
    """Title block glyph for Styles: three small roof outlines (our own mark)."""
    x0, y0, x1, y1 = tb
    yb = int(S * 0.85) - 4
    h = (yb - y0) * 0.75
    for k, kind in enumerate(("gable", "flat", "dome")):
        cx = x0 + (x1 - x0) * (0.22 + 0.28 * k)
        w = (x1 - x0) * 0.09
        c = (92, 104, 222)
        wd = max(2, S // 140)
        if kind == "gable":
            dr.line([(cx - w, yb), (cx - w, yb - h * 0.5), (cx, yb - h), (cx + w, yb - h * 0.5), (cx + w, yb)], fill=c, width=wd)
        elif kind == "flat":
            dr.rectangle([cx - w * 0.7, yb - h, cx + w * 0.7, yb], outline=c, width=wd)
        else:
            dr.line([(cx - w, yb), (cx - w, yb - h * 0.45), (cx + w, yb - h * 0.45), (cx + w, yb)], fill=c, width=wd)
            dr.arc([cx - w, yb - h * 0.95, cx + w, yb + 0.05 * h - h * 0.45 + h * 0.0], 180, 360, fill=c, width=wd)
    for k in range(4):
        yy = int(S * 0.85) + (y1 - int(S * 0.85)) * (k + 1) / 5
        dr.line([(x0 + 6, yy), (x1 - 6, yy)], fill=(160, 170, 240), width=1)


def tex_keys(w, h):
    S = 6
    im = Image.new("RGB", (w * S, h * S), (196, 188, 166))
    dr = ImageDraw.Draw(im)
    for r in range(4):
        for c in range(12):
            x0 = (0.04 + c * 0.077) * w * S
            y0 = (0.1 + r * 0.21) * h * S
            dr.rectangle([x0, y0, x0 + 0.06 * w * S, y0 + 0.15 * h * S], fill=(236, 230, 212), outline=(150, 144, 126))
    return np.asarray(im.resize((w * 2, h * 2), Image.LANCZOS), np.float32)


def monitor(screen_seed):
    """A 1999 desktop computer: deep CRT on a short neck, screen toward the viewer, keyboard in front."""
    p = Prop()
    beige = flat((240, 232, 212))
    beige_dk = flat((206, 198, 178))
    scr = tex_sampler(tex_screen(22, 17, screen_seed))
    p.box(-8, -2, 0, 16, 12, 2.2, {"side": beige_dk, "top": beige})                  # foot
    p.box(-3, 2, 2.2, 6, 5, 3, {"side": beige_dk, "top": beige})                     # neck
    p.box(-9, 4, 6, 18, 9, 15, {"side": beige_dk, "top": beige}, shadow=True)        # tube housing (back), under the bezel top
    p.box(-6, 13, 7, 12, 5, 10, {"side": beige_dk, "top": beige}, shadow=True)       # neck of the tube
    p.box(-13, -3, 5, 26, 7.5, 22, {"side": beige, "top": beige, "south": beige})    # bezel
    p.quad([(-11.3, -3.12, 7.2), (11.3, -3.12, 7.2), (11.3, -3.12, 25.3), (-11.3, -3.12, 25.3)], flat((120, 116, 104)))  # bezel inset
    p.quad([(-10.5, -3.25, 8), (10.5, -3.25, 8), (10.5, -3.25, 24.5), (-10.5, -3.25, 24.5)], scr,
           [(0, 1), (1, 1), (1, 0), (0, 0)], glow=1.08)
    p.quad([(8.5, -3.2, 5.6), (10.0, -3.2, 5.6), (10.0, -3.2, 6.6), (8.5, -3.2, 6.6)], flat((90, 255, 120)), glow=1.0)   # power LED
    kb = tex_sampler(tex_keys(24, 8))
    p.box(-12, -16, 0, 24, 8, 1.8, {"side": beige_dk, "top": kb})                    # keyboard
    return p


def cable_prop(pts, r=0.9):
    p = Prop()
    grey = flat((60, 64, 82))
    for a, b in zip(pts[:-1], pts[1:]):
        (x0, y0), (x1, y1) = a, b
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy)
        nx, ny = -dy / L * r, dx / L * r
        p.quad([(x0 - nx, y0 - ny, 0.3), (x1 - nx, y1 - ny, 0.3), (x1 + nx, y1 + ny, 0.3), (x0 + nx, y0 + ny, 0.3)], grey)
    return p


def build_mp(side):
    m1 = monitor(3)
    m2 = monitor(7)
    cable = cable_prop([(-22, 16), (-12, 26), (2, 22), (14, 27), (24, 14)])
    # (prop, x, y, rot) in paper-plane px, origin = paper centre, +Y away from the viewer
    return [(cable, 0, 0, 0), (m1, -22, -4, -14), (m2, 23, -6, 16)]


def build_styles(side):
    out = []
    # 1. brick townhouse with a gable roof
    brick = tex_sampler(tex_windows(14, 16, (150, 72, 52), (60, 70, 90), 2, 3, frame=(230, 220, 200), seed=1))
    brick_e = tex_sampler(tex_windows(12, 16, (132, 62, 46), (55, 62, 80), 2, 3, frame=(220, 210, 190), seed=2))
    roof = flat((78, 80, 96))
    h1 = Prop()
    h1.box(-7, -6, 0, 14, 12, 16, {"side": brick_e, "south": brick, "top": flat((120, 60, 46))})
    h1.gable(-8, -7, 16, 16, 14, 8, roof, flat((140, 66, 50)), ridge_x=True)
    h1.box(3, 1, 18, 3, 3, 9, {"side": flat((140, 66, 50)), "top": flat((60, 50, 50))}, shadow=False)   # chimney
    h1.quad([(-1.6, -6.05, 0), (1.6, -6.05, 0), (1.6, -6.05, 5.5), (-1.6, -6.05, 5.5)], flat((70, 46, 36)))   # door
    out.append((h1.scaled(1.35), -27, 6, 0))
    # 2. classical hall: cream block, columns, pediment
    cream = flat((236, 228, 206))
    cream_dk = flat((210, 200, 176))
    h2 = Prop()
    h2.box(-12.5, -11, 0, 25, 20, 1.1, {"side": cream_dk, "top": cream})
    h2.box(-11, -9, 1.1, 22, 18, 1.1, {"side": cream_dk, "top": cream})
    h2.box(-9, -4, 2.2, 18, 11, 14, {"side": tex_sampler(tex_windows(18, 14, (226, 216, 192), (110, 100, 90), 4, 2, seed=3, lit=0.0)), "top": cream})
    for k in range(5):
        cx = -8.4 + k * 3.95
        h2.box(cx, -8.2, 2.2, 1.6, 1.6, 14, {"side": flat((246, 240, 224)), "top": cream}, shadow=False)
    h2.box(-10, -9, 16.2, 20, 16.5, 2, {"side": cream_dk, "top": cream})
    h2.gable(-10, -9, 18.2, 20, 16.5, 5, flat((170, 160, 140)), cream, ridge_x=False)
    out.append((h2.scaled(1.35), 2, -4, 0))
    # 3. glass tower
    glass = tex_sampler(tex_glass(10, 40, 9))
    glass_e = tex_sampler(tex_glass(10, 40, 9))
    h3 = Prop()
    h3.box(-5.5, -5.5, 0, 11, 11, 40, {"side": glass_e, "south": glass, "top": flat((170, 190, 195))})
    h3.box(-4.5, -4.5, 40, 9, 9, 2.5, {"side": flat((170, 182, 190)), "top": flat((200, 210, 214))})
    h3.box(-2.5, -2.5, 42.5, 5, 5, 4, {"side": flat((150, 160, 170)), "top": flat((190, 200, 205))})
    h3.box(-0.4, -0.4, 46.5, 0.8, 0.8, 6, {"side": flat((200, 200, 205)), "top": flat((230, 230, 230))}, shadow=False)   # mast
    out.append((h3.scaled(1.2), 28, 12, 0))
    return out


BUTTONS = {
    "mp": dict(build=build_mp, glyph=glyph_mp, seed=11, side=104, yaw=27.0),
    "styles": dict(build=build_styles, glyph=glyph_styles, seed=23, side=104, yaw=29.0),
}


def render_button(key, ss=4):
    spec = BUTTONS[key]
    side = spec["side"]
    cam = Camera(yaw_deg=spec["yaw"], cy=FH / 2 + 10)
    props = spec["build"](side)
    shadows, ao = [], []
    for prop, x, y, rot in props:
        shadows += prop_shadow_uv(prop, x, y, side, rot)
        ao += prop_ao_uv(prop, x, y, side, rot)
    tex = paper_texture(512, spec["seed"], spec["glyph"], shadows, ao)
    frames = []
    for f in range(NFR):
        cv = Canvas(FW, FH, ss)
        draw_paper(cv, cam, side, f, tex)
        for prop, x, y, rot in props:
            u = x / side + 0.5
            v = 0.5 - y / side
            z = float(paper_height(np.array(u), np.array(v), f))
            draw_prop(cv, cam, prop, x, y, z + 0.4, rot)
        frames.append(cv.result())
    sheet = np.zeros((FH * 2, FW * 4, 4), np.uint8)
    for k, fr in enumerate(frames):
        r, c = divmod(k, 4)
        sheet[r * FH:(r + 1) * FH, c * FW:(c + 1) * FW] = fr
    return sheet


def write_bmp32(path, rgba):
    """32-bit BI_RGB BMP, bottom-up, BGRA with straight alpha in the 4th byte (the mod reads it as is)."""
    h, w = rgba.shape[:2]
    bgra = rgba[::-1, :, [2, 1, 0, 3]].tobytes()
    hdr = struct.pack("<2sIHHI", b"BM", 14 + 40 + len(bgra), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 32, 0, len(bgra), 2835, 2835, 0, 0)
    with open(path, "wb") as fh:
        fh.write(hdr + info + bgra)


def main(argv):
    if len(argv) >= 2 and argv[0] == "render":
        out = argv[1]
        ss = int(argv[argv.index("--ss") + 1]) if "--ss" in argv else 4
        os.makedirs(out, exist_ok=True)
        for key in BUTTONS:
            sheet = render_button(key, ss)
            write_bmp32(os.path.join(out, "menubtn_%s.bmp" % key), sheet)
            Image.fromarray(sheet).save(os.path.join(out, "menubtn_%s.png" % key))
            print("menubtn_%s: %dx%d (frames %dx%d)" % (key, sheet.shape[1], sheet.shape[0], FW, FH))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
