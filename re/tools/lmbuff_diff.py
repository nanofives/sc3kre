"""lmbuff_diff.py - A/B of the Ver datos frames two lmbuff_lab.sh runs dumped (child lmbuff, round 2026-12-01b).

  py -3.12 lmbuff_diff.py RUNS_DIR A_TAG B_TAG OUT.png [--views v1:aura,v2:crime,v6:land value,v7:pollution]

Crops the map area of the Ver datos dialog (dataview_lab's dialog at (434, 92) x1.5 for a 1600x900 client), counts the
pixels that differ by more than 24 grey levels, prints the count and the box per view, and writes B with the changed
pixels in red, one view per column, A above. The frames are EA art: keep OUT under MAIN\\verify (gitignored).
"""
import sys
from PIL import Image, ImageChops, ImageDraw

runs, ta, tb, out = sys.argv[1:5]
views = [("v1", "aura"), ("v2", "crime"), ("v6", "land value"), ("v7", "pollution")]
if "--views" in sys.argv:
    views = [tuple(x.split(":", 1)) for x in sys.argv[sys.argv.index("--views") + 1].split(",")]
x0, y0, f = 434, 92, 1.5
box = (x0 + int(60 * f), y0 + int(50 * f), x0 + int(420 * f), y0 + int(370 * f))
cols = []
for v, n in views:
    a = Image.open("%s/%s/fd/%s.png" % (runs, ta, v)).convert("RGB").crop(box)
    b = Image.open("%s/%s/fd/%s.png" % (runs, tb, v)).convert("RGB").crop(box)
    d = ImageChops.difference(a, b).convert("L")
    m = d.point(lambda q: 255 if q > 24 else 0)
    bb = m.getbbox()
    cnt = sum(1 for q in m.getdata() if q)
    print("%-11s changed px %6d  box %s" % (n, cnt, bb))
    cols.append((n, a, Image.composite(Image.new("RGB", a.size, (255, 0, 0)), b, m)))
W, H = cols[0][1].size
im = Image.new("RGB", (W * len(cols), 2 * H + 32), "white")
dr = ImageDraw.Draw(im)
for i, (n, a, b) in enumerate(cols):
    im.paste(a, (i * W, 16))
    im.paste(b, (i * W, 32 + H))
    dr.text((i * W + 4, 2), "%s: %s" % (ta, n), fill="black")
    dr.text((i * W + 4, 18 + H), "%s: %s, red = differs" % (tb, n), fill="black")
im.save(out)
print("wrote", out)
