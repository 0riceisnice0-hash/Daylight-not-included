#include "Home/DNIHomeCritters.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Player/DNIArt.h"

ADNIHomeCritters::ADNIHomeCritters()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Moths"));
	RootComponent = Mesh;
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(Mesh, DNIArt::Mesh(TEXT("SM_Home_Moth")));
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCullDistances(0, 4000);
}

void ADNIHomeCritters::SetCentres(const TArray<FVector>& InCentres)
{
	Centres = InCentres;
	Moths.Reset();
	Mesh->ClearInstances();
	FRandomStream R(4242);
	for (int32 c = 0; c < Centres.Num(); ++c)
	{
		for (int32 k = 0; k < 3; ++k)
		{
			FMoth M;
			M.Centre = c;
			M.Radius = static_cast<float>(R.FRandRange(18.f, 55.f));
			M.Speed = static_cast<float>(R.FRandRange(0.8f, 1.9f)) * (R.RandBool() ? 1.f : -1.f);
			M.Phase = static_cast<float>(R.FRandRange(0.f, 6.28f));
			M.Height = static_cast<float>(R.FRandRange(-30.f, 30.f));
			M.Bob = static_cast<float>(R.FRandRange(1.f, 3.f));
			M.Flap = static_cast<float>(R.FRandRange(30.f, 44.f));
			Moths.Add(M);
			Mesh->AddInstance(FTransform(Centres[c]), true);
		}
	}
}

void ADNIHomeCritters::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	if (Moths.Num() == 0)
	{
		return;
	}
	for (int32 i = 0; i < Moths.Num(); ++i)
	{
		const FMoth& M = Moths[i];
		const float A = Clock * M.Speed + M.Phase;
		// A loose circle with a wobble, so it reads as fluttering rather than orbiting.
		const float R = M.Radius * (1.f + 0.25f * FMath::Sin(Clock * 1.7f + M.Phase * 2.f));
		const FVector P = Centres[M.Centre] + FVector(R * FMath::Cos(A), R * FMath::Sin(A), M.Height * 0.4f + M.Bob * FMath::Sin(Clock * 3.1f + M.Phase) + 8.f * FMath::Sin(A * 0.5f));
		const float Heading = FMath::RadiansToDegrees(A) + (M.Speed > 0 ? 90.f : -90.f);
		const float Flap = 0.3f + 0.7f * FMath::Abs(FMath::Sin(Clock * M.Flap + M.Phase));
		Mesh->UpdateInstanceTransform(i, FTransform(FRotator(0.f, Heading, 0.f), P, FVector(1.f, Flap * 1.3f, 1.f)), true, i == Moths.Num() - 1, true);
	}
}
