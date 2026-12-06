#!/usr/bin/env python3
r"""avbridge.py - one-way avenue halves meeting parallel road bridges (stream roadmenu round 3, 2026-12-06).

AVENUE_LANES.md 2: a one-way half carries both lanes in its direction (median side z 80, curb side z 175 in the frame of
21700 at state 0: band along x, the z+ half, median on its N edge, traffic -x). A stock road bridge ramp (16067 /
18051 / 18052 along x, 16070 / 18050 / 18053 along z, measured with lanekit describe at states 0 and 2) is a two-way
road: in that frame its -x lane is at z 175 and its +x lane at z 80, at both states. So only the half's CURB lane meets
the bridge lane of its own direction; a car on the median lane would reach the ramp at a node where no lane of its
direction starts. sc3netmod's AVL block (AVB, sc3netmod_avl.c) therefore writes, on the transition row (the first
flat straight row in from the ramps; avenue slope rows between it and the ramps get the band's one-way slope halves,
plain road slopes 31 / 32 stay stock):

  21743 MERGE (the half flows into the bridge, ramp beyond its exit side): median lane (255,80)->(0,175) on a new
        S-curve, curb lane (255,175)->(0,175) straight
  21744 SPLIT (the half comes off the bridge, ramp beyond its entry side): curb lane (255,175)->(0,175) straight,
        (255,175)->(0,80) on a new S-curve

Both are variants of 11204 with 21700's art (avenue_lanes art/11204), one-way turn matrix, saved as 11204. The
bridges themselves stay stock two-way; AVB HOP (SC3NETMOD_AVBHOP) makes the trip router obey their straight matrices
so it cannot step across between the two bridges, and each one carries one direction. Curves:
29600 merge S-curve, 29602 split S-curve; 29601 / 29603 = their geometry reversed, whose English-UK copies (stored
reversed, lanekit MIRROR_LANGS) are the forward UK curves. No path keys: each language's library is searched by end
points (AVENUE_LANES.md 2). The straight curb lane uses stock 256 (English) and 29604 (geometry (0,175)->(255,175), the English-UK forward copy, the
same role as avcore's 23603, so the package validates without avenue_lanes).

Round 4 (2026-12-06, boulevards at three parallel bridges, sc3netmod BV block BVB, line `bvb 21745 21746 21747`):

  21745 / 21746  BV's MERGE / SPLIT: the lanes of 21743 / 21744 under BV's own ids (AVL reverts its own pieces when they
        are in no avenue band, and a boulevard's outer row is not one); art of the boulevard's outer row 20700
  21747 BV MIDDLE TRANSITION (variant of 29, the boulevard middle's base): the middle's two third lanes, +x at z 14 and
        -x at z 241 in its state-0 frame (boulevard bvl_20701), move to the stock road slots, +x at z 80 and -x at z 175
        (the ramp's lanes, same directions, so they do not cross): (0,14)->(255,80) onto the bridge at +x, (255,175)->
        (0,241) off it. At the -s end BV writes it at state 2 (the same piece turned half a circle). Two-way straight
        matrix, plain road art (29). Curves 29605 / 29607 forward, 29606 / 29608 reversed (English-UK forward copies).

  py -3.12 -m netmod.avbridge build <package dir>       write avb_21743..21747.lanes.json
  py -3.12 -m netmod.avbridge check [<overlay root>]   avlanes.check of every seam: 21700 -> merge -> ramp, ramp ->
                                                       split -> 21700, both axes, both directions (needs the package
                                                       installed in the game the lanekit Game reads)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

MERGE, SPLIT = 21743, 21744
BV_MERGE, BV_SPLIT, BV_MID = 21745, 21746, 21747                     # round 4: BVB
SH_MIDIN, SH_MIDIN_UK, SH_MIDOUT, SH_MIDOUT_UK = 29605, 29606, 29607, 29608
SH_MERGE, SH_MERGE_UK, SH_SPLIT, SH_SPLIT_UK, SH_CURB_UK = 29600, 29601, 29602, 29603, 29604
RAMPS_X = (16067, 18051, 18052)        # ROAD_GRND_Bridges.txt records axis 0, A / E lists
RAMPS_Z = (16070, 18050, 18053)        # axis 1


def _s_curve(z0, z1, n=9):
    """x 255 -> 0 in n points, z from z0 to z1 along a smoothstep (zero slope at both edges: the lane leaves and
    enters the cell parallel to the band, as the straight lanes do)"""
    pts = []
    for i in range(n):
        t = i / (n - 1)
        s = t * t * (3 - 2 * t)
        pts.append([int(round(255 * (1 - t))), 0, int(round(z0 + (z1 - z0) * s))])
    return pts


def _spec(piece, lanes, curves, note):
    with open(os.path.join(HERE, "examples", "avenue_lanes", "avl_21700.lanes.json"), encoding="utf-8") as f:
        base = json.load(f)
    return {"piece": piece, "states": [0, 1, 2, 3], "flag": 0, "mirror_uk": False, "_comment": note,
            "vehicle": {"class": "car", "speed": base["vehicle"]["speed"], "lanes": lanes},
            "pedestrian": base["pedestrian"], "connects": base["connects"], "curves": curves}


def specs():
    m = _s_curve(80, 175)
    s = _s_curve(175, 80)
    curb_uk = {"shape": SH_CURB_UK, "pts": [[x, 0, 175] for x in range(0, 256, 32)] + [[255, 0, 175]]}
    merge = _spec(MERGE, [{"from": [255, 80], "to": [0, 175]}, {"from": [255, 175], "to": [0, 175]}],
                  [{"shape": SH_MERGE, "pts": m}, {"shape": SH_MERGE_UK, "pts": list(reversed(m))}, curb_uk],
                  "avbridge: one-way half whose exit side meets a road bridge ramp: the median lane merges into the curb "
                  "slot (the only slot where the two-way ramp carries this direction). Frame of 21700 at state 0.")
    split = _spec(SPLIT, [{"from": [255, 175], "to": [0, 175]}, {"from": [255, 175], "to": [0, 80]}],
                  [{"shape": SH_SPLIT, "pts": s}, {"shape": SH_SPLIT_UK, "pts": list(reversed(s))}, curb_uk],
                  "avbridge: one-way half whose entry side meets a road bridge ramp: traffic arrives in the curb slot and "
                  "splits over both lanes. Frame of 21700 at state 0.")
    # round 4: BV's twins of the merge / split (same lanes) and the boulevard middle transition
    bvm = dict(merge, piece=BV_MERGE, _comment="avbridge round 4 (BVB): " + merge["_comment"] + " BV's own id (boulevard outer row).")
    bvs = dict(split, piece=BV_SPLIT, _comment="avbridge round 4 (BVB): " + split["_comment"] + " BV's own id (boulevard outer row).")
    with open(os.path.join(HERE, "examples", "boulevard", "bvl_20701.lanes.json"), encoding="utf-8") as f:
        mid = json.load(f)
    a_in = list(reversed(_s_curve(80, 14)))       # (0,14) -> (255,80): +x lane onto the bridge
    a_out = _s_curve(175, 241)                    # (255,175) -> (0,241): -x lane off the bridge
    bvmid = {"piece": BV_MID, "states": [0, 1, 2, 3], "flag": mid.get("flag", 0), "mirror_uk": False,
             "_comment": "avbridge round 4 (BVB): boulevard middle row on the transition column before three parallel road "
                         "bridges: its third lanes (+x z 14, -x z 241, bvl_20701) move to the ramp's slots (+x z 80, -x z 175). "
                         "State 0 = bridge at +x; BV writes state 2 at the -x end.",
             "vehicle": {"class": "car", "speed": mid["vehicle"]["speed"],
                         "lanes": [{"from": [0, 14], "to": [255, 80]}, {"from": [255, 175], "to": [0, 241]}]},
             "pedestrian": mid["pedestrian"], "connects": mid["connects"],
             "curves": [{"shape": SH_MIDIN, "pts": a_in}, {"shape": SH_MIDIN_UK, "pts": list(reversed(a_in))},
                        {"shape": SH_MIDOUT, "pts": a_out}, {"shape": SH_MIDOUT_UK, "pts": list(reversed(a_out))}]}
    return merge, split, bvm, bvs, bvmid


def cmd_build(d):
    for sp in specs():
        p = os.path.join(d, "avb_%d.lanes.json" % sp["piece"])
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            json.dump(sp, f, indent=1)
        print("wrote", p)


def cmd_check(root=None):
    from netmod import avlanes as A
    from netmod import lanekit as LK
    game = LK.Game(root) if root else None   # root = a tree's mods/netmod/overlay (the installed pieces live there)
    probs = 0
    # band along x (AVL axis 1): first half state 2 travels E, second half state 0 travels W; ramps along x.
    # band along z (axis 0): first half state 1 travels N, second half state 3 travels S; ramps along z.
    for ramps, halves in ((RAMPS_X, ((2, "E"), (0, "W"))), (RAMPS_Z, ((1, "N"), (3, "S")))):
        for r in ramps:
            for rs in (0, 2):
                for st, travel in halves:
                    back = {"E": "W", "W": "E", "N": "S", "S": "N"}[travel]
                    # flowing into the bridge: 21700 -> merge -> ramp, ramp beyond the merge's travel side
                    for a, sa, b, sb, side in ((21700, st, MERGE, st, travel), (MERGE, st, r, rs, travel),
                                               (r, rs, SPLIT, st, travel), (SPLIT, st, 21700, st, travel)):
                        pr = A.check(a, sa, b, sb, side, game=game)
                        if pr:
                            probs += 1
                            print("%s.%d -> %s.%d across %s: %s" % (a, sa, b, sb, side, "; ".join(pr)[:300]))
    print("%d seam(s) with problems" % probs)
    return 1 if probs else 0


def main(a):
    if len(a) >= 3 and a[1] == "build":
        cmd_build(a[2])
        return 0
    if len(a) >= 2 and a[1] == "check":
        return cmd_check(a[2] if len(a) >= 3 else None)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
