"""Beta 2a edits. usage: python b2a_edit.py <project root>. Every replacement must match exactly once or nothing is written."""
import os, re, sys
ROOT = sys.argv[1]
files = {}
ends = {}


def load(p):
    if p not in files:
        raw = open(os.path.join(ROOT, p), encoding="utf8", newline="").read()
        ends[p] = "\r\n" if "\r\n" in raw else "\n"
        files[p] = raw.replace("\r\n", "\n")
    return files[p]


def sub(p, a, b, n=1):
    s = load(p)
    assert s.count(a) == n, (p, s.count(a), a[:90])
    files[p] = s.replace(a, b)


def between(p, a, b, new):
    s = load(p); i = s.index(a); j = s.index(b, i)
    files[p] = s[:i] + new + s[j:]


CH, CC = "Source/DNI/Player/DNICharacter.h", "Source/DNI/Player/DNICharacter.cpp"
PH, PC = "Source/DNI/Player/DNIPlayerController.h", "Source/DNI/Player/DNIPlayerController.cpp"
RH, RC = "Source/DNI/Crops/DNICropPlant.h", "Source/DNI/Crops/DNICropPlant.cpp"
AR = "Source/DNI/Player/DNIArt.h"

# ---------------------------------------------------------------- one speed
sub(CH, "	bool IsRunning() const { return bRunning; }\n", "")
sub(CH, "	void SetRunning(bool bRun);\n", "")
sub(CH, "	/** Both hands on a piece of equipment: tools go down, steps get shorter. */", "	/** Both hands on a piece of equipment: tools go down. */")
sub(CH, "	bool bRunning = false;\n", "")
s = load(CH)
for name in ("RunSpeed", "BusyWalkSpeed"):
    s, n = re.subn(r"[^\n]*float " + name + r" = [^\n]*\n", "", s); assert n == 1, name
s, n = re.subn(r"float WalkSpeed = [\d.]+f;", "float JogSpeed = 450.f;", s); assert n == 1
s, n = re.subn(r"float StrideLength = [\d.]+f;", "float StrideLength = 140.f;", s); assert n == 1
files[CH] = s
between(CC, "void ADNICharacter::SetRunning(bool bRun)", "void ADNICharacter::SetHandsBusy", "")
sub(CC, "	SetRunning(bRunning);\n", "")
files[CC] = load(CC).replace("WalkSpeed", "JogSpeed").replace("MaxJogSpeed", "MaxWalkSpeed")
sub(CC, "Move->MaxAcceleration = 1400.f;", "Move->MaxAcceleration = 2600.f;")
sub(CC, "Move->BrakingDecelerationWalking = 1300.f;", "Move->BrakingDecelerationWalking = 2200.f;")
sub(PH, "	void HandleRunOn() { bRunKey = true; }\n	void HandleRunOff() { bRunKey = false; }\n", "")
sub(PH, "	bool bRunKey = false;\n", "")
sub(PC, "	Button(TEXT(\"IA_Run\"), EKeys::LeftShift, &ADNIPlayerController::HandleRunOn, &ADNIPlayerController::HandleRunOff);\n", "")
sub(PC, "		Farmer->SetRunning(bRunKey && !bBlocked);\n", "")
sub(PC, "bFineMouse || bRunKey ?", "bFineMouse ?")
# The step aside is ours, not the player's, so it stays gentle.
sub(PC, "	Body->AddMovementInput(Right, SidestepSide);", "	Body->AddMovementInput(Right, SidestepSide * 0.35f);")

