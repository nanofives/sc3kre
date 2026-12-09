#!/bin/bash
# start.sh TAG [CITY] [VAR=val ...] - start dev/rel1208b/tree_b windowed, mods from inst_b, inside a test slot that is
# held until the game exits. Frame dumps to work/frames/TAG_. PID -> work/pid_TAG. Posted input only.
cd <repo>
TAG=$1; CITY=${2:-}; shift; [ $# -gt 0 ] && shift
R=dev/rel1208b; INST=$R/${INSTN:-inst_b}; W=verify/mods_release_1208b/work
mkdir -p verify/mods_release_1208b/logs/$TAG
for f in $INST/*.log; do [ -e "$f" ] && mv "$f" verify/mods_release_1208b/logs/$TAG/prev_$(basename $f); done
export SC3MODS_MULTI=1 SC3RESIZE_WINMEM=0 SC3MODS_DIR="$(cygpath -w $PWD/$INST)" SC3PERF_OVERLAY=1
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $PWD/$W/frames)/${TAG}_" SC3RESIZE_MENULBL_LOG=2 SC3RESIZE_MENUSCALE_DUMP="$(cygpath -w $PWD/$W/frames)\ms_${TAG}_"
for kv in "$@"; do export "$kv"; done
T="$(cygpath -w $PWD/$R/${TREE:-tree_b})"
if [ -n "$CITY" ]; then CPW=$(cygpath -w "$PWD/$R/${TREE:-tree_b}/Cities/$CITY"); ARG="-ArgumentList '\"$CPW\"'"; else ARG=""; fi
export T ARG W TAG
PROYECTOS_TEST_HUB=off test-slot bash -c '
pid=$(pwsh -NoProfile -Command "\$p = Start-Process -FilePath \"$T\Apps\SC3U.exe\" -WorkingDirectory \"$T\Apps\" '"$ARG"' -PassThru; \$p.Id")
echo $pid > $W/pid_$TAG; echo "[start] $TAG pid $pid"
while tasklist //FI "PID eq $pid" //NH | grep -q SC3U; do sleep 5; done; echo "[exit] $TAG pid $pid"'
