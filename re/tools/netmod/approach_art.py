#!/usr/bin/env python3
r"""approach_art.py - the avenue / boulevard look on the land cells next to parallel road bridges (stream bridgelanes,
round 2026-12-06 part 5). Package avenue_bridge 0.4.0 (0.4.1, stream bridgeends2: median lines at 0.2 / 0.8); sc3netmod's ABT block (sc3netmod_abt.c) writes the twins.

Owner 2026-12-08: the white lane lines of an avenue / boulevard do not carry onto the bridge. Besides the deck art
(bridge_onepiece 0.3.0, spbridge_art.lane_paint), the land cells AVB / BVB leave stock between the converted road and
the ramps draw a plain road: yellow centre line, a sidewalk on both sides (measured in game, RESULTS.md). This tool
paints, from the game's own frames, with spbridge_art's ramp cut and lane markings:

  33600 + 3 i + (mask - 1), i = 31, 32, 11201, 11202 (slope bases, ROAD), mask 1 / 2 / 3 = local side A / B / both open:
      the boulevard's slope columns (ABT writes mask 3 on the middle row, the side facing the middle row on the outer
      rows). Open side: sidewalk and curb become lane asphalt (spbridge_art.ramp_open_frames), the centre line the land
      dashes (mask 1 / 2, inner solid line kept / repainted) or the two-line median (mask 3, no edge lines).
      Look-only twins: the stock base and its stock lanes (trblkatt copy_base), saved as the base.
  21747 (avenue_bridge's BVB middle transition, base 29): its art becomes 29 with both sides open, mask 3 (it drew the
      plain road with sidewalks before).
The avenue's own slope cells take avenue_lanes' existing look twins (21728..21731), nothing to build here.

    py -3.12 approach_art.py build <avenue_bridge package dir>     # art/<id>/ + manifest variants / lines / version
Game art: art/ is built from the game's frames, never committed or shipped (.gitignore).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import netart  # noqa: E402
import spbridge_art as S  # noqa: E402

ID0 = 33600                         # grant 33600..33799 (orchestrator 2026-12-08, stream bridgelanes); slots never move
BASES = [(31, "z"), (32, "x"), (11201, "z"), (11202, "x")]   # slot-0 road axis (x = along u), measured: yellow line
MID = (21747, 29, "x")
VERSION = "0.5.0"
# stream bvdeck (round 2026-12-11): the sloped middle of a boulevard whose bridge carries the one-way forms (BV's OWB
# mode, sc3netmod_bv.c `bvbw`). Art: BVS's own sloped middle (boulevard_slopes 27108..27111: grass median and trees on
# the slope, a copy in art/<that id>), lanes: owlanes.slope_mid_spec (the third lanes kept at 14 / 241 up to the ramp).
OW_MID = [(33612, 31, 27108), (33613, 32, 27109), (33614, 11201, 27110), (33615, 11202, 27111)]
OW_NAME = {"*": "Boulevard approach to a one-way bridge deck", "ENGLISH": "Acceso de bulevar a un puente de sentido único"}
NAME = {"*": "Boulevard approach to a bridge", "ENGLISH": "Acceso de bulevar a un puente"}


def twin_id(i, mask):
    return ID0 + 3 * i + (mask - 1)


def frames(pid, axis, mask, zooms=range(5)):
    """-> {(z, r): img} layer 0 of `pid` with the sides of `mask` open and the markings painted."""
    f0 = {k: v for k, v in netart.stock_frames(pid, 0).items() if k[0] in zooms}
    sides = [s for s, b in (("A", 1), ("B", 2)) if mask & b]
    S._INSET[0] = 0.08
    out = {}
    for (z, r) in sorted(f0):
        i0, _ = S.ramp_open_frames(pid, axis, sides, f0, {}, z, r)
        out[(z, r)] = S.lane_paint(i0, f0[(z, r)][1], pid, axis, z, r, mask)
    return out


def save(d, fr):
    os.makedirs(d, exist_ok=True)
    for (z, r), img in fr.items():
        img.save(os.path.join(d, netart.frame_name(z, r)))


def build(pack):
    mp = os.path.join(pack, "manifest.json")
    man = json.load(open(mp, encoding="utf-8"))
    variants = [v for v in man["variants"] if not (ID0 <= v["id"] < ID0 + 200)]
    lines = [ln for ln in man.get("avenue_lines", []) if not ln.startswith("avla ")]
    for i, (base, axis) in enumerate(BASES):
        for mask in (1, 2, 3):
            vid = twin_id(i, mask)
            save(os.path.join(pack, "art", str(vid)), frames(base, axis, mask))
            variants.append({"id": vid, "base": base, "network": "ROAD", "name": NAME, "trblkatt": "copy_base",
                             "art": {"from": base, "png_dir": "art/%d" % vid, "first_pass": False}})
            lines.append("avla %d %d %d" % (vid, base, mask))
            print("%d: %d (%s) open %s" % (vid, base, axis, "A B AB".split()[mask - 1]), flush=True)
    vid, base, axis = MID
    save(os.path.join(pack, "art", str(vid)), frames(base, axis, 3))
    for v in variants:
        if v["id"] == vid:
            v["art"] = {"from": base, "png_dir": "art/%d" % vid}
    print("%d: %d (%s) open AB (BVB middle transition)" % (vid, base, axis), flush=True)
    import owlanes
    variants = [v for v in variants if not any(v["id"] == t for t, _, _ in OW_MID)]
    bsl = [ln for ln in man.get("boulevard_slope_lines", []) if not ln.startswith("bvbw ")]
    lanes = [e for e in man.get("lanes", []) if not any(e["piece"] == t for t, _, _ in OW_MID)]
    for vid, base, src in OW_MID:
        sd, dd = os.path.join(pack, "art", str(src)), os.path.join(pack, "art", str(vid))
        os.makedirs(dd, exist_ok=True)
        for fn in os.listdir(sd):
            with open(os.path.join(sd, fn), "rb") as a, open(os.path.join(dd, fn), "wb") as b:
                b.write(a.read())
        variants.append({"id": vid, "base": base, "network": "ROAD", "name": OW_NAME, "trblkatt": "copy_base",
                         "art": {"from": base, "png_dir": "art/%d" % vid, "first_pass": False}})
        sp = owlanes.slope_mid_spec(base, vid)
        fn = "bvbw_%d.lanes.json" % vid
        with open(os.path.join(pack, fn), "w", encoding="utf-8", newline="\n") as fh:
            fh.write(json.dumps(sp, indent=1) + "\n")
        lanes.append({"piece": vid, "spec": fn})
        bsl.append("bvbw %d %d" % (vid, base))
        print("%d: one-way deck boulevard middle on slope %d (art of %d)" % (vid, base, src), flush=True)
    man["lanes"] = lanes
    man["boulevard_slope_lines"] = bsl
    man["variants"] = variants
    man["avenue_lines"] = lines
    man["version"] = VERSION
    if "bridgelanes" not in man["author"]:
        man["author"] += "; stream bridgelanes (round 2026-12-06 part 5)"
    note = (" 0.4.0 (stream bridgelanes): the land cells next to the bridges draw the avenue / boulevard: ABT "
            "(sc3netmod_abt.c, SC3NETMOD_ABT=0 off) writes avenue_lanes' slope look twins on an avenue's stock slope "
            "rows and this package's twins 33600..33611 (slopes 31 / 32 / 11201 / 11202, side A / B / both open) on a "
            "boulevard's slope columns; stock lanes, saved as the base. 21747 draws a boulevard middle (no sidewalks, "
            "two-line median). Art built by `py -3.12 approach_art.py build <this folder>` (not shipped).")
    if "bridgelanes" not in man["description"]:
        man["description"] += note
    note2 = (" 0.4.1 (stream bridgeends2): the boulevard middle-row twins (33602 / 33605 / 33608 / 33611, 21747) draw "
             "the median lines where the land boulevard has them (0.2 / 0.8 of the row, spbridge_art.MEDIAN_D).")
    if "bridgeends2" not in man["description"]:
        man["description"] += note2
    if "bridgeends2" not in man["author"]:
        man["author"] += "; stream bridgeends2 (round 2026-12-10)"
    note3 = (" 0.5.0 (stream bvdeck, round 2026-12-11): 33612..33615, the boulevard middle on a slope before a bridge "
             "with the one-way forms (bridge_onepiece 0.5.0): the boulevard's own sloped median with its trees, the "
             "third lanes kept at 14 / 241 to the ramp; written by BV (`bvbw`) only in that mode.")
    if "bvdeck" not in man["description"]:
        man["description"] += note3
    if "bvdeck" not in man["author"]:
        man["author"] += "; stream bvdeck (round 2026-12-11)"
    with open(mp, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(json.dumps(man, indent=1, ensure_ascii=False) + "\n")
    print("%d variants, %d avenue lines -> %s" % (len(variants), len(lines), pack))


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] != "build":
        print(__doc__)
        sys.exit(2)
    if "--game" in sys.argv:
        netart.set_game(os.path.abspath(sys.argv[sys.argv.index("--game") + 1]))
    build(os.path.abspath(sys.argv[2]))