# ---------------------------------------------------------------- sounds
sub(AR, "#include \"Materials/MaterialInterface.h\"\n", "#include \"Materials/MaterialInterface.h\"\n#include \"Sound/SoundBase.h\"\n")
sub(AR, "	inline UStaticMesh* Shape(", """	inline USoundBase* Sound(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	inline UStaticMesh* Shape(""")
sub(CC, "	GiveStartingKit();\n}\n\nvoid ADNICharacter::GiveStartingKit", """	if (!RefillSound)
	{
		RefillSound = DNIArt::Sound(TEXT("S_Water_Fill"));
	}
	GiveStartingKit();
}

void ADNICharacter::GiveStartingKit""")
sub(PC, "#include \"Player/DNICharacter.h\"\n", "#include \"Player/DNIArt.h\"\n#include \"Player/DNICharacter.h\"\n")
sub(PC, "	Super::BeginPlay();\n", """	Super::BeginPlay();
	if (!GrabSound)
	{
		GrabSound = DNIArt::Sound(TEXT("S_Mirror_Grab"));
	}
	if (!ReleaseSound)
	{
		ReleaseSound = DNIArt::Sound(TEXT("S_Mirror_Set"));
	}
""")

# ---------------------------------------------------------------- plant: pace and reaction
sub(RH, "float SecondsToRipen = 36.f;", "float SecondsToRipen = 15.f;")
sub(RH, "float SecondsToRegrow = 30.f;", "float SecondsToRegrow = 15.f;")
sub(RC, "	if (bLit && !bWasFed)\n	{\n		Kick(0.9f);\n		PlayAt(LightOnSound, GetActorLocation());\n", """	WakeRest = FMath::Max(0.f, WakeRest - DeltaSeconds);
	if (bLit && !bWasFed)
	{
		// A wobbling beam must not set it off again and again.
		if (WakeRest <= 0.f)
		{
			Kick(2.6f);
			PlayAt(LightOnSound, GetActorLocation());
		}
		WakeRest = 1.5f;
""")
sub(RC, "		Kick(0.8f);\n", "		Kick(1.7f);\n")
sub(RC, "		Kick(1.3f);\n", "		Kick(2.2f);\n")
sub(RC, "	Firmness += (WantFirm - Firmness) * Settle(DeltaSeconds, 0.8f);\n", """	Firmness += (WantFirm - Firmness) * Settle(DeltaSeconds, 0.35f);
	// Leaves fold in the dark and throw themselves open when light arrives. Without water they only half manage.
	const float WantWake = !bLit ? 0.f : IsWet() ? 1.f : 0.45f;
	Wake += (WantWake - Wake) * Settle(DeltaSeconds, WantWake > Wake ? 0.14f : 0.6f);
""")
sub(RC, "Settle(DeltaSeconds, 2.2f)", "Settle(DeltaSeconds, 1.1f)")
sub(RC, "	const float Tall = FMath::Lerp(0.80f, 1.f, Firmness) + 0.03f * Vigour + Breath + Pop;\n	const float Wide = 1.f + 0.06f * (1.f - Firmness) - 0.5f * (Breath + Pop);",
    "	const float Tall = FMath::Lerp(0.80f, 1.f, Firmness) * FMath::Lerp(0.93f, 1.04f, Wake) + Breath + Pop;\n	const float Wide = (1.f + 0.06f * (1.f - Firmness)) * FMath::Lerp(0.80f, 1.06f, Wake) - 0.4f * (Breath + Pop);")
sub(RH, "	float NearPlayer = 0.f;    // eases the markers in and out\n", """	float Wake = 0.f;          // 0 leaves folded in the dark .. 1 open to the light
	float WakeRest = 0.f;      // seconds until light may startle it again
	/** Water, sun, ripe: how far each marker is shown, and the seconds left of its goodbye when the need is met. */
	float MarkerShown[3] = {};
	float MarkerCheer[3] = {};
""")
sub(RH, "	UPROPERTY(VisibleAnywhere, Category = \"DNI\") TObjectPtr<UStaticMeshComponent> SunMarker;\n",
    "	UPROPERTY(VisibleAnywhere, Category = \"DNI\") TObjectPtr<UStaticMeshComponent> SunMarker;\n	UPROPERTY(VisibleAnywhere, Category = \"DNI\") TObjectPtr<UStaticMeshComponent> RipeMarker;\n")
