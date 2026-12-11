#!/bin/bash
# rel1211: stage stage/release_1211 (label 2026-12-11), add the Bridge window pictures, compare with the LAN 12-10 manifest,
# then the two zip folders: stage/zip_1211 (main, from the 12-10 zip without extras/) and stage/zip_1211x/extras
# (the extras zip: bridge looks + add-on from stage/bridge_looks_1211 and stage/extras_1211, READMEs from this folder).
set -eu
cd "$(dirname "$0")/../../.."
V=verify/mods_release_1211; W=$V/work; LS=dev/rel1211/wt/re/scripts/lan_release
step() { echo "[$1/6] $2 $(date +%H:%M:%S)"; }
step 1 stage
py -3.12 $LS/stage_lan_release.py --game stage/src --bins stage/bins_1211 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1211 --label 2026-12-11 --community stage/community_1106 > $V/stage.log 2>&1
tail -3 $V/stage.log
step 2 bridgepick; py -3.12 verify/mods_release_1210/work/add_bridgepick.py stage/release_1211 stage/bridgepick_1211
step 3 "manifest compare vs LAN 12-10"
py -3.12 verify/mods_release_1208/work/mancmp.py stage/release/manifest.json stage/release_1211/manifest.json $V/manifest_compare_vs_lan1210.txt
head -3 $V/manifest_compare_vs_lan1210.txt
step 4 "zip sync (main)"
py -3.12 $LS/zip_sync.py sync --prev-zip stage/sc3mods_2026-12-10.zip --stage stage/release_1211 --dir stage/zip_1211 --game stage/src > $V/zipsync.log 2>&1
grep -E "^(changed|added|removed)" $V/zipsync.log
step 5 "extras folder out of the main zip folder, new extras zip folder"
rm -rf stage/zip_1211/extras
mkdir -p stage/zip_1211x/extras/bridge_looks
cp -al stage/bridge_looks_1211/. stage/zip_1211x/extras/bridge_looks/
cp $V/extras_readme.txt stage/zip_1211x/extras/bridge_looks/README.txt
mkdir -p stage/zip_1211x/extras/avenue_underpass_more
cp -al stage/extras_1211/avenue_underpass_more/. stage/zip_1211x/extras/avenue_underpass_more/
cp $V/extras_aumore_readme.txt stage/zip_1211x/extras/avenue_underpass_more/README.txt
echo "extras files: $(find stage/zip_1211x -type f | wc -l)"
step 6 README; py -3.12 $W/mkreadme.py
