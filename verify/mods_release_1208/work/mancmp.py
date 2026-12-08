"""mancmp.py A B OUT - compare two stage manifest.json files (A old, B new). Writes OUT: header + A/M/R lines."""
import json, sys
a = {f['path']: f for f in json.load(open(sys.argv[1]))['files']}
b = {f['path']: f for f in json.load(open(sys.argv[2]))['files']}
add = sorted(set(b) - set(a)); rem = sorted(set(a) - set(b))
mod = sorted(p for p in set(a) & set(b) if a[p]['sha256'] != b[p]['sha256'])
with open(sys.argv[3], 'w', newline='\n') as o:
    o.write(f"{sys.argv[2]} vs {sys.argv[1]}: {len(add)} added, {len(mod)} changed, {len(rem)} removed\n")
    for p in add: o.write('A ' + p + '\n')
    for p in mod: o.write('M ' + p + '\n')
    for p in rem: o.write('R ' + p + '\n')
print(f"{len(add)} added, {len(mod)} changed, {len(rem)} removed")
