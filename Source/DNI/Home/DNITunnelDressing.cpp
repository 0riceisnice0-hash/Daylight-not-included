#include "Home/DNITunnelDressing.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/DNILayout3.h"
#include "Engine/World.h"
#include "Player/DNIArt.h"

ADNITunnelDressing::ADNITunnelDressing()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Frames = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Frames"));
	Frames->SetupAttachment(RootComponent);
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(Frames, DNIArt::Mesh(TEXT("SM_Home_TunnelFrame")));
	}
	Frames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Frames->SetCastShadow(false);
	Lamps = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Lamps"));
	Lamps->SetupAttachment(RootComponent);
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(Lamps, DNIArt::Mesh(TEXT("SM_Home_ParapetLamp")));
	}
	Lamps->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lamps->SetCastShadow(false);
}

void ADNITunnelDressing::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	auto AddLight = [&](const FVector& At, float Intensity, float Radius)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(RootComponent);
		L->RegisterComponent();
		L->SetWorldLocation(At);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Intensity);
		L->SetAttenuationRadius(Radius);
		L->SetLightColor(FLinearColor(1.f, 0.64f, 0.32f));
		L->SetCastShadows(false);
	};
	using namespace DNIHollow;
	// Frames: the layout gives the middle of the floor and the rotation (pitch -30, yaw 180).
	int32 N = 0;
	for (const FTimberFrame& F : TunnelFrames)
	{
		if (!bFrames)
		{
			break;
		}
		Frames->AddInstance(FTransform(FRotator(F.Pitch, F.Yaw, 0.f), F.Pos), true);
		if ((N++ % 2) == 0)
		{
			// The hung lantern is 456 cm up the frame's own Z (perpendicular to the floor).
			AddLight(F.Pos + FRotator(F.Pitch, F.Yaw, 0.f).RotateVector(FVector(0.f, 0.f, 440.f)), 110.f, 380.f);
		}
	}
	// Ramp lanterns, standing on the parapet along y ~1871; found by tracing down onto the post tops.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RampLamps), false, this);
	for (int32 i = 0; i < LampCount; ++i)
	{
		const float X = RampFootX - 160.f - LampEvery * i;
		const float Y = 1871.f;
		FHitResult Hit;
		const float Z = RampSurfaceZ(X);
		if (World->LineTraceSingleByChannel(Hit, FVector(X, Y, Z + 200.f), FVector(X, Y, Z - 20.f), ECC_Visibility, Q))
		{
			const FVector At = Hit.ImpactPoint;
			Lamps->AddInstance(FTransform(FRotator::ZeroRotator, At), true);
			AddLight(At + FVector(0.f, 0.f, 28.f), 90.f, 320.f);
		}
	}
}
