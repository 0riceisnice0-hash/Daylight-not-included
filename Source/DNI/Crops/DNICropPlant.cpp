#include "Crops/DNICropPlant.h"

#include "Camera/PlayerCameraManager.h"
#include "Crops/DNICropBed.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Player/DNIHUD.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "DNICrop"

namespace
{
	constexpr int32 StageCount = 4;
	constexpr int32 MaxFruit = 5;

	/** Growth at which each stage takes over from the one before, and half the width of that changeover. */
	constexpr float StageStart[StageCount] = { 0.f, 0.25f, 0.52f, 0.76f };
	constexpr float BlendHalf = 0.03f;
	/** Growth at which each stage mesh stands at its modelled size. */
	constexpr float StageNatural[StageCount] = { 0.15f, 0.42f, 0.68f, 1.f };
	constexpr float SeedlingStartScale = 0.8f;

	/** Greybox sizes, also the fallback when a mesh has no usable bounds. */
	constexpr float GreyHeight[StageCount] = { 14.f, 36.f, 65.f, 95.f };
	constexpr float GreyHalfWidth[StageCount] = { 7.f, 12.f, 17.f, 22.f };
	constexpr float GreyFruitRadius = 4.f;

	/** The receptor is much bigger than a seedling, so beginners hit it, and never so wide that neighbours overlap. */
	constexpr float ReceptorMinHeight = 40.f;
	constexpr float ReceptorMinHalf = 24.f;
	constexpr float ReceptorMaxHalf = 26.f;
	constexpr float LookMinHeight = 22.f;

	/** Growth at which the first fruit shows; from here to ripe is a fruit's whole life. */
	constexpr float FruitStart = 0.78f;
	constexpr float FruitSwellEnd = 0.68f;
	constexpr float FruitRedStart = 0.40f;
	constexpr float FruitStagger = 0.05f;

	constexpr float MaxLean = 13.f;
	/** Markers keep one size on screen: this much of a centimetre per centimetre of distance, about 37 pixels at 1080p. */
	constexpr double MarkerScale = 0.004;
	constexpr double MarkerMinScale = 0.55;
	constexpr double MarkerWidth = 11.0;
	constexpr double MarkerRange = 7000.0;
	/** Nearer than this the fruit speaks for itself. */
	constexpr double RipeMarkerFrom = 350.0;
	constexpr float CheerTime = 0.35f;
	constexpr int32 SparkleCount = 9;

	constexpr float PickPopTime = 0.12f;
	constexpr float PickFlyTime = 0.34f;

	float Settle(float DeltaSeconds, float Time) { return 1.f - FMath::Exp(-DeltaSeconds / Time); }
	float Ramp(float From, float To, float X) { return FMath::SmoothStep(From, To, X); }
}

