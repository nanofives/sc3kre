#!/bin/bash
# rel1209: highway_fork 1.0.0 + bridge_underpass 0.4.0 into stage/src. Tools and package dirs (with their gitignored art)
# from the rel1209 worktree (= main 63437c23).
set -u
cd "$(dirname "$0")/../../.."
export PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
W=dev/rel1209/wt/re/tools
EX=$W/netmod/examples
V=verify/mods_release_1208/work
L=verify/mods_release_1209/logs
O=verify/mods_release_1209/work
step() { echo "[$1/9] $2 $(date +%H:%M:%S)"; }
step 1 "hash stage/src before"; py -3.12 $V/hashtree.py stage/src $O/src_pre.txt
step 2 "bldimport restore (Brick Lane out before netpack writes)"; py -3.12 $W/bldimport/bldimport.py restore --game stage/src > $L/bld_restore.log 2>&1 || { echo restore failed; exit 1; }
step 3 "install highway_fork"; py -3.12 $W/netmod/netpack.py install $EX/highway_fork --tree stage/src > $L/install_highway_fork.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/install_highway_fork.log)"; [ $rc = 0 ] || exit 1
step 4 "uninstall bridge_underpass 0.3.0"; py -3.12 $W/netmod/netpack.py uninstall bridge_underpass --tree stage/src > $L/uninstall_underpass.log 2>&1 || { echo uninstall failed; exit 1; }
step 5 "install bridge_underpass 0.4.0"; py -3.12 $W/netmod/netpack.py install $EX/bridge_underpass --tree stage/src > $L/install_bridge_underpass.log 2>&1; rc=$?
echo "    exit $rc, ERROR lines $(grep -c -i 'error' $L/install_bridge_underpass.log)"; [ $rc = 0 ] || exit 1
step 6 "hash after install"; py -3.12 $V/hashtree.py stage/src $O/src_inst.txt
step 7 "remanifest bridge_underpass highway_fork (must change nothing)"; py -3.12 $W/netmod/netpack.py remanifest $EX/bridge_underpass $EX/highway_fork --tree stage/src > $L/remanifest.log 2>&1 || { echo remanifest failed; exit 1; }
py -3.12 $V/hashtree.py stage/src $O/src_reman.txt; echo "    remanifest vs install:"; py -3.12 $V/hashdiff.py $O/src_inst.txt $O/src_reman.txt --list | head -20
step 8 "Brick Lane back: bldimport build + stylepack"
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game stage/src > $L/bldimport.log 2>&1 || { echo bldimport failed; exit 1; }
py -3.12 $W/styles/stylepack.py from-bldimport stage/pack_src_1207/brick_lane --game stage/src --meta $W/styles/examples/brick_lane/style.json > $L/stylepack.log 2>&1 || { echo stylepack failed; exit 1; }
step 9 "hash stage/src after"; py -3.12 $V/hashtree.py stage/src $O/src_post.txt
py -3.12 $V/hashdiff.py $O/src_pre.txt $O/src_post.txt --list > $O/src_diff.txt; head -1 $O/src_diff.txt
echo "done $(date +%H:%M:%S)"
