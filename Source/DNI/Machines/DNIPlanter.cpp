#include "Machines/DNIPlanter.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Crops/DNICropDefs.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIPlanter"

namespace
{
	constexpr double SwivelZ = 78.0;
	constexpr double ChuteLength = 62.0;
	constexpr float SwingSeconds = 0.5f;
	constexpr float DropSeconds = 0.55f;
	constexpr float HomeSeconds = 0.4f;

	float Ease(float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	UDNIInventoryComponent* BagOf(const APawn* Player)
	{
		return Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}
}

ADNIPlanter::ADNIPlanter()
{
	SetFootprintOf(this, FIntVector(1, 1, 1));
	Base = MakePart(TEXT("Base"));
	Hopper = MakePart(TEXT("Hopper"));
	Fill = MakePart(TEXT("Fill"), nullptr, false);
	Swivel = CreateDefaultSubobject<USceneComponent>(TEXT("Swivel"));
	Swivel->SetupAttachment(Root);
	Swivel->SetMobility(EComponentMobility::Movable);
	Swivel->SetRelativeLocation(FVector(0.0, 0.0, SwivelZ));
	Tilt = CreateDefaultSubobject<USceneComponent>(TEXT("Tilt"));
	Tilt->SetupAttachment(Swivel);
	Tilt->SetMobility(EComponentMobility::Movable);
	Chute = MakePart(TEXT("Chute"), Tilt, false);
	Falling = MakePart(TEXT("Falling"), Root.Get(), false);
	Falling->SetUsingAbsoluteLocation(true);
	Falling->SetVisibility(false);
	Falling->SetCastShadow(false);
	Power->Role = EDNIPowerRole::Consumer;
	Power->SetRelativeLocation(FVector(-25.0, 0.0, 30.0));
	Power->SetDemand(IdleWatts);
	IconHeight = FVector(0.0, 0.0, 160.0);
}

void ADNIPlanter::BeginPlay()
{
	DNIFactoryArt::Dress(Base, TEXT("SM_Mac_PlanterBase"), FVector(64.0, 64.0, 30.0), FVector(0.0, 0.0, 15.0));
	DNIFactoryArt::Dress(Hopper, TEXT("SM_Mac_PlanterHopper"), FVector(44.0, 44.0, 40.0), FVector(0.0, 0.0, 30.0 + 20.0), TEXT("Cylinder"));
	DNIFactoryArt::Dress(Chute, TEXT("SM_Mac_PlanterChute"), FVector(ChuteLength, 9.0, 6.0), FVector(ChuteLength * 0.5, 0.0, 0.0));
	DNIArt::SetMesh(Fill, DNIArt::Shape(TEXT("Cylinder")));
	DNIArt::SetMesh(Falling, DNIArt::Shape(TEXT("Sphere")));
	Falling->SetWorldScale3D(FVector(0.035));
	if (!DNIArt::Mesh(TEXT("SM_Mac_PlanterBase")))
	{
		DNIMachineArt::Paint(Base, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Hopper, TEXT("M_Wood"));
		DNIMachineArt::Paint(Chute, TEXT("M_Metal"));
	}
	DNIMachineArt::Paint(Fill, TEXT("M_Soil"));
	DNIMachineArt::Paint(Falling, TEXT("M_Wood"));
	Lamp->SetRelativeLocation(FVector(28.0, 24.0, 32.0));
	Super::BeginPlay();
	ShownYaw = GetActorRotation().Yaw;
	Swivel->SetWorldRotation(FRotator(0.0, ShownYaw, 0.0));
	Load(NAME_None, 0);
}

void ADNIPlanter::Load(FName SeedItem, int32 Count)
{
	if (!SeedItem.IsNone() && Count > 0 && DNIMachineLinks::IsSeed(SeedItem) && (SeedCount == 0 || SeedItem == Seed))
	{
		Seed = SeedItem;
		SeedCount = FMath::Min(HopperSize, SeedCount + Count);
	}
	// The seed level shows in the open top of the hopper.
	const double Level = 4.0 + 34.0 * double(SeedCount) / HopperSize;
	Fill->SetVisibility(SeedCount > 0);
	Fill->SetRelativeScale3D(FVector(0.40, 0.40, Level / 100.0));
	Fill->SetRelativeLocation(FVector(0.0, 0.0, 31.0 + Level * 0.5));
}

FText ADNIPlanter::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIInventoryComponent* Bag = BagOf(Player);
	const FName Held = Bag ? Bag->GetHeld().Item : NAME_None;
	if (DNIMachineLinks::IsSeed(Held) && (SeedCount == 0 || Held == Seed) && SeedCount < HopperSize)
	{
		return FText::Format(LOCTEXT("Load", "Load seeds ({0} of {1}). {2}"), SeedCount, HopperSize, DescribeState());
	}
	if (Held == TEXT("Fertiliser") && Sacks < SackSize)
	{
		return FText::Format(LOCTEXT("LoadSacks", "Load fertiliser ({0} of {1}): each bed it plants gets one. {2}"), Sacks, SackSize, DescribeState());
	}
	return Super::GetInteractHint(Player, Part);
}