ADNICropPlant::ADNICropPlant()
{
	PrimaryActorTick.bCanEverTick = true;

	SoilRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SoilRoot"));
	SetRootComponent(SoilRoot);

	Receptor = CreateDefaultSubobject<UBoxComponent>(TEXT("Receptor"));
	Receptor->SetupAttachment(SoilRoot);
	Receptor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Receptor->SetCollisionObjectType(ECC_WorldDynamic);
	Receptor->SetCollisionResponseToAllChannels(ECR_Ignore);
	Receptor->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Block);
	Receptor->SetGenerateOverlapEvents(false);

	LookTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("LookTarget"));
	LookTarget->SetupAttachment(SoilRoot);
	LookTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	LookTarget->SetCollisionObjectType(ECC_WorldDynamic);
	LookTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
	LookTarget->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	LookTarget->SetGenerateOverlapEvents(false);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(SoilRoot);

	WetPatch = CreateDefaultSubobject<UDecalComponent>(TEXT("WetPatch"));
	WetPatch->SetupAttachment(SoilRoot);
	WetPatch->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
	WetPatch->DecalSize = FVector(14.0, 30.0, 43.0);
	WetPatch->SetVisibility(false);

	const auto MakeMesh = [this](const FName Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Body);
		Mesh->SetMobility(EComponentMobility::Movable);
		// Only the receptor answers light, so there is one definition of "on the plant".
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		// Wet soil is a decal; leaves hanging over it stay clean.
		Mesh->SetReceivesDecals(false);
		return Mesh;
	};
	SeedHole = MakeMesh(TEXT("SeedHole"));
	SeedHole->SetupAttachment(SoilRoot);
	SeedHole->SetReceivesDecals(true);
	DropMarker = MakeMesh(TEXT("DropMarker"));
	SunMarker = MakeMesh(TEXT("SunMarker"));
	RipeMarker = MakeMesh(TEXT("RipeMarker"));
	GrowMarker = MakeMesh(TEXT("GrowMarker"));
	for (UStaticMeshComponent* Marker : { DropMarker.Get(), SunMarker.Get(), RipeMarker.Get(), GrowMarker.Get() })
	{
		Marker->SetupAttachment(SoilRoot);
		Marker->SetCastShadow(false);
		Marker->SetVisibility(false);
	}
	Sparkles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparkles"));
	Sparkles->SetupAttachment(SoilRoot);
	Sparkles->SetMobility(EComponentMobility::Movable);
	Sparkles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparkles->SetCastShadow(false);
	Sparkles->SetVisibility(false);

	for (int32 i = 0; i < StageCount; ++i)
	{
		Stages.Add(MakeMesh(*FString::Printf(TEXT("Stage%d"), i)));
	}
	for (int32 i = 0; i < MaxFruit; ++i)
	{
		FruitMeshes.Add(MakeMesh(*FString::Printf(TEXT("Fruit%d"), i)));
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	GreyboxPlant = Cone.Object;
	GreyboxFruit = Sphere.Object;

	StageMeshes.SetNum(StageCount);
	// Copied from Art/export/tomato_fruit_points.json, which does not ship with the game.
	FruitPoints = {
		FVector(-19.f, -8.f, 62.f), FVector(-22.f, 9.f, 47.f), FVector(-15.f, 17.f, 72.f),
		FVector(16.f, -17.f, 55.f), FVector(-17.f, -14.f, 36.f)
	};
}

void ADNICropPlant::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	RefreshAll();
}

void ADNICropPlant::RefreshAll()
{
	UpdatePlantVisual();
	UpdateFruit(0.f);
	UpdateReceptor();
	UpdateSoil();
}

void ADNICropPlant::ApplyArt()
{
	StageMeshes.SetNum(StageCount);
	for (int32 i = 0; i < StageCount; ++i)
	{
		if (!StageMeshes[i])
		{
			StageMeshes[i] = DNIArt::Mesh(*FString::Printf(TEXT("SM_Tomato_S%d"), i));
		}
	}
	if (!FruitMesh)
	{
		FruitMesh = DNIArt::Mesh(TEXT("SM_Tomato_Fruit"));
	}
	const auto Dress = [this](UStaticMeshComponent* Component, const TCHAR* Name, double GreySize)
	{
		UStaticMesh* Mesh = DNIArt::Mesh(Name);
		Component->SetStaticMesh(Mesh ? Mesh : GreyboxFruit.Get());
		Component->SetRelativeScale3D(FVector(Mesh ? 1.0 : GreySize / 100.0));
	};
	Dress(SeedHole, TEXT("SM_SeedHole"), 8.0);
	Dress(DropMarker, TEXT("SM_Marker_Drop"), 6.0);
	Dress(SunMarker, TEXT("SM_Marker_Sun"), 6.0);
	Dress(RipeMarker, TEXT("SM_Marker_Ripe"), 6.0);
	Dress(GrowMarker, TEXT("SM_Marker_Grow"), 6.0);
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
	Sparkles->SetStaticMesh(GreyboxFruit);
	if (UMaterialInterface* Glint = DNIArt::Material(TEXT("M_DNI_Glint"), TEXT("Tools/")))
	{
		Sparkles->SetMaterial(0, Glint);
	}

	for (int32 i = 0; i < StageCount; ++i)
	{
		UStaticMesh* Mesh = StageMeshes.IsValidIndex(i) ? StageMeshes[i].Get() : nullptr;
		StageHeight[i] = GreyHeight[i];
		StageHalfWidth[i] = GreyHalfWidth[i];
		if (Mesh)
		{
			const FBox Bounds = Mesh->GetBoundingBox();
			if (Bounds.Max.Z > 1.f)
			{
				StageHeight[i] = static_cast<float>(Bounds.Max.Z);
				StageHalfWidth[i] = static_cast<float>(0.25 * (Bounds.GetSize().X + Bounds.GetSize().Y));
			}
		}
		Stages[i]->SetStaticMesh(Mesh ? Mesh : GreyboxPlant.Get());
	}

	Fruits.SetNum(FMath::Min(FruitPoints.Num(), MaxFruit));
	FruitMaterials.SetNum(MaxFruit);
	for (int32 i = 0; i < MaxFruit; ++i)
	{
		FruitMeshes[i]->SetStaticMesh(FruitMesh ? FruitMesh.Get() : GreyboxFruit.Get());
		FruitMeshes[i]->SetVisibility(false);
		FruitMaterials[i] = nullptr;
	}
}

