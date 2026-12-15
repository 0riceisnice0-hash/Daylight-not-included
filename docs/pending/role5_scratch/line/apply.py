import sys, shutil, os
root, here = sys.argv[1], sys.argv[2]
def sub(path, pairs):
    s = open(path, encoding='utf-8').read()
    for a, b in pairs:
        assert s.count(a) == 1, (path, a, s.count(a))
        s = s.replace(a, b)
    open(path, 'w', encoding='utf-8', newline='\n').write(s)
h = root + '/Testing/DNIPlaytestRunner.h'
c = root + '/Testing/DNIPlaytestRunner.cpp'
sub(h, [
("	void StepRoam();\n", """	void StepRoam();

	// The belt line, -DNILineTest; DNIPlaytestLine.cpp
	struct FLineWatch
	{
		int32 Frames = 0, WorstSum = 0, MostRun = 0;
		double LeastGap = 1.e9, MostLight = 0.0;
		double LightAt = -1.0, DarkAt = -1.0, FullSpeedAt = -1.0, StillAt = -1.0, FirstAt = -1.0, LastAt = -1.0;
	};
	void DeclareLineSteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	void StepLineMirror();
	void StepLineBuild();
	void StepLineUndo();
	void StepLineDark();
	void StepLineRide();
	void StepLineBlocked();
	void StepLineReload();
	void StepLineLift();
	void StepLineRefund();
	ADNIMirror* LineMirror() const;
	void PlacePart(FName Item, const FVector2D& At, double Yaw);
	void ExpectBlocked(const TCHAR* Check, FName Item, const FVector2D& At, const FString& Words);
	void AimMirrorAt(const FString& What, TFunction<FVector()> Point);
	void AimAtPanel();
	void AimAway();
	/** Walks up to what stands there, looks at it and presses the key. */
	void UseMachine(const TCHAR* What, const FVector2D& At, const FKey& Key);
	void WatchLine(double Seconds, int32 Total, TFunction<bool()> Until, TSharedRef<FLineWatch> Out);
	void EmptyCrateAndRefill();
	void StopLoaded();
	void WatchPanel();
"""),
("	FVector SavedFeet = FVector::ZeroVector;\n", """	FVector SavedFeet = FVector::ZeroVector;
	bool bLineTest = false;
	bool bLineLit = false;
	double LineLitAt = -1.0, LineDarkAt = -1.0, LineStillAt = -1.0;
"""),
])
sub(c, [
("	DeclareSteps();\n	Report.RunValue(TEXT(\"engine\")", "	bLineTest = FParse::Param(FCommandLine::Get(), TEXT(\"DNILineTest\"));\n	DeclareSteps();\n	Report.RunValue(TEXT(\"engine\")"),
("	Add(TEXT(\"main menu, new game\"), 60.0", "	if (bLineTest)\n	{\n		DeclareLineSteps(Add);\n		return;\n	}\n	Add(TEXT(\"main menu, new game\"), 60.0"),
("		Watch();\n	}\n	if (!bFinished)", "		Watch();\n		if (bLineTest && !bFinished)\n		{\n			WatchPanel();\n		}\n	}\n	if (!bFinished)"),
])
shutil.copy(here + '/DNIPlaytestLine.cpp', root + '/Testing/DNIPlaytestLine.cpp')
print('applied')
sub(h, [("	// The belt line, -DNILineTest;", """	// A clumsy first harvest, -DNIHarvest=1 or 2; DNIPlaytestHarvest.cpp
	void DeclareHarvestSteps(int32 Which, TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	/** One press of this length with the can at a spot, then a look at the soil two seconds later. */
	void ClickWater(int32 Spot, double Press);
	void StepLearner();
	void StepLearnerSells();
	void StepNotes();
	void StepSloppyAim();
	void StepStaysWet();

	// The belt line, -DNILineTest;"""),
("	bool bLineTest = false;\n", "	double LearnerStart = 0.0;\n	bool bLineTest = false;\n")])
sub(c, [("	if (bLineTest)\n	{\n		DeclareLineSteps(Add);", "	int32 Harvest = 0;\n	if (FParse::Value(FCommandLine::Get(), TEXT(\"DNIHarvest=\"), Harvest))\n	{\n		DeclareHarvestSteps(Harvest, Add);\n		return;\n	}\n	if (bLineTest)\n	{\n		DeclareLineSteps(Add);"),
("	if (!bAfterClose && Saves()", "	if (!bAfterClose && !bLineTest && !FCString::Stristr(FCommandLine::Get(), TEXT(\"DNIHarvest=\")) && Saves()")])
shutil.copy(here + '/DNIPlaytestHarvest.cpp', root + '/Testing/DNIPlaytestHarvest.cpp')
print('harvest applied')
