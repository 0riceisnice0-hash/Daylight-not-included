#include "Crops/DNICropPlant.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Player/DNIHUD.h"
#include "Player/DNIPlayerController.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

/**
 * Light path. 0: the plant is an IDNILightReceiver with a Receptor box (blocks LightBeam), as in Beta 1.
 * 1: OPTICS' volumes (docs/design/OPTICS.md): one to three boxes fitted to the drawn plant that absorb a share of each ray crossing them,
 * plus the bed's cell, credited by the solver; the Receptor and the meshes ignore LightBeam. Define it to 1 when RegisterVolume compiles.
 */
#ifndef DNI_CROPS_OPTICS_VOLUMES
#define DNI_CROPS_OPTICS_VOLUMES 1
#endif

#define LOCTEXT_NAMESPACE "DNICrop"

namespace
{
	TAutoConsoleVariable<float> CVarGrowthSpeed(TEXT("dni.Crop.GrowthSpeed"), 1.f, TEXT("Multiplier on all crop growth (testing)."));
	TAutoConsoleVariable<float> CVarLightScale(TEXT("dni.Crop.LightScale"), 1.f, TEXT("Multiplier on the light plants receive (tuning)."));

	constexpr int32 StageCount = 4;

	/** Growth at which each stage takes over from the one before, and half the width of that changeover. */
	constexpr float StageStart[StageCount] = { 0.f, 0.25f, 0.52f, 0.76f };
	constexpr float BlendHalf = 0.08f;
	/** Growth at which each stage mesh stands at its modelled size. */
	constexpr float StageNatural[StageCount] = { 0.15f, 0.42f, 0.68f, 1.f };
	constexpr float SeedlingStartScale = 0.8f;

	/** Greybox sizes, also the fallback when a mesh has no usable bounds (fractions of the crop's own size). */
	constexpr float GreyHeightShare[StageCount] = { 0.16f, 0.42f, 0.75f, 1.f };
	constexpr float GreyWidthShare[StageCount] = { 0.3f, 0.55f, 0.8f, 1.f };
	constexpr float GreyFruitRadius = 4.f;

	constexpr float ReceptorMinHeight = 6.f;
	constexpr float LookMinHeight = 22.f;
	/** Soil top above the bed's floor. */
	constexpr float SoilDepth = 34.f;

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
	constexpr double MarkerRange = 9000.0;
	/** Nearer than this the fruit speaks for itself. */
	constexpr double RipeMarkerFrom = 350.0;
	constexpr float CheerTime = 0.35f;
	constexpr int32 SparkleCount = 9;
	constexpr double LabelRange = 520.0;
	constexpr bool bWorldLabel = false;	// Beta 3: drawn by the HUD instead (ADNIHUD::DrawPlantLabel)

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
	WetPatch->DecalSize = FVector(14.0, 46.0, 46.0);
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	GreyboxPlant = Cone.Object;
	GreyboxFruit = Sphere.Object;
}

void ADNICropPlant::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyBaseArt();
	ApplyDef();
	RefreshAll();
}

ADNICropBed* ADNICropPlant::GetBed() const
{
	return Cast<ADNICropBed>(GetOwner());
}

void ADNICropPlant::RefreshAll()
{
	UpdatePlantVisual();
	UpdateFruit(0.f);
	UpdateReceptor();
	UpdateSoil();
}

void ADNICropPlant::ApplyBaseArt()
{
	if (bBaseArtDone)
	{
		return;
	}
	bBaseArtDone = true;
	const auto Dress = [this](UStaticMeshComponent* Component, const TCHAR* Name, double GreySize)
	{
		UStaticMesh* Mesh = DNICrops::CachedMesh(Name);
		DNIArt::SetMesh(Component, Mesh ? Mesh : GreyboxFruit.Get());
		Component->SetRelativeScale3D(FVector(Mesh ? 1.0 : GreySize / 100.0));
	};
	Dress(SeedHole, TEXT("SM_SeedHole"), 8.0);
	const auto Find = [](TObjectPtr<USoundBase>& Sound, const TCHAR* Name)
	{
		if (!Sound)
		{
			Sound = DNICrops::CachedSound(Name);
		}
	};
	Find(LightOnSound, TEXT("S_Plant_Wake"));
	Find(StageUpSound, TEXT("S_Plant_Grow"));
	Find(RipeSound, TEXT("S_Plant_Ripe"));
	Find(PickSound, TEXT("S_Plant_Pick"));
	Find(PlantSound, TEXT("S_Plant_Seed"));
}

