"""Compare two PE DLLs with the PE timestamp, checksum and debug records masked. Prints bytes that still differ and
the section they fall in. Usage: pecmp.py a.dll b.dll"""
import struct, sys

def load(p):
    b = bytearray(open(p, 'rb').read())
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    nsec = struct.unpack_from('<H', b, pe + 6)[0]
    optsz = struct.unpack_from('<H', b, pe + 20)[0]
    opt = pe + 24
    b[pe + 8:pe + 12] = b'\0' * 4                 # TimeDateStamp
    b[opt + 64:opt + 68] = b'\0' * 4              # CheckSum
    secs = []
    for i in range(nsec):
        s = opt + optsz + 40 * i
        name = bytes(b[s:s + 8]).rstrip(b'\0').decode()
        vsz, va, rsz, rp = struct.unpack_from('<IIII', b, s + 8)
        secs.append((name, va, vsz, rp, rsz))
    dd_rva, dd_sz = struct.unpack_from('<II', b, opt + 96 + 6 * 8)   # debug directory
    if dd_rva:
        for name, va, vsz, rp, rsz in secs:
            if va <= dd_rva < va + max(vsz, rsz):
                off = rp + dd_rva - va
                for k in range(dd_sz // 28):
                    e = off + 28 * k
                    b[e + 4:e + 8] = b'\0' * 4    # entry TimeDateStamp
                    dsz, draw, dptr = struct.unpack_from('<III', b, e + 16)
                    b[dptr:dptr + dsz] = b'\0' * dsz   # CodeView record (GUID / age / path)
    return b, secs

a, sa = load(sys.argv[1]); c, sc = load(sys.argv[2])
if len(a) != len(c):
    print(f"size differs: {len(a)} vs {len(c)}"); sys.exit(2)
diff = [i for i in range(len(a)) if a[i] != c[i]]
where = {}
for i in diff:
    sec = next((n for n, va, vsz, rp, rsz in sa if rp <= i < rp + rsz), 'header')
    where[sec] = where.get(sec, 0) + 1
print(f"{len(diff)} bytes differ {where}")
sys.exit(0 if not diff else 1)
