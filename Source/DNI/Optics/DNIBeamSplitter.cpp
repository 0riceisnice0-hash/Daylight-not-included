#include "Optics/DNIBeamSplitter.h"

#include "Components/BoxComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "GameFramework/Pawn.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsTuning.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIBeamSplitter"

ADNIBeamSplitter::ADNIBeamSplitter()
{
	PivotHeight = 145.f;
	Throughput = DNIOpticsTuning::SplitterThroughput;

	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(FloorRoot);
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight));
	CubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CubeMesh"));
	CubeMesh->SetupAttachment(Head);
	PaneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PaneMesh"));
	PaneMesh->SetupAttachment(Head);
	Cube = CreateDefaultSubobject<UBoxComponent>(TEXT("Cube"));
	Cube->SetupAttachment(Head);
	MakeSensor(Cube);
	MakeVisible(CubeMesh);
	MakeVisible(PaneMesh);
	CubeMesh->SetCastShadow(false);
}

void ADNIBeamSplitter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
	ApplyAim();
}

void ADNIBeamSplitter::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	if (!bFrameSet)
	{
		// Light expected from behind, turned to the left.
		SetFrame(GetActorForwardVector(), -GetActorRightVector());
	}
	ApplyAim();
}

void ADNIBeamSplitter::ApplyMeshes()
{
	if (!CanDress())
	{
		return;
	}
	const double PostHeight = FMath::Max(PivotHeight - CubeHalf, 4.0);
	const auto Fit = [](UStaticMeshComponent* Component, const TCHAR* Art, const TCHAR* Shape, const FVector& Location, const FVector& SizeCm, const FRotator& Turn)
	{
		UStaticMesh* Mesh = DNIArt::Mesh(Art);
		DNIArt::SetMesh(Component, Mesh ? Mesh : DNIArt::Shape(Shape));
		Component->SetRelativeLocation(Mesh ? FVector::ZeroVector : Location);
		Component->SetRelativeRotation(Mesh ? FRotator::ZeroRotator : Turn);
		Component->SetRelativeScale3D(Mesh ? FVector::OneVector : SizeCm / 100.0);
	};
	Fit(Base, TEXT("SM_Optic_Splitter_Base"), TEXT("Cylinder"), FVector(0.0, 0.0, PostHeight * 0.5), FVector(FootRadius, FootRadius, PostHeight), FRotator::ZeroRotator);
	Fit(CubeMesh, TEXT("SM_Optic_Splitter_Cube"), TEXT("Cube"), FVector::ZeroVector, FVector(CubeHalf * 2.0), FRotator::ZeroRotator);
	// The pane: across the diagonal from the back-left edge to the front-right edge, i.e. its normal halfway between -X and +Y.
	Fit(PaneMesh, TEXT("SM_Optic_Splitter_Pane"), TEXT("Cube"), FVector::ZeroVector, FVector(1.0, CubeHalf * 2.0 * UE_SQRT_2, CubeHalf * 2.0), FRotator(0.0, -45.0, 0.0));
	Cube->SetBoxExtent(FVector(CubeHalf));
	if (UMaterialInterface* Glass = DNIArt::Material(TEXT("M_DNI_Glass"), TEXT("Light/")))
	{
		CubeMesh->SetMaterial(0, Glass);
	}
	if (UMaterialInterface* Mirror = DNIArt::Material(TEXT("M_DNI_Mirror"), TEXT("Light/")))
	{
		PaneMesh->SetMaterial(0, Mirror);
	}
}

void ADNIBeamSplitter::ApplyAim()
{
	Head->SetRelativeLocation(FVector(0.0, 0.0, PivotHeight - GetDrop()));
	Head->SetRelativeRotation(Frame * FQuat(FVector::UpVector, FMath::DegreesToRadians(GetSwing() * 0.3f)));
	RequestSolve();
}

void ADNIBeamSplitter::SetFrame(const FVector& In, const FVector& Turn)
{
	const FTransform& Actor = GetActorTransform();
	const FVector X = Actor.InverseTransformVectorNoScale(In.GetSafeNormal());
	FVector Y = Actor.InverseTransformVectorNoScale(Turn);
	Y = (Y - X * (Y | X)).GetSafeNormal();
	if (X.IsZero() || Y.IsZero())
	{
		return;
	}
	const FQuat Wanted = FRotationMatrix::MakeFromXY(X, Y).ToQuat();
	bFrameSet = true;
	if (Wanted.Equals(Frame, 1.e-7))
	{
		return;
	}
	Frame = Wanted;
	ApplyAim();
}

