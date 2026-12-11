#!/bin/bash
# rel1211 smoke B2: partly red road drag cost in Roadless Paradise (inst_c), sim running, then save and stop my PID.
cd "$(dirname "$0")"
O="py -3.12 -u smk.py"; S=smk; T=../../../dev/rel1211/wt/re/tools; C=$(cygpath -w $PWD/../../../dev/rel1211/tree_c/Cities)
SH=$(cygpath -w $PWD/../owner_shots); U=../../../dev/rel1211/inst_c/sc3undo.log
A=$($O launch rp2 rp.sc3); echo "$A" > $S/pids_B2.txt; echo "[1/5] launched rp=$A"; $O waitload rp2; sleep 10
export SC3_LAB_DIR=$(cygpath -w $PWD/$S) SC3_PID=$A SC3_CITY="$C\rp.sc3"
py -3.12 $T/roadover_drive.py key 0x50; sleep 3
py -3.12 $T/roadover_drive.py cam 78,75 2 2>&1 | tail -1; sleep 3
n0=$(grep -a -c "APPLY>" $U)
py -3.12 $T/roadover_drive.py tool road 2>&1 | tail -2; sleep 2
py -3.12 $T/roadover_drive.py key 0x50; sleep 2
py -3.12 $T/roadover_drive.py hold 91,75 66,75 2>&1 | tail -1; sleep 3
py -3.12 $T/roadover_drive.py shot "$SH\rp_partcost_preview.png" 2>&1 | tail -1
py -3.12 $T/roadover_drive.py release 66,75 2>&1 | tail -1; sleep 6
py -3.12 $T/roadover_drive.py key 0x1B; sleep 1
py -3.12 $T/roadover_drive.py key 0x50; sleep 2
py -3.12 $T/roadover_drive.py shot "$SH\rp_partcost_built.png" 2>&1 | tail -1
echo "[2/5] drag done, new APPLY lines: $(( $(grep -a -c 'APPLY>' $U) - n0 ))"
grep -a "APPLY>" $U | tail -2 | cut -c1-220
grep -a "PARTCOST>" ../../../dev/rel1211/inst_c/sc3resize.log | tail -3 | cut -c1-200
m0=$(stat -c %Y ../../../dev/rel1211/tree_c/Cities/rp.sc3); SC3_PID=$A py -3.12 $T/netmod/nb_drive.py save
for i in $(seq 60); do [ "$(stat -c %Y ../../../dev/rel1211/tree_c/Cities/rp.sc3)" != "$m0" ] && break; sleep 2; done; sleep 6
cp ../../../dev/rel1211/tree_c/Cities/rp.sc3 $S/rp_saved.sc3; echo "[3/5] rp saved $(stat -c %s $S/rp_saved.sc3) bytes"
tasklist //FI "PID eq $A" //NH | grep -q SC3U && echo "    alive" || echo "    NOT RUNNING"
$O kill $A; echo "[5/5] done"
