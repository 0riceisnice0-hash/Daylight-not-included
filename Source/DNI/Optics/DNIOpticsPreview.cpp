#include "Optics/DNIOpticsPreview.h"

#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Optics/DNIOpticsSubsystem.h"

void DNIOpticsPreview::DrawGhost(UDNIOpticsSubsystem* Optics, AActor* Ghost)
{
	UWorld* World = Ghost ? Ghost->GetWorld() : nullptr;
	ULineBatchComponent* Lines = World ? World->GetLineBatcher(UWorld::ELineBatcherType::Foreground) : nullptr;
	if (!Optics || !Lines)
	{
		return;
	}
	// Head height of a two-level optic.
	const FVector Head = Ghost->GetActorLocation() + FVector(0.0, 0.0, 145.0);

	// Light crossing the head in the last solve: power-weighted direction of the rays passing within the glass.
	FVector Sum = FVector::ZeroVector;
	float Power = 0.f;
	for (const FDNIBeamSegment& Segment : Optics->GetLastSegments())
	{
		const FVector Closest = FMath::ClosestPointOnSegment(Head, Segment.Start, Segment.End);
		if (FVector::DistSquared(Closest, Head) < 46.0 * 46.0)
		{
			const float P = Segment.Power.GetLuminance();
			Sum += (Segment.End - Segment.Start).GetSafeNormal() * P;
			Power += P;
		}
	}
	const FLinearColor Dim(1.f, 0.85f, 0.4f, 0.6f);
	if (Power < 0.01f)
	{
		// No light here: a small dark ring says so.
		Lines->DrawCircle(Head, FVector::ForwardVector, FVector::RightVector, FLinearColor(0.35f, 0.35f, 0.4f), 30.f, 20, SDPG_Foreground);
		return;
	}
	const FVector In = Sum.GetSafeNormal();
	// The same rule the placed optic uses to aim itself: back towards the farm, landing about 7 m away.
	FVector Back = -FVector(In.X, In.Y, 0.0).GetSafeNormal();
	if (Back.IsZero())
	{
		Back = -Ghost->GetActorForwardVector();
	}
	const FVector Target(Head.X + Back.X * 700.0, Head.Y + Back.Y * 700.0, Ghost->GetActorLocation().Z + 30.0);
	const FVector Out = (Target - Head).GetSafeNormal();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIGhostPreview), true, Ghost);
	FHitResult Hit;
	const FVector Far = Head + Out * 6000.0;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Head, Far, DNI_LightBeam, Params);
	const FVector End = bHit ? FVector(Hit.ImpactPoint) : Far;
	Lines->DrawLine(Head, End, Dim, SDPG_Foreground, 2.f, 0.f);
	if (bHit)
	{
		FVector U, V;
		FVector(Hit.ImpactNormal).FindBestAxisVectors(U, V);
		Lines->DrawCircle(End + Hit.ImpactNormal * 1.0, U, V, Dim, 45.f, 28, SDPG_Foreground);
	}
}
