#!/usr/bin/env python3
r"""hwfork_build.py - the highway fork-T package (task berlint, round 2026-12-09 item 7, owner: "en berlin está esta
intersección T pequeña incompleta", MAIN\verify\round1209\owner_berlin_T.png).

The case (measured on the shipped saves, verify/berlint/RESULTS.md). A highway stem forks at a crotch into two diagonal
highway legs (stock bands 15106 / 15052 and 11224 / 11223) that land side by side on the near row of a straight through
highway. The two landing cells would need both legs' inner halves plus the through carriageway; no HWAY rule has a piece
for that, so the stock tiler left 15149 "Highway Construction" there, and the shipped cities keep it in their saves:
Berlin 5, Frankfurt 2, Moscow 3. The router cannot use the place either: 15149 has no turn matrix, the near row is cut
at the leg cells (15106 turns x- only to z-), and stem -> far side / far side -> stem do not exist.

Canonical frame (state 0 = Berlin (171,69) shifted by (-171,-69)): axis a = world x, cross c = world z. The through
highway runs along a on rows c 0 (near, drives +a) and 1 (far, drives -a); the stem comes from -c on columns a 0 / 1
(a 1 drives +c); the legs' medians run from the crotch (1, -1) to (-1, 1) and to (3, 1). P0 = (0, 0), P1 = (1, 0) are
the stock 15149 cells. Footprint (FULL layout, 8 cells):
    (0,-1) Cl  (1,-1) Cr          the leg cells at the crotch (stock 15106.0 / 11224.0 at turn 0)
    (-1,0) Lm  (0,0) P0  (1,0) P1  (2,0) Rm     near row: the legs' full cells and the two 15149 cells
               (0,1) F0  (1,1) F1               far row (stock plain 15051.0 at turn 0)
BASIC layout (the far row holds an on-ramp join at (0,1) or (1,1), so no turn can be added there): P0 / P1 with the
through lanes only (33808 / 33809, same art) + Lm / Rm; Cl, Cr, F0, F1 stay stock.

Art: one hwpaint scene (stem, the two legs as stock diagonal bands, the through highway last so its top wins; the near
carriageway's outer parapet is open where the legs join), every footprint cell painted from it, lit twins included.
Lanes (hand-authored, stock node positions at every border, new curves 33860..): through both ways on the near and far
rows, the legs' stock outer lanes (W -> stem, stem -> E), and the two crossings: stem -> W (Cr -> Cl -> P0 -> F0, merges
into the far row) and E -> stem (F1 -> P1 -> Cr -> Cl, joins the stem's northbound column). Turn matrices: auto.

Ids (orchestrator grant 2026-12-09, asked): pieces 33800..33809, lit twins 33850..33859 (piece + 50), lane curve shapes
33860..33899. Saved (hwys) as what the stock city holds in each cell, so a game without the mod loads it as shipped.

  py -3.12 hwfork_build.py art      <pkg> [--jobs N] [--only ID,...]   paint pieces + lit twins into <pkg>/art/<id>
  py -3.12 hwfork_build.py lanes    <pkg>                              hwfk_<id>.lanes.json
  py -3.12 hwfork_build.py check    <pkg>                              compile the lane specs (lanekit), twin check
  py -3.12 hwfork_build.py manifest <pkg>                              <pkg>/manifest.json
  py -3.12 hwfork_build.py preview  <pkg> <out.png> [--zoom 3]         the footprint with stock neighbours, 4 views
Game art never goes in git (examples/*/art is gitignored).
"""
import argparse
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)

ID0, TWIN_OFF, SHAPE0, SHAPE_END = 33800, 50, 33860, 33899
ART_FROM = 15127
Y = 1024

# piece id -> (role, cell (a, c), base, art piece id (painted once, shared by the basic P cells))
ROLES = ("P0", "P1", "Lm", "Rm", "Cl", "Cr", "F0", "F1", "P0b", "P1b")
CELL = {"P0": (0, 0), "P1": (1, 0), "Lm": (-1, 0), "Rm": (2, 0), "Cl": (0, -1), "Cr": (1, -1), "F0": (0, 1),
        "F1": (1, 1), "P0b": (0, 0), "P1b": (1, 0)}
