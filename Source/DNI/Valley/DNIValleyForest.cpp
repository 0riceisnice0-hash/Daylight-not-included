#include "Valley/DNIValleyForest.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarForestDensity(
	TEXT("dni.Forest.Density"), 1.f, TEXT("Share of the valley's trees drawn, 0..1 (read when the map starts)."), ECVF_Scalability);

namespace
{
	float Hash01(int32 A, int32 B, int32 Salt)
	{
		uint32 H = static_cast<uint32>(A) * 73856093u ^ static_cast<uint32>(B) * 19349663u ^ static_cast<uint32>(Salt) * 83492791u;
		H = (H ^ (H >> 16)) * 0x45d9f3bu;
		H = (H ^ (H >> 16)) * 0x45d9f3bu;
		H ^= H >> 16;
		return (H & 0xFFFFFF) / 16777216.f;
	}
}

ADNIValleyForest::ADNIValleyForest()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ADNIValleyForest::BeginPlay()
{
	Super::BeginPlay();
	Grow();
}

int32 ADNIValleyForest::Grow()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	for (UHierarchicalInstancedStaticMeshComponent* Old : Kinds)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Kinds.Reset();
	Count = 0;

	for (const FName& Name : TreeMeshes)
	{
		const FString Path = FString::Printf(TEXT("/Game/Valley/Env/Trees/%s.%s"), *Name.ToString(), *Name.ToString());
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			continue;
		}
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetupAttachment(RootComponent);
		H->SetMobility(EComponentMobility::Static);
		H->SetStaticMesh(Mesh);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCanEverAffectNavigation(false);
		H->SetCullDistances(0, static_cast<int32>(DrawDistance));
		H->bAffectDistanceFieldLighting = false;
		H->SetCastShadow(true);
		H->RegisterComponent();
		Kinds.Add(H);
	}
	if (Kinds.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("DNIValleyForest: no tree meshes in /Game/Valley/Env/Trees; no forest"));
		return 0;
	}

	TArray<FBox> Clear = KeepClear;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (KeepClearTag != NAME_None && It->ActorHasTag(KeepClearTag))
		{
			Clear.Add(It->GetComponentsBoundingBox(true).ExpandBy(KeepClearMargin));
		}
	}

	const float Density = FMath::Clamp(CVarForestDensity.GetValueOnGameThread(), 0.f, 1.f);
	const FVector Centre = GetActorLocation();
	const int32 NX = FMath::CeilToInt(Extent.X * 2.0 / Spacing), NY = FMath::CeilToInt(Extent.Y * 2.0 / Spacing);
	const float CosMax = FMath::Cos(FMath::DegreesToRadians(MaxSlopeDeg));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIForest), false);
	Params.bReturnPhysicalMaterial = false;
	TArray<TArray<FTransform>> Placed;
	Placed.SetNum(Kinds.Num());

	for (int32 IX = 0; IX < NX; ++IX)
	{
		for (int32 IY = 0; IY < NY; ++IY)
		{
			// Clumps: a slow field decides how dense this patch of hillside is; open glades and thick stands.
			const float Clump = 0.5f + 0.5f * FMath::Sin(IX * 0.071f + Seed) * FMath::Cos(IY * 0.053f - Seed * 0.3f);
			if (Hash01(IX, IY, Seed) > Density * (0.35f + 0.65f * Clump))
			{
				continue;
			}
			const double X = Centre.X - Extent.X + (IX + Hash01(IX, IY, Seed + 1)) * Spacing;
			const double Y = Centre.Y - Extent.Y + (IY + Hash01(IX, IY, Seed + 2)) * Spacing;
			bool bClear = false;
			for (const FBox& Box : Clear)
			{
				if (X >= Box.Min.X && X <= Box.Max.X && Y >= Box.Min.Y && Y <= Box.Max.Y)
				{
					bClear = true;
					break;
				}
			}
			if (bClear)
			{
				continue;
			}
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, FVector(X, Y, 400000.0), FVector(X, Y, -100000.0), ECC_WorldStatic, Params))
			{
				continue;
			}
			// Only on the ground itself (landscape, or a mesh tagged DNIGround): never on a roof, a road mesh or a machine.
			if (!Hit.GetActor() || !(Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape")) || Hit.GetActor()->ActorHasTag(TEXT("DNIGround"))))
			{
				continue;
			}
			const double Z = Hit.ImpactPoint.Z;
			if (Z < FloorZ || Hit.ImpactNormal.Z < CosMax)
			{
				continue;
			}
			const float Line = FMath::Clamp(static_cast<float>((TreelineZ - Z) / FMath::Max(TreelineFade, 1.f)), 0.f, 1.f);
			if (Hash01(IX, IY, Seed + 3) > Line)
			{
				continue;
			}
			const int32 Kind = FMath::Min(static_cast<int32>(Hash01(IX, IY, Seed + 4) * Kinds.Num()), Kinds.Num() - 1);
			// Smaller near the treeline, a natural spread of ages elsewhere.
			const float Scale = (0.55f + 0.6f * Hash01(IX, IY, Seed + 5)) * (0.6f + 0.4f * Line);
			const FRotator Rot(0.f, Hash01(IX, IY, Seed + 6) * 360.f, 0.f);
			// Planted, not floating (CRITIC): on a slope the downhill side of the trunk is lower than the hit point, so sink the base by
			// the drop across the root flare (~1.6 m wide at full scale) plus 40 cm.
			const double Tan = FMath::Sqrt(FMath::Max(0.0, 1.0 - Hit.ImpactNormal.Z * Hit.ImpactNormal.Z)) / FMath::Max(0.2, static_cast<double>(Hit.ImpactNormal.Z));
			const double Sink = 40.0 + 80.0 * Scale * Tan + 25.0 * Scale;
			Placed[Kind].Add(FTransform(Rot, FVector(X, Y, Z - Sink), FVector(Scale)));
		}
	}
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		Kinds[Kind]->AddInstances(Placed[Kind], false, false);
		Count += Placed[Kind].Num();
	}
	UE_LOG(LogTemp, Log, TEXT("DNIValleyForest: %d trees"), Count);
	return Count;
}