void ADNIPlanter::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = BagOf(Player);
	const FDNIStack Held = Bag ? Bag->GetHeld() : FDNIStack();
	if (DNIMachineLinks::IsSeed(Held.Item) && (SeedCount == 0 || Held.Item == Seed) && SeedCount < HopperSize)
	{
		const int32 Moved = FMath::Min(Held.Count, HopperSize - SeedCount);
		if (Moved > 0 && Bag->Remove(Held.Item, Moved))
		{
			Load(Held.Item, Moved);
			DNIMachineLinks::PlaySfx(this, TEXT("Planter_Load"), GetActorLocation(), 0.7f);
		}
		return;
	}
	if (Held.Item == TEXT("Fertiliser") && Sacks < SackSize)
	{
		const int32 Moved = FMath::Min(Held.Count, SackSize - Sacks);
		if (Moved > 0 && Bag->Remove(Held.Item, Moved))
		{
			LoadSacks(Moved);
			DNIMachineLinks::PlaySfx(this, TEXT("Planter_Load"), GetActorLocation(), 0.7f, 0.85f);
		}
		return;
	}
	Super::Interact(Player, Part);
}

bool ADNIPlanter::FindWork()
{
	bNoSeed = SeedCount <= 0;
	if (bNoSeed)
	{
		return false;
	}
	UWorld* World = GetWorld();
	const FIntVector Grid = GetMachineGrid();
	static const FIntPoint Around[8] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
	for (const FIntPoint& Step : Around)
	{
		AActor* Bed = DNIMachineLinks::FindBed(World, Grid + FIntVector(Step.X, Step.Y, 0));
		if (Bed && DNIMachineLinks::IsBedEmpty(Bed))
		{
			Target = Bed;
			FromYaw = ShownYaw;
			ToYaw = FMath::RadiansToDegrees(FMath::Atan2(double(Step.Y), double(Step.X)));
			Stage = 1;
			StageTime = 0.f;
			DNIMachineLinks::PlaySfx(this, TEXT("Harvester_Servo"), GetActorLocation(), 0.3f, 1.25f);
			return true;
		}
	}
	return false;
}

