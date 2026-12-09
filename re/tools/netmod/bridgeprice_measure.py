#!/usr/bin/env python3
r"""bridgeprice_measure.py - how much structure each bridge look has, measured from its art (stream bridgeprice,
round 2026-12-09, owner: "los puentes con mayor cantidad de estructura deberian ser mas caros").

For every Bridges record along x (the stock families of ROAD_GRND_Bridges.txt, the rail record, and every package look
under examples/bridge_*/manifest.json with a `bridges` insert), the span is laid with the game's own layout rule (ramp,
B.., C x k, D.., ramp: SIMNTWRK FUN_1000122a, BRIDGE_TYPES.md 2) for the band's picture length, and each span cell's
frame (layer 0 = the whole piece, view 0, zoom --zoom) is counted: opaque pixels (alpha > 0) above the deck surface
(piece_px), plus what the look's two ramps add over the stock ramp they replace (decorated looks put their towers,
obelisks and statues there). measure = those pixels / span cells. The deck slab and the girders under it are not structure here (every look has a deck).

The deck, railings and girder are in every look, so the plain girder deck is the floor: structure = measure - floor,
floor = the smallest road measure. The factor is linear in that structure:

    factor = 1 + (TOP - 1) * (measure - floor) / (measure_ref - floor),   clamped to [1, MAX], rounded to 0.05

with measure_ref = the stock long suspension (the family with towers and cables over the most cells) and TOP its
factor. Rail has one family (no choice): factor 1.

    py -3.12 bridgeprice_measure.py [--top 2.75] [--max 3.0] [--zoom 3] [--ini <out .ini>] [--md <out .md>]

The .ini is what sc3netmod reads (mods\netmod\bridgeprice.ini, [factors] <look>=<factor>, look = the chooser's
picture name: stock_long / stock_susp / stock_arch / stock_plain / stock_rail / <netpack name>). Hand edits are fine:
the file is data.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import numpy as np  # noqa: E402
import bridgepick_thumbs as T  # noqa: E402
import netart  # noqa: E402
import spbridge_art as S  # noqa: E402
import spb_preview as SP  # noqa: E402

NAMES = {"stock_long": "Long suspension (stock)", "stock_susp": "Suspension (stock)", "stock_arch": "Arch (stock)",
         "stock_plain": "Plain girder (stock)", "stock_rail": "Rail bridge (stock)"}


def piece_px(pid, st, z, bases, pack, e=None, stock=False):
    """-> (opaque pixels above the deck surface, all opaque pixels) of one span cell's frame, or None (no frame).
    Above = screen y above the top outline of the cell's diamond at the deck height (S.DECK_E zoom-3 px over the
    registration vertex, the stock deck paint height): far railing, towers, arches, cables, lamps, statues. The
    pixel (px, py) of a frame with anchor (L, T) sits at (px - L, py - T) from the cell's registration point (its left
    corner at height 0: a flat road frame, piece 29, has that corner at y = T; spb_preview.compose)."""
    if pid in bases and not stock:
        c = {"dir": os.path.join(pack, "art", str(pid))}
        like = bases[pid]
    elif pid in bases:
        c = {"piece": bases[pid]}
        like = bases[pid]
    else:
        c = {"piece": pid}
        like = pid
    fr = SP._frames(c, 0)
    if (z, st) not in fr:
        return None
    im, anc = fr[(z, st)]
    if anc is None:
        anc = netart.stock_frames(like, 0)[(z, st)][1]
    al = np.asarray(im.convert("RGBA"))[:, :, 3] > 0
    W = netart.TILE_W[z]
    h, w = al.shape
    dx = np.arange(w) - anc[0]
    s = np.clip(2.0 * dx / W, 0.0, 2.0)                 # u + v on the deck plane for that column
    dmin = np.where(s <= 1.0, -s, s - 2.0)              # smallest v - u reachable in the cell: the top outline
    ytop = dmin * W / 4.0 - (S.DECK_E if e is None else e) * W / 64.0   # offset from the registration point
    dy = np.arange(h)[:, None] - anc[1]
    above = al & (dy < ytop[None, :])
    return int(above.sum()), int(al.sum())


def measure(rec, minlen, key, z, bases, pack):
    n = T.SPAN.get(minlen, max(minlen, 4))
    if key == "stock_rail":
        n = 6
    if key == "bridge_viaduct":
        n = 9
    full = T.layout(rec, n)
    row = full[1:-1]
    up, tot = [], []
    for pid, st in row:
        p = piece_px(pid, st, z, bases, pack)
        if p is None:
            return None, None, None, n
        up.append(p[0])
        tot.append(p[1])
    # the ramps (A / E, on the land cells): a ramp deck slopes from the ground to the deck, so no deck line fits it.
    # Its structure = what the look's ramp adds over the stock ramp it is a variant of (gate towers, obelisks, statues
    # stand there): pixels above the ground-height line, variant minus base, >= 0. Stock ramps add 0.
    ramp = 0
    for pid, st in (full[0], full[-1]):
        if pid in bases:
            v, b = piece_px(pid, st, z, bases, pack, e=0.0), piece_px(pid, st, z, bases, pack, e=0.0, stock=True)
            if v and b:
                ramp += max(0, v[0] - b[0])
    return (sum(up) + ramp) / float(len(up)), sum(tot) / float(len(tot)), ramp, n


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--examples", default=os.path.join(HERE, "examples"))
    ap.add_argument("--zoom", type=int, default=3)
    ap.add_argument("--top", type=float, default=2.75)
    ap.add_argument("--max", type=float, default=3.0)
    ap.add_argument("--ini")
    ap.add_argument("--md")
    a = ap.parse_args(argv)
    rows = []
    for i, (key, rec, minlen, bases, pack) in enumerate(T.looks(a.examples)):
        m, t, rp, n = measure(rec, minlen, key, a.zoom, bases, pack)
        rows.append((key, minlen, n, m, t, rp))
        print("[%d] %s: band %d, %d cells, %s px/cell above the deck (ramps add %s px), %s in all" % (i + 1, key, minlen, n, "%.0f" % m if m else "no art", rp, "%.0f" % t if t else "-"),
              flush=True)
    road = [r for r in rows if r[0] != "stock_rail" and r[3]]
    floor = min(r[3] for r in road)
    ref = [r[3] for r in rows if r[0] == "stock_long"][0]
    out = []
    for key, minlen, n, m, t, rp in rows:
        if key == "stock_rail" or not m:
            f = 1.0
        else:
            f = 1.0 + (a.top - 1.0) * (m - floor) / (ref - floor)
            f = min(a.max, max(1.0, f))
            f = round(f * 20) / 20.0
        out.append((key, minlen, n, m, f, t, rp))
    print("floor %.0f px/cell, reference (stock_long) %.0f px/cell, top %.2f, max %.2f, zoom %d"
          % (floor, ref, a.top, a.max, a.zoom))
    for key, minlen, n, m, f, t, rp in sorted(out, key=lambda r: -r[4]):
        print("  %-26s band %2d  %4s px/cell  structure %5s  factor %.2f" % (
            key, minlen, "%.0f" % m if m else "-", "%.0f" % (m - floor) if m else "-", f))
    if a.ini:
        with open(a.ini, "w", newline="\r\n") as fo:
            fo.write("; Bridge price factors (sc3netmod BRIDGEPRICE). The game charges budget cost 0x3e82 per water cell\n")
            fo.write("; for every bridge type (SIMNTWRK FUN_1000122a 0x100014b8). With this file each type costs that price\n")
            fo.write("; times its factor. Generated by re/tools/netmod/bridgeprice_measure.py from the art (opaque pixels per\n")
            fo.write("; span cell above the deck surface, zoom %d, view 0): factor = 1 + (%.2f - 1) * (px - %.0f) / (%.0f - %.0f), clamped 1..%.2f.\n"
                     % (a.zoom, a.top, floor, ref, floor, a.max))
            fo.write("; Edit freely: <look>=<factor>, look = stock_long / stock_susp / stock_arch / stock_plain / stock_rail\n")
            fo.write("; or a netpack name. A look not listed takes the factor of the stock family of its length band.\n")
            fo.write("; Off: SC3NETMOD_BRIDGEPRICE=0 (sc3mods.ini [env], the mods page row) = the stock price.\n")
            fo.write("[factors]\n")
            for key, minlen, n, m, f, t, rp in out:
                if m:                                  # a look without built art is not measured: band fallback
                    fo.write("%s=%.2f\n" % (key, f))
        print("wrote " + a.ini)
    if a.md:
        with open(a.md, "w", encoding="utf-8") as fo:
            fo.write("| look | band (minLen) | span cells laid | ramps add (px) | px above the deck / span cell | "
                     "structure (px - floor) | all px / span cell | factor |\n")
            fo.write("|---|---:|---:|---:|---:|---:|---:|---:|\n")
            for key, minlen, n, m, f, t, rp in sorted(out, key=lambda r: (-r[1], -r[4])):
                if not m:
                    continue
                fo.write("| %s | %d | %d | %d | %.0f | %s | %.0f | %.2f |\n" % (
                    NAMES.get(key, key), minlen, n, rp, m,
                    "%.0f" % (m - floor) if key != "stock_rail" else "-", t, f))
        print("wrote " + a.md)


if __name__ == "__main__":
    main(sys.argv[1:])
