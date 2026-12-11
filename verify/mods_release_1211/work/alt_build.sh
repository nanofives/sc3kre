#!/bin/bash
# alt_build.sh NAME "UNINSTALL..." "INSTALL..." : an optional-look stage source = hard-linked copy of stage/src after the
# 12-11 install (bridge_onepiece 0.5.1, avenue_bridge 0.5.0, deco 0.2.1, tunnel_twin 2.2.0, bridge_underpass_forms in), Brick Lane out, the replaced decorated package(s) uninstalled,
# the look package installed, Brick Lane back. netpack and bldimport write link-safe (temp + rename).
set -u
cd "$(dirname "$0")/../../.."
export PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
W=dev/rel1211/wt/re/tools; EX=$W/netmod/examples
N=$1; UN=$2; IN=$3; T=stage/alt1211/$N; L=verify/mods_release_1211/logs/alt_$N; mkdir -p $L stage/alt1211
[ -e $T ] && { echo "$T exists"; exit 1; }
echo "[$N] link $(date +%H:%M:%S)"; py -3.12 re/tools/netmod/link_tree.py stage/src $T > $L/link.log 2>&1 || { echo "[$N] link failed"; exit 1; }
py -3.12 $W/bldimport/bldimport.py restore --game $T > $L/restore.log 2>&1 || { echo "[$N] restore failed"; exit 1; }
for p in $UN; do
  echo "[$N] uninstall $p $(date +%H:%M:%S)"
  py -3.12 $W/netmod/netpack.py uninstall $p --tree $T > $L/uninst_$p.log 2>&1 || { echo "[$N] uninstall $p FAILED"; tail -3 $L/uninst_$p.log; exit 1; }
done
for p in $IN; do
  echo "[$N] install $p $(date +%H:%M:%S)"
  py -3.12 $W/netmod/netpack.py install $EX/$p --tree $T > $L/install_$p.log 2>&1 || { echo "[$N] install $p FAILED"; tail -3 $L/install_$p.log; exit 1; }
done
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game $T > $L/bldimport.log 2>&1 || { echo "[$N] bldimport failed"; exit 1; }
echo "[$N] DONE $(date +%H:%M:%S)"
