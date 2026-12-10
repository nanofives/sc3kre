#!/bin/bash
# stock_load.sh TAG CITY: start tree_c with only sc3winonly.dll (the stock game in a window), CITY loaded from the command
# line, wait 75 s, window grab (sc3io, no focus), stop my PID.
cd "$(dirname "$0")/../../.."
W=verify/mods_release_1210/work
INSTN=inst_stock bash $W/start.sh $1 $2 SC3MODS_LIST=sc3winonly.dll &
for i in $(seq 1 60); do [ -s $W/pid_$1 ] && [ $W/pid_$1 -nt $W/stock_load.sh ] && break; sleep 2; done
pid=$(cat $W/pid_$1); echo "[$1] pid $pid"; sleep 75
tasklist //FI "PID eq $pid" | grep -q SC3U && echo "[$1] alive after 75 s" || echo "[$1] NOT RUNNING"
O="$(cygpath -w $PWD/verify/mods_release_1210/owner_shots/$1.png)"; SC3_PID=$pid py -3.12 dev/rel1210/wt/re/tools/roadover_drive.py shot "$O" 2>&1 | tail -1
ls dev/rel1210/inst_stock/
taskkill //PID $pid //F; wait