sub(RH, "	/** Uses one seed from the player's bag. */", """	/** What it is short of, or has ready: the three things the markers say. */
	bool NeedsWater() const;
	bool NeedsLight() const;
	bool HasRipeFruit() const { return GetRipeFruitCount() > 0; }

	/** Uses one seed from the player's bag. */""")

sub(RC, "	SunMarker = MakeMesh(TEXT(\"SunMarker\"));\n	for (UStaticMeshComponent* Marker : { DropMarker.Get(), SunMarker.Get() })",
    "	SunMarker = MakeMesh(TEXT(\"SunMarker\"));\n	RipeMarker = MakeMesh(TEXT(\"RipeMarker\"));\n	for (UStaticMeshComponent* Marker : { DropMarker.Get(), SunMarker.Get(), RipeMarker.Get() })")
sub(RC, "	Dress(SunMarker, TEXT(\"SM_Marker_Sun\"), 6.0);\n", """	Dress(SunMarker, TEXT("SM_Marker_Sun"), 6.0);
	Dress(RipeMarker, TEXT("SM_Marker_Ripe"), 6.0);
	const auto Find = [](TObjectPtr<USoundBase>& Sound, const TCHAR* Name)
	{
		if (!Sound)
		{
			Sound = DNIArt::Sound(Name);
		}
	};
	Find(LightOnSound, TEXT("S_Plant_Wake"));
	Find(StageUpSound, TEXT("S_Plant_Grow"));
	Find(RipeSound, TEXT("S_Plant_Ripe"));
	Find(PickSound, TEXT("S_Plant_Pick"));
	Find(PlantSound, TEXT("S_Plant_Seed"));
""")
sub(RC, "	constexpr double MarkerRange = 330.0;\n	constexpr int32 SparkleCount = 6;\n", """	/** Markers keep one size on screen: this much of a centimetre per centimetre of distance, about 37 pixels at 1080p. */
	constexpr double MarkerScale = 0.004;
	constexpr double MarkerMinScale = 0.55;
	constexpr double MarkerWidth = 11.0;
	constexpr double MarkerRange = 7000.0;
	/** Nearer than this the fruit speaks for itself. */
	constexpr double RipeMarkerFrom = 350.0;
	constexpr float CheerTime = 0.35f;
	constexpr int32 SparkleCount = 9;
""")
sub(RC, "#include \"Camera/PlayerCameraManager.h\"\n", "#include \"Camera/PlayerCameraManager.h\"\n#include \"Crops/DNICropBed.h\"\n")
sub(RC, "bool ADNICropPlant::IsGrowing() const\n", """bool ADNICropPlant::NeedsWater() const
{
	return bPlanted && !IsWet() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::NeedsLight() const
{
	return bPlanted && !IsBeingFed() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::IsGrowing() const
""")
between(RC, "void ADNICropPlant::UpdateMarkers(float DeltaSeconds)", "	const bool bGlitter = IsGrowing();", """void ADNICropPlant::UpdateMarkers(float DeltaSeconds)
{
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* Camera = Viewer ? Viewer->PlayerCameraManager.Get() : nullptr;
	const FVector Eye = Camera ? Camera->GetCameraLocation() : GetActorLocation();
	const ADNICropBed* Bed = Cast<ADNICropBed>(GetOwner());
	// Measured to the bed, so that neighbours always agree on who shares with whom.
	const double Distance = FVector::Dist(Eye, Bed ? Bed->GetActorLocation() : GetActorLocation());
	const double Scale = FMath::Max(MarkerMinScale, Distance * MarkerScale);
	const double Clock = GetWorld()->GetTimeSeconds() + PlantIndex * 0.7;

	// Far away the icons outgrow the gaps between plants, so neighbours share a set, shown by the first of them.
	int32 Share = 1;
	int32 First = PlantIndex;
	if (Bed)
	{
		const double Needed = 2.1 * MarkerWidth * Scale / Bed->Spacing;
		Share = Needed <= 1.0 ? 1 : Needed <= 2.0 ? 2 : Needed <= 3.0 ? 3 : Bed->GetSpotCount();
		First = PlantIndex / Share * Share;
	}
	bool bWanted[3] = {};
	FVector Middle = FVector::ZeroVector;
	int32 Members = 0;
	for (int32 i = First; i < First + Share && First == PlantIndex && Camera && Distance < MarkerRange; ++i)
	{
		const ADNICropPlant* Plant = Share == 1 ? this : Bed->GetPlant(i);
		if (Plant && Plant->bPlanted)
		{
			bWanted[0] |= Plant->NeedsWater();
			bWanted[1] |= Plant->NeedsLight();
			bWanted[2] |= Plant->HasRipeFruit() && Distance > RipeMarkerFrom;
			Middle += Plant->GetActorLocation() + FVector(0.0, 0.0, Plant->CurrentHeight);
			++Members;
		}
	}
	Middle = Members > 0 ? Middle / Members : GetActorLocation() + FVector(0.0, 0.0, CurrentHeight);
	// Room for two. Picking can wait for a thirsty plant, and light can wait for a ripe one.
	bWanted[1] &= !(bWanted[0] && bWanted[2]);

	const FVector Above = Middle + FVector(0.0, 0.0, 9.0 + (6.5 + 0.9 * FMath::Sin(Clock * 2.6)) * Scale);
	const FRotator Facing = (Eye - Above).Rotation();
	const FVector Across = Facing.RotateVector(FVector::RightVector);
	UStaticMeshComponent* const Icons[3] = { DropMarker, SunMarker, RipeMarker };
	double Offset = -0.5 * MarkerWidth * (bWanted[0] + bWanted[1] + bWanted[2] - 1);
	for (int32 k = 0; k < 3; ++k)
	{
		const bool bMet = k == 0 ? IsWet() : k == 1 && IsBeingFed();
		if (!bWanted[k] && MarkerShown[k] > 0.8f && bMet && First == PlantIndex && Share == 1)
		{
			// The need was just met: one bright hop before it goes, so the answer is seen from across the farm too.
			MarkerCheer[k] = CheerTime;
			MarkerShown[k] = 0.f;
		}
		MarkerCheer[k] = FMath::Max(0.f, MarkerCheer[k] - DeltaSeconds);
		MarkerShown[k] += ((bWanted[k] ? 1.f : 0.f) - MarkerShown[k]) * Settle(DeltaSeconds, 0.1f);

		const double T = 1.0 - MarkerCheer[k] / CheerTime;
		const double Cheer = MarkerCheer[k] > 0.f ? (1.0 + 1.4 * FMath::Sin(T * UE_DOUBLE_PI * 0.75)) * (1.0 - T * T * T) : 0.0;
		const double Size = FMath::Max(static_cast<double>(MarkerShown[k]), Cheer);
		Icons[k]->SetVisibility(Size > 0.04);
		if (Size > 0.04)
		{
			const double Full = Icons[k]->GetStaticMesh() == GreyboxFruit ? 0.07 : 1.0;
			Icons[k]->SetWorldLocationAndRotation(Above + Across * ((bWanted[k] ? Offset : 0.0) * Scale), Facing);
			Icons[k]->SetWorldScale3D(FVector(Full * Scale * Size));
		}
		Offset += bWanted[k] ? MarkerWidth : 0.0;
	}

""")
sub(RC, "			const double Size = 0.011 * FMath::Sin(Trip * UE_DOUBLE_PI) * Vigour + 0.0001;",
    "			const double Size = 0.011 * FMath::Max(1.0, Distance / 260.0) * FMath::Sin(Trip * UE_DOUBLE_PI) * Vigour + 0.0001;")
sub(RC, "Clock * 0.45 + i * 0.618", "Clock * 0.8 + i * 0.618")
sub("Source/DNI/Crops/DNICropBed.h", "	/** Null before play begins. */", "	int32 GetSpotCount() const { return SpotCount; }\n	/** Null before play begins. */")

for p, s in files.items():
    with open(os.path.join(ROOT, p), "w", encoding="utf8", newline=ends[p]) as f:
        f.write(s)
print("edited", len(files), "files under", ROOT)
