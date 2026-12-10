#!/bin/bash
# build the 13 DLLs from the rel1210 worktree (main 3cc184f0) into stage/build_1210
cd "$(dirname "$0")/../../.."
mkdir -p stage/build_1210
n=0
for m in sc3resize sc3bigcity sc3overscroll sc3simrun sc3perf sc3netmod sc3undo sc3autosave sc3landfill sc3dataview sc3restore sc3mp sc3mods; do
  n=$((n+1))
  pwsh -NoProfile -Command "\$env:CL=\$null; & dev/rel1210/wt/re/scripts/build_mod.ps1 -Mod $m -Src dev/rel1210/wt/re/harness/src -Out stage/build_1210" > verify/mods_release_1210/logs/build_$m.log 2>&1
  echo "[$n/13] $m exit $?"
done
