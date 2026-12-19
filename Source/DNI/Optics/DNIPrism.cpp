#include "Optics/DNIPrism.h"

#include "Components/LineBatchComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Optics/DNIOpticsTuning.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIPrism"

ADNIPrism::ADNIPrism()
{
	PivotHeight = 145.f;
	Throughput = DNIOpticsTuning::PrismThroughput;

	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(FloorRoot);
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));
	Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crystal"));
	Crystal->SetupAttachment(Head);
	Sensor = CreateDefaultSubobject<USphereComponent>(TEXT("Sensor"));
	Sensor->SetupAttachment(Head);
	MakeSensor(Sensor);
	MakeVisible(Crystal);
	Crystal->SetCastShadow(false);
}

void ADNIPrism::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
	ApplyAim();
}

void ADNIPrism::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	ApplyAim();
}

void ADNIPrism::ApplyMeshes()
{
	if (!CanDress())
	{
		return;
	}
	const double PostHeight = FMath::Max(PivotHeight - Radius, 4.0);
	UStaticMesh* BaseArt = DNIArt::Mesh(TEXT("SM_Optic_Prism_Base"));
	DNIArt::SetMesh(Base, BaseArt ? BaseArt : DNIArt::Shape(TEXT("Cylinder")));
	Base->SetRelativeLocation(BaseArt ? FVector::ZeroVector : FVector(0.0, 0.0, PostHeight * 0.5));
	Base->SetRelativeScale3D(BaseArt ? FVector::OneVector : FVector(FootRadius, FootRadius, PostHeight) / 100.0);

	// Until the art comes: an octahedron-ish crystal from a cone pair is not to hand, so a turned cube reads as a gem.
	UStaticMesh* CrystalArt = DNIArt::Mesh(TEXT("SM_Optic_Prism_Crystal"));
	DNIArt::SetMesh(Crystal, CrystalArt ? CrystalArt : DNIArt::Shape(TEXT("Cube")));
	Crystal->SetRelativeRotation(CrystalArt ? FRotator::ZeroRotator : FRotator(35.264, 45.0, 0.0));
	Crystal->SetRelativeScale3D(CrystalArt ? FVector::OneVector : FVector(Radius * 1.15 / 100.0));
	if (UMaterialInterface* Glass = DNIArt::Material(TEXT("M_DNI_Glass"), TEXT("Light/")))
	{
		Crystal->SetMaterial(0, Glass);
	}
	Sensor->SetSphereRadius(Radius);
}

void ADNIPrism::ApplyAim()
{
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight - GetDrop()));
	// The crystal turns with the fan so the faces the beams leave from line up with them.
	Crystal->SetRelativeRotation(Crystal->GetStaticMesh() == DNIArt::Shape(TEXT("Cube"))
		? FRotator(35.264, 45.0 + FanYaw + GetSwing(), 0.0) : FRotator(0.0, FanYaw + GetSwing(), 0.0));
	RequestSolve();
}

void ADNIPrism::SetFan(double Yaw, double Pitch)
{
	const double NewYaw = FRotator::NormalizeAxis(Yaw);
	const double NewPitch = FMath::Clamp(Pitch, PitchLimits.X, PitchLimits.Y);
	bFanSet = true;
	if (FMath::IsNearlyEqual(NewYaw, FanYaw, 1.e-6) && FMath::IsNearlyEqual(NewPitch, FanPitch, 1.e-6))
	{
		return;
	}
	FanYaw = NewYaw;
	FanPitch = NewPitch;
	ApplyAim();
}

FVector ADNIPrism::GetHeadLocation(int32 InHead) const
{
	return Head->GetComponentLocation();
}

FVector ADNIPrism::GetBeamDirection(int32 InHead) const
{
	const FVector Local = FRotator(FanPitch, FanYaw + 90.0 * FMath::Clamp(InHead, 0, HeadCount - 1), 0.0).Vector();
	return GetActorTransform().TransformVectorNoScale(Local);
}

void ADNIPrism::AimBeam(int32 InHead, const FVector& Direction)
{
	const FRotator Local = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal()).Rotation();
	if (Local.ContainsNaN())
	{
		return;
	}
	SetFan(Local.Yaw - 90.0 * FMath::Clamp(InHead, 0, HeadCount - 1), Local.Pitch);
}

void ADNIPrism::AutoAim(const FVector& Incoming)
{
	// A plus sign square to the grid, dipping so the beams land about AutoAimReach away.
	const FVector Back = -FVector(Incoming.X, Incoming.Y, 0.0).GetSafeNormal();
	const double Yaw = Back.IsZero() ? 0.0 : FMath::GridSnap(Back.Rotation().Yaw, 90.0);
	const double Pitch = -FMath::RadiansToDegrees(FMath::Atan2(GetHeadLocation(0).Z - GetActorLocation().Z - 30.0, static_cast<double>(AutoAimReach)));
	SetFan(Yaw - GetActorRotation().Yaw, Pitch);
}

FText ADNIPrism::GetAimTitle() const
{
	return LOCTEXT("Title", "Prism - four beams");
}

void ADNIPrism::SaveAim(FArchive& Ar)
{
	int32 Version = 1;
	double Yaw = FanYaw, Pitch = FanPitch;
	Ar << Version << Yaw << Pitch;
	if (Ar.IsLoading() && !Ar.IsError() && FMath::IsFinite(Yaw) && FMath::IsFinite(Pitch))
	{
		SetFan(Yaw, Pitch);
	}
}

void ADNIPrism::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	if (Hit.GetComponent() != Sensor)
	{
		return;
	}
	const FVector Centre = Head->GetComponentLocation();
	const FVector FromCentre = FVector(Hit.ImpactPoint) - Centre;
	// Where the ray sits across its beam, carried into each output so all four keep the shape of what came in.
	const FVector Across = FromCentre - In.Direction * (FromCentre | In.Direction);
	const float Share = Throughput / HeadCount;
	for (int32 Index = 0; Index < HeadCount; ++Index)
	{
		const FVector Direction = GetBeamDirection(Index);
		FDNILightRay& Ray = Out.Add_GetRef(In);
		Ray.Direction = Direction;
		Ray.Origin = Centre + Direction * (Radius + 1.0) + FQuat::FindBetweenNormals(In.Direction, Direction).RotateVector(Across);
		Ray.Power = In.Power * Share;
		Ray.BundleRadius = FMath::Min(In.BundleRadius + In.Spread * static_cast<float>(Hit.Distance), Radius);
	}
}

void ADNIPrism::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	const FVector C = Head->GetComponentLocation();
	Lines->DrawCircle(C, FVector::ForwardVector, FVector::RightVector, FLinearColor(0.4f, 0.8f, 1.f), Radius, 24, SDPG_Foreground);
	for (int32 Index = 0; Index < HeadCount; ++Index)
	{
		Lines->DrawLine(C, C + GetBeamDirection(Index) * 150.0, Index == 0 ? FLinearColor(1.f, 0.9f, 0.3f) : FLinearColor(1.f, 0.6f, 0.1f), SDPG_Foreground, 1.f, 0.f);
	}
}

#undef LOCTEXT_NAMESPACE
