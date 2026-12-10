#!/bin/bash
# rp_suite.sh: release smoke cases on the staged files, game "rp" (Roadless Paradise copy, inst_d, BRIDGEPICK_AUTO=1:
# the Bridge window answers Yes with its first type, the game's own pick). Lab calls = avunder / underbridge3 tools.
M=<repo>
source $M/verify/mods_release_1210/work/env.sh rp rp.sc3
export UB_TREE="$(cygpath -w $M/dev/rel1210/tree_c)" PYTHONDONTWRITEBYTECODE=1
L=$M/dev/rel1210/inst_d/sc3netmod.log; R=$M/dev/rel1210/inst_d/sc3resize.log; S=$M/verify/mods_release_1210/owner_shots
cd $T; py -3.12 sc3io_cli.py key 0x50; sleep 3; cd $T/netmod
logsince() { tail -c +$1 "$L" | grep -i "avunder: \|forcebridge under: (\|bv: edit: boul\|avl: edit:.*\(one-way\|two-way\)\|REFUSED\|ubrsame\|ubtrim\|trimmed" | cut -c1-200 | head -12; }
step() { echo "=== $* $(date +%H:%M:%S)"; }
step "funds"; py -3.12 av_lab.py funds 900000 | tail -1
step "A1 statues bridge along x (38..52, z 11), avenue along z under it at x 47/48 (panel row sequence)"
py -3.12 av_lab.py bridge 38,11 x 15 | head -1
P=$(wc -c < "$L"); py -3.12 av_lab.py cross 47,7 z 9 2 | tail -1; logsince $P
py -3.12 av_lab.py cells 46,6,49,16
py -3.12 av_lab.py sheet "$(cygpath -w $S)\02_avenue_under_statues_rp.jpg" 47,11 --zoom 4 | tail -1
step "R1 rail bridge along x (100..114, z 30), rail along z under it at x 107"
py -3.12 av_lab.py bridge 100,30 x 15 --net rail | head -1
P=$(wc -c < "$L"); py -3.12 av_lab.py cross 107,25 z 11 1 --net rail | tail -1; logsince $P
py -3.12 av_lab.py cells 105,25,109,35
py -3.12 av_lab.py sheet "$(cygpath -w $S)\03_rail_under_rail_rp.jpg" 107,30 --zoom 3 | tail -1
step "done"
