#include "Story/DNITutorial.h"
#include "Player/DNIArt.h"

#include "Core/DNILayout3.h"
#include "Crops/DNICropPlant.h"
#include "Factory/DNIGrid.h"
#include "HAL/IConsoleManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Story/DNIStoryData.h"
#include "Story/DNIStorySubsystem.h"

#define LOCTEXT_NAMESPACE "DNITutorial"

namespace
{
	// Where the first beds go (grid cells; a cell spans [X*100, X*100+100)). From docs/BETA2_DESIGN.md: the Sunspot is near (1550, 2100) and the
	// farm lies behind it in -X. Three beds in a row along Y, about 5 m from the Sunspot, off the ramp and out of the beam, so the hand mirror
	// held in the Sunspot reaches them. WORLD may move the Sunspot; change these three numbers and the box follows.
	constexpr int32 BedX = 12;
	constexpr int32 BedY0 = 14;
	constexpr int32 BedCount = 3;
	constexpr int32 SunspotX = 14;
	constexpr int32 SunspotY = 21;
	constexpr float BoxHeight = 60.f;
	// The held hand mirror, from the feet: up, and ahead of the eyes towards what is looked at (INTEGRATOR's Beta 2 playtest found the glass here).
	constexpr double HandHeight = 135.0;
	constexpr double HandAhead = 45.0;

	bool ClassNamed(const AActor* A, const TCHAR* Part) { return A && A->GetClass()->GetName().Contains(Part); }
}

// ---------------------------------------------------------------- the box

ADNIGuideBox::ADNIGuideBox()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ADNIGuideBox::SetCells(const TArray<FIntPoint>& Cells, float FloorZ, const FLinearColor& Colour, const FVector2D& Offset)
{
	SetActorLocation(FVector(Offset.X, Offset.Y, FloorZ));
	if (Cells == Current && Material)
	{
		return;
	}
	Current = Cells;
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	Parts.Reset();

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_GuideBox.M_GuideBox"));
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!Cube || !Base)
	{
		return;
	}
	Material = UMaterialInstanceDynamic::Create(Base, this);
	Material->SetVectorParameterValue(TEXT("Color"), Colour);
	Material->SetVectorParameterValue(TEXT("BaseColor"), Colour);

	const auto Add = [&](const FVector& Centre, const FVector& SizeCm)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		DNIArt::SetMesh(C, Cube);
		C->SetMaterial(0, Material);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
		C->SetupAttachment(GetRootComponent());
		C->RegisterComponent();
		C->SetRelativeLocation(Centre);
		C->SetRelativeScale3D(SizeCm / 100.f);
		Parts.Add(C);
	};
	constexpr float W = 3.f;   // edge thickness
	for (const FIntPoint& Cell : Cells)
	{
		const FVector Min(Cell.X * 100.f, Cell.Y * 100.f, 0.f);
		const FVector Mid = Min + FVector(50.f, 50.f, 0.f);
		Add(Mid + FVector(0.f, 0.f, 1.f), FVector(96.f, 96.f, 2.f));   // the slab
		for (const float Sx : { -1.f, 1.f })
		{
			for (const float Sy : { -1.f, 1.f })
			{
				Add(Mid + FVector(Sx * 48.5f, Sy * 48.5f, BoxHeight * 0.5f), FVector(W, W, BoxHeight));          // posts
				Add(Mid + FVector(Sx * 48.5f, 0.f, BoxHeight), FVector(W, 97.f, W));                           // top edges
				Add(Mid + FVector(0.f, Sy * 48.5f, BoxHeight), FVector(97.f, W, W));
			}
		}
	}
}

void ADNIGuideBox::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Time += DeltaTime;
	// A slow breath so the box reads as an invitation, not a fixture.
	SetActorScale3D(FVector(1.f, 1.f, 0.9f + 0.1f * FMath::Sin(Time * 2.4f)));
}

// ---------------------------------------------------------------- the subsystem

