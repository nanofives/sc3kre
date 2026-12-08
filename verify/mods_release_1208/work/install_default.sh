#!/bin/bash
# rel1208: default package set into stage/src. Tools from the rel1208 worktree (= main 863b205d), package dirs (with
# their gitignored art) from MAIN re/tools/netmod/examples.
set -u
cd <repo>
export PYTHONDONTWRITEBYTECODE=1
W=dev/rel1208/wt/re/tools
EX=re/tools/netmod/examples
V=verify/mods_release_1208/work
step() { echo "[$1/12] $2 $(date +%H:%M:%S)"; }
step 1 "hash stage/src before"; py -3.12 $V/hashtree.py stage/src $V/src_pre.txt
step 2 "bldimport restore (Brick Lane out before netpack writes)"; py -3.12 $W/bldimport/bldimport.py restore --game stage/src || exit 1
step 3 "uninstall avenue_bridge 0.3.0"; py -3.12 $W/netmod/netpack.py uninstall avenue_bridge --tree stage/src || exit 1
n=4
for p in avenue_bridge bridge_onepiece bridge_onepiece_rail bridge_deco_lamps bridge_deco_towers bridge_deco_statues bridge_deco_obelisks; do
  step $n "install $p"; py -3.12 $W/netmod/netpack.py install $EX/$p --tree stage/src > verify/mods_release_1208/logs/install_$p.log 2>&1
  rc=$?; echo "    exit $rc, ERROR lines $(grep -c -i 'error' verify/mods_release_1208/logs/install_$p.log)"; [ $rc = 0 ] || exit 1
  n=$((n+1))
done
step 11 "Brick Lane back: bldimport build + stylepack"
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game stage/src > verify/mods_release_1208/logs/bldimport.log 2>&1 || { echo bldimport failed; exit 1; }
py -3.12 $W/styles/stylepack.py from-bldimport stage/pack_src_1207/brick_lane --game stage/src --meta $W/styles/examples/brick_lane/style.json > verify/mods_release_1208/logs/stylepack.log 2>&1 || { echo stylepack failed; exit 1; }
step 12 "hash stage/src after"; py -3.12 $V/hashtree.py stage/src $V/src_post.txt
py -3.12 $V/hashdiff.py $V/src_pre.txt $V/src_post.txt
echo "done $(date +%H:%M:%S)"
