#!/usr/bin/env python3
r"""bridgepick_thumbs.py - the pictures of the bridge type chooser (stream bridgepick, round 2026-12-09).

The chooser window (sc3resize_bridgepick.c) shows <game>\mods\netmod\bridgepick\<look>.bmp for the selected type:
stock_long, stock_susp, stock_arch, stock_plain, stock_rail for the game's own records, and <package>.bmp (the netpack
name, mods\netmod\tables\<package>.txt) for a package's look. Each picture is a short bridge of that look along x, laid
with the game's own layout rule (ramp, B.., C x k, D.., ramp: FUN_1000122a, BRIDGE_TYPES.md 2) and composed from the
look's own frames (stock frames from the game's DAT files, a package's art/ folder), view 0, zoom 2, on the window's
picture well colour. 24-bit BMP, at most 176 x 112 (the well). A look without a picture shows "no picture".

    py -3.12 bridgepick_thumbs.py --out <dir> [--examples <re/tools/netmod/examples>] [--zoom 2] [--sheet <png>]

Game art: the pictures are made from the game's frames, never committed (deny-by-default .gitignore); the release stage
writes them into its mods\netmod\bridgepick folder with this script.
"""
import argparse
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
from PIL import Image  # noqa: E402
import netart  # noqa: E402
import spb_preview as SP  # noqa: E402
import spbridge_art as S  # noqa: E402

WELL = (0x31, 0x34, 0x5a)
PIC_W, PIC_H = 176, 112
SPAN = {18: 20, 10: 12, 6: 8, 1: 4}          # cells shown per band (minLen): enough for one tower / arch / pier rhythm
STOCK = {"stock_long": "long", "stock_susp": "suspension", "stock_arch": "arch", "stock_plain": "plain"}


def layout(rec, n):
    """rec = (A, B, C list, D, E) of (piece, state) -> the row for n water cells, ramps included"""
    A, B, C, D, E = rec
    k = n // len(C)
    ac = (n - k * len(C)) >> 1
    row = [B] * ac + list(C) * k
    row += [D] * (n - len(row))
    return [A] + row + [E]


def compose(row, z, bases, pack):
    cl = []
    for i, (pid, st) in enumerate(row):
        base = bases.get(pid, pid)
        e = SP.ramp_lift(base, "x") if i in (0, len(row) - 1) else 0.0
        at = [len(row) - 1 - i, 0]
        if pid in bases:
            cl.append({"at": at, "dir": os.path.join(pack, "art", str(pid)), "slot": st, "like": base, "e": e})
        else:
            cl.append({"at": at, "piece": pid, "slot": st, "e": e})
    return SP.compose(cl, z, 0)


def finish(img):
    """the compose background -> the well colour, scaled down to fit the well"""
    img = img.convert("RGBA")
    px = img.load()
    bg = SP.BG
    for y in range(img.height):
        for x in range(img.width):
            if px[x, y] == bg or px[x, y][3] == 0:
                px[x, y] = WELL + (255,)
    img = img.convert("RGB")
    s = min(PIC_W / img.width, PIC_H / img.height, 1.0)
    if s < 1.0:
        img = img.resize((max(1, int(img.width * s)), max(1, int(img.height * s))), Image.LANCZOS)
    return img


def looks(examples):
    """-> [(key, record (A,B,C,D,E), minLen, bases {variant id: base}, package dir or None)]"""
    out = []
    for key, fam in STOCK.items():
        rec = S.RECORDS[fam]
        out.append((key, rec, {"long": 18, "suspension": 10, "arch": 6, "plain": 1}[fam], {}, None))
    out.append(("stock_rail", SP.RAIL_RECORDS["x"], 1, {}, None))
    for man in sorted(glob.glob(os.path.join(examples, "*", "manifest.json"))):
        m = json.load(open(man, encoding="utf-8"))
        bases = {v["id"]: v["base"] for v in m.get("variants", [])}
        for op in m.get("bridges") or []:
            if op.get("op") != "insert" or op.get("record", {}).get("axis") != 0:
                continue
            r = op["record"]
            t = lambda l: [tuple(x) for x in l]   # noqa: E731
            rec = (t(r["a"])[0], t(r["b"])[0], t(r["span"]), t(r["d"])[0], t(r["e"])[0])
            out.append((m["name"], rec, r["min_len"], bases, os.path.dirname(man)))
            break
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--examples", default=os.path.join(HERE, "examples"))
    ap.add_argument("--zoom", type=int, default=2)
    ap.add_argument("--sheet")
    a = ap.parse_args(argv)
    os.makedirs(a.out, exist_ok=True)
    made, skipped, pics = 0, [], []
    for key, rec, minlen, bases, pack in looks(a.examples):
        if pack and any(not os.path.isdir(os.path.join(pack, "art", str(p))) for p in bases
                        if p in {x[0] for x in [rec[0], rec[1], rec[3], rec[4]] + list(rec[2])}):
            skipped.append(key + " (art/ not built)")
            continue
        n = SPAN.get(minlen, max(minlen, 4))
        if key == "stock_rail":
            n = 6
        if key == "bridge_viaduct":
            n = 9
        img = finish(compose(layout(rec, n), a.zoom, bases, pack))
        img.save(os.path.join(a.out, key + ".bmp"))
        pics.append((key, img))
        made += 1
        print("[%d] %s: %d cells, %dx%d" % (made, key, n, img.width, img.height), flush=True)
    if skipped:
        print("skipped: " + ", ".join(skipped))
    if a.sheet and pics:
        cols = 4
        rows = (len(pics) + cols - 1) // cols
        sh = Image.new("RGB", (cols * (PIC_W + 8), rows * (PIC_H + 8)), (20, 20, 20))
        for i, (k, im) in enumerate(pics):
            x, y = (i % cols) * (PIC_W + 8) + 4, (i // cols) * (PIC_H + 8) + 4
            sh.paste(im, (x + (PIC_W - im.width) // 2, y + (PIC_H - im.height) // 2))
        sh.save(a.sheet)
    print("bridgepick_thumbs: %d picture(s) in %s" % (made, a.out))


if __name__ == "__main__":
    main(sys.argv[1:])
