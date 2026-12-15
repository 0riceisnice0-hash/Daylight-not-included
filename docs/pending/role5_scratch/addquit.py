exec(open(r'C:/Users/zacpl/AppData/Local/Temp/claude/s/575876036419/scratchpad/addclose.py').read().split("T='Source")[0])
T='Source/DNI/Testing/DNIPlaytestRunner'
sub(T+'.h',[
("	void StepAfterClose();\n","	void StepAfterClose();\n	/** Leaves by the pause menu's button to the desktop. The start after that, -DNILastStart, compares once more. */\n	void StepQuit();\n	void NoteForNextStart() const;\n"),
("	bool bAfterClose = false;\n","	bool bAfterClose = false;\n	bool bQuitting = false;\n"),
])
sub(T+'.cpp',[
("	if (!bFinished)\n	{\n		Report.RunFail(TEXT(\"the game closed before","""	if (!bFinished && bQuitting)
	{
		bFinished = true;
		Report.Check(TEXT("the_game_quits"), true, TEXT("closed by the button"));
		Report.End(Now);
		Report.Save(true);
		return;
	}
	if (!bFinished)
	{
		Report.RunFail(TEXT("the game closed before"""),
("void FDNIPlaytestRunner::CloseWindow()\n{\n	TArray<FString> Lines","void FDNIPlaytestRunner::NoteForNextStart() const\n{\n	TArray<FString> Lines"),
("TEXT(\"closing.txt\")));\n	UE_LOG(LogDNI, Display, TEXT(\"[Playtest] closing the window\"));\n","TEXT(\"closing.txt\")));\n}\n\nvoid FDNIPlaytestRunner::CloseWindow()\n{\n	NoteForNextStart();\n	UE_LOG(LogDNI, Display, TEXT(\"[Playtest] closing the window\"));\n"),
("&FDNIPlaytestRunner::StepAfterClose);\n","""&FDNIPlaytestRunner::StepAfterClose);
		if (!FParse::Param(FCommandLine::Get(), TEXT("DNILastStart")))
		{
			Add(TEXT("quit to the desktop from the pause menu"), 60.0, &FDNIPlaytestRunner::StepQuit);
		}
"""),
("void FDNIPlaytestRunner::StepRoam()\n{\n","""void FDNIPlaytestRunner::StepQuit()
{
	// Somewhere else, so that an old save would show.
	WalkTo(TEXT("the start"), FVector2D(-900.0, 250.0), 30.0, true);
	Do(TEXT("stand still"), 3.0, [this]() { return Body->GetVelocity().Size() < 1.0; });
	PressKey(EKeys::Escape);
	Do(TEXT("Esc opens the pause menu"), 5.0, [this]() { return FindText(QuitText).IsValid(); });
	Once(TEXT("note what is there"), [this]()
	{
		NoteForNextStart();
		bQuitting = true;
	});
	Click(QuitText);
	Wait(15.0);
	Once(TEXT("still here"), [this]() { bQuitting = false; AbortStep(TEXT("the button did not close the game")); });
}

void FDNIPlaytestRunner::StepRoam()
{
"""),
("	const FString LeaveText(","	const FString QuitText(TEXT(\"Save and quit to desktop\"));\n	const FString LeaveText("),
])
p='tools/playtest.sh'; s=open(p,encoding='utf-8').read()
i=s.index('	rm -f "$saved/PlaytestClose/report.json"'); j=s.index('	rm -f "$saved"/SaveGames/Test/Farm2.*')
s=s[:i]+'''	for last in "" " -DNILastStart"; do      # the second start leaves by the button to the desktop, the third looks at what that kept
		rm -f "$saved/PlaytestClose/report.json"
		powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIPlaytest -DNIAfterClose$last" -Minutes 5 ${exe:+-Exe "$(cygpath -w "$exe")"}
		[ -n "$1" ] && { rm -rf Saved/PlaytestClose; cp -r "$saved/PlaytestClose" Saved/PlaytestClose; }
		python tools/playtest_report.py Saved/PlaytestClose/report.json || good=1
	done
'''+s[j:]
open(p,'w',encoding='utf-8',newline='\n').write(s)
print('ok')