void ADNICropPlant::BeginPlay()
{
	Super::BeginPlay();

	PlantIndex = FMath::Max(PlantIndex, 0);
	ApplyArt();
	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		// The calyx keeps its own material, so drive whichever slot is the tomato skin.
		const int32 Skin = FMath::Max(0, FruitMeshes[i]->GetMaterialIndex(TEXT("M_Tomato")));
		FruitMaterials[i] = FruitMeshes[i]->CreateDynamicMaterialInstance(Skin);
	}
	if (UMaterialInterface* Wet = DNIArt::Material(TEXT("M_DNI_WetSoil"), TEXT("Tools/")))
	{
		WetMaterial = UMaterialInstanceDynamic::Create(Wet, this);
		WetPatch->SetDecalMaterial(WetMaterial);
	}
	for (int32 i = 0; i < SparkleCount; ++i)
	{
		Sparkles->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)));
	}

	// Desynchronise the row, deterministically.
	SwayClock = PlantIndex * 1.7f;
	RefreshAll();

	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RegisterReceiver(this);
	}
}

void ADNICropPlant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const UWorld* World = GetWorld();
	if (UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr)
	{
		Optics->UnregisterReceiver(this);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- light, water, growth

void ADNICropPlant::ReceiveLight(const FDNIReceivedLight& Light)
{
	ReceivedIntensity = Light.Intensity();
	FVector Direction;
	float Power = 0.f;
	const UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>();
	if (ReceivedIntensity > 0.f && Optics && Optics->GetIncoming(this, nullptr, Direction, Power))
	{
		LightFrom = FVector2D(-Direction.X, -Direction.Y);
	}
}

float ADNICropPlant::GrowthRateForIntensity(float Intensity) const
{
	if (Intensity <= MinIntensity)
	{
		return 0.f;
	}
	// Half the light is worth a good deal more than half the speed: spreading a beam over two plants pays off.
	return FMath::Pow(FMath::Clamp(Intensity / FMath::Max(FullIntensity, UE_KINDA_SMALL_NUMBER), 0.f, 1.f), 0.5f);
}

bool ADNICropPlant::NeedsWater() const
{
	return bPlanted && !IsWet() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::NeedsLight() const
{
	return bPlanted && !IsBeingFed() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::IsGrowing() const
{
	return bPlanted && IsWet() && IsBeingFed() && GetRipeFruitCount() < Fruits.Num();
}

void ADNICropPlant::AddWater(float Amount)
{
	const bool bWasWet = IsWet();
	Moisture = FMath::Clamp(Moisture + FMath::Max(0.f, Amount), 0.f, 1.f);
	if (!bWasWet && IsWet())
	{
		Kick(0.7f);
		if (UDNIFarmState* Farm = bPlanted ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr)
		{
			Farm->Count(TEXT("Watered"));
		}
	}
}

bool ADNICropPlant::PlantSeed(APawn* Player)
{
	UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (bPlanted || !Inventory || !Inventory->Remove(DNIItems::TomatoSeed))
	{
		return false;
	}
	bPlanted = true;
	Growth = 0.f;
	LastStage = 0;
	Firmness = IsWet() ? 1.f : 0.f;
	Lean = FVector2D::ZeroVector;
	for (FFruit& Fruit : Fruits)
	{
		Fruit = FFruit();
	}
	Kick(1.5f);
	RefreshAll();
	PlayAt(PlantSound, GetActorLocation());
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (Farm)
	{
		Farm->Count(TEXT("Planted.Tomato"));
		if (IsWet())
		{
			// Watered first, planted second: the plant still starts out wet.
			Farm->Count(TEXT("Watered"));
		}
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
	return true;
}

bool ADNICropPlant::AnyPlanted(const UWorld* World)
{
	for (TActorIterator<ADNICropPlant> It(World); It; ++It)
	{
		if (It->bPlanted)
		{
			return true;
		}
	}
	return false;
}

void ADNICropPlant::SaveSpot(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Fruits.Num();
	Ar << Version << bPlanted << Moisture << Growth << Lean << PickedCount << Num;
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FFruit Fruit = Fruits.IsValidIndex(i) ? Fruits[i] : FFruit();
		Ar << Fruit.Phase << Fruit.bRegrowing;
		if (Ar.IsLoading() && Fruits.IsValidIndex(i))
		{
			Fruit.FlightTime = -1.f;
			Fruits[i] = Fruit;
		}
	}
	if (Ar.IsLoading())
	{
		Moisture = FMath::Clamp(Moisture, 0.f, 1.f);
		Growth = FMath::Clamp(Growth, 0.f, 1.f);
		LastStage = 0;
		while (LastStage + 1 < StageCount && Growth >= StageStart[LastStage + 1])
		{
			++LastStage;
		}
		Firmness = IsWet() ? 1.f : 0.f;
		RefreshAll();
		if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
		{
			Optics->RequestSolve();
		}
	}
}

void ADNICropPlant::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Moisture = FMath::Max(0.f, Moisture - DeltaSeconds / FMath::Max(SecondsToDry, 1.f));
	UpdateGrowth(DeltaSeconds);
	UpdateMotion(DeltaSeconds);
	UpdatePlantVisual();
	UpdateFruit(DeltaSeconds);
	UpdateReceptor();
	UpdateSoil();
	UpdateMarkers(DeltaSeconds);
}

void ADNICropPlant::UpdateGrowth(float DeltaSeconds)
{
	const bool bLit = bPlanted && IsBeingFed();
	WakeRest = FMath::Max(0.f, WakeRest - DeltaSeconds);
	if (bLit && !bWasFed)
	{
		// A wobbling beam must not set it off again and again.
		if (WakeRest <= 0.f)
		{
			Kick(2.6f);
			PlayAt(LightOnSound, GetActorLocation());
		}
		WakeRest = 1.5f;
		if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
		{
			Farm->Count(TEXT("Lit"));
		}
	}
	bWasFed = bLit;
	if (!IsGrowing())
	{
		return;
	}

	const float Step = DeltaSeconds * GetGrowthRate();
	if (Growth >= 1.f)
	{
		for (FFruit& Fruit : Fruits)
		{
			const bool bWasRipe = Fruit.Phase >= 1.f;
			Fruit.Phase = FMath::Min(1.f, Fruit.Phase + Step / FMath::Max(SecondsToRegrow, 0.1f));
			if (!bWasRipe && Fruit.Phase >= 1.f)
			{
				Kick(0.7f);
				PlayAt(RipeSound, GetActorLocation());
			}
		}
		return;
	}

	Growth = FMath::Min(1.f, Growth + Step / FMath::Max(SecondsToRipen, 0.1f));
	for (FFruit& Fruit : Fruits)
	{
		Fruit.Phase = Growth >= 1.f ? 1.f : FMath::Clamp((Growth - FruitStart) / (1.f - FruitStart), 0.f, 1.f);
	}
	int32 Stage = 0;
	while (Stage + 1 < StageCount && Growth >= StageStart[Stage + 1])
	{
		++Stage;
	}
	if (Stage > LastStage)
	{
		LastStage = Stage;
		Kick(1.7f);
		PlayAt(StageUpSound, GetActorLocation());
	}
	if (Growth >= 1.f)
	{
		Kick(2.2f);
		PlayAt(RipeSound, GetActorLocation());
	}
}

// ---------------------------------------------------------------- how it looks

void ADNICropPlant::UpdateMotion(float DeltaSeconds)
{
	const bool bLit = bPlanted && IsBeingFed();
	const float WantVigour = bLit && IsWet() ? GetGrowthRate() : 0.f;
	Vigour += (WantVigour - Vigour) * Settle(DeltaSeconds, WantVigour > Vigour ? 0.25f : 0.5f);
	const float WantFirm = FMath::SmoothStep(0.f, 2.f * DryBelow, Moisture);
	Firmness += (WantFirm - Firmness) * Settle(DeltaSeconds, 0.35f);
	// Leaves fold in the dark and throw themselves open when light arrives. Without water they only half manage.
	const float WantWake = !bLit ? 0.f : IsWet() ? 1.f : 0.45f;
	Wake += (WantWake - Wake) * Settle(DeltaSeconds, WantWake > Wake ? 0.14f : 0.6f);
	SwayClock += DeltaSeconds * Vigour;
	// Turns towards light slowly, and keeps its bend when the light goes.
	if (bLit)
	{
		const FVector2D WantLean = LightFrom.GetSafeNormal() * static_cast<double>(MaxLean * FMath::Sqrt(GetGrowthRate()));
		Lean += (WantLean - Lean) * static_cast<double>(Settle(DeltaSeconds, 1.1f));
	}

	// Substepped so a hitch cannot blow the spring up.
	float Remaining = FMath::Min(DeltaSeconds, 0.1f);
	while (Remaining > 0.f)
	{
		const float Step = FMath::Min(Remaining, 1.f / 120.f);
		PopVelocity += (-190.f * Pop - 11.f * PopVelocity) * Step;
		Pop += PopVelocity * Step;
		Remaining -= Step;
	}

	// Light and water: sways and breathes. Dry: sinks and flops over. Wet but dark: upright and still.
	const float Flop = 15.f * (1.f - Firmness);
	const float SwayA = 2.4f * Vigour * FMath::Sin(SwayClock * 5.2f);
	const float SwayB = 1.6f * Vigour * FMath::Sin(SwayClock * 3.7f + 1.f);
	const float Breath = 0.018f * Vigour * FMath::Sin(SwayClock * 6.6f);
	const float Tall = FMath::Lerp(0.80f, 1.f, Firmness) * FMath::Lerp(0.93f, 1.04f, Wake) + Breath + Pop;
	const float Wide = (1.f + 0.06f * (1.f - Firmness)) * FMath::Lerp(0.80f, 1.06f, Wake) - 0.4f * (Breath + Pop);
	// Small turns only: the art hangs its fruit on the side the player works from.
	const float Yaw = 18.f * FMath::Sin(PlantIndex * 2.4f);

	const FVector2D FlopSide(FMath::Cos(PlantIndex * 2.4), FMath::Sin(PlantIndex * 2.4));
	const FVector2D Tip = Lean + FlopSide * static_cast<double>(Flop) + FVector2D(SwayA, SwayB);
	const double Angle = Tip.Size();
	const FQuat Tilt = Angle > 0.01 ? FQuat(FVector(-Tip.Y, Tip.X, 0.0) / Angle, FMath::DegreesToRadians(Angle)) : FQuat::Identity;
	const FQuat Facing(FRotator(0.f, Yaw, 0.f));
	Body->SetRelativeTransform(FTransform(Tilt * Facing, FVector::ZeroVector, FVector(Wide, Wide, Tall)));
}

void ADNICropPlant::UpdateSoil()
{
	SeedHole->SetVisibility(!bPlanted);
	const float Wet = FMath::Clamp(Moisture * 1.15f, 0.f, 1.f);
	WetPatch->SetVisibility(WetMaterial && Wet > 0.01f);
	if (WetMaterial)
	{
		WetMaterial->SetScalarParameterValue(TEXT("Wetness"), Wet);
	}
}

void ADNICropPlant::UpdateMarkers(float DeltaSeconds)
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
	bool bWanted[4] = {};
	bool bLitButDry = false;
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
			bWanted[3] |= Plant->IsGrowing();
			bLitButDry |= Plant->NeedsWater() && Plant->IsBeingFed();
			Middle += Plant->GetActorLocation() + FVector(0.0, 0.0, Plant->CurrentHeight);
			++Members;
		}
	}
	Middle = Members > 0 ? Middle / Members : GetActorLocation() + FVector(0.0, 0.0, CurrentHeight);
	// Room for two. Picking can wait for a thirsty plant, and light can wait for a ripe one.
	bWanted[1] &= !(bWanted[0] && bWanted[2]);
	bWanted[3] &= bWanted[0] + bWanted[1] + bWanted[2] < 2;

	const FVector Above = Middle + FVector(0.0, 0.0, 9.0 + (6.5 + 0.9 * FMath::Sin(Clock * 2.6)) * Scale);
	const FRotator Facing = (Eye - Above).Rotation();
	const FVector Across = Facing.RotateVector(FVector::RightVector);
	UStaticMeshComponent* const Icons[4] = { DropMarker, SunMarker, RipeMarker, GrowMarker };
	double Offset = -0.5 * MarkerWidth * (bWanted[0] + bWanted[1] + bWanted[2] + bWanted[3] - 1);
	for (int32 k = 0; k < 4; ++k)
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
			// Light is here and only water is missing: the drop jumps at whoever is aiming. Growing: the arrows keep climbing.
			const double Shout = k == 0 && bLitButDry ? 1.5 + 0.25 * FMath::Sin(Clock * 9.0) : 1.0;
			const double Climb = k == 3 ? 3.0 * FMath::Frac(Clock * 1.1) - 1.5 : 0.0;
			const double Lift = (Climb + 4.0 * (Shout - 1.0)) * Scale;
			Icons[k]->SetWorldLocationAndRotation(Above + Across * ((bWanted[k] ? Offset : 0.0) * Scale) + FVector(0.0, 0.0, Lift), Facing);
			Icons[k]->SetWorldScale3D(FVector(Full * Scale * Size * Shout));
		}
		Offset += bWanted[k] ? MarkerWidth : 0.0;
	}

	const bool bGlitter = IsGrowing();
	Sparkles->SetVisibility(bGlitter);
	if (bGlitter)
	{
		const int32 Count = Sparkles->GetInstanceCount();
		for (int32 i = 0; i < Count; ++i)
		{
			// Each glint climbs around the plant, swelling and fading once per trip.
			const double Trip = FMath::Frac(Clock * 0.8 + i * 0.618);
			const double Turn = i * 2.4 + Trip * 2.0;
			const double Radius = CurrentHalfWidth + 5.0;
			const FVector At(Radius * FMath::Cos(Turn), Radius * FMath::Sin(Turn), 4.0 + Trip * (CurrentHeight + 6.0));
			const double Size = 0.011 * FMath::Max(1.0, Distance / 260.0) * FMath::Sin(Trip * UE_DOUBLE_PI) * Vigour + 0.0001;
			Sparkles->UpdateInstanceTransform(i, FTransform(FQuat::Identity, At, FVector(Size)), false, i == Count - 1, true);
		}
	}
}

