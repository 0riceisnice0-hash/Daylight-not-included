#include "Optics/DNISunSource.h"

#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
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
	FindHousing();
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->RegisterSource(this);
	}
}

const TArray<TWeakObjectPtr<UPrimitiveComponent>>& ADNISunSource::GetHousing() const
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (HousingTime < 0.0 || Now - HousingTime > 2.0 || Now < HousingTime)
	{
		FindHousing();
	}
	return Housing;
}

bool ADNISunSource::AdoptHousing(UPrimitiveComponent* Part, double HitDistance) const
{
	if (!Part || HitDistance > BeamRadius + 100.0 || Part->Bounds.BoxExtent.Size() >= 1200.0 || Housing.Contains(Part))
	{
		return false;
	}
	Housing.Add(Part);
	UE_LOG(LogDNI, Display, TEXT("DNISunSource %s: rays pass through %s.%s (hit %.0f cm from the source)"), *GetName(), *GetNameSafe(Part->GetOwner()), *Part->GetName(), HitDistance);
	return true;
}

void ADNISunSource::FindHousing() const
{
	// The light leaves from the Perfect Mirror's face, so the mirror itself (any small part around the source) must not stop it.
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	HousingTime = World->GetTimeSeconds();
	const int32 Before = Housing.Num();
	Housing.RemoveAll([](const TWeakObjectPtr<UPrimitiveComponent>& Part) { return !Part.IsValid(); });
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNISunHousing), false, this);
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(BeamRadius + 60.f), Params);
	FString Names;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		if (!Component || Housing.Contains(Component))
		{
			continue;
		}
		// Only parts up to the Perfect Mirror panel (800 x 560): never the rock, the ground or a plateau mesh the source stands in.
		if (Component->Bounds.BoxExtent.Size() < 1200.0)
		{
			Housing.Add(Component);
			Names += FString::Printf(TEXT(" %s.%s"), *GetNameSafe(Component->GetOwner()), *Component->GetName());
		}
	}
	if (Housing.Num() != Before)
	{
		UE_LOG(LogDNI, Display, TEXT("DNISunSource %s: rays pass through%s"), *GetName(), Names.IsEmpty() ? TEXT(" nothing") : *Names);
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
