#!/bin/sh
# SAVEPERF: stress farm + save round trip, off-screen, through the shared lock. Result: Saved/save_roundtrip.txt, Saved/save_coverage.txt
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
DNI_STOP_GAMES=1 take_lock saveperf_roundtrip
rm -f Saved/save_roundtrip.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -Minutes 6 -GameArgs "-DNIShotsSaveperf -DNITestSaves -ExecCmds=\"dni.Save.Stress 1,dni.Save.Coverage,dni.Save.RoundTrip,quit\""
cat Saved/save_roundtrip.txt 2>/dev/null || echo "no result file: see Saved/Logs"
