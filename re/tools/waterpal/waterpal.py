#!/usr/bin/env python3
r"""waterpal.py - water colour options for SC3U (Res\Dirt\PALETTE\PALWATER.BMP), 2026-12-22.

The game colours each water corner with palWater[depth], depth = water level - ground height (SIMDIRT 0x10013fab,
re/analysis/WATER_LOOK.md 1.2). The file is a 1 x 256 24-bit BMP, stored bottom-up: the LAST stored row is depth 0.
Shipped cities use depths 0..72 only (median 1..15, verify/waterpal/RESULTS.md), so the colour ramp of every option is
spent on 0..70 and stays nearly flat below that.

Each option is a few (depth, R, G, B) stops, joined by a monotone cubic so there are no kinks. All colours are ours.

  py waterpal.py build <stock PALWATER.BMP> <outdir>     # <outdir>/<name>/PALWATER.BMP, one per option
  py waterpal.py edges <stock PALETTE dir> <outdir>      # TEST ONLY, do not commit or ship: <outdir>/<name>/ PALWATER +
                                                         # PALEDGEL / PALEDGED.BMP. Rows 0..255 of those two = the water
                                                         # wall at the map edge by depth (SIMDIRT 0x10015acf), ours; rows
                                                         # 256..511 = the ground wall, copied from the player's own file
  py waterpal.py terrain <stock PALETTE dir> <bmp name> <out.ixf>   # TEST ONLY: every climate drawn with that land palette
  py waterpal.py check <stock PALWATER.BMP> <file>...    # format + banding check
  py waterpal.py decode <PALWATER.BMP>                   # depth: R G B
"""
import os
import struct
import sys

OPTIONS = {   # name: (title, stops)
    "clear_blue": ("Clear blue", [(0, 88, 146, 186), (7, 62, 122, 178), (22, 42, 94, 156), (50, 30, 70, 128), (90, 24, 58, 110), (255, 18, 46, 92)]),
    "deep_ocean": ("Deep ocean", [(0, 48, 96, 142), (8, 32, 76, 128), (25, 20, 54, 104), (60, 12, 36, 78), (110, 9, 28, 64), (255, 7, 22, 52)]),
    "river_teal": ("River teal", [(0, 62, 122, 116), (8, 42, 100, 98), (25, 26, 76, 80), (60, 16, 54, 62), (110, 13, 44, 52), (255, 10, 34, 42)]),
    "lagoon": ("Lagoon", [(0, 112, 188, 184), (8, 68, 158, 176), (20, 38, 120, 160), (45, 24, 82, 134), (80, 18, 60, 108), (255, 14, 46, 88)]),
}
HEAD = 54


def pchip(stops, n=256):
    """monotone cubic (Fritsch-Carlson) through (x, y) stops, sampled at 0..n-1"""
    xs = [s[0] for s in stops]
    ys = [s[1] for s in stops]
    d = [(ys[i + 1] - ys[i]) / (xs[i + 1] - xs[i]) for i in range(len(xs) - 1)]
    m = [d[0]] + [0 if d[i - 1] * d[i] <= 0 else 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]) for i in range(1, len(d))] + [d[-1]]
    out, k = [], 0
    for x in range(n):
        while k < len(d) - 1 and x > xs[k + 1]:
            k += 1
        h = xs[k + 1] - xs[k]
        t = (x - xs[k]) / h
        y = ((1 + 2 * t) * (1 - t) ** 2 * ys[k] + t * (1 - t) ** 2 * h * m[k]
             + t * t * (3 - 2 * t) * ys[k + 1] + t * t * (t - 1) * h * m[k + 1])
        out.append(max(0, min(255, int(y + 0.5))))
    return out


def ramp(name):
    st = OPTIONS[name][1]
    return list(zip(*[pchip([(s[0], s[c]) for s in st]) for c in (1, 2, 3)]))


def decode(path):
    b = open(path, "rb").read()
    off, = struct.unpack_from("<I", b, 10)
    w, h, planes, bpp, comp = struct.unpack_from("<iiHHI", b, 18)
    if (b[:2], off, w, h, planes, bpp, comp, len(b)) != (b"BM", HEAD, 1, 256, 1, 24, 0, HEAD + 1024):
        raise SystemExit("%s: not the stock 1 x 256 24-bit layout" % path)
    return b, [(b[p + 2], b[p + 1], b[p]) for p in (HEAD + (255 - d) * 4 for d in range(256))]


