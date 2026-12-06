#!/bin/bash
# usage: exp.sh <tag> <es|en> <sizeopt 1|0> "<city.sc3 or ->" <drive.py steps...>
# One windowed start of dev/sizeopt/tree, posted input only (drive.py), logs + PrintWindow shots into logs/<tag>.
# en = the tree's Res\Text\ENGLISH folder swapped for a copy of English-UK (the install's ENGLISH holds Spanish),
# plus SC3MODS_LANG=en for the mods' own text. MAIN's install is never touched.
# LAYERS="<compat layers>" in the env sets them (HKCU) on the tree exe for this run only.
set -u
M=$(cd "$(dirname "$0")/../.." && pwd); D=$M/dev/sizeopt; A=$D/tree/Apps; T=$A/Res/Text; V=$M/verify/sizeopt
tag=$1; lang=$2; opt=$3; city=$4; shift 4
O=$V/logs/$tag; rm -rf $O; mkdir -p $O
# language folder: ENGLISH_es (the original, hard-linked) / ENGLISH_en (a copy of English-UK)
[ -d $T/ENGLISH_en ] || cp -r $T/English-UK $T/ENGLISH_en
if [ ! -d $T/ENGLISH_es ]; then mv $T/ENGLISH $T/ENGLISH_es; fi
[ -d $T/ENGLISH ] && { cur=$(cat $T/ENGLISH/.which 2>/dev/null); mv $T/ENGLISH $T/ENGLISH_$cur; }
echo es > $T/ENGLISH_es/.which; echo en > $T/ENGLISH_en/.which
mv $T/ENGLISH_$lang $T/ENGLISH
rm -f $D/inst/*.log
EXE=$(cygpath -w $A/SC3U.exe)
[ -n "${LAYERS:-}" ] && pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE" -Value "$LAYERS" | tee $O/layers.txt
export SC3BIGCITY_SIZEOPT=$opt SC3PERF_OVERLAY=0
if [ "$lang" = en ]; then export SC3MODS_LANG=en; else unset SC3MODS_LANG; fi
args=(run sizeopt); [ "$city" != - ] && args+=(-City "$city")
out=$(PROYECTOS_TEST_SLOT=off timeout 120 pwsh -NoProfile -File $M/re/scripts/sc3dev.ps1 "${args[@]}" 2>&1 | tail -1); echo "$out"
pid=$(echo "$out" | sed -n 's/.*pid \([0-9]*\).*/\1/p'); echo "pid=$pid lang=$lang sizeopt=$opt"
[ -z "$pid" ] && { echo "NO PID"; [ -n "${LAYERS:-}" ] && pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"; exit 1; }
timeout 120 bash -c "until grep -q READY $D/inst/sc3bigcity.log 2>/dev/null; do sleep 2; done"
sleep 6
cd $M && py -3.12 -u $V/drive.py $pid $D/inst/sc3bigcity.log $O "$@"
cp $D/inst/sc3bigcity.log $D/inst/sc3resize.log $D/inst/sc3mods.log $O/ 2>/dev/null
echo "--- bigcity UI lines"
grep -h -E "UI: (add radio|dialog built|dialog hook|root walk|option shown|size group|New City dialog|[0-9]+ heartbeats|no heartbeat|SIZEOPT)|SIZE: New City OK|READY|layout reset" $O/sc3bigcity.log | cut -c1-260
echo "--- resize POLL / SPMIX"
grep -h -E "POLL> [0-9]|SPMIX> (New City|on)|frame_heartbeat" $O/sc3resize.log | cut -c1-200 | head -6
tasklist //FI "PID eq $pid" | tail -1
taskkill //PID $pid //F
sleep 3
[ -n "${LAYERS:-}" ] && pwsh -NoProfile -File $V/layers.ps1 -Exe "$EXE"
exit 0
