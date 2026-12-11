"""aumore.py build|check: the optional add-on extras/avenue_underpass_more, packed like a bridge look (rel1208 looks.py):
the README first deletes the DELETE set below, then the player copies the add-on's mods folder over the game folder. So the
add-on = this tree's copy of every file in the DELETE set (every sprite container 4E3D*_netpack.DAT, the bridge tables,
ROAD_GRND_Bridges.txt, avenue_underpass_more.txt) + every other file under mods/netmod/{overlay,tables} of
stage/alt1211/aumore (stage/src + netpack install avenue_underpass_more) that is new or differs from stage/src.
build -> stage/extras_1211/avenue_underpass_more/mods/... (hard links to the alt tree's files)."""
import fnmatch, hashlib, os, shutil, sys
A, B, OUT = 'stage/alt1211/aumore', 'stage/src', 'stage/extras_1211/avenue_underpass_more'
DELETE = ['mods/netmod/overlay/Apps/Res/Sprites/4E3D*_netpack.DAT', 'mods/netmod/tables/bridge_*.txt',
          'mods/netmod/tables/avenue_underpass_more.txt', 'mods/netmod/overlay/Apps/Res/TilingRules/ROAD_GRND_Bridges.txt']


def files(root):
    out = {}
    base = os.path.join(root, 'mods', 'netmod')
    for sub in ('overlay', 'tables'):
        for d, _, fs in os.walk(os.path.join(base, sub)):
            for f in fs:
                p = os.path.join(d, f)
                out[os.path.relpath(p, root).replace(os.sep, '/')] = p
    return out


def h(p):
    return hashlib.sha256(open(p, 'rb').read()).hexdigest()


a, b = files(A), files(B)
new = sorted(k for k in a if k not in b)
gone = sorted(k for k in b if k not in a)
chg = sorted(k for k in a if k in b and (os.path.getsize(a[k]) != os.path.getsize(b[k]) or h(a[k]) != h(b[k])))
dele = sorted(k for k in a if any(fnmatch.fnmatch(k, d) for d in DELETE))
ship = sorted(set(new) | set(chg) | set(dele))
print(f'add-on tree vs stage/src: {len(new)} new, {len(chg)} changed, {len(gone)} only in the release')
for k in gone:
    print('  only in the release:', k)
print(f'shipped: {len(ship)} files ({len(dele)} in the README delete set, {len(ship) - len(dele)} other new / changed)')
for k in ship:
    if k not in dele:
        print('  other:', k)
if sys.argv[1] == 'build':
    if os.path.exists(OUT):
        shutil.rmtree(OUT)
    tot = 0
    for k in ship:
        d = os.path.join(OUT, k)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        os.link(a[k], d)
        tot += os.path.getsize(a[k])
    print(f'{OUT}: {len(ship)} files, {tot / 1e6:.1f} MB')
