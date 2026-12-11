"""treecmp.py A B: compare mods/netmod/{overlay,tables} (+ overlay_base.txt) of two trees by hash; prints the differences."""
import hashlib, os, sys
def files(root):
    out = {}
    base = os.path.join(root, 'mods', 'netmod')
    for sub in ('overlay', 'tables'):
        for d, _, fs in os.walk(os.path.join(base, sub)):
            for f in fs:
                p = os.path.join(d, f); out[os.path.relpath(p, root).replace(os.sep, '/')] = p
    return out
def h(p): return hashlib.sha256(open(p, 'rb').read()).hexdigest()
a, b = files(sys.argv[1]), files(sys.argv[2])
d = sorted(set(a) ^ set(b)) + sorted(k for k in set(a) & set(b) if os.path.getsize(a[k]) != os.path.getsize(b[k]) or h(a[k]) != h(b[k]))
print(f'{sys.argv[1]} vs {sys.argv[2]}: {len(a)} / {len(b)} files, {len(d)} differ')
for k in d[:20]: print('  ', k, 'only A' if k not in b else 'only B' if k not in a else 'differs')