BASE = {"P0": 15051, "P1": 15051, "Lm": 15106, "Rm": 11224, "Cl": 15106, "Cr": 11224, "F0": 15051, "F1": 15051,
        "P0b": 15051, "P1b": 15051}
# rule-table role numbers (sc3netmod_hwfork.c reads `hwfk <role> <piece>`)
ROLE_NO = {r: i for i, r in enumerate(ROLES)}


def pieces():
    """{id: role} in id order"""
    return {ID0 + i: r for i, r in enumerate(ROLES)}


def art_id(pid):
    r = pieces()[pid]
    return ID0 + ROLE_NO[r[:2]] if r.endswith("b") else pid


# saved (id, state) per piece state 0..3: what the shipped city holds there at that turn (measured on the 10 shipped
# junctions: full leg cells only ever at state 0, families swap at odd turns, the far straight is 15051 / 73)
DIAG_A = ((15106, 0), (11224, 0), (15106, 0), (11224, 0))      # Lm, Cl (15106.0 at turn 0)
DIAG_B = ((11224, 0), (15106, 0), (11224, 0), (15106, 0))      # Rm, Cr
FAR = ((15051, 0), (73, 2), (15051, 2), (73, 0))               # F0, F1
SAVED = {"P0": ((15149, 0),) * 4, "P1": ((15149, 0),) * 4, "P0b": ((15149, 0),) * 4, "P1b": ((15149, 0),) * 4,
         "Lm": DIAG_A, "Cl": DIAG_A, "Rm": DIAG_B, "Cr": DIAG_B, "F0": FAR, "F1": FAR}


def scene():
    """stem, both legs, the through highway last (its top wins inside rows 0 / 1); the near carriageway's outer
    parapet is open where a leg's deck meets row 0's outer edge (z = 0): a <= 1 - g and a >= 1 + g, g = the half-width
    of the gore nose left between the two legs' inner parapets (x + z = W_DIAG * sqrt2, x - z = 2 - W_DIAG * sqrt2)"""
    from netmod import hwpaint as HP
    P = HP.Path
    w = HP.W_DIAG * HP.SQ2                                   # band half-width measured along x (0.89)
    stem = HP.highway(P.line((1.0, -9.0), (1.0, -1.0)), ends=(False, False))
    wleg = HP.highway_diag(P.line((1.0, -1.0), (-1.0, 1.0)), ends=(False, False))
    eleg = HP.highway_diag(P.line((1.0, -1.0), (3.0, 1.0)), ends=(False, False))
    thr = P.line((-9.0, 1.0), (10.0, 1.0))                   # s = x + 9 on the near (right) carriageway
    # W leg parapets meet z = 0 at x = -w (outer) / +w (inner), E leg at 2 - w (inner) / 2 + w (outer)
    near = HP.Deck(thr.offset(-0.5), 1.0, "hw", "right", HP.H, name="hw_right",
                   gaps=[(9.0 - w, 9.0 + w), (9.0 + 2.0 - w, 9.0 + 2.0 + w)])
    far = HP.Deck(thr.offset(0.5).reversed(), 1.0, "hw", "right", HP.H, name="hw_left")
    return HP.Scene(stem + wleg + eleg + [near, far])


def _paint(job):
    pid, twin, out = job
    from netmod import hwpaint as HP
    role = pieces()[pid]
    d = os.path.join(out, str(pid + (TWIN_OFF if twin else 0)))
    sc = scene()
    if twin:
        HP.paint_twin(sc, CELL[role], d)
    else:
        HP.paint_cell(sc, CELL[role], d)
    return d


def cmd_art(a):
    from multiprocessing import Pool
    only = {int(x) for x in a.only.split(",")} if a.only else None
    jobs = [(pid, tw, os.path.join(a.pkg, "art")) for pid in pieces() if art_id(pid) == pid for tw in (False, True)
            if not only or pid in only]
    os.makedirs(os.path.join(a.pkg, "art"), exist_ok=True)
    with Pool(a.jobs) as pool:
        for i, d in enumerate(pool.imap_unordered(_paint, jobs)):
            print("[%d/%d] %s PASS" % (i + 1, len(jobs), d), flush=True)
    return 0


