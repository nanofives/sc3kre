#!/bin/bash
cd <repo>
A=verify/mods_release_1208/work/alt_build.sh
bash $A long_grey      bridge_deco_towers bridge_deco_statues bridge_deco_obelisks bridge_mat_long_grey &
bash $A long_green     bridge_deco_towers bridge_deco_statues bridge_deco_obelisks bridge_mat_long_green &
bash $A susp_concrete  bridge_deco_lamps bridge_deco_statues bridge_deco_obelisks bridge_mat_susp_concrete &
bash $A susp_redbrick  bridge_deco_lamps bridge_deco_statues bridge_deco_obelisks bridge_mat_susp_redbrick &
bash $A arch_steel     bridge_deco_lamps bridge_deco_towers bridge_deco_obelisks bridge_mat_arch_steel &
bash $A arch_green     bridge_deco_lamps bridge_deco_towers bridge_deco_obelisks bridge_mat_arch_green &
bash $A viaduct        bridge_viaduct &
bash $A stock_looks &
wait
echo "ALL ALT DONE $(date +%H:%M:%S)"
