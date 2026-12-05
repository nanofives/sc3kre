#!/usr/bin/env python3
r"""avsweep item 3b (owner sweep 2026-12-05, xsect 15 / 41 / 45: "dark corners on L bends into diagonals").

The bend boxes of diagfix's painters (paint_41.BoulevardBend, paint_45.BoulevardBendDB, paint_15c.BendBoxA) fill their
paved area with `s29(z, r, 0, fold(256 p, LANE_S))`. Inside diagbv_paint.paint_cell s29 reads stock 35 (the diagonal
road) at strip position zl / 256, so the box repeats 35's band p_rel 0.578 .. 0.781 reflected back and forth. That band
holds one of 35's dark tyre tracks (mean 85 .. 90 in its middle, 104 .. 114 at its edges, zoom 4), so the box shows
dark and light stripes about 13 px apart along the diagonal: the "plain dark asphalt corner".

This wrapper keeps the painters as they are and changes only the box fill (the points that took 35's folded band):
an 8-unit band of 35's lane run centred where 35's lane tone along q is closest to the lane mean + 6 (zoom 4: about
101 against the lanes' 94.5 and the road 29's 106), reflected back and forth. The box keeps 35's own texture along q,
a touch lighter than the lanes and between them and the road, without the stripes. Everything else (band, curbs,
median, nose) is the painters' code. Tried and dropped (offline renders, verify/avsweep/item3): stock 43's crossing
inside (BENDFILL=x43, the junction twins' asphalt: blotchy and darker at 1x) and the band at the lane mean
(BENDFILL_LIFT=0: a touch dark). BENDFILL=old paints the old fill (it reproduces the installed art pixel for pixel).

  py -3.12 verify/avsweep/bendfill.py 41 <diagonal_avenue pack dir>       22370..22378 + mirrors 22379..22387
  py -3.12 verify/avsweep/bendfill.py 15 <diagonal_avenue pack dir>       22430..22432 + mirrors 22436..22438
  py -3.12 verify/avsweep/bendfill.py 45 <diagonal_boulevard pack dir>    22388..22399
  py -3.12 verify/avsweep/bendfill.py band                                 the chosen band per zoom / view
Art only: no manifest change (the ids, stamps and merge tables stay as diagfix built them).
"""
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MAIN = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(MAIN, "dev", "avsweep", "wt", "re", "tools"))
from netmod import boulevard_paint as BP     # noqa: E402  (before mock_a, whose tools path is gone)
from netmod import diagave_paint as AP       # noqa: E402
from netmod import diagbv_paint as DP        # noqa: E402
from netmod import netart as NA              # noqa: E402

sys.path.insert(1, os.path.join(MAIN, "verify", "diagfix"))
import paint_15c   # noqa: E402
import paint_41    # noqa: E402
import paint_45    # noqa: E402

MODE = os.environ.get("BENDFILL", "band")        # band | x43 | old
OLD = MODE == "old"
X43 = (56.0, 200.0)              # stock 43's plain inside, lane units
HALF = float(os.environ.get("BENDFILL_HALF", "4"))     # half width of the fill band, lane units
LIFT = float(os.environ.get("BENDFILL_LIFT", "6"))     # tone above the lane mean the band is centred on


class _Box:
    on = False
    zr = (0, 0)
    fill = False


_BAND = {}


def band(z, r):
    """(lo, hi) lane units of stock 35's strip: 2 * HALF wide around the lane point whose mean tone along q is closest
    to the mean of all lane points"""
    if (z, r) in _BAND:
        return _BAND[(z, r)]
    lo, w, lane = AP.strip_prof(z, r)
    pts = [lo + (i + 0.5) * w for i in range(len(lane)) if lane[i]]

    def tone(t):
        v = [sum(c[:3]) / 3.0 for c in (AP.diag_at(0, t, 3.0 + b * 0.02, z, r) for b in range(100)) if c[3]]
        return sum(v) / len(v) if v else None

    tones = [(t, tone(t)) for t in pts]
    tones = [(t, m) for t, m in tones if m is not None]
    if not tones:                                   # no lane point in the profile (the smallest zooms): as before
        _BAND[(z, r)] = (BP.LANE_S[0], BP.LANE_S[1], None, None)
        return _BAND[(z, r)]
    mean = sum(m for _, m in tones) / len(tones)
    lane_pt = lambda t: lane[min(len(lane) - 1, max(0, int((t - lo) / w)))]        # noqa: E731
    ok = [(t, m) for t, m in tones if lane_pt(t - HALF / 256.0) and lane_pt(t + HALF / 256.0)]
    goal = mean + LIFT
    t, m = min(ok or tones, key=lambda e: abs(e[1] - goal))
    _BAND[(z, r)] = (256.0 * t - HALF, 256.0 * t + HALF, round(m, 1), round(mean, 1))
    return _BAND[(z, r)]


_fold = BP.fold


def fold(u, b):
    if _Box.on and not OLD and b is BP.LANE_S:
        if MODE == "x43":
            _Box.fill = True                        # the s29 call this fold feeds draws stock 43 instead
            return _fold(u, b)
        lo, hi = band(*_Box.zr)[:2]
        return _fold(u, (lo, hi))
    return _fold(u, b)


