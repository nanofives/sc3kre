#!/bin/bash
# usage: exp.sh <tag> <exe: 0003|gog> <wrapper: none|gog> "<compat layers or empty>"
# One windowed launch of dev/blitzfix/tree. HKCU compat layers set on the tree's own SC3U.exe path only (removed at the
# end). Main menu stretched to 1400x900, New City clicked at the STRETCHED position (posted messages, no real mouse),
# PrintWindow shots, the module behind the Blt slot before sc3perf hooks, key log lines. Logs into logs/<tag>.
set -u
M=$(cd "$(dirname "$0")/../.." && pwd); D=$M/dev/blitzfix; A=$D/tree/Apps; V=$M/verify/blitzfix; O=$V/logs/$1; mkdir -p $O
EXE=$(cygpath -w $A/SC3U.exe)
rm -f $D/inst/*.log $A/ddraw.dll $A/DDrawCompat.ini $A/DDrawCompat*.log
# exe: the patched 2.0.0.3 (the player's Steam build, signature cut) or the patched GOG 2.0.949
rm -f $A/SC3U.exe; cp $A/SC3U_$2.exe $A/SC3U.exe
if [ "$3" = gog ]; then cp $M/original/gog_2.0.949/Apps/ddraw.dll $M/original/gog_2.0.949/Apps/DDrawCompat.ini $A/; fi
pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE" -Value "$4" | tee $O/layers.txt
sha256sum $A/SC3U.exe | cut -c1-16 > $O/exe_sha.txt
out=$(PROYECTOS_TEST_SLOT=off timeout 120 pwsh -NoProfile -File $M/re/scripts/sc3dev.ps1 run blitzfix 2>&1 | tail -1); echo "$out"
pid=$(echo "$out" | sed -n 's/.*pid \([0-9]*\).*/\1/p'); echo "pid=$pid"
[ -z "$pid" ] && { echo "NO PID"; pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"; exit 1; }
timeout 90 bash -c "until grep -q READY $D/inst/sc3bigcity.log 2>/dev/null && grep -q 'DD> hooked' $D/inst/sc3perf.log 2>/dev/null; do sleep 2; done"
sleep 8
a=$(sed -n 's/.*DD> Blt slot after waiting for sc3resize: \(0x[0-9A-F]*\).*/\1/p' $D/inst/sc3perf.log | head -1)
[ -z "$a" ] && a=$(sed -n 's/.*DD> hooked .*(next \(0x[0-9A-F]*\) .*/\1/p' $D/inst/sc3perf.log | head -1)
[ -n "$a" ] && echo "slot before sc3perf: $a = $(pwsh -NoProfile -File $V/modof.ps1 -ProcId $pid -Addr $a)" | tee $O/slot_owner.txt
cd $M && py -3.12 -c "
import sys,time; sys.path.insert(0,'re/tools'); import sc3io
h=None
for i in range(60):
    try: h=sc3io.game_hwnd($pid); break
    except Exception as e: time.sleep(2)
sc3io.key(h,0x1B); time.sleep(4); print('resize ->', sc3io.resize_client(h,1400,900)); time.sleep(4)
sc3io.move(h,700,450)
" 2>&1 | tail -1
sleep 4
py -3.12 $M/verify/steamfix/pwgrab.py $pid $O/menu1400 2>&1 | tail -2
# New City at the stretched position: 800x600 (280,310) * (1400/800, 900/600) = (490,465)
py -3.12 -c "
import sys,time; sys.path.insert(0,'re/tools'); import sc3io
h=sc3io.game_hwnd($pid); sc3io.move(h,490,465); sc3io.click(h,490,465); time.sleep(6)
" 2>&1 | tail -1
py -3.12 $M/verify/steamfix/pwgrab.py $pid $O/newcity1400 2>&1 | tail -2
cp $D/inst/sc3resize.log $D/inst/sc3bigcity.log $D/inst/sc3mods.log $D/inst/sc3perf.log $O/ 2>/dev/null
cp $A/DDrawCompat*.log $O/ 2>/dev/null
echo "--- key lines"
grep -h -E "DD> (Blt slot|hooked)|HUDPERF>" $O/sc3perf.log | cut -c1-220
grep -h -E "BLT>|subclassed|MENUSCALE> (client|first|msg 0x0201)|117D6|19349|DD> Blt slot already|POLL> [0-9]" $O/sc3resize.log | cut -c1-220 | head -12
grep -h -E "UI: (add radio)|READY" $O/sc3bigcity.log | cut -c1-160
tasklist //FI "PID eq $pid" | tail -1
taskkill //PID $pid //F
sleep 3
rm -f $A/ddraw.dll $A/DDrawCompat.ini $A/DDrawCompat*.log
pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"
