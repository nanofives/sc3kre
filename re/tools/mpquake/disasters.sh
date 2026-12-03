#!/usr/bin/env bash
# disasters.sh OUT_DIR [name ...] - mpquake (round 2026-12-03): one twin run per disaster with the lockstep fixes
# (--pin incl. static RNG pins, --fix-b8, re/tools/mpquake/fix.js), disaster posted at day +10 on a drained sim queue,
# saves at +12 and +60. Two games at a time (one run after the other). Prints "[N/M] name +12 X +60 Y".
# Ids: SC3U cSC3Cmd*Disaster::Execute (message 0x6373D4E2, second word = disaster type).
# Env: TREE, INST (default dev/mpquake/{tree,inst} under the repo root), CITY (default "Frankfurt, Germany.sc3"),
#      FIXJS (default the fix.js next to this script; set FIXJS= to run without it).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
MAIN="${SC3_MAIN:-$ROOT}"
OUT="${1:?out dir}"; shift
TREE="${TREE:-$MAIN/dev/mpquake/tree}"
INST="${INST:-$MAIN/dev/mpquake/inst}"
CITY="${CITY:-Frankfurt, Germany.sc3}"
FIXJS="${FIXJS-$HERE/fix.js}"
declare -A ID=([fire]=0x621CDA33 [tornado]=0x02963821 [earthquake]=0x42963812 [riot]=0x4296380E [ufo]=0xE2963828
               [toxic]=0x22963800 [whirlpool]=0x13873254 [locusts]=0x13873255 [debris]=0x13873256 [smite]=0x13873257)
NAMES=("$@"); [ ${#NAMES[@]} -eq 0 ] && NAMES=(fire tornado riot ufo earthquake)
N=${#NAMES[@]}; i=0
for name in "${NAMES[@]}"; do
  i=$((i+1))
  id="${ID[$name]:-}"; [ -z "$id" ] && { echo "[$i/$N] $name UNKNOWN"; continue; }
  extra=(); [ -n "$FIXJS" ] && extra=(--agent "$FIXJS")
  py -3.12 "$HERE/../mpe1/twin.py" --tree "$TREE" --inst "$INST" --city "$CITY" --out "$OUT/$name" --days 12,60 \
     --disasters 1 --pin --fix-b8 --fire-day 10 --disaster-id "$id" --drain "${extra[@]}" --timeout 1500 \
     > "$OUT/$name.out" 2>&1
  r12=$(grep -o 'compare +12 [A-Z ]*' "$OUT/$name.out" | awk '{print $3}')
  r60=$(grep -o 'compare +60 [A-Z ]*' "$OUT/$name.out" | awk '{print $3}')
  echo "[$i/$N] $name ($id) +12 ${r12:-FAIL} +60 ${r60:-FAIL}"
done
