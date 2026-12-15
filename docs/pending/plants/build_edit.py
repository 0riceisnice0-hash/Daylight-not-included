"""Build menu in the player's hands (Beta 2). Needs role 3's Choose/StopBuilding/GetChosen and role 4's ADNIHUD::ToggleBuildMenu.
usage: python build_edit.py <project root>"""
import os, sys
ROOT = sys.argv[1]; files = {}; ends = {}
def load(p):
    if p not in files:
        raw = open(os.path.join(ROOT, p), encoding="utf8", newline="").read(); ends[p] = "\r\n" if "\r\n" in raw else "\n"; files[p] = raw.replace("\r\n", "\n")
    return files[p]
def sub(p, a, b):
    s = load(p); assert s.count(a) == 1, (p, s.count(a), a[:90]); files[p] = s.replace(a, b)
CC, PH, PC = "Source/DNI/Player/DNICharacter.cpp", "Source/DNI/Player/DNIPlayerController.h", "Source/DNI/Player/DNIPlayerController.cpp"
# A chosen item is in the hands whatever the hotbar holds: no watering, no planting.
sub(CC, "	const EDNIHeldTool Wanted = bHandsBusy ? EDNIHeldTool::Nothing : ToolFor(Inventory->GetHeld());",
        "	const EDNIHeldTool Wanted = bHandsBusy ? EDNIHeldTool::Nothing\n		: !Placement->GetChosen().IsNone() ? EDNIHeldTool::Buildable : ToolFor(Inventory->GetHeld());")
sub(CC, "	if (Tool == EDNIHeldTool::Buildable)\n	{\n		const bool bPlaced = Placement->PressPlace();",
        "	if (Tool == EDNIHeldTool::Buildable || Placement->IsPlacing())\n	{\n		const bool bPlaced = Placement->PressPlace();")
sub(PH, "	void HandleFineOn() { bFineMouse = true; }\n", "	void HandleFineOn();\n	void HandleBuild();\n	/** Number keys, wheel, Escape and right mouse put a chosen build item away first, and do nothing else on that press. */\n	bool StopBuilding();\n")
sub(PC, "	Button(TEXT(\"IA_Rotate\"), EKeys::R,", "	Button(TEXT(\"IA_Build\"), EKeys::B, &ADNIPlayerController::HandleBuild);\n	Button(TEXT(\"IA_Rotate\"), EKeys::R,")
sub(PC, "void ADNIPlayerController::HandleSlot(int32 Slot)\n{\n	ADNICharacter* Farmer = GetFarmer();\n", """bool ADNIPlayerController::StopBuilding()
{
	ADNICharacter* Farmer = GetFarmer();
	if (!Farmer || Farmer->GetPlacement()->GetChosen().IsNone())
	{
		return false;
	}
	Farmer->ReleaseUse();
	Farmer->GetPlacement()->StopBuilding();
	return true;
}

void ADNIPlayerController::HandleFineOn()
{
	if (!StopBuilding())
	{
		bFineMouse = true;
	}
}

void ADNIPlayerController::HandleBuild()
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (HUD && !HUD->IsInMainMenu())
	{
		EndAdjust();
		HUD->ToggleBuildMenu();
	}
}

void ADNIPlayerController::HandleSlot(int32 Slot)
{
	if (StopBuilding())
	{
		return;
	}
	ADNICharacter* Farmer = GetFarmer();
""")
sub(PC, "	if (IsAdjusting())\n	{\n		EndAdjust();\n		return;\n	}\n	HandleMenu();", "	if (StopBuilding())\n	{\n		return;\n	}\n	if (IsAdjusting())\n	{\n		EndAdjust();\n		return;\n	}\n	HandleMenu();")
sub(PC, """			if (Farmer->GetPlacement()->IsGhostValid())
			{
				Say(KeyLeft, LOCTEXT("HintPlace", "Place"));
			}
			Say(LOCTEXT("KeyR", "R"), LOCTEXT("HintTurn", "Turn"));
""", """			if (!Farmer->GetPlacement()->IsPlacing())
			{
				break;
			}
			if (Farmer->GetPlacement()->IsGhostValid())
			{
				Say(KeyLeft, LOCTEXT("HintPlace", "Place"));
			}
			Say(LOCTEXT("KeyR", "R"), LOCTEXT("HintTurn", "Turn"));
			if (!Farmer->GetPlacement()->GetChosen().IsNone())
			{
				Say(KeyRight, LOCTEXT("HintStopBuilding", "Put away"));
			}
""")
for p, s in files.items(): open(os.path.join(ROOT, p), "w", encoding="utf8", newline=ends[p]).write(s)
print("edited", len(files), "files")
