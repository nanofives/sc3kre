#!/usr/bin/env python3
r"""viaduct_art.py - the long low road viaduct (stream viaduct, round 2026-12-06 part 4).

Owner 2026-12-07: special bridges made by reusing and adapting the game's art; this one is "viaducto largo": a long,
low bridge with repeated piers, no towers, no arch, no cables.

Design (all from the game's own frames, nothing drawn by hand):
  deck   the plain girder bridge's deck cells, STOCK pieces 88 (along x) / 11271 (along z): asphalt, yellow line, the
         steel railings. Being stock, FORCEBRIDGE UNDER (a road / rail under the deck, g_fbx) and bridge_onepiece's
         one-piece forms of 88 / 11271 work on them unchanged.
  pier   a new piece per axis: the same deck frame drawn over the concrete hammerhead pier of the highway viaduct
         (16043 under a deck along x, 16042 along z: their footprints are wide across the road, like the brick pier of
         87 / 11265, measured from the bottom outline of every slot at zoom 4). The pier is the highway frame minus
         the silhouette of the matching highway deck-only frame (16045 / 16044, the slot turned half a circle: the
         highway records lay 16045.0 next to 16043.2), both put on their registration points.
  ramps  the plain bridge's end ramps 18051 / 18050 with their tan brick abutments recoloured to the piers' concrete
         (bridgemat.py's region rule, the `brick` region of the suspension family), so piers and abutments match.
  rhythm Bridges record C = [deck, pier, deck]: a pier every third cell, two deck cells between piers and one at
         each end after the layout's B / D fill (FUN_1000122a: k = n // 3 whole C lists, (n - 3k) >> 1 B cells first,
         the rest D; BRIDGE_TYPES.md 2). Spans 1 and 2 have no pier.
  height the deck is where the game puts every road bridge deck (the lowest vertex of the span, the water surface over
         water: FUN_1001a5b5); the pier reaches 11 zoom-3 px below the cell's registration point, as the stock piers
         87 / 11265 and the highway pier do.

Ids (grant 31800..31999, never move once assigned; a save restores an id whatever its base is now):
  31800 pier along x (base 87)       31801 pier along z (base 11265)
  31802 ramp along x (base 18051)    31803 ramp along z (base 18050)
  31804..31809 reserved
  31810 + 3 i + (mask - 1): the one-piece form (SPB) of PIECES[i], mask 1 side A open, 2 side B, 3 both
  31822..31999 reserved

    py -3.12 viaduct_art.py build [<package dir>]          # art/ + manifest.json (default examples/bridge_viaduct)
    py -3.12 viaduct_art.py sheet <out.png> [--zoom 3] [--spans 6,12,20,40] [--axis x|z] [--views 0,1,2,3]
    py -3.12 viaduct_art.py pair <out.png> [--zoom 3] [--span 12] [--rows 2|3] [--axis x|z]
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

PACKAGE = "bridge_viaduct"
VERSION = "0.2.1"                  # 0.2.0: stream bvdeck one-way forms; 0.2.1: decknotree, no deck trees
ID0 = 31800
FORM0 = 31810
# id slot order: NEVER reorder (31800 + index); the one-piece forms follow at FORM0 + 3 * index + mask - 1
PIECES = [  # (new id, stock base, axis, kind)
    (31800, 87, "x", "pier"),
    (31801, 11265, "z", "pier"),
    (31802, 18051, "x", "ramp"),
    (31803, 18050, "z", "ramp"),
]
DECK = {"x": 88, "z": 11271}
HW_PIER = {"x": (16043, 16045), "z": (16042, 16044)}      # (highway pier piece, its deck-only piece)
DECK_SLOT = {"x": 2, "z": 0}      # the deck-only slot that matches pier slot r is r + this (99..100% of its pixels equal)
CONCRETE = {"kind": "tone", "colour": (214, 210, 196), "gain": 0.95, "lift": 0.10, "smooth": 0.65}
NAME = {"*": "Viaduct", "ENGLISH": "Viaducto"}
OW_NAME = {"*": "Viaduct, one piece, one way", "ENGLISH": "Viaducto, unido, sentido único"}


def form_id(index, mask):
    return FORM0 + 3 * index + (mask - 1)


# ------------------------------------------------------------------------------------------------- frames

def _canvas(z):
    W = netart.TILE_W[z]
    return 4 * W, 4 * W, (W, 3 * W)            # size, size, registration point inside the canvas


def _put(cv, org, img, LT):
    cv.alpha_composite(img.convert("RGBA"), (int(org[0] - LT[0]), int(org[1] - LT[1])))


def _crop(cv, org):
    bb = cv.getbbox()
    return cv.crop(bb), (int(org[0] - bb[0]), int(org[1] - bb[1]))


_PIER = {}


def pier_body(axis, z, r):
    """-> (RGBA canvas, highway-deck mask, org): only the highway pier's pixels below its deck, for a road deck along
    `axis` seen in slot r, and the silhouette of the highway deck that was cut away."""
    key = (axis, z, r)
    if key not in _PIER:
        hp, hd = HW_PIER[axis]
        img, LT = netart.stock_frames(hp, 0)[(z, r)]
        dimg, dLT = netart.stock_frames(hd, 0)[(z, (r + DECK_SLOT[axis]) & 3)]
        w, h, org = _canvas(z)
        a = Image.new("RGBA", (w, h))
        _put(a, org, img, LT)
        d = Image.new("RGBA", (w, h))
        _put(d, org, dimg, dLT)
        A = np.array(a)
        M = np.array(d)[..., 3] > 0
        A[M] = 0
        _PIER[key] = (A, M, org)
    return _PIER[key]


def pier_over(deck_img, deck_LT, axis, z, r):
    """the pier body with a deck frame (any variant of the deck, same registration) drawn over it -> (img, LT).
    The highway deck's near fascia hid the top of the pier, so cutting it leaves a gap under the thinner road deck:
    in every screen column where the cut region lies right above the pier and the road deck's pixels lie above that,
    the pier's wall pixel 2 rows under its top is repeated up to the road deck (the wall texture is vertical)."""
    A0, M, org = pier_body(axis, z, r)
    A = A0.copy()
    dk = Image.new("RGBA", (A.shape[1], A.shape[0]))
    _put(dk, org, deck_img, deck_LT)
    D = np.array(dk)[..., 3] > 0
    op = A[..., 3] > 0
    for x in np.nonzero(op.any(0))[0]:
        ys = np.nonzero(op[:, x])[0]
        top = ys.min()
        if top < 1 or not M[top - 1, x] or top + 2 > ys.max():
            continue
        y = top - 1
        while y >= 0 and M[y, x] and not D[y, x]:
            y -= 1
        if y >= 0 and D[y, x]:
            A[y + 1:top, x] = A[top + 2, x]
    cv = Image.fromarray(A)
    _put(cv, org, deck_img, deck_LT)
    return _crop(cv, org)


