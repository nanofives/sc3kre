#!/usr/bin/env python3
r"""lmvolume.py - task lmselect (round 2026-12-01): a "visual volume" per landmark, offline.

Every occupant exemplar (type 0x207EDC0E) whose prop 0x65 is a landmark type (CitySim.ini [AgentTypeHierarchy]:
18001..18045 -> 18000, SIMADV 0x10008ef2 lists exactly these) is read from Apps\Res\Occupant\*.IXF and from every
*.dat under Apps\PlugIn\ (any depth, as SIMINIT 0x1000ea2a scans), plus any extra .dat given with --dat.

Measures per landmark:
  lot        prop 0x66 x * z (SizeInCellsX, SizeInCellsZ)
  h66        prop 0x66 middle value
  m_a        lot * h66 (brief measure a)
  px         opaque pixels of the zoom-4 sprite (frame table prop 0x67 -> 0x6300 record, entries 12..15 = zoom 4,
             rotations 0..3), mean over the 4 rotations (brief measure b). A pixel is opaque when it is stored in the
             row's span and is not the colour key (sprite_render.span_to_image rule).
  rise       opaque pixels OUTSIDE the lot's ground diamond (the part of the sprite that stands above the ground),
             mean over the 4 rotations. The diamond is the bottom 32*n rows of a 64*n wide sprite (n = lot side).
  rows       sprite height in rows at zoom 4 (rotation 0).
  fp         the BUILDING's footprint as a fraction of the lot (owner 2026-12-01: "rise plus footprint"). The 4 rotations
             are 4 views of one lot under world-fixed light, so a point of bare ground shows the same colour in every
             view and a point under a building does not (each view shows a different wall or roof part there). Each
             zoom-4 frame is box-blurred (radius FP_BLUR over its opaque pixels, premultiplied, integer division) to
             calm grass and paving texture; the lot is sampled FP_STEP times per cell side; point (a, b) in rotation k
             is (a, b) turned k times by (a, b) -> (b, n - a) and drawn at u = 32 (a - b) + 32 n, v = top + 16 (a + b)
             (top = h - 32 n). A point is ground when at least one pair of views is opaque there and agrees within
             FP_TOL on every channel. fp = share of points that are not ground. Integer arithmetic on purpose: the
             sample coordinates are exact multiples of 1/16 cell, so sc3resize gets the same numbers.
  fp_px      fp * 1024 n^2 (the diamond's pixel area at zoom 4), rounded down.
  vol        rise + fp_px: the building's silhouette, above the ground diamond and on it. THE measure (classes).

  py -3.12 re/tools/lmvolume.py --game <tree> [--dat <pack.dat> ...] [--csv out.csv] [--sheets <dir>]

--sheets writes one contact sheet per class (rotation 0, zoom 4). Those are EA art: keep them under
MAIN\verify\lmselect\owner_shots\ (gitignored), never in git or docs.
"""
import argparse
import csv
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "bldimport"))

import batgrow as BG          # noqa: E402
import qfs                    # noqa: E402
import sprite_render as SR    # noqa: E402

BLD_TYPE, CS_TYPE = 0x207EDC0E, 0x6300
BIG_PROP = 0x5A3C0066                     # task lmbig: true lot (w, d) of a landmark above 5x5, read by sc3perf LOTBIG
LM_TYPES = range(18000, 18046)
ZOOM4 = (12, 13, 14, 15)
FP_BLUR, FP_TOL, FP_STEP = 2, 12, 8
EDGES = (4500, 9000, 16000, 32000)        # class upper bounds on vol (classes 1..5)


def class_of(v, edges):
    """edges = ascending upper bounds of classes 1..len(edges); above the last = last+1."""
    for k, e in enumerate(edges):
        if v < e:
            return k + 1
    return len(edges) + 1


def read_container(path):
    try:
        with open(path, "rb") as fh:
            return BG.records(fh.read())
    except (OSError, BG.BatError):
        return {}, []