/** The markers, stems, fruit, sparkles and light only exist once something is planted: 580 empty beds must stay cheap to spawn. */
void ADNICropPlant::EnsureVisuals()
{
	if (bVisuals)
	{
		return;
	}
	bVisuals = true;
	const auto MakeMesh = [this](const FName Name)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this, Name);
		Mesh->SetupAttachment(Body);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetReceivesDecals(false);
		return Mesh;
	};
	const auto Dress = [this](UStaticMeshComponent* Component, const TCHAR* Name, double GreySize)
	{
		UStaticMesh* Mesh = DNICrops::CachedMesh(Name);
		DNIArt::SetMesh(Component, Mesh ? Mesh : GreyboxFruit.Get());
		Component->SetRelativeScale3D(FVector(Mesh ? 1.0 : GreySize / 100.0));
	};
	DropMarker = MakeMesh(TEXT("DropMarker"));
	SunMarker = MakeMesh(TEXT("SunMarker"));
	RipeMarker = MakeMesh(TEXT("RipeMarker"));
	GrowMarker = MakeMesh(TEXT("GrowMarker"));
	ShadeMarker = MakeMesh(TEXT("ShadeMarker"));
	Dress(DropMarker, TEXT("SM_Marker_Drop"), 6.0);
	Dress(SunMarker, TEXT("SM_Marker_Sun"), 6.0);
	Dress(RipeMarker, TEXT("SM_Marker_Ripe"), 6.0);
	Dress(GrowMarker, TEXT("SM_Marker_Grow"), 6.0);
	Dress(ShadeMarker, TEXT("SM_Marker_Shade"), 6.0);
	for (UStaticMeshComponent* Marker : { DropMarker.Get(), SunMarker.Get(), RipeMarker.Get(), GrowMarker.Get(), ShadeMarker.Get() })
	{
		Marker->SetupAttachment(SoilRoot);
		Marker->SetCastShadow(false);
		Marker->SetVisibility(false);
		Marker->RegisterComponent();
	}

	Sparkles = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Sparkles"));
	Sparkles->SetupAttachment(SoilRoot);
	Sparkles->SetMobility(EComponentMobility::Movable);
	Sparkles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparkles->SetCastShadow(false);
	Sparkles->SetVisibility(false);
	DNIArt::SetMesh(Sparkles, GreyboxFruit);
	if (UMaterialInterface* Glint = DNICrops::CachedMaterial(TEXT("M_DNI_Glint"), TEXT("Tools/")))
	{
		Sparkles->SetMaterial(0, Glint);
	}
	Sparkles->RegisterComponent();
	for (int32 i = 0; i < SparkleCount; ++i)
	{
		Sparkles->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)));
	}

	GlowLight = NewObject<UPointLightComponent>(this, TEXT("GlowLight"));
	GlowLight->SetupAttachment(SoilRoot);
	GlowLight->SetMobility(EComponentMobility::Movable);
	GlowLight->SetCastShadows(false);
	GlowLight->SetAttenuationRadius(240.f);
	GlowLight->SetLightColor(FLinearColor(0.25f, 1.f, 0.8f));
	GlowLight->SetIntensity(0.f);
	GlowLight->SetVisibility(false);
	GlowLight->RegisterComponent();

	for (int32 i = 0; i < StageCount; ++i)
	{
		UStaticMeshComponent* Stage = MakeMesh(*FString::Printf(TEXT("Stage%d"), i));
		Stage->RegisterComponent();
		Stages.Add(Stage);
	}
	for (int32 i = 0; i < MaxFruit; ++i)
	{
		UStaticMeshComponent* Fruit = MakeMesh(*FString::Printf(TEXT("Fruit%d"), i));
		Fruit->RegisterComponent();
		FruitMeshes.Add(Fruit);
	}
}

void ADNICropPlant::EnsureLabel()
{
	if (Label)
	{
		return;
	}
	Label = NewObject<UTextRenderComponent>(this, TEXT("Label"));
	Label->SetupAttachment(SoilRoot);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(7.f);
	Label->SetTextRenderColor(FColor(255, 238, 200));
	Label->SetCastShadow(false);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetVisibility(false);
	Label->RegisterComponent();
}

/** Loads the meshes of the current crop into the stage and fruit components. Cheap when nothing changed. */
void ADNICropPlant::ApplyDef()
{
	if (Def == LoadedDef)
	{
		return;
	}
	LoadedDef = Def;
	if (Def)
	{
		EnsureVisuals();
	}
	if (!bVisuals)
	{
		return;
	}
	const FDNICropDef* Use = Def;
	for (int32 i = 0; i < StageCount; ++i)
	{
		UStaticMesh* Mesh = Use ? DNICrops::CachedMesh(*FString::Printf(TEXT("SM_%s_S%d"), Use->Mesh, i)) : nullptr;
		const float GreyHeight = (Use ? Use->Height : 60.f) * GreyHeightShare[i];
		StageHeight[i] = GreyHeight;
		StageHalfWidth[i] = (Use ? Use->HalfWidth : 20.f) * GreyWidthShare[i];
		if (Mesh)
		{
			const FBox Bounds = Mesh->GetBoundingBox();
			if (Bounds.Max.Z > 1.f)
			{
				StageHeight[i] = static_cast<float>(Bounds.Max.Z);
				StageHalfWidth[i] = static_cast<float>(0.25 * (Bounds.GetSize().X + Bounds.GetSize().Y));
			}
		}
		DNIArt::SetMesh(Stages[i], Mesh ? Mesh : GreyboxPlant.Get());
	}

	UStaticMesh* FruitMesh = Use ? DNICrops::GetFruitMesh(*Use) : nullptr;
	const int32 Count = Use ? FMath::Min(Use->FruitCount, FMath::Min(Use->FruitPoints.Num(), MaxFruit)) : 0;
	Fruits.SetNum(Count);
	FruitMaterials.SetNum(MaxFruit);
	for (int32 i = 0; i < MaxFruit; ++i)
	{
		DNIArt::SetMesh(FruitMeshes[i], FruitMesh ? FruitMesh : GreyboxFruit.Get());
		FruitMeshes[i]->SetVisibility(false);
		FruitMaterials[i] = nullptr;
		if (i < Count && FruitMesh)
		{
			// The fruit skin is the slot with the crop material; the calyx and stem keep their own.
			int32 Skin = FruitMeshes[i]->GetMaterialIndex(TEXT("M_Crop"));
			if (Skin == INDEX_NONE)
			{
				Skin = FruitMeshes[i]->GetMaterialIndex(TEXT("M_Tomato"));
			}
			FruitMaterials[i] = FruitMeshes[i]->CreateDynamicMaterialInstance(FMath::Max(0, Skin));
		}
	}
	GlowLight->SetVisibility(Use && Use->Glow > 0.f);
}

void ADNICropPlant::BeginPlay()
{
	Super::BeginPlay();
	ApplyBaseArt();
	ApplyDef();
	if (UMaterialInterface* Wet = DNICrops::CachedMaterial(TEXT("M_DNI_WetSoil"), TEXT("Tools/")))
	{
		WetMaterial = UMaterialInstanceDynamic::Create(Wet, this);
		WetPatch->SetDecalMaterial(WetMaterial);
	}
	// Desynchronise the beds, deterministically.
	SwayClock = FMath::Frac(GetActorLocation().X * 0.0173 + GetActorLocation().Y * 0.0311) * 20.f;
	RefreshAll();

	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RegisterReceiver(this);
#if DNI_CROPS_OPTICS_VOLUMES
		const FIntVector Cell = UDNICropSubsystem::CellOf(GetActorLocation() - FVector(0.0, 0.0, 34.0));
		Optics->RegisterCells(this, FIntPoint(Cell.X, Cell.Y), FIntPoint(1, 1), Cell.Z);
		Receptor->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
#endif
	}
}