void ADNIPlanter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	Power->SetDemand(bSwitchedOff ? 0.f : Stage > 0 ? PlantWatts : IdleWatts);
	if (!CanRun())
	{
		SetLamp(0.f, bSwitchedOff ? 0.3f : 1.f);
		return;
	}
	const float Step = DeltaTime * FMath::Clamp(Power->GetPowerFactor(), 0.f, 1.f);
	float TiltNow = 0.f;
	switch (Stage)
	{
	case 0:
		ScanClock -= DeltaTime;
		if (ScanClock <= 0.f)
		{
			ScanClock = 0.6f;
			FindWork();
		}
		break;
	case 1:
		StageTime += Step;
		ShownYaw = FromYaw + FMath::FindDeltaAngleDegrees(FromYaw, ToYaw) * Ease(StageTime / SwingSeconds);
		if (StageTime >= SwingSeconds)
		{
			Stage = 2;
			StageTime = 0.f;
			DropFrom = Chute->GetComponentLocation() + Swivel->GetForwardVector() * ChuteLength;
			DropTo = Target.IsValid() ? Target->GetActorLocation() + FVector(0.0, 0.0, 40.0) : DropFrom - FVector(0.0, 0.0, 30.0);
		}
		break;
	case 2:
	{
		StageTime += Step;
		const float T = StageTime / DropSeconds;
		TiltNow = -28.f * FMath::Sin(PI * FMath::Clamp(T, 0.f, 1.f));
		// The seed tumbles out of the chute at the bottom of the tip.
		const float Fall = FMath::Clamp((T - 0.35f) / 0.45f, 0.f, 1.f);
		Falling->SetVisibility(Fall > 0.f && Fall < 1.f);
		if (Fall > 0.f && Fall < 1.f)
		{
			Falling->SetWorldLocation(FMath::Lerp(DropFrom, DropTo, Fall) + FVector(0.0, 0.0, 18.0 * FMath::Sin(PI * Fall) * (1.0 - Fall)));
		}
		if (StageTime >= DropSeconds)
		{
			AActor* Bed = Target.Get();
			if (Bed && SeedCount > 0 && DNIMachineLinks::IsBedEmpty(Bed) && DNIMachineLinks::PlantSeed(Bed, Seed))
			{
				--SeedCount;
				++Planted;
				DNIMachineLinks::PlaySfx(this, TEXT("Planter_Plant"), Bed->GetActorLocation(), 0.7f, FMath::FRandRange(0.95f, 1.1f));
				DNIMachineLinks::Count(GetWorld(), TEXT("AutoPlanted"));
				if (Sacks > 0 && DNIMachineLinks::Fertilise(Bed))
				{
					--Sacks;
					DNIMachineLinks::Count(GetWorld(), TEXT("AutoFertilised"));
				}
				if (SeedCount == 0)
				{
					Seed = NAME_None;
				}
				Load(NAME_None, 0);
			}
			// Straight on to the next empty bed, else home.
			if (!FindWork())
			{
				Stage = 3;
				StageTime = 0.f;
				FromYaw = ShownYaw;
				ToYaw = GetActorRotation().Yaw;
			}
		}
		break;
	}
	case 3:
		StageTime += Step;
		ShownYaw = FromYaw + FMath::FindDeltaAngleDegrees(FromYaw, ToYaw) * Ease(StageTime / HomeSeconds);
		if (StageTime >= HomeSeconds)
		{
			Stage = 0;
		}
		break;
	default:
		Stage = 0;
		break;
	}
	Swivel->SetWorldRotation(FRotator(0.0, ShownYaw, 0.0));
	Tilt->SetRelativeRotation(FRotator(TiltNow, 0.0, 0.0));
	SetLamp(Stage > 0 ? 1.f : 0.5f, bNoSeed && Stage == 0 ? (FMath::Fmod(MachineClock, 1.4f) < 0.7f ? 1.f : 0.4f) : 1.f);
}

FText ADNIPlanter::DescribeState() const
{
	if (bSwitchedOff)
	{
		return LOCTEXT("Off", "Planter: switched off");
	}
	if (!Power->HasPower())
	{
		return LOCTEXT("NoPower", "Planter: no power. Needs 6 W while planting");
	}
	if (SeedCount <= 0)
	{
		return LOCTEXT("Empty", "Planter: hopper empty. Press E holding seeds to load it");
	}
	const FDNICropDef* Crop = DNICrops::FromSeed(Seed);
	const FText Name = Crop ? FText::FromString(Crop->Name) : FText::FromName(Seed);
	if (Sacks > 0)
	{
		return FText::Format(LOCTEXT("ReadySacks", "Planter: {0} {1} seeds, {2} fertiliser. Replants and feeds empty beds in the 8 cells around it"), SeedCount, Name, Sacks);
	}
	return FText::Format(LOCTEXT("Ready", "Planter: {0} {1} seeds. Replants empty beds in the 8 cells around it"), SeedCount, Name);
}

void ADNIPlanter::GetContents(TArray<FDNIStack>& Out) const
{
	if (SeedCount > 0 && !Seed.IsNone())
	{
		FDNIStack Stack;
		Stack.Item = Seed;
		Stack.Count = SeedCount;
		Out.Add(Stack);
	}
	if (Sacks > 0)
	{
		FDNIStack Stack;
		Stack.Item = TEXT("Fertiliser");
		Stack.Count = Sacks;
		Out.Add(Stack);
	}
}

void ADNIPlanter::ClearContents()
{
	Seed = NAME_None;
	SeedCount = 0;
	Sacks = 0;
	Load(NAME_None, 0);
}

void ADNIPlanter::SaveMachine(FArchive& Ar)
{
	int32 Version = 2;
	Ar << Version;
	Ar << Seed;
	Ar << SeedCount;
	Ar << Planted;
	if (Version >= 2)
	{
		Ar << Sacks;
		Sacks = FMath::Clamp(Sacks, 0, SackSize);
	}
	if (Ar.IsLoading())
	{
		SeedCount = FMath::Clamp(SeedCount, 0, HopperSize);
		if (SeedCount == 0)
		{
			Seed = NAME_None;
		}
		if (HasActorBegunPlay())
		{
			Load(NAME_None, 0);
		}
	}
}

#undef LOCTEXT_NAMESPACE
