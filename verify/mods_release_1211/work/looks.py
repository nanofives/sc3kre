"""looks.py - optional bridge looks as separate downloads (rel1208, reused by rel1209 and rel1210 with their paths).
rel1211 (= rel1210 with its paths). rel1210: DELETE covers 4E3D*_netpack.DAT (the release reaches 4E3D00F1, the add-on adds 4E3D01xx) and
avenue_underpass_more.txt; verify also switches default <-> the add-on extras/avenue_underpass_more (stage/extras_1211).

Each look = everything a player needs on top of the release to switch to it:
  - every sprite container mods/netmod/overlay/Apps/Res/Sprites/4E3D00*_netpack.DAT of that look's tree
  - every mods/netmod/tables/bridge_*.txt of that look's tree
  - every other file that differs from the release default in ANY look (the union), in this look's version
The player first deletes the DELETE set (patterns below) and then unzips the look over the game folder.
  py looks.py build   -> stage/bridge_looks_1209/<name>/ (hard links to the alt tree files) + sizes
  py looks.py verify  -> simulated switches on hash lists, prints PASS / FAIL per case
"""
import fnmatch, hashlib, os, sys, shutil
ROOT = 'stage/alt1211'; BASE = 'stage/src'; OUT = 'stage/bridge_looks_1211'; ADDON = 'stage/extras_1211/avenue_underpass_more'
LOOKS = ['long_grey', 'long_green', 'susp_concrete', 'susp_redbrick', 'arch_steel', 'arch_green', 'viaduct']
DELETE = ['mods/netmod/overlay/Apps/Res/Sprites/4E3D*_netpack.DAT', 'mods/netmod/tables/bridge_*.txt', 'mods/netmod/tables/avenue_underpass_more.txt',
          'mods/netmod/overlay/Apps/Res/TilingRules/ROAD_GRND_Bridges.txt']
_hc = {}
def h(p):
    k = os.path.abspath(p)
    if k not in _hc:
        _hc[k] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return _hc[k]
def files(root):
    out = {}
    base = os.path.join(root, 'mods', 'netmod')
    for sub in ('overlay', 'tables'):
        for d, _, fs in os.walk(os.path.join(base, sub)):
            for f in fs:
                p = os.path.join(d, f); out[os.path.relpath(p, root).replace(os.sep, '/')] = p
    p = os.path.join(base, 'overlay_base.txt')
    if os.path.exists(p): out['mods/netmod/overlay_base.txt'] = p
    return out
def deleted(k): return any(fnmatch.fnmatch(k, pat) for pat in DELETE)
def hashes(root): return {k: h(p) for k, p in files(root).items()}
def main():
    base = hashes(BASE)
    alts = {n: hashes(os.path.join(ROOT, n)) for n in LOOKS}
    union = set()
    for a in alts.values():
        union |= {k for k in a if a[k] != base.get(k)} | {k for k in base if k not in a}
    union = {k for k in union if not deleted(k)}
    content = {n: sorted([k for k in alts[n] if deleted(k)] + [k for k in union if k in alts[n]]) for n in LOOKS}
    if sys.argv[1] == 'build':
        for n in LOOKS:
            d = os.path.join(OUT, n)
            if os.path.exists(d): shutil.rmtree(d)
            tot = 0
            for k in content[n]:
                src = os.path.join(ROOT, n, k); dst = os.path.join(d, k)
                os.makedirs(os.path.dirname(dst), exist_ok=True); os.link(src, dst); tot += os.path.getsize(src)
            print(f'{n}: {len(content[n])} files, {tot/1e6:.1f} MB')
        print('union of non-container files:', len(union)); [print('  ', k) for k in sorted(union)]
    else:
        def apply(state, look):
            s = {k: v for k, v in state.items() if not deleted(k)}
            if look == 'default':
                s.update(base)          # the release zip's mods folder unzipped again
            else:
                s.update({k: (h(os.path.join(ADDON, k)) if look == 'aumore' else alts[look][k]) for k in content[look]})
            return s
        alts['aumore'] = hashes(os.path.join(ROOT, 'aumore'))
        content['aumore'] = sorted(files(ADDON))                 # the add-on folder as shipped
        cases = [('default', n) for n in LOOKS] + [(a, b) for a in LOOKS for b in LOOKS if a != b] + [(n, 'default') for n in LOOKS]
        cases += [('default', 'aumore'), ('aumore', 'default')]
        bad = 0
        for a, b in cases:
            start = base if a == 'default' else alts[a]
            want = base if b == 'default' else alts[b]
            got = apply(start, b)
            ok = got == want
            bad += not ok
            if not ok:
                diff = sorted(set(got) ^ set(want)) + sorted(k for k in set(got) & set(want) if got[k] != want[k])
                print(f'FAIL {a} -> {b}: {len(diff)} differ, e.g. {diff[:3]}')
        print(f'{len(cases) - bad} of {len(cases)} switches give exactly the target tree')
main()