void ADNICropPlant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const UWorld* World = GetWorld();
	if (UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr)
	{
		Optics->UnregisterReceiver(this);
#if DNI_CROPS_OPTICS_VOLUMES
		Optics->UnregisterOwner(this);
#endif
	}
	Super::EndPlay(EndPlayReason);
}

void ADNICropPlant::Count(const FString& Event) const
{
	if (UDNIFarmState* Farm = GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr)
	{
		Farm->Count(FName(*Event));
	}
}

float ADNICropPlant::GrowthBoost() const
{
	const ADNICropBed* Bed = GetBed();
	return Bed && Bed->IsFertilised() ? DNICrops::FertiliserBoost : 1.f;
}

// ---------------------------------------------------------------- light, water, growth

void ADNICropPlant::ReceiveLight(const FDNIReceivedLight& Light)
{
	if (DebugLight < 0.f)
	{
		ReceivedIntensity = Light.Intensity() * CVarLightScale.GetValueOnGameThread();
	}
	FVector Direction;
	float Power = 0.f;
	const UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>();
	if (Light.Intensity() > 0.f && Optics && Optics->GetIncoming(this, nullptr, Direction, Power))
	{
		LightFrom = FVector2D(-Direction.X, -Direction.Y);
	}
}

float ADNICropPlant::GetLightPercent() const
{
	return Def ? Def->PercentForLight(ReceivedIntensity) : 0.f;
}

bool ADNICropPlant::IsTooBright() const
{
	return bPlanted && Def && Def->LightNeed == EDNILightNeed::Dark && Wilt > 0.25f;
}