BP.fold = fold
_s35 = DP.s35


def s35(z, r, x, zl, *a, **k):
    """diagbv_paint's s29 stand-in; the box fill reads stock 43 at the point's world position"""
    if _Box.fill:
        _Box.fill = False
        c = AP.STOCK(43, 0, z, r, _fold(256.0 * DP.CUR.wx, X43), _fold(256.0 * DP.CUR.wz, X43))
        if c[3]:
            return c
    return _s35(z, r, x, zl, *a, **k)


DP.s35 = s35


def boxed(cls, in_box):
    """cls with colour() flagging the points in_box(wx, wz) as the box's (the only place the patched fold applies)"""
    class Boxed(cls):
        def colour(self, z, r, wx, wz):
            _Box.on, _Box.zr = in_box(wx, wz), (z, r)
            try:
                return cls.colour(self, z, r, wx, wz)
            finally:
                _Box.on = _Box.fill = False
    Boxed.__name__ = cls.__name__ + "Fill"
    return Boxed


Bend41 = boxed(paint_41.BoulevardBend, lambda wx, wz: wz < 3.0)
Bend45 = boxed(paint_45.BoulevardBendDB, lambda wx, wz: wz >= paint_45.ZB)
Bend15 = boxed(paint_15c.BendBoxA, lambda wx, wz: wz < 1.0)


def paint_cells(scene, cells, tmp):
    out = {}
    for c in cells:
        d = os.path.join(tmp, "%d_%d" % c)
        anc = DP.paint_cell(scene, c, d)
        json.dump(anc, open(os.path.join(d, "anchors.json"), "w"), indent=1)
        out[c] = d
        print("painted", c, flush=True)
    return out


def install(src, dst, note):
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    anc = json.load(open(os.path.join(dst, "anchors.json")))
    anc["_"] = note
    json.dump(anc, open(os.path.join(dst, "anchors.json"), "w"), indent=1)


def mirror(pack, pid, mid, note):
    """x <-> z mirror as add_bend41.mirror / mirror_set.make: hflip, slot -k, anchor W - TILE_W - L"""
    from PIL import Image, ImageOps
    sd, dd = os.path.join(pack, "art", str(pid)), os.path.join(pack, "art", str(mid))
    anc = json.load(open(os.path.join(sd, "anchors.json")))
    if os.path.isdir(dd):
        shutil.rmtree(dd)
    os.makedirs(dd)
    out = {"_": note}
    for z in range(NA.ZOOMS):
        for k in range(NA.ROTS):
            src = NA.frame_name(z, (-k) % 4)
            if not os.path.exists(os.path.join(sd, src)):
                continue
            im = Image.open(os.path.join(sd, src)).convert("RGBA")
            ImageOps.mirror(im).save(os.path.join(dd, NA.frame_name(z, k)))
            L, T = anc[src]
            out[NA.frame_name(z, k)] = [im.width - NA.TILE_W[z] - L, T]
    json.dump(out, open(os.path.join(dd, "anchors.json"), "w"), indent=1)


def main(argv):
    what = argv[1]
    if what == "band":
        for z in range(NA.ZOOMS):
            for r in range(NA.ROTS):
                print("zoom %d view %d: band %.1f..%.1f (tone %s, lane mean %s)" % ((z, r) + band(z, r)))
        return 0
    pack = argv[2]
    tmp = tempfile.mkdtemp(prefix="bendfill_%s_" % what)
    tag = "avsweep bendfill.py (%s fill)" % MODE
    if what == "41":
        ids = {o: 22370 + n for n, o in enumerate([(k + d, k) for k in range(3) for d in range(3)])}
        dirs = paint_cells(Bend41(), list(ids), tmp)
        for c, pid in ids.items():
            install(dirs[c], os.path.join(pack, "art", str(pid)), "%s: paint_41.BoulevardBend cell %s, state 0" % (tag, c))
            mirror(pack, pid, pid + 9, "%s: x<->z mirror of %d (hflip, slot -k)" % (tag, pid))
    elif what == "15":
        ids = {(0, 0): 22430, (1, 0): 22431, (2, 0): 22432}
        dirs = paint_cells(Bend15(), list(ids), tmp)
        for c, pid in ids.items():
            install(dirs[c], os.path.join(pack, "art", str(pid)), "%s: paint_15c.BendBoxA cell %s, state 0" % (tag, c))
            mirror(pack, pid, pid + 6, "%s: x<->z mirror of %d (hflip, slot -k)" % (tag, pid))
    elif what == "45":
        cells = sorted(paint_45.CELLS, key=lambda c: (-c[1], c[0]))
        ids = {c: 22388 + n for n, c in enumerate(cells)}
        dirs = paint_cells(Bend45(), cells, tmp)
        for c, pid in ids.items():
            install(dirs[c], os.path.join(pack, "art", str(pid)), "%s: paint_45.BoulevardBendDB cell %s, state 0" % (tag, c))
    else:
        raise SystemExit("41 | 15 | 45 | band")
    shutil.rmtree(tmp, ignore_errors=True)
    print("done", what, "->", pack)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