float ADNICropPlant::HeightAtGrowth(float G) const
{
	if (G <= StageNatural[0])
	{
		return StageHeight[0] * FMath::Lerp(SeedlingStartScale, 1.f, G / StageNatural[0]);
	}
	for (int32 i = 1; i < StageCount; ++i)
	{
		if (G <= StageNatural[i])
		{
			const float T = (G - StageNatural[i - 1]) / (StageNatural[i] - StageNatural[i - 1]);
			return FMath::Lerp(StageHeight[i - 1], StageHeight[i], T);
		}
	}
	return StageHeight[StageCount - 1];
}

void ADNICropPlant::UpdatePlantVisual()
{
	CurrentHeight = HeightAtGrowth(Growth);
	CurrentHalfWidth = 0.f;

	// The new mesh opens out inside the old one, then the old one folds away, so the silhouette never dips.
	for (int32 i = 0; i < StageCount; ++i)
	{
		const float In = i == 0 ? 1.f : Ramp(StageStart[i] - BlendHalf, StageStart[i] + BlendHalf, Growth);
		const float Out = i == StageCount - 1 ? 0.f : Ramp(StageStart[i + 1] - BlendHalf, StageStart[i + 1] + BlendHalf, Growth);
		const float Open = In * (1.f - Out);
		const float Unfold = FMath::Min(1.f, 2.f * Open);
		const bool bVisible = bPlanted && Open > 0.02f;
		Stages[i]->SetVisibility(bVisible);

		const float Tall = CurrentHeight / StageHeight[i];
		const float Wide = Tall * FMath::Lerp(0.3f, 1.f, Unfold);
		const FVector Scale(Wide, Wide, Tall * FMath::Lerp(0.8f, 1.f, Unfold));
		if (i == StageCount - 1)
		{
			FullPlantScale = Scale;
		}
		if (!bVisible)
		{
			continue;
		}
		CurrentHalfWidth = FMath::Max(CurrentHalfWidth, StageHalfWidth[i] * Wide);

		const bool bGreybox = !(StageMeshes.IsValidIndex(i) && StageMeshes[i]);
		if (bGreybox)
		{
			// Engine shapes are 100 cm across and centred on their middle.
			const FVector Size(StageHalfWidth[i] / 50.f, StageHalfWidth[i] / 50.f, StageHeight[i] / 100.f);
			Stages[i]->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * StageHeight[i] * Scale.Z));
			Stages[i]->SetRelativeScale3D(Size * Scale);
		}
		else
		{
			Stages[i]->SetRelativeLocation(FVector::ZeroVector);
			Stages[i]->SetRelativeScale3D(Scale);
		}
	}
}