def encode(stock, cols):
    b = bytearray(stock)              # keep the stock header byte for byte
    for d, (r, g, bl) in enumerate(cols):
        p = HEAD + (255 - d) * 4
        b[p:p + 4] = bytes((bl, g, r, 0))
    return bytes(b)


def q565(c):
    return (c[0] >> 3, c[1] >> 2, c[2] >> 3)


def report(name, cols, stock_head, b):
    step = max(abs(cols[d + 1][c] - cols[d][c]) for d in range(255) for c in range(3))
    q = max(abs(q565(cols[d + 1])[c] - q565(cols[d])[c]) * (4 if c == 1 else 8) for d in range(255) for c in range(3))
    rise = sum(1 for d in range(255) if sum(cols[d + 1]) > sum(cols[d]) + 1)
    ok = b[:HEAD] == stock_head and step <= 8 and rise == 0
    print("%-11s depth0 %-15s 15 %-15s 40 %-15s 72 %-15s step24 %d step565 %d brighter-with-depth %d header %s  %s" % (
        name, cols[0], cols[15], cols[40], cols[72], step, q, rise, "same" if b[:HEAD] == stock_head else "DIFF", "PASS" if ok else "FAIL"))
    return ok


def wall(name, light):
    """water wall colours by depth: the surface colour, slightly greyer on the lit side, 0.6 of it on the dark side"""
    out = []
    for c in ramp(name):
        g = sum(c) / 3
        k, m = (0.95, 0.12) if light else (0.60, 0.05)
        out.append(tuple(int(k * (v * (1 - m) + g * m) + 0.5) for v in c))
    return out


def main(a):
    if len(a) < 3:
        print(__doc__)
        return 2
    if a[1] == "edges":
        for n in OPTIONS:
            d = os.path.join(a[3], n)
            os.makedirs(d, exist_ok=True)
            w = open(os.path.join(a[2], "PALWATER.BMP"), "rb").read()
            open(os.path.join(d, "PALWATER.BMP"), "wb").write(encode(w, ramp(n)))
            for f, light in (("PALEDGEL.BMP", True), ("PALEDGED.BMP", False)):
                e = bytearray(open(os.path.join(a[2], f), "rb").read())
                assert struct.unpack_from("<iiHHI", e, 18) == (1, 512, 1, 24, 0)
                off, = struct.unpack_from("<I", e, 10)
                for y, (r, g, bl) in enumerate(wall(n, light)):
                    p = off + (511 - y) * 4
                    e[p:p + 3] = bytes((bl, g, r))
                open(os.path.join(d, f), "wb").write(e)
            print(n, "PALWATER + edges ->", d)
        return 0
    if a[1] == "terrain":
        x = bytearray(open(os.path.join(a[2], "455A72B1_LandPalettes.IXF"), "rb").read())
        land = open(os.path.join(a[2], a[3]), "rb").read()
        for i in range(5):
            off, size = struct.unpack_from("<II", x, 4 + 20 * i + 12)
            assert size == len(land)
            x[off:off + size] = land
        open(a[4], "wb").write(x)
        return 0
    b, cols = decode(a[2])
    if a[1] == "decode":
        for d, c in enumerate(cols):
            print(d, *c)
        return 0
    ok = True
    if a[1] == "check":
        for f in a[2:]:
            x, c = decode(f)
            ok &= report(os.path.basename(os.path.dirname(f)) or f, c, b[:HEAD], x)
        return 0 if ok else 1
    assert encode(b, cols) == b, "stock round trip"
    print("stock round trip byte-identical")
    report("stock", cols, b[:HEAD], b)
    for n in OPTIONS:
        os.makedirs(os.path.join(a[3], n), exist_ok=True)
        r = ramp(n)
        e = encode(b, r)
        open(os.path.join(a[3], n, "PALWATER.BMP"), "wb").write(e)
        assert decode(os.path.join(a[3], n, "PALWATER.BMP"))[1] == r
        ok &= report(n, r, b[:HEAD], e)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
