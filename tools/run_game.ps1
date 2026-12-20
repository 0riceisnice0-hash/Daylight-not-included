# Starts the game without any window (off-screen; -Window shows one), below normal priority, and waits for it.
# Exit code: the game's, or 3 if it was stopped for taking too long. Only ever stops the process it started.
param([string]$GameArgs = "", [int]$Minutes = 15, [string]$Exe = "", [int]$Width = 1600, [int]$Height = 900, [switch]$Window, [int]$Yield = 1)
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
# DNI_MAP (same as build_level.py) runs a trial map, e.g. /Game/Maps/Hollow_Try. Editor runs only.
$Map = if ($env:DNI_MAP) { $env:DNI_MAP } else { "/Game/Maps/Hollow_Try" }  # (lead, 20 Dec) the Beta 3 level; Cavern is the old one
# Git Bash turns /Game/... into C:/Program Files/Git/Game/...: keep the part from /Game/ on.
$Map = $Map.Substring([Math]::Max(0, $Map.IndexOf("/Game/")))
if (-not $Exe) { $GameArgs += " -DNIMap=$Map" }  # packaged builds open their own start map
$Common = "-windowed -ResX=$Width -ResY=$Height -WinX=40 -WinY=40 -nosplash -nosound -log -unattended $GameArgs"
if (-not $Window) { $Common += " -RenderOffscreen" }
if ($Exe) { $Program = (Resolve-Path $Exe).Path; $All = $Common }
else {
	$Program = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
	# (lead, 20 Dec) Run from a COPY of the compiled game code (D:\DNI_run\<dll time>), so a running test never locks the DLL
	# and tools/land.sh can compile at any time. Content, Config, Saved, DerivedDataCache and Source are junctions to this project.
	$Dll = Get-Item "$Root\Binaries\Win64\UnrealEditor-DNI.dll"
	$RunRoot = "D:\DNI_run"; $RunDir = Join-Path $RunRoot ("b" + $Dll.LastWriteTimeUtc.Ticks)
	if (-not (Test-Path "$RunDir\ready")) {
		New-Item -ItemType Directory -Force "$RunDir\Binaries\Win64" | Out-Null
		Get-ChildItem "$Root\Binaries\Win64" -File | Where-Object { $_.Name -notmatch '^DaylightNotIncluded\.' } | Copy-Item -Destination "$RunDir\Binaries\Win64" -Force
		Copy-Item "$Root\DaylightNotIncluded.uproject" $RunDir -Force
		foreach ($J in "Content", "Config", "Saved", "DerivedDataCache", "Source", "Plugins") {
			if ((Test-Path "$Root\$J") -and -not (Test-Path "$RunDir\$J")) { cmd /c mklink /J "$RunDir\$J" "$Root\$J" | Out-Null }
		}
		Set-Content "$RunDir\ready" "from $($Dll.LastWriteTime)"
	}
	# Old copies nobody runs any more: unlink the junctions FIRST (rmdir without /s removes only the link), then the rest.
	Get-ChildItem $RunRoot -Directory | Where-Object { $_.FullName -ne $RunDir -and $_.LastWriteTime -lt (Get-Date).AddMinutes(-30) } | ForEach-Object {
		$Old = $_.FullName
		try { Remove-Item "$Old\Binaries\Win64\UnrealEditor-DNI.dll" -ErrorAction Stop } catch { return }   # still in use
		foreach ($J in "Content", "Config", "Saved", "DerivedDataCache", "Source", "Plugins") { if (Test-Path "$Old\$J") { cmd /c rmdir "$Old\$J" } }
		if (-not (Test-Path "$Old\Content") -and -not (Test-Path "$Old\Saved")) { cmd /c rmdir /s /q "$Old" }
	}
	(Get-Item $RunDir).LastWriteTime = Get-Date
	$All = "`"$RunDir\DaylightNotIncluded.uproject`" $Map -game $Common"
}
$Info = New-Object System.Diagnostics.ProcessStartInfo $Program, $All
$Info.UseShellExecute = $true
$Game = [System.Diagnostics.Process]::Start($Info)
$Game.PriorityClass = "BelowNormal"
Write-Output "pid $($Game.Id)"
$End = (Get-Date).AddMinutes($Minutes)
while (-not $Game.WaitForExit(5000)) {
	# The user's game comes first: anything running the game that a test did not start.
	$Theirs = if ($Yield) { Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(UnrealEditor|DaylightNotIncluded)' -and $_.Name -notmatch 'Cmd' -and $_.CommandLine -notmatch '-DNI(Playtest|Shots|Perf)|-unattended|-nullrhi' } }
	$Why = if ($Theirs) { "stopped: the user started playing" } elseif ((Get-Date) -gt $End) { "stopped after $Minutes minutes" } else { "" }
	if ($Why) { & taskkill.exe /PID $Game.Id /T /F | Out-Null; Write-Output $Why; exit 3 }
}
Write-Output "exit code $($Game.ExitCode)"
exit $Game.ExitCode
