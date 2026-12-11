#!/bin/bash
# rel1211 smoke phase B on tree_c: Berlin wide portal picture (inst_d), partly red road drag cost in Roadless Paradise
# (inst_c), then both PIDs stopped (my own, checked by smk.py kill).
cd "$(dirname "$0")"
O="py -3.12 -u smk.py"; S=smk; T=../../../dev/rel1211/wt/re/tools; C=$(cygpath -w $PWD/../../../dev/rel1211/tree_c/Cities)
SH=$(cygpath -w $PWD/../owner_shots)
A=$($O launch rp1 rp.sc3); B=$(INSTN=inst_d $O launch ber2 ber12.sc3); echo "$A $B" > $S/pids_B.txt
echo "[1/6] launched rp=$A berlin=$B"; $O waitload rp1; $O waitload ber2; sleep 10
export SC3_LAB_DIR=$(cygpath -w $PWD/$S) SC3_PID=$B SC3_CITY="$C\ber12.sc3"
py -3.12 $T/roadover_drive.py key 0x50; sleep 3
py -3.12 $T/roadover_drive.py cam 56,56 3 2>&1 | tail -1; sleep 5
py -3.12 $T/roadover_drive.py shot "$SH\ber_portal_east_z3.png" 2>&1 | tail -1
py -3.12 $T/roadover_drive.py cam 50,56 3 2>&1 | tail -1; sleep 5
py -3.12 $T/roadover_drive.py shot "$SH\ber_portal_west_z3.png" 2>&1 | tail -1
echo "[2/6] berlin portal shots"
export SC3_PID=$A SC3_CITY="$C\rp.sc3"
py -3.12 $T/roadover_drive.py key 0x50; sleep 3
py -3.12 $T/roadover_drive.py cam 78,75 2 2>&1 | tail -1; sleep 3
py -3.12 $T/roadover_drive.py key 0x50; sleep 2
py -3.12 $T/roadover_drive.py tool road 2>&1 | tail -1; sleep 2
py -3.12 $T/roadover_drive.py hold 66,75 91,75 2>&1 | tail -1; sleep 3
py -3.12 $T/roadover_drive.py shot "$SH\rp_partcost_preview.png" 2>&1 | tail -1
py -3.12 $T/roadover_drive.py release 91,75 2>&1 | tail -1; sleep 6
py -3.12 $T/roadover_drive.py shot "$SH\rp_partcost_built.png" 2>&1 | tail -1
grep -a "APPLY>" ../../../dev/rel1211/inst_c/sc3undo.log | tail -3 | cut -c1-200
grep -a -i "partcost" ../../../dev/rel1211/inst_c/sc3resize.log | tail -3 | cut -c1-200
echo "[3/6] partly red road drag"
m0=$(stat -c %Y ../../../dev/rel1211/tree_c/Cities/rp.sc3); SC3_PID=$A py -3.12 $T/netmod/nb_drive.py save
for i in $(seq 60); do [ "$(stat -c %Y ../../../dev/rel1211/tree_c/Cities/rp.sc3)" != "$m0" ] && break; sleep 2; done; sleep 6
cp ../../../dev/rel1211/tree_c/Cities/rp.sc3 $S/rp_saved.sc3; echo "[4/6] rp saved $(stat -c %s $S/rp_saved.sc3) bytes"
for p in $A $B; do tasklist //FI "PID eq $p" //NH | grep -q SC3U && echo "    $p alive" || echo "    $p NOT RUNNING"; done
$O kill $A; $O kill $B; echo "[6/6] done"