void ADNICropPlant::UpdateFruit(float DeltaSeconds)
{
	const bool bGreybox = !FruitMesh;
	const float UnitScale = bGreybox ? GreyFruitRadius / 50.f : 1.f;

	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		FFruit& Fruit = Fruits[i];
		UStaticMeshComponent* Mesh = FruitMeshes[i];

		if (Fruit.FlightTime < 0.f)
		{
			// The first crop comes in one after another; regrown fruit has its own clock already.
			const float Late = Fruit.bRegrowing ? 0.f : i * FruitStagger;
			const float Swell = Ramp(Late, Late + FruitSwellEnd, Fruit.Phase);
			const float Red = Ramp(FruitRedStart + Late, 0.78f + Late, Fruit.Phase);
			Mesh->SetVisibility(bPlanted && Swell > 0.01f);
			Mesh->SetRelativeLocation(FruitPoints[i] * FullPlantScale - FVector(0.f, 0.f, bGreybox ? GreyFruitRadius * Swell : 0.f));
			Mesh->SetRelativeScale3D(FVector(UnitScale * FMath::Max(Swell, 0.01f)));
			if (UMaterialInstanceDynamic* Skin = FruitMaterials[i])
			{
				Skin->SetScalarParameterValue(TEXT("Ripeness"), Red);
				if (bGreybox)
				{
					Skin->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.16f, 0.36f, 0.05f), FLinearColor(0.75f, 0.04f, 0.015f), Red));
				}
			}
			continue;
		}

		Fruit.FlightTime += DeltaSeconds;
		const float Fly = (Fruit.FlightTime - PickPopTime) / PickFlyTime;
		const APawn* Picker = Fruit.Picker.Get();
		if (Fly >= 1.f || !Picker)
		{
			Fruit.FlightTime = -1.f;
			Mesh->SetVisibility(false);
			continue;
		}
		if (Fly <= 0.f)
		{
			// Swells and lifts off its stem before it travels.
			const float T = FMath::Sin(Fruit.FlightTime / PickPopTime * UE_HALF_PI);
			Mesh->SetWorldScale3D(Fruit.FlightScale * (1.f + 0.35f * T));
			Mesh->SetWorldLocation(Fruit.FlightStart + FVector(0.f, 0.f, 4.f * T));
			continue;
		}
		// Ends just under the view, where a hand would be.
		const FVector Hand = Picker->GetPawnViewLocation() + Picker->GetViewRotation().RotateVector(FVector(24.f, 6.f, -20.f));
		const float T = Fly * Fly * (3.f - 2.f * Fly);
		const FVector Arc(0.f, 0.f, 4.f + 12.f * FMath::Sin(T * UE_PI));
		Mesh->SetWorldLocation(FMath::Lerp(Fruit.FlightStart, Hand, T) + Arc);
		Mesh->SetWorldScale3D(Fruit.FlightScale * FMath::Lerp(1.35f, 0.5f, T));
	}
}

