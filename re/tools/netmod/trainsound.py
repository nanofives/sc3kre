#!/usr/bin/env python3
r"""trainsound.py - a VATTRIB record for the modern lead unit that plays the stock train's sound (task trainsound,
2026-12-02, verify/trainsound/RESULTS.md).

WHY. MODTRAIN (sc3simrun_modtrain.c) leads its surface trains with vehicle 89, the subway electric unit. 89's sound id
is 169 and Res/Sound/AUDIO.INI keeps `;169="VehicleSubwayTrain"` commented out, so the unit is silent. The stock
locomotive, vehicle 59, plays sound 150 `VehicleTrain` (SIRENS.md). Vehicle attribs are VATTRIB.IXF records
{type 0xc25c2bf7, group 0x025c2c45, instance = vehicle id}, 49-byte `BIN` records, sound id = u32 at payload byte 5
(TRAINS.md section 4). Vehicle 89 is shared with the subway producer (TRNPROD instance 2), so its record stays as it is.

WHAT. A copy of the 89 record with the sound id 150 as a NEW record, instance 8900 (NEW_ID, kept in step with
MT_LEAD_ID in sc3simrun_modtrain.c), appended to a copy of Apps\Res\SSimData\VATTRIB.IXF written to
mods\netmod\overlay\Apps\Res\SSimData\VATTRIB.IXF (ixf_insert.append: every stock byte kept). sc3netmod's overlay serves
it in place of the stock file, OVMERGE merges another mod's edit of the stock file (overlay_base.txt is rebuilt here).
Nothing is written under Apps\. A tree without this file: MODTRAIN's lead id 8900 has no record, sc3simrun falls back
to 89 (sc3simrun_modtrain.c, mtr_lead_ok).

  py -3.12 re/tools/netmod/trainsound.py install <tree>      # write the overlay copy + overlay_base.txt
  py -3.12 re/tools/netmod/trainsound.py remove  <tree>      # delete it again
  py -3.12 re/tools/netmod/trainsound.py check   <tree>      # read the overlay copy back, compare to the stock records
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import ixf_parse      # noqa: E402
import ixf_insert     # noqa: E402

GROUP, TYPE = 0x025C2C45, 0xC25C2BF7
SRC_ID, TRAIN_ID, NEW_ID = 89, 59, 8900
SOUND_OFF = 5
REL = os.path.join("Apps", "Res", "SSimData", "VATTRIB.IXF")
OVERLAY = os.path.join("mods", "netmod", "overlay")


def _records(d):
    out = {}
    for g, i, t, o, n in ixf_parse.read_index_slots(d)[:-1]:
        out[(g, i, t)] = d[o:o + n]
    return out


def make(stock):
    """-> (new container bytes, new record payload, source sound id, train sound id)"""
    recs = _records(stock)
    src, trn = recs[(GROUP, SRC_ID, TYPE)], recs[(GROUP, TRAIN_ID, TYPE)]
    if len(src) != 49 or len(trn) != 49 or src[:5] != trn[:5]:
        raise SystemExit("VATTRIB records 59 / 89 are not the 49-byte shape this tool was written against")
    snd = struct.unpack_from("<I", trn, SOUND_OFF)[0]
    old = struct.unpack_from("<I", src, SOUND_OFF)[0]
    new = bytearray(src)
    struct.pack_into("<I", new, SOUND_OFF, snd)
    new = bytes(new)
    out = ixf_insert.append(stock, [(GROUP, NEW_ID, TYPE, new)])
    probs = ixf_insert.check_append(stock, out, [(GROUP, NEW_ID, TYPE, new)])
    if probs:
        raise SystemExit("check_append: " + "; ".join(probs))
    return out, new, old, snd


def _write_new(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.lexists(path):
        os.remove(path)                      # never write through a hard link
    with open(path, "wb") as fh:
        fh.write(data)


def main(argv):
    if len(argv) != 2 or argv[0] not in ("install", "remove", "check"):
        print(__doc__)
        return 2
    cmd, tree = argv
    dst = os.path.join(tree, OVERLAY, REL)
    if cmd == "remove":
        if os.path.lexists(dst):
            os.remove(dst)
        import overlay_base
        print(overlay_base.write_auto(tree))
        print("removed", dst)
        return 0
    stock_path = os.path.join(tree, REL)
    stock = open(stock_path, "rb").read()
    if cmd == "install":
        out, new, old, snd = make(stock)
        _write_new(dst, out)
        print("VATTRIB overlay: record %d = copy of %d with sound %d (was %d), %d -> %d bytes -> %s"
              % (NEW_ID, SRC_ID, snd, old, len(stock), len(out), dst))
        import overlay_base
        print(overlay_base.write_auto(tree))
        return 0
    got = open(dst, "rb").read()
    rs, rg = _records(stock), _records(got)
    bad = [k for k in rs if rg.get(k) != rs[k]]
    extra = [k for k in rg if k not in rs]
    print("stock records %d, overlay records %d, changed %d, new %s" % (len(rs), len(rg), len(bad),
          [(hex(k[0]), k[1]) for k in extra]))
    for k in extra:
        print("new record", k[1], "sound", struct.unpack_from("<I", rg[k], SOUND_OFF)[0])
    print("89 sound", struct.unpack_from("<I", rg[(GROUP, SRC_ID, TYPE)], SOUND_OFF)[0],
          "59 sound", struct.unpack_from("<I", rg[(GROUP, TRAIN_ID, TYPE)], SOUND_OFF)[0])
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
