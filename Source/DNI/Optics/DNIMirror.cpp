#include "Optics/DNIMirror.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"

ADNIMirror::ADNIMirror()
{
	YawPivot = CreateDefaultSubobject<USceneComponent>(TEXT("YawPivot"));
	YawPivot->SetupAttachment(FloorRoot);
	YawPivot->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));
	Yoke = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Yoke"));
	Yoke->SetupAttachment(YawPivot);
	PitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PitchPivot"));
	PitchPivot->SetupAttachment(YawPivot);
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(PitchPivot);

	Glass = CreateDefaultSubobject<UBoxComponent>(TEXT("Glass"));
	Glass->SetupAttachment(PitchPivot);
	Glass->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Glass->SetCollisionObjectType(ECC_WorldDynamic);
	Glass->SetCollisionResponseToAllChannels(ECR_Ignore);
	Glass->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Block);
	// Also what the player looks at: a moving triangle mesh is a worse target than a plain box.
	Glass->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Glass->SetGenerateOverlapEvents(false);
	Glass->SetCanEverAffectNavigation(false);

	for (UStaticMeshComponent* Mesh : { Yoke.Get(), Panel.Get() })
	{
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		// Only the glass and the foot answer light, and a swinging head must not trap the person turning it.
		Mesh->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
}

void ADNIMirror::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
	ApplyAim();
}

void ADNIMirror::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	// Until someone aims it, light leaves the way the actor faces, dipping a little towards bed height.
	AimBeam(0, GetActorForwardVector() - FVector(0.0, 0.0, 0.1));
	RequestSolve();
}

void ADNIMirror::ApplyMeshes()
{
	const auto Fit = [](UStaticMeshComponent* Component, const TCHAR* Art, const TCHAR* Shape, const FVector& Location, const FVector& SizeCm)
	{
		UStaticMesh* Mesh = DNIArt::Mesh(Art);
		Component->SetStaticMesh(Mesh ? Mesh : DNIArt::Shape(Shape));
		Component->SetRelativeLocation(Mesh ? FVector::ZeroVector : Location);
		Component->SetRelativeScale3D(Mesh ? FVector::OneVector : SizeCm / 100.0);
	};
	const double HalfWidth = GlassHalfSize.X + FrameWidth;
	const double HalfHeight = GlassHalfSize.Y + FrameWidth;
	const double PostHeight = PivotHeight - HalfHeight - 12.0;
	Fit(Base, TEXT("SM_Mount_Base"), TEXT("Cylinder"), FVector(0.0, 0.0, PostHeight * 0.5), FVector(FootRadius, FootRadius, PostHeight));
	Fit(Yoke, TEXT("SM_Mount_Yoke"), TEXT("Cube"), FVector(0.0, 0.0, -HalfHeight - 8.0), FVector(14.0, HalfWidth * 2.0 + 14.0, 8.0));
	Fit(Panel, TEXT("SM_Mount_Panel"), TEXT("Cube"), FVector(GlassOffset - 2.5, 0.0, 0.0), FVector(5.0, HalfWidth * 2.0, HalfHeight * 2.0));

	// Front face 1 mm ahead of the visible glass.
	Glass->SetBoxExtent(FVector(2.0, HalfWidth, HalfHeight));
	Glass->SetRelativeLocation(FVector(GlassOffset - 1.9, 0.0, 0.0));

	if (UMaterialInterface* Material = DNIArt::Material(TEXT("M_DNI_Mirror"), TEXT("Light/")))
	{
		const int32 Slot = Panel->GetMaterialIndex(TEXT("M_Glass_Mirror"));
		Panel->SetMaterial(FMath::Max(Slot, 0), Material);
	}
}

void ADNIMirror::ApplyAim()
{
	YawPivot->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight - GetDrop()));
	YawPivot->SetRelativeRotation(FRotator(0.0, Aim.X, 0.0));
	PitchPivot->SetRelativeRotation(FRotator(Aim.Y + GetSwing(), 0.0, 0.0));
	RequestSolve();
}

void ADNIMirror::AddAim(float YawDeg, float PitchDeg)
{
	SetAim(static_cast<float>(Aim.X) + YawDeg, static_cast<float>(Aim.Y) + PitchDeg);
}

void ADNIMirror::SetAim(float YawDeg, float PitchDeg)
{
	const FVector2D Wanted(FRotator::NormalizeAxis(static_cast<double>(YawDeg)), FMath::Clamp<double>(PitchDeg, MinAim.Y, MaxAim.Y));
	if (Wanted.ContainsNaN() || Wanted.Equals(Aim, 1.e-5))
	{
		return;
	}
	Aim = Wanted;
	ApplyAim();
	OnAimChanged.Broadcast(Aim);
}

FVector ADNIMirror::GetPivotLocation() const
{
	return PitchPivot->GetComponentLocation();
}

FVector ADNIMirror::GetFacing() const
{
	return PitchPivot->GetForwardVector();
}

FVector ADNIMirror::GetIncomingDirection() const
{
	const UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld());
	FVector In = FVector::DownVector;
	float Power = 0.f;
	if (Optics && !Optics->GetIncoming(this, Glass, In, Power))
	{
		In = Optics->GetSunDirection();
	}
	return In;
}

FVector ADNIMirror::GetBeamDirection(int32 Head) const
{
	return DNIOptics::Reflect(GetIncomingDirection(), GetFacing());
}

void ADNIMirror::AimBeam(int32 Head, const FVector& Direction)
{
	const FVector Out = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal());
	const FVector In = GetActorTransform().InverseTransformVectorNoScale(GetIncomingDirection());
	// Straight on through is the one way a mirror cannot send light.
	if (Out.IsZero() || FVector::DotProduct(Out, In) > 0.98)
	{
		return;
	}
	const FVector2D Wanted = DNIOptics::AimForReflection(In, Out);
	SetAim(static_cast<float>(Wanted.X), static_cast<float>(Wanted.Y));
}

void ADNIMirror::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	FVector2D Saved = Aim;
	Ar << Version << Saved;
	if (Ar.IsLoading() && !Ar.IsError() && !Saved.ContainsNaN())
	{
		SetAim(static_cast<float>(Saved.X), static_cast<float>(Saved.Y));
	}
}

void ADNIMirror::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	const FVector Facing = GetFacing();
	const FVector Local = PitchPivot->GetComponentTransform().InverseTransformPosition(FVector(Hit.ImpactPoint));

	const bool bOnGlass = Hit.GetComponent() == Glass
		&& FVector::DotProduct(Hit.ImpactNormal, Facing) > 0.9
		&& FVector::DotProduct(In.Direction, Facing) < -UE_KINDA_SMALL_NUMBER
		&& FMath::Abs(Local.Y) <= GlassHalfSize.X
		&& FMath::Abs(Local.Z) <= GlassHalfSize.Y;
	if (!bOnGlass)
	{
		return;
	}

	FDNILightRay& Ray = Out.Add_GetRef(In);
	Ray.Origin = FVector(Hit.ImpactPoint) + Facing * 0.1;
	Ray.Direction = DNIOptics::Reflect(In.Direction, Facing);
	Ray.Power = In.Power * Reflectivity;
	Ray.BundleRadius = In.BundleRadius + In.Spread * Hit.Distance;
}
