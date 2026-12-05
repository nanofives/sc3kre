"""crop.py <tag> [pad]: crop fd/<tag>.png around the last GHOSTPLACE ghost rect in resize.log -> fd/<tag>_crop.png (x2)"""
import re, sys, pathlib
from PIL import Image
HERE = pathlib.Path(__file__).resolve().parent
tag = sys.argv[1]; pad = int(sys.argv[2]) if len(sys.argv) > 2 else 40
rects = re.findall(rb"GHOSTPLACE> ghost .*?rect \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", (HERE / "resize.log").read_bytes())
x0, y0, x1, y1 = map(int, rects[-1])
im = Image.open(HERE / "fd" / (tag + ".png"))
box = (max(0, x0 - pad), max(0, y0 - pad), min(im.width, x1 + pad), min(im.height, y1 + pad))
c = im.crop(box)
c.resize((c.width * 2, c.height * 2), Image.NEAREST).save(HERE / "fd" / (tag + "_crop.png"))
print(tag, box)
