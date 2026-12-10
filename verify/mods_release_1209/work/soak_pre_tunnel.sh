#!/bin/bash
# second Berlin start: Force tunnel (F9) + a Road tool drag through trees (31..40, 31), the question answered in-process
T=dev/rel1209/wt/re/tools; I=dev/rel1209/${INSTN:-inst_c}
py -3.12 -c "import sys,os;sys.path.insert(0,'$T');import sc3io;sc3io.key(sc3io.game_hwnd(int(os.environ['SC3_PID'])),0x78)"; sleep 1
grep "forcetunnel: F9" $I/sc3netmod.log | tail -1 | cut -c1-120
f0=$(timeout 60 py -3.12 $T/netmod/bp_drive.py funds 2>&1 | tail -1)
timeout 100 py -3.12 $T/netmod/rb_lab.py cam 35,31 3 0 | tail -1
timeout 240 py -3.12 $T/netmod/ft_r2.py drag 1 31,31 40,31 2>&1 | tail -1 | cut -c1-200
sleep 4
f1=$(timeout 60 py -3.12 $T/netmod/bp_drive.py funds 2>&1 | tail -1)
echo "funds $f0 -> $f1"
grep -E "forcetunnel: (plan|built|refused)" $I/sc3netmod.log | tail -3 | cut -c1-200
grep -E "unticked" $I/sc3resize.log | tail -1 | cut -c1-160
