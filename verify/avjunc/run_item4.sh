#!/usr/bin/env bash
# avjunc item 4: one game per configuration, both shapes (crossing at 50,50; bend at 125,100), then the game is stopped.
#   bash verify/avjunc/run_item4.sh <tag> [ENV=VALUE ...]      run from MAIN
set -e
tag=$1; shift
cd "$(dirname "$0")/../.."
LOG=dev/avjunc/inst/sc3netmod.log
for kv in "$@"; do export "$kv"; done
out=$(PROYECTOS_TEST_SLOT=off pwsh -NoProfile -File re/scripts/sc3dev.ps1 run avjunc -City "xsect_sandbox_clear.sc3" 2>&1 | tail -1)
pid=$(echo "$out" | sed -n 's/.*SC3U pid \([0-9]*\).*/\1/p')
echo "[run] $tag game pid $pid"
sleep 5
until grep -q "avflow: load class pass" $LOG 2>/dev/null; do sleep 3; done
(cd dev/avjunc/wt/re/tools && py -3.12 -c "import sc3wait; sc3wait.run_after_load($pid, timeout=90)")
SC3_PID=$pid py -3.12 -u verify/avjunc/item4.py ${tag}_cross 2>&1 | grep -v "== grid"
SC3_PID=$pid py -3.12 -u verify/avjunc/item4.py ${tag}_bend --shape bend --ox 125 --oz 100 2>&1 | grep -v "== grid"
cp $LOG verify/avjunc/lab/${tag}_sc3netmod.log
taskkill //PID $pid //F
