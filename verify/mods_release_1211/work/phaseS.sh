#!/bin/bash
# rel1211 smoke S: saves made with this release in the stock game (sc3winonly.dll only): alive after 75 s + window grab.
cd "$(dirname "$0")"
O="py -3.12 -u smk.py"; T=../../../dev/rel1211/wt/re/tools; SH=$(cygpath -w $PWD/../owner_shots)
for c in owl_lab rp; do
  A=$(INSTN=inst_stock $O launch stk_$c $c.sc3 SC3MODS_LIST=sc3winonly.dll); echo "[stock] $c pid $A"
  sleep 75; tasklist //FI "PID eq $A" //NH | grep -q SC3U && echo "    alive after 75 s" || echo "    NOT RUNNING"
  SC3_PID=$A py -3.12 $T/roadover_drive.py shot "$SH\stock_$c.png" 2>&1 | tail -1
  $O kill $A; sleep 3
done
grep -a "mod(s) loaded" ../../../dev/rel1211/inst_stock/sc3mods.log | tail -2 | cut -c1-120
