#!/bin/bash
# rel1211 smoke X on tree_x (real mods\netmod copy): arch_green look applied by its README; matunder's config-1 saves
# loaded, material-look crossing ids counted; then stop my PID.
cd "$(dirname "$0")"
O="py -3.12 -u smk.py"; S=smk; C=$(cygpath -w $PWD/../../../dev/rel1211/tree_x/Cities)
export TREE=tree_x INSTN=inst_x
A=$($O launch x1 mu_lab1.sc3); echo "[1/4] look game $A"; $O waitload x1
$O dump $A $S/x_lab1.jsonl
$O ctl $A load "$C\mu_lab2.sc3"; $O waitload x1 2; $O dump $A $S/x_lab2.jsonl
for f in x_lab1 x_lab2; do py -3.12 -c "
import json,collections;L=[json.loads(l) for l in open('$S/$f.jsonl')];P=[c for c in L if 'piece' in c]
g=[c['piece'] for c in P if 42000<=c['piece']<=42371]; o=[c['piece'] for c in P if 40000<=c['piece']<=41999]
print('    $f: %d network cells, %d arch_green crossing ids (42000..42371) %s, %d of the other material looks (not installed)'%(len(P),len(g),sorted(set(g))[:16],len(o)))"; done
grep -a "variant section\|variant tiles restored" $S/x1.log | cut -c1-150
grep -a -c -E "REFUSE|FAILED|threw" $S/x1.log
tasklist //FI "PID eq $A" //NH | grep -q SC3U && echo "    alive" || echo "    NOT RUNNING"
$O kill $A; echo "[4/4] done"
