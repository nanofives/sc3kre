#!/usr/bin/env bash
# matrix.sh OUT [names...] - the mpstep timing matrix: free-running baselines and turn-engine runs, 2 games each,
# Frankfurt, 60 days, rate over +10..+60. Run it under one test slot:  test-slot bash re/tools/mpstep/matrix.sh <out>
# Paths derive from this file: the worktree is three levels up, its child folder (tree, inst) one more.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
WT="$(cd "$HERE/../../.." && pwd)"
CHILD="$(cd "$WT/.." && pwd)"
OUT="$1"; shift
# mphash agent + DLL (stream mphash): its worktree until merged, then re/tools/mphash in this tree
MPH="${MPHASH_DIR:-$WT/re/tools/mphash}"
MPHASH="--mphash-js $MPH/mphash.js --mphash-dll $MPH/bin/mphash.dll"
mkdir -p "$OUT"
declare -A RUN=(
  [free_s3]="--mode free --speed 3"
  [free_s4]="--mode free --speed 4"
  [free_s4_p10]="--mode free --speed 4 --period 10"
  [free_turbo]="--mode free --speed 4 --period 10 --ms-per-day 1"
  [t1_s4]="--turn 1 --speed 4"
  [t1_s4_p10]="--turn 1 --speed 4 --period 10"
  [t1_s4_p10_cr]="--turn 1 --speed 4 --period 10 --credit"
  [t7_s4]="--turn 7 --speed 4"
  [t7_s4_p10]="--turn 7 --speed 4 --period 10"
  [t7_s4_p10_cr]="--turn 7 --speed 4 --period 10 --credit"
  [t1_s3_p10]="--turn 1 --speed 3 --period 10"
  [t1_s3_p10_cr]="--turn 1 --speed 3 --period 10 --credit"
  [t7_s3]="--turn 7 --speed 3"
  [t7_s3_p10_cr]="--turn 7 --speed 3 --period 10 --credit"
  [t1_turbo]="--turn 1 --speed 4 --period 10 --ms-per-day 1"
  [t7_turbo]="--turn 7 --speed 4 --period 10 --ms-per-day 1"
  [w4_turbo]="--turn 1 --window 4 --speed 4 --period 10 --ms-per-day 1"
  # v2 (after matrix 1): marker pushed on the clock thread, 1 ms timer period, the mphash cost
  [free_turbo_p1]="--mode free --speed 4 --period 1 --ms-per-day 1"
  [t1_turbo_mc]="--turn 1 --speed 4 --period 10 --ms-per-day 1 --mark clock"
  [t1_turbo_mc_p1]="--turn 1 --speed 4 --period 1 --ms-per-day 1 --mark clock"
  [t7_turbo_mc_p1]="--turn 7 --speed 4 --period 1 --ms-per-day 1 --mark clock"
  [t1_s4_p10_cr_mc]="--turn 1 --speed 4 --period 10 --credit --mark clock"
  [t1_s3_p10_cr_mc]="--turn 1 --speed 3 --period 10 --credit --mark clock"
  [t1_turbo_mc_p1_hash]="--turn 1 --speed 4 --period 1 --ms-per-day 1 --mark clock --hash $MPHASH"
  [t7_turbo_mc_p1_hash]="--turn 7 --speed 4 --period 1 --ms-per-day 1 --mark clock --hash $MPHASH"
  [t1_s4_p10_cr_mc_hash]="--turn 1 --speed 4 --period 10 --credit --mark clock --hash $MPHASH"
)
ORDER="free_s3 free_s4 free_s4_p10 free_turbo t1_s4 t1_s4_p10 t1_s4_p10_cr t7_s4 t7_s4_p10 t7_s4_p10_cr t1_s3_p10 t1_s3_p10_cr t7_s3 t7_s3_p10_cr t1_turbo t7_turbo w4_turbo"
[ $# -gt 0 ] && ORDER="$*"
n=0; tot=$(echo $ORDER | wc -w)
for name in $ORDER; do
  n=$((n+1))
  days=63; case "$name" in t7*) days=63;; *) days=60;; esac
  py -3.12 "$HERE/lockstep.py" --tree "$CHILD/tree" --inst "$CHILD/inst" --city "Frankfurt, Germany.sc3" \
     --out "$OUT/$name" --days $days --rate-from 10 --timeout 900 ${RUN[$name]} > "$OUT/$name.log" 2>&1
  rc=$?
  line=$(grep -E "A RATE|compare" "$OUT/$name.log" | tr '\n' ' ')
  echo "[$n/$tot] $name $([ $rc = 0 ] && echo PASS || echo FAIL rc=$rc) $line"
done
