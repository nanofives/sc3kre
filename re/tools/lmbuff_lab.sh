#!/usr/bin/env bash
# lmbuff_lab.sh - one in-game check for sc3resize LMBUFF (child lmbuff, round 2026-12-01b). Posted input and Frida only.
#   bash re/tools/lmbuff_lab.sh TAG CITY [ENV=V ...]
# Starts dev\lmbuff\tree with dataview_lab.py (windowed 1600x900): unpause, speed 4, 70 s of sim with the valve probe on
# the buff types 18111..18195, then Ver datos views 1 (aura), 2 (crime), 6 (land value), 7 (pollution). Then, while the
# game still runs, LMBUFF_LAB_AFTER (a bash snippet, $PID set) runs, then the game (its own PID only) is stopped.
# Output MAIN\verify\lmbuff\runs\<TAG>\ (resize.log, fd\*.png, valves.json, sc3mods.log copy).
set -u
TAG=$1; CITY=$2; shift 2
WT=$(cd "$(dirname "$0")/../.." && pwd); DEV=$(cd "$WT/.." && pwd); MAIN=$(cd "$DEV/../.." && pwd)
OUT=$MAIN/verify/lmbuff/runs
ENVS=(); for kv in "$@"; do ENVS+=(--env "$kv"); done
STEPS=(--step p:vk50 --step s:vk34)
for i in 1 2 3 4 5 6; do STEPS+=(--step w$i:-); done
for v in 1 2 6 7; do STEPS+=(--step v$v:view$v); done
mkdir -p "$OUT/$TAG"
LOG=$OUT/$TAG.out
py -3.12 "$WT/re/tools/dataview_lab.py" --tag "$TAG" --city "$CITY" --size 1600x900 --wait 12 --tree "$DEV/tree" \
    --inst "$DEV/inst" --out "$OUT" "${ENVS[@]}" "${STEPS[@]}" --keep > "$LOG" 2>&1 &
LAB=$!
for i in $(seq 1 240); do grep -qE "s OK|FAIL|Traceback" "$LOG" 2>/dev/null && break; sleep 2; done
PID=$(grep -o "launch pid [0-9]*" "$LOG" | grep -o "[0-9]*$")
echo "[1/4] $TAG pid $PID $(grep -E 's OK|FAIL' "$LOG" | tail -1)"
if grep -q "s OK" "$LOG"; then
  py -3.12 "$WT/re/tools/lmbuff_valve_probe.py" "$PID" 60 "$OUT/$TAG/valves.json" --type 18111:18195 2>&1 | head -3
fi
wait $LAB
echo "[2/4] views: $(grep -cE '^\[[0-9]+/[0-9]+\] v[0-9]+ OK' "$LOG") of 4"
export PID SC3_PID=$PID
if [ -n "${LMBUFF_LAB_AFTER:-}" ]; then echo "[3/4] after: $LMBUFF_LAB_AFTER"; eval "$LMBUFF_LAB_AFTER"; else echo "[3/4] after: none"; fi
cp "$DEV/inst/sc3mods.log" "$OUT/$TAG/sc3mods.log" 2>/dev/null
if [ -n "$PID" ] && tasklist //FI "PID eq $PID" 2>/dev/null | grep -qi sc3u; then taskkill //PID "$PID" //F > /dev/null; fi
echo "[4/4] $TAG done: $(grep -E 'LMBUFF>' "$OUT/$TAG/resize.log" | head -3 | tr '\n' ' ')"
