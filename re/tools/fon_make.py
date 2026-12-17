#!/usr/bin/env python3
"""fon_make.py - write a DBCS bitmap font (.fon) in the format GZServiceD reads for CJK languages (langany 2026-12-17).

For TESTS: the game's CJK text needs font12j.fon / font16j.fon (Japanese), font16b5.fon (Traditional Chinese) ... in the
language folder (cSC3App::ctrlmgr_setup 0x0040efd8). EA's fonts are not ours to ship, so this rasterizes a Windows
TrueType face into the same format. Output stays in a dev tree; never publish it.

FORMAT [CONFIRMED @ GZServiceD]: the file is loaded whole (FUN_100089b7, fopen "rb"); the last 0x38 bytes are 14 int32:
  [0] unused by the loader   [1] code page (+0x4c: 932, 936, 949, 950; 874 = Thai, single byte)   [2] nonzero = has data (+0x50)
  [3] SB cell width (+0x58)   [4] SB rows (+0x5c)   [5] SB extra advance (+0x60)
  [6] DB cell width (+0x64)   [7] DB rows (+0x68)   [8] DB extra advance (+0x6c)
  [9] bytes per SB glyph (+0x70)   [10] bytes per DB glyph (+0x74)   [11] DB glyph count (+0x78)
  [12] blank rows above the glyph (+0x7c)   [13] extra line height (+0x80)
Glyphs from offset 0: 256 single-byte glyphs of [9] bytes, then DB glyphs of [10] bytes at index FUN_10008851(lead<<8|trail)
(FUN_10008acc). Each glyph: rows of (width+7)//8 bytes, bit 7 = leftmost pixel (FUN_10008b16). Advance = width + extra
(FUN_10008dbe); line height = [13] + [12] + rows (FUN_10008d8f).

  py -3.12 re/tools/fon_make.py <out.fon> --cp 932 --px 12 [--face C:/Windows/Fonts/msgothic.ttc]
"""
import argparse
import struct

from PIL import Image, ImageDraw, ImageFont


def db_index(cp, lead, trail):
    """GZServiceD FUN_10008851: DBCS code -> glyph index, None if not a valid pair for the code page."""
    if cp == 932:
        if (0x80 < lead < 0xa0 or 0xdf < lead < 0xfd) and (0x3f < trail < 0x7f or 0x7f < trail < 0xfd):
            return (lead - (0x81 if lead < 0xe0 else 0xc1)) * 0xbc + trail - (0x40 if trail < 0x80 else 0x41)
    elif cp == 936:
        if 0xa0 < lead < 0xfd and 0xa0 < trail < 0xff:
            return lead * 0x5e - 0x3bbf + trail
    elif cp == 949:
        if 0xaf < lead < 0xc9 and 0xa0 < trail < 0xff:
            return lead * 0x5e - 0x4141 + trail
    elif cp == 950:
        if 0xa0 < lead < 0xfa and (0x3f < trail < 0x7f or 0xa0 < trail < 0xff):
            return lead * 0x9d - 0x62bd + trail - (0x40 if trail < 0x80 else 0x62)
    return None


def glyph(font, ch, w, h, base):
    """1-bit rows, MSB first, for character ch in a w x h cell."""
    stride = (w + 7) // 8
    out = bytearray(stride * h)
    if not ch or not ch.isprintable():
        return bytes(out)
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((0, base), ch, fill=255, font=font, anchor="ls")
    px = im.load()
    for y in range(h):
        for x in range(w):
            if px[x, y] >= 128:
                out[y * stride + x // 8] |= 0x80 >> (x % 8)
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--cp", type=int, default=932)
    ap.add_argument("--px", type=int, default=12)
    ap.add_argument("--face", default="C:/Windows/Fonts/msgothic.ttc")
    a = ap.parse_args()
    h = a.px
    sbw, dbw = h // 2, h
    font = ImageFont.truetype(a.face, h)
    base = font.getmetrics()[0]
    codec = "cp%d" % a.cp
    sb = []
    for c in range(256):
        try:
            ch = bytes([c]).decode(codec) if c >= 0x20 else ""
        except UnicodeDecodeError:
            ch = ""
        sb.append(glyph(font, ch, sbw, h, base))
    idx = {}
    for lead in range(0x81, 0x100):
        for trail in range(0x40, 0x100):
            i = db_index(a.cp, lead, trail)
            if i is not None and i >= 0:
                idx[i] = (lead, trail)
    count = max(idx) + 1
    dbb = ((dbw + 7) // 8) * h
    db = bytearray(dbb * count)
    drawn = 0
    for i, (lead, trail) in idx.items():
        try:
            ch = bytes([lead, trail]).decode(codec)
        except UnicodeDecodeError:
            continue
        g = glyph(font, ch, dbw, h, base)
        db[i * dbb:(i + 1) * dbb] = g
        drawn += 1
    sbb = ((sbw + 7) // 8) * h
    trailer = struct.pack("<14i", 0, a.cp, 1, sbw, h, 1, dbw, h, 1, sbb, dbb, count, 0, 1)
    with open(a.out, "wb") as f:
        f.write(b"".join(sb) + bytes(db) + trailer)
    print("%s: code page %d, %d px, SB %dx%d, DB %dx%d, %d DB slots (%d drawn), %d bytes"
          % (a.out, a.cp, h, sbw, h, dbw, h, count, drawn, 256 * sbb + len(db) + 0x38))


if __name__ == "__main__":
    main()
