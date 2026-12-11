r"""split_text.py - one-off: name the two extras zips in notes_body / notes_tail / checks (rel1211)."""
O = 'verify/mods_release_1211/'
B = chr(92)
p = O + 'notes_body.md'
L = open(p, encoding='utf-8').read().split('\n')
assert L[0] == '**Download: two zips**' and L[2].startswith('- `sc3mods_2026-12-11_extras.zip`'), L[:3]
L[0] = '**Download: three zips**'
L[2] = ('- The `extras` folder is now optional and separate, in two zips because GitHub limits the size of one file: '
        '`sc3mods_2026-12-11_extras_1.zip` holds the bridge looks long_grey, long_green, susp_concrete and susp_redbrick. '
        '`sc3mods_2026-12-11_extras_2.zip` holds arch_steel, arch_green, viaduct and the avenue add-on `extras' + B +
        'avenue_underpass_more`. Download the one with the folder you want, unzip it into the game folder (next to `Apps` '
        'and `mods`), then follow the `README.txt` of that folder. Nothing in them is active until you do its steps.')
open(p, 'w', encoding='utf-8', newline='\n').write('\n'.join(L))
p = O + 'notes_tail.md'
s = open(p, encoding='utf-8').read()
assert s.count('**Optional folders (extras zip)**') == 1
s = s.replace('**Optional folders (extras zip)**', '**Optional folders (extras zips)**')
s = s.replace('Each look folder in the extras zip', 'Each look folder in the extras zips')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
p = O + 'checks.md'
s = open(p, encoding='utf-8').read()
a = '- `extras`: 58 of 58'
assert s.count(a) == 1
s = s.replace(a, '- `extras' + B + 'bridge_looks' + B + 'arch_green` applied by its README: roads, avenues and boulevards under '
              'the green arch keep their crossing pieces at load (27 and 31 cells in two saves). The add-on and the way back '
              'by their READMEs give exactly the intended files.\n' + a)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok')
