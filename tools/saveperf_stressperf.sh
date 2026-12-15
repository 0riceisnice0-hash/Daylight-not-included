#!/bin/sh
# SAVEPERF: frame times on the stress farm. Builds it, then runs the normal perf views, High only.
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
take_lock saveperf_stress
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Minutes 15 -GameArgs "-DNIPerf -DNIPerfSeconds=8 -DNIPerfPresets=2 -DNITestSaves -ExecCmds=\"dni.Save.Stress 1\"" -Width 1920 -Height 1080
ls -t Saved/Perf/*.json | head -1
