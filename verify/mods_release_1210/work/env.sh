# source env.sh TAG [CITYFILE] - tool env for the running game started by start.sh TAG
M=<repo>
W=$M/verify/mods_release_1210/work
export SC3_PID=$(cat $W/pid_$1) SC3_LAB_DIR=$W/lab_$1
mkdir -p $SC3_LAB_DIR $W/shots
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $W/frames)/${1}_"
[ -n "${2:-}" ] && export SC3_CITY="$(cygpath -w $M/dev/rel1210/${TREE:-tree_c}/Cities/$2)"
T=$M/dev/rel1210/wt/re/tools
RD="py -3.12 $T/roadover_drive.py"
NP="py -3.12 $T/netmod/np_drive.py"
CLI="py -3.12 $T/sc3io_cli.py"
shot() { $RD shot $W/shots/$1.png >/dev/null 2>&1 && py -3.12 -c "
from PIL import Image; import os; p=r'$(cygpath -w $W/shots/$1.png)'; im=Image.open(p); w=1400 if im.width>1400 else im.width
im.convert('RGB').resize((w, im.height*w//im.width)).save(p[:-4]+'.jpg', quality=88); os.remove(p)" && echo "shot $1"; }
