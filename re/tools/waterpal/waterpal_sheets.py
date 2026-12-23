#!/usr/bin/env python3
"""waterpal_sheets.py - contact sheets from waterpal_shots.py pictures: stock first, labelled, JPEG 1400 px wide.
  py waterpal_sheets.py <work dir> <owner_shots dir>"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from waterpal import OPTIONS  # noqa: E402

NAMES = [("stock", "Stock")] + [(k, v[0]) for k, v in OPTIONS.items()]
SHEETS = [("rp", "shore", "1_shore"), ("rp", "wide", "2_wide"), ("rp", "close", "3_close"), ("lv", "wide", "4_liverpool"),
          ("sand", "shore", "5_sand"), ("snow", "shore", "6_snow")]


def main(work, out):
    font = ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf", 26)
    os.makedirs(out, exist_ok=True)
    for d, tag, name in SHEETS:
        pics = [(t, os.path.join(work, d, "%s_%s.png" % (k, tag))) for k, t in NAMES]
        pics = [(t, Image.open(p)) for t, p in pics if os.path.exists(p)]
        if not pics:
            print(name, "no pictures")
            continue
        w, h = pics[0][1].size
        cw, chh = 696, int(696 * h / w)
        rows = (len(pics) + 1) // 2
        s = Image.new("RGB", (1400, rows * (chh + 42)), (24, 26, 32))
        g = ImageDraw.Draw(s)
        for i, (t, im) in enumerate(pics):
            x, y = (i % 2) * 704, (i // 2) * (chh + 42)
            g.text((x + 8, y + 3), t, font=font, fill=(255, 255, 255))
            s.paste(im.resize((cw, chh), Image.LANCZOS), (x, y + 40))
        p = os.path.join(out, name + ".jpg")
        s.save(p, quality=88)
        print(name, len(pics), "pictures", s.size, os.path.getsize(p) // 1024, "KB")


if __name__ == "__main__":
    main(*sys.argv[1:3])
