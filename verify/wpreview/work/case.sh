#!/bin/bash
# case.sh NAME X0,Z0 X1,Z1 CAMX,CAMZ [nobuild]: real posted hold (preview shot), release (built shot). Width / force mode set before.
R=$(cd "$(dirname "$0")/../../.." && pwd); T=$R/dev/wpreview/wt/re/tools; W=$R/verify/wpreview
export SC3_PID=${SC3_PID:-$(cat $R/dev/wpreview/last_pid)} SC3_CITY="$(cygpath -w $R/dev/wpreview/tree/Cities/${CITY:-wp_lab.sc3})"
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $R/dev/wpreview/dump)\fd_" RP2_OUT="$(cygpath -w $W/owner_shots)"
export RP2_LOG="$(cygpath -w $R/dev/wpreview/inst/sc3resize.log)"
NAME=$1; P0=$2; P1=$3; CAM=$4
L=$R/dev/wpreview/inst/sc3netmod.log; RL=$R/dev/wpreview/inst/sc3resize.log
shot() { py -3.12 $T/roadpanel2_drive.py shot $1 >/dev/null 2>&1; }
[ -n "$CAM" ] && py -3.12 $T/roadover_drive.py cam $CAM ${ZOOM:-2} >/dev/null
n=$(wc -l < $L); m=$(wc -l < $RL)
py -3.12 $T/roadover_drive.py hold $P0 $P1 >/dev/null; sleep 1.5; shot ${NAME}_preview
echo "== $NAME ($P0 -> $P1) preview:"
tail -n +$m $RL | grep -E "ROADMENU>.*drag|WPREVIEW" | cut -c20-260 | tail -2
tail -n +$n $L | grep -E "forcebridge water|WPREVIEW" | cut -c20-260 | tail -3
if [ "$5" = nobuild ]; then py -3.12 $T/roadover_drive.py key 0x1B >/dev/null; sleep 1; exit 0; fi
n=$(wc -l < $L); m=$(wc -l < $RL)
py -3.12 $T/roadover_drive.py release $P1 >/dev/null; sleep 3; shot ${NAME}_ask
[ "${ANS:-yes}" = yes ] && py -3.12 $T/sc3io_cli.py click 441 357 >/dev/null
[ "${ANS}" = ok ] && py -3.12 $T/sc3io_cli.py click 500 354 >/dev/null
sleep ${WAIT:-5}; py -3.12 $T/roadover_drive.py key 0x1B >/dev/null; sleep 1; shot ${NAME}_built
echo "-- release:"
tail -n +$n $L | grep -E "forcebridge|forcerows|bridgepick" | grep -v "trace: \|stats(" | cut -c20-240 | tail -8
tail -n +$m $RL | grep -E "ROADMENU>.*(built|refused|REFUSED|question)|ROADPANEL> untick|refus" | cut -c20-220 | tail -4
