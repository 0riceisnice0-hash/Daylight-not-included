# Prints the .uproject of a COPY of this project's compiled game code (D:\DNI_run\b<dll time>), made if missing.
# Anything that only USES the game code (test games, level builds, material scripts) opens that copy, so the DLL in this project
# is never locked and tools/land.sh can compile any time. Content, Config, Saved, DerivedDataCache, Source are junctions here.
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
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
Write-Output "$RunDir\DaylightNotIncluded.uproject"
