"""srcsum.py: group work/src_diff.txt (hashdiff of stage/src before / after the rel1210 install) by folder."""
import collections
c = collections.Counter()
for l in open('verify/mods_release_1210/work/src_diff.txt').read().splitlines()[1:]:
    k, p = l[0], l[2:]
    parts = p.split('/')
    if '/Sprites/' in p:
        g = 'overlay sprite containers'
    elif parts[:3] == ['mods', 'netmod', 'packs']:
        g = 'packs/' + parts[3]
    else:
        g = '/'.join(parts[:-1]) if len(parts) < 6 else '/'.join(parts[:6])
    c[(k, g)] += 1
for (k, g), n in sorted(c.items(), key=lambda x: -x[1]):
    print(k, n, g)
