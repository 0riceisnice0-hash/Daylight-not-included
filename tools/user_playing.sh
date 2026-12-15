# Source this. user_playing: true while a game runs that this project's tests did not start (Builds/Early Beta or any beta).
# wait_for_user: holds anything that renders until it has closed.
user_playing() {
	powershell.exe -NoProfile -Command "if (Get-CimInstance Win32_Process | Where-Object { \$_.Name -match '^(UnrealEditor|DaylightNotIncluded)' -and \$_.Name -notmatch 'Cmd' -and \$_.CommandLine -notmatch '-DNI(Playtest|Shots|Perf)|-unattended|-nullrhi' }) { exit 0 } else { exit 1 }"
}
wait_for_user() {
	user_playing && echo "waiting: the user is playing"
	while user_playing; do sleep 15; done
}
