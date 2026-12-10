#!/bin/bash
# rel1210: package work in stage/src from the rel1210 worktree (main 3cc184f0). One remanifest rebuild for the
# packages already installed (their installed folder replaced by the worktree's, art included), then tunnel_twin 2.0.0
# and avenue_underpass 0.1.0 installed (one rebuild each). Brick Lane out before netpack writes, back after.
set -u
cd "$(dirname "$0")/../../.."
export PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
W=dev/rel1210/wt/re/tools
EX=$W/netmod/examples
V=verify/mods_release_1208/work
L=verify/mods_release_1210/logs
O=verify/mods_release_1210/work
UPD="diagonal_avenue bridge_onepiece avenue_bridge bridge_deco_lamps bridge_deco_towers bridge_deco_statues bridge_deco_obelisks bridge_underpass"
step() { echo "[$1/9] $2 $(date +%H:%M:%S)"; }
step 1 "overlay before: $(du -sb stage/src/mods/netmod/overlay | cut -f1) bytes"
step 2 "bldimport restore (Brick Lane out)"; py -3.12 $W/bldimport/bldimport.py restore --game stage/src > $L/bld_restore.log 2>&1 || { echo restore failed; exit 1; }
step 3 "tunnel_twin art (widetun_paint build)"; py -3.12 $W/netmod/widetun_paint.py build $EX/tunnel_twin > $L/widetun_build.log 2>&1 || { echo widetun failed; exit 1; }
step 4 "replace installed package folders with the worktree's (art included)"
for p in $UPD; do
  py -3.12 -c "import sys; sys.path.insert(0, r'$W/netmod'); import netpack; netpack._copy_pack(sys.argv[1], sys.argv[2])" $EX/$p stage/src/mods/netmod/packs/$p || { echo "copy $p failed"; exit 1; }
  echo "    $p: $(diff -rq $EX/$p stage/src/mods/netmod/packs/$p | wc -l) differences after copy"
done
step 5 "remanifest $UPD (one rebuild)"
args=""; for p in $UPD; do args="$args $EX/$p"; done
py -3.12 $W/netmod/netpack.py remanifest $args --tree stage/src > $L/remanifest.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/remanifest.log)"; [ $rc = 0 ] || exit 1
py -3.12 $V/hashtree.py stage/src $O/src_reman.txt
step 6 "install tunnel_twin 2.0.0"; py -3.12 $W/netmod/netpack.py install $EX/tunnel_twin --tree stage/src > $L/install_tunnel_twin.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/install_tunnel_twin.log)"; [ $rc = 0 ] || exit 1
step 7 "install avenue_underpass"; py -3.12 $W/netmod/netpack.py install $EX/avenue_underpass --tree stage/src > $L/install_avenue_underpass.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/install_avenue_underpass.log)"; [ $rc = 0 ] || exit 1
py -3.12 $V/hashtree.py stage/src $O/src_inst.txt
step 8 "Brick Lane back: bldimport build + stylepack"
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game stage/src > $L/bldimport.log 2>&1 || { echo bldimport failed; exit 1; }
py -3.12 $W/styles/stylepack.py from-bldimport stage/pack_src_1207/brick_lane --game stage/src --meta $W/styles/examples/brick_lane/style.json > $L/stylepack.log 2>&1 || { echo stylepack failed; exit 1; }
step 9 "hash stage/src after; overlay after: $(du -sb stage/src/mods/netmod/overlay | cut -f1) bytes"
py -3.12 $V/hashtree.py stage/src $O/src_post.txt
py -3.12 $V/hashdiff.py $O/src_pre.txt $O/src_post.txt --list > $O/src_diff.txt; head -1 $O/src_diff.txt
echo "done $(date +%H:%M:%S)"
