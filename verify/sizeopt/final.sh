#!/bin/bash
# Final matrix for verify/sizeopt (one game at a time). Run inside a test slot:
#   PROYECTOS_TEST_HUB=off test-slot bash verify/sizeopt/final.sh
set -u
V=$(cd "$(dirname "$0")" && pwd)
unset SC3BIGCITY_TEST_TICKADD LAYERS
MENU="intro newcity grab:newcity1 id:2552485B wait:1 grab:huge esc newcity grab:newcity2 esc wait:3"
INCITY="wait:40 cmd:0x10009004 wait:3 at:404,318 wait:4 grab:incity_new1 id:2552485B wait:1 grab:incity_huge esc wait:2 cmd:0x10009004 wait:3 at:404,318 wait:4 grab:incity_new2 esc"
n=0; N=9
step() { n=$((n+1)); echo "[$n/$N] $1 START"; bash "$V/exp.sh" "$@" > "$V/logs/_$1.txt" 2>&1; echo "[$n/$N] $1 DONE"; grep -E "UI: (add radio|option shown|dialog built|New City dialog|GetTickCount|root walk)|SIZE: New City OK|SIZEOPT off" "$V/logs/_$1.txt" | cut -c1-170; }
mkdir -p "$V/logs"
step f1_es_menu es 1 - $MENU
step f2_en_menu_start en 1 - intro newcity grab:newcity1 id:2552485B wait:1 grab:huge id:2552483D wait:75 grab:city512
step f3_en_incity en 1 "Farmsville.sc3" $INCITY
step f4_es_incity es 1 "Farmsville.sc3" $INCITY
export SC3BIGCITY_TEST_TICKADD=0x80000000
step f5_en_uptime_off en 0 - $MENU
step f6_en_uptime_on en 1 - $MENU
step f7_es_uptime_incity_on es 1 "Farmsville.sc3" $INCITY
unset SC3BIGCITY_TEST_TICKADD
export LAYERS="DWM8And16BitMitigation 16BITCOLOR 8And16BitAggregateBlts DISABLEDWM HIGHDPIAWARE"
step f8_en_layers_stretch en 1 - intro size:1831,1145 wait:3 map:1.9083,29,0 newcity grab:newcity1 id:2552485B wait:1 grab:huge esc newcity grab:newcity2 esc wait:3
unset LAYERS
export SC3BIGCITY_TEST_NOAUG=1
step f9_en_noaug_diag en 1 - intro newcity wait:4 grab:newcity1 esc wait:3
unset SC3BIGCITY_TEST_NOAUG
echo "ALL DONE"
