#!/bin/bash
# undo_fbw.sh: forced road across water (69..92, z 77), paused, sc3undo test saves 0 before / 1 after / 2 after Undo /
# 3 after Redo (posted messages, verify/lowbank/work/undo.sh recipe), then cmp_saves.py.
cd <repo>
W=verify/mods_release_1208/work; source $W/env.sh fbw R9_Roadless.sc3; T=re/tools
D=$W/undo_fbw; mkdir -p $D; U=$(cygpath -u "$TEMP")/sc3undo_$SC3_PID
post() { py -3.12 -c "
import ctypes,sys; sys.path.insert(0,'re/tools'); import sc3io
ctypes.windll.user32.PostMessageA(sc3io.game_hwnd(), 0x8000+0x5d0, $1, $2)"; }
save() { rm -f $U/test_$1.sc3; post 13 $1; for i in $(seq 80); do sleep 0.5; [ -s $U/test_$1.sc3 ] && break; done; sleep 2; cp $U/test_$1.sc3 $D/; echo "[save] $1 $(stat -c %s $D/test_$1.sc3)"; }
$RD cam 80,77 2 >/dev/null; sleep 1; $RD tool road >/dev/null; $RD cam 80,77 2 >/dev/null; sleep 1
$RD key 0x79 >/dev/null; sleep 1
$CLI key 0x50 >/dev/null; sleep 3
save 0
$RD hold 69,77 92,77 >/dev/null; sleep 1.5; $RD release 92,77 >/dev/null; sleep 3
$CLI click 441 357 >/dev/null; sleep 6; $RD key 0x1B >/dev/null; sleep 1
save 1; post 1 0; sleep 4; save 2; post 2 0; sleep 4; save 3
$RD key 0x79 >/dev/null; $CLI key 0x50 >/dev/null
grep -E "UNDO>|REDO>" dev/rel1208/inst/sc3undo.log | tail -3 | cut -c1-200
tail -n 60 dev/rel1208/inst/sc3netmod.log | grep -E "forcebridge: (net|water)" | tail -2 | cut -c1-200
py -3.12 $T/undo/cmp_saves.py $(cygpath -w $D) 0 2 1 3 2>&1 | tail -12
