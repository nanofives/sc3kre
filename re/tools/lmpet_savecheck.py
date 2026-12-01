#!/usr/bin/env python3
r"""lmpet_savecheck.py - read a city save's petitioner queue and City Planner record (lmpet, round 2026-12-01).

Answers "does this save carry LMLOCK / PETITION data, and where": the petitioner manager's record
{0x206c6e7c, 0x02619041} must hold no landmark petition id (0x4C4D5000..0x4C4D5005), so the stock game never reads
one; LMLOCK's City Planner record {0x206c6e7c, 0xc28d0b6e} holds its unlock entries (key, 0, 'L') and the
petitions still to show ({id, group, instance}, second byte = count).

Layouts [CONFIRMED by static reading, SIMADV]:
  petitioner   cISC3CityLayer::Save 0x1001e98d -> 0x1002427b: (after a leading u32 = 1, measured) u32 count, u32 version (0x10002d2e), u32 1, then per
               record 0x10024430: u32 id, u32 p2, u32 +8, u32 +0xc, u8 +0x10, u8 +0x11, u8 +0x12, u8 flags
               (+0x13 | +0x14<<1 | +0x15<<2 | +0x16<<3), u32 token count, tokens (0x1002a175, not decoded here)
  City Planner 0x100073b3: u32 count, then per item key (3 x u32) + u8 + u8

  py -3.12 re/tools/lmpet_savecheck.py <city.sc3>
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import city_parse  # noqa: E402
import ixf_parse   # noqa: E402

PET = (0x206C6E7C, 0x02619041)
CP = (0x206C6E7C, 0xC28D0B6E)
ID0, N = 0x4C4D5000, 6


def sections(path):
    records, d = ixf_parse.parse(path)
    for r in records:
        body = d[r["offset"]:r["offset"] + r["size"]]
        if city_parse.is_compressed_payload(body):
            out, _ = city_parse.parse_payload(body)
            _, ents = city_parse.parse_sections(out)
            for e in ents:
                yield e, out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    found = {}
    for e, out in sections(argv[1]):
        k = (e["type"], e["group"])
        if k in (PET, CP):
            f = e["frame"]
            start = e["abs"] + (f["len"] if f else 0)
            found[k] = out[start:e["abs"] + e["size"]]
    bad = 0
    if PET not in found:
        print("petitioner record: not found")
        bad = 1
    else:
        b = found[PET]
        lead, cnt, ver, one = struct.unpack_from("<4I", b, 0)   # a leading u32 (1 in every file read) before the count
        ids, p = [], 16
        try:
            for _ in range(cnt):
                rid, = struct.unpack_from("<I", b, p)
                ids.append(rid)
                ntok, = struct.unpack_from("<I", b, p + 20)
                if ntok:
                    break            # tokens are not decoded: stop listing ids at the first record that has some
                p += 24
        except struct.error:
            pass
        raw = sum(b.count(struct.pack("<I", ID0 + c)) for c in range(N))
        print("petitioner record: %d record(s), version %d; ids read %s%s" % (
            cnt, ver, ",".join(str(i) for i in ids), "" if len(ids) == cnt else " (stopped at a record with tokens)"))
        print("  landmark petition ids in the record bytes: %d" % raw)
        bad |= raw != 0
    if CP in found:
        b = found[CP]
        cnt, = struct.unpack_from("<I", b, 0)
        nl = npet = 0
        for i in range(cnt):
            k0, k1, k2, b1, b2 = struct.unpack_from("<3IBB", b, 4 + i * 14)
            if k0 == 0x207EDC0E and b2 == 0x4C:
                nl += 1
            elif ID0 <= k0 < ID0 + N:
                npet += 1
                print("  City Planner entry: petition 0x%08X still to show, %d landmark(s), first 0x%08X,0x%08X" % (k0, b2, k1, k2))
        print("City Planner record: %d entries, %d LMLOCK unlock(s), %d petition(s) still to show" % (cnt, nl, npet))
    print("verdict: %s" % ("stock-safe (no landmark petition in the petitioner queue)" if not bad else "NOT stock-safe"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
