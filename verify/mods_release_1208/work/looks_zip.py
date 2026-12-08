"""looks_zip.py - one zip per optional bridge look: sc3mods_2026-12-08_bridges_<name>.zip = the look's folder
(stage/bridge_looks_1208/<name>, mods\netmod\...) + BRIDGE_LOOK.txt. Prints size, entries, SHA-256."""
import hashlib, os, zipfile
SRC = 'stage/bridge_looks_1208'
TXT = open('verify/mods_release_1208/bridge_look_readme.txt', encoding='utf-8').read()
LOOKS = {
    'long_grey': ('Long suspension bridge in grey steel', 'long suspension bridges (18 water cells and more)', 'the lamp-lined viaduct'),
    'long_green': ('Long suspension bridge in green painted steel', 'long suspension bridges (18 water cells and more)', 'the lamp-lined viaduct'),
    'susp_concrete': ('Suspension bridge with concrete towers', 'suspension bridges (10 to 17 water cells)', 'the stone bridge with gate towers'),
    'susp_redbrick': ('Suspension bridge with red brick towers', 'suspension bridges (10 to 17 water cells)', 'the stone bridge with gate towers'),
    'arch_steel': ('Arch bridge in grey painted steel', 'arch bridges (6 to 9 water cells)', 'the memorial bridge with statues'),
    'arch_green': ('Arch bridge in green painted iron', 'arch bridges (6 to 9 water cells)', 'the memorial bridge with statues'),
    'viaduct': ('Low viaduct on concrete piers', 'every road bridge, all lengths', 'all four decorated bridges'),
}
for n, (title, band, repl) in LOOKS.items():
    z = 'stage/sc3mods_2026-12-08_bridges_%s.zip' % n
    root = os.path.join(SRC, n)
    entries = 0
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        zf.writestr('BRIDGE_LOOK.txt', TXT.replace('{TITLE}', title).replace('{BAND}', band).replace('{REPL}', repl)
                    .replace('{ZIP}', os.path.basename(z)).replace('\n', '\r\n'))
        entries += 1
        for d, _, fs in sorted(os.walk(root)):
            for f in sorted(fs):
                p = os.path.join(d, f)
                zf.write(p, os.path.relpath(p, root).replace(os.sep, '/')); entries += 1
    with zipfile.ZipFile(z) as zf:
        assert zf.testzip() is None
    sha = hashlib.sha256(open(z, 'rb').read()).hexdigest().upper()
    print(f'{os.path.basename(z)}  {os.path.getsize(z):,} bytes  {entries} entries  SHA-256 {sha}', flush=True)
