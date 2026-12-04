#!/usr/bin/env python3
r"""city_funds.py - read or set the treasury of a city save (stream mpstall, 2026-12-04).

Why: Europolis 1024, the lab city of the timing and lockstep runs, is a 4x4 copy of Europolis whose budget section was
copied byte for byte (funds 364,671, the 256 city's). Its departments cost 16x the 256 city's while its taxes reach
about 12x after a few months, so the first year-end settlement leaves it at about -3.3 million and the stock finance
advisor fires the mayor ("Quedas despedido!", Cargar / Nueva / Salir). That modal holds SimHiddenPause, so every run
past day +365 "stops" (verify/mpstall/RESULTS.md). A funded copy lets a lab run go past a year with nothing injected.

Where the funds are [CONFIRMED]: section type 0xe11bcc69, group 0xa11bcc54 (SIMMISC budget layer), the first 8 bytes of
the section data = int64 funds. SIMMISC sc3_budget_layer_serialize 0x10006fb0 reads them first into layer+0x34..+0x3b
(the +4 frame: GetTotalFunds 0x10005204 returns layer+0x38) and copies them to +0x3c/+0x40. Measured: 364,671 at offset 0
in both Europolis.sc3 and Europolis 1024.sc3 (the two sections are identical, 1981 bytes).

  py -3.12 city_funds.py <city.sc3>                          print the funds
  py -3.12 city_funds.py <city.sc3> --set 50000000 -o <out>  write a copy with new funds (never in place)
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from city_write import City  # noqa: E402

BUDGET_TYPE, BUDGET_GROUP = 0xE11BCC69, 0xA11BCC54


def budget(c):
    hits = [s for s in c.sections if s.type == BUDGET_TYPE and s.group == BUDGET_GROUP]
    if len(hits) != 1:
        raise SystemExit("expected one budget section, found %d" % len(hits))
    return hits[0]


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("city")
    ap.add_argument("--set", type=int)
    ap.add_argument("-o", "--out")
    a = ap.parse_args(argv)
    c = City.load(a.city)
    s = budget(c)
    funds = struct.unpack_from("<q", s.data, 0)[0]
    print("funds %d  (map %d, budget section %d bytes)" % (funds, c.n, len(s.data)))
    if a.set is None:
        return 0
    if not a.out or os.path.abspath(a.out) == os.path.abspath(a.city):
        raise SystemExit("--set needs -o <out>, a different file (the input may be a hard link into the base tree)")
    s.data = struct.pack("<q", a.set) + bytes(s.data[8:])
    c.save(a.out)
    back = struct.unpack_from("<q", budget(City.load(a.out)).data, 0)[0]
    print("wrote %s, funds %d" % (a.out, back))
    return 0 if back == a.set else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
