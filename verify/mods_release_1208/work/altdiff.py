"""altdiff.py BASE ALT OUT - files under mods/netmod/{overlay,tables} + overlay_base.txt that differ between two
stage sources (what the stager would ship differently). OUT gets A/M/R lines; prints counts and bytes."""
import hashlib, os, sys
def walk(root):
    out = {}
    base = os.path.join(root, 'mods', 'netmod')
    for sub in ('overlay', 'tables'):
        for d, _, fs in os.walk(os.path.join(base, sub)):
            for f in fs:
                p = os.path.join(d, f)
                out[os.path.relpath(p, root).replace(os.sep, '/')] = p
    p = os.path.join(base, 'overlay_base.txt')
    if os.path.exists(p): out['mods/netmod/overlay_base.txt'] = p
    return out
def h(p):
    s = os.stat(p)
    return (s.st_size, hashlib.sha256(open(p, 'rb').read()).hexdigest())
a, b = walk(sys.argv[1]), walk(sys.argv[2])
add = sorted(set(b) - set(a)); rem = sorted(set(a) - set(b))
mod = []
for k in sorted(set(a) & set(b)):
    if os.path.samefile(a[k], b[k]): continue
    if h(a[k]) != h(b[k]): mod.append(k)
size = sum(os.path.getsize(b[k]) for k in add + mod)
with open(sys.argv[3], 'w', newline='\n') as o:
    for k in add: o.write('A ' + k + '\n')
    for k in mod: o.write('M ' + k + '\n')
    for k in rem: o.write('R ' + k + '\n')
print(f"{os.path.basename(sys.argv[2])}: {len(add)} added, {len(mod)} changed, {len(rem)} removed, {size/1e6:.1f} MB to copy")
