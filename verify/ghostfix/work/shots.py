"""shots.py <out owner_shots dir>: before/after JPEG pairs (~1400 px wide) from the lab frame dumps (game art: local only)."""
import os, sys
from PIL import Image, ImageDraw
H = os.path.dirname(os.path.abspath(__file__)); O = sys.argv[1]; os.makedirs(O, exist_ok=True)
def crop(p, box): return Image.open(os.path.join(H, p)).convert("RGB").crop(box)
def pair(name, a, b, box, la, lb):
    A, B = crop(a, box), crop(b, box)
    w, h = A.size; im = Image.new("RGB", (w * 2 + 8, h + 22), "white")
    im.paste(A, (0, 22)); im.paste(B, (w + 8, 22))
    d = ImageDraw.Draw(im); d.text((4, 4), la, fill="black"); d.text((w + 12, 4), lb, fill="black")
    s = 1400 / im.size[0]; im = im.resize((1400, int(im.size[1] * s)), Image.LANCZOS)
    im.save(os.path.join(O, name + ".jpg"), quality=88)
def one(name, a, box, lab):
    A = crop(a, box); w, h = A.size; im = Image.new("RGB", (w, h + 22), "white"); im.paste(A, (0, 22))
    ImageDraw.Draw(im).text((4, 4), lab, fill="black")
    s = 1400 / w; im = im.resize((1400, int(im.size[1] * s)), Image.LANCZOS); im.save(os.path.join(O, name + ".jpg"), quality=88)
pair("01_bus_noroad_before_after", "before/before_bus_noroad.png", "fd/after_bus_noroad.png", (150, 50, 650, 425),
     "BEFORE: bus stop, no road next to it, stock accepts (tool flags 0) -> red footprint (placehints dead-station red)",
     "AFTER: same cell, tool colour")
one("02_bus_on_road_after", "fd/after_bus_onroad.png", (250, 200, 750, 575), "AFTER: bus stop over a road: the stock refuses (+0x38 = 1), still red")
one("03_train_no_rail_after", "fd/after_train_norail.png", (150, 50, 650, 425), "AFTER: train station with no rail (was red before), stock accepts: tool colour")
pair("04_stylekey_look2_look3", "fd/key_1_look2.png", "fd/key_2_look3.png", (150, 50, 650, 425),
     "police: key left of 1 (scan 0x29) once -> look 2 of 3", "pressed again -> look 3 of 3")
one("05_stylekey_label", "fd/key_label.png", (250, 100, 650, 400), "label: 'Aspecto 3 de 3: Asiatico (<key>)', the key as this layout prints it (es: ordinal sign)")
one("06_q_is_residential_again", "fd/key_3_q_zone.png", (150, 50, 650, 425), "Q with the police tool armed: the game's zoning tool, zone type 1 (light residential)")
print(sorted(os.listdir(O)))
