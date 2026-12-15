#include "Optics/DNIOpticsPreview.h"

#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Optics/DNIOpticStand.h"
#include "Optics/DNIOpticsSubsystem.h"

bool DNIOpticsPreview::FindLightAtColumn(const UDNIOpticsSubsystem* Optics, const FVector& Floor, float MinHeight, float MaxHeight, float Preferred,
	const AActor* Ignore, FDNILightAtColumn& Out)
{
	Out = FDNILightAtColumn();
	if (!Optics)
	{
		return false;
	}
	// Rays that pass within the aperture of the column at some height in range (plan distance first, it is cheap).
	struct FNear
	{
		FVector Start;
		FVector End;
		FVector Dir;
		float Power;
		float Arrived;
	};
	TArray<FNear, TInlineAllocator<512>> Near;
	const FVector2D Column(Floor.X, Floor.Y);
	for (const FDNIBeamSegment& Segment : Optics->GetLastSegments())
	{
		if (Ignore && Segment.Emitter.Get() == Ignore)
		{
			continue;
		}
		const float Arrived = Segment.Arrived.GetLuminance();
		if (Segment.Power.GetLuminance() < 1.e-4f)
		{
			continue;
		}
		const FVector2D A(Segment.Start.X, Segment.Start.Y);
		const FVector2D B(Segment.End.X, Segment.End.Y);
		const FVector2D AB = B - A;
		const double Len2 = AB.SizeSquared();
		const double T = Len2 > 1.e-6 ? FMath::Clamp(FVector2D::DotProduct(Column - A, AB) / Len2, 0.0, 1.0) : 0.0;
		if (FVector2D::DistSquared(A + AB * T, Column) > Aperture * Aperture)
		{
			continue;
		}
		Near.Add({ Segment.Start, Segment.End, (Segment.End - Segment.Start).GetSafeNormal(), Segment.Power.GetLuminance(), Arrived });
	}
	if (Near.IsEmpty())
	{
		return false;
	}
	// Power a head at height H would catch: rays passing within the aperture, after their loss so far.
	// OutCentre: power-weighted height where those rays cross the column.
	const auto Catch = [&Near, &Floor](double H, FVector& OutDir, double& OutCentre)
	{
		const FVector Head(Floor.X, Floor.Y, Floor.Z + H);
		float P = 0.f;
		double ZSum = 0.0;
		OutDir = FVector::ZeroVector;
		for (const FNear& Ray : Near)
		{
			const FVector Closest = FMath::ClosestPointOnSegment(Head, Ray.Start, Ray.End);
			if (FVector::DistSquared(Closest, Head) < Aperture * Aperture)
			{
				const double Len = FVector::Dist(Ray.Start, Ray.End);
				const float Along = Len > 1.0 ? static_cast<float>(FVector::Dist(Ray.Start, Closest) / Len) : 0.f;
				const float Here = FMath::Lerp(Ray.Power, Ray.Arrived, Along);
				P += Here;
				OutDir += Ray.Dir * Here;
				ZSum += (Closest.Z - Floor.Z) * Here;
			}
		}
		OutCentre = P > 0.f ? ZSum / P : H;
		return P;
	};
	// Scan every 5 cm for the strongest band (ties within 0.5% go to the height nearest Preferred) ...
	float BestPower = 0.f;
	double BestHeight = Preferred;
	double BestCentre = Preferred;
	FVector BestDir = FVector::ZeroVector;
	for (double H = MinHeight; H <= MaxHeight + 0.1; H += 5.0)
	{
		FVector Dir;
		double Centre;
		const float P = Catch(H, Dir, Centre);
		const bool bBetter = P > BestPower * 1.005f
			|| (P >= BestPower * 0.995f && P > 0.f && FMath::Abs(H - Preferred) < FMath::Abs(BestHeight - Preferred));
		if (bBetter)
		{
			BestPower = FMath::Max(P, BestPower);
			BestHeight = H;
			BestCentre = Centre;
			BestDir = Dir;
		}
	}
	if (BestPower <= 0.f)
	{
		return false;
	}
	// ... then centre the head on that band's light (twice: the set of rays caught can change as it moves).
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const double H = FMath::Clamp(BestCentre, static_cast<double>(MinHeight), static_cast<double>(MaxHeight));
		FVector Dir;
		double Centre;
		const float P = Catch(H, Dir, Centre);
		if (P < BestPower * 0.98f)
		{
			break;
		}
		BestPower = P;
		BestHeight = H;
		BestCentre = Centre;
		BestDir = Dir;
	}
	Out.Height = static_cast<float>(BestHeight);
	Out.Power = BestPower;
	Out.Direction = BestDir.GetSafeNormal();
	return true;
}

void DNIOpticsPreview::DrawGhost(UDNIOpticsSubsystem* Optics, AActor* Ghost)
{
	UWorld* World = Ghost ? Ghost->GetWorld() : nullptr;
	ULineBatchComponent* Lines = World ? World->GetLineBatcher(UWorld::ELineBatcherType::Foreground) : nullptr;
	if (!Optics || !Lines)
	{
		return;
	}
	// The head rises or drops to meet the light, as the placed optic will (ADNIOpticStand::FitHeightToLight).
	const ADNIOpticStand* Stand = Cast<ADNIOpticStand>(Ghost);
	const float Preferred = Stand ? Stand->PivotHeight : 145.f;
	const bool bFits = !Stand || Stand->FitsHeightToLight();
	FDNILightAtColumn Light;
	const bool bLit = DNIOpticsPreview::FindLightAtColumn(Optics, Ghost->GetActorLocation(),
		bFits ? ADNIOpticStand::MinPivot : Preferred, bFits ? ADNIOpticStand::MaxPivot : Preferred, Preferred, Ghost, Light);
	const FVector Head = Ghost->GetActorLocation() + FVector(0.0, 0.0, bLit ? Light.Height : Preferred);
	const FLinearColor Dim(1.f, 0.85f, 0.4f, 0.6f);
	if (!bLit || Light.Power < 0.01f)
	{
		// No light here: a small dark ring says so.
		Lines->DrawCircle(Head, FVector::ForwardVector, FVector::RightVector, FLinearColor(0.35f, 0.35f, 0.4f), 30.f, 20, SDPG_Foreground);
		return;
	}
	// The ring at the head: brighter the more of the beam it catches.
	{
		FVector U, V;
		Light.Direction.FindBestAxisVectors(U, V);
		const float Caught = FMath::Clamp(Light.Power, 0.f, 1.f);
		Lines->DrawCircle(Head, U, V, FLinearColor(1.f, 0.9f, 0.5f) * (0.3f + 0.7f * Caught), static_cast<float>(DNIOpticsPreview::Aperture), 24, SDPG_Foreground);
	}
	const FVector In = Light.Direction;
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
