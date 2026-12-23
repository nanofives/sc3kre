#!/bin/bash
# setup_tree.sh TREE INST...: dev/rel1222b/TREE = hard-linked copy of stage/release_1222b with its own patched exe (the
# staged sc3mods_patch.ps1, link-safe) and the staged loader in Apps; each INST = real copies of the staged mod files
# link_tree keeps out of Apps (12 mod DLLs, perf.ini, menu_bg.bmp, sc3natworld.bin, menu sheets, sc3lang).
set -eu
cd "$(dirname "$0")/../../.."
S=stage/release_1222b; R=dev/rel1222b; T=$R/$1; shift
py -3.12 re/tools/netmod/link_tree.py $S $T
pwsh -NoProfile -File $S/sc3mods_patch.ps1 -Apps "$(cygpath -w $PWD/$T/Apps)" > verify/mods_release_1222b/logs/patch_$(basename $T).log 2>&1
cp $S/Apps/sc3mods.dll $T/Apps/
for I in "$@"; do
  mkdir -p $R/$I
  for f in $S/Apps/sc3*.dll $S/Apps/perf.ini $S/Apps/menu_bg.bmp $S/Apps/sc3natworld.bin $S/Apps/menubtn_*.bmp; do
    [ "$(basename $f)" = sc3mods.dll ] || cp $f $R/$I/
  done
  cp -r $S/Apps/sc3lang $R/$I/
  n=0; for f in $R/$I/*.dll; do cmp -s $f $S/Apps/$(basename $f) && n=$((n+1)); done; echo "$I: $n mod DLLs byte-equal to the stage"
done
pwsh -NoProfile -File $S/sc3mods_patch.ps1 -Check -Apps "$(cygpath -w $PWD/$T/Apps)" > verify/mods_release_1222b/check_patched.txt 2>&1 || true
head -1 verify/mods_release_1222b/check_patched.txt
