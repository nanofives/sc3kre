#!/bin/bash
# start.sh TAG [CITY] [VAR=val ...] - start dev/rel1210/$TREE (default tree_c) windowed, mods from $INSTN (default
# inst_c), inside a test slot held until the game exits (hub off). Frame dumps to work/frames/TAG_. PID -> work/pid_TAG.
cd "$(dirname "$0")/../../.."
TAG=$1; CITY=${2:-}; shift; [ $# -gt 0 ] && shift
R=dev/rel1210; INST=$R/${INSTN:-inst_c}; W=verify/mods_release_1210/work
mkdir -p verify/mods_release_1210/logs/$TAG $W/frames
for f in $INST/*.log; do [ -e "$f" ] && mv "$f" verify/mods_release_1210/logs/$TAG/prev_$(basename $f); done
export SC3MODS_MULTI=1 SC3RESIZE_WINMEM=0 SC3MODS_DIR="$(cygpath -w $PWD/$INST)" SC3PERF_OVERLAY=1 SC3_SESSION=rel1210
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $PWD/$W/frames)/${TAG}_"
for kv in "$@"; do export "$kv"; done
T="$(cygpath -w $PWD/$R/${TREE:-tree_c})"
export T W TAG CITY
PROYECTOS_TEST_HUB=off test-slot bash -c '
pid=$(pwsh -NoProfile -File $W/launch.ps1 -Tree "$T" -City "$CITY" | tr -d "")
echo $pid > $W/pid_$TAG; echo "[start] $TAG pid $pid"
while tasklist //FI "PID eq $pid" //NH | grep -q SC3U; do sleep 5; done; echo "[exit] $TAG pid $pid"'
