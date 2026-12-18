#!/bin/bash
# run1.sh TAG SECONDS: launch tree_b's game on the 12-18 save inside the slot, keep the slot while it runs, stop only that pid
cd "$(dirname "$0")/../../.."
pid=$(py -3.12 verify/mods_release_1218b/work/smk.py launch $1 rel1218_treemix_new.sc3 | tail -1)
echo "[run1] $1 pid $pid"
echo $pid > dev/rel1218b/last_pid
for i in $(seq 1 $(( $2 / 10 ))); do sleep 10; echo "[run1] $1 $((i*10)) s"; done
py -3.12 verify/mods_release_1218b/work/smk.py kill $pid
