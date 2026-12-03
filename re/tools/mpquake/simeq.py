"""simeq.py A.sc3 B.sc3 [...more pairs] - mpquake: are two twin saves equal apart from view state?

Compares record by record with re/tools/mpe1/cmpsec.py's loader. The camera record (type 0x620EDFCE, SIMSPR
sc3_cityviewiso_save 0x1001c041) is view state: a disaster moves the camera to it from the game thread, so twins can
save a camera one or two cells apart (verify/mpquake q14: 214,153 vs 216,154) with every sim section equal. mpcmds masks
the same record. Prints IDENTICAL (bytes equal), SIM-EQUAL (only masked records differ) or DIFFERENT (with the
differing record keys). Exit 0 if every pair is IDENTICAL or SIM-EQUAL.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "mpe1"))
import cmpsec  # noqa: E402

MASK = {0x620EDFCE}


def verdict(a, b):
    if open(a, "rb").read() == open(b, "rb").read():
        return "IDENTICAL", []
    A, B = cmpsec.load(a), cmpsec.load(b)
    diff = [k for k in sorted(set(A) | set(B), key=str) if A.get(k) != B.get(k)]
    real = [k for k in diff if k[0] not in MASK]
    if not real:
        return "SIM-EQUAL", diff
    return "DIFFERENT", real


def main():
    args = sys.argv[1:]
    ok = True
    for i in range(0, len(args) - 1, 2):
        v, keys = verdict(args[i], args[i + 1])
        ok &= v != "DIFFERENT"
        names = ", ".join("%08x:%s:%s" % (k[0], ("%08x" % k[1]) if isinstance(k[1], int) else k[1], k[2]) for k in keys[:12])
        print("%s  %s vs %s%s" % (v, args[i], args[i + 1], ("  [" + names + "]") if keys else ""))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