PIER_STYLE = ["concrete"]           # "concrete" (built) or "hammer" (preview only: --pier hammer), see the header


def pier_frames(axis, zooms=range(5)):
    """-> ({(z, r): (img, LT)} layer 0, {(z, r): (img, LT)} layer 1) of the pier piece."""
    if PIER_STYLE[0] == "concrete":
        return recast_frames({"x": 87, "z": 11265}[axis], zooms)
    d0 = netart.stock_frames(DECK[axis], 0)
    d1 = netart.stock_frames(DECK[axis], 1)
    f0 = {k: pier_over(v[0], v[1], axis, k[0], k[1]) for k, v in d0.items() if k[0] in zooms}
    f1 = {k: v for k, v in d1.items() if k[0] in zooms}
    return f0, f1


def recast_frames(pid, zooms=range(5)):
    """the stock piece's frames with its tan brick (bridgemat's `brick` region of the suspension family: the plain
    bridge shares 88 / 87 / 18051 with it) recoloured to concrete, both layers; nothing moves."""
    import bridgemat as BM
    var = {"regions": {"brick": CONCRETE}}
    out = []
    for layer in (0, 1):
        out.append({k: (BM.recolour(v[0], "suspension", var, pid, k[0]), v[1])
                    for k, v in netart.stock_frames(pid, layer).items() if k[0] in zooms})
    return out[0], out[1]


