#!/bin/bash
# rel1210: the 7 optional bridge looks + the avenue_underpass_more add-on, each in its own hard-linked tree of stage/src
cd "$(dirname "$0")/../../.."
A=verify/mods_release_1210/work/alt_build.sh
bash $A long_grey     bridge_deco_lamps   bridge_mat_long_grey &
bash $A long_green    bridge_deco_lamps   bridge_mat_long_green &
bash $A susp_concrete bridge_deco_towers  bridge_mat_susp_concrete &
bash $A susp_redbrick bridge_deco_towers  bridge_mat_susp_redbrick &
bash $A arch_steel    bridge_deco_statues bridge_mat_arch_steel &
bash $A arch_green    bridge_deco_statues bridge_mat_arch_green &
bash $A viaduct "bridge_deco_lamps bridge_deco_towers bridge_deco_statues bridge_deco_obelisks" bridge_viaduct &
bash $A aumore "" avenue_underpass_more &
wait
echo "ALL ALT DONE $(date +%H:%M:%S)"
