#!/bin/bash
# up.sh <city>: launch the ghostplace tree game (lab.py launch), wait for the city, unpause with posted P
cd "$(dirname "$0")"
PROYECTOS_TEST_SLOT=off py -3.12 lab.py launch "$1" 2>&1 | grep pid
for i in $(seq 1 30); do sleep 3; s=$(py -3.12 ../../../re/tools/sc3pause.py $(cat ../../../../last_pid) 2>&1 | tail -1); case "$s" in *PAUSED*|*running*) break;; esac; done
sleep 5
s=$(py -3.12 ../../../re/tools/sc3pause.py $(cat ../../../../last_pid) 2>&1 | tail -1)
case "$s" in *PAUSED*) py -3.12 lab.py key 0x50; sleep 2;; esac
py -3.12 ../../../re/tools/sc3pause.py $(cat ../../../../last_pid) 2>&1 | tail -1
