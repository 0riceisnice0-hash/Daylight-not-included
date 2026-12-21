# Starts the game without any window (off-screen; -Window shows one), below normal priority, and waits for it.
# Exit code: the game's, or 3 if it was stopped for taking too long. Only ever stops the process it started.
param([string]$GameArgs = "", [int]$Minutes = 15, [string]$Exe = "", [int]$Width = 1600, [int]$Height = 900, [switch]$Window, [int]$Yield = 1)
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
# DNI_MAP (same as build_level.py) runs a trial map, e.g. /Game/Maps/Hollow_Try. Editor runs only.
$Map = if ($env:DNI_MAP) { $env:DNI_MAP } else { "/Game/Maps/Valley" }  # (TERRAIN, 20 Dec) the valley branch default; the cave is /Game/Maps/Hollow_Try
# Git Bash turns /Game/... into C:/Program Files/Git/Game/...: keep the part from /Game/ on.
$Map = $Map.Substring([Math]::Max(0, $Map.IndexOf("/Game/")))
if (-not $Exe) { $GameArgs += " -DNIMap=$Map" }  # packaged builds open their own start map
$Common = "-windowed -ResX=$Width -ResY=$Height -WinX=40 -WinY=40 -nosplash -nosound -log -unattended $GameArgs"
if (-not $Window) { $Common += " -RenderOffscreen" }
if ($Exe) { $Program = (Resolve-Path $Exe).Path; $All = $Common }
else {
	$Program = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
	$RunProject = (& "$PSScriptRoot\run_copy.ps1" | Select-Object -Last 1)   # (lead) a copy of the game code: never locks the DLL
	$All = "`"$RunProject`" $Map -game $Common"
}
$Info = New-Object System.Diagnostics.ProcessStartInfo $Program, $All
$Info.UseShellExecute = $true
$Game = [System.Diagnostics.Process]::Start($Info)
$Game.PriorityClass = "BelowNormal"
Write-Output "pid $($Game.Id)"
$End = (Get-Date).AddMinutes($Minutes)
while (-not $Game.WaitForExit(5000)) {
	# The user's game comes first: anything running the game that a test did not start.
	$Theirs = if ($Yield) { Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(UnrealEditor|DaylightNotIncluded)' -and $_.Name -notmatch 'Cmd' -and $_.CommandLine -notmatch '-DNI(Playtest|Shots|Perf|LiveEditor)|-unattended|-nullrhi' } }
	$Why = if ($Theirs) { "stopped: the user started playing" } elseif ((Get-Date) -gt $End) { "stopped after $Minutes minutes" } else { "" }
	if ($Why) { & taskkill.exe /PID $Game.Id /T /F | Out-Null; Write-Output $Why; exit 3 }
}
Write-Output "exit code $($Game.ExitCode)"
exit $Game.ExitCode
