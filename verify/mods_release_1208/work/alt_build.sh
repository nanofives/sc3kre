#!/bin/bash
# alt_build.sh NAME PKG... : an alternative stage source = backup (pre-install) + the common prefix
# (avenue_bridge 0.4.0, bridge_onepiece, bridge_onepiece_rail) + PKG... in that order + Brick Lane again.
# Hard-linked copy of stage/src_backup_rel1208 (a real copy, linked to nothing else). netpack and bldimport write
# link-safe (temp + rename). stylepack is not run (mods/styles unchanged).
set -u
cd <repo>
export PYTHONDONTWRITEBYTECODE=1
W=dev/rel1208/wt/re/tools; EX=re/tools/netmod/examples
N=$1; shift; T=stage/alt1208/$N; L=verify/mods_release_1208/logs/alt_$N; mkdir -p $L stage/alt1208
[ -e $T ] && { echo "$T exists"; exit 1; }
echo "[$N] link $(date +%H:%M:%S)"; py -3.12 re/tools/netmod/link_tree.py stage/src_backup_rel1208 $T > $L/link.log 2>&1 || exit 1
py -3.12 $W/bldimport/bldimport.py restore --game $T > $L/restore.log 2>&1 || { echo "[$N] restore failed"; exit 1; }
py -3.12 $W/netmod/netpack.py uninstall avenue_bridge --tree $T > $L/uninst_avb.log 2>&1 || { echo "[$N] uninstall failed"; exit 1; }
for p in avenue_bridge bridge_onepiece bridge_onepiece_rail "$@"; do
  echo "[$N] install $p $(date +%H:%M:%S)"
  py -3.12 $W/netmod/netpack.py install $EX/$p --tree $T > $L/install_$p.log 2>&1 || { echo "[$N] install $p FAILED"; tail -3 $L/install_$p.log; exit 1; }
done
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game $T > $L/bldimport.log 2>&1 || { echo "[$N] bldimport failed"; exit 1; }
echo "[$N] DONE $(date +%H:%M:%S)"
