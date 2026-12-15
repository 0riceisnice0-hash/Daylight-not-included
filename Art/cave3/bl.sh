#!/bin/sh
# Blender at below-normal priority: sh bl.sh script.py [args]
cd "$(dirname "$0")"; s=$1; shift
D:/blender/blender.exe -b -P "$s" -- "$@" > "log_${s%.py}.txt" 2>&1 & p=$!
sleep 1; powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='blender.exe'\" | Where-Object { \$_.CommandLine -like '*$s*' } | ForEach-Object { (Get-Process -Id \$_.ProcessId).PriorityClass='BelowNormal' }" >/dev/null 2>&1
wait $p; grep -E "^\[|EXPORT|RENDER|CHECK|FAIL|Error|line [0-9]" "log_${s%.py}.txt"
