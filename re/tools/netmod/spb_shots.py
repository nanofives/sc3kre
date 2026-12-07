#!/usr/bin/env python3
r"""spb_shots.py - frame dumps of one spot in 4 view rotations (stream spbridge). SC3_PID = the game (running, not
paused: the camera goes through rb_lab's Frida camera job). Window raised in the normal z-order for each shot
(ft_shot.py), never focused. Writes OUT_r{0..3}.png and OUT.jpg (2 x 2 sheet, about 1400 px wide).

  py -3.12 spb_shots.py X,Z ZOOM OUT [crop W,H]     crop: centre crop of each shot before the sheet
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
from PIL import Image  # noqa: E402
import rb_lab  # noqa: E402


def main(a):
    if len(a) < 4:
        print(__doc__)
        return 2
    x, z = map(int, a[1].split(","))
    zoom, out = int(a[2]), a[3]
    crop = tuple(map(int, a[4].split(","))) if len(a) > 4 else None
    ims = []
    for rot in range(4):
        for _ in range(2):              # the first call after a rotation change can leave the old centre: set it twice
            rb_lab.cam(x, z, zoom, rot)
            time.sleep(1.0)
        p = "%s_r%d.png" % (out, rot)
        subprocess.run([sys.executable, "-B", os.path.join(HERE, "ft_shot.py"), p, "2"], check=True,
                       capture_output=True)
        im = Image.open(p).convert("RGB").crop((0, 0, 704, 540))     # the view, without side panel and bar
        if crop:
            cx, cy = im.width // 2, im.height // 2
            im = im.crop((cx - crop[0] // 2, cy - crop[1] // 2, cx + crop[0] // 2, cy + crop[1] // 2))
        ims.append(im)
        os.remove(os.path.splitext(p)[0] + ".jpg")
    w, h = ims[0].size
    sheet = Image.new("RGB", (2 * w + 6, 2 * h + 6), (0, 0, 0))
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % 2) * (w + 6), (i // 2) * (h + 6)))
    if sheet.width != 1400:
        sheet = sheet.resize((1400, round(sheet.height * 1400 / sheet.width)), Image.LANCZOS)
    sheet.save(out + ".jpg", quality=88)
    print("sheet ->", out + ".jpg")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