def forms(index, mask, zooms=range(5)):
    """-> {(layer, z, r): (img, LT)} of the one-piece form of PIECES[index]."""
    import spbridge_art as SA
    vid, base, axis, kind = PIECES[index]
    if kind == "pier" and PIER_STYLE[0] == "hammer":
        deck = DECK[axis]
        f0 = {k: v for k, v in netart.stock_frames(deck, 0).items() if k[0] in zooms}
        f1 = {k: v for k, v in netart.stock_frames(deck, 1).items() if k[0] in zooms}
        fr = SA.build_piece(deck, axis, mask, f0, f1)
        out = {}
        for (layer, z, r), (img, LT) in fr.items():
            out[(layer, z, r)] = pier_over(img, LT, axis, z, r) if layer == 0 else (img, LT)
        return out
    import bridgemat as BM
    var = {"regions": {"brick": CONCRETE}}
    f0 = {k: v for k, v in netart.stock_frames(base, 0).items() if k[0] in zooms}
    f1 = {k: v for k, v in netart.stock_frames(base, 1).items() if k[0] in zooms}
    fr = SA.build_piece(base, axis, mask, f0, f1)
    return {k: (BM.recolour(img, "suspension", var, base, k[1]), LT) for k, (img, LT) in fr.items()}


OW_ID0 = 43900                     # stream bvdeck: grant 43000..44499 (NETPACK.md 11), 5 per PIECES index


def ow_id(index, kind):
    import spbridge_art as SA
    return OW_ID0 + 5 * index + SA.OW_KINDS.index(kind)


def ow_forms_v(index, zooms=range(5)):
    """stream bvdeck: {kind: frames} of the boulevard one-way forms (bvoA / bvoB / bvm) of PIECES[index], made as
    forms() makes the others: the deck forms recoloured to concrete (or, hammer piers, drawn over the pier), with the
    boulevard markings / median laid on them by spbridge_art.ow_forms (the grass and trees keep their own colours)."""
    import spbridge_art as SA
    import bridgemat as BM
    vid, base, axis, kind = PIECES[index]
    hammer = kind == "pier" and PIER_STYLE[0] == "hammer"
    src = DECK[axis] if hammer else base
    f0 = {k: v for k, v in netart.stock_frames(src, 0).items() if k[0] in zooms}
    f1 = {k: v for k, v in netart.stock_frames(src, 1).items() if k[0] in zooms}
    var = {"regions": {"brick": CONCRETE}}
    built = {}
    for m in (1, 2, 3):
        fr = SA.build_piece(src, axis, m, f0, f1)
        if not hammer:
            fr = {k: (BM.recolour(img, "suspension", var, base, k[1]), LT) for k, (img, LT) in fr.items()}
        built[m] = fr
    ow = SA.ow_forms(src, axis, built, f0, f1)
    if hammer:
        ow = {k: {kk: (pier_over(img, LT, axis, kk[1], kk[2]) if kk[0] == 0 else (img, LT)) for kk, (img, LT) in fr.items()}
              for k, fr in ow.items()}
    return ow


def _save(d, frames):
    """frames {(layer, z, r): (img, LT)} -> png_dir d + anchors.json (every frame: the pier frames are taller than the
    deck's and the registration point is the cell's, so each frame states it)."""
    os.makedirs(d, exist_ok=True)
    anchors = {}
    for (layer, z, r), (img, LT) in sorted(frames.items()):
        name = netart.frame_name(z, r, layer)
        img.save(os.path.join(d, name))
        anchors[name] = [int(LT[0]), int(LT[1])]
    with open(os.path.join(d, "anchors.json"), "w", newline="\n") as fh:
        json.dump(anchors, fh, indent=1)


# ------------------------------------------------------------------------------------------------- records

def records():
    """-> the two inserted Bridges records (manifest form): every span of the axis, minLen 1."""
    return [
        {"axis": 0, "min_len": 1, "a": [[31802, 2]], "b": [[88, 0]], "span": [[88, 0], [31800, 0], [88, 0]],
         "d": [[88, 0]], "e": [[31802, 0]]},
        {"axis": 1, "min_len": 1, "a": [[31803, 2]], "b": [[11271, 0]], "span": [[11271, 0], [31801, 0], [11271, 0]],
         "d": [[11271, 0]], "e": [[31803, 0]]},
    ]


