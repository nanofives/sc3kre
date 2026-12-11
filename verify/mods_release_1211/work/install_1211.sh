#!/bin/bash
# rel1211: package work in stage/src from the rel1211 worktree (main 4449ae6e). The installed folders of the updated
# packages are replaced by the worktree's (art included) and ONE remanifest rebuilds the outputs; then
# bridge_underpass_forms (new, main zip by owner decision) is installed. Brick Lane out before netpack writes, back after.
set -u
cd "$(dirname "$0")/../../.."
export PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
W=dev/rel1211/wt/re/tools
EX=$W/netmod/examples
V=verify/mods_release_1208/work
L=verify/mods_release_1211/logs
O=verify/mods_release_1211/work
UPD="bridge_onepiece avenue_bridge bridge_deco_lamps bridge_deco_towers bridge_deco_statues bridge_deco_obelisks tunnel_twin"
step() { echo "[$1/8] $2 $(date +%H:%M:%S)"; }
step 1 "overlay before: $(du -sb stage/src/mods/netmod/overlay | cut -f1) bytes"
step 2 "bldimport restore (Brick Lane out)"; py -3.12 $W/bldimport/bldimport.py restore --game stage/src > $L/bld_restore.log 2>&1 || { echo restore failed; exit 1; }
step 3 "replace installed package folders with the worktree's (art included)"
for p in $UPD; do
  py -3.12 -c "import sys; sys.path.insert(0, r'$W/netmod'); import netpack; netpack._copy_pack(sys.argv[1], sys.argv[2])" $EX/$p stage/src/mods/netmod/packs/$p || { echo "copy $p failed"; exit 1; }
  echo "    $p: $(diff -rq $EX/$p stage/src/mods/netmod/packs/$p | wc -l) differences after copy"
done
step 4 "remanifest $UPD (one rebuild)"
args=""; for p in $UPD; do args="$args $EX/$p"; done
py -3.12 $W/netmod/netpack.py remanifest $args --tree stage/src > $L/remanifest.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/remanifest.log)"; [ $rc = 0 ] || exit 1
py -3.12 $V/hashtree.py stage/src $O/src_reman.txt
step 5 "install bridge_underpass_forms 0.1.0"; py -3.12 $W/netmod/netpack.py install $EX/bridge_underpass_forms --tree stage/src > $L/install_bridge_underpass_forms.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/install_bridge_underpass_forms.log)"; [ $rc = 0 ] || exit 1
py -3.12 $V/hashtree.py stage/src $O/src_inst.txt
step 6 "Brick Lane back: bldimport build + stylepack"
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game stage/src > $L/bldimport.log 2>&1 || { echo bldimport failed; exit 1; }
py -3.12 $W/styles/stylepack.py from-bldimport stage/pack_src_1207/brick_lane --game stage/src --meta $W/styles/examples/brick_lane/style.json > $L/stylepack.log 2>&1 || { echo stylepack failed; exit 1; }
step 7 "hash stage/src after; overlay after: $(du -sb stage/src/mods/netmod/overlay | cut -f1) bytes"
py -3.12 $V/hashtree.py stage/src $O/src_post.txt
py -3.12 $V/hashdiff.py $O/src_pre.txt $O/src_post.txt --list > $O/src_diff.txt; head -1 $O/src_diff.txt
step 8 "ledger versions"
py -3.12 -c "import json; l=json.load(open('stage/src/mods/netmod/ledger.json')); print(len(l['packs']), 'packages'); [print('   ', p['name'], p.get('version')) for p in l['packs']]"
echo "done $(date +%H:%M:%S)"