# ------------------------------------------------------------------------------------------------ lanes

def _pt(p):
    return [int(p[0]), Y, int(p[1])]


def _dir_in(p):
    """direction of travel entering at border point p (x, z in 0..255)"""
    x, z = p
    if x == 0:
        return (1.0, 0.0)
    if x == 255:
        return (-1.0, 0.0)
    if z == 0:
        return (0.0, 1.0)
    return (0.0, -1.0)


def _dir_out(p):
    x, z = p
    if x == 0:
        return (-1.0, 0.0)
    if x == 255:
        return (1.0, 0.0)
    if z == 0:
        return (0.0, -1.0)
    return (0.0, 1.0)


def curve(a, b, n=9):
    """lane curve from border point a to border point b (lane units), entering / leaving square to the borders:
    a straight when the two headings agree and the points line up, else a cubic Bezier with handles of 0.55 x the
    distance, 9 points (stock curves carry 2..9)"""
    da, db = _dir_in(a), _dir_out(b)
    if da == db and ((da[0] and a[1] == b[1]) or (da[1] and a[0] == b[0])):
        return [_pt(a), _pt(b)]
    dist = math.hypot(b[0] - a[0], b[1] - a[1])
    k = 0.55 * dist
    p1 = (a[0] + da[0] * k, a[1] + da[1] * k)
    p2 = (b[0] - db[0] * k, b[1] - db[1] * k)
    out = []
    for i in range(n):
        t = i / (n - 1.0)
        u = 1 - t
        x = u ** 3 * a[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t ** 3 * b[0]
        z = u ** 3 * a[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t ** 3 * b[1]
        out.append([int(round(min(255, max(0, x)))), Y, int(round(min(255, max(0, z))))])
    out[0], out[-1] = _pt(a), _pt(b)
    return out


# the stock lanes each leg / far cell keeps (lanekit describe of the base at state 0): (from, to, path, speed)
STOCK = {
    "15106_out": [((0, 111), (110, 0), 16641, 95999), ((0, 195), (194, 0), 16385, None)],          # W -> stem
    "15106_in": [((255, 61), (60, 255), 16129, None), ((255, 145), (144, 255), 15873, 95999)],      # Cr -> P0
    "11224_out": [((61, 0), (255, 195), 16128, None), ((145, 0), (255, 111), 15872, None)],         # stem -> E
    "11224_in": [((111, 255), (0, 145), 16640, None), ((195, 255), (0, 61), 16384, None)],          # P1 -> Cl
    "15051_far": [((255, 61), (0, 61), 15105, None), ((255, 145), (0, 145), 14849, None)],          # through -a
}
THROUGH = [((0, 110), (255, 110)), ((0, 194), (255, 194))]                                       # near row, +a


def lane_plan():
    """{role: (stock lanes [(from, to, path, speed)], new lanes [(from, to)])}"""
    thr_lm = [((0, 111), (255, 110)), ((0, 195), (255, 194))]       # Lm: enter at 15106's own nodes
    thr_rm = [((0, 110), (255, 111)), ((0, 194), (255, 195))]       # Rm: leave at 11224's own nodes
    return {
        "P0": ([], THROUGH + [((60, 0), (60, 255)), ((144, 0), (144, 255))]),          # + stem -> W crossing
        "P1": ([], THROUGH + [((111, 255), (111, 0)), ((195, 255), (195, 0))]),        # + E -> stem crossing
        "P0b": ([], THROUGH),
        "P1b": ([], THROUGH),
        "Lm": (STOCK["15106_out"], thr_lm),
        "Rm": (STOCK["11224_out"], thr_rm),
        "Cl": (STOCK["15106_out"] + STOCK["15106_in"], [((255, 61), (194, 0)), ((255, 145), (110, 0))]),
        "Cr": (STOCK["11224_out"] + STOCK["11224_in"], [((61, 0), (0, 61)), ((145, 0), (0, 145))]),
        "F0": (STOCK["15051_far"], [((60, 0), (0, 61)), ((144, 0), (0, 145))]),
        "F1": (STOCK["15051_far"], [((255, 61), (195, 0)), ((255, 145), (111, 0))]),
    }


def build_specs():
    """{pid: spec}; new curves get shapes SHAPE0.. (one per distinct point list)"""
    from netmod import hwlanes as HL
    shapes, specs = {}, {}
    nxt = SHAPE0
    for pid, role in pieces().items():
        old, new = lane_plan()[role]
        lanes, curves = [], []
        for a, b, path, sp in old:
            ln = {"from": _pt(a), "to": _pt(b), "path": path, "speed": sp or HL.HW_SPEED}
            lanes.append(ln)
        for a, b in new:
            pts = curve(a, b)
            key = json.dumps(pts)
            if key not in shapes:
                shapes[key] = nxt
                nxt += 1
            s = shapes[key]
            if not any(c["shape"] == s for c in curves):
                curves.append({"shape": s, "pts": pts})
            lanes.append({"from": _pt(a), "to": _pt(b), "path": s * 256, "speed": HL.HW_SPEED})
        specs[pid] = {"piece": pid, "states": [0, 1, 2, 3], "flag": 0,
                      "vehicle": {"class": "car", "speed": HL.HW_SPEED, "lanes": lanes},
                      "connects": {"road": "auto"}, "curves": curves}
    if nxt - 1 > SHAPE_END:
        raise SystemExit("lane curves need shapes up to %d, the grant ends at %d" % (nxt - 1, SHAPE_END))
    return specs, nxt


def cmd_lanes(a):
    specs, nxt = build_specs()
    for pid, spec in specs.items():
        f = os.path.join(a.pkg, "hwfk_%d.lanes.json" % pid)
        json.dump(spec, open(f, "w", encoding="utf-8"), indent=1)
        print(pid, pieces()[pid], "%d lanes" % len(spec["vehicle"]["lanes"]),
              [(tuple(ln["from"][::2]), tuple(ln["to"][::2])) for ln in spec["vehicle"]["lanes"]])
    print("lanes: %d specs, curve shapes %d..%d" % (len(specs), SHAPE0, nxt - 1))
    return 0


def cmd_check(a):
    from netmod import hwlanes as HL
    from netmod import lanekit as LK
    from netmod import hwpaint as HP
    bad = 0
    # one game for every spec: curve shapes are shared between specs (inject twice = same points, allowed)
    for pid, role in pieces().items():
        spec = json.load(open(os.path.join(a.pkg, "hwfk_%d.lanes.json" % pid), encoding="utf-8"))
        masks, warns = HL.compile_check(spec)
        sides = sorted({(LK.SIDES[min(LK.boundary_sides(ln["from"][0], ln["from"][2]))],
                         LK.SIDES[min(LK.boundary_sides(ln["to"][0], ln["to"][2]))]) for ln in spec["vehicle"]["lanes"]})
        print(pid, role, "turns", sides, "masks", {k: "0x%08X" % v for k, v in (masks or {}).items()})
        for w in warns:
            print("   ", w)
        bad += len(warns)
        aid = art_id(pid)
        tw = os.path.join(a.pkg, "art", str(aid + TWIN_OFF))
        if os.path.isdir(tw):
            print("    twin", HP.twin_check(os.path.join(a.pkg, "art", str(aid)), tw))
    return 1 if bad else 0


def cmd_manifest(a):
    variants, lanes, lines = [], [], []
    ps = pieces()
    for pid, role in ps.items():
        aid = art_id(pid)
        a_, c_ = CELL[role]
        nm = "Highway interchange (fork T %s %d,%d)" % (role, a_, c_)     # netnames family row: {X} in each language
        for vid, adir, extra in ((pid, aid, ""), (pid + TWIN_OFF, aid + TWIN_OFF, " (lit twin of %d)" % pid)):
            variants.append({"id": vid, "base": BASE[role], "network": "HWAY",
                             "name": {"*": nm + extra, "ENGLISH": "Nudo de autopista"},
                             "art": {"from": ART_FROM, "png_dir": "art/%d" % adir, "ground_under": True},
                             "trblkatt": "copy_base"})
            lanes.append({"piece": vid, "spec": "hwfk_%d.lanes.json" % pid})
    for pid in ps:
        lines.append("hwyp %d 0" % pid)
    for pid, role in ps.items():
        lines.append("hwys %d %s" % (pid, " ".join("%d %d" % s for s in SAVED[role])))
    for pid in ps:
        lines.append("hwyl %d %d" % (pid, pid + TWIN_OFF))
    for pid, role in ps.items():
        lines.append("hwfk %d %d" % (ROLE_NO[role], pid))
    man = {
        "netpack": 1, "lang_twin": True, "name": "highway_fork", "version": "1.0.0", "author": "sc3kre",
        "description": "Task berlint: a highway stem that forks into two diagonal legs landing side by side on a "
                       "straight highway (Berlin, Frankfurt, Moscow ship 10 of them as Highway Construction tiles) "
                       "becomes a complete T: drawn, through traffic both ways, stem to either side and either side "
                       "to the stem. Saved as the stock tiles, so a game without the mod loads the city as shipped.",
        "game": {"Apps/SIMNTWRK.DLL": "693f65724a08f1bbc920c4ede1b6c1d5c78c8b95fce0164da10b03fbfe526f61"},
        "variants": variants, "lanes": lanes, "highway_lines": lines,
    }
    json.dump(man, open(os.path.join(a.pkg, "manifest.json"), "w", encoding="utf-8"), indent=1)
    print("manifest:", len(variants), "variants,", len(lanes), "lane specs,", len(lines), "highway lines")
    return 0


# stock neighbourhood of the turn-0 layout (Berlin (171,69) shifted): (a, c) -> (piece, state)
STOCK_AROUND = {(-1, -1): (15052, 2), (2, -1): (11223, 0), (0, -2): (73, 2), (1, -2): (73, 0), (0, -3): (73, 2),
                (1, -3): (73, 0), (-2, 0): (15051, 2), (3, 0): (15051, 2), (-3, 0): (15051, 2), (4, 0): (15051, 2),
                (-1, 1): (15051, 0), (2, 1): (15051, 0), (-2, 1): (15051, 0), (3, 1): (15051, 0), (-3, 1): (15051, 0),
                (4, 1): (15051, 0)}
STOCK_FOOT = {"P0": (15149, 0), "P1": (15149, 0), "Lm": (15106, 0), "Rm": (11224, 0), "Cl": (15106, 0),
              "Cr": (11224, 0), "F0": (15051, 0), "F1": (15051, 0)}


def cmd_preview(a):
    """the turn-0 layout with stock neighbours, stock (top row) and with the package (bottom row), 4 views"""
    from PIL import Image
    from netmod import netart as NA
    rows = []
    for mod in (False, True):
        cells = [{"at": [-x, z], "piece": p, "slot": s} for (x, z), (p, s) in STOCK_AROUND.items()]
        for role, (p, s) in STOCK_FOOT.items():
            x, z = CELL[role]
            if mod:
                cells.append({"at": [-x, z], "dir": os.path.join(a.pkg, "art", str(ID0 + ROLE_NO[role])), "slot": 0})
            else:
                cells.append({"at": [-x, z], "piece": p, "slot": s})
        shots = NA.preview({"cells": cells}, None, zooms=[a.zoom], rots=range(4))
        rows.append([shots[(a.zoom, r)] for r in range(4)])
    W = sum(i.width for i in rows[0])
    H = sum(max(i.height for i in r) for r in rows)
    sheet = Image.new("RGBA", (W, H), (40, 60, 40, 255))
    y = 0
    for r in rows:
        x = 0
        for i in r:
            sheet.alpha_composite(i.convert("RGBA"), (x, y))
            x += i.width
        y += max(i.height for i in r)
    sheet.convert("RGB").save(a.out, quality=90)
    print("preview", a.out, sheet.size)
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(prog="hwfork_build.py")
    ap.add_argument("cmd", choices=("art", "lanes", "check", "manifest", "preview"))
    ap.add_argument("pkg")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--only", default="")
    ap.add_argument("--zoom", type=int, default=3)
    a = ap.parse_args(argv)
    return {"art": cmd_art, "lanes": cmd_lanes, "check": cmd_check, "manifest": cmd_manifest,
            "preview": cmd_preview}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
