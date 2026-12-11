#!/bin/bash
# rel1211: the 7 optional bridge looks (each material look with its matunder crossing package after it) + the
# avenue_underpass_more add-on, each in its own hard-linked tree of stage/src
cd "$(dirname "$0")/../../.."
A=verify/mods_release_1211/work/alt_build.sh
bash $A long_grey     bridge_deco_lamps   "bridge_mat_long_grey bridge_mat_long_grey_under" &
bash $A long_green    bridge_deco_lamps   "bridge_mat_long_green bridge_mat_long_green_under" &
bash $A susp_concrete bridge_deco_towers  "bridge_mat_susp_concrete bridge_mat_susp_concrete_under" &
bash $A susp_redbrick bridge_deco_towers  "bridge_mat_susp_redbrick bridge_mat_susp_redbrick_under" &
bash $A arch_steel    bridge_deco_statues "bridge_mat_arch_steel bridge_mat_arch_steel_under" &
bash $A arch_green    bridge_deco_statues "bridge_mat_arch_green bridge_mat_arch_green_under" &
bash $A viaduct "bridge_deco_lamps bridge_deco_towers bridge_deco_statues bridge_deco_obelisks" bridge_viaduct &
bash $A aumore "" avenue_underpass_more &
wait
echo "ALL ALT DONE $(date +%H:%M:%S)"
