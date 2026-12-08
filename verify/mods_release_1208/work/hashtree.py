"""Hash list of a tree: <relpath>\t<size>\t<sha256>, sorted. Usage: hashtree.py <root> <out.txt>"""
import hashlib, os, sys
root, out = sys.argv[1], sys.argv[2]
rows = []
for d, _, fs in os.walk(root):
    for f in fs:
        p = os.path.join(d, f)
        h = hashlib.sha256()
        with open(p, 'rb') as fh:
            for blk in iter(lambda: fh.read(1 << 20), b''):
                h.update(blk)
        rows.append((os.path.relpath(p, root).replace(os.sep, '/'), os.path.getsize(p), h.hexdigest()))
rows.sort()
with open(out, 'w', newline='\n') as fh:
    for r in rows:
        fh.write('%s\t%d\t%s\n' % r)
print(f'{len(rows)} files hashed -> {out}', flush=True)