UDNITutorial* UDNITutorial::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNITutorial>() : nullptr;
}

TStatId UDNITutorial::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNITutorial, STATGROUP_Tickables);
}

void UDNITutorial::Deinitialize()
{
	if (Box.IsValid())
	{
		Box->Destroy();
	}
	Super::Deinitialize();
}

void UDNITutorial::GetBedCells(TArray<FIntPoint>& Out)
{
	for (int32 i = 0; i < BedCount; ++i)
	{
		Out.Add(FIntPoint(BedX, BedY0 + i));
	}
}

FIntPoint UDNITutorial::GetSunspotCell() { return FIntPoint(SunspotX, SunspotY); }

FVector UDNITutorial::GetHandSpot(const UWorld* World)
{
	TArray<FIntPoint> Beds;
	GetBedCells(Beds);
	const FVector BedsMid = DNIHollow::CellCentre(Beds.IsEmpty() ? FIntPoint(BedX, BedY0) : Beds[Beds.Num() / 2], 0.f);
	double Ground = DNIHollow::SunspotCentre.Z;
	FVector Spot = DNIHollow::SunspotCentre;
	// The ground under the spot sets the hand's height, which moves the spot: settle it in a few rounds.
	for (int32 Round = 0; Round < 3; ++Round)
	{
		const double Up = FMath::Max(20.0, HandHeight + Ground - DNIHollow::SunspotCentre.Z);
		const FVector Axis = DNIHollow::SunspotCentre - DNIHollow::SunDirection * (Up / FMath::Max(0.05, -static_cast<double>(DNIHollow::SunDirection.Z)));
		const FVector2D ToBeds = (FVector2D(BedsMid) - FVector2D(Axis)).GetSafeNormal();
		Spot = FVector(FVector2D(Axis) - ToBeds * HandAhead, Ground);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIHandSpot), false);
		if (World && World->LineTraceSingleByChannel(Hit, Spot + FVector(0.0, 0.0, 400.0), Spot - FVector(0.0, 0.0, 600.0), ECC_WorldStatic, Params))
		{
			Ground = Hit.ImpactPoint.Z;
		}
	}
	Spot.Z = Ground;
	return Spot;
}

