#!/bin/bash
# Role 5 only: the scripted playthrough, off-screen, below normal priority. Prints every step. Exit 0 only if all passed.
# Usage: sh tools/playtest.sh [packaged exe]      Results: Saved/Playtest (copied there from a package too)
# Valley route: DNI_PLAYTEST=valley sh tools/playtest.sh
# Beta 2 route in the Hollow: DNI_PLAYTEST=b2 sh tools/playtest.sh [exe]   (adds -DNIBeta2; with DNI_MAP for a trial map)
cd "$(dirname "$0")/.." || exit 1
. tools/lock.sh
. tools/user_playing.sh; wait_for_user
take_run_slot playtest   # (lead, 20 Dec) a game run, not exclusive: pictures and lands keep going
# one playtest at a time (they share report files)
until mkdir Saved/.playtest_only 2>/dev/null; do _o=$(cat Saved/.playtest_only/pid 2>/dev/null); [ -n "$_o" ] && ! kill -0 "$_o" 2>/dev/null && rm -rf Saved/.playtest_only; sleep 3; done
echo $$ > Saved/.playtest_only/pid; trap "rm -rf Saved/.playtest_only '$_slot'" EXIT INT TERM
extra=""; [ "$DNI_PLAYTEST" = b2 ] && extra=" -DNIBeta2"
# VALLEY (FARM): DNI_PLAYTEST=valley sh tools/playtest.sh   the playable-proof route; DNI_MAP=/Game/Maps/Valley by default, or a test map
# (e.g. MSYS_NO_PATHCONV=1 DNI_MAP=/Engine/Maps/Templates/Template_Default: stand-in ridge collector, labelled TEST MAP in the log).
if [ "$DNI_PLAYTEST" = valley ]; then extra=" -DNIValleyRun -DNIValley"; export DNI_MAP="${DNI_MAP:-/Game/Maps/Valley}"; export DNI_PLAYTEST_QUICK=1; fi
saved=Saved
if [ -n "$1" ]; then
	# The exe at the top of a package only starts the real one; go straight to that for a trustworthy exit code.
	exe="$(dirname "$1")/DaylightNotIncluded/Binaries/Win64/DaylightNotIncluded.exe"
	saved="$(dirname "$1")/DaylightNotIncluded/Saved"
fi
rm -f "$saved/Playtest/report.json" "$saved/Playtest/closing.txt" Saved/playtest_first.log
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIPlaytest$extra" -Minutes 35 ${exe:+-Exe "$(cygpath -w "$exe")"}
[ -n "$1" ] && { rm -rf Saved/Playtest; cp -r "$saved/Playtest" Saved/Playtest; }
python tools/playtest_report.py Saved/Playtest/report.json; good=$?
# The first game ended by having its window closed. Start it again: Continue must bring everything back, bag included.
if [ -n "$DNI_PLAYTEST_QUICK" ]; then
	echo "QUICK: save-on-close relaunches skipped"
elif [ -f "$saved/Playtest/closing.txt" ]; then
	cp "$saved/Logs/DaylightNotIncluded.log" Saved/playtest_first.log
	# The damaged-pair fixture is a Beta 1 (old-format) farm, which Beta 2 reads as an old farm: the b2 route skips it until a v3 pair exists.
	[ "$DNI_PLAYTEST" = b2 ] || for f in dni dni.old; do [ -f "Saved/UserSave_2352/Farm1.$f" ] && cp "Saved/UserSave_2352/Farm1.$f" "$saved/SaveGames/Valley/Test/Farm2.$f"; done
	for last in "" " -DNILastStart"; do      # the second start leaves by the button to the desktop, the third looks at what that kept
		rm -f "$saved/PlaytestClose/report.json"
		powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIPlaytest$extra -DNIAfterClose$last" -Minutes 5 ${exe:+-Exe "$(cygpath -w "$exe")"}
		[ -n "$1" ] && { rm -rf Saved/PlaytestClose; cp -r "$saved/PlaytestClose" Saved/PlaytestClose; }
		python tools/playtest_report.py Saved/PlaytestClose/report.json || good=1
	done
	rm -f "$saved"/SaveGames/Valley/Test/Farm2.*
else
	echo "FAILED: this build did not close its window at the end, so saving on close is not proven"; good=1
fi
# An ensure does not stop the game but freezes it while it writes a report: never acceptable in a beta.
if grep -hE "Ensure condition failed|ValidateLineLayout" "$saved"/Logs/DaylightNotIncluded.log Saved/playtest_first.log 2>/dev/null | sort | uniq -c | cut -c1-300 | grep .; then echo "FAILED: engine checks failed, see above"; good=1; fi
exit $good
