"""ixfsub.py BASE_TREE LOOK_DIR...: for OccupantAttribs_Korea / CSAttrib_Korea, every record of BASE_TREE (the 12-18
stage source, with tree_mix) is in each look folder's copy with the same bytes, and the 12-11 copy lacks tree_mix's."""
import hashlib, sys
sys.path.insert(0, 'dev/rel1218/wt/re/tools')
import ixf_parse
FILES = ['mods/netmod/overlay/Apps/Res/Occupant/OccupantAttribs_Korea.IXF', 'mods/netmod/overlay/Apps/Res/Sprites/CSAttrib_Korea.IXF']
def recs(p):
    r, d = ixf_parse.parse(p)
    return {(x['group'], x['instance'], x['type']): hashlib.sha256(d[x['offset']:x['offset'] + x['size']]).hexdigest() for x in r}
base = sys.argv[1]
for f in FILES:
    B = recs(base + '/' + f)
    for d in sys.argv[2:]:
        L = recs(d + '/' + f)
        miss = [k for k in B if k not in L]
        diff = [k for k in B if k in L and L[k] != B[k]]
        print('%-60s %s: base %d recs, look %d, missing %d, differ %d' % (d, f.split('/')[-1], len(B), len(L), len(miss), len(diff)))
