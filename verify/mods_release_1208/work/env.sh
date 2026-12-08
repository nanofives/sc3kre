# source env.sh TAG CITYFILE  - tool env for the running game started by start.sh TAG
W=<repo>/verify/mods_release_1208/work
export SC3_PID=$(cat $W/pid_$1) SC3_LAB_DIR=$W/lab_$1
mkdir -p $SC3_LAB_DIR $W/shots
export SC3RESIZE_FRAMEDUMP="$(cygpath -w $W/frames)/${1}_"
[ -n "${2:-}" ] && export SC3_CITY="$(cygpath -w <repo>/dev/rel1208/${TREE:-tree}/Cities/$2)"
RD="py -3.12 <repo>/re/tools/roadover_drive.py"
NP="py -3.12 <repo>/re/tools/netmod/np_drive.py"
CLI="py -3.12 <repo>/re/tools/sc3io_cli.py"
shot() { $RD shot $W/shots/$1.png >/dev/null 2>&1 && py -3.12 -c "
from PIL import Image; im=Image.open(r'$(cygpath -w $W/shots/$1.png)'); w=1400 if im.width>1400 else im.width
im.convert('RGB').resize((w, im.height*w//im.width)).save(r'$(cygpath -w $W/shots/$1.jpg)', quality=88)" && echo "shot $1"; }
