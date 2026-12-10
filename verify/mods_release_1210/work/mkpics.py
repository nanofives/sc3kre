"""rel1210: the post's pictures from the streams' owner_shots, about 1000 px wide, JPEG quality 80.
Usage: py -3.12 mkpics.py  (run from the repo root). Writes verify/mods_release_1210/work/post_pics/NN.jpg"""
import os
from PIL import Image, ImageDraw

V = "verify"
OUT = os.path.join(V, "mods_release_1210", "work", "post_pics")
W = 1000


def save(im, name):
    im = im.convert("RGB")
    if im.width > W:
        im = im.resize((W, round(im.height * W / im.width)), Image.LANCZOS)
    p = os.path.join(OUT, name + ".jpg")
    im.save(p, quality=80, optimize=True)
    print(name, im.size, os.path.getsize(p))


def quad(path, q=0):
    """one quadrant of a 2 x 2 four-view sheet (q 0 = top left)"""
    im = Image.open(path)
    w, h = im.width // 2, im.height // 2
    x, y = (q % 2) * w, (q // 2) * h
    return im.crop((x, y, x + w, y + h))


def pair(a, b, la, lb):
    """two pictures side by side with a short label on each"""
    h = max(a.height, b.height)
    im = Image.new("RGB", (a.width + b.width + 8, h), (30, 30, 30))
    im.paste(a, (0, 0)); im.paste(b, (a.width + 8, 0))
    d = ImageDraw.Draw(im)
    for x, t in ((0, la), (a.width + 8, lb)):
        d.rectangle((x, 0, x + 8 + 7 * len(t), 18), fill=(0, 0, 0)); d.text((x + 4, 3), t, fill=(255, 255, 0))
    return im


os.makedirs(OUT, exist_ok=True)
S = lambda s, f: os.path.join(V, s, "owner_shots", f)
save(Image.open(S("diagpanel", "01_boulevard_short_diagonal_before_after.jpg")), "01_diag_before_after")
save(Image.open(S("diagpanel", "07_snap_preview_and_built_3plus17.jpg")), "02_diag_snap")
save(Image.open(S("avjunc", "item3_X_before_after.jpg")), "03_avx_diag_box")
save(Image.open(S("avjunc", "item4_before_after.jpg")), "04_road_nearby")
save(pair(quad(S("bridgeends2", "01_owner05_07_both_bridges_z3_BEFORE.jpg")),
          quad(S("bridgeends2", "01_owner05_07_both_bridges_z3_AFTER.jpg")), "2026-12-09", "2026-12-10"), "05_bridge_ends")
save(Image.open(S("bridgeends2", "03_deck_median_offline_before_after.jpg")), "06_deck_median")
save(Image.open(S("undotrace", "00_bridge_ends_zoomed.jpg")), "07_undo_trace")
save(Image.open(S("avtunnel2", "06_closeup_avenue_and_boulevard.jpg")), "08_tunnel_closeup")
im = Image.open(S("avtunnel2", "07_offline_5_zooms_stock_vs_wide.jpg"))
save(im.crop((0, 0, 1120, 195)), "09_tunnel_stock_vs_wide")
save(Image.open(S("underbridge3", "02_item9_after_rail_under_rail_deck_x.jpg")), "10_rail_under_rail")
save(Image.open(S("underbridge3", "04_item10_road_under_stock_arch.jpg")), "11_road_under_arch")
save(Image.open(S("underbridge3", "07_item11_statues_column_before_after.jpg")), "12_columns")
save(pair(quad(S("avunder", "00_BEFORE_avenue_under_stock_arch_switch_off.jpg")),
          quad(S("avunder", "07_avenue_under_stock_arch.jpg")), "2026-12-09", "2026-12-10"), "13_avenue_under_arch")
save(Image.open(S("avunder", "08_boulevard_under_stock_arch_z.jpg")), "14_boulevard_under_arch")
