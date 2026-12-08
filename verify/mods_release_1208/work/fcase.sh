#!/bin/bash
# fcase.sh NAME TOOL MODE FORCE X0,Z0 X1,Z1 CAMX,CAMZ BOX [PRESS_DX,DY]
# TOOL road|rail, MODE Calle|Avenida|Bulevar (road only), FORCE 1 = F10 on for this drag (then off).
cd <repo>
W=verify/mods_release_1208/work; source $W/env.sh ${TAG:-fbw} ${CITY:-R9_Roadless.sc3}
NAME=$1; TOOL=$2; MODE=$3; FORCE=$4; P0=$5; P1=$6; CAM=$7; BOX=$8; OFF=${9:-0,0}
LOG=dev/rel1208/${INST:-inst}/sc3resize.log; NL=dev/rel1208/${INST:-inst}/sc3netmod.log
$RD cam $CAM ${ZOOM:-2} >/dev/null; sleep 1; $RD tool $TOOL >/dev/null; sleep 0.5; $RD cam $CAM ${ZOOM:-2} >/dev/null; sleep 1
if [ $TOOL = road ]; then for i in 1 2 3; do cur=$(grep "ROADMENU> TAB: width" $LOG | tail -1 | sed 's/.*width \([A-Za-z]*\).*/\1/'); [ -z "$cur" ] && cur=Calle
  [ "$cur" = "$MODE" ] && break; py -3.12 re/tools/roadmenu_drive.py tab 1 >/dev/null; sleep 0.8; done; fi
[ $FORCE = 1 ] && { $RD key 0x79 >/dev/null; sleep 0.8; }
n0=$(wc -l < $LOG); m0=$(wc -l < $NL)
if [ $TOOL = road ]; then py -3.12 re/tools/roadmenu_drive.py press $P0 $P1 $OFF >/dev/null; else $RD hold $P0 $P1 >/dev/null; fi
sleep 0.8; shot ${NAME}_hold >/dev/null; $RD release $P1 >/dev/null; sleep 3; shot ${NAME}_ask >/dev/null
$CLI click 441 357 >/dev/null; sleep 6; $RD key 0x1B >/dev/null; sleep 1
[ $FORCE = 1 ] && { $RD key 0x79 >/dev/null; sleep 0.5; }
$RD cam $CAM 3 >/dev/null; sleep 1; shot ${NAME}_built >/dev/null
echo "== $NAME ($TOOL $MODE force=$FORCE $P0 -> $P1)"
tail -n +$n0 $LOG | grep -E "ROADMENU>.*(built|REFUSED|question)" | cut -c1-200 | tail -3
tail -n +$m0 $NL | grep -E "forcebridge.*(water|net |ends|REFUSED|built|levelled)|spb: edit|fbw|F10" | cut -c1-200 | tail -6
$NP cells $BOX > $W/cells_$NAME.txt 2>&1; py -3.12 $W/cellcount.py $W/cells_$NAME.txt
