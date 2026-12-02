#!/usr/bin/env bash
# mpa1_a1.sh <label> <city file in tree\Cities> [-Stock] - one A1 run (mpa1, 2026-12-02), run from MAIN.
# Load paused -> Neighbours map picture -> unpause, speed 3, deal watcher for $SECS s (autosave every 30 s when mods
# are on).
set -u
L=$1; CITY=$2; STOCK=${3:-}
OUT=verify/mpa1/$L; mkdir -p "$OUT"; SECS=${SECS:-110}
T=dev/mpa1/wt/re/tools
export SC3AUTOSAVE_SECONDS=30
pwsh -NoProfile -File re/scripts/sc3dev.ps1 run mpa1 -City "$CITY" $STOCK | tail -1
export SC3_PID=$(cat dev/mpa1/last_pid | tr -d '\r\n ')
echo "pid $SC3_PID"
for i in $(seq 1 60); do sleep 2; py -3.12 $T/sc3pause.py $SC3_PID >/dev/null; [ $? -eq 1 ] && break; done
sleep 4
io() { py -3.12 $T/sc3io_cli.py "$@"; }
grab() { py -3.12 $T/sc3io.py --grab "$OUT/$1.png" | tail -1; }
neigh() { io click 757 345; sleep 3; io click 717 252; sleep 4; }
grab load
neigh; grab neigh_load
io click 285 290; sleep 1.5; grab neigh_load_side3     # select Ciudad Test 3 / the bottom-right neighbour
io click 400 67; sleep 1.5
io click 520 558; sleep 2; io key 0x33; sleep 1
py -3.12 $T/mpa1_dealwatch.py --secs $SECS --every 10 --out "$OUT/deals.jsonl" > "$OUT/deals.stdout" 2>&1 &
W=$!
# (in-run dialog steps removed: posted flyout clicks miss while the sim runs)
wait $W
echo done