void ADNICropPlant::UpdateReceptor()
{
	const ECollisionEnabled::Type Wanted = bPlanted ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
	if (Receptor->GetCollisionEnabled() != Wanted)
	{
		Receptor->SetCollisionEnabled(Wanted);
	}
	// Centimetre steps: the trace shape does not need rebuilding for every hair of growth.
	const float Height = FMath::RoundToFloat(FMath::Max(bPlanted ? CurrentHeight : 0.f, ReceptorMinHeight));
	const float Half = FMath::RoundToFloat(FMath::Clamp(CurrentHalfWidth, ReceptorMinHalf, ReceptorMaxHalf));
	const FVector Extent(Half, Half, 0.5f * Height);
	if (!Receptor->GetUnscaledBoxExtent().Equals(Extent, 0.1f))
	{
		Receptor->SetBoxExtent(Extent, false);
		Receptor->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Height));
	}
	const float Look = FMath::RoundToFloat(FMath::Max(bPlanted ? CurrentHeight : 0.f, LookMinHeight));
	if (!FMath::IsNearlyEqual(LookTarget->GetUnscaledBoxExtent().Z, 0.5 * Look, 0.1))
	{
		LookTarget->SetBoxExtent(FVector(40.f, 26.f, 0.5f * Look), false);
		LookTarget->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Look));
	}
}

