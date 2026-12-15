"""First-harvest fix on top of b2a_edit.py. usage: python harvest_edit.py <project root>"""
import os, sys
ROOT = sys.argv[1]; files = {}; ends = {}
def load(p):
    if p not in files:
        raw = open(os.path.join(ROOT, p), encoding="utf8", newline="").read(); ends[p] = "\r\n" if "\r\n" in raw else "\n"; files[p] = raw.replace("\r\n", "\n")
    return files[p]
def sub(p, a, b, n=1):
    s = load(p); assert s.count(a) == n, (p, s.count(a), a[:90]); files[p] = s.replace(a, b)
D = "Source/DNI/"
CH, CC, PH, PC = D + "Player/DNICharacter.h", D + "Player/DNICharacter.cpp", D + "Player/DNIPlayerController.h", D + "Player/DNIPlayerController.cpp"
RH, RC = D + "Crops/DNICropPlant.h", D + "Crops/DNICropPlant.cpp"
# watering
sub(CH, "float SoakPerSecond = 1.1f;", "float SoakPerSecond = 2.f;\n	/** One click pours this long, enough for a whole soaking. The water needs a moment to get there. */\n	UPROPERTY(EditAnywhere, Category = \"DNI|Water\") float ShortestPour = 1.1f;")
sub(CH, "	bool bPouring = false;\n", "	bool bPouring = false;\n	float PourLeft = 0.f;\n")
sub(CC, "	bUsing = true;\n", "	bUsing = true;\n	PourLeft = Tool == EDNIHeldTool::WateringCan ? ShortestPour : 0.f;\n")
sub(CC, "		ReleaseUse();\n	}\n	Placement->SetAllowed(!bBusy);", "		ReleaseUse();\n		PourLeft = 0.f;\n	}\n	Placement->SetAllowed(!bBusy);")
sub(CC, "	const bool bWants = bHoldingCan && bUsing && Water > 0.f;\n", "	PourLeft = bHoldingCan ? FMath::Max(0.f, PourLeft - DeltaSeconds) : 0.f;\n	const bool bWants = bHoldingCan && (bUsing || PourLeft > 0.f) && Water > 0.f;\n")
sub(RH, "	/** Soaked to bone dry. */\n", "	/** Soaked to bone dry. Long enough to light three plants one after another, slowly, on one watering. */\n")
sub(RH, "float SecondsToDry = 140.f;", "float SecondsToDry = 360.f;")
# forgiving light
sub(RH, "	/** At and above this the plant grows at full speed. The hand mirror gives a centred seedling 0.15 to 0.17, so there is room to wobble. */\n", "	/** At and above this the plant grows at full speed. The hand mirror gives a centred seedling two to three times as much, so a patch 30 cm off still does it. */\n")
sub(RH, "float FullIntensity = 0.13f;", "float FullIntensity = 0.07f;")
sub(RC, ", 0.f, 1.f), 0.7f);", ", 0.f, 1.f), 0.5f);")
sub(RC, "	/** The receptor never gets smaller than the seedling's mound, or so wide that neighbours share it. */\n	constexpr float ReceptorMinHeight = 22.f;\n	constexpr float ReceptorMinHalf = 17.f;\n	constexpr float ReceptorMaxHalf = 22.f;\n",
"	/** The receptor is much bigger than a seedling, so beginners hit it, and never so wide that neighbours overlap. */\n	constexpr float ReceptorMinHeight = 40.f;\n	constexpr float ReceptorMinHalf = 24.f;\n	constexpr float ReceptorMaxHalf = 26.f;\n	constexpr float LookMinHeight = 22.f;\n")
sub(RC, "		LookTarget->SetBoxExtent(FVector(40.f, 26.f, 0.5f * Height), false);\n		LookTarget->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Height));\n	}\n}",
"	}\n	const float Look = FMath::RoundToFloat(FMath::Max(bPlanted ? CurrentHeight : 0.f, LookMinHeight));\n	if (!FMath::IsNearlyEqual(LookTarget->GetUnscaledBoxExtent().Z, 0.5 * Look, 0.1))\n	{\n		LookTarget->SetBoxExtent(FVector(40.f, 26.f, 0.5f * Look), false);\n		LookTarget->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Look));\n	}\n}")
sub(RC, "		// Easier to look at than to light: the whole spot, front to back.\n", "")
# markers: urgent drop, growing chevrons
sub(RH, "	/** Water, sun, ripe: how far", "	/** Water, sun, ripe, growing: how far")
sub(RH, "float MarkerShown[3] = {};", "float MarkerShown[4] = {};"); sub(RH, "float MarkerCheer[3] = {};", "float MarkerCheer[4] = {};")
sub(RH, "TObjectPtr<UStaticMeshComponent> RipeMarker;\n", "TObjectPtr<UStaticMeshComponent> RipeMarker;\n	UPROPERTY(VisibleAnywhere, Category = \"DNI\") TObjectPtr<UStaticMeshComponent> GrowMarker;\n")
sub(RC, "	RipeMarker = MakeMesh(TEXT(\"RipeMarker\"));\n", "	RipeMarker = MakeMesh(TEXT(\"RipeMarker\"));\n	GrowMarker = MakeMesh(TEXT(\"GrowMarker\"));\n")
sub(RC, "SunMarker.Get(), RipeMarker.Get() })", "SunMarker.Get(), RipeMarker.Get(), GrowMarker.Get() })")
sub(RC, "	Dress(RipeMarker, TEXT(\"SM_Marker_Ripe\"), 6.0);\n", "	Dress(RipeMarker, TEXT(\"SM_Marker_Ripe\"), 6.0);\n	Dress(GrowMarker, TEXT(\"SM_Marker_Grow\"), 6.0);\n")
sub(RC, "	bool bWanted[3] = {};\n", "	bool bWanted[4] = {};\n	bool bLitButDry = false;\n")
sub(RC, "			bWanted[2] |= Plant->HasRipeFruit() && Distance > RipeMarkerFrom;\n", "			bWanted[2] |= Plant->HasRipeFruit() && Distance > RipeMarkerFrom;\n			bWanted[3] |= Plant->IsGrowing();\n			bLitButDry |= Plant->NeedsWater() && Plant->IsBeingFed();\n")
sub(RC, "	bWanted[1] &= !(bWanted[0] && bWanted[2]);\n", "	bWanted[1] &= !(bWanted[0] && bWanted[2]);\n	bWanted[3] &= bWanted[0] + bWanted[1] + bWanted[2] < 2;\n")
sub(RC, "Icons[3] = { DropMarker, SunMarker, RipeMarker };", "Icons[4] = { DropMarker, SunMarker, RipeMarker, GrowMarker };")
sub(RC, "(bWanted[0] + bWanted[1] + bWanted[2] - 1);", "(bWanted[0] + bWanted[1] + bWanted[2] + bWanted[3] - 1);")
sub(RC, "	for (int32 k = 0; k < 3; ++k)\n", "	for (int32 k = 0; k < 4; ++k)\n")
sub(RC, "			Icons[k]->SetWorldLocationAndRotation(Above + Across * ((bWanted[k] ? Offset : 0.0) * Scale), Facing);\n			Icons[k]->SetWorldScale3D(FVector(Full * Scale * Size));\n",
"""			// Light is here and only water is missing: the drop jumps at whoever is aiming. Growing: the arrows keep climbing.
			const double Shout = k == 0 && bLitButDry ? 1.5 + 0.25 * FMath::Sin(Clock * 9.0) : 1.0;
			const double Climb = k == 3 ? 3.0 * FMath::Frac(Clock * 1.1) - 1.5 : 0.0;
			const double Lift = (Climb + 4.0 * (Shout - 1.0)) * Scale;
			Icons[k]->SetWorldLocationAndRotation(Above + Across * ((bWanted[k] ? Offset : 0.0) * Scale) + FVector(0.0, 0.0, Lift), Facing);
			Icons[k]->SetWorldScale3D(FVector(Full * Scale * Size * Shout));
""")
# words while aiming
sub(PH, "	void UpdateHints();\n", "	void UpdateHints();\n	/** The lit plant nearest to where the player looks, while aiming light. */\n	const class ADNICropPlant* FindLitPlant() const;\n")
sub(PC, "#include \"Core/DNITypes.h\"\n", "#include \"Core/DNITypes.h\"\n#include \"Crops/DNICropPlant.h\"\n")
sub(PC, "#include \"Engine/World.h\"\n", "#include \"Engine/World.h\"\n#include \"EngineUtils.h\"\n")
sub(PC, "void ADNIPlayerController::UpdateHints()\n", """const ADNICropPlant* ADNIPlayerController::FindLitPlant() const
{
	const ADNICharacter* Farmer = GetFarmer();
	const bool bHandMirror = Farmer && Farmer->GetHeldTool() == EDNIHeldTool::HandMirror && Farmer->GetHandMirror()->IsLit();
	if (!bHandMirror && !IsAdjusting())
	{
		return nullptr;
	}
	FVector Eye;
	FRotator View;
	GetPlayerViewPoint(Eye, View);
	const ADNICropPlant* Best = nullptr;
	double BestDot = FMath::Cos(FMath::DegreesToRadians(15.0));
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		const double Dot = FVector::DotProduct(View.Vector(), (It->GetReceptorBounds().GetCenter() - Eye).GetSafeNormal());
		if (It->IsPlanted() && It->IsBeingFed() && Dot > BestDot)
		{
			BestDot = Dot;
			Best = *It;
		}
	}
	return Best;
}

void ADNIPlayerController::UpdateHints()
""")
sub(PC, "	HintKey = Hints.IsEmpty() ? FText::GetEmpty() : Hints[0].Key;\n", """	if (const ADNICropPlant* Plant = Farmer && !IsBlocked() && Held.Note.IsEmpty() ? FindLitPlant() : nullptr)
	{
		Held.bWarn = Plant->NeedsWater();
		Held.Note = Held.bWarn ? LOCTEXT("PlantDry", "Needs water") : Plant->IsGrowing() ? LOCTEXT("PlantGrowing", "Growing") : FText::GetEmpty();
	}

	HintKey = Hints.IsEmpty() ? FText::GetEmpty() : Hints[0].Key;
""")
# the marker mesh
T = "Art/tools/tools.py"
sub(T, "\n\n_up = common.update_manifest", '''

@asset("SM_Marker_Grow", "centre, faces both ways along X", "none", .35)
def f(m):
    for z in (-2.6, 1.7):
        o = [(-3.9, z - 1.1), (0, z + 2.4), (3.9, z - 1.1), (3.9, z - 3.1 + .6), (0, z + .4), (-3.9, z - 2.5)]; n = 6; V = [[x, *p] for x in (-.7, .7) for p in o]
        # Two quads a side: a chevron is not convex.
        m.add(V, [[0, 1, 4, 5], [1, 2, 3, 4], [11, 10, 7, 6], [10, 9, 8, 7]] + [[(i + 1) % n, i, i + n, (i + 1) % n + n] for i in range(n)], "M_Marker_Leaf")


_up = common.update_manifest''')
for p, s in files.items(): open(os.path.join(ROOT, p), "w", encoding="utf8", newline=ends[p]).write(s)
print("edited", len(files), "files")
