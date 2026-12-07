#!/usr/bin/env python3
r"""make_models.py - the worked example style "Brick Lane" (stylesets, round 2026-12-06): nine zoned buildings written
from code (no game art, nothing traced or copied), for bldimport, grouped into one added style by stylepack.py.

    py -3.12 re/tools/styles/examples/brick_lane/make_models.py <out folder>

Writes OBJ + MTL (metres, Y up, front = +Z, the bldimport axes) and models.json (sc3models 1) with "style": "Brick Lane"
on every entry. Residential and commercial only, on purpose: the style has no industrial building, so a city that
ticks only this style shows the "a family is never emptied" fallback in its industrial zones (verify/stylesets).

  residential  3100 1x1 brick_cottage_a, brick_cottage_b   3300 1x1 brick_terrace   3500 1x1 brick_villa
               3700 2x2 brick_rows                         3900 2x2 brick_flats
  commercial   5100 1x1 corner_shop   5500 1x1 brick_bakery   5700 2x2 market_hall
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "bldimport"))
from make_testmodels import Obj, gable_roof, tree  # noqa: E402

BRICK = (0.62, 0.27, 0.19)
BRICK2 = (0.55, 0.30, 0.22)
SLATE = (0.26, 0.28, 0.33)
TILE = (0.58, 0.22, 0.14)
TRIM = (0.92, 0.90, 0.84)
GLASS = (0.20, 0.28, 0.40)
DOOR = (0.20, 0.30, 0.22)
PAVE = (0.64, 0.62, 0.58)


def windows(o, x0, x1, z0, z1, rows, per_side, h0=1.3, h=1.2, w=1.0, step=3.0):
    """white-framed windows on the four walls of a box [x0, x1] x [z0, z1], `rows` storeys `step` m apart"""
    for r in range(rows):
        y = h0 + r * step
        for k in range(per_side):
            fx = x0 + (x1 - x0) * (k + 0.5) / per_side - w / 2
            fz = z0 + (z1 - z0) * (k + 0.5) / per_side - w / 2
            o.mat("trim", TRIM)
            o.box(fx - 0.12, y - 0.12, z1, fx + w + 0.12, y + h + 0.12, z1 + 0.05, mats={"ny": None, "nz": None})
            o.box(fx - 0.12, y - 0.12, z0 - 0.05, fx + w + 0.12, y + h + 0.12, z0, mats={"ny": None, "pz": None})
            o.box(x1, y - 0.12, fz - 0.12, x1 + 0.05, y + h + 0.12, fz + w + 0.12, mats={"ny": None, "nx": None})
            o.box(x0 - 0.05, y - 0.12, fz - 0.12, x0, y + h + 0.12, fz + w + 0.12, mats={"ny": None, "px": None})
            o.mat("glass", GLASS)
            o.box(fx, y, z1 + 0.05, fx + w, y + h, z1 + 0.08, mats={"ny": None, "nz": None})
            o.box(fx, y, z0 - 0.08, fx + w, y + h, z0 - 0.05, mats={"ny": None, "pz": None})
            o.box(x1 + 0.05, y, fz, x1 + 0.08, y + h, fz + w, mats={"ny": None, "nx": None})
            o.box(x0 - 0.08, y, fz, x0 - 0.05, y + h, fz + w, mats={"ny": None, "px": None})


def door(o, x, z1, w=1.2, h=2.3):
    o.mat("door", DOOR)
    o.box(x - w / 2, 0, z1, x + w / 2, h, z1 + 0.1, mats={"ny": None, "nz": None})
    o.mat("pave", PAVE)
    o.box(x - 0.8, 0, z1 + 0.1, x + 0.8, 0.05, z1 + 3.2, mats={"ny": None})


def chimney(o, x, z, y0, y1):
    o.mat("brick2", BRICK2)
    o.box(x - 0.5, y0, z - 0.5, x + 0.5, y1, z + 0.5, mats={"ny": None})


def cottage(folder, name, roof):
    o = Obj(name)
    o.mat("brick", BRICK)
    o.box(-4.5, 0, -3.5, 4.5, 4.4, 3.5, mats={"py": None, "ny": None})
    windows(o, -4.5, 4.5, -3.5, 3.5, 1, 2)
    door(o, 0.0, 3.5)
    o.mat("roof", roof)
    o.mats.setdefault("gable", {"kd": BRICK, "tex": None})
    gable_roof(o, -4.5, 4.5, -3.5, 3.5, 4.4, 7.4, 0.45, "roof", "gable")
    chimney(o, 3.0, -1.5, 5.0, 8.4)
    tree(o, -6.5, 5.5, 6.0, 2.0)
    o.write(folder)


def terrace(folder):
    o = Obj("brick_terrace")
    o.mat("brick", BRICK2)
    o.box(-5.5, 0, -3.0, 5.5, 6.6, 3.0, mats={"py": None, "ny": None})
    windows(o, -5.5, 5.5, -3.0, 3.0, 2, 3)
    door(o, -2.8, 3.0)
    door(o, 2.8, 3.0)
    o.mat("roof", SLATE)
    o.mats.setdefault("gable", {"kd": BRICK2, "tex": None})
    gable_roof(o, -5.5, 5.5, -3.0, 3.0, 6.6, 9.2, 0.35, "roof", "gable")
    chimney(o, -3.5, 0.0, 7.5, 10.4)
    chimney(o, 3.5, 0.0, 7.5, 10.4)
    o.write(folder)


def villa(folder):
    o = Obj("brick_villa")
    o.mat("brick", BRICK)
    o.box(-5.0, 0, -4.0, 5.0, 6.8, 4.0, mats={"py": None, "ny": None})
    windows(o, -5.0, 5.0, -4.0, 4.0, 2, 2)
    door(o, 0.0, 4.0, w=1.6)
    o.mat("trim", TRIM)
    o.box(-1.6, 2.6, 4.0, 1.6, 2.9, 5.4, mats={"ny": None})            # porch roof
    o.mat("roof", TILE)
    o.mats.setdefault("gable", {"kd": BRICK, "tex": None})
    gable_roof(o, -5.0, 5.0, -4.0, 4.0, 6.8, 10.2, 0.5, "roof", "gable")
    chimney(o, -3.2, -2.0, 7.6, 11.4)
    tree(o, 5.6, 5.4, 7.0, 1.6)
    tree(o, -5.6, -5.4, 6.5, 1.6)
    o.write(folder)


def rows(folder):
    o = Obj("brick_rows")
    for i, x in enumerate((-11.1, -3.7, 3.7, 11.1)):
        o.mat("brick" if i % 2 == 0 else "brick2", BRICK if i % 2 == 0 else BRICK2)
        o.box(x - 3.7, 0, -6.0, x + 3.7, 6.6, 6.0, mats={"py": None, "ny": None})
        windows(o, x - 3.7, x + 3.7, -6.0, 6.0, 2, 2)
        door(o, x, 6.0)
        o.mat("roof", SLATE)
        o.mats.setdefault("gable", {"kd": BRICK, "tex": None})
        gable_roof(o, x - 3.7, x + 3.7, -6.0, 6.0, 6.6, 9.8, 0.2, "roof", "gable")
        chimney(o, x + 2.0, -2.5, 7.5, 11.0)
    o.write(folder)


def flats(folder):
    o = Obj("brick_flats")
    o.mat("brick", BRICK)
    o.box(-13.0, 0, -9.0, 13.0, 9.6, 9.0, mats={"ny": None})
    windows(o, -13.0, 13.0, -9.0, 9.0, 3, 6)
    door(o, 0.0, 9.0, w=2.2, h=2.6)
    o.mat("trim", TRIM)
    o.box(-13.4, 9.6, -9.4, 13.4, 10.3, 9.4, mats={"ny": None})         # cornice
    o.mat("roof", SLATE)
    o.box(-5.0, 10.3, -3.0, 5.0, 12.4, 3.0, mats={"ny": None})          # roof house
    o.write(folder)


def shop(folder, name, awning, roof):
    o = Obj(name)
    o.mat("brick", BRICK2)
    o.box(-5.5, 0, -4.5, 5.5, 6.4, 4.5, mats={"py": None, "ny": None})
    o.mat("glass", GLASS)
    o.box(-4.6, 0.6, 4.5, 4.6, 2.8, 4.6, mats={"ny": None, "nz": None})   # shop window
    windows(o, -5.5, 5.5, -4.5, 4.5, 1, 2, h0=4.0)
    o.mat("awning", awning)
    o.quad([(-5.0, 3.2, 4.6), (5.0, 3.2, 4.6), (5.0, 3.9, 3.9), (-5.0, 3.9, 3.9)])
    o.quad([(5.0, 3.2, 5.9), (-5.0, 3.2, 5.9), (-5.0, 3.9, 4.6), (5.0, 3.9, 4.6)])
    o.quad([(-5.0, 2.9, 5.9), (5.0, 2.9, 5.9), (5.0, 3.2, 5.9), (-5.0, 3.2, 5.9)])
    o.mat("roof", roof)
    o.box(-5.8, 6.4, -4.8, 5.8, 7.0, 4.8, mats={"ny": None})
    o.mat("pave", PAVE)
    o.box(-6.0, 0, 4.6, 6.0, 0.05, 7.5, mats={"ny": None})
    o.write(folder)


def market_hall(folder):
    o = Obj("market_hall")
    o.mat("brick", BRICK)
    o.box(-12.0, 0, -9.0, 12.0, 7.5, 9.0, mats={"py": None, "ny": None})
    o.mat("glass", GLASS)
    for x in (-8.0, -2.0, 4.0):
        o.box(x, 0.6, 9.0, x + 4.0, 5.2, 9.1, mats={"ny": None, "nz": None})
    windows(o, -12.0, 12.0, -9.0, 9.0, 1, 4, h0=2.0, h=3.0, w=1.6)
    o.mat("roof", SLATE)
    o.mats.setdefault("gable", {"kd": BRICK, "tex": None})
    gable_roof(o, -12.0, 12.0, -9.0, 9.0, 7.5, 13.0, 0.6, "roof", "gable")
    o.mat("trim", TRIM)
    o.box(-1.2, 12.0, -1.2, 1.2, 15.0, 1.2, mats={"ny": None})          # clock lantern
    o.mat("pave", PAVE)
    o.box(-12.0, 0, 9.1, 12.0, 0.05, 13.0, mats={"ny": None})
    o.write(folder)


MODELS = [
    ("brick_cottage_a.obj", "Brick cottage", 3100, [1, 1], 7.5),
    ("brick_cottage_b.obj", "Brick cottage, tiled roof", 3100, [1, 1], 7.5),
    ("brick_terrace.obj", "Brick terrace", 3300, [1, 1], 10.4),
    ("brick_villa.obj", "Brick villa", 3500, [1, 1], 11.4),
    ("brick_rows.obj", "Brick row houses", 3700, [2, 2], 11.0),
    ("brick_flats.obj", "Brick flats", 3900, [2, 2], 12.4),
    ("corner_shop.obj", "Brick corner shop", 5100, [1, 1], 7.0),
    ("brick_bakery.obj", "Brick bakery", 5500, [1, 1], 7.0),
    ("market_hall.obj", "Brick market hall", 5700, [2, 2], 15.0),
]

# task bricklane 2026-12-07: each building's name in the game's languages (bldimport models.json "names"; "en" = the
# name above). bldimport writes each into that language's Res\Text\<folder>\SC3StringsNetpack.IXF and the Spanish one
# into the ENGLISH folder's twin (sc3netmod LANGTWIN), which is where the game reads a building's name.
NAMES = {
    "brick_cottage_a.obj": {"es": "Casita de ladrillo", "de": "Backsteinhäuschen", "fr": "Maisonnette en brique",
                            "it": "Villino in mattoni", "nl": "Bakstenen huisje", "sv": "Tegelstuga"},
    "brick_cottage_b.obj": {"es": "Casita de ladrillo con tejas", "de": "Backsteinhäuschen mit Ziegeldach",
                            "fr": "Maisonnette en brique, toit de tuiles", "it": "Villino in mattoni con tegole",
                            "nl": "Bakstenen huisje met pannendak", "sv": "Tegelstuga med tegeltak"},
    "brick_terrace.obj": {"es": "Casa adosada de ladrillo", "de": "Backstein-Reihenhaus", "fr": "Maison mitoyenne en brique",
                          "it": "Casa a schiera in mattoni", "nl": "Bakstenen rijtjeshuis", "sv": "Radhus i tegel"},
    "brick_villa.obj": {"es": "Villa de ladrillo", "de": "Backsteinvilla", "fr": "Villa en brique",
                        "it": "Villa in mattoni", "nl": "Bakstenen villa", "sv": "Tegelvilla"},
    "brick_rows.obj": {"es": "Hilera de casas de ladrillo", "de": "Backstein-Häuserzeile", "fr": "Rangée de maisons en brique",
                       "it": "Fila di case in mattoni", "nl": "Rij bakstenen huizen", "sv": "Radhuslänga i tegel"},
    "brick_flats.obj": {"es": "Pisos de ladrillo", "de": "Backstein-Wohnblock", "fr": "Immeuble en brique",
                        "it": "Palazzina in mattoni", "nl": "Bakstenen flat", "sv": "Hyreshus i tegel"},
    "corner_shop.obj": {"es": "Tienda de esquina de ladrillo", "de": "Backstein-Eckladen", "fr": "Commerce d'angle en brique",
                        "it": "Negozio d'angolo in mattoni", "nl": "Bakstenen hoekwinkel", "sv": "Hörnbutik i tegel"},
    "brick_bakery.obj": {"es": "Panadería de ladrillo", "de": "Backstein-Bäckerei", "fr": "Boulangerie en brique",
                         "it": "Panetteria in mattoni", "nl": "Bakstenen bakkerij", "sv": "Bageri i tegel"},
    "market_hall.obj": {"es": "Mercado de ladrillo", "de": "Backstein-Markthalle", "fr": "Marché couvert en brique",
                        "it": "Mercato coperto in mattoni", "nl": "Bakstenen markthal", "sv": "Saluhall i tegel"},
}


def main(out):
    os.makedirs(out, exist_ok=True)
    cottage(out, "brick_cottage_a", SLATE)
    cottage(out, "brick_cottage_b", TILE)
    terrace(out)
    villa(out)
    rows(out)
    flats(out)
    shop(out, "corner_shop", (0.16, 0.44, 0.24), SLATE)
    shop(out, "brick_bakery", (0.70, 0.18, 0.16), TILE)
    market_hall(out)
    models = [{"file": f, "name": n, "names": dict(NAMES[f], en=n), "kind": "growable", "class": c, "lot": lot,
               "weight": 2, "height_m": h, "scale": 1.0, "rotate_deg": 0, "style": "Brick Lane", "enabled": True,
               "notes": "stylesets worked example, written from code", "author": "sc3kre"}
              for f, n, c, lot, h in MODELS]
    with open(os.path.join(out, "models.json"), "w", newline="\n") as fh:
        json.dump({"sc3models": 1, "generator": "re/tools/styles/examples/brick_lane/make_models.py", "models": models}, fh, indent=1)
    print("wrote %d models to %s" % (len(models), out))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "models"))
