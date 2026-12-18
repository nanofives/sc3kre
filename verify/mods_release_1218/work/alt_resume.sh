#!/bin/bash
# alt_resume.sh NAME "INSTALL...": finish an alt tree whose install step failed (art was missing in the worktree):
# the tree is already linked, Brick Lane out and the uninstalls done; install the look package(s), Brick Lane back.
set -u
cd "$(dirname "$0")/../../.."
export PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
W=dev/rel1218/wt/re/tools; EX=$W/netmod/examples
N=$1; IN=$2; T=stage/alt1218/$N; L=verify/mods_release_1218/logs/alt_$N
for p in $IN; do
  echo "[$N] install $p $(date +%H:%M:%S)"
  py -3.12 $W/netmod/netpack.py install $EX/$p --tree $T > $L/install_$p.log 2>&1 || { echo "[$N] install $p FAILED"; tail -3 $L/install_$p.log; exit 1; }
done
py -3.12 $W/bldimport/bldimport.py build stage/pack_src_1207/brick_lane --game $T > $L/bldimport.log 2>&1 || { echo "[$N] bldimport failed"; exit 1; }
echo "[$N] DONE $(date +%H:%M:%S)"
