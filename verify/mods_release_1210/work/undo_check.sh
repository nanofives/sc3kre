#!/bin/bash
# undo_check.sh TAG CITY CAMX,CAMZ PX,PY: on game TAG (started with SC3UNDO_TEST=1): camera to the cell at zoom 3, pause,
# save S0, Road tool + Avenida + Force bridge in the Roads panel (posted clicks, 800x600 panel), sc3undo's test GZ drag
# from client pixel PX,PY (+150,+100), save S1, Undo (the button's command), save S2, Redo, save S3, unpause. Compares
# S0/S2 and S1/S3 with re/tools/undo/cmp_saves.py.
M=<repo>
source $M/verify/mods_release_1210/work/env.sh $1 $2
I=$M/dev/rel1210/${INSTN:-inst_d}; U=$I/sc3undo.log
cd $T
post() { py -3.12 -c "
import sys,ctypes; sys.path.insert(0,'.'); import sc3io; h=sc3io.game_hwnd($SC3_PID); ctypes.windll.user32.PostMessageW(h, 0x8000+0x5d0, $1, $2)"; sleep ${3:-3}; }
for i in 1 2; do py -3.12 -B roadover_drive.py cam $3 3 >/dev/null; done
py -3.12 -B roadover_drive.py tool road >/dev/null; sleep 1
P=$(wc -c < $U)
py -3.12 sc3io_cli.py key 0x50; sleep 2
post 13 0 6
py -3.12 sc3io_cli.py click 444 134; sleep 0.5; py -3.12 sc3io_cli.py click 559 133; sleep 0.5
X=${4%,*}; Y=${4#*,}
post 12 $(( (Y << 16) | X )) 12
post 13 1 6
post 1 0 8
post 13 2 6
post 2 0 8
post 13 3 6
py -3.12 sc3io_cli.py key 0x50
tail -c +$P $U | grep -E "TEST>|UNDO>|REDO>|RESEAT|TERRAIN|entry" | cut -c1-200
D=$(grep -o "snapshots in .*" $U | head -1 | sed 's/snapshots in //' | tr -d '\r')
echo "S0 vs S2 (undo):"; py -3.12 $T/undo/cmp_saves.py "$D\test_0.sc3" "$D\test_2.sc3" | tail -2
echo "S1 vs S3 (redo):"; py -3.12 $T/undo/cmp_saves.py "$D\test_1.sc3" "$D\test_3.sc3" | tail -2
