#!/usr/bin/env python3
r"""neighbor_layer.py - read/write the neighbor-deals section of a saved city (2026-10-09).

Section {type 0xc2910e7d, group 0x82937b60, inst 0}, no DEADBEEF frame. Owner: SIMMISC neighbor-deals manager
(citySim+0xf4); save SIMMISC 0x10015378, load 0x10014ae3 (worker read 2026-10-09, parser consumed all 849 bytes
of Europolis). Strings are u32 length + bytes.

  4 x neighbor (index = map side: 0 x=0, 1 y=0, 2 x=w-1, 3 y=h-1, SIMMISC FUN_10016f13):
      str name; str mayor; u32 population; u32 (4000000); u8 land_neighbor;
      u32 road, rail, power, water, highway, subway   (connection counts per side, loaded as stored)
      6 x u8
  u32 nActive; deal x nActive;  u32 nPending; deal x nPending
  deal = str city; str description; i32 amount, cost; u8 neighbor; u8 type (0/1 power, 2/3 water, 4/5 garbage);
         i32 length, termination_cost, minimum_cost, rate; u32 start_year
  6 x { u32 n; n x u32 cell }  in the order rail, road, water, power, highway, subway; cell = x << 16 | y

Deals are checked against the connection counts and edge cells (validator SIMMISC 0x10018cd5): a deal whose side
has no connection of its kind is cancelled with a penalty.

In memory (mpa1 2026-12-02), neighbour record i is at mgr + i*0x54 + 0x50, mgr = the SIMMISC neighbour-deals
manager (citySim+0xf4): name cRZString +0x50 (passed to the deal's city-name setter, make_offer 0x100170e6 and
compute_offer 0x1001761c, `side*0x54 + 0x50`), mayor +0x64, population u32 +0x78, the second u32 +0x7c (init
writes 4000000, 0x10016678), land_neighbor u8 +0x80, then the 6 counts and 6 u8. Population readers: the getter
FUN_100169bf (side < 4 -> +0x78, else 0) and the odd deal types (1/3/5, city sells to the neighbour) in
compute_offer 0x1001761c lines 186/212/233 and make_offer 0x100170e6 lines 185/224/246:
quantity = max(1, pop * PercentPopForSell (DAT_10049740) / 100000) * <kind>UnitsPer1K. Even types use the city's
own population (`citySim+0x20` vt+0x78) times PercentPopForBuy (DAT_10049744).

set_neighbor(section_bytes, side, name=, mayor=, population=) rewrites the head (strings change length, so it
re-emits the 4 records) and keeps deals and edge lists verbatim. Strings are cp1252, no terminator.
"""
import struct

GROUP, TYPE = 0x82937b60, 0xc2910e7d
EDGE_ORDER = ("rail", "road", "water", "power", "highway", "subway")
COUNT_ORDER = ("road", "rail", "power", "water", "highway", "subway")


class _R:
    def __init__(self, b):
        self.b, self.p = b, 0

    def u8(self):
        v = self.b[self.p]; self.p += 1; return v

    def u32(self):
        v = struct.unpack_from("<I", self.b, self.p)[0]; self.p += 4; return v

    def st(self):
        n = self.u32(); v = bytes(self.b[self.p:self.p + n]); self.p += n; return v


def parse(b):
    """-> dict with neighbors (each with 'counts_at' byte offset), raw deal bytes, edge cell lists."""
    r = _R(b)
    out = {"neighbors": []}
    for _ in range(4):
        n = {"at": r.p, "name": r.st(), "mayor": r.st()}
        n["population"], n["pop_cap"] = r.u32(), r.u32()
        n["land"] = r.u8()
        n["counts_at"] = r.p
        n["counts"] = dict(zip(COUNT_ORDER, (r.u32() for _ in range(6))))
        r.p += 6
        n["end"] = r.p
        out["neighbors"].append(n)
    deals_from = r.p
    out["deals"] = []
    for key in ("active", "pending"):
        for _ in range(r.u32()):
            d = {"list": key, "city": r.st(), "desc": r.st()}
            d["amount"], d["cost"] = struct.unpack_from("<ii", b, r.p); r.p += 8
            d["neighbor"], d["type"] = r.u8(), r.u8()
            d["length"], d["termination_cost"], d["minimum_cost"], d["rate"] = struct.unpack_from("<4i", b, r.p); r.p += 16
            d["start_year"] = r.u32()
            out["deals"].append(d)
    out["head"] = bytes(b[:r.p])               # neighbors + deals, verbatim
    out["deals_from"] = deals_from
    out["edges"] = {}
    for name in EDGE_ORDER:
        out["edges"][name] = [((v >> 16), v & 0xffff) for v in (r.u32() for _ in range(r.u32()))]
    if r.p != len(b):
        raise ValueError("neighbor section: parsed %d of %d bytes" % (r.p, len(b)))
    return out


