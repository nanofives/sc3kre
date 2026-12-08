#!/bin/bash
# start.sh TAG INST CITY [stock] [VAR=val ...] - start dev/rel1208/tree's game windowed (as sc3dev run), mods from INST
# (a folder under dev/rel1208), frame dumps to work/frames/TAG_. Moves INST's old logs to logs/TAG_prev first.
# Prints the PID and writes it to work/pid_TAG. CITY "" = main menu. Posted input only from here on.
cd <repo>
TAG=$1; INST=dev/rel1208/$2; CITY=$3; shift 3
STOCK=0; [ "${1:-}" = stock ] && { STOCK=1; shift; }
W=verify/mods_release_1208/work; mkdir -p $W/frames verify/mods_release_1208/logs/$TAG
for f in $INST/*.log; do [ -e "$f" ] && mv "$f" verify/mods_release_1208/logs/$TAG/prev_$(basename $f); done
export SC3MODS_MULTI=1 SC3RESIZE_WINMEM=0 SC3MODS_DIR="$(cygpath -w $PWD/$INST)"
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $PWD/$W/frames)/${TAG}_"
if [ $STOCK = 1 ]; then export SC3MODS_LIST=sc3winonly.dll; unset SC3RESIZE_FRAMEDUMP; fi
for kv in "$@"; do export "$kv"; done
T="$(cygpath -w $PWD/dev/rel1208/${TREE:-tree})"
if [ -n "$CITY" ]; then CPW=$(cygpath -w "$PWD/dev/rel1208/${TREE:-tree}/Cities/$CITY"); ARG="-ArgumentList '\"$CPW\"'"; else ARG=""; fi
pid=$(pwsh -NoProfile -Command "\$p = Start-Process -FilePath '$T\Apps\SC3U.exe' -WorkingDirectory '$T\Apps' $ARG -PassThru; \$p.Id")
echo $pid > $W/pid_$TAG
echo "[start] $TAG pid $pid inst $INST city '${CITY}' stock=$STOCK"