FVector ADNIBeamSplitter::GetPaneNormal() const
{
	// Light along X leaves along Y: the mirror law needs the normal along (Y - X).
	const FQuat World = Head->GetComponentQuat();
	return (World.GetAxisY() - World.GetAxisX()).GetSafeNormal();
}

FVector ADNIBeamSplitter::GetHeadLocation(int32 InHead) const
{
	return Head->GetComponentLocation();
}

FVector ADNIBeamSplitter::GetBeamDirection(int32 InHead) const
{
	const FVector In = GetIncomingDirection();
	return InHead == PassHead ? In : DNIOptics::Reflect(In, GetPaneNormal());
}

void ADNIBeamSplitter::AimBeam(int32 InHead, const FVector& Direction)
{
	if (InHead != TurnHead)
	{
		return;
	}
	const FVector In = GetIncomingDirection();
	const FVector Turn = Direction.GetSafeNormal() - In * (Direction.GetSafeNormal() | In);
	// Aiming along the beam itself says nothing about which way to turn.
	if (Turn.SizeSquared() < 0.01)
	{
		return;
	}
	SetFrame(In, Turn);
}

void ADNIBeamSplitter::AutoAim(const FVector& Incoming)
{
	// The turned half goes left, level-ish: the straight half carries on to whatever was already lit.
	FVector Left = FVector::CrossProduct(Incoming, FVector::UpVector).GetSafeNormal();
	if (Left.IsZero())
	{
		Left = -GetActorRightVector();
	}
	SetFrame(Incoming, Left);
}

FText ADNIBeamSplitter::GetAimTitle() const
{
	return LOCTEXT("Title", "Beam Splitter - the turned half");
}

FText ADNIBeamSplitter::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return LOCTEXT("Aim", "Aim the turned beam");
}

void ADNIBeamSplitter::SaveAim(FArchive& Ar)
{
	int32 Version = 1;
	FQuat Saved = Frame;
	Ar << Version << Saved;
	if (Ar.IsLoading() && !Ar.IsError() && !Saved.ContainsNaN() && Saved.IsNormalized())
	{
		Frame = Saved;
		bFrameSet = true;
		ApplyAim();
	}
}

void ADNIBeamSplitter::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	if (Hit.GetComponent() != Cube)
	{
		return;
	}
	const float Half = Throughput * 0.5f;
	const FVector Entry = FVector(Hit.ImpactPoint);
	const float Radius = In.BundleRadius + In.Spread * static_cast<float>(Hit.Distance);

	// Head 0: straight through, from where it entered (the solver ignores the cube on the way out).
	FDNILightRay& Pass = Out.Add_GetRef(In);
	Pass.Origin = Entry + In.Direction * 0.1;
	Pass.Power = In.Power * Half;
	Pass.BundleRadius = Radius;

	// Head 1: reflected where the ray meets the pane, so the turned beam keeps the shape of what came in.
	const FVector Normal = GetPaneNormal();
	const double Facing = In.Direction | Normal;
	FDNILightRay& Turned = Out.Add_GetRef(In);
	Turned.BundleRadius = Radius;
	if (FMath::Abs(Facing) < 0.05)
	{
		// Grazing the pane: nothing turns. Kept as a dark ray so the heads stay in order.
		Turned.Power = FLinearColor::Black;
		Turned.Origin = Entry;
		return;
	}
	const double T = ((Head->GetComponentLocation() - Entry) | Normal) / Facing;
	Turned.Origin = Entry + In.Direction * FMath::Max(0.0, T);
	Turned.Direction = DNIOptics::Reflect(In.Direction, Normal);
	Turned.Origin += Turned.Direction * 0.1;
	Turned.Power = In.Power * Half;
}

void ADNIBeamSplitter::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	const FVector C = Head->GetComponentLocation();
	Lines->DrawBox(C, FVector(CubeHalf), Head->GetComponentQuat(), FLinearColor(0.4f, 0.8f, 1.f), 0.f, SDPG_Foreground, 0.6f);
	Lines->DrawLine(C, C + GetPaneNormal() * 60.0, FLinearColor(0.2f, 0.4f, 1.f), SDPG_Foreground, 2.f, 0.f);
	Lines->DrawLine(C, C + GetBeamDirection(PassHead) * 150.0, FLinearColor(1.f, 0.9f, 0.3f), SDPG_Foreground, 1.f, 0.f);
	Lines->DrawLine(C, C + GetBeamDirection(TurnHead) * 150.0, FLinearColor(1.f, 0.6f, 0.1f), SDPG_Foreground, 1.f, 0.f);
}

#undef LOCTEXT_NAMESPACE
