#include "Optics/DNISplitter.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNISplitter"

namespace DNISplitterShape
{
	const FVector HeadOffset[ADNISplitter::HeadCount] = { FVector(0.0, -64.0, 30.0), FVector(0.0, 64.0, 30.0) };
	constexpr double MuzzleForward = 16.0;
}

ADNISplitter::ADNISplitter()
{
	Neck = CreateDefaultSubobject<USceneComponent>(TEXT("Neck"));
	Neck->SetupAttachment(FloorRoot);
	Neck->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));

	const auto MakeMesh = [this](const FName Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Neck);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Mesh;
	};
	const auto MakeTarget = [this](const FName Name, float Radius)
	{
		USphereComponent* Sphere = CreateDefaultSubobject<USphereComponent>(Name);
		Sphere->SetupAttachment(Neck);
		Sphere->InitSphereRadius(Radius);
		Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Sphere->SetCollisionObjectType(ECC_WorldDynamic);
		Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
		Sphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Sphere->SetGenerateOverlapEvents(false);
		Sphere->SetCanEverAffectNavigation(false);
		return Sphere;
	};

	Body = MakeMesh(TEXT("Body"));
	Globe = MakeTarget(TEXT("Globe"), GlobeRadius);
	Globe->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Block);
	for (int32 i = 0; i < HeadCount; ++i)
	{
		HeadMeshes.Add(MakeMesh(*FString::Printf(TEXT("Head%d"), i)));
		HeadMeshes[i]->SetRelativeLocation(DNISplitterShape::HeadOffset[i]);
		HeadTargets.Add(MakeTarget(*FString::Printf(TEXT("HeadTarget%d"), i), 25.f));
		HeadTargets[i]->SetRelativeLocation(DNISplitterShape::HeadOffset[i]);
	}
}

void ADNISplitter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
	ApplyAim();
}

void ADNISplitter::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	ApplyAim();
}

void ADNISplitter::ApplyMeshes()
{
	const auto Fit = [](UStaticMeshComponent* Component, const TCHAR* Art, const TCHAR* Shape, const FVector& Location, const FVector& SizeCm)
	{
		UStaticMesh* Mesh = DNIArt::Mesh(Art);
		Component->SetStaticMesh(Mesh ? Mesh : DNIArt::Shape(Shape));
		if (!Mesh)
		{
			Component->SetRelativeLocation(Location);
		}
		Component->SetRelativeScale3D(Mesh ? FVector::OneVector : SizeCm / 100.0);
	};
	const double PostHeight = PivotHeight - GlobeRadius;
	Fit(Base, TEXT("SM_Splitter_Base"), TEXT("Cylinder"), FVector(0.0, 0.0, PostHeight * 0.5), FVector(FootRadius, FootRadius, PostHeight));
	Fit(Body, TEXT("SM_Splitter_Body"), TEXT("Sphere"), FVector::ZeroVector, FVector(GlobeRadius * 2.0));
	for (int32 i = 0; i < HeadCount; ++i)
	{
		Fit(HeadMeshes[i], TEXT("SM_Splitter_Head"), TEXT("Cube"), DNISplitterShape::HeadOffset[i], FVector(34.0, 26.0, 26.0));
	}
	Globe->SetSphereRadius(GlobeRadius);
}

void ADNISplitter::ApplyAim()
{
	Neck->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight - GetDrop()));
	for (int32 i = 0; i < HeadCount; ++i)
	{
		HeadMeshes[i]->SetRelativeRotation(FRotator(Aims[i].Y + GetSwing(), Aims[i].X, 0.0));
	}
	RequestSolve();
}

int32 ADNISplitter::HeadFromPart(const UPrimitiveComponent* Part) const
{
	return Part && Part == HeadTargets[1].Get() ? 1 : 0;
}

FText ADNISplitter::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	// Left and right as the person looking sees them, whichever side they stand on.
	const int32 Head = HeadFromPart(Part);
	const FVector ToHead = GetHeadLocation(Head) - GetActorLocation();
	const bool bRight = !Player || FVector::DotProduct(ToHead, Player->GetActorRightVector()) > 0.0;
	return bRight ? LOCTEXT("AimRight", "Aim the right beam") : LOCTEXT("AimLeft", "Aim the left beam");
}

FVector ADNISplitter::GetHeadLocation(int32 Head) const
{
	return HeadMeshes[FMath::Clamp(Head, 0, HeadCount - 1)]->GetComponentLocation();
}

FVector ADNISplitter::GetBeamDirection(int32 Head) const
{
	return HeadMeshes[FMath::Clamp(Head, 0, HeadCount - 1)]->GetForwardVector();
}

void ADNISplitter::AimBeam(int32 Head, const FVector& Direction)
{
	const FRotator Local = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal()).Rotation();
	const FVector2D Wanted(FRotator::NormalizeAxis(Local.Yaw), FMath::Clamp(Local.Pitch, PitchLimits.X, PitchLimits.Y));
	FVector2D& Aim = Aims[FMath::Clamp(Head, 0, HeadCount - 1)];
	if (!Wanted.ContainsNaN() && !Wanted.Equals(Aim, 1.e-5))
	{
		Aim = Wanted;
		ApplyAim();
	}
}

void ADNISplitter::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	for (FVector2D& Aim : Aims)
	{
		FVector2D Saved = Aim;
		Ar << Saved;
		if (Ar.IsLoading() && !Ar.IsError() && !Saved.ContainsNaN())
		{
			Aim = Saved;
		}
	}
	if (Ar.IsLoading())
	{
		ApplyAim();
	}
}

void ADNISplitter::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	if (Hit.GetComponent() != Globe)
	{
		return;
	}
	// Where the ray sits in its beam, carried over to each outgoing beam so both keep the shape of what came in.
	const FVector FromCentre = FVector(Hit.ImpactPoint) - Globe->GetComponentLocation();
	const FVector Offset = (FromCentre - In.Direction * FVector::DotProduct(FromCentre, In.Direction)) * Narrowing;
	for (int32 i = 0; i < HeadCount; ++i)
	{
		const FVector Direction = GetBeamDirection(i);
		FDNILightRay& Ray = Out.Add_GetRef(In);
		Ray.Origin = GetHeadLocation(i) + Direction * DNISplitterShape::MuzzleForward + FQuat::FindBetweenNormals(In.Direction, Direction).RotateVector(Offset);
		Ray.Direction = Direction;
		Ray.Power = In.Power * (Throughput / HeadCount);
		Ray.BundleRadius = FMath::Min(In.BundleRadius + In.Spread * Hit.Distance, GlobeRadius) * Narrowing;
	}
}

#undef LOCTEXT_NAMESPACE
