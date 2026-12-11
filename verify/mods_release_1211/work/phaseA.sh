#!/bin/bash
# rel1211 smoke phase A on tree_c (staged files): two games, inst_c (lab city chain) and inst_d (Berlin + partcost).
cd "$(dirname "$0")"          # verify/mods_release_1211/work
O="py -3.12 -u smk.py"; S=smk; C=../../../dev/rel1211/tree_c/Cities; NB=../../../dev/rel1211/wt/re/tools/netmod/nb_drive.py
A=$($O launch owl1 owl_lab.sc3); B=$(INSTN=inst_d $O launch ber1 ber12.sc3)
echo "$A $B" > $S/pids_A.txt; echo "[1/8] launched lab=$A berlin=$B"
$O waitload owl1; $O waitload ber1
$O dump $A $S/owl_load.jsonl; $O diff ../../owload/work/on1_load.jsonl $S/owl_load.jsonl > $S/diff_owl_vs_owload.txt; head -1 $S/diff_owl_vs_owload.txt
echo "    OWLOAD lines: $(grep -c 'OWLOAD:' $S/owl1.log)  $(grep -m1 'spb: load pass' $S/owl1.log | cut -c1-160)"
echo "[2/8] old lab save loaded, compared with owload's ON load"
m0=$(stat -c %Y $C/owl_lab.sc3); SC3_PID=$A py -3.12 $NB save
for i in $(seq 60); do [ "$(stat -c %Y $C/owl_lab.sc3)" != "$m0" ] && break; sleep 2; done; sleep 6
cp $C/owl_lab.sc3 $S/owl_lab_saved.sc3; echo "    saved $(stat -c %s $C/owl_lab.sc3) bytes"
$O ctl $A load "$(cygpath -w $PWD/$C/owl_lab.sc3)"; $O waitload owl1 2
$O dump $A $S/owl_reload.jsonl; $O diff $S/owl_load.jsonl $S/owl_reload.jsonl > $S/diff_owl_reload.txt; head -1 $S/diff_owl_reload.txt
grep "variant tiles restored" $S/owl1.log | tail -1 | cut -c1-160
echo "[3/8] saved and reloaded"
$O ctl $A load "$(cygpath -w $PWD/$C/mu_c3.sc3)"; $O waitload owl1 3
$O dump $A $S/mu_c3.jsonl
py -3.12 -c "
import json;L=[json.loads(l) for l in open('$S/mu_c3.jsonl')];P=[c for c in L if 'piece' in c]
f=[c for c in P if 42380<=c['piece']<=42973]; m=[c for c in P if 40000<=c['piece']<=42371]
print('    mu_c3: %d network cells, %d bridge_underpass_forms ids (42380..42973), %d material-look crossing ids (not installed here)'%(len(P),len(f),len(m)))
print('    forms:', sorted({c['piece'] for c in f})[:30])"
grep "variant tiles restored\|variant section" $S/owl1.log | tail -2 | cut -c1-160
echo "[4/8] matunder config-2 save (stock arch / long crossings) loaded"
grep -c "twt:" $S/ber1.log; grep "variant tiles restored" $S/ber1.log | tail -1 | cut -c1-160
$O dump $B $S/ber_load.jsonl
py -3.12 -c "
import json;L=[json.loads(l) for l in open('$S/ber_load.jsonl')];P=[c for c in L if 'piece' in c]
t=sorted((c['x'],c['y'],c['piece'],c['state']) for c in P if 33900<=c['piece']<=33909); print('    berlin TWT cells:', t)"
echo "[5/8] berlin with wide portals loaded"
