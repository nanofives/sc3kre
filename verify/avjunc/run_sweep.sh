#!/usr/bin/env bash
# avjunc regression: the 77-case junction sweep (xsect / orthfix driver) in one game per configuration.
#   bash verify/avjunc/run_sweep.sh <tag> [ENV=VALUE ...]     run from MAIN; out verify/avjunc/sweep_<tag>
cd "$(dirname "$0")/../.."
tag=$1; shift
cp stage/sandbox_1117c/xsect_sandbox_clear.sc3 dev/avjunc/tree/Cities/xsect_sandbox_clear.sc3
pid=$(bash verify/avjunc/launch.sh xsect_sandbox_clear.sc3 "$@" | tail -1)
echo "[sweep] $tag pid $pid"
export SC3_PID=$pid SWEEP_OUT=verify/avjunc/sweep_$tag
py -3.12 -u verify/avjunc/sweep.py build
py -3.12 -u verify/avjunc/sweep.py final
cp dev/avjunc/inst/sc3netmod.log verify/avjunc/sweep_$tag/sc3netmod.log
taskkill //PID $pid //F
