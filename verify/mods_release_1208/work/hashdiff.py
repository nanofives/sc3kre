"""Compare two hashtree lists: added / changed / removed. Usage: hashdiff.py a.txt b.txt [--list]"""
import sys
def rd(p):
    return {l.split('\t')[0]: l.rstrip('\n').split('\t')[2] for l in open(p, encoding='latin-1')}
a, b = rd(sys.argv[1]), rd(sys.argv[2])
add = sorted(set(b) - set(a)); rem = sorted(set(a) - set(b)); chg = sorted(k for k in set(a) & set(b) if a[k] != b[k])
print(f'added {len(add)}  changed {len(chg)}  removed {len(rem)}')
if '--list' in sys.argv:
    for k in add: print('A', k)
    for k in chg: print('C', k)
    for k in rem: print('R', k)
