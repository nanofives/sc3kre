#!/bin/bash
# addon_apply.sh TREE NAME|back : the README steps on TREE (a test tree with a REAL copy of mods\netmod). NAME = an optional
# bridge look (stage/zip_1211x/extras/bridge_looks/NAME) or "avenue_underpass_more" (stage/zip_1211x/extras/...), or "back"
# (the zip's own mods folder). Step 2 deletes mods\netmod\overlay\Apps\Res\Sprites\4E3D*_netpack.DAT,
# mods\netmod\tables\bridge_*.txt, mods\netmod\tables\avenue_underpass_more.txt and ROAD_GRND_Bridges.txt.
# Source folder: $ZIPDIR (default stage/zip_1211x).
set -u
cd "$(dirname "$0")/../../.."
T=$1; L=$2; N=$T/mods/netmod; Z=${ZIPDIR:-stage/zip_1211x}
n=0; for f in $N/overlay/Apps/Res/Sprites/4E3D*_netpack.DAT $N/tables/bridge_*.txt $N/tables/avenue_underpass_more.txt $N/overlay/Apps/Res/TilingRules/ROAD_GRND_Bridges.txt; do [ -e "$f" ] && rm -f "$f" && n=$((n+1)); done
echo "deleted $n file(s)"
case $L in back) S=stage/zip_1211/mods;; avenue_underpass_more) S=$Z/extras/avenue_underpass_more/mods;; *) S=$Z/extras/bridge_looks/$L/mods;; esac
cp -r $S/. $T/mods/; echo "copied $(find $S -type f | wc -l) file(s) from $S"
