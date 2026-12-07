#!/usr/bin/env python3
"""menubtn_render.py - renders NEW main-menu button sheets in the stock recipe (stream menubtn, 2026-12-06).

Everything here is our own art, drawn from numbers: no stock pixel is read. The recipe was measured on the stock
sheets with menubtn_art.py (MAIN.IXF 0x22729932..38), see verify/menubtn/RESULTS.md "Recipe":

  - a sheet of paper seen from above at a slant: square, yaw ~28 deg, vertical squash ~0.77 (Terreno: T->R (98,39),
    T->L (-52,77)), mild perspective;
  - paper over-exposed white with a blue cast (230..255, 240..255, 255), soft blue clouds down to (173,186,255), a faint
    grid (165,178,247), a heavy inset border (115,130,231) and a title block in the near corner;
  - a pre-rendered 3D prop standing on the paper, lit from the upper left;
  - 8 frames, a loop, the paper fluttering by about 2 px at the corners (corner extremes move 0..3 px), and the props
    animated (round 2: stock frames change 7.6..16.8 grey levels on 27..49% of their pixels per step, ours 9..11 on 36..45%);
  - transparent outside (the game keys magenta; the edge ring is blended with the picture behind at run time);
  - the title block is drawn empty: the mod copies the MAXIS ring and letters into it at run time from the game's own
    sheet, using the per-frame block surface appended after the BMP pixels ("MBTS" trailer v2, see write_bmp32);
  - round 3: the near corner with the block moves as one rigid piece (paper_height), the block's bottom and right sides
    lie on the inset border, stock stroke weights and ink, no fill, no grid inside the block.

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
AMP, WAVE_K = 2.2, 6.0            # flutter height (px) and wave number (radians per unit of u/v). Round 4 (owner: the sheet in
                                  # the animation does not follow the stock style): round 2's 2.6 / 10.0 bent the edges into
                                  # S-curves (edge off its line by up to 3.5 px, near corner travel 4 px, near edge turn 4.4 deg)
                                  # where the stock sheets bend as a whole (Terreno, Preferencias: 1.0..2.4 px, 2 px, 2.5..3.2
                                  # deg). Now 1.0..2.6 px, 2..3 px, 3.1 deg, and the light on the paper changes 6.0..8.0 grey
                                  # levels on 22..32% of its pixels per step (stock paper only: 6.3..11.8 on 21..37%)
PAPER_AMB, PAPER_DIF, SHEEN = 0.62, 0.50, 0.75
HALF = LIGHT + np.array([0.0, -0.64, 0.77])   # Blinn half vector (the viewer is above, toward -Y)
HALF = HALF / np.linalg.norm(HALF)
TB_UV = (0.722, 0.790, 0.955, 0.955)   # title block (u0, v0, u1, v1). Round 4: the stock block is a near-constant SHARE of
                                        # the paper, not a screen size: its long side is 0.21..0.24 of the paper's near-left
                                        # edge on Cargar (46 of 202 px), Terreno (24 of 103), Preferencias (23 of 108) and Nueva
                                        # (about 45 of 185); only Escenario is 0.40 (34 of 85, its paper is small in the frame).
                                        # Rounds 2..3 used 0.40 (40 x 22 px on our 100 px edge). Now 24 x 14 px, the size of
                                        # Terreno's and Preferencias' blocks, whose frames and papers match ours (103 / 108 px).
                                        # Round 3: u1 = v1 = the centre of the inset border (0.9235..0.945), because on every
                                        # stock sheet the block's bottom side IS the border and its right heavy side sits on
                                        # the right border (round 2 floated it 1..4 px inside, on the faint inner line)
TB_MESH = (16, 8)                       # round 3: the block is sent to the mod as a (16+1) x (8+1) grid of screen points per
                                        # frame, the paper surface itself, so the stamp rides the ripple (round 2 sent 3
                                        # corners: an affine map that missed the curved paper by 1.2..3.9 px per frame)
BORDER = (0.045, 5 / 512, (128, 146, 236))   # round 4: the inset border, (centre from the edge, width, colour), in UV.
                                        # Every stock sheet has ONE thin line (1 px of (123..148, 142..162, 222..255)) 2..3 px
                                        # inside the paper edge; rounds 1..3 drew a 2.2 px (92,104,222) line 4..5 px in plus a
                                        # faint second line (INNER_LINE)
INNER_LINE = False
TB_HEAVY = 9 / 512                      # the block's heavy short sides (stock Terreno / Preferencias at this block size: about
                                        # half the darkness of round 3's 2.8 px across a row)
TB_THIN = (100, 116, 226)               # the block's thin top side (stock: the border's weight, a little darker)
EDGE = (6.5, (46, 66, 82), (40, 58, 72))  # round 4: the board's edge under the two near sides (depth px, colour facing the
                                        # viewer, colour facing right). Stock: a dark slate band (41..49, 60..85, 66..90),
                                        # 3..4 px tall on screen, on every sheet; rounds 1..3 drew 1.3 px of (150,160,205)
RIGID_M, RIGID_FALL, RIGID_TILT = 0.05, 0.22, (3.4, 2.6)       # round 3: the near corner moves as one rigid piece like stock (margin around the
                                        # block, then a smooth fall-off to the free ripple, in UV)



# --------------------------------------------------------------------------------------------- rasterizer
class Canvas:
    def __init__(self, w, h, ss):
        self.ss = ss
        self.W, self.H = w * ss, h * ss
        self.col = np.zeros((self.H, self.W, 3), np.float32)
        self.z = np.full((self.H, self.W), np.inf, np.float32)
        self.tag = np.zeros((self.H, self.W), np.uint8)   # 1 paper, 2 prop (the stamp check)
        self.cur = 1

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
        self.tag[y0:y1 + 1, x0:x1 + 1][m] = self.cur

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
def paper_texture(size, seed, shadows, ao=None, deco=None):
    """Blueprint paper: white with a blue cast, blue clouds, faint grid, heavy inset border, title block (our own glyph,
    not the stock stamp). shadows: list of polygons in 0..1 UV to darken (prop shadows)."""
    base = np.array([244, 248, 255], np.float32)
    cloud = np.array([166, 180, 255], np.float32)
    n = 0.55 * smooth_noise(size, 4, seed) + 0.45 * smooth_noise(size, 9, seed + 1)
    yy, xx = np.mgrid[0:size, 0:size] / float(size)
    t = np.clip((n - 0.34) * 2.0 + 0.22 * (xx + yy - 1.0), 0, 1) ** 1.1
    img = base[None, None, :] * (1 - t[..., None]) + cloud[None, None, :] * t[..., None]
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8))
    S = size
    u0, v0, u1, v1 = TB_UV
    tb = [u0 * S, v0 * S, u1 * S, v1 * S]
    # grid and the faint inner border go on their own layer, cleared inside the title block: on the stock sheets no grid
    # line runs through the block (Cargar 0x22729932, Inicial 0x22729937), the paper inside it is the same paper as
    # around it (Cargar: inside (192,205,255), beside it (198,214,255)). Round 2 filled the block lighter (240,245,255).
    lay = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    dl = ImageDraw.Draw(lay)
    grid = (166, 178, 248, 255)
    lw = max(1, S // 130)
    for k in range(1, 8):
        p = int(S * (0.07 + 0.86 * k / 8))
        dl.line([(p, int(S * 0.07)), (p, int(S * 0.93))], fill=grid, width=lw)
        dl.line([(int(S * 0.07), p), (int(S * 0.93), p)], fill=grid, width=lw)
    if INNER_LINE:                                              # round 1..3: a faint second line inside the border
        b1 = int(S * 0.085)
        dl.rectangle([b1, b1, S - b1, S - b1], outline=(130, 142, 236, 255), width=lw)
    dl.rectangle([tb[0] - 1, tb[1] - 1, S, S], fill=(0, 0, 0, 0))
    im = Image.alpha_composite(im.convert("RGBA"), lay).convert("RGB")
    dr = ImageDraw.Draw(im)
    bw = max(1, round(S * BORDER[1]))
    b0 = round(S * BORDER[0] - bw / 2)                         # the box is drawn inward from b0: centre at BORDER[0]
    dr.rectangle([b0, b0, S - 1 - b0, S - 1 - b0], outline=BORDER[2], width=bw)
    # title block in the stock layout (measured on Cargar, Escenario, Inicial and Nueva frame 0): its bottom side is the
    # inset border itself, its right heavy side lies on the right border, a heavy left side and a thin top side close it.
    # Stock weights and ink: heavy sides 2..3 px of (33..41, 43..53, 137..161), thin sides 1 px; round 2 drew 1 px heavy
    # sides of (74,84,190) and a 0.4 px top side that the blur erased. The MAXIS ring and letters are NOT drawn here: the
    # mod copies them from the game's own sheet at run time.
    ink = (36, 46, 150)
    hw = max(3, round(S * TB_HEAVY))                  # round 4: 9 px of 512 = 1.7 px (round 3: 14 = 2.8 px)
    tw = max(1, round(S * 0.0095))                    # 5 px = 1 px
    dr.line([(tb[0], tb[1] + tw / 2), (tb[2], tb[1] + tw / 2)], fill=TB_THIN, width=tw)
    dr.line([(tb[0] + hw / 2, tb[1]), (tb[0] + hw / 2, tb[3] + tw / 2)], fill=ink, width=hw)
    dr.line([(tb[2], tb[1]), (tb[2], tb[3] + tw / 2)], fill=ink, width=hw)
    if deco:
        deco(dr, S)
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


def _curl(u, v):
    return 3.2 * (np.abs(2 * u - 1) ** 3 + np.abs(2 * v - 1) ** 3) + 2.4 * ((u + v - 1.0) ** 2)


def _rigid_plane():
    """Least-squares plane of the curl over the near-corner region (the block plus RIGID_M, out to the paper edges)."""
    u0, v0 = TB_UV[0] - RIGID_M, TB_UV[1] - RIGID_M
    uu, vv = np.meshgrid(np.linspace(u0, 1, 24), np.linspace(v0, 1, 24))
    A = np.stack([np.ones(uu.size), uu.ravel() - 1, vv.ravel() - 1], 1)
    return np.linalg.lstsq(A, _curl(uu, vv).ravel(), rcond=None)[0]


RIGID_PLANE = _rigid_plane()


def rigid_weight(u, v):
    """1 on the near corner (block + RIGID_M, to the paper edges), smooth fall-off to 0 over RIGID_FALL of UV."""
    du = np.maximum(0.0, (TB_UV[0] - RIGID_M) - u)
    dv = np.maximum(0.0, (TB_UV[1] - RIGID_M) - v)
    x = np.clip(1.0 - np.sqrt(du * du + dv * dv) / RIGID_FALL, 0, 1)
    return x * x * (3 - 2 * x)


def paper_height(u, v, f, amp=None):
    """Flutter: a wave travelling across the sheet (1.4 crests on the diagonal), one loop over 8 frames, larger at the
    free corners, plus a slow rock. Round 2 (owner: "make sure they are animated"): the stock sheets change 10..17 grey
    levels on 28..49% of their pixels from one frame to the next, round 1 changed 5 on 12%, so the slope of the wave
    (what moves the light on the paper) is 3x round 1's while the corner travel stays 0..3 px like stock.
    Round 3 (owner: the MAXIS stamp does not follow the sheet): on the stock sheets the near corner with the stamp moves
    as one rigid piece (stamp dy 2.2..2.4 px, dx <= 0.4 px, the near edge turns 2.5..3.4 deg over the loop), while ours
    curled and rippled under the block (the near edge turned 8.6 deg and the block sat 6.5 deg off the paper edges
    beside it). So the near corner is a plane (the curl's plane fit there) that rises and falls with the wave's value at
    the block centre and keeps the slow rock; the free ripple takes over beyond RIGID_FALL."""
    amp = AMP if amp is None else amp
    ph = 2 * math.pi * f / NFR
    env = 0.45 + 0.55 * (np.abs(u - 0.5) + np.abs(v - 0.5))
    rock = 0.9 * np.sin(ph + 1.0) * (u - 0.5) + 0.7 * np.cos(ph) * (v - 0.5)
    free = _curl(u, v) + amp * env * np.sin(ph - WAVE_K * (0.8 * u + 0.6 * v)) + rock
    uc, vc = (TB_UV[0] + TB_UV[2]) / 2, (TB_UV[1] + TB_UV[3]) / 2
    envc = 0.45 + 0.55 * (abs(uc - 0.5) + abs(vc - 0.5))
    a, b, c = RIGID_PLANE
    tilt = RIGID_TILT[0] * math.sin(ph + 1.0) * (u - uc) + RIGID_TILT[1] * math.cos(ph) * (v - vc)   # stock: 2.5..3.4 deg
    rigid = a + b * (u - 1) + c * (v - 1) + amp * envc * math.sin(ph - WAVE_K * (0.8 * uc + 0.6 * vc)) + rock + tilt
    w = rigid_weight(u, v)
    return free * (1 - w) + rigid * w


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
            nn = nz / np.linalg.norm(nz)
            sh = lambert(nz, amb=PAPER_AMB, dif=PAPER_DIF) + SHEEN * (max(0.0, float(nn @ HALF)) ** 6 - 0.26)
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
        bot = cam.project(X, Y, Z - EDGE[0])
        for k in range(n):
            PP1 = np.array([top[k], top[k + 1], bot[k + 1]])
            PP2 = np.array([top[k], bot[k + 1], bot[k]])
            UV = np.array([[0, 0], [0, 0], [0, 1]], float), np.array([[0, 0], [0, 1], [0, 1]], float)
            c = flat(EDGE[1] if edge == "near_u" else EDGE[2])
            shade = lambda u, v: 1.12 - 0.24 * v                 # lit along the top lip, darker toward the bottom
            cv.tri(PP1, UV[0], c, shade)
            cv.tri(PP2, UV[1], c, shade)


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


def tex_screen(w, h, seed, f=0):
    """A CRT screen showing a tiny city map: green land, grey roads, a few blocks, blue glass edge. Frame f scrolls the
    map one eighth of its width (a loop over 8 frames) and blinks a cursor, so the screen moves on hover."""
    S = 8
    W, H = w * S, h * S
    big = Image.new("RGB", (W * 2, H), (40, 120, 70))
    dr = ImageDraw.Draw(big)
    rng = np.random.default_rng(seed)
    for k in range(6):
        x = W * k / 3
        dr.rectangle([x - S * 0.6, 0, x + S * 0.6, H], fill=(150, 150, 150))
    dr.rectangle([0, H / 2 - S * 0.6, W * 2, H / 2 + S * 0.6], fill=(150, 150, 150))
    pal = [(230, 230, 120), (120, 170, 240), (240, 140, 110), (90, 200, 110)]
    blocks = [(rng.uniform(0.0, 0.9) * W, rng.uniform(0.05, 0.85) * H, pal[rng.integers(0, 4)]) for _ in range(7)]
    for x, y, c in blocks:
        for dx in (0, W):
            dr.rectangle([x + dx, y, x + dx + W * 0.1, y + H * 0.12], fill=c)
    off = int(round(W * (f % NFR) / NFR))
    im = big.crop((off, 0, off + W, H))
    if f % 2 == 0:
        ImageDraw.Draw(im).rectangle([W * 0.08, H * 0.78, W * 0.2, H * 0.9], fill=(230, 255, 230))   # cursor
    im = im.filter(ImageFilter.GaussianBlur(S * 0.4))
    arr = np.asarray(im, np.float32)
    yy, xx = np.mgrid[0:H, 0:W]
    vig = 1 - 0.35 * (((xx / W - 0.5) ** 2 + (yy / H - 0.5) ** 2) * 3)
    glare = np.clip(1.0 - ((xx / W) * 0.9 + (yy / H) * 1.3), 0, 1) ** 2 * 70
    arr = arr * vig[..., None] + 38 + glare[..., None]
    small = Image.fromarray(arr.clip(0, 255).astype(np.uint8)).resize((w * 2, h * 2), Image.LANCZOS)
    return np.asarray(small, np.float32)


def tex_glass(w, h, bands, f=None):
    """Curtain wall: blue-green glass, light floor bands, mullions. f: a bright diagonal glint that sweeps down the
    tower once per 8-frame loop (None: no glint)."""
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
    if f is not None:
        yy, xx = np.mgrid[0:h * S, 0:w * S]
        c = (-0.25 + 1.5 * (f % NFR) / NFR) * h * S         # band centre, top to bottom over the loop
        d = (yy + 0.6 * xx * h / w * 0.25) - c
        g = np.exp(-(d / (h * S * 0.07)) ** 2)[..., None]
        arr = arr * (1 - 0.65 * g) + np.array([250, 252, 255], np.float32) * (0.65 * g)
    return np.asarray(Image.fromarray(arr.clip(0, 255).astype(np.uint8)).resize((w * 2, h * 2), Image.LANCZOS), np.float32)


# --------------------------------------------------------------------------------------------- the two buttons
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


def monitor(screen_seed, f=0, led_phase=0):
    """A 1999 desktop computer: deep CRT on a short neck, screen toward the viewer, keyboard in front. Frame f scrolls
    the screen and blinks the drive LED (on every other frame pair, out of phase between the two computers)."""
    p = Prop()
    beige = flat((240, 232, 212))
    beige_dk = flat((206, 198, 178))
    scr = tex_sampler(tex_screen(22, 17, screen_seed, f))
    p.box(-8, -2, 0, 16, 12, 2.2, {"side": beige_dk, "top": beige})                  # foot
    p.box(-3, 2, 2.2, 6, 5, 3, {"side": beige_dk, "top": beige})                     # neck
    p.box(-9, 4, 6, 18, 9, 15, {"side": beige_dk, "top": beige}, shadow=True)        # tube housing (back), under the bezel top
    p.box(-6, 13, 7, 12, 5, 10, {"side": beige_dk, "top": beige}, shadow=True)       # neck of the tube
    p.box(-13, -3, 5, 26, 7.5, 22, {"side": beige, "top": beige, "south": beige})    # bezel
    p.quad([(-11.3, -3.12, 7.2), (11.3, -3.12, 7.2), (11.3, -3.12, 25.3), (-11.3, -3.12, 25.3)], flat((120, 116, 104)))  # bezel inset
    p.quad([(-10.5, -3.25, 8), (10.5, -3.25, 8), (10.5, -3.25, 24.5), (-10.5, -3.25, 24.5)], scr,
           [(0, 1), (1, 1), (1, 0), (0, 0)], glow=1.08)
    p.quad([(8.5, -3.2, 5.6), (10.0, -3.2, 5.6), (10.0, -3.2, 6.6), (8.5, -3.2, 6.6)], flat((90, 255, 120)), glow=1.0)   # power LED
    led = (255, 190, 60) if ((f + led_phase) // 2) % 2 == 0 else (110, 80, 40)
    p.quad([(5.5, -3.2, 5.6), (7.0, -3.2, 5.6), (7.0, -3.2, 6.6), (5.5, -3.2, 6.6)], flat(led), glow=1.0)        # drive LED
    kb = tex_sampler(tex_keys(24, 8))
    p.box(-12, -16, 0, 24, 8, 1.8, {"side": beige_dk, "top": kb})                    # keyboard
    return p


MP_CABLE = [(-24, 21), (-22, 32), (-10, 39), (6, 38), (20, 36), (25, 21)]   # paper-plane px, origin = paper centre, +Y away


def polyline_at(pts, t):
    """Point at fraction t (0..1) of the polyline's length."""
    pts = np.asarray(pts, float)
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    d = (t % 1.0) * seg.sum()
    for k, L in enumerate(seg):
        if d <= L or k == len(seg) - 1:
            return pts[k] + (pts[k + 1] - pts[k]) * min(1.0, d / max(L, 1e-9))
        d -= L


def deco_mp(side, f):
    """The cable lies on the paper (drawn into its texture, so it rides the flutter) and two data packets run along it,
    one each way, once per 8-frame loop (round 1 drew the cable as a prop 0.3 px over the paper: the flutter hid it on
    some frames)."""
    def uv(p):
        return ((p[0] / side) + 0.5, 0.5 - (p[1] / side))

    def draw(dr, S):
        pts = [(uv(p)[0] * S, uv(p)[1] * S) for p in MP_CABLE]
        dr.line([(x + S * 0.006, y + S * 0.008) for x, y in pts], fill=(170, 180, 232), width=max(2, S // 110), joint="curve")
        dr.line(pts, fill=(52, 56, 76), width=max(2, S // 140), joint="curve")
        for t in ((f % NFR) / NFR, 1.0 - ((f + 4) % NFR) / NFR):
            x, y = uv(polyline_at(MP_CABLE, 0.08 + 0.84 * t))
            x, y = x * S, y * S
            for r, c in ((S * 0.026, (190, 255, 170)), (S * 0.017, (120, 240, 110)), (S * 0.009, (250, 255, 230))):
                dr.ellipse([x - r, y - r, x + r, y + r], fill=c)
    return draw


def build_mp(side, f=0):
    m1 = monitor(3, f, 0)
    m2 = monitor(7, f, 2)
    # (prop, x, y, rot) in paper-plane px, origin = paper centre, +Y away from the viewer
    return [(m1, -22, 5, -14), (m2, 23, 4, 16)]   # round 2: 9-10 px further back, clear of the bigger title block


def flag_prop(f, w=9.0, h=5.5, n=6):
    """A pennant on a pole: the cloth waves (a travelling sine across it), one loop over 8 frames."""
    p = Prop()
    p.box(-0.35, -0.35, 0, 0.7, 0.7, 13, {"side": flat((90, 84, 76)), "top": flat((200, 190, 150))}, shadow=False)
    cloth = flat((200, 40, 44))
    cloth_b = flat((150, 26, 32))
    ph = 2 * math.pi * f / NFR
    xs = np.linspace(0, w, n + 1)
    ys = 1.6 * (xs / w) * np.sin(ph - 1.9 * xs / w * math.pi)
    for k in range(n):
        a = (xs[k], ys[k]); b = (xs[k + 1], ys[k + 1])
        q = [(a[0], a[1], 13 - h), (b[0], b[1], 13 - h - 0.25 * k / n), (b[0], b[1], 13 - 0.25 * k / n), (a[0], a[1], 13)]
        p.quad(q, cloth if (ys[k + 1] - ys[k]) <= 0 else cloth_b)
    return p


def build_styles(side, f=0):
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
    # 2. classical hall: cream block, columns, pediment, a flag on the ridge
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
    fl = flag_prop(f)
    for pts, m, uvq, g in fl.quads:
        h2.quads.append((pts + np.array([0.0, -0.75, 23.2]), m, uvq, g))
    out.append((h2.scaled(1.35), 0, 4, 0))   # round 2: 8 px back, clear of the bigger title block
    # 3. glass tower, a glint sweeping down its glass, a red beacon on the mast
    glass = tex_sampler(tex_glass(10, 40, 9, f))
    glass_e = tex_sampler(tex_glass(10, 40, 9, (f + 1) % NFR))
    h3 = Prop()
    h3.box(-5.5, -5.5, 0, 11, 11, 40, {"side": glass_e, "south": glass, "top": flat((170, 190, 195))})
    h3.box(-4.5, -4.5, 40, 9, 9, 2.5, {"side": flat((170, 182, 190)), "top": flat((200, 210, 214))})
    h3.box(-2.5, -2.5, 42.5, 5, 5, 4, {"side": flat((150, 160, 170)), "top": flat((190, 200, 205))})
    h3.box(-0.4, -0.4, 46.5, 0.8, 0.8, 6, {"side": flat((200, 200, 205)), "top": flat((230, 230, 230))}, shadow=False)   # mast
    on = f % 4 in (0, 1)
    h3.box(-0.9, -0.9, 52.5, 1.8, 1.8, 1.6, {"side": flat((255, 60, 50) if on else (120, 40, 40))}, shadow=False)
    out.append((h3.scaled(1.2), 28, 12, 0))
    return out


def smoke_styles(side, f, cam):
    """Chimney smoke: four puffs rise from the townhouse chimney, grow and fade, each a quarter of the loop apart
    (the stock Escenario sheet has its smoke column the same way, drawn past the paper's edge)."""
    k = 1.35
    cx, cy, cz = (-27 + 4.5 * k, 6 + 2.5 * k, 27 * k)
    u, v = cx / side + 0.5, 0.5 - cy / side
    z0 = float(paper_height(np.array(u), np.array(v), f)) + 0.4
    puffs = []
    for j in range(4):
        a = ((f + j * NFR / 4.0) % NFR) / NFR
        P = cam.project(np.array(cx + 7.0 * a), np.array(cy + 3.0 * a), np.array(cz + z0 + 1.0 + 30 * a))
        puffs.append((float(P[0]), float(P[1]), 2.4 + 5.0 * a, 0.9 * (1 - a) ** 0.9))
    return puffs


def composite_puffs(fr, puffs, col=(104, 106, 116)):
    """Soft round puffs over an RGBA frame (straight alpha), premultiplied 'over'."""
    h, w = fr.shape[:2]
    rgb = fr[..., :3].astype(np.float32)
    a = fr[..., 3].astype(np.float32) / 255.0
    pre = rgb * a[..., None]
    yy, xx = np.mgrid[0:h, 0:w] + 0.5
    c = np.array(col, np.float32)
    for x, y, r, al in puffs:
        g = np.exp(-(((xx - x) ** 2 + (yy - y) ** 2) / (r * r))) * al
        g = np.where(g < 0.02, 0, g)
        shade = 1.0 + 0.35 * np.clip((y - yy) / max(r, 1e-3), 0, 1)    # upper half lit a little
        pre = pre * (1 - g[..., None]) + (c * shade[..., None]) * g[..., None]
        a = a * (1 - g) + g
    out = np.where(a[..., None] > 0, pre / np.maximum(a[..., None], 1e-6), 0)
    return np.dstack([np.clip(out, 0, 255), np.clip(a * 255, 0, 255)]).round().astype(np.uint8)


BUTTONS = {
    "mp": dict(build=build_mp, deco=deco_mp, smoke=None, seed=11, side=104, yaw=27.0),
    "styles": dict(build=build_styles, deco=None, smoke=smoke_styles, seed=23, side=104, yaw=29.0),
}


def stamp_check(cv, cam, side, f, key):
    """The mod prints the MAXIS ink on every pixel of the block window, so no prop may cover it: fail if one does."""
    u0, v0, u1, v1 = TB_UV
    uu, vv = np.meshgrid(np.linspace(u0, u1, 60), np.linspace(v0, v1, 40))
    P = cam.project((uu - 0.5) * side, (0.5 - vv) * side, paper_height(uu, vv, f))
    xs = np.clip((P[..., 0] * cv.ss).astype(int), 0, cv.W - 1)
    ys = np.clip((P[..., 1] * cv.ss).astype(int), 0, cv.H - 1)
    bad = int((cv.tag[ys, xs] == 2).sum())
    if bad:
        raise SystemExit("menubtn_%s frame %d: a prop covers %d of 2400 points of the title block" % (key, f, bad))


def render_button(key, ss=4):
    """-> (sheet RGBA, stamp map: per frame the title block as a (ns+1) x (nt+1) grid of frame-pixel points, s along the
    long side (u), t along the short side (v), row-major by t; the same surface the paper is drawn with)."""
    spec = BUTTONS[key]
    side = spec["side"]
    cam = Camera(yaw_deg=spec["yaw"], cy=FH / 2 + 10)
    shadows, ao = [], []
    for prop, x, y, rot in spec["build"](side, 0):
        shadows += prop_shadow_uv(prop, x, y, side, rot)
        ao += prop_ao_uv(prop, x, y, side, rot)
    frames, smap = [], []
    for f in range(NFR):
        deco = spec["deco"](side, f) if spec["deco"] else None
        tex = paper_texture(512, spec["seed"], shadows, ao, deco)
        cv = Canvas(FW, FH, ss)
        draw_paper(cv, cam, side, f, tex)
        cv.cur = 2
        for prop, x, y, rot in spec["build"](side, f):
            u = x / side + 0.5
            v = 0.5 - y / side
            z = float(paper_height(np.array(u), np.array(v), f))
            draw_prop(cv, cam, prop, x, y, z + 0.4, rot)
        fr = cv.result()
        stamp_check(cv, cam, side, f, key)
        if spec["smoke"]:
            fr = composite_puffs(fr, spec["smoke"](side, f, cam))
        frames.append(fr)
        u0, v0, u1, v1 = TB_UV
        ns, nt = TB_MESH
        S_, T_ = np.meshgrid(np.linspace(0, 1, ns + 1), np.linspace(0, 1, nt + 1))   # row-major: t rows, s columns
        uu, vv = u0 + S_ * (u1 - u0), v0 + T_ * (v1 - v0)
        P = cam.project((uu - 0.5) * side, (0.5 - vv) * side, paper_height(uu, vv, f))
        cs = [float(c) for c in P[..., :2].reshape(-1)]
        smap.append(cs)
    sheet = np.zeros((FH * 2, FW * 4, 4), np.uint8)
    for k, fr in enumerate(frames):
        r, c = divmod(k, 4)
        sheet[r * FH:(r + 1) * FH, c * FW:(c + 1) * FW] = fr
    return sheet, smap


def write_bmp32(path, rgba, smap=None):
    """32-bit BI_RGB BMP, bottom-up, BGRA with straight alpha in the 4th byte (the mod reads it as is). smap: appended
    after the pixels as "MBTS", u32 version 2, u32 frames, u32 ns, u32 nt, then per frame (ns+1)*(nt+1) points of 2
    float32 (the title block's surface in frame pixels, row-major by t). Image readers stop at the pixels; the mod reads
    it to place the MAXIS stamp it copies at run time. (Version 1, round 2: 3 corners per frame.)"""
    h, w = rgba.shape[:2]
    bgra = rgba[::-1, :, [2, 1, 0, 3]].tobytes()
    tail = b""
    if smap:
        ns, nt = TB_MESH
        assert all(len(c) == (ns + 1) * (nt + 1) * 2 for c in smap)
        tail = struct.pack("<4sIIII", b"MBTS", 2, len(smap), ns, nt) + b"".join(struct.pack("<%df" % len(c), *c) for c in smap)
    hdr = struct.pack("<2sIHHI", b"BM", 14 + 40 + len(bgra) + len(tail), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 32, 0, len(bgra), 2835, 2835, 0, 0)
    with open(path, "wb") as fh:
        fh.write(hdr + info + bgra + tail)


def main(argv):
    if len(argv) >= 2 and argv[0] == "render":
        out = argv[1]
        ss = int(argv[argv.index("--ss") + 1]) if "--ss" in argv else 4
        os.makedirs(out, exist_ok=True)
        for key in BUTTONS:
            sheet, smap = render_button(key, ss)
            write_bmp32(os.path.join(out, "menubtn_%s.bmp" % key), sheet, smap)
            Image.fromarray(sheet).save(os.path.join(out, "menubtn_%s.png" % key))
            print("menubtn_%s: %dx%d (frames %dx%d)" % (key, sheet.shape[1], sheet.shape[0], FW, FH))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
