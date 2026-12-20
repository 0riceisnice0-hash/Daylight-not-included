#!/bin/sh
# SAVEPERF: frame times on a generated farm, High, 1920x1080. Usage: sh tools/saveperf_stressperf.sh [full|realistic|empty]
# full = 1000+ belts, 300 beds, 40 harvesters, 30 optics (with ablation views); realistic = 10 beds, 3 mirrors, 20 belts, 1 harvester; empty = the bare Hollow.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
DNI_STOP_GAMES=1 take_lock saveperf_stress
MODE=${1:-full}
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Minutes 15 -GameArgs "-DNIPerf -DNIPerfSeconds=8 -DNIPerfPresets=2 -DNIStress -DNIStressMode=$MODE -DNITestSaves" -Width 1920 -Height 1080
ls -t Saved/Perf/*.json | head -1