bool ADNICropPlant::NeedsWater() const
{
	return bPlanted && !IsWet() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::NeedsLight() const
{
	return bPlanted && Def && Def->LightNeed == EDNILightNeed::Light && !IsBeingFed() && GetRipeFruitCount() < Fruits.Num();
}

bool ADNICropPlant::IsGrowing() const
{
	return bPlanted && IsWet() && IsBeingFed() && GetRipeFruitCount() < Fruits.Num() && (Def && (Def->bRegrows || Growth < 1.f));
}

void ADNICropPlant::AddWater(float Amount)
{
	const bool bWasWet = IsWet();
	Moisture = FMath::Clamp(Moisture + FMath::Max(0.f, Amount), 0.f, 1.f);
	if (!bWasWet && IsWet())
	{
		Kick(0.7f);
		if (bPlanted)
		{
			Count(TEXT("Watered"));
		}
	}
}

bool ADNICropPlant::PlantSeed(APawn* Player)
{
	UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (bPlanted || !Inventory)
	{
		return false;
	}
	// The seed packet in hand first; otherwise whatever seed the bag has.
	const FDNICropDef* Pick = DNICrops::FromSeed(Inventory->GetHeld().Item);
	if (!Pick || Inventory->CountOf(Pick->SeedItem) < 1)
	{
		Pick = nullptr;
		for (const FDNICropDef& Candidate : DNICrops::All())
		{
			if (Inventory->CountOf(Candidate.SeedItem) > 0)
			{
				Pick = &Candidate;
				break;
			}
		}
	}
	if (!Pick || !Inventory->Remove(Pick->SeedItem))
	{
		return false;
	}
	return PlantCrop(Pick->Id);
}

bool ADNICropPlant::PlantCrop(FName CropId)
{
	const FDNICropDef* Found = DNICrops::Find(CropId);
	if (bPlanted || !Found)
	{
		return false;
	}
	Def = Found;
	bPlanted = true;
	Growth = 0.f;
	GrowthShown = 0.f;
	LastStage = 0;
	Wilt = 0.f;
	PickedCount = 0;
	bWasRipe = false;
	bLitCounted = false;
	Firmness = IsWet() ? 1.f : 0.f;
	Lean = FVector2D::ZeroVector;
	ApplyDef();
	for (FFruit& Fruit : Fruits)
	{
		Fruit = FFruit();
	}
	Kick(1.5f);
	RefreshAll();
	PlayAt(TEXT("Plant.Seed"), GetActorLocation());
	if (ADNICropBed* Bed = GetBed())
	{
		Bed->NoteSeed(Found->SeedItem);
	}
	Count(TEXT("Planted"));
	Count(FString::Printf(TEXT("Planted.%s"), *Found->Id.ToString()));
	if (IsWet())
	{
		// Watered first, planted second: the plant still starts out wet.
		Count(TEXT("Watered"));
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
	return true;
}

void ADNICropPlant::ClearPlant()
{
	bPlanted = false;
	Growth = 0.f;
	GrowthShown = 0.f;
	LastStage = 0;
	Wilt = 0.f;
	bWasFed = false;
	for (FFruit& Fruit : Fruits)
	{
		Fruit.Phase = 0.f;
		Fruit.bRegrowing = false;
	}
	RefreshAll();
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
}

void ADNICropPlant::DigUp(APawn* By)
{
	if (!bPlanted || !Def)
	{
		return;
	}
	if (UDNIInventoryComponent* Inventory = By ? By->FindComponentByClass<UDNIInventoryComponent>() : nullptr)
	{
		Inventory->Add(Def->SeedItem);
	}
	PlayAt(TEXT("Plant.Pick"), GetActorLocation());
	Count(TEXT("DugUp"));
	ClearPlant();
	Kick(-1.f);
}

void ADNICropPlant::DebugSetGrowth(float NewGrowth)
{
	Growth = FMath::Clamp(NewGrowth, 0.f, 1.f);
	GrowthShown = Growth;
	LastStage = 0;
	while (LastStage + 1 < StageCount && Growth >= StageStart[LastStage + 1])
	{
		++LastStage;
	}
	for (FFruit& Fruit : Fruits)
	{
		Fruit.Phase = Growth >= 1.f ? 1.f : FMath::Clamp((Growth - FruitStart) / (1.f - FruitStart), 0.f, 1.f);
	}
	bWasRipe = Growth >= 1.f;
	RefreshAll();
}

void ADNICropPlant::DebugSetRipe()
{
	DebugSetGrowth(1.f);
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
	int32 Version = 2;
	Ar << Version;
	FName CropId = Def ? Def->Id : NAME_None;
	int32 Num = Fruits.Num();
	Ar << bPlanted << CropId << Moisture << Growth << Lean << PickedCount << Num;
	if (Ar.IsLoading())
	{
		Def = DNICrops::Find(CropId);
		if (!Def)
		{
			bPlanted = false;
		}
		ApplyDef();
	}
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
		GrowthShown = Growth;
		LastStage = 0;
		while (LastStage + 1 < StageCount && Growth >= StageStart[LastStage + 1])
		{
			++LastStage;
		}
		bWasRipe = bPlanted && Growth >= 1.f;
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
	if (DebugLight >= 0.f)
	{
		ReceivedIntensity = DebugLight;
	}
	const float DrySeconds = Def ? Def->SecondsToDry : 360.f;
	Moisture = FMath::Max(0.f, Moisture - DeltaSeconds / FMath::Max(DrySeconds, 1.f));
	UpdateGrowth(DeltaSeconds);
	UpdateMotion(DeltaSeconds);
	UpdatePlantVisual();
	UpdateFruit(DeltaSeconds);
	UpdateReceptor();
	UpdateSoil();
	UpdateMarkers(DeltaSeconds);
	UpdateLabel();
}

void ADNICropPlant::UpdateGrowth(float DeltaSeconds)
{
	const bool bLit = bPlanted && Def && Def->LightNeed == EDNILightNeed::Light && IsBeingFed();
	WakeRest = FMath::Max(0.f, WakeRest - DeltaSeconds);
	if (bLit && !bWasFed)
	{
		// A wobbling beam must not set it off again and again.
		if (WakeRest <= 0.f)
		{
			Kick(2.6f);
			WakeBurst = 1.f;
			PlayAt(TEXT("Plant.Wake"), GetActorLocation());
		}
		WakeRest = 1.5f;
		if (!bLitCounted)
		{
			// Once per planting: the tutorial counts plants lit for the first time.
			bLitCounted = true;
			Count(TEXT("Lit"));
		}
	}
	bWasFed = bLit;

	// Eased, so a flickering beam does not flicker the growth, and still within a second of any change.
	const float LiveRate = (bPlanted && IsWet()) ? GetGrowthRate() : 0.f;
	if (LiveRate > 0.f)
	{
		SunStore = FMath::Min(SunMemory, SunStore + DeltaSeconds);
		StoredRate = LiveRate;
	}
	else if (bPlanted && IsWet() && Def && Def->LightNeed == EDNILightNeed::Light)
	{
		SunStore = FMath::Max(0.f, SunStore - DeltaSeconds);
	}
	else
	{
		SunStore = 0.f;
	}
	// Out of the light it grows on banked sun for a few seconds, so aiming need not be perfect every frame.
	const float WantRate = LiveRate > 0.f ? LiveRate : SunStore > 0.f ? StoredRate : 0.f;
	RateShown += (WantRate - RateShown) * Settle(DeltaSeconds, 0.35f);
	const float WantWilt = (bPlanted && Def) ? Def->WiltForLight(ReceivedIntensity) : 0.f;
	Wilt += (WantWilt - Wilt) * Settle(DeltaSeconds, WantWilt > Wilt ? 1.2f : 3.f);

	GrowthShown += (Growth - GrowthShown) * Settle(DeltaSeconds, 0.45f);
	if (FMath::Abs(Growth - GrowthShown) < 0.0005f)
	{
		GrowthShown = Growth;
	}
	if (!bPlanted || !Def)
	{
		return;
	}
	if (Wilt > 0.7f && Growth > StageStart[1])
	{
		// Left in the bright for a long time, a dark-loving plant slowly loses what it grew.
		Growth = FMath::Max(StageStart[1], Growth - DeltaSeconds * 0.008f);
	}
	if (RateShown < 0.001f)
	{
		return;
	}

	const float Step = DeltaSeconds * RateShown * GrowthBoost() * CVarGrowthSpeed.GetValueOnGameThread();
	if (Growth >= 1.f)
	{
		if (!Def->bRegrows)
		{
			return;
		}
		for (FFruit& Fruit : Fruits)
		{
			const bool bWasFruitRipe = Fruit.Phase >= 1.f;
			Fruit.Phase = FMath::Min(1.f, Fruit.Phase + Step / FMath::Max(Def->SecondsToRegrow, 0.1f));
			if (!bWasFruitRipe && Fruit.Phase >= 1.f)
			{
				Kick(0.7f);
				PlayAt(TEXT("Plant.Ripe"), GetActorLocation());
				Count(TEXT("Ripe"));
				Count(FString::Printf(TEXT("Ripe.%s"), *Def->Id.ToString()));
			}
		}
		return;
	}

	Growth = FMath::Min(1.f, Growth + Step / FMath::Max(Def->SecondsToRipen, 0.1f));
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
		Kick(1.0f);
		PlayAt(TEXT("Plant.Grow"), GetActorLocation());
	}
	if (Growth >= 1.f && !bWasRipe)
	{
		bWasRipe = true;
		Kick(2.2f);
		PlayAt(TEXT("Plant.Ripe"), GetActorLocation());
		Count(TEXT("Ripe"));
		Count(FString::Printf(TEXT("Ripe.%s"), *Def->Id.ToString()));
	}
}

// ---------------------------------------------------------------- how it looks

void ADNICropPlant::UpdateMotion(float DeltaSeconds)
{
	const bool bDark = Def && Def->LightNeed == EDNILightNeed::Dark;
	const bool bLit = bPlanted && IsBeingFed();
	const float WantVigour = bLit && IsWet() ? FMath::Min(GetGrowthRate(), 1.f - Wilt) : 0.f;
	Vigour += (WantVigour - Vigour) * Settle(DeltaSeconds, WantVigour > Vigour ? 0.25f : 0.5f);
	const float WantFirm = FMath::SmoothStep(0.f, 2.f * DryBelow, Moisture) * (1.f - 0.85f * Wilt);
	Firmness += (WantFirm - Firmness) * Settle(DeltaSeconds, 0.35f);
	// Leaves fold in the dark and throw themselves open when light arrives. Without water they only half manage.
	const float WantWake = bDark ? (1.f - Wilt) : !bLit ? 0.f : IsWet() ? 1.f : 0.45f;
	Wake += (WantWake - Wake) * Settle(DeltaSeconds, WantWake > Wake ? 0.14f : 0.6f);
	SwayClock += DeltaSeconds * Vigour;
	// Turns towards light slowly, and keeps its bend when the light goes. Dark-lovers do not turn.
	if (bLit && !bDark)
	{
		const FVector2D WantLean = LightFrom.GetSafeNormal() * static_cast<double>(MaxLean * FMath::Sqrt(GetGrowthRate()));
		Lean += (WantLean - Lean) * static_cast<double>(Settle(DeltaSeconds, 1.1f));
	}
	else if (bDark)
	{
		Lean += (FVector2D::ZeroVector - Lean) * static_cast<double>(Settle(DeltaSeconds, 2.f));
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

	const float Variant = FMath::Frac(GetActorLocation().X * 0.0137 + GetActorLocation().Y * 0.0291);
	// Light and water: sways and breathes. Dry: sinks and flops over. Wet but dark: upright and still.
	const float Flop = 15.f * (1.f - Firmness);
	// A breath of cave air moves every plant a little, lit or not; light and water add the lively sway on top.
	const double AirTime = GetWorld()->GetTimeSeconds() + Variant * 40.0;
	const float AirA = 0.9f * FMath::Sin(AirTime * 0.9) + 0.4f * FMath::Sin(AirTime * 2.1 + 1.3);
	const float AirB = 0.7f * FMath::Sin(AirTime * 0.7 + 2.0) + 0.3f * FMath::Sin(AirTime * 1.9);
	const float SwayA = AirA + 2.4f * Vigour * FMath::Sin(SwayClock * 5.2f);
	const float SwayB = AirB + 1.6f * Vigour * FMath::Sin(SwayClock * 3.7f + 1.f);
	const float Breath = 0.018f * Vigour * FMath::Sin(SwayClock * 6.6f);
	const float Tall = FMath::Lerp(0.80f, 1.f, Firmness) * FMath::Lerp(0.93f, 1.04f, Wake) + Breath + Pop;
	const float Wide = (1.f + 0.06f * (1.f - Firmness)) * FMath::Lerp(0.80f, 1.06f, Wake) - 0.4f * (Breath + Pop);
	// Quarter turns only keep the art's fruit on the side the player works from; small variety on top.
	const float Yaw = 35.f * FMath::Sin(Variant * 6.28f);

	const FVector2D FlopSide(FMath::Cos(Variant * 6.28), FMath::Sin(Variant * 6.28));
	const FVector2D Tip = Lean + FlopSide * static_cast<double>(Flop) + FVector2D(SwayA, SwayB);
	const double Angle = Tip.Size();
	const FQuat Tilt = Angle > 0.01 ? FQuat(FVector(-Tip.Y, Tip.X, 0.0) / Angle, FMath::DegreesToRadians(Angle)) : FQuat::Identity;
	const FQuat Facing(FRotator(0.f, Yaw, 0.f));
	// Every plant is a little taller or squatter, wider or slimmer than its neighbours.
	const float VarTall = 0.93f + 0.14f * FMath::Frac(Variant * 7.31f);
	const float VarWide = 0.94f + 0.12f * FMath::Frac(Variant * 3.77f + 0.4f);
	Body->SetRelativeTransform(FTransform(Tilt * Facing, FVector::ZeroVector, FVector(Wide * VarWide, Wide * VarWide, Tall * VarTall)));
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
	if (!bVisuals)
	{
		return;
	}
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* Camera = Viewer ? Viewer->PlayerCameraManager.Get() : nullptr;
	const FVector Eye = Camera ? Camera->GetCameraLocation() : GetActorLocation();
	const double Distance = FVector::Dist(Eye, GetActorLocation());
	const double Scale = FMath::Max(MarkerMinScale, Distance * MarkerScale);
	const double Clock = GetWorld()->GetTimeSeconds() + GetActorLocation().X * 0.011;

	bool bWanted[MarkerCount] = {};
	bool bLitButDry = false;
	if (bPlanted && Camera && Distance < MarkerRange)
	{
		bWanted[0] = NeedsWater();
		bWanted[1] = NeedsLight();
		bWanted[2] = HasRipeFruit() && Distance > RipeMarkerFrom;
		bWanted[3] = IsGrowing();
		bWanted[4] = IsTooBright();
		bLitButDry = NeedsWater() && IsBeingFed();
	}
	// Room for two. Picking can wait for a thirsty plant, and light can wait for a ripe one.
	bWanted[1] &= !(bWanted[0] && bWanted[2]);
	bWanted[3] &= (bWanted[0] + bWanted[1] + bWanted[2] + bWanted[4]) < 2;

	const FVector Above = GetActorLocation() + FVector(0.0, 0.0, CurrentHeight + 9.0 + (6.5 + 0.9 * FMath::Sin(Clock * 2.6)) * Scale);
	const FRotator Facing = (Eye - Above).Rotation();
	const FVector Across = Facing.RotateVector(FVector::RightVector);
	UStaticMeshComponent* const Icons[MarkerCount] = { DropMarker, SunMarker, RipeMarker, GrowMarker, ShadeMarker };
	int32 Wanted = 0;
	for (int32 k = 0; k < MarkerCount; ++k)
	{
		Wanted += bWanted[k] ? 1 : 0;
	}
	double Offset = -0.5 * MarkerWidth * (Wanted - 1);
	for (int32 k = 0; k < MarkerCount; ++k)
	{
		const bool bMet = k == 0 ? IsWet() : k == 1 && IsBeingFed();
		if (!bWanted[k] && MarkerShown[k] > 0.8f && bMet)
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

	// Glints: climbing the plant while it grows, a burst of leaf sparkle when light first arrives, a twinkle around ripe fruit,
	// and a spray where a fruit was just picked.
	BurstTime = FMath::Max(0.f, BurstTime - DeltaSeconds);
	WakeBurst = FMath::Max(0.f, WakeBurst - DeltaSeconds);
	const bool bRipeGlint = HasRipeFruit() && Distance < 1800.0;
	const bool bGlitter = (IsGrowing() || WakeBurst > 0.f || bRipeGlint || BurstTime > 0.f) && Distance < 3000.0;
	Sparkles->SetVisibility(bGlitter);
	if (bGlitter)
	{
		const int32 SparkleNum = Sparkles->GetInstanceCount();
		const FVector Ripe = GetFruitWorldLocation() - GetActorLocation();
		for (int32 i = 0; i < SparkleNum; ++i)
		{
			FVector At;
			double Size;
			const double Trip = FMath::Frac(Clock * 0.8 + i * 0.618);
			const double Lift = 0.011 * FMath::Max(1.0, Distance / 260.0);
			if (BurstTime > 0.f)
			{
				// Spray out of the stem a fruit left.
				const double T = 1.0 - BurstTime / 0.45;
				const double A = i * 2.4;
				At = BurstAt + FVector(FMath::Cos(A) * 14.0 * T, FMath::Sin(A) * 14.0 * T, 12.0 * FMath::Sin(T * UE_DOUBLE_PI * 0.8) - 6.0 * T * T);
				Size = Lift * 1.2 * (1.0 - T) + 0.0001;
			}
			else if (WakeBurst > 0.f)
			{
				// Light just reached it: glints shoot up through the leaves.
				const double T = 1.0 - WakeBurst;
				const double A = i * 2.4 + T * 2.0;
				const double Radius = (CurrentHalfWidth + 4.0) * (0.4 + T);
				At = FVector(Radius * FMath::Cos(A), Radius * FMath::Sin(A), 4.0 + T * (CurrentHeight + 14.0) * (0.5 + 0.5 * FMath::Frac(i * 0.37)));
				Size = Lift * 1.6 * FMath::Sin(T * UE_DOUBLE_PI) + 0.0001;
			}
			else if (IsGrowing() || !bRipeGlint)
			{
				// Each glint climbs around the plant, swelling and fading once per trip.
				const double Turn = i * 2.4 + Trip * 2.0;
				const double Radius = CurrentHalfWidth + 5.0;
				At = FVector(Radius * FMath::Cos(Turn), Radius * FMath::Sin(Turn), 4.0 + Trip * (CurrentHeight + 6.0));
				Size = Lift * FMath::Sin(Trip * UE_DOUBLE_PI) * Vigour + 0.0001;
			}
			else
			{
				// Ripe: a slow twinkle around the fruit, so it reads from across the farm.
				const double Turn = i * 2.4 + Clock * 0.6;
				At = Ripe + FVector(7.0 * FMath::Cos(Turn), 7.0 * FMath::Sin(Turn), 6.0 * FMath::Sin(Trip * UE_DOUBLE_PI * 2.0));
				Size = Lift * 0.9 * FMath::Max(0.0, FMath::Sin(Trip * UE_DOUBLE_PI)) + 0.0001;
			}
			Sparkles->UpdateInstanceTransform(i, FTransform(FQuat::Identity, At, FVector(Size)), false, i == SparkleNum - 1, true);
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
	CurrentHeight = bPlanted ? HeightAtGrowth(GrowthShown) : 0.f;
	CurrentHalfWidth = 0.f;
	if (!bVisuals)
	{
		return;
	}
	const float G = GrowthShown;

	// The new mesh opens out inside the old one, then the old one folds away, so the silhouette never dips.
	for (int32 i = 0; i < StageCount; ++i)
	{
		const float In = i == 0 ? 1.f : Ramp(StageStart[i] - BlendHalf, StageStart[i] + BlendHalf, G);
		const float Out = i == StageCount - 1 ? 0.f : Ramp(StageStart[i + 1] - BlendHalf, StageStart[i + 1] + BlendHalf, G);
		const float Open = In * (1.f - Out);
		const float Unfold = FMath::Min(1.f, 2.f * Open);
		const bool bVisible = bPlanted && Open > 0.02f;
		Stages[i]->SetVisibility(bVisible);

		const float Tall = CurrentHeight / FMath::Max(StageHeight[i], 1.f);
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

		const bool bGreybox = Stages[i]->GetStaticMesh() == GreyboxPlant;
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
	if (!bVisuals)
	{
		return;
	}
	const bool bGreybox = !(Def && DNICrops::GetFruitMesh(*Def));
	const float UnitScale = (bGreybox ? GreyFruitRadius / 50.f : 1.f) * (Def ? Def->FruitScale : 1.f);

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
			// Beta 3 (FLOW, critic 025): fruit points are centimetres on the grown plant (Def->Height tall), not units of whatever mesh was
			// exported. Scaling by the mesh's own stretch put tomatoes above a short mesh's leaves, like a hat.
			const float Grown = Def->Height > 1.f ? CurrentHeight / Def->Height : 1.f;
			Mesh->SetRelativeLocation(Def->FruitPoints[i] * Grown - FVector(0.f, 0.f, bGreybox ? GreyFruitRadius * Swell : 0.f));
			Mesh->SetRelativeScale3D(FVector(UnitScale * FMath::Max(Swell, 0.01f)));
			if (UMaterialInstanceDynamic* Skin = FruitMaterials[i])
			{
				Skin->SetScalarParameterValue(TEXT("Ripeness"), Red);
				Skin->SetVectorParameterValue(TEXT("Unripe"), Def->Unripe);
				Skin->SetScalarParameterValue(TEXT("Glow"), Def->Glow * Red * Swell);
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

	// Glowcaps light their own corner of the cave, in step with how much is ripe.
	if (Def && Def->Glow > 0.f)
	{
		float Brightness = 0.f;
		for (const FFruit& Fruit : Fruits)
		{
			Brightness += Fruit.Phase;
		}
		Brightness = bPlanted ? FMath::Max(0.12f * GrowthShown, Brightness / FMath::Max(1, Fruits.Num())) : 0.f;
		GlowLight->SetRelativeLocation(FVector(0.f, 0.f, 14.f + CurrentHeight * 0.5f));
		GlowLight->SetIntensity(70.f * Brightness);
		GlowLight->SetVisibility(Brightness > 0.01f);
	}
}

void ADNICropPlant::UpdateReceptor()
{
	const ECollisionEnabled::Type Wanted = bPlanted ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
	if (Receptor->GetCollisionEnabled() != Wanted)
	{
		Receptor->SetCollisionEnabled(Wanted);
	}
	// The box is fitted to the plant as drawn, in centimetre steps: the trace shape is not rebuilt for every hair of growth.
	const float Height = FMath::RoundToFloat(FMath::Max(bPlanted ? CurrentHeight : 0.f, ReceptorMinHeight));
	const float Half = FMath::RoundToFloat(FMath::Clamp(CurrentHalfWidth * 0.9f, 4.f, 46.f));
	const FVector Extent(Half, Half, 0.5f * Height);
	if (!Receptor->GetUnscaledBoxExtent().Equals(Extent, 0.1f))
	{
		Receptor->SetBoxExtent(Extent, false);
		Receptor->SetRelativeLocation(FVector(0.f, 0.f, 0.5f * Height));
	}
	// The look box covers the whole cell from the bed floor up to the top of the plant.
	const float Look = FMath::RoundToFloat(FMath::Max(bPlanted ? CurrentHeight : 0.f, LookMinHeight));
	const float LookHalf = 0.5f * (Look + SoilDepth);
	if (!FMath::IsNearlyEqual(LookTarget->GetUnscaledBoxExtent().Z, LookHalf, 0.1))
	{
		LookTarget->SetBoxExtent(FVector(49.f, 49.f, LookHalf), false);
		LookTarget->SetRelativeLocation(FVector(0.f, 0.f, LookHalf - SoilDepth));
	}
#if DNI_CROPS_OPTICS_VOLUMES
	// Stem and canopy boxes fitted to the drawn plant, refreshed only when the size changes by a centimetre.
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		const float Stem = FMath::Max(2.f, CurrentHalfWidth * 0.18f);
		const FVector Base = GetActorLocation();
		FDNILightVolume Canopy;
		Canopy.Transform = FTransform(FQuat::Identity, Base + FVector(0.0, 0.0, Height * 0.62f));
		Canopy.Extent = FVector(Half, Half, FMath::Max(2.f, Height * 0.38f));
		Canopy.Absorb = 0.65f;
		FDNILightVolume Trunk;
		Trunk.Transform = FTransform(FQuat::Identity, Base + FVector(0.0, 0.0, Height * 0.3f));
		Trunk.Extent = FVector(Stem, Stem, FMath::Max(2.f, Height * 0.3f));
		Trunk.Absorb = 0.65f;
		const bool bOn = bPlanted;
		for (int32 k = 0; k < 2; ++k)
		{
			int32& Handle = VolumeHandles[k];
			if (bOn && Handle == INDEX_NONE)
			{
				Handle = Optics->RegisterVolume(this, k == 0 ? Canopy : Trunk);
			}
			else if (bOn)
			{
				Optics->UpdateVolume(Handle, k == 0 ? Canopy : Trunk);
			}
			else if (Handle != INDEX_NONE)
			{
				Optics->UnregisterVolume(Handle);
				Handle = INDEX_NONE;
			}
		}
	}
#endif
}

void ADNICropPlant::UpdateLabel()
{
	const ADNIPlayerController* Controller = Cast<ADNIPlayerController>(GetWorld()->GetFirstPlayerController());
	const APlayerCameraManager* Camera = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
	// Beta 3 (FLOW): the HUD draws this as screen text now (ADNIHUD::DrawPlantLabel); the world label was cut up by fog and bed edges.
	const bool bShow = bWorldLabel && Camera && Controller->GetFocusedPlant() == this && FVector::Dist(Camera->GetCameraLocation(), GetActorLocation()) < LabelRange;
	if (bShow)
	{
		EnsureLabel();
	}
	if (!Label)
	{
		return;
	}
	if (Label->IsVisible() != bShow)
	{
		Label->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	const FVector Eye = Camera->GetCameraLocation();
	const FVector At = GetActorLocation() + FVector(0.0, 0.0, FMath::Max(CurrentHeight, 24.f) + 22.0);
	Label->SetWorldLocationAndRotation(At, (Eye - At).Rotation());
	const double Distance = FVector::Dist(Eye, At);
	Label->SetWorldSize(FMath::Clamp(Distance * 0.032, 4.0, 14.0));
	Label->SetText(GetStatusText());
}

FText ADNICropPlant::GetStatusText() const
{
	const int32 WaterPct = FMath::RoundToInt(100.f * Moisture);
	if (!bPlanted || !Def)
	{
		return FText::FromString(FString::Printf(TEXT("Empty bed\nWater %d%%"), WaterPct));
	}
	FString State;
	if (HasRipeFruit())
	{
		State = TEXT("ripe!");
	}
	else if (NeedsWater())
	{
		State = TEXT("needs water");
	}
	else if (NeedsLight())
	{
		State = TEXT("needs light");
	}
	else if (IsTooBright())
	{
		State = TEXT("too bright, wilting");
	}
	else if (Growth >= 1.f)
	{
		State = TEXT("regrowing");
	}
	else
	{
		State = FString::Printf(TEXT("growing %d%%"), FMath::RoundToInt(100.f * Growth));
	}
	const int32 LightPct = FMath::RoundToInt(GetLightPercent());
	return FText::FromString(FString::Printf(TEXT("%s: %s\nLight %d%%   Water %d%%"), Def->Name, *State, LightPct, WaterPct));
}

FBox ADNICropPlant::GetReceptorBounds() const
{
	return Receptor->Bounds.GetBox();
}

FVector ADNICropPlant::GetFruitLocation(int32 FruitIndex) const
{
	return Fruits.IsValidIndex(FruitIndex) ? FVector(FruitMeshes[FruitIndex]->Bounds.Origin) : GetActorLocation();
}

FVector ADNICropPlant::GetFruitWorldLocation() const
{
	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		if (CanPickFruit(i))
		{
			return GetFruitLocation(i);
		}
	}
	return GetActorLocation() + FVector(0.0, 0.0, CurrentHeight * 0.5);
}

// ---------------------------------------------------------------- the player's hands

bool ADNICropPlant::CanPickFruit(int32 FruitIndex) const
{
	return bPlanted && Fruits.IsValidIndex(FruitIndex) && Fruits[FruitIndex].Phase >= 1.f && Fruits[FruitIndex].FlightTime < 0.f;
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
	const UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (Inventory && Inventory->GetHeld().Item == DNICrops::Fertiliser && Inventory->CountOf(DNICrops::Fertiliser) > 0)
	{
		const ADNICropBed* Bed = GetBed();
		return Bed && !Bed->IsFertilised() ? LOCTEXT("Fertilise", "Spread fertiliser") : FText::GetEmpty();
	}
	if (!bPlanted)
	{
		if (!Inventory)
		{
			return FText::GetEmpty();
		}
		for (const FDNICropDef& Candidate : DNICrops::All())
		{
			if (Inventory->CountOf(Candidate.SeedItem) > 0)
			{
				return FText::Format(LOCTEXT("Plant", "Plant {0}"), FText::FromString(Candidate.Name));
			}
		}
		return FText::GetEmpty();
	}
	return GetRipeFruitCount() > 0 ? FText::Format(LOCTEXT("Pick", "Pick {0}"), FText::FromString(Def->Name)) : FText::GetEmpty();
}

void ADNICropPlant::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	const UDNIInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (Inventory && Inventory->GetHeld().Item == DNICrops::Fertiliser)
	{
		if (ADNICropBed* Bed = GetBed())
		{
			Bed->Fertilise(Player);
		}
		return;
	}
	if (bPlanted)
	{
		PickFruit(FindFruitFor(Player), Player);
	}
	else
	{
		PlantSeed(Player);
	}
}

FText ADNICropPlant::GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const ADNICropBed* Bed = GetBed();
	return Bed ? Bed->GetAltHint(Player, Part) : FText::GetEmpty();
}

void ADNICropPlant::AltInteract(APawn* Player, UPrimitiveComponent* Part)
{
	if (ADNICropBed* Bed = GetBed())
	{
		Bed->AltInteract(Player, Part);
	}
}

bool ADNICropPlant::PickFruit(int32 FruitIndex, APawn* Picker)
{
	UDNIInventoryComponent* Inventory = Picker ? Picker->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!CanPickFruit(FruitIndex) || !Inventory || !Def)
	{
		return false;
	}
	if (Inventory->Add(Def->ProduceItem) < 1)
	{
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->Notify(LOCTEXT("BagFull", "The bag is full."), Def->ProduceItem);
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

	// Picking dries the soil, and uses up a little of the fertiliser.
	Moisture = FMath::Max(0.f, Moisture - Def->HarvestDry / FMath::Max(1, Fruits.Num()));
	if (ADNICropBed* Bed = GetBed())
	{
		Bed->ConsumeFertiliser();
	}
	Kick(-2.4f);
	BurstAt = Fruit.FlightStart - GetActorLocation();
	BurstTime = 0.45f;
	PlayAt(TEXT("Plant.Pick"), Fruit.FlightStart);
	Count(TEXT("Harvested"));
	Count(FString::Printf(TEXT("Harvested.%s"), *Def->Id.ToString()));
	if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
	{
		Farm->Reach(DNIMilestones::FirstHarvest);
	}

	if (!Def->bRegrows)
	{
		// Pulled up: the plant is gone, and a carrot may leave its seed behind.
		if (Def->SeedBackPercent > 0 && FMath::RandRange(1, 100) <= Def->SeedBackPercent)
		{
			Inventory->Add(Def->SeedItem);
		}
		ClearPlant();
	}
	return true;
}

FName ADNICropPlant::Harvest(int32& OutCount, APawn* PickerOrNull)
{
	OutCount = 0;
	if (!bPlanted || !Def)
	{
		return NAME_None;
	}
	for (int32 i = 0; i < Fruits.Num(); ++i)
	{
		if (!CanPickFruit(i))
		{
			continue;
		}
		++OutCount;
		FFruit& Fruit = Fruits[i];
		Fruit.Phase = 0.f;
		Fruit.bRegrowing = true;
		FruitMeshes[i]->SetVisibility(false);
		Moisture = FMath::Max(0.f, Moisture - Def->HarvestDry / FMath::Max(1, Fruits.Num()));
		if (ADNICropBed* Bed = GetBed())
		{
			Bed->ConsumeFertiliser();
		}
		Count(TEXT("Harvested"));
		Count(FString::Printf(TEXT("Harvested.%s"), *Def->Id.ToString()));
	}
	if (OutCount == 0)
	{
		return NAME_None;
	}
	PickedCount += OutCount;
	Kick(-1.6f);
	PlayAt(TEXT("Plant.Pick"), GetActorLocation());
	const FName Item = Def->ProduceItem;
	if (!Def->bRegrows)
	{
		if (UDNIInventoryComponent* Inventory = PickerOrNull ? PickerOrNull->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
			Inventory && Def->SeedBackPercent > 0 && FMath::RandRange(1, 100) <= Def->SeedBackPercent)
		{
			Inventory->Add(Def->SeedItem);
		}
		ClearPlant();
	}
	return Item;
}

void ADNICropPlant::PlayAt(const TCHAR* Name, const FVector& Where) const
{
	UDNIAudioSubsystem::Sfx(this, FName(Name), Where);
}

#undef LOCTEXT_NAMESPACE
