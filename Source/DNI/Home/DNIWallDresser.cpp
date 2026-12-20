#include "Home/DNIWallDresser.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/DNILayout3.h"
#include "Engine/World.h"
#include "Home/DNIHome.h"
#include "Player/DNIArt.h"

ADNIWallDresser::ADNIWallDresser()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (const TCHAR* N : { TEXT("A"), TEXT("B"), TEXT("C") })
	{
		Moss.Add(Group(*FString::Printf(TEXT("Moss%s"), N), *FString::Printf(TEXT("SM_Home_Moss_%s"), N)));
		Glow.Add(Group(*FString::Printf(TEXT("Glow%s"), N), *FString::Printf(TEXT("SM_Home_Glowcap_%s"), N)));
		Crystal.Add(Group(*FString::Printf(TEXT("Crystal%s"), N), *FString::Printf(TEXT("SM_Home_Crystal_%s"), N)));
	}
	for (const TCHAR* N : { TEXT("A"), TEXT("B") })
	{
		Roots.Add(Group(*FString::Printf(TEXT("Roots%s"), N), *FString::Printf(TEXT("SM_Home_Roots_%s"), N)));
	}
	Lanterns = Group(TEXT("WallLanterns"), TEXT("SM_Home_WallLantern"));
}

UInstancedStaticMeshComponent* ADNIWallDresser::Group(const TCHAR* Name, const TCHAR* MeshName)
{
	UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	C->SetupAttachment(RootComponent);
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(C, DNIArt::Mesh(MeshName));
	}
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->SetCullDistances(0, 9000);
	return C;
}

bool ADNIWallDresser::Hit(const FVector& From, const FVector& Dir, float Depth, FVector& OutPoint, FVector& OutNormal) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WallDress), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * Depth, ECC_Visibility, Q) || Cast<ADNIHome>(H.GetActor()))
	{
		return false;
	}
	OutPoint = H.ImpactPoint;
	OutNormal = H.ImpactNormal;
	return true;
}

void ADNIWallDresser::BeginPlay()
{
	Super::BeginPlay();
	if (Amount <= 0.f || !GetWorld())
	{
		return;
	}
	using namespace DNIHollow;
	FRandomStream R(Seed);
	int32 Index = 0;
	auto Place = [&](UInstancedStaticMeshComponent* C, const FVector& P, const FVector& N, float ScaleLo, float ScaleHi, float Lift)
	{
		const FQuat Align = FRotationMatrix::MakeFromZ(N).ToQuat();
		const FQuat Spin(FVector::UpVector, R.FRandRange(0.f, TWO_PI));
		const float S = R.FRandRange(ScaleLo, ScaleHi);
		C->AddInstance(FTransform(Align * Spin, P + N * Lift, FVector(S)), true);
	};
	// Stay clear of the hut and of the lift and chute doorways.
	auto Reserved = [&](const FVector& P)
	{
		return P.X > 2650.f && P.Y > 1550.f && P.Y < 2350.f;
	};

	// Beta 3 (CAVE): the moss blobs floated off the rock and the glowcaps grew sideways out of the walls (user: "mushrooms are growing
	// sideways"). Parked: the rock material carries the moss now, and upright mushroom clusters stand on the ground in the margin.
	// Only the two wall lanterns by home stay (CRITIC liked the lantern pools).
	for (const FDressSpot& Spot : TArrayView<const FDressSpot>())
	{
		++Index;
		const FVector N(FMath::Cos(FMath::DegreesToRadians(Spot.Yaw)), FMath::Sin(FMath::DegreesToRadians(Spot.Yaw)), 0.f);
		const FVector T(-N.Y, N.X, 0.f);
		auto Find = [&](float Along, float Height, FVector& P, FVector& Nrm)
		{
			const FVector At = Spot.Pos + T * Along + FVector(0.f, 0.f, Height - Spot.Pos.Z);
			return Hit(At + N * 200.f, -N, 420.f, P, Nrm) && !Reserved(P) && FMath::Abs(Nrm.Z) < 0.7f;
		};
		FVector P, Nrm;
		const int32 MossN = FMath::RoundToInt(R.FRandRange(2.f, 4.5f) * Amount);
		for (int32 i = 0; i < MossN; ++i)
		{
			if (Find(R.FRandRange(-250.f, 250.f), R.FRandRange(30.f, 280.f), P, Nrm))
			{
				Place(Moss[R.RandRange(0, 2)], P, Nrm, 1.2f, 2.4f, -1.5f);
			}
		}
		const int32 GlowN = FMath::RoundToInt(R.FRandRange(0.7f, 2.2f) * Amount);
		for (int32 i = 0; i < GlowN; ++i)
		{
			if (Find(R.FRandRange(-250.f, 250.f), R.FRandRange(25.f, 120.f), P, Nrm))
			{
				Place(Glow[R.RandRange(0, 2)], P, Nrm, 1.1f, 2.0f, -1.f);
			}
		}
		if (R.FRand() < 0.55f * Amount && Find(R.FRandRange(-200.f, 200.f), R.FRandRange(90.f, 260.f), P, Nrm))
		{
			Place(Crystal[R.RandRange(0, 2)], P, Nrm, 1.3f, 2.4f, -2.f);
		}
		if (R.FRand() < 0.5f * Amount && Find(R.FRandRange(-220.f, 220.f), R.FRandRange(330.f, 480.f), P, Nrm))
		{
			// Roots hang: their local +Z points down, and they stand a little off the wall.
			const FQuat Spin(FVector::UpVector, R.FRandRange(0.f, TWO_PI));
			Roots[R.RandRange(0, 1)]->AddInstance(FTransform(FQuat(FRotator(180.f, 0.f, 0.f)) * Spin, P + Nrm * 6.f, FVector(R.FRandRange(0.9f, 1.5f))), true);
		}
	}

	// A few wall lanterns by home, and the light they give.
	for (int32 i = 0; i < 2; ++i)
	{
		const FDressSpot& Spot = WallSpots[i];
		FVector P, Nrm;
		const FVector At = Spot.Pos + FVector(0.f, 0.f, 150.f - Spot.Pos.Z + 60.f);
		if (Hit(At + FVector(-200.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f), 420.f, P, Nrm))
		{
			Lanterns->AddInstance(FTransform(FRotator(0.f, Spot.Yaw, 0.f), P), true);
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetMobility(EComponentMobility::Movable);
			L->SetupAttachment(RootComponent);
			L->RegisterComponent();
			L->SetWorldLocation(P + FVector(-26.f, 0.f, -14.f));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(110.f);
			L->SetAttenuationRadius(380.f);
			L->SetLightColor(FLinearColor(1.f, 0.64f, 0.32f));
			L->SetCastShadows(false);
		}
	}
}
