#!/usr/bin/env python3
r"""twintun_paint.py - art for the twin / triple road tunnel portal (stream avtunnel, round 2026-12-10).

Stock has one road tunnel portal per axis: piece 64 (road along x) and 63 (road along z), each a 2-layer frame table
(40 frames, CSATTRIB {0x6300, 0x6400, 63 / 64}). Layer 0 is the arch, front wall and top; in the two FRONT-view rotation
slots (64: 0 and 1, 63: 0 and 3) layer 1 is the portal's side wing (the sandy side face and the end of the top block on
ONE side of the arch). The engine draws layer 1 in a later pass than the neighbours' layer 0 (NET_ART.md 8.2), so two
portals side by side show the first one's wing over the second one's arch: the wedge between the arches in the owner's
picture (round 2026-12-10 item 8). In the two BACK-view slots layer 1 is a second full copy of layer 0 (same size and
anchor, shading differs) and two portals already read as one strip.

Measured in game (verify/avtunnel/RESULTS.md): the layer-1 wing is the side face that faces the CAMERA, so in the two
front slots it lies on opposite world sides of the same portal. Three variants per portal: layer 1 blank in the first
front slot (a), in the second (b), in both (ab, the middle of a triple); every other frame is the stock frame (netpack
takes the stock frame for every frame the png_dir does not name). sc3netmod block TWT picks per front slot whether the
neighbour on that face's side holds a matching portal: a double portal with a shared pier, a triple, outer faces kept.

    py -3.12 re/tools/netmod/twintun_paint.py build <package dir>     # writes <dir>/art/<id>/l1_z<z>_r<r>.png
    py -3.12 re/tools/netmod/twintun_paint.py sheet <out.png> [--zoom Z] # stock vs twin, pairs and triples, 4 slots
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import netart  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

FRONT = {64: (0, 1), 63: (0, 3)}               # rotation slots whose layer 1 is the side wing (sizes differ from layer 0)
# side of the wing per slot in view tile coordinates (u, v): measured on the offline composites (pairs along this
# vector join into one facade only when the first cell drops its wing)
WING = {64: [(0, 1), (-1, 0), (0, -1), (1, 0)], 63: [(-1, 0), (0, -1), (1, 0), (0, 1)]}


def build(pack_dir):
    """`twt <portal> <a> <b> <ab>`: a = layer 1 blank in front slot FRONT[portal][0], b = in FRONT[portal][1], ab = both."""
    man = json.load(open(os.path.join(pack_dir, "manifest.json"), encoding="utf-8"))
    vdir = {v["id"]: v["art"]["png_dir"] for v in man["variants"]}
    n = 0
    for ln in man.get("tunnel_twin_lines", []):
        tok = [int(t) for t in ln.split()[1:]]
        base, ids = tok[0], tok[1:]
        if base not in FRONT or len(ids) != 3:
            raise SystemExit("bad line %r" % ln)
        l1 = netart.stock_frames(base, 1)
        for vid, slots in zip(ids, ((FRONT[base][0],), (FRONT[base][1],), FRONT[base])):
            out = os.path.join(pack_dir, vdir[vid])
            os.makedirs(out, exist_ok=True)
            for f in os.listdir(out):
                if f.endswith(".png"):
                    os.remove(os.path.join(out, f))
            for (z, r), (img, _) in sorted(l1.items()):
                if r in slots:
                    # same size as the stock frame, so the stock anchor stays; fully transparent = the colour key
                    Image.new("RGBA", img.size, (0, 0, 0, 0)).save(os.path.join(out, "l1_z%d_r%d.png" % (z, r)))
                    n += 1
    print("twintun: %d blank layer-1 frame(s) written under %s" % (n, os.path.join(pack_dir, "art")))


def _comp(z, r, cells, frames, size):
    W = 8 << z
    im = Image.new("RGBA", size, (60, 90, 60, 255))
    ox, oy = size[0] // 3, size[1] * 3 // 5
    for lay in (0, 1):                          # every layer 0 first, then layer 1 (the later pass)
        for (u, v), name in sorted(cells, key=lambda c: (c[0][1] - c[0][0], c[0][0] + c[0][1])):
            fr = frames[name][lay]
            if (z, r) not in fr:
                continue
            s, (a, b) = fr[(z, r)]
            im.alpha_composite(s, (int(ox + (u + v) * W / 2 - a), int(oy + (v - u) * W / 4 - b)))
    return im


def sheet(out, zoom=4):
    fr = {}
    for pid in FRONT:
        l0, l1 = netart.stock_frames(pid, 0), netart.stock_frames(pid, 1)
        fr[pid] = (l0, l1)
        fr[(pid, "twin")] = (l0, {k: v for k, v in l1.items() if k[1] not in FRONT[pid]})
    size = (70 * (1 << zoom) // 2 + 60, 45 * (1 << zoom) // 2 + 40)
    tiles = []
    for pid in FRONT:
        for r in range(4):
            w = WING[pid][r]
            for n in (2, 3):
                cells = [(w[0] * i, w[1] * i) for i in range(n)]
                for mode in ("stock", "twin"):
                    cs = [(c, (pid, "twin") if mode == "twin" and (c[0] + w[0], c[1] + w[1]) in cells else pid)
                          for c in cells]
                    im = _comp(zoom, r, cs, fr, size)
                    ImageDraw.Draw(im).text((3, 3), "%d slot %d x%d %s" % (pid, r, n, mode), fill=(255, 255, 255, 255))
                    tiles.append(im)
    cols = 4
    sh = Image.new("RGB", (size[0] * cols, size[1] * ((len(tiles) + cols - 1) // cols)))
    for i, im in enumerate(tiles):
        sh.paste(im, ((i % cols) * size[0], (i // cols) * size[1]))
    sh.save(out)
    print("sheet -> %s" % out)


def main(argv):
    if len(argv) >= 3 and argv[1] == "build":
        build(argv[2])
    elif len(argv) >= 3 and argv[1] == "sheet":
        sheet(argv[2], int(argv[argv.index("--zoom") + 1]) if "--zoom" in argv else 4)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
