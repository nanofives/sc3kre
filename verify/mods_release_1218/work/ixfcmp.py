"""rel1218: per-record compare of the bldimport-owned IXF files across three trees.
A = 12-11 staged release overlay, B = stage/src before the Brick Lane fix (backup_rel1218), C = stage/src now.
Prints per file: C vs A (added / changed / removed keys) and whether C vs A == (B vs A) + Brick Lane back."""
import hashlib, json, os, sys
sys.path.insert(0, 'dev/rel1218/wt/re/tools')
import ixf_parse

def recs(p):
    if not os.path.exists(p):
        return None
    r, d = ixf_parse.parse(p)
    out = {}
    for x in r:
        k = (x['group'], x['instance'], x['type'])
        out[k] = hashlib.sha256(d[x['offset']:x['offset'] + x['size']]).hexdigest()
    return out

def diff(a, b):
    add = {k for k in b if k not in a}
    rem = {k for k in a if k not in b}
    chg = {k for k in a if k in b and a[k] != b[k]}
    return add, chg, rem

st = json.load(open('stage/src/mods/netmod/bldimport/state.json'))['files']
ok = True
for rel in sorted(st):
    if not rel.upper().endswith('.IXF'):
        continue
    A = recs('stage/release/' + rel); B = recs('stage/src_backup_rel1218/' + rel); C = recs('stage/src/' + rel)
    if A is None:
        print('NO 12-11 COPY', rel); continue
    ca = diff(A, C); ba = diff(A, B)
    # tree_mix-only part: keys changed/added by B (orchestrator install) that are not Brick Lane removals
    tm_add, tm_chg = ba[0], ba[1]
    print('%-72s C vs 12-11: +%d ~%d -%d | B vs 12-11: +%d ~%d -%d' % (rel, len(ca[0]), len(ca[1]), len(ca[2]),
          len(ba[0]), len(ba[1]), len(ba[2])))
    if ca[2]:
        ok = False; print('   REMOVED in C:', sorted(ca[2])[:10])
    if not tm_add <= ca[0]:
        ok = False; print('   tree_mix adds missing in C:', sorted(tm_add - ca[0])[:10])
    extra = ca[0] - tm_add
    if extra:
        ok = False; print('   C adds beyond tree_mix:', sorted(extra)[:10])
    for k in tm_chg:
        if C.get(k) != B.get(k):
            print('   changed key differs from B (merge):', k)
print('OK' if ok else 'CHECK')
