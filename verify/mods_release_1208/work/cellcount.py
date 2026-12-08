import sys, json, collections
def cls(i):
    return ('deco 32000-32799' if 32000 <= i < 32800 else 'rail one-piece 32800+' if 32800 <= i < 33000 else
            'one-piece 31000-31199' if 31000 <= i < 31200 else 'material 31200-31799' if 31200 <= i < 31800 else
            'viaduct 31800-31999' if 31800 <= i < 32000 else 'ABT twin 33600+' if 33600 <= i < 33800 else
            'avenue/boulevard 20000-30999' if 20000 <= i < 31000 else 'stock <20000')
ids = []
for l in open(sys.argv[1]):
    try: ids.append(json.loads(l)['piece'])
    except Exception: pass
c = collections.Counter(cls(i) for i in ids)
deco = sorted({i for i in ids if 31000 <= i < 33000})
print('   %d network cells:' % len(ids), dict(c), ' bridge ids:', deco[:12], '...' if len(deco) > 12 else '')