FBox ADNICropPlant::GetReceptorBounds() const
{
	return Receptor->Bounds.GetBox();
}

FVector ADNICropPlant::GetFruitLocation(int32 FruitIndex) const
{
	return Fruits.IsValidIndex(FruitIndex) ? FVector(FruitMeshes[FruitIndex]->Bounds.Origin) : GetActorLocation();
}

// ---------------------------------------------------------------- the player's hands

bool ADNICropPlant::CanPickFruit(int32 FruitIndex) const
{
	return bPlanted && IsRipe() && Fruits.IsValidIndex(FruitIndex) && Fruits[FruitIndex].Phase >= 1.f;
}

int32 ADNICropPlant::GetRipeFruitCount() const
{
	int32 Ripe = 0;
	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		Ripe += CanPickFruit(i) ? 1 : 0;
	}
	return Ripe;
}

int32 ADNICropPlant::FindFruitFor(const APawn* Player) const
{
	const FVector Eye = Player ? Player->GetPawnViewLocation() : FVector::ZeroVector;
	const FVector Forward = Player ? Player->GetViewRotation().Vector() : FVector::ForwardVector;
	int32 Best = INDEX_NONE;
	double BestOff = UE_BIG_NUMBER;
	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		const FVector To = GetFruitLocation(i) - Eye;
		const double Off = (To - Forward * FVector::DotProduct(To, Forward)).Size();
		if (CanPickFruit(i) && Off < BestOff)
		{
			BestOff = Off;
			Best = i;
		}
	}
	return Best;
}

