#!/usr/bin/env python3
r"""avcol.py - column boxes (task avjunc2, 2026-12-05): a road crossing where the two sides do not line up as one
avenue. Twin of the AVXCOL part of sc3netmod_avx.c (avx_cols); pieces go into avenue_junctions (avjunc_build.py).

Owner report 2026-12-05 (verify/avjunc2): two junctions drew as the stock 39 / 43 / 39 column:
  jog     an avenue crossing a road with its two arms one row apart (arm W on rows 1, 2 of the column, arm E on rows
          0, 1): no AVX box fits (a box spans both halves of ONE band), so both bands stayed two-way
  mixed   an avenue on one side of the road, a boulevard (3 rows, BV) on the other: BV leaves the column to the stock
          tiler ("a junction inside an end region"), the avenue band stayed two-way

A column box is the 3 road cells of the crossing road's column, rows 0..2 across the band axis. Each side along the
band (the faces) is an AVENUE on two adjacent rows (a straight pair, one row closed) or a BOULEVARD (all three rows,
BV's). Faces allowed: avenue + avenue on different rows (jog), avenue + boulevard (mixed). Ends of the column (rows 0
and 2, across): a connected road (T) or closed. Cell sides, state-0 frame of the box (band along x, rows N to S):
  avenue half   h 0 = the row-j half (runs E), h 1 the row j+1 half (runs W): mode O when it runs away from the box,
                I when into it; T when avcore leaves that band two-way (demoted)
  boulevard     row 0 = like h 0, row 2 = like h 1, row 1 = M (BV's middle lane pair, slots 14 / 241: one lane each
                way; avjunc.py mode M)
  internal      rows to rows: outline I, mode T (an opening, two-way)
  uncovered     the face's free row: closed
  ends          road: A / T, nothing: C

Finder details that live only in the C block (no offline twin of the finder yet): a column cell may hold 29 / 39 / 43,
11203 (the T end row when the road stops at the column) or an AVX box piece; connections are read from the pieces
(not avx_endcaps' re-read); a boulevard face is BV's dry run (bv_takes) on stock rows, or three BV pieces once BV has
converted it; the avenue face of a mixed column gets no noses (BV's narrowing check reads only straight cells as the
band); a regular box on a column cell yields to the column.

  py -3.12 -m netmod.avcol pieces PACK     add the column-box cells avjunc_pieces.json lacks (ids COL_IDS)
  py -3.12 -m netmod.avcol list            every column cell (outline, modes) per shape, and which piece serves it
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

from netmod import avjunc_rule as R     # noqa: E402

COL_IDS = list(range(21779, 21800))
HDIR = (1, 3)                            # along x: h 0 runs E, h 1 runs W (sc3netmod_avx.c AVX_HDIR[0])


def face_sides(face, side):
    """face: ('A', j) avenue on rows j, j + 1 / ('B',) boulevard; side 1 (E) or 3 (W) -> {row: (outline, mode, arm)}
    arm: 'A' for an avenue face (demotable), None else"""
    out = {}
    if face[0] == "A":
        j = face[1]
        for h in (0, 1):
            out[j + h] = ("A", "O" if HDIR[h] == side else "I", "A")
        for k in range(3):
            out.setdefault(k, ("C", "C", None))
    else:
        out[0] = ("A", "O" if HDIR[0] == side else "I", None)
        out[2] = ("A", "O" if HDIR[1] == side else "I", None)
        out[1] = ("A", "M", None)
    return out


def column(fw, fe, n_road, s_road, dem_w=False, dem_e=False):
    """-> [(outline NESW, modes NESW)] for rows 0..2"""
    W, E = face_sides(fw, 3), face_sides(fe, 1)
    cells = []
    for k in range(3):
        o, m = [None] * 4, [None] * 4
        if k == 0:
            o[0], m[0] = ("A", "T") if n_road else ("C", "C")
        else:
            o[0], m[0] = "I", "T"
        if k == 2:
            o[2], m[2] = ("A", "T") if s_road else ("C", "C")
        else:
            o[2], m[2] = "I", "T"
        for e, F, dem in ((3, W, dem_w), (1, E, dem_e)):
            ol, md, arm = F[k]
            o[e], m[e] = ol, ("T" if (dem and arm) else md)
        cells.append(("".join(o), "".join(m)))
    return cells


def shapes():
    """every face pair the rule takes -> name"""
    out = []
    for jw in (0, 1):
        out.append(("jog W%d E%d" % (jw, 1 - jw), ("A", jw), ("A", 1 - jw)))
    for j in (0, 1):
        out.append(("mixed W avenue %d E boulevard" % j, ("A", j), ("B",)))
        out.append(("mixed W boulevard E avenue %d" % j, ("B",), ("A", j)))
    return out


def all_cells():
    """-> {(outline0, modes0): [labels]} canonical, every shape x ends x demotion"""
    need = {}
    for name, fw, fe in shapes():
        for nr in (0, 1):
            for sr in (0, 1):
                for dw in (0, 1):
                    for de in (0, 1):
                        if (dw and fw[0] != "A") or (de and fe[0] != "A"):
                            continue
                        for k, (o, m) in enumerate(column(fw, fe, nr, sr, dw, de)):
                            c = R.canonical(o, m)
                            if c is None:
                                raise SystemExit("no canonical form for %s %s" % (o, m))
                            need.setdefault((c[0], c[1]), []).append("%s n%d s%d dem%d%d row%d" % (name, nr, sr, dw, de, k))
    return need


def cmd_list(a):
    T = json.load(open(os.path.join(a.pack, "avjunc_pieces.json"))) if a.pack else {"box": []}
    have = {(r["outline"], r["modes"]): r["id"] for r in T["box"]}
    need = all_cells()
    for (o, m), labels in sorted(need.items()):
        print("%s %s %-6s %s" % (o, m, have.get((o, m), "NEW"), labels[0] + (" (+%d)" % (len(labels) - 1) if len(labels) > 1 else "")))
    print("%d cells, %d new" % (len(need), sum(1 for k in need if k not in have)))


def cmd_pieces(a):
    p = os.path.join(a.pack, "avjunc_pieces.json")
    T = json.load(open(p))
    have = {(r["outline"], r["modes"]): r["id"] for r in T["box"]}
    used = {r["id"] for r in T["box"]}
    free = [i for i in COL_IDS if i not in used]
    new = [k for k in sorted(all_cells()) if k not in have]
    if len(new) > len(free):
        raise SystemExit("%d new column cells, %d free ids" % (len(new), len(free)))
    for (o, m), pid in zip(new, free):
        T["box"].append({"id": pid, "outline": o, "modes": m, "base": R.save_base(o), "cells_all_oneway": 0,
                         "_": "avcol.py: column box cell (task avjunc2)"})
    json.dump(T, open(p, "w", newline="\n"), indent=1)
    print("added %d column cells: %s" % (len(new), [(pid, o, m) for (o, m), pid in zip(new, free)]))


def main(argv=None):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", choices=["pieces", "list"])
    ap.add_argument("pack", nargs="?")
    a = ap.parse_args(argv)
    return {"pieces": cmd_pieces, "list": cmd_list}[a.cmd](a) or 0


if __name__ == "__main__":
    sys.exit(main())
