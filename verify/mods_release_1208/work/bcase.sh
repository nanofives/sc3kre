#!/bin/bash
# bcase.sh NAME MODE X0,Z0 X1,Z1 CAMX,CAMZ [PRESS_DX,DY] [CELLBOX x0,z0,x1,z1]
# Road tool, panel mode by posted TAB (Calle/Avenida/Bulevar), drag X0,Z0 -> X1,Z1 (press offset for an avenue's side),
# answer Si on the bridge question, Escape, cells read back (np_drive, read only), frame-dump shots.
cd <repo>
W=verify/mods_release_1208/work; source $W/env.sh road R8_Roadless.sc3
NAME=$1; MODE=$2; P0=$3; P1=$4; CAM=$5; OFF=${6:-0,0}; BOX=${7:-}
LOG=dev/rel1208/inst/sc3resize.log
$RD cam $CAM ${ZOOM:-2} >/dev/null; $RD tool road >/dev/null; sleep 0.5
want=Calle; [ $MODE = avenue ] && want=Avenida; [ $MODE = boulevard ] && want=Bulevar
for i in 1 2 3; do cur=$(grep "ROADMENU> TAB: width" $LOG | tail -1 | sed 's/.*width \([A-Za-z]*\).*/\1/'); [ -z "$cur" ] && cur=Calle
  [ "$cur" = "$want" ] && break; py -3.12 re/tools/roadmenu_drive.py tab 1 >/dev/null; sleep 0.8; done
n0=$(wc -l < $LOG)
py -3.12 re/tools/roadmenu_drive.py press $P0 $P1 $OFF >/dev/null; sleep 0.8; shot ${NAME}_hold >/dev/null
P1X=$(echo $P1 | cut -d, -f1); P1Z=$(echo $P1 | cut -d, -f2)
$RD release $P1 >/dev/null; sleep 3; shot ${NAME}_ask >/dev/null
$CLI click 441 357 >/dev/null; sleep 6
$RD key 0x1B >/dev/null; sleep 1; shot ${NAME}_built >/dev/null
echo "== $NAME ($MODE $P0 -> $P1):"; tail -n +$n0 $LOG | grep -E "ROADMENU>.*(built|refused|question|drag \(|rows)" | cut -c1-200 | tail -6
tail -n 400 dev/rel1208/inst/sc3netmod.log | grep -E "spb:|abt|forcebridge|AVB|BVB" | tail -4 | cut -c1-200
[ -n "$BOX" ] && $NP cells $BOX > $W/cells_$NAME.txt 2>&1 && py -3.12 $W/cellcount.py $W/cells_$NAME.txt
exit 0
<<'PY'
import sys, re, collections
t = open(sys.argv[1]).read(); ids = [int(x) for x in re.findall(r'\b(\d{2,5})\.\d\b', t)] or [int(x) for x in re.findall(r'"id":\s*(\d+)', t)]
c = collections.Counter('deco 32000-32799' if 32000 <= i < 32800 else 'rail1p 32800+' if 32800 <= i < 33000 else 'onepiece 31000-31199' if 31000 <= i < 31200 else 'mat 31200-31799' if 31200 <= i < 31800 else 'viaduct 31800+' if 31800 <= i < 32000 else 'ABT 33600+' if 33600 <= i < 33800 else 'avenue 20000-30999' if 20000 <= i < 31000 else 'stock <20000' for i in ids)
print('   cells by id range:', dict(c))
PY
