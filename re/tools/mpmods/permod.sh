#!/bin/bash
# permod.sh - mpmods (round 2026-12-03): E1 twin runs with the mods on, one mod at a time and all together.
#
#   bash re/tools/mpmods/permod.sh <tree> <inst> <outroot> <jobs> <cfg>...
#
# cfg = name:list[:ENV=V,ENV=V]  list = ';'-separated DLLs for SC3MODS_LIST ("all" = the loader's default list).
# Every run: Frankfurt, pinned seeds, --fix-b8, disasters off, speed 3, stops at +60 and +365, each run in its own test
# slot (test-slot on PATH), <jobs> runs at a time, starts 40 s apart (exclusive resource opens across games, memory
# project-exclusive-resource-open). Each run's saves are compared with cmpsec.py and hashed into <outroot>/<name>/sum.txt.
# Env: CITY (default Frankfurt), DAYS (default 60,365), EXTRA_ARGS (more twin.py arguments, split on spaces).
# Prints one line per run as it finishes: [N/M] name IDENTICAL|DIFFERENT|FAILED.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
MPE1="$HERE/../mpe1"
TREE="$1"; INST="$2"; OUT="$3"; JOBS="$4"; shift 4
CITY="${CITY:-Frankfurt, Germany.sc3}"
DAYS="${DAYS:-60,365}"
TOTAL=$#
mkdir -p "$OUT"
DONE=0

one() {
    local cfg="$1" name list envs out args
    name="${cfg%%:*}"; rest="${cfg#*:}"; list="${rest%%:*}"
    envs=""; [ "$rest" != "$list" ] && envs="${rest#*:}"
    out="$OUT/$name"
    rm -rf "$out"; mkdir -p "$out"
    # own copy of the city per run: every dev tree hard-links the same Cities\*.sc3, and the game opens it with no
    # sharing, so another session's game loading the same file at that moment leaves ours at the menu (seen in
    # r2/all_lockstep game B; memory project-exclusive-resource-open)
    local rcity="mpm_${name}.sc3"
    rm -f "$TREE/Cities/$rcity"; cp "$TREE/Cities/$CITY" "$TREE/Cities/$rcity"
    sleep 30   # a game opening a file that was just written failed to load once (r3 A): let scanners finish first
    args=(--tree "$TREE" --inst "$INST" --city "$rcity" --out "$out" --days "$DAYS" --disasters 0 --pin --fix-b8 --mods)
    if [ "$list" != "all" ]; then args+=(--env "SC3MODS_LIST=$list"); fi
    if [ -n "$envs" ]; then
        IFS=',' read -ra ev <<< "$envs"
        for e in "${ev[@]}"; do args+=(--env "$e"); done
    fi
    # shellcheck disable=SC2206
    [ -n "${EXTRA_ARGS:-}" ] && args+=(${EXTRA_ARGS})
    test-slot py -3.12 "$MPE1/twin.py" "${args[@]}" > "$out/twin.out" 2>&1
    : > "$out/sum.txt"
    local verdict="IDENTICAL" d
    for d in ${DAYS//,/ }; do
        local a="$out/A/d$d/twin.sc3" b="$out/B/d$d/twin.sc3"
        if [ ! -f "$a" ] || [ ! -f "$b" ]; then echo "+$d MISSING" >> "$out/sum.txt"; verdict="FAILED"; continue; fi
        echo "+$d A $(sha256sum "$a" | cut -c1-16) B $(sha256sum "$b" | cut -c1-16) $(stat -c %s "$a")/$(stat -c %s "$b")" >> "$out/sum.txt"
        py -3.12 "$MPE1/cmpsec.py" "$a" "$b" --json "$out/cmp_d$d.json" > "$out/cmp_d$d.txt" 2>&1
        tail -1 "$out/cmp_d$d.txt" >> "$out/sum.txt"
        if ! cmp -s "$a" "$b"; then [ "$verdict" = "IDENTICAL" ] && verdict="DIFFERENT"; fi
    done
    echo "$verdict" >> "$out/sum.txt"
    rm -f "$TREE/Cities/$rcity"
}

i=0
for cfg in "$@"; do
    i=$((i + 1))
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; DONE=$((DONE + 1)); done
    ( one "$cfg"; n="${cfg%%:*}"; echo "[run] $n $(tail -1 "$OUT/$n/sum.txt")" ) &
    [ "$i" -lt "$TOTAL" ] && sleep 40
done
wait
n=0
for cfg in "$@"; do
    n=$((n + 1)); name="${cfg%%:*}"
    echo "[$n/$TOTAL] $name $(tail -1 "$OUT/$name/sum.txt" 2>/dev/null || echo FAILED)"
done