class Db:
    def __init__(self):
        self.occ = {}       # (group, inst) -> (source, TKB1)
        self.cs = {}        # (group, inst) -> payload
        self.pix = {}       # (group, inst, type) -> payload

    def add(self, path, src, occ=True, sprites=True):
        idx, order = read_container(path)
        for g, i, t in order:
            p = idx[(g, i, t)]
            if t == BLD_TYPE and occ:
                self.occ.setdefault((g, i), (src, p))
            elif t == CS_TYPE:
                self.cs.setdefault((g, i), p)
            elif t in (0, 1) and sprites:
                self.pix.setdefault((g, i, t), p)


def load(game, extra):
    db = Db()
    occ = os.path.join(game, "Apps", "Res", "Occupant")
    for n in sorted(os.listdir(occ), key=str.lower):
        if n.lower().endswith(".ixf"):
            db.add(os.path.join(occ, n), "stock")
    sp = os.path.join(game, "Apps", "Res", "Sprites")
    for n in sorted(os.listdir(sp), key=str.lower):
        nl = n.lower()
        if nl.endswith(".ixf") or nl.endswith(".dat"):
            db.add(os.path.join(sp, n), "stock", occ=False)
    plug = os.path.join(game, "Apps", "PlugIn")
    for root, _d, files in os.walk(plug):
        for n in sorted(files, key=str.lower):
            if n.lower().endswith(".dat"):
                db.add(os.path.join(root, n), os.path.relpath(os.path.join(root, n), plug))
    for p in extra:
        db.add(p, os.path.basename(p))
    return db


def decode_block(p):
    """pixel record -> span block (SC3U QFS record or 1999 LZO1X record)."""
    import sc3plugin
    if sc3plugin.is_1999_record(p):
        block, _ = sc3plugin.lzo1x_decompress(p[0x18:])
        return bytes(block)
    kind, blk, _inf = qfs.decode_record(p)
    if kind != "qfs":
        return None
    return bytes(blk)


def measure_block(block, n):
    m = SR.parse_span_block(block)
    w, h, key, ds = m["w"], m["h"], m["key"], m["data_start"]
    total = rise = 0
    dh = 32 * n                     # diamond height at zoom 4 (cell 64 x 32)
    top = h - dh                    # first row of the diamond
    cx = w / 2.0
    for y, (off, x0, cnt, _f) in enumerate(m["rows"]):
        base = ds + off * 2
        vals = struct.unpack_from("<%dH" % cnt, block, base) if cnt else ()
        # half width of the diamond at row y (0 above it)
        if y < top:
            half = -1.0
        else:
            yy = y - top + 0.5
            half = (yy if yy <= dh / 2 else dh - yy) * 2.0
        for k, v in enumerate(vals):
            if v == key:
                continue
            total += 1
            if abs(x0 + k + 0.5 - cx) > half:
                rise += 1
    return total, rise, w, h


def block_rgba(block):
    import numpy as np
    return np.asarray(SR.span_to_image(block)).astype(np.int32)


