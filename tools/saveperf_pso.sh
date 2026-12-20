#!/bin/sh
# SAVEPERF: record PSOs (-logPSO) while the perf runner visits every view, then expand the cache.
# Usage: sh tools/saveperf_pso.sh [Exe]   (a packaged Development build; default is the editor game)
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
DNI_STOP_GAMES=1 take_lock saveperf_pso
EXE=""; [ -n "$1" ] && EXE="-Exe $1"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Minutes 20 $EXE -GameArgs "-DNIPerf -DNIPerfSeconds=4 -logPSO -DNITestSaves" -Width 1920 -Height 1080
echo "record files: Saved/CollectedPSOs/*.rec.upipelinecache  ->  ShaderPipelineCacheTools expand into Build/Windows/PipelineCaches (see docs/PERFORMANCE.md)"
