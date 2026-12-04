#!/bin/bash
# run_plain.sh <name> <label> <city> <days> [-Stock] -- launch a plain dev-tree game (no Frida) and watch it past <days>.
# Leaves the game running on STALL (for inspection), kills its own PID otherwise. Run from MAIN (Simcity).
name=$1; label=$2; city=$3; days=$4; shift 4
out=verify/$name/$label; mkdir -p "$out"
pwsh -NoProfile -File re/scripts/sc3dev.ps1 run "$name" -City "$city" "$@" > "$out/launch.txt" 2>&1
pid=$(cat dev/$name/last_pid | tr -d '\r\n ')
echo "pid $pid" | tee -a "$out/launch.txt"
py -3.12 dev/$name/wt/re/tools/mpstall/stall_run.py --pid "$pid" --days "$days" --unpause --log "$out/run.jsonl" ${STALL_ARGS}
rc=$?
if [ $rc -eq 0 ]; then taskkill //PID "$pid" //F; fi
echo "rc $rc pid $pid"