def side_of(x, y, w, h):
    """Map side of an edge cell, as SIMMISC FUN_10016f13 numbers them (corner cells: first match)."""
    if x == 0:
        return 0
    if y == 0:
        return 1
    if x == w - 1:
        return 2
    if y == h - 1:
        return 3
    return None


def build(parsed, edges, w, h):
    """Section bytes with the given edge cell lists and per-side counts recounted from them."""
    head = bytearray(parsed["head"])
    for side, n in enumerate(parsed["neighbors"]):
        counts = {k: 0 for k in COUNT_ORDER}
        for kind, cells in edges.items():
            counts[kind] += sum(1 for (x, y) in cells if side_of(x, y, w, h) == side)
        struct.pack_into("<6I", head, n["counts_at"], *(counts[k] for k in COUNT_ORDER))
    out = bytes(head)
    for name in EDGE_ORDER:
        cells = edges.get(name, [])
        out += struct.pack("<I", len(cells)) + b"".join(struct.pack("<I", (x << 16) | y) for x, y in cells)
    return out


def _st(v):
    if isinstance(v, str):
        v = v.encode("cp1252")
    return struct.pack("<I", len(v)) + v


def set_neighbor(b, side, name=None, mayor=None, population=None):
    """Section bytes with neighbour `side` (0..3) renamed / re-mayored / re-populated. Everything else verbatim."""
    if not 0 <= side < 4:
        raise ValueError("side %d outside 0..3" % side)
    if population is not None and not 0 <= population <= 0xFFFFFFFF:
        raise ValueError("population %r is not a u32" % population)
    p = parse(b)
    n = p["neighbors"][side]
    rec = _st(n["name"] if name is None else name) + _st(n["mayor"] if mayor is None else mayor)
    rec += struct.pack("<I", n["population"] if population is None else population)
    after_pop = n["at"] + 8 + len(n["name"]) + len(n["mayor"]) + 4
    rec += bytes(b[after_pop:n["end"]])
    out = bytes(b[:n["at"]]) + rec + bytes(b[n["end"]:])
    parse(out)                                   # must still consume every byte
    return out


def summary(b):
    p = parse(b)
    return [(i, n["name"].decode("cp1252"), n["mayor"].decode("cp1252"), n["population"], n["pop_cap"], n["land"])
            for i, n in enumerate(p["neighbors"])]


def _main(argv):
    import argparse, os, sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import city_write
    ap = argparse.ArgumentParser(description="read / rewrite the 4 neighbour records of a .sc3")
    ap.add_argument("city")
    ap.add_argument("--set", action="append", default=[], metavar="SIDE:NAME:MAYOR:POP",
                    help="empty field = keep; e.g. 0:Ciudad Test 0:Perez:1000")
    ap.add_argument("-o", "--out")
    ap.add_argument("--selftest", action="store_true", help="round-trip every .sc3 under the given dir")
    a = ap.parse_args(argv)
    if a.selftest:
        import glob
        files = [a.city] if os.path.isfile(a.city) else sorted(
            glob.glob(os.path.join(a.city, "**", "*.sc3"), recursive=True) + glob.glob(os.path.join(a.city, "**", "*.SC3"), recursive=True))
        files = sorted(set(os.path.normcase(f) for f in files))
        ok = bad = none = 0
        for f in files:
            try:
                s = city_write.City.load(f).section(GROUP, 0, TYPE)
            except Exception as e:                       # noqa: BLE001
                print("SKIP %s: %s" % (f, e)); continue
            if s is None:
                none += 1; continue
            b = bytes(s.data)
            same = all(set_neighbor(b, i) == b for i in range(4))
            t = set_neighbor(b, 2, name="X" * 37, mayor="", population=123456)
            back = parse(t)["neighbors"][2]
            same = same and back["name"] == b"X" * 37 and back["mayor"] == b"" and back["population"] == 123456                 and t[parse(t)["deals_from"]:] == b[parse(b)["deals_from"]:]
            ok += same; bad += not same
            print("%s %s" % ("OK " if same else "BAD", f))
        print("selftest: %d ok, %d bad, %d without the section" % (ok, bad, none))
        return 1 if bad else 0
    c = city_write.City.load(a.city)
    s = c.section(GROUP, 0, TYPE)
    if s is None:
        print("no neighbour section"); return 1
    b = bytes(s.data)
    for spec in a.set:
        side, name, mayor, pop = spec.split(":", 3)
        b = set_neighbor(b, int(side), name=name or None, mayor=mayor or None,
                         population=int(pop) if pop else None)
    for row in summary(b):
        print("side %d  name=%-24r mayor=%-20r pop=%-9d cap=%d land=%d" % row)
    if a.set:
        if not a.out:
            print("(dry run: pass -o to write)"); return 0
        s.data = bytearray(b)
        print("wrote %d bytes -> %s" % (c.save(a.out), a.out))
    return 0


if __name__ == "__main__":
    import sys
    sys.exit(_main(sys.argv[1:]))
