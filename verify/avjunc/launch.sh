#!/usr/bin/env bash
# start dev/avjunc's game on a city, wait for the load pass, unpause; prints the pid on the last line
cd "$(dirname "$0")/../.."
city=${1:-xsect_sandbox_clear.sc3}; shift || true
for kv in "$@"; do export "$kv"; done
LOG=dev/avjunc/inst/sc3netmod.log
out=$(PROYECTOS_TEST_SLOT=off pwsh -NoProfile -File re/scripts/sc3dev.ps1 run avjunc -City "$city" 2>&1 | tail -1)
pid=$(echo "$out" | sed -n 's/.*SC3U pid \([0-9]*\).*/\1/p')
sleep 5
until grep -q "avflow: load class pass" $LOG 2>/dev/null; do sleep 3; done
(cd dev/avjunc/wt/re/tools && py -3.12 -c "import sc3wait; sc3wait.run_after_load($pid, timeout=90)") >&2
echo $pid