def layout(axis, n):
    """-> [(piece, state)] ramp, n span cells, ramp (FUN_1000122a's layout, BRIDGE_TYPES.md 2)."""
    rec = records()[0 if axis == "x" else 1]
    C = [tuple(p) for p in rec["span"]]
    k = min(n // len(C), 0x100)
    ac = (n - k * len(C)) >> 1
    row = [tuple(rec["b"][0])] * ac + C * k
    row += [tuple(rec["d"][0])] * (n - len(row))
    return [tuple(rec["a"][0])] + row + [tuple(rec["e"][0])]


def build(pack, zooms=range(5)):
    import netpack_bridges as NB
    from netmod import paths as P
    os.makedirs(pack, exist_ok=True)
    variants, lines = [], []
    ow_variants, ow_lines, ow_lanes = [], [], []                  # stream bvdeck
    for i, (vid, base, axis, kind) in enumerate(PIECES):
        f0, f1 = pier_frames(axis, zooms) if kind == "pier" else recast_frames(base, zooms)
        fr = {(0, z, r): v for (z, r), v in f0.items()}
        fr.update({(1, z, r): v for (z, r), v in f1.items()})
        _save(os.path.join(pack, "art", str(vid)), fr)
        variants.append({"id": vid, "base": base, "network": "ROAD", "name": NAME, "trblkatt": "copy_base",
                         "art": {"from": base, "png_dir": "art/%d" % vid}})
        print("%d: %s along %s (base %d), %d frames" % (vid, kind, axis, base, len(fr)), flush=True)
        for mask in (1, 2, 3):
            fid = form_id(i, mask)
            _save(os.path.join(pack, "art", str(fid)), forms(i, mask, zooms))
            variants.append({"id": fid, "base": base, "network": "ROAD", "name": NAME, "trblkatt": "copy_base",
                             "art": {"from": base, "png_dir": "art/%d" % fid}})
            lines.append("spb %d %d %d %s" % (fid, vid, mask, axis))
            print("  %d: one-piece form, open %s" % (fid, "A B AB".split()[mask - 1]), flush=True)
        import spbridge_art as SA                                  # stream bvdeck: the one-way forms
        ow = ow_forms_v(i, zooms)
        for kind in SA.OW_KINDS:
            oid = ow_id(i, kind)
            if kind in ow:
                _save(os.path.join(pack, "art", str(oid)), ow[kind])
            src = {"avA": form_id(i, 1), "avB": form_id(i, 2)}.get(kind, oid)
            ow_variants.append({"id": oid, "base": base, "network": "ROAD", "name": OW_NAME, "trblkatt": "copy_base",
                                "art": {"from": base, "png_dir": "art/%d" % src}})
            ow_lines.append("spb %d %d %d %s" % (oid, vid, SA.OW_MASK[kind], axis))
            ow_lanes.append(SA.ow_lane_entry(pack, base, axis, kind, oid))
        print("  %d..%d: one-way forms" % (ow_id(i, "avA"), ow_id(i, "bvm")), flush=True)
    stock = NB.parse_bridges(open(os.path.join(P.Game(netart._ROOT).tiling, "ROAD_GRND_Bridges.txt"), "rb").read())
    bridges = []
    for n in range(len(stock)):        # every stock record goes: the viaduct is the only road bridge
        bridges.append({"op": "delete", "network": "ROAD", "record": n, "expect": NB.rec_to_manifest(stock[n])})
    for rec in records():
        bridges.append({"op": "insert", "network": "ROAD", "at": 0, "record": rec})
    man = {
        "netpack": 1,
        "lang_twin": True,
        "name": PACKAGE,
        "version": VERSION,
        "author": "netmod (stream viaduct, round 2026-12-06 part 4)",
        "description": "Long low viaduct: every new road bridge, whatever its span, is built as a viaduct: the plain "
                       "bridge's deck on concrete hammerhead piers (the highway viaduct's pier) every third cell, "
                       "concrete abutments at both ends, no towers, arch or cables. The game picks a bridge record by "
                       "span (BRIDGE_TYPES.md 2), so the package deletes the eight stock ROAD Bridges records and "
                       "inserts one viaduct record per axis with minLen 1. It therefore excludes the bridge_mat_* "
                       "packages (netpack refuses a stock record deleted twice). Pieces behave and save as the stock "
                       "plain bridge pieces: a game without the package loads plain girder bridges. Bridges built "
                       "before the install keep their look. With bridge_onepiece's SPB block, parallel viaducts draw "
                       "as one (the one-piece forms of the piers and ramps are in this package, the deck cells use "
                       "bridge_onepiece's own forms of 88 / 11271). Art built by `py -3.12 viaduct_art.py build` "
                       "from the game's frames (not shipped).",
        "variants": variants + ow_variants,
        "bridges": bridges,
        "onepiece_lines": lines + ow_lines,
        "lanes": ow_lanes,
    }
    man["author"] += "; stream bvdeck (round 2026-12-11)"
    man["description"] += (" 0.2.0 (stream bvdeck): one-way forms %d.. (2 lanes each way on an avenue viaduct, 3 on a "
                           "boulevard viaduct, with the flat boulevard's markings and median) where the land ends of "
                           "the parallel viaducts convert one-way." % OW_ID0)
    man["description"] += " 0.2.1 (stream decknotree, round 2026-12-11, owner: \"don't put trees on avenues on bridges\"): the boulevard middle deck forms are grass only, no trees (the slope cells on land before a bridge keep theirs)."
    json.dump(man, open(os.path.join(pack, "manifest.json"), "w", encoding="utf-8", newline="\n"), indent=1, ensure_ascii=False)
    print("%d variants, %d spb lines, %d bridge edits -> %s" % (len(variants), len(lines), len(bridges), pack))


# ------------------------------------------------------------------------------------------------- pictures

def _cells_frames(pid, z, pack=None):
    """-> (frames0, frames1) for a cell piece at zoom z: stock, or the package's art when pid is one of ours."""
    if pid >= ID0:
        d = os.path.join(pack, "art", str(pid))
        anc = json.load(open(os.path.join(d, "anchors.json")))
        out = []
        for layer in (0, 1):
            fr = {}
            for r in range(4):
                n = netart.frame_name(z, r, layer)
                p = os.path.join(d, n)
                if os.path.isfile(p):
                    fr[(z, r)] = (Image.open(p).convert("RGBA"), tuple(anc[n]))
            out.append(fr)
        return out[0], out[1]
    return ({k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] == z},
            {k: v for k, v in netart.stock_frames(pid, 1).items() if k[0] == z})


