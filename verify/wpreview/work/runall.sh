#!/bin/bash
# runall.sh: every picture case of verify/wpreview/RESULTS.md, one fresh copy of Roadless Paradise (wp_lab.sc3)
R=$(cd "$(dirname "$0")/../../.." && pwd); W=$R/verify/wpreview/work
N=0; T=14
run() { N=$((N+1)); name=$1 width=$2 force=$3; shift 3
  bash $W/setup.sh $width $force >/dev/null; ANS=none bash $W/case.sh $name "$@"; echo "[$N/$T] $name DONE"; }
run c01_road_x_stock_off        0 0 68,70 96,70 82,66
run c02_road_x_shortbank_off    0 0 66,75 91,75 78,71
run c03_road_x_force            0 2 66,77 91,77 78,73
run c04_avenue_x_force          1 2 64,80 91,80 77,76
run c05_avenue_x_waterend_force 1 2 64,84 88,84 76,80
run c06_blvd_x_stock_off        2 0 78,18 102,18 90,14
run c07_blvd_x_shortbank_off    2 0 78,23 96,23 87,19
run c08_blvd_x_force            2 2 78,28 96,28 87,24
run c09_road_z_stock_off        0 0 32,43 32,58 32,50
run c10_avenue_z_force          1 2 32,44 32,57 32,50
run c11_avenue_z_shortbank_off  1 0 61,66 61,77 61,71
run c12_avenue_z_force          1 2 61,66 61,77 61,71
run c13_avenue_slope_off        1 0 39,68 43,68 41,64
run c14_road_slope_off          0 0 39,68 43,68 41,64
