#include "Home/DNIMineCorner.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout3.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Player/DNIArt.h"

ADNIMineCorner::ADNIMineCorner()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

float ADNIMineCorner::FloorAt(const FVector& P) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(MineFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 200), P - FVector(0, 0, 200), ECC_Visibility, Q))
	{
		return Hit.ImpactPoint.Z;
	}
	return 0.f;
}

UStaticMeshComponent* ADNIMineCorner::Put(const TCHAR* Mesh, const FVector& Where, float Yaw, float Scale)
{
	UStaticMesh* M = DNIArt::Mesh(Mesh);
	if (!M)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	DNIArt::SetMesh(C, M);
	C->SetMobility(EComponentMobility::Static);
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	C->SetWorldLocationAndRotation(Where, FRotator(0.f, Yaw, 0.f));
	C->SetWorldScale3D(FVector(Scale));
	return C;
}

void ADNIMineCorner::Light(const FVector& Where, const FLinearColor& Colour, float Candela, float Radius)
{
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetCastShadows(false);
	L->SetLightColor(Colour);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candela);
	L->SetAttenuationRadius(Radius);
	L->RegisterComponent();
	L->SetWorldLocation(Where);
}

void ADNIMineCorner::BeginPlay()
{
	Super::BeginPlay();
	const float WallX = DNIHollow::HallMin.X + 50.f;           // inside the non-buildable 100 cm margin at the -X wall
	const float Cy = DNIHollow::FarEndCentre.Y;
	auto Pt = [&](float Y, float Dx = 0.f) { FVector P(WallX + Dx, Y, 0.f); P.Z = FloorAt(P); return P; };

	// Rails run along Y in the margin, 100 per piece, ending at a collapsed adit.
	const float RailY0 = Cy - 1100.f;
	for (int32 i = 0; i < 9; ++i)
	{
		Put(TEXT("SM_Biome_Rails"), Pt(RailY0 + 50.f + i * 100.f), 90.f);
	}
	Put(TEXT("SM_Biome_MineCart"), Pt(RailY0 + 380.f), 90.f);
	Put(TEXT("SM_Biome_Shoring"), Pt(RailY0 + 1000.f, -10.f), 90.f);
	Put(TEXT("SM_Biome_Shoring"), Pt(RailY0 + 1100.f, 0.f), 80.f);

	// Glowcap groves and crystals at the rails' ends, hugging the wall.
	const FLinearColor Teal(0.45f, 0.95f, 0.8f);
	for (float Y : { RailY0 - 90.f, RailY0 + 1320.f })
	{
		const FVector P = Pt(Y, -5.f);
		Put(TEXT("SM_Biome_GlowcapGrove"), P, FMath::Fmod(Y, 360.f));
		Put(TEXT("SM_Biome_GlowcapGrove_Glow"), P, FMath::Fmod(Y, 360.f));
		Light(P + FVector(40, 0, 60), Teal, 45.f, 260.f);
	}
	const FLinearColor Violet(0.6f, 0.4f, 1.f);
	for (float Y : { RailY0 + 150.f, RailY0 + 800.f })
	{
		const FVector P = Pt(Y, 5.f);
		Put(TEXT("SM_Biome_CrystalCluster"), P, 30.f);
		Put(TEXT("SM_Biome_CrystalCluster_Glow"), P, 30.f);
		Light(P + FVector(0, 0, 45), Violet, 60.f, 300.f);
	}

	// A small pool in a levelled hollow of the west margin (Art/cave3/build.py POOL_SITE flattens the rubble there, so no gap shows
	// under the rim). It used to sit on the rubble in the south-west corner.
	const FVector Pool(-6300.f, -2200.f, 0.f);
	FVector PoolP = Pool;
	PoolP.Z = FloorAt(Pool);
	Put(TEXT("SM_Biome_PoolRim"), PoolP, 0.f);
	Put(TEXT("SM_Biome_PoolWater"), PoolP, 0.f);
	Light(PoolP + FVector(0, 0, 50), FLinearColor(0.4f, 0.8f, 1.f), 35.f, 260.f);
}
