"""mkpics.py - rel1211: the 12-10b post's pictures (verify/postfix/work/small) plus new ones composed from the 12-11
streams' owner_shots, 900 px wide, JPEG quality 72 like postfix. Run from the repo root."""
import os, shutil
from PIL import Image, ImageChops, ImageDraw

SRC = "verify/postfix/work/small/"
OUT = "verify/mods_release_1211/work/post_pics/"
W = 900
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(SRC):
    shutil.copyfile(SRC + f, OUT + f)


def save(img, name):
    if img.width != W:
        img = img.resize((W, round(img.height * W / img.width)), Image.LANCZOS)
    img.convert("RGB").save(OUT + name + ".jpg", quality=72, optimize=True)
    print(name, img.size, os.path.getsize(OUT + name + ".jpg"))


def label(img, text):
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, 8 + 7 * len(text), 16], fill=(0, 0, 0))
    d.text((4, 2), text, fill=(255, 255, 255))
    return img


def side(a, b, gap=6):
    h = min(a.height, b.height)
    a = a.resize((round(a.width * h / a.height), h)); b = b.resize((round(b.width * h / b.height), h))
    c = Image.new("RGB", (a.width + gap + b.width, h), (0, 0, 0))
    c.paste(a, (0, 0)); c.paste(b, (a.width + gap, 0))
    return c


def stack(a, b, gap=6):
    w = min(a.width, b.width)
    a = a.resize((w, round(a.height * w / a.width))); b = b.resize((w, round(b.height * w / b.width)))
    c = Image.new("RGB", (w, a.height + gap + b.height), (0, 0, 0))
    c.paste(a, (0, 0)); c.paste(b, (0, a.height + gap))
    return c


# preview reason + partly red cost, current build (panelcost c02): replaces p22 (old floating panel, X off the plate)
pc = "verify/panelcost/owner_shots/"
save(side(Image.open(pc + "c02_road_shortbank_preview.jpg"), Image.open(pc + "c02_road_shortbank_built.jpg")), "r01_reason_partcost")

# wide tunnel portal: the game's portals side by side vs 2.2.0, view 0 and 1, avenue and boulevard (tunstrip offline sheets)
ts = "verify/tunstrip/owner_shots/"
rows = []
for f in ("01_offline_avenue_zoom4.jpg", "03_offline_boulevard_zoom4.jpg"):
    im = Image.open(ts + f)
    cw = im.width // 3                                      # columns: stock | 2.1.0 | 2.2.0
    top = im.crop((0, 0, im.width, im.height // 2))
    cells = [top.crop((0, 20, cw, top.height)), top.crop((2 * cw, 20, 3 * cw, top.height))]
    bg = cells[0].getpixel((cw - 5, 5))
    boxes = [ImageChops.difference(c.convert("RGB"), Image.new("RGB", c.size, bg)).convert("L").point(lambda v: 255 if v > 24 else 0).getbbox() for c in cells]
    y0, y1 = min(b[1] for b in boxes) - 24, max(b[3] for b in boxes) + 8
    x0, x1 = min(b[0] for b in boxes) - 8, max(b[2] for b in boxes) + 8
    rows.append(side(label(cells[0].crop((x0, y0, x1, y1)), "the game's portals"),
                     label(cells[1].crop((x0, y0, x1, y1)), "2026-12-11 wide portal")))
save(stack(rows[0], rows[1]), "r02_tunnel_stock_vs_wide")
save(Image.open(ts + "05_game_avenue_zoom4_east_end.jpg"), "r03_tunnel_game")

# boulevard deck on the long suspension bridge: 12-10 (bvdeck BEFORE, view 0) vs now (decknotree, same bridge, same zoom)
bv = Image.open("verify/bvdeck/owner_shots/02_owner04_boulevard_deck_lanes_BEFORE.jpg")
before = bv.crop((0, 0, bv.width // 2 - 2, bv.height // 2 - 2))
dn = Image.open("verify/decknotree/owner_shots/ingame_long_boulevard_deck_zoom4_before_left_after_right.jpg")
after = dn.crop((dn.width // 2 + 4, 0, dn.width, dn.height))
save(side(label(before, "2026-12-10"), label(after, "2026-12-11")), "r04_boulevard_deck")

# crossings under the material looks and the game's long one-piece bridge (matunder)
mu = "verify/matunder/owner_shots/"
save(Image.open(mu + "05_road_avenue_boulevard_under_onepiece_susp_concrete.jpg"), "r05_under_susp_concrete")
save(Image.open(mu + "11_issue_b_road_rail_avenue_boulevard_under_onepiece_stock_long.jpg"), "r06_under_stock_long")