def stock_layout(axis, n):
    import spb_preview as SP
    fam = "plain" if n < 6 else "arch" if n < 10 else "suspension" if n < 18 else "long"
    return SP.layout_row(fam, axis, n)


def compose_row(row, z, r, axis, pack, rows=1, masks=None):
    """offline picture of a bridge row (or `rows` parallel rows) through spb_preview.compose (ramps lifted)."""
    import spb_preview as SP
    cl = []
    for j in range(rows):
        for i, (pid, st) in enumerate(row):
            at = [len(row) - 1 - i, j] if axis == "x" else [rows - 1 - j, i]
            base = {p[0]: p[1] for p in PIECES}.get(pid, pid)
            e = SP.ramp_lift(base, axis) if i in (0, len(row) - 1) else 0.0
            show = pid
            if masks is not None:
                world = (1 if j > 0 else 0) | (2 if j < rows - 1 else 0)
                m = SP.local_mask(axis, st, world)
                show = masks(pid, m) if m else pid
            if show >= ID0:
                c = {"at": at, "dir": os.path.join(pack, "art", str(show)), "slot": st, "like": base, "e": e}
            else:
                c = {"at": at, "piece": show, "slot": st, "e": e}
            cl.append(c)
    return SP.compose(cl, z, r)



def sheet(out, pack, z=3, spans=(6, 12, 20, 40), axis="x", views=(0, 1, 2, 3)):
    blocks = []
    for n in spans:
        blocks.append([compose_row(stock_layout(axis, n), z, r, axis, pack) for r in views])
        blocks.append([compose_row(layout(axis, n), z, r, axis, pack) for r in views])
    _grid(blocks, out)


