#include "Optics/DNISunSource.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsSubsystem.h"

ADNISunSource::ADNISunSource()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

FVector ADNISunSource::GetLightDirection() const
{
	const FVector Direction = bUseAimPoint ? (AimPoint - GetActorLocation()).GetSafeNormal() : GetActorForwardVector();
	return Direction.IsZero() ? DNIOpticsLayout::SourceDirection() : Direction;
}

void ADNISunSource::EmitRays(TArray<FDNILightRay>& Out) const
{
	if (!bEnabled)
	{
		return;
	}
	const int32 Count = FMath::Clamp(RayCount, 16, 1024);
	const FVector Direction = GetLightDirection();
	FVector Right, Up;
	Direction.FindBestAxisVectors(Right, Up);

	Out.Reserve(Out.Num() + Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Equal rays packed closer towards the middle, so total power never depends on the profile.
		const FVector2D Even = DNIOptics::SunflowerPoint(Index, Count);
		const FVector2D Disc = Even * (BeamRadius * FMath::Pow(Even.Size(), 2.0 / FMath::Clamp(CoreExponent, 1.f, 2.f) - 1.0));
		FDNILightRay& Ray = Out.AddDefaulted_GetRef();
		Ray.Origin = GetActorLocation() + Right * Disc.X + Up * Disc.Y;
		Ray.Direction = Direction;
		Ray.Power = Power / static_cast<float>(Count);
		Ray.BundleRadius = BeamRadius;
		Ray.Emitter = const_cast<ADNISunSource*>(this);
	}
}

float ADNISunSource::GetFreeLength() const
{
	if (FreeLength >= 0.f)
	{
		return FreeLength;
	}
	return FMath::Max(0.f, static_cast<float>((DNIHollow::SlopePortal - GetActorLocation()) | GetLightDirection()));
}

void ADNISunSource::SetEnabled(bool bInEnabled)
{
	bEnabled = bInEnabled;
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->RequestSolve();
	}
}

void ADNISunSource::BeginPlay()
{
	Super::BeginPlay();
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->RegisterSource(this);
	}
}

void ADNISunSource::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->UnregisterSource(this);
	}
	Super::EndPlay(Reason);
}