FText ADNICropPlant::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	if (!bPlanted)
	{
		const UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
		return Inventory && Inventory->CountOf(DNIItems::TomatoSeed) > 0 ? LOCTEXT("Plant", "Plant a seed") : FText::GetEmpty();
	}
	return GetRipeFruitCount() > 0 ? LOCTEXT("Pick", "Pick tomato") : FText::GetEmpty();
}

void ADNICropPlant::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (bPlanted)
	{
		PickFruit(FindFruitFor(Player), Player);
	}
	else
	{
		PlantSeed(Player);
	}
}

bool ADNICropPlant::PickFruit(int32 FruitIndex, APawn* Picker)
{
	UDNIInventoryComponent* Inventory = Picker ? Picker->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!CanPickFruit(FruitIndex) || !Inventory)
	{
		return false;
	}
	if (Inventory->Add(DNIItems::Tomato) < 1)
	{
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->Notify(LOCTEXT("BagFull", "The bag is full."), DNIItems::Tomato);
		}
		return false;
	}
	FFruit& Fruit = Fruits[FruitIndex];
	UStaticMeshComponent* Mesh = FruitMeshes[FruitIndex];
	Fruit.Phase = 0.f;
	Fruit.bRegrowing = true;
	Fruit.FlightTime = 0.f;
	Fruit.Picker = Picker;
	Fruit.FlightStart = Mesh->GetComponentLocation();
	Fruit.FlightScale = Mesh->GetComponentScale();
	++PickedCount;

	Kick(-1.6f);
	PlayAt(PickSound, Fruit.FlightStart);
	if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
	{
		Farm->Count(TEXT("Harvested.Tomato"));
		Farm->Reach(DNIMilestones::FirstHarvest);
	}
	return true;
}

void ADNICropPlant::PlayAt(USoundBase* Sound, const FVector& Where) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where);
	}
}

#undef LOCTEXT_NAMESPACE
