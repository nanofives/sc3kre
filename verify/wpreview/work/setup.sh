#!/bin/bash
# setup.sh WIDTH(0 Calle,1 Avenida,2 Bulevar) FORCE(0|2): pick the Road tool, step TAB to the width, set the force mode
R=$(cd "$(dirname "$0")/../../.." && pwd); export SC3_PID=$(cat $R/dev/wpreview/last_pid)
RL=$R/dev/wpreview/inst/sc3resize.log
py -3.12 $R/re/tools/netmod/lb_probe.py tool 1 >/dev/null; sleep 1
want=Calle; [ "$1" = 1 ] && want=Avenida; [ "$1" = 2 ] && want=Bulevar
for i in 1 2 3; do cur=$(grep -a "ROADMENU> TAB: width\|width picked" $RL | tail -1 | sed 's/.*width \(picked: \)\?\([A-Za-z]*\).*/\2/'); [ -z "$cur" ] && cur=Calle
  [ "$cur" = "$want" ] && break; py -3.12 $R/verify/wpreview/work/tab.py 1; sleep 0.6; done
py -3.12 $R/verify/wpreview/work/wp_probe.py fmode $2 >/dev/null
echo "width $want force $2"
