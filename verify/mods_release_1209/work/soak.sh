#!/bin/bash
# soak.sh TAG CITY MINUTES - load CITY (a real copy in tree_c\Cities, no spaces), wait for the load in sc3netmod.log,
# speed 4 (posted key), MINUTES of alive checks every 30 s, Save (menu command 0x10009002) while running, reload
# through sc3mp's control file (the game's own Load), 60 s alive, shots (frame dumps), faults, stop (only my PID).
cd "$(dirname "$0")/../../.."
TAG=$1; CITY=$2; MIN=$3
W=verify/mods_release_1209/work; L=verify/mods_release_1209/logs/$TAG
INST=dev/rel1209/${INSTN:-inst_c}; CP="dev/rel1209/${TREE:-tree_c}/Cities/$CITY"
bash $W/start.sh $TAG "$CITY" &
for i in $(seq 1 60); do [ -s $W/pid_$TAG ] && [ $W/pid_$TAG -nt $W/start.sh ] && break; sleep 2; done
source $W/env.sh $TAG $CITY; pid=$SC3_PID; echo "[$TAG] pid $pid"
alive() { tasklist //FI "PID eq $pid" 2>/dev/null | grep -q SC3U; }
for i in $(seq 1 150); do grep -q "load pass" $INST/sc3netmod.log 2>/dev/null && break; alive || { echo "[$TAG] DIED during load"; exit 2; }; sleep 2; done
grep -q "load pass" $INST/sc3netmod.log || { echo "[$TAG] NO CITY LOADED"; taskkill //PID $pid //F; exit 3; }
sleep 20; echo "[$TAG] loaded $(date +%H:%M:%S): $(grep -m1 'load pass' $INST/sc3netmod.log | cut -c1-120)"
shot ${TAG}_0_loaded
py -3.12 -c "import sys,time;sys.path.insert(0,'dev/rel1209/wt/re/tools');import sc3io;h=sc3io.game_hwnd($pid);sc3io.key(h,0x50);time.sleep(1);sc3io.key(h,0x34)"; sleep 3
[ -n "${SOAK_PRE:-}" ] && { echo "[$TAG] pre: $SOAK_PRE"; bash -c "$SOAK_PRE"; }
shot ${TAG}_0b_running
n=$((MIN*2)); ok=0
for i in $(seq 1 $n); do sleep 30; if alive; then ok=$((ok+1)); else echo "[$TAG] DIED at check $i"; break; fi; echo "[$i/$n] $TAG alive"; done
echo "[$TAG] alive $ok of $n"
shot ${TAG}_1_soaked
m0=$(stat -c %Y "$CP"); s0=$(stat -c %s "$CP")
$NP cmd 0x10009002 2>&1 | tail -1
for i in $(seq 1 60); do [ "$(stat -c %Y "$CP")" != "$m0" ] && break; sleep 2; done; sleep 6
echo "[$TAG] save: $s0 -> $(stat -c %s "$CP") bytes, mtime changed: $([ "$(stat -c %Y "$CP")" != "$m0" ] && echo yes || echo NO)"
cp "$CP" "$L/saved_$CITY"
echo "load $(cygpath -w $PWD/$CP)" > $INST/sc3mp_ctl_$pid.txt
for i in $(seq 1 60); do grep -q "CTL> load" $INST/sc3mp.log 2>/dev/null && break; sleep 2; done; sleep 45
grep -A2 "CTL> load" $INST/sc3mp.log | tail -3 | cut -c1-200
echo "[$TAG] load passes after reload: $(grep -c 'load pass' $INST/sc3netmod.log) (1 set per load)"
py -3.12 -c "import sys;sys.path.insert(0,'dev/rel1209/wt/re/tools');import sc3io;sc3io.key(sc3io.game_hwnd($pid),0x34)"; sleep 2
ok2=0; for i in 1 2; do sleep 30; alive && ok2=$((ok2+1)); done; echo "[$TAG] after reload alive $ok2 of 2"
shot ${TAG}_2_reloaded
alive && taskkill //PID $pid //F > /dev/null && echo "[$TAG] stopped $pid"
sleep 3; cp $INST/*.log $L/ 2>/dev/null
echo "[$TAG] VEH FAULT lines: $(grep -c 'VEH FAULT' $L/sc3resize.log)"; grep -o 'VEH FAULT \*\*\* code=0x[0-9A-F]* at [^ ]*' $L/sc3resize.log | sed 's/VEH FAULT \*\*\* //' | sort | uniq -c | sort -rn | head -5
echo "[$TAG] REFUSE/FAILED/threw lines: $(cat $L/*.log | grep -c -E 'REFUSE|FAILED|threw')"
wait
