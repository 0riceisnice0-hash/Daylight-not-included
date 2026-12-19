#include "Optics/DNILens.h"

#include "Components/LineBatchComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIOpticsTuning.h"
#include "Player/DNIArt.h"

ADNILens::ADNILens()
{
	PivotHeight = 145.f;
	Throughput = DNIOpticsTuning::LensThroughput;
	Squeeze = DNIOpticsTuning::LensSqueeze;

	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(FloorRoot);
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));
	Glass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(Head);
	Sensor = CreateDefaultSubobject<USphereComponent>(TEXT("Sensor"));
	Sensor->SetupAttachment(Head);
	MakeSensor(Sensor);
	MakeVisible(Glass);
	Glass->SetCastShadow(false);
}

void ADNILens::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
	ApplyAim();
}

void ADNILens::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	Facing = GetActorForwardVector();
	ApplyAim();
	SetActorTickEnabled(true);
}

void ADNILens::ApplyMeshes()
{
	if (!CanDress())
	{
		return;
	}
	const double PostHeight = FMath::Max(PivotHeight - Radius, 4.0);
	UStaticMesh* BaseArt = DNIArt::Mesh(TEXT("SM_Optic_Lens_Base"));
	DNIArt::SetMesh(Base, BaseArt ? BaseArt : DNIArt::Shape(TEXT("Cylinder")));
	Base->SetRelativeLocation(BaseArt ? FVector::ZeroVector : FVector(0.0, 0.0, PostHeight * 0.5));
	Base->SetRelativeScale3D(BaseArt ? FVector::OneVector : FVector(FootRadius, FootRadius, PostHeight) / 100.0);
	UStaticMesh* GlassArt = DNIArt::Mesh(TEXT("SM_Optic_Lens_Glass"));
	DNIArt::SetMesh(Glass, GlassArt ? GlassArt : DNIArt::Shape(TEXT("Sphere")));
	// Stand-in: a flattened sphere reads as a lens.
	Glass->SetRelativeScale3D(GlassArt ? FVector::OneVector : FVector(0.22, Radius * 2.0 / 100.0, Radius * 2.0 / 100.0));
	if (UMaterialInterface* Material = DNIArt::Material(TEXT("M_DNI_Glass"), TEXT("Light/")))
	{
		Glass->SetMaterial(0, Material);
	}
	Sensor->SetSphereRadius(Radius);
}

void ADNILens::ApplyAim()
{
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight - GetDrop()));
	Head->SetWorldRotation(Facing.Rotation());
	RequestSolve();
}

void ADNILens::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	float Power = 0.f;
	const FVector In = GetIncomingDirection(&Power);
	if (Power > 0.001f && (In | Facing) < 0.99999)
	{
		// Looks only: the optics do not depend on the turn.
		Facing = FMath::VInterpNormalRotationTo(Facing, In, DeltaSeconds, 90.f);
		Head->SetWorldRotation(Facing.Rotation());
	}
	SetActorTickEnabled(true);
}

FVector ADNILens::GetHeadLocation(int32 InHead) const
{
	return Head->GetComponentLocation();
}

void ADNILens::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	if (Hit.GetComponent() != Sensor)
	{
		return;
	}
	const FVector Centre = Head->GetComponentLocation();
	const FVector FromCentre = FVector(Hit.ImpactPoint) - Centre;
	const double Along = FromCentre | In.Direction;
	const FVector Across = FromCentre - In.Direction * Along;
	FDNILightRay& Ray = Out.Add_GetRef(In);
	// Same direction, pulled in towards the beam's axis through the lens centre.
	Ray.Origin = Centre + In.Direction * (Radius + 1.0) + Across * Squeeze;
	Ray.Power = In.Power * Throughput;
	Ray.BundleRadius = (In.BundleRadius + In.Spread * static_cast<float>(Hit.Distance)) * Squeeze;
	Ray.Spread = In.Spread * Squeeze;
}

void ADNILens::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	const FVector C = Head->GetComponentLocation();
	FVector Y, Z;
	Facing.FindBestAxisVectors(Y, Z);
	Lines->DrawCircle(C, Y, Z, FLinearColor(0.4f, 0.8f, 1.f), Radius, 24, SDPG_Foreground);
	Lines->DrawCircle(C + Facing * (Radius + 1.0), Y, Z, FLinearColor(1.f, 0.9f, 0.3f), Radius * Squeeze, 24, SDPG_Foreground);
}
