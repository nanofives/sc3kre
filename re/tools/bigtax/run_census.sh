#!/bin/bash
# run_census.sh <name> <label> <city> <months> [sc3dev run args] -- launch a dev-tree game, unpause + speed 4
# (stall_run.py), attach valve_census.py (or $PROBE) once the sim runs, kill our own PID at the end. Run from MAIN (Simcity).
name=$1; label=$2; city=$3; months=$4; shift 4
here=dev/$name/wt/re/tools
out=verify/$name/$label; mkdir -p "$out"
pwsh -NoProfile -File re/scripts/sc3dev.ps1 run "$name" -City "$city" "$@" > "$out/launch.txt" 2>&1
pid=$(grep -o 'pid [0-9]*' "$out/launch.txt" | tail -1 | awk '{print $2}')
[ -z "$pid" ] && pid=$(cat dev/$name/last_pid | tr -d '\r\n ')
echo "pid $pid" | tee -a "$out/launch.txt"
py -3.12 $here/mpstall/stall_run.py --pid "$pid" --days $((months*31+40)) --unpause --stall-s 300 --timeout 3000 --log "$out/run.jsonl" > "$out/stall.txt" 2>&1 &
sp=$!
# wait until the city is loaded and the date has moved (stall_run day offset > 0)
for i in $(seq 1 240); do
  sleep 5
  d=$(tail -1 "$out/run.jsonl" 2>/dev/null | py -3.12 -c "import sys,json;print(json.loads(sys.stdin.read() or '{}').get('day',0) or 0)" 2>/dev/null)
  [ "${d:-0}" -gt 0 ] && break
done
st=$(py -3.12 re/tools/sc3pause.py "$pid")
echo "attach after $((i*5)) s: $st"
if [ -n "$PROBE" ]; then   # PROBE="<command>": any probe that reads SC3_PID, run from MAIN instead of the census
  SC3_PID=$pid eval "$PROBE"
else
  py -3.12 $here/bigtax/valve_census.py --pid "$pid" --months "$months" --log "$out/census.jsonl"
fi
taskkill //PID "$pid" //F
wait $sp
echo "done $label pid $pid"
