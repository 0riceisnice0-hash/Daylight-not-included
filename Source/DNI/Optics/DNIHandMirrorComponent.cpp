#include "Optics/DNIHandMirrorComponent.h"

#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsSubsystem.h"

UDNIHandMirrorComponent::UDNIHandMirrorComponent()
{
	InitBoxExtent(FVector(1.0, GlassHalfSize.X, GlassHalfSize.Y));
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(DNI_LightBeam, ECR_Block);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UDNIHandMirrorComponent::SetRaised(bool bRaised)
{
	if (bRaised == bIsRaised)
	{
		return;
	}
	bIsRaised = bRaised;
	ReceivedPower = 0.f;
	SetCollisionEnabled(bRaised ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->SetAiming(GetOwner(), bRaised);
		Optics->RequestSolve();
	}
}

void UDNIHandMirrorComponent::Hold(const FVector& Location, const FVector& Target, const FVector& Up)
{
	UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld());
	if (!bIsRaised || !Optics)
	{
		return;
	}
	FVector In;
	if (!Optics->GetIncoming(GetOwner(), this, In, ReceivedPower))
	{
		In = Optics->GetSunDirection();
	}
	const float Dt = GetWorld()->GetDeltaSeconds();
	Incoming = Incoming.IsZero() ? In : FMath::Lerp(Incoming, In, 1.0 - FMath::Exp(-Dt / 0.06)).GetSafeNormal(UE_SMALL_NUMBER, In);

	const FVector Out = (Target - Location).GetSafeNormal();
	FVector Facing = (Out - Incoming).GetSafeNormal();
	if (Out.IsZero() || Facing.IsZero())
	{
		Facing = GetForwardVector();
	}
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(Facing, Up).ToQuat();
	const bool bMoved = !Location.Equals(GetComponentLocation(), 0.02) || Rotation.AngularDistance(GetComponentQuat()) > 2.e-5;
	if (bMoved)
	{
		SetWorldLocationAndRotation(Location, Rotation);
		Optics->RequestSolve();
	}
}

void UDNIHandMirrorComponent::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	const FVector Facing = GetForwardVector();
	const FVector Local = GetComponentTransform().InverseTransformPosition(FVector(Hit.ImpactPoint));
	const double Oval = FMath::Square(Local.Y / GlassHalfSize.X) + FMath::Square(Local.Z / GlassHalfSize.Y);
	if (Oval > 1.0 || FVector::DotProduct(In.Direction, Facing) >= -UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	// Gently convex: the surface normal leans out with the distance from the centre, so the reflected rays fan apart by
	// 2 * offset / radius. The centre ray is untouched, so the middle of the patch stays on the crosshair.
	FVector Normal = Facing;
	if (ConvexRadius > 1.f)
	{
		Normal = (Facing + (GetRightVector() * Local.Y + GetUpVector() * Local.Z) / static_cast<double>(ConvexRadius)).GetSafeNormal(UE_SMALL_NUMBER, Facing);
	}
	FDNILightRay& Ray = Out.Add_GetRef(In);
	Ray.Origin = FVector(Hit.ImpactPoint) + Facing * 0.1;
	Ray.Direction = DNIOptics::Reflect(In.Direction, Normal);
	if (FVector::DotProduct(Ray.Direction, Facing) <= 0.0)
	{
		Ray.Direction = DNIOptics::Reflect(In.Direction, Facing);
	}
	Ray.Power = In.Power * Reflectivity;
	Ray.BundleRadius = FMath::Min(In.BundleRadius + In.Spread * static_cast<float>(Hit.Distance), static_cast<float>(GlassHalfSize.Y));
	if (ConvexRadius > 1.f)
	{
		// Each sample's own footprint widens at the same rate as its neighbours drift apart.
		Ray.Spread = In.Spread + 2.f * Ray.BundleRadius / ConvexRadius;
	}
}