def blur(F, r=FP_BLUR):
    import numpy as np
    a = (F[..., 3] > 0).astype(np.int64)[..., None]
    c = F[..., :3].astype(np.int64) * a
    k = 2 * r + 1

    def box(x):
        x = np.pad(x, ((r + 1, r), (r + 1, r), (0, 0))).cumsum(0).cumsum(1)
        return x[k:, k:] - x[:-k, k:] - x[k:, :-k] + x[:-k, :-k]
    cs, ws = box(c), box(a)
    out = F.copy()
    out[..., :3] = np.where(ws > 0, cs // np.maximum(ws, 1), 0)
    return out


def footprint(blocks, n):
    """blocks = the 4 zoom-4 span blocks (rotations 0..3) -> (fp share, ground mask [a][b]) or (None, None)."""
    import numpy as np
    if len(blocks) != 4:
        return None, None
    F = [blur(block_rgba(b)) for b in blocks]
    N = n * FP_STEP
    a16 = 2 * np.arange(N) + 1                      # (i + 0.5) / 8 cell, in 1/16 cell
    A, B = np.meshgrid(a16, a16, indexing="ij")
    n16 = 16 * n
    cols = []
    for k in range(4):
        h, w = F[k].shape[:2]
        top = h - 32 * n
        aa, bb = A, B
        for _ in range(k):
            aa, bb = bb, n16 - aa
        u = np.clip(2 * (aa - bb) + 32 * n, 0, w - 1)
        v = np.clip(top + (aa + bb), 0, h - 1)
        cols.append(F[k][v, u])
    C = np.stack(cols)
    op = C[..., 3] > 0
    ground = np.zeros(A.shape, bool)
    for i in range(4):
        for j in range(i + 1, 4):
            ground |= (np.abs(C[i, ..., :3] - C[j, ..., :3]).max(-1) <= FP_TOL) & op[i] & op[j]
    return 1.0 - ground.mean(), ground


def frames(cs):
    n = struct.unpack_from("<H", cs, 0x16)[0]
    return [struct.unpack_from("<HIIBHH", cs, 0x18 + k * 15) for k in range(n)]


def landmarks(db):
    out = []
    for (g, i), (src, p) in sorted(db.occ.items(), key=lambda kv: (kv[1][0] != "stock", kv[1][0], kv[0][1])):
        lu = BG.tkb1_get(p, 0x65)
        if not lu or lu[0] not in LM_TYPES:
            continue
        fp = BG.tkb1_get(p, 0x66) or (0, 0, 0)
        big = BG.tkb1_get(p, BIG_PROP)        # task lmbig: a lot above 5x5 (bldimport BIG_PROP), prop 0x66 holds its 5x5 core
        if big and len(big) == 2:
            fp = (big[0], fp[1], big[1])
        name = (BG.tkb1_get(p, 0x64) or b"").decode("latin-1")
        r = {"src": src, "group": g, "inst": i, "name": name, "type": lu[0],
             "x": fp[0], "h66": fp[1], "z": fp[2], "lot": fp[0] * fp[2], "m_a": fp[0] * fp[1] * fp[2],
             "px": None, "rise": None, "rows": None, "w": None, "fp": None, "fp_px": None, "vol": None}
        cs_key = BG.tkb1_get(p, 0x67)
        cs = db.cs.get((cs_key[1], cs_key[2])) if cs_key else None
        if cs:
            fr = frames(cs)
            tot = ris = 0
            got = 0
            blks = []
            for k in ZOOM4:
                if k >= len(fr):
                    continue
                pix = db.pix.get((fr[k][1], fr[k][2], 0))
                blk = decode_block(pix) if pix else None
                if not blk:
                    continue
                t, ri, w, h = measure_block(blk, max(fp[0], fp[2]))
                blks.append(blk)
                if k == 12:
                    r["rows"], r["w"] = h, w
                    r["_blk"] = blk
                tot += t
                ris += ri
                got += 1
            if got:
                r["px"] = tot // got
                r["rise"] = ris // got
                n = max(fp[0], fp[2])
                f, g = footprint(blks, n)
                if f is not None:
                    ng = int(g.size - g.sum())
                    r["fp"] = f
                    r["fp_px"] = (ng * 1024 * n * n) // g.size     # integer: the C side gets the same value
                    r["vol"] = r["rise"] + r["fp_px"]
                    r["_ground"] = g
        out.append(r)
    return out


def spearman(a, b):
    def rank(v):
        o = sorted(range(len(v)), key=lambda k: v[k])
        rk = [0.0] * len(v)
        i = 0
        while i < len(o):
            j = i
            while j + 1 < len(o) and v[o[j + 1]] == v[o[i]]:
                j += 1
            for k in range(i, j + 1):
                rk[o[k]] = (i + j) / 2.0
            i = j + 1
        return rk
    ra, rb = rank(a), rank(b)
    n = len(a)
    ma, mb = sum(ra) / n, sum(rb) / n
    cov = sum((x - ma) * (y - mb) for x, y in zip(ra, rb))
    va = sum((x - ma) ** 2 for x in ra) ** 0.5
    vb = sum((y - mb) ** 2 for y in rb) ** 0.5
    return cov / (va * vb) if va and vb else 0.0


def sheet(rows, path, label):
    from PIL import Image, ImageDraw
    ims = []
    for r in rows:
        if "_blk" in r:
            ims.append((SR.span_to_image(r["_blk"]), r))
    if not ims:
        return
    cols = min(8, len(ims))
    cw = max(im.width for im, _ in ims) + 8
    ch = max(im.height for im, _ in ims) + 30
    nrow = (len(ims) + cols - 1) // cols
    out = Image.new("RGBA", (cols * cw, nrow * ch + 24), (40, 60, 40, 255))
    d = ImageDraw.Draw(out)
    d.text((4, 4), label, fill=(255, 255, 255, 255))
    for k, (im, r) in enumerate(ims):
        x, y = (k % cols) * cw + 4, 24 + (k // cols) * ch
        out.alpha_composite(im, (x + (cw - 8 - im.width) // 2, y + ch - 30 - im.height))
        d.text((x, y + ch - 28), r["name"][:22], fill=(255, 255, 255, 255))
        d.text((x, y + ch - 16), "%dx%d v=%d fp=%.2f" % (r["x"], r["z"], r["vol"] or 0, r["fp"] or 0), fill=(220, 220, 120, 255))
    out.save(path)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", required=True)
    ap.add_argument("--dat", nargs="*", default=[])
    ap.add_argument("--csv")
    ap.add_argument("--sheets")
    ap.add_argument("--edges", default="", help="class upper bounds on the chosen measure, comma separated")
    ap.add_argument("--measure", default="vol", choices=("vol", "rise", "px", "m_a"))
    a = ap.parse_args(argv)
    db = load(a.game, a.dat)
    rows = landmarks(db)
    ok = [r for r in rows if r["px"] is not None]
    print("landmarks %d, with sprites %d" % (len(rows), len(ok)))
    for x, y in (("m_a", "px"), ("m_a", "rise"), ("px", "rise"), ("lot", "rise"), ("h66", "rise"), ("rows", "rise"),
                 ("lot", "vol"), ("rise", "vol"), ("px", "vol")):
        print("spearman %-5s vs %-5s %.3f" % (x, y, spearman([r[x] for r in ok], [r[y] for r in ok])))
    if a.csv:
        with open(a.csv, "w", newline="") as fh:
            w = csv.writer(fh)
            w.writerow(["src", "group", "inst", "name", "type", "x", "h66", "z", "lot", "m_a", "px", "rise", "rows", "fp", "fp_px", "vol"])
            for r in sorted(rows, key=lambda r: (r[a.measure] or 0)):
                w.writerow([r["src"], "0x%08X" % r["group"], r["inst"], r["name"], r["type"], r["x"], r["h66"],
                            r["z"], r["lot"], r["m_a"], r["px"], r["rise"], r["rows"],
                            "%.3f" % r["fp"] if r["fp"] is not None else "", r["fp_px"], r["vol"]])
    edges = [int(e) for e in a.edges.split(",") if e] if a.edges != "default" else list(EDGES)
    if edges:
        cls = {}
        for r in ok:
            cls.setdefault(class_of(r[a.measure], edges), []).append(r)
        for c in sorted(cls):
            v = sorted(r[a.measure] for r in cls[c])
            print("class %d: %3d landmarks, %s %d..%d" % (c, len(cls[c]), a.measure, v[0], v[-1]))
        if a.sheets:
            os.makedirs(a.sheets, exist_ok=True)
            for c in sorted(cls):
                rs = sorted(cls[c], key=lambda r: r[a.measure])
                sheet(rs, os.path.join(a.sheets, "class%d.png" % c), "class %d (%s)" % (c, a.measure))
    elif a.sheets:
        os.makedirs(a.sheets, exist_ok=True)
        rs = sorted(ok, key=lambda r: r[a.measure])
        for k in range(0, len(rs), 24):
            sheet(rs[k:k + 24], os.path.join(a.sheets, "sorted_%s_%02d.png" % (a.measure, k // 24)),
                  "sorted by %s, %d.." % (a.measure, k))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
