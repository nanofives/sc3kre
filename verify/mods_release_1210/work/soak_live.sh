#!/bin/bash
# soak_live.sh TAG CITY MINUTES - on the game already started by start.sh TAG (CITY loaded, a real copy in tree_c\Cities):
# speed 4 (posted key), MINUTES of alive checks every 30 s, Save (menu command 0x10009002), reload through sc3mp's control
# file (the game's own Load), 60 s alive, portal check, shot. Leaves the game running (the caller stops its PID).
cd "$(dirname "$0")/../../.."
TAG=$1; CITY=$2; MIN=$3
W=verify/mods_release_1210/work; L=verify/mods_release_1210/logs/$TAG; mkdir -p $L
INST=dev/rel1210/${INSTN:-inst_c}; CP="dev/rel1210/${TREE:-tree_c}/Cities/$CITY"
source $W/env.sh $TAG $CITY; pid=$SC3_PID; echo "[$TAG] pid $pid"
alive() { tasklist //FI "PID eq $pid" 2>/dev/null | grep -q SC3U; }
py -3.12 -c "import sys,time;sys.path.insert(0,'dev/rel1210/wt/re/tools');import sc3io;h=sc3io.game_hwnd($pid);sc3io.key(h,0x34)"; sleep 3
n=$((MIN*2)); ok=0
for i in $(seq 1 $n); do sleep 30; if alive; then ok=$((ok+1)); else echo "[$TAG] DIED at check $i"; exit 1; fi; echo "[$i/$n] $TAG alive"; done
echo "[$TAG] alive $ok of $n"
m0=$(stat -c %Y "$CP"); s0=$(stat -c %s "$CP")
$NP cmd 0x10009002 2>&1 | tail -1
for i in $(seq 1 60); do [ "$(stat -c %Y "$CP")" != "$m0" ] && break; sleep 2; done; sleep 6
echo "[$TAG] save: $s0 -> $(stat -c %s "$CP") bytes, mtime changed: $([ "$(stat -c %Y "$CP")" != "$m0" ] && echo yes || echo NO)"
cp "$CP" "$L/saved_$CITY"
c0=$(grep -c "CTL> load" $INST/sc3mp.log 2>/dev/null)
echo "load $(cygpath -w $PWD/$CP)" > $INST/sc3mp_ctl_$pid.txt
for i in $(seq 1 60); do [ "$(grep -c 'CTL> load' $INST/sc3mp.log 2>/dev/null)" -gt "$c0" ] && break; sleep 2; done; sleep 45
grep -A2 "CTL> load" $INST/sc3mp.log | tail -3 | cut -c1-200
grep "variant tiles restored\|twt: load pass" $INST/sc3netmod.log | tail -2
py -3.12 -c "import sys;sys.path.insert(0,'dev/rel1210/wt/re/tools');import sc3io;sc3io.key(sc3io.game_hwnd($pid),0x34)"; sleep 2
ok2=0; for i in 1 2; do sleep 30; alive && ok2=$((ok2+1)); done; echo "[$TAG] after reload alive $ok2 of 2"
