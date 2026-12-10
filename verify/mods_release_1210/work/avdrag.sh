#!/bin/bash
# avdrag.sh MODE(0 road|1 avenue|2 boulevard) X0,Z0 X1,Z1 [noforce]: a real Road tool drag with posted messages on game
# "rp" (avunder's avdrag.sh with this stream's env; panel at 800x600: Calle 444,116 / Avenida 444,134 / Bulevar 444,152,
# Forzar puente 559,133; BRIDGEPICK_AUTO answers the Bridge window).
M=<repo>
source $M/verify/mods_release_1210/work/env.sh rp rp.sc3
cd $T
MODE=$1; P0=$2; P1=$3
X0=${P0%,*}; Z0=${P0#*,}; X1=${P1%,*}; Z1=${P1#*,}
for i in 1 2; do py -3.12 -B roadover_drive.py cam $(( (X0+X1)/2 )),$(( (Z0+Z1)/2 )) 2 >/dev/null; done
py -3.12 -B roadover_drive.py tool road >/dev/null; sleep 0.5
case $MODE in 0) py -3.12 sc3io_cli.py click 444 116;; 1) py -3.12 sc3io_cli.py click 444 134;; 2) py -3.12 sc3io_cli.py click 444 152;; esac
sleep 0.4
[ "$4" != noforce ] && { py -3.12 sc3io_cli.py click 559 133; sleep 0.4; }
Q=$(py -3.12 -B -c "
import sys; sys.path.insert(0,'.'); import roadover_drive as R
a=R.px(($X0,$Z0)); b=R.px(($X1,$Z1)); print('%d,%d %d,%d'%(a[0],a[1],b[0],b[1]))")
echo "pixels $Q"
if [ "$4" = noforce ]; then py -3.12 -B netmod/fb_drive.py gzdrag $Q; else FB_OK=510,425 py -3.12 -B netmod/fb_drive.py gzdrag $Q --real-ask; fi
