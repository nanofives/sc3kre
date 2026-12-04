#!/bin/bash
# timing.sh - mpmods traffic timing (round 2026-12-03): one game at a time on Europolis 1024, under the test slot.
#   bash re/tools/mpmods/timing.sh <tree> <inst> <outroot>
# 1. bench_ab: one game, sc3perf traffic_det_alt=30 + traffic_det_alt_serial=1 (synchronous threaded / TRAFFIC_DET /
#    serial, switched every 30 s at a batch boundary), 450 days.
# 2. whole games, 300 days each, in the order smooth, det, smooth, det: the shipped TRAFFIC_SMOOTH cannot be switched
#    inside a game, so it is compared game against game (memory project-perf-between-game-noise: games can land in a
#    fast or slow state, hence two of each, alternating).
# CPU load (Win32_Processor LoadPercentage) and the SC3U count are noted before and after each game in <outroot>/cpu.txt.
# Meant to be started detached (Start-Process), so a restart of the session that started it does not stop it.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
TREE="$1"; INST="$2"; OUT="$3"
mkdir -p "$OUT"
cpu() { echo "$1 $(date +%T) cpu $(powershell -NoProfile -Command '(Get-CimInstance Win32_Processor).LoadPercentage')% SC3U $(powershell -NoProfile -Command '(Get-Process SC3U -ErrorAction SilentlyContinue | Measure-Object).Count')" >> "$OUT/cpu.txt"; }
game() {   # name days env...
    local name="$1" days="$2"; shift 2
    local args=(--env SC3AUTOSAVE_SECONDS=100000) e city="mpm_t_$name.sc3"   # no autosave pauses inside the timing
    for e in "$@"; do args+=(--env "$e"); done
    rm -f "$TREE/Cities/$city"; cp "$TREE/Cities/Europolis 1024.sc3" "$TREE/Cities/$city"; sleep 30
    mkdir -p "$OUT/$name"
    cpu "$name start"
    test-slot py -3.12 "$HERE/../mpe1/twin.py" --tree "$TREE" --inst "$INST" --city "$city" --out "$OUT/$name" --days "$days" \
        --games 1 --mods --pin --fix-b8 --disasters 0 --speed 3 --timeout 3000 "${args[@]}" > "$OUT/$name/twin.out" 2>&1
    cpu "$name end"
    rm -f "$TREE/Cities/$city" "$TREE/Cities/mpm_t_$name (auto"*
    echo "$name done" >> "$OUT/progress.txt"
}
game bench_ab 450 SC3PERF_TRAFFIC_DET_ALT=30 SC3PERF_TRAFFIC_DET_ALT_SERIAL=1
game smooth1 300
game det1 300 SC3PERF_TRAFFIC_DET=1
game smooth2 300
game det2 300 SC3PERF_TRAFFIC_DET=1
echo "all done" >> "$OUT/progress.txt"
