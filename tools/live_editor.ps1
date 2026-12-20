# LIVE EDITOR (lead, 21 Dec). Opens ONE Unreal Editor on /Game/Maps/Valley on the user's screen. Agents push changes into it with
# tools/live.py (Unreal's remote Python), so map/material/actor changes appear in seconds with no rebuild.
# - Runs from a run copy (tools/run_copy.ps1): the team's compiles are never blocked, and Content is the real Content (saves are real).
# - Live Coding is OFF for this editor (-LiveCoding=false) so it never blocks the team's compiles. New C++ shows after a restart of
#   this editor (tools/live.py restart asks the user; it never closes the editor on its own).
# - Remote Python is switched on ONLY for this editor (command-line ini override), not in any config file.
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Dir = Join-Path $Root "Saved\LiveEditor"
New-Item -ItemType Directory -Force $Dir | Out-Null
$PidFile = Join-Path $Dir "pid"
if (Test-Path $PidFile) {
    $old = Get-Content $PidFile -ErrorAction SilentlyContinue
    if ($old -and (Get-Process -Id $old -ErrorAction SilentlyContinue)) { Write-Host "The live editor is already open (pid $old)."; exit 0 }
}
$Proj = (& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "run_copy.ps1") | Select-Object -Last 1).Trim()
$Exe = Join-Path $env:USERPROFILE "Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$ArgLine = "`"$Proj`" /Game/Maps/Valley -LiveCoding=false -DNILiveEditor " +
        "-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRemoteExecution=True"
$P = Start-Process -FilePath $Exe -ArgumentList $ArgLine -PassThru
$P.Id | Out-File -Encoding ascii $PidFile
(Get-Date -Format "yyyy-MM-dd HH:mm:ss") + " pid " + $P.Id + " proj " + $Proj | Out-File -Encoding ascii (Join-Path $Dir "started")
Write-Host "Live editor starting (pid $($P.Id)). The valley map takes a minute or two to open."
