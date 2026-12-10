#!/usr/bin/env python3
r"""owlanes_seams.py - offline seam check of the one-way bridge forms (stream bvdeck, round 2026-12-11).

Lays out, per axis and median side, the chain a converted avenue / boulevard row drives across a bridge
    land half - ramp (state 2) - deck - deck - ramp (state 0) - land half
(x: west to east, z: north to south) with the one-way form each cell gets (the SPB local side rule), and checks every
shared edge with avlanes.check (each exit meets an entry at the same place and direction), in ENGLISH and English-UK.
Land: avcore's one-way half 21700 at the state whose median is on that side (avenue / boulevard outer rows), the
boulevard middle 20701 (two-way third lanes) for the middle row.

    py -3.12 -m netmod.owlanes_seams            # prints every problem, exit 1 if any
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
from netmod import lanekit as LK  # noqa: E402
from netmod import avlanes as AV  # noqa: E402
import owlanes  # noqa: E402

EX = os.path.join(HERE, "examples")
HALF = json.load(open(os.path.join(EX, "avenue_lanes", "avl_21700.lanes.json")))
MID = json.load(open(os.path.join(EX, "boulevard", "bvl_20701.lanes.json")))
CHAIN = {"x": (18051, 88, "E"), "z": (18050, 11271, "S")}


def local_side(axis, st, median):
    """A / B: side A is world N (x deck) / E (z deck) at state 0, the opposite at state 2."""
    a0 = 0 if axis == "x" else 1
    a = (a0 + st) & 3
    return "A" if a == median else "B"


def main():
    g = LK.Game()
    probs = []
    n = 0
    for axis, (ramp, deck, step) in CHAIN.items():
        medians = (0, 2) if axis == "x" else (1, 3)
        rows = [("av", m) for m in medians] + [("bvm", None)]
        for kind, med in rows:
            def form(pid, st):
                k = "bvm" if kind == "bvm" else "av" + local_side(axis, st, med)
                return owlanes.spec(pid, axis, k, 0)
            land = (HALF, med) if kind == "av" else (MID, 0 if axis == "x" else 1)
            chain = [land, (form(ramp, 2), 2), (form(deck, 0), 0), (form(deck, 0), 0), (form(ramp, 0), 0), land]
            for lang in ("ENGLISH", "English-UK"):
                for i in range(len(chain) - 1):
                    (a, sa), (b, sb) = chain[i], chain[i + 1]
                    p = AV.check(json.loads(json.dumps(a)), sa, json.loads(json.dumps(b)), sb, step, g, lang)
                    n += 1
                    probs += ["%s %s median %s, seam %d (%s): %s" % (axis, kind, med, i, lang, x) for x in p]
    for x in probs:
        print(x)
    print("%d seams checked, %d problems" % (n, len(probs)))
    return 1 if probs else 0


if __name__ == "__main__":
    sys.exit(main())
