#!/bin/bash
# usage: exp_city.sh <tag> "<compat layers or empty>"   (2.0.0.3 exe, no wrapper)
# Loads Berlin in dev/blitzfix/tree with those HKCU layers on the tree's own exe path, stretches the window to
# 1600x1000 (Auto HUD scale enlarges the HUD there), PrintWindow shot, HUD scale + Blt log lines. Logs into logs/<tag>.
set -u
M=$(cd "$(dirname "$0")/../.." && pwd); D=$M/dev/blitzfix; A=$D/tree/Apps; V=$M/verify/blitzfix; O=$V/logs/$1; mkdir -p $O
EXE=$(cygpath -w $A/SC3U.exe)
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $O)\fd_"   # frame as presented (needs the Blt hook)
rm -f $D/inst/*.log; rm -f $A/SC3U.exe; cp $A/SC3U_0003.exe $A/SC3U.exe
pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE" -Value "$2" | tee $O/layers.txt
out=$(PROYECTOS_TEST_SLOT=off timeout 120 pwsh -NoProfile -File $M/re/scripts/sc3dev.ps1 run blitzfix -City "Berlin, Germany.sc3" 2>&1 | tail -1); echo "$out"
pid=$(echo "$out" | sed -n 's/.*pid \([0-9]*\).*/\1/p'); echo "pid=$pid"
[ -z "$pid" ] && { echo "NO PID"; pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"; exit 1; }
timeout 180 bash -c "until grep -q 'RZ STOREDRECT\|iso view\|bridge' $D/inst/sc3resize.log 2>/dev/null; do sleep 3; done"
sleep 45
cd $M && py -3.12 -c "
import sys,time; sys.path.insert(0,'re/tools'); import sc3io
h=sc3io.game_hwnd($pid); print('resize ->', sc3io.resize_client(h,1600,1000)); time.sleep(12); sc3io.move(h,800,500)
" 2>&1 | tail -1
sleep 6
py -3.12 $M/verify/steamfix/pwgrab.py $pid $O/city1600 2>&1 | tail -1
echo city1600 > $O/fd_req; sleep 4
for b in $O/fd_*.bmp; do [ -e "$b" ] && py -3.12 -c "import sys; from PIL import Image; Image.open(sys.argv[1]).save(sys.argv[1][:-4]+'.png')" "$b" && rm -f "$b"; done; ls $O
cp $D/inst/sc3resize.log $D/inst/sc3perf.log $D/inst/sc3mods.log $O/ 2>/dev/null
echo "--- key lines"
grep -h -E "DD> (Blt slot|hooked)" $O/sc3perf.log | cut -c1-200
grep -h -E "BLT>|HUDSCALE> (Auto|fixed|tables|refused|[0-9]+ window)|HUDOPT|POLL> [0-9]" $O/sc3resize.log | cut -c1-200 | head -12
tasklist //FI "PID eq $pid" | tail -1
taskkill //PID $pid //F
sleep 3
pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"
