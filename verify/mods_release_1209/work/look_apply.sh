#!/bin/bash
# look_apply.sh TREE LOOK|back : the README steps 2 and 3 on TREE (a test tree with a REAL copy of mods\netmod):
# delete the 4E3D00*_netpack.DAT containers, the bridge_*.txt tables and ROAD_GRND_Bridges.txt, then copy
# stage/zip_1209/extras/bridge_looks/LOOK/mods over TREE (or, for "back", the zip folder's own mods folder).
set -u
cd "$(dirname "$0")/../../.."
T=$1; L=$2; N=$T/mods/netmod
n=0; for f in $N/overlay/Apps/Res/Sprites/4E3D00*_netpack.DAT $N/tables/bridge_*.txt $N/overlay/Apps/Res/TilingRules/ROAD_GRND_Bridges.txt; do [ -e "$f" ] && rm -f "$f" && n=$((n+1)); done
echo "deleted $n file(s)"
if [ "$L" = back ]; then S=stage/zip_1209/mods; else S=stage/zip_1209/extras/bridge_looks/$L/mods; fi
cp -r $S/. $T/mods/; echo "copied $(find $S -type f | wc -l) file(s) from $S"