def _grid(blocks, out):
    cw = [max(b[i].width for b in blocks) for i in range(len(blocks[0]))]
    ch = [max(im.height for im in b) for b in blocks]
    img = Image.new("RGB", (sum(cw) + 4 * len(cw), sum(ch) + 6 * len(ch)), (20, 20, 20))
    y = 0
    for b, h in zip(blocks, ch):
        x = 0
        for im, w in zip(b, cw):
            img.paste(im.convert("RGB"), (x, y))
            x += w + 4
        y += h + 6
    img.save(out)
    print("sheet ->", out, img.size)


def pair(out, pack, z=3, n=12, rows=2, axis="x", onepiece_pack=None):
    """stock-look pair (each row its own railings) vs one-piece forms, 4 views. onepiece_pack = bridge_onepiece's
    folder for the forms of the stock deck pieces 88 / 11271."""
    import spb_preview as SP
    idx = {p[0]: i for i, p in enumerate(PIECES)}

    def masks(pid, m):
        if pid in idx:
            return form_id(idx[pid], m)
        d = SP.variant_dir(onepiece_pack, pid, m) if onepiece_pack else None
        return int(os.path.basename(d)) if d else pid
    row = layout(axis, n)
    blocks = [[compose_row(row, z, r, axis, pack, rows) for r in range(4)],
              [compose_row_any(row, z, r, axis, pack, rows, masks, onepiece_pack) for r in range(4)]]
    _grid(blocks, out)


def compose_row_any(row, z, r, axis, pack, rows, masks, onepiece_pack):
    import spb_preview as SP
    cl = []
    for j in range(rows):
        world = (1 if j > 0 else 0) | (2 if j < rows - 1 else 0)
        for i, (pid, st) in enumerate(row):
            at = [len(row) - 1 - i, j] if axis == "x" else [rows - 1 - j, i]
            base = {p[0]: p[1] for p in PIECES}.get(pid, pid)
            e = SP.ramp_lift(base, axis) if i in (0, len(row) - 1) else 0.0
            m = SP.local_mask(axis, st, world)
            show = masks(pid, m) if m else pid
            if show >= ID0:
                c = {"at": at, "dir": os.path.join(pack, "art", str(show)), "slot": st, "like": base, "e": e}
            elif show >= 31000:
                c = {"at": at, "dir": os.path.join(onepiece_pack, "art", str(show)), "slot": st, "like": base, "e": e}
            else:
                c = {"at": at, "piece": show, "slot": st, "e": e}
            cl.append(c)
    return SP.compose(cl, z, r)


def main(a):
    if len(a) < 2:
        print(__doc__)
        return 2

    def opt(k, d=None):
        return a[a.index(k) + 1] if k in a else d
    if "--pier" in a:
        PIER_STYLE[0] = opt("--pier")
    if "--game" in a:
        netart.set_game(os.path.abspath(opt("--game")))
    pack = os.path.abspath(opt("--pack", os.path.join(HERE, "examples", PACKAGE)))
    z = int(opt("--zoom", 3))
    if a[1] == "build":
        if len(a) > 2 and not a[2].startswith("--"):
            pack = os.path.abspath(a[2])
        zooms = range(5)
        if opt("--zooms"):
            lo, hi = opt("--zooms").split("-")
            zooms = range(int(lo), int(hi) + 1)
        build(pack, zooms)
        return 0
    if a[1] == "sheet":
        sheet(a[2], pack, z, tuple(int(t) for t in opt("--spans", "6,12,20,40").split(",")), opt("--axis", "x"),
              tuple(int(t) for t in opt("--views", "0,1,2,3").split(",")))
        return 0
    if a[1] == "pair":
        pair(a[2], pack, z, int(opt("--span", 12)), int(opt("--rows", 2)), opt("--axis", "x"),
             os.path.abspath(opt("--onepiece", os.path.join(HERE, "examples", "bridge_onepiece"))))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
