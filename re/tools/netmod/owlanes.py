#!/usr/bin/env python3
r"""owlanes.py - lane specs of the one-way one-piece bridge forms (stream bvdeck, round 2026-12-11).

Known issue of sc3mods-2026-12-10: "On a one-piece avenue bridge cars use one of the two painted lanes of their
direction". Every one-piece form (bridge_onepiece and the packages derived from it) copies its stock base's lanes: one
lane each way per row (x decks: +x at z 80, -x at z 175; z decks: -z at x 80, +z at x 175; ramps the same, sloped).
The one-way forms (ids 43000.., spbridge_art.OW_KINDS) carry AVENUE_LANES.md's lanes instead:

  avenue row / boulevard outer row, open (median) side A or B: both lanes run the way a one-way half with its median
      on that side runs (21700 at state 0: median on z 0, traffic -x, inner lane z 80, outer z 175). The curb slot
      keeps the stock lane (it already runs that way: AVB's merge 21743 used exactly that slot), the median slot gets
      the stock lane reversed.
  boulevard middle row: the stock lanes moved to the boulevard middle's third-lane slots (20701: +x at z 14, -x at
      z 241; same directions as the stock 80 / 175), so they meet BV's middle piece and run beside the outer rows.

Side A = the edge v = 0 of slot 0 (lane z 0) on an x deck, u = 0 (lane x 255) on a z deck (spbridge_art). In the lane
frame a quarter turn maps (x, z) -> (255 - z, x) (lanekit.rot_pt), so the rule on an x deck (median z 0 -> -x) gives
on a z deck: median x 255 -> -z, median x 0 -> +z.

New curves (grant 44400..44499, NETPACK.md 11): six straight shapes; the library holds each at 4 rotations, which
cover the x and z decks: 44400 flat -x z 80 (= +x z 175 at rotation 2, the z decks' reversed lanes at 1 / 3), 44401
flat +x z 14 (the middle rows), 44402 / 44403 the ramp's reversed lanes, 44404 / 44405 the ramp's middle lanes,
44406..44408 the reverses of 44401 / 44404 / 44405 (English-UK's library holds every curve reversed). Same
heights as the stock curves (decks 1806, ramps 0 -> -512). No path keys (each language finds its curves by end points;
English-UK holds them reversed). Turn matrices one-way (high = transpose of low) or, on the middle, two-way.

    py -3.12 -m netmod.owlanes check            # compile every group / kind in every language (lanekit)
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

DECK_Y = 1806
SHAPES = {
    44400: [[255, DECK_Y, 80], [0, DECK_Y, 80]],
    44401: [[0, DECK_Y, 14], [255, DECK_Y, 14]],
    44402: [[255, -512, 80], [0, 0, 80]],
    44403: [[0, 0, 175], [255, -512, 175]],
    44404: [[0, 0, 14], [255, -512, 14]],
    44405: [[255, -512, 241], [0, 0, 241]],
    # English-UK holds every curve reversed: these three give it the middle lanes' forward copies
    44406: [[255, DECK_Y, 14], [0, DECK_Y, 14]],
    44407: [[255, -512, 14], [0, 0, 14]],
    44408: [[0, 0, 241], [255, -512, 241]],
    # the gentle slopes 11201 / 11202 (-256 over a cell): the boulevard middle's third lanes, both directions per slot
    44409: [[0, 0, 14], [255, -256, 14]],
    44410: [[255, -256, 241], [0, 0, 241]],
    44411: [[255, -256, 14], [0, 0, 14]],
    44412: [[0, 0, 241], [255, -256, 241]],
}
# stock slope lanes (lanekit describe, 2026-12-10): slot 80 then slot 175; axis = the lane coordinate the road runs along
STOCK_SLOPE = {
    31: ("z", ([80, -512, 255], [80, 0, 0]), ([175, 0, 0], [175, -512, 255])),
    32: ("x", ([0, 0, 80], [255, -512, 80]), ([255, -512, 175], [0, 0, 175])),
    11201: ("z", ([80, -256, 255], [80, 0, 0]), ([175, 0, 0], [175, -256, 255])),
    11202: ("x", ([0, 0, 80], [255, -256, 80]), ([255, -256, 175], [0, 0, 175])),
}


def slope_mid_spec(base, vid):
    """the one-way-deck boulevard's sloped middle (avenue_bridge 33612..33615, BV's bvbw): the slope's stock lanes moved
    to the middle's third-lane slots z 14 / 241 (along x) or x 14 / 241 (along z), same directions (20701's)."""
    axis, l80, l175 = STOCK_SLOPE[base]
    lanes = [_shift(l80, axis, 80, 14), _shift(l175, axis, 175, 241)]
    used = []
    for a, b in lanes:
        for sh, pts in SHAPES.items():
            for r in range(4):
                if _rot(pts, r) in ([list(a), list(b)], [list(b), list(a)]):
                    used.append(sh)
    turns = sorted({(side_name(a), side_name(b)) for a, b in lanes})
    return {
        "piece": vid, "states": [0, 1, 2, 3], "flag": 0, "alt": alt_of(base), "mirror_uk": False,
        "_comment": "bvdeck (owlanes.py): boulevard middle on slope %d before a one-way bridge deck: third lanes kept at "
                    "14 / 241 up to the ramp (BVB's 21747 moved them to 80 / 175)" % base,
        "vehicle": {"class": "car", "speed": 64000, "lanes": [{"from": list(a), "to": list(b)} for a, b in lanes]},
        "pedestrian": {"walks": [], "exits": []},
        "connects": {"road": [list(t) for t in turns]},
        "curves": [{"shape": sh, "pts": SHAPES[sh]} for sh in sorted(set(used))],
    }
RAMPS_X = {18051, 18052, 16067}
RAMPS_Z = {18050, 18053, 16070}
KINDS = ("avA", "avB", "bvoA", "bvoB", "bvm")       # mask 4..8 in the spb lines

# stock lanes per group (lanekit describe, 2026-12-10): (from, to) for slot 80 then slot 175
STOCK = {
    ("x", 0): (([0, DECK_Y, 80], [255, DECK_Y, 80]), ([255, DECK_Y, 175], [0, DECK_Y, 175])),
    ("x", 1): (([0, 0, 80], [255, -512, 80]), ([255, -512, 175], [0, 0, 175])),
    ("z", 0): (([80, DECK_Y, 255], [80, DECK_Y, 0]), ([175, DECK_Y, 0], [175, DECK_Y, 255])),
    ("z", 1): (([80, -512, 255], [80, 0, 0]), ([175, 0, 0], [175, -512, 255])),
}
_ALT = {}


def alt_of(pid):
    if pid in _ALT:
        return _ALT[pid]
    q = 11301 if pid == 11300 else pid              # 11300 has no state-0 record (only placed at state 2)
    out = subprocess.run([sys.executable, "-B", "-m", "netmod.lanekit", "describe", str(q)],
                         cwd=os.path.join(HERE, ".."), capture_output=True, text=True).stdout
    _ALT[pid] = json.loads(out).get("alt", [0, 0, 0, 0])
    return _ALT[pid]


def side_name(p):
    x, z = p[0], p[-1]
    if x == 0:
        return "x-"
    if x == 255:
        return "x+"
    if z == 0:
        return "z-"
    if z == 255:
        return "z+"
    raise ValueError(p)


def _rev(lane):
    a, b = lane
    return (list(b), list(a))


def _shift(lane, axis, frm, to):
    def mv(p):
        p = list(p)
        if axis == "x":
            p[-1] = to if p[-1] == frm else p[-1]
        else:
            p[0] = to if p[0] == frm else p[0]
        return p
    return (mv(lane[0]), mv(lane[1]))


def lanes_for(pid, axis, kind):
    ramp = 1 if (pid in RAMPS_X or pid in RAMPS_Z) else 0
    l80, l175 = STOCK[(axis, ramp)]
    if kind == "bvm":
        return [_shift(l80, axis, 80, 14), _shift(l175, axis, 175, 241)], False
    side = kind[-1]
    if axis == "x":                                 # A = lane z 0: inner slot 80, curb 175 (keep the -x lane)
        keep, inner = (l175, l80) if side == "A" else (l80, l175)
    else:                                           # A = lane x 255: inner slot 175, curb 80 (keep the -z lane)
        keep, inner = (l80, l175) if side == "A" else (l175, l80)
    return [keep, _rev(inner)], True


def spec(pid, axis, kind, vid):
    lanes, oneway = lanes_for(pid, axis, kind)
    turns = sorted({(side_name(a), side_name(b)) for a, b in lanes})
    if oneway:
        assert len(turns) == 1, (pid, axis, kind, turns)
        conn = {"low": [list(turns[0])], "high": [[turns[0][1], turns[0][0]]]}
    else:
        conn = [list(t) for t in turns]
    used = []
    for a, b in lanes:
        for s, pts in SHAPES.items():
            for r in range(4):
                if _rot(pts, r) in ([list(a), list(b)], [list(b), list(a)]):    # forward: English, reversed: English-UK
                    used.append(s)
    return {
        "piece": vid,
        "states": [0, 1, 2, 3],
        "flag": 0,
        "alt": alt_of(pid),
        "mirror_uk": False,
        "_comment": "bvdeck (owlanes.py): one-way one-piece form of %d (%s deck, %s)" % (pid, axis, kind),
        "vehicle": {"class": "car", "speed": 64000, "lanes": [{"from": list(a), "to": list(b)} for a, b in lanes]},
        "pedestrian": {"walks": [], "exits": []},
        "connects": {"road": conn},
        "curves": [{"shape": s, "pts": SHAPES[s]} for s in sorted(set(used))],
    }


def _rot(pts, r):
    out = []
    for p in pts:
        x, y, z = p
        for _ in range(r):
            x, z = 255 - z, x
        out.append([x, y, z])
    return out


def check():
    """compile every piece / kind in every language with the new curves injected (as netpack's install does)."""
    from netmod import lanekit as LK
    from netmod import hwlanes as HL
    import spbridge_art as S
    g = LK.Game()
    bad = n = 0
    for pid, axis, fam in S.art_pieces():
        for kind in KINDS:
            sp = spec(pid, axis, kind, 43000)
            HL.inject(g, sp)
            for lang in g.langs():
                try:
                    c = LK.compile_spec(json.loads(json.dumps(sp)), g, lang)
                    for w in c["warnings"]:
                        print("warn %d %s %s %s: %s" % (pid, axis, kind, lang, w))
                    n += 1
                except Exception as e:              # noqa: BLE001
                    bad += 1
                    print("FAIL %d %s %s %s: %s" % (pid, axis, kind, lang, e))
    for base in STOCK_SLOPE:
        sp = slope_mid_spec(base, 43000)
        HL.inject(g, sp)
        for lang in g.langs():
            try:
                LK.compile_spec(json.loads(json.dumps(sp)), g, lang)
                n += 1
            except Exception as e:                  # noqa: BLE001
                bad += 1
                print("FAIL slope %d %s: %s" % (base, lang, e))
    print("%d compiles, %d failed" % (n, bad))
    return bad


if __name__ == "__main__":
    sys.path.insert(0, os.path.join(HERE, ".."))
    sys.path.insert(0, HERE)
    if len(sys.argv) > 1 and sys.argv[1] == "check":
        sys.exit(1 if check() else 0)
    print(__doc__)
