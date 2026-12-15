def sub(p, pairs):
    raw=open(p,'rb').read(); crlf=b'\r\n' in raw; s=raw.decode('utf-8').replace('\r\n','\n')
    for a,b in pairs:
        assert s.count(a)==1,(p,a,s.count(a)); s=s.replace(a,b)
    open(p,'wb').write((s.replace('\n','\r\n') if crlf else s).encode('utf-8'))
T='Source/DNI/Testing/DNIPlaytestRunner'
sub(T+'.h',[
("	void StepRoam();\n","""	void StepRoam();
	/** Second start, -DNIAfterClose: Continue must bring back what was there when the first one's window was closed. */
	void StepAfterClose();
	/** What Alt+F4 and the X do. Ends the game, so it comes after the report. */
	void CloseWindow();
"""),
("	bool bFinished = false;\n","	bool bFinished = false;\n	bool bAfterClose = false;\n"),
])
sub(T+'.cpp',[
('#include "Misc/EngineVersion.h"\n','#include "Misc/EngineVersion.h"\n#include "Misc/FileHelper.h"\n'),
("	, OutputDir(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT(\"Playtest\"))))\n",
 "	, OutputDir(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), FParse::Param(FCommandLine::Get(), TEXT(\"DNIAfterClose\")) ? TEXT(\"PlaytestClose\") : TEXT(\"Playtest\"))))\n"),
("	DeclareSteps();\n	Report.RunValue(TEXT(\"engine\")","	bAfterClose = FParse::Param(FCommandLine::Get(), TEXT(\"DNIAfterClose\"));\n	DeclareSteps();\n	Report.RunValue(TEXT(\"engine\")"),
("	UE_LOG(LogDNI, Display, TEXT(\"[Playtest] finished: %s\"), bPassed ? TEXT(\"PASSED\") : TEXT(\"FAILED\"));\n",
"""	UE_LOG(LogDNI, Display, TEXT("[Playtest] finished: %s"), bPassed ? TEXT("PASSED") : TEXT("FAILED"));
	if (!bAfterClose && Saves() && Saves()->IsPlaying() && Body.IsValid() && World.IsValid() && !World->bIsTearingDown)
	{
		CloseWindow();
		return;
	}
"""),
("// ---------------------------------------------------------------- step machine\n",
"""void FDNIPlaytestRunner::CloseWindow()
{
	TArray<FString> Lines = Describe();
	Lines.Insert(Feet().ToString(), 0);
	FFileHelper::SaveStringArrayToFile(Lines, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Playtest"), TEXT("closing.txt")));
	UE_LOG(LogDNI, Display, TEXT("[Playtest] closing the window"));
	const UGameViewportClient* Viewport = World->GetGameViewport();
	const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
	if (Window && Window->GetNativeWindow())
	{
		FSlateApplication::Get().OnWindowClose(Window->GetNativeWindow().ToSharedRef());
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("[Playtest] there is no window to close"));
		FPlatformMisc::RequestExitWithStatus(true, ExitFailed, TEXT("DNIPlaytest"));
	}
}

// ---------------------------------------------------------------- step machine
"""),
("	Add(TEXT(\"main menu, new game\"), 60.0","	if (bAfterClose)\n	{\n		Add(TEXT(\"continue after the window was closed\"), 90.0, &FDNIPlaytestRunner::StepAfterClose);\n		return;\n	}\n	Add(TEXT(\"main menu, new game\"), 60.0"),
("void FDNIPlaytestRunner::StepRoam()\n{\n","""void FDNIPlaytestRunner::StepAfterClose()
{
	const TSharedRef<TArray<FString>> Before = MakeShared<TArray<FString>>();
	Once(TEXT("what was there"), [this, Before]()
	{
		if (!FFileHelper::LoadFileToStringArray(*Before, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Playtest"), TEXT("closing.txt"))) || Before->Num() < 3)
		{
			AbortStep(TEXT("the run before this one did not get as far as closing its window"));
			return;
		}
		// tools/playtest.sh puts a real damaged pair in slot 1: the newer file, 1568 s played, has no bag; the older, 1560 s, is whole.
		if (FPaths::FileExists(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames/Test/Farm2.dni"))))
		{
			const FDNISaveSlotInfo Info = Saves()->GetSlotInfo(1);
			Report.Check(TEXT("whole_older_save_beats_damaged_newer"), Info.bUsed && !Info.bUnreadable && FMath::Abs(Info.PlaySeconds - 1560.f) < 3.f, FString::Printf(TEXT("%.0f s played"), Info.PlaySeconds));
		}
	});
	Click(ContinueText);
	Do(TEXT("the farm loads"), 60.0, [this]() { return Saves()->IsPlaying() && Body.IsValid() && Bed.IsValid(); });
	Wait(0.5);
	Once(TEXT("compare"), [this, Before]()
	{
		FVector Was = FVector::ZeroVector;
		Was.InitFromString((*Before)[0]);
		const TArray<FString> Loaded = Describe();
		TArray<FString> Lost, Extra;
		for (int32 i = 1; i < Before->Num(); ++i)
		{
			if (!(*Before)[i].IsEmpty() && !Loaded.Contains((*Before)[i]))
			{
				Lost.Add((*Before)[i]);
			}
		}
		for (const FString& Line : Loaded)
		{
			if (!Before->Contains(Line))
			{
				Extra.Add(Line);
			}
		}
		Report.Check(TEXT("everything_came_back"), Lost.IsEmpty() && Extra.IsEmpty(),
			FString::Printf(TEXT("%d lines; before only: [%s]; after only: [%s]"), Before->Num() - 1, *FString::Join(Lost, TEXT(" | ")), *FString::Join(Extra, TEXT(" | "))));
		Report.Check(TEXT("same_place"), FVector::Dist(Feet(), Was) < 15.0, FString::Printf(TEXT("%.0f cm apart"), FVector::Dist(Feet(), Was)));
	});
	Shot(TEXT("after_the_window_was_closed"));
}

void FDNIPlaytestRunner::StepRoam()
{
"""),
])
p='tools/playtest.sh'; s=open(p,encoding='utf-8').read()
a="# An ensure does not stop the game"
assert s.count(a)==1
s=s.replace(a,'''# The first game ended by having its window closed. Start it again: Continue must bring everything back, bag included.
if [ -f "$saved/Playtest/closing.txt" ]; then
	cp "$saved/Logs/DaylightNotIncluded.log" Saved/playtest_first.log
	for f in dni dni.old; do [ -f "Saved/UserSave_2352/Farm1.$f" ] && cp "Saved/UserSave_2352/Farm1.$f" "$saved/SaveGames/Test/Farm2.$f"; done
	rm -f "$saved/PlaytestClose/report.json"
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/run_game.ps1 -GameArgs "-DNIPlaytest -DNIAfterClose" -Minutes 5 ${exe:+-Exe "$(cygpath -w "$exe")"}
	[ -n "$1" ] && { rm -rf Saved/PlaytestClose; cp -r "$saved/PlaytestClose" Saved/PlaytestClose; }
	python tools/playtest_report.py Saved/PlaytestClose/report.json || good=1
	rm -f "$saved"/SaveGames/Test/Farm2.*
else
	echo "FAILED: this build did not close its window at the end, so saving on close is not proven"; good=1
fi
'''+a)
s=s.replace('rm -f "$saved/Playtest/report.json"','rm -f "$saved/Playtest/report.json" "$saved/Playtest/closing.txt"',1)
s=s.replace('"$saved"/Logs/DaylightNotIncluded.log | sort','"$saved"/Logs/DaylightNotIncluded.log Saved/playtest_first.log 2>/dev/null | sort')
open(p,'w',encoding='utf-8',newline='\n').write(s)
print('ok')