int32 UDNITutorial::CheckTargetCells(const UWorld* World)
{
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(World);
	int32 Failures = 0;
	const FVector2D Sun(DNIHollow::SunspotCentre.X, DNIHollow::SunspotCentre.Y);
	auto Check = [&](const TCHAR* What, const FIntPoint& Cell, bool bNeedsReach)
	{
		const FVector2D Centre((Cell.X + 0.5) * 100.0, (Cell.Y + 0.5) * 100.0);
		const bool bGround = Grid ? Grid->IsBuildableGround(Cell) : DNIHollow::IsBuildableXY(Centre.X, Centre.Y);
		const bool bNoBuild = Grid && Grid->IsNoBuild(Cell);
		const float Reach = FVector2D::Distance(Sun, Centre);
		const bool bReach = !bNeedsReach || Reach <= 900.f;  // a hand mirror held in the Sunspot lights beds within about 9 m
		const bool bOk = bGround && !bNoBuild && bReach;
		UE_LOG(LogTemp, Display, TEXT("TutorialPlacementCheck %s %s cell (%d,%d): ground=%d nobuild=%d reach=%.0f cm%s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), What, Cell.X, Cell.Y,
			bGround ? 1 : 0, bNoBuild ? 1 : 0, Reach, bReach ? TEXT("") : TEXT(" TOO FAR"));
		Failures += bOk ? 0 : 1;
	};
	TArray<FIntPoint> Beds;
	GetBedCells(Beds);
	for (const FIntPoint& Cell : Beds)
	{
		Check(TEXT("bed"), Cell, true);
	}
	Check(TEXT("sunspot(mirror)"), GetSunspotCell(), false);
	Check(TEXT("sell chute belt end"), DNIHollow::SellChuteCell, false);
	UE_LOG(LogTemp, Display, TEXT("TutorialPlacementCheck %s: %d failures"), Failures ? TEXT("FAILED") : TEXT("PASSED"), Failures);
	return Failures;
}

namespace
{
	FAutoConsoleCommandWithWorld GDNITutorialPlacement(TEXT("dni.Tutorial.PlacementCheck"), TEXT("Check every tutorial target cell passes the builder's placement test."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { UDNITutorial::CheckTargetCells(World); }));
}

bool UDNITutorial::GetGuideCells(TArray<FIntPoint>& Out) const
{
	if (Guide == TEXT("beds"))
	{
		GetBedCells(Out);
	}
	else if (Guide == TEXT("sunspot"))
	{
		Out.Add(GetSunspotCell());
	}
	else if (Guide == TEXT("handspot"))
	{
		const FVector Spot = GetHandSpot(GetWorld());
		Out.Add(FIntPoint(FMath::FloorToInt(Spot.X / 100.0), FMath::FloorToInt(Spot.Y / 100.0)));
	}
	return !Out.IsEmpty();
}

bool UDNITutorial::IsRecommendedCell(const FIntPoint& Cell) const
{
	TArray<FIntPoint> Cells;
	return !GetGuideCells(Cells) || Cells.Contains(Cell);
}

FText UDNITutorial::GetNotRecommendedText() const
{
	const FDNIStoryData& Data = FDNIStoryData::Get();
	const FText* Line = Data.Lines.Find(TEXT("notrecommended"));
	return Line ? *Line : LOCTEXT("NotRec", "Not recommended: the hand mirror cannot reach there.");
}

int32 UDNITutorial::CountBedsInBox() const
{
	TArray<FIntPoint> Cells;
	GetBedCells(Cells);
	int32 Num = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (ClassNamed(*It, TEXT("CropBed")) && !It->ActorHasTag(TEXT("DNIGhost")))
		{
			const FVector L = It->GetActorLocation();
			Num += Cells.Contains(FIntPoint(FMath::FloorToInt(L.X / 100.f), FMath::FloorToInt(L.Y / 100.f))) ? 1 : 0;
		}
	}
	return Num;
}

int32 UDNITutorial::CountFedBeds() const
{
	int32 Num = 0;
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		Num += It->IsPlanted() && It->IsBeingFed() ? 1 : 0;
	}
	return Num;
}

void UDNITutorial::SetGuide(FName NewGuide)
{
	Guide = NewGuide;
	TArray<FIntPoint> Cells;
	if (!GetGuideCells(Cells))
	{
		if (Box.IsValid())
		{
			Box->SetActorHiddenInGame(true);
		}
		return;
	}
	if (!Box.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Box = GetWorld()->SpawnActor<ADNIGuideBox>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	if (Box.IsValid())
	{
		Box->SetActorHiddenInGame(false);
		if (Guide == TEXT("handspot"))
		{
			// Not a build cell: a place to stand, centred where the glass meets the beam rather than snapped to the grid.
			const FVector Spot = GetHandSpot(GetWorld());
			const FVector2D Offset = FVector2D(Spot) - FVector2D(DNIHollow::CellCentre(Cells[0], 0.f));
			Box->SetCells(Cells, static_cast<float>(Spot.Z) + 1.f, FLinearColor(0.15f, 1.f, 0.35f), Offset);
		}
		else
		{
			Box->SetCells(Cells, 1.f, FLinearColor(0.15f, 1.f, 0.35f));
		}
	}
}

void UDNITutorial::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Poll -= DeltaTime;
	if (Poll > 0.f)
	{
		return;
	}
	Poll = 0.25f;
	const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this);
	const FName Wanted = Story ? Story->GetGuideId() : NAME_None;
	if (Wanted != Guide)
	{
		SetGuide(Wanted);
	}
}

#undef LOCTEXT_NAMESPACE
