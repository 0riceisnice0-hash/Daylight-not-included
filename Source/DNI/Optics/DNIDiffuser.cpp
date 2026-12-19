#include "Optics/DNIDiffuser.h"

#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIOpticsLayout.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIOpticsTuning.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIDiffuser"

namespace DNIDiffuserRules
{
	/** Half size of the square in cells by the level the diffuser stands on: 3 x 3, 3 x 3, 5 x 5, 7 x 7, then 9 x 9. */
	constexpr int32 HalfByLevel[] = { 1, 1, 2, 3, 4 };
	/** Height of what is lit: a bed's top. */
	constexpr double TargetZ = 30.0;
}

ADNIDiffuser::ADNIDiffuser()
{
	Footprint.Size = FIntVector(1, 1, 1);
	PivotHeight = DomeHeight;
	Throughput = DNIOpticsTuning::DiffuserThroughput;

	DomeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DomeMesh"));
	DomeMesh->SetupAttachment(FloorRoot);
	MakeVisible(DomeMesh);
	Sensor = CreateDefaultSubobject<USphereComponent>(TEXT("Sensor"));
	Sensor->SetupAttachment(FloorRoot);
	MakeSensor(Sensor);

	GlowLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(FloorRoot);
	GlowLight->SetMobility(EComponentMobility::Movable);
	GlowLight->SetCastShadows(false);
	GlowLight->bUseInverseSquaredFalloff = false;
	GlowLight->LightFalloffExponent = 1.5f;
	GlowLight->SetIntensity(0.f);
	GlowLight->SetVisibility(false);

	DomeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DomeLight"));
	DomeLight->SetupAttachment(FloorRoot);
	DomeLight->SetMobility(EComponentMobility::Movable);
	DomeLight->SetCastShadows(false);
	DomeLight->bUseInverseSquaredFalloff = false;
	DomeLight->LightFalloffExponent = 3.f;
	DomeLight->SetAttenuationRadius(220.f);
	DomeLight->SetVisibility(false);

	Square = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Square"));
	Square->SetupAttachment(Root);
	Square->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Square->SetCastShadow(false);
	Square->SetMobility(EComponentMobility::Movable);
	Square->SetVisibility(false);
}

void ADNIDiffuser::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshes();
}

void ADNIDiffuser::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
	SetActorTickEnabled(true);
}

void ADNIDiffuser::ApplyMeshes()
{
	if (!CanDress())
	{
		return;
	}
	PivotHeight = DomeHeight;
	const double PostHeight = DomeHeight - DomeRadius * 0.6;
	UStaticMesh* BaseArt = DNIArt::Mesh(TEXT("SM_Optic_Diffuser_Base"));
	DNIArt::SetMesh(Base, BaseArt ? BaseArt : DNIArt::Shape(TEXT("Cylinder")));
	Base->SetRelativeLocation(BaseArt ? FVector::ZeroVector : FVector(0.0, 0.0, PostHeight * 0.5));
	Base->SetRelativeScale3D(BaseArt ? FVector::OneVector : FVector(FootRadius, FootRadius, PostHeight) / 100.0);

	UStaticMesh* DomeArt = DNIArt::Mesh(TEXT("SM_Optic_Diffuser_Dome"));
	DNIArt::SetMesh(DomeMesh, DomeArt ? DomeArt : DNIArt::Shape(TEXT("Sphere")));
	DomeMesh->SetRelativeLocation(DomeArt ? FVector::ZeroVector : FVector(0.0, 0.0, DomeHeight));
	DomeMesh->SetRelativeScale3D(DomeArt ? FVector::OneVector : FVector(DomeRadius * 2.0 / 100.0));
	if (UMaterialInterface* Frost = DNIArt::Material(TEXT("M_DNI_Frost"), TEXT("Light/")))
	{
		DomeMaterial = DomeMesh->CreateDynamicMaterialInstance(0, Frost);
	}
	Sensor->SetRelativeLocation(FVector(0.0, 0.0, DomeHeight));
	Sensor->SetSphereRadius(DomeRadius);

	GlowLight->SetRelativeLocationAndRotation(FVector(0.0, 0.0, DomeHeight - DomeRadius - 2.0), FRotator(-90.0, 0.0, 0.0));
	DomeLight->SetRelativeLocation(FVector(0.0, 0.0, DomeHeight));

	if (UMaterialInterface* Glow = DNIArt::Material(TEXT("M_DNI_DiffuseGlow"), TEXT("Light/")))
	{
		DNIArt::SetMesh(Square, DNIArt::Shape(TEXT("Plane")));
		SquareMaterial = Square->CreateDynamicMaterialInstance(0, Glow);
	}
}

void ADNIDiffuser::ApplyAim()
{
	FloorRoot->SetRelativeLocation(FVector(0.0, 0.0, -GetDrop()));
	RequestSolve();
}

FVector ADNIDiffuser::GetDomeCentre() const
{
	return Sensor->GetComponentLocation();
}

int32 ADNIDiffuser::GetSquareHalf() const
{
	const int32 Level = FMath::Clamp(DNIOpticsLayout::LevelOf(GetActorLocation().Z), 0, static_cast<int32>(UE_ARRAY_COUNT(DNIDiffuserRules::HalfByLevel)) - 1);
	return DNIDiffuserRules::HalfByLevel[Level];
}

void ADNIDiffuser::GetGlowCells(TArray<FDNIGlowCell, TInlineAllocator<96>>& Out) const
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const FTransform At = GetActorTransform();
	if (Cached.Num() > 0 && At.Equals(CachedAt, 0.5) && Now - CachedTime < 1.0)
	{
		Out = Cached;
		return;
	}
	CachedAt = At;
	CachedTime = Now;
	Cached.Reset();

	const FVector DomeAt = GetDomeCentre();
	const FIntPoint Centre = DNIOpticsLayout::CellOf(GetActorLocation());
	const int32 Half = GetSquareHalf();
	// The lit floor is the cave floor (level 0); light below the dome falls on the bed tops there.
	const double H = FMath::Max(20.0, DomeAt.Z - DNIDiffuserRules::TargetZ);
	double Sum = 0.0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIDiffuserGlow), true, this);
	for (int32 X = -Half; X <= Half; ++X)
	{
		for (int32 Y = -Half; Y <= Half; ++Y)
		{
			if (X == 0 && Y == 0)
			{
				// The diffuser's own post (or the scaffold under it) stands here.
				continue;
			}
			FDNIGlowCell& Cell = Cached.AddDefaulted_GetRef();
			Cell.Cell = Centre + FIntPoint(X, Y);
			Cell.Level = 0;
			Cell.Point = DNIOpticsLayout::CellCentre(Cell.Cell, DNIDiffuserRules::TargetZ);
			// A dome glowing downwards onto a flat floor: irradiance falls as cos^2 / d^2 = h^2 / d^4.
			const double D2 = FVector::DistSquared(DomeAt, Cell.Point);
			const double Weight = H * H / FMath::Max(D2 * D2, 1.0);
			Cell.Share = static_cast<float>(Weight);
			Sum += Weight;
			if (World)
			{
				FHitResult Hit;
				const FVector From = DomeAt + (Cell.Point - DomeAt).GetSafeNormal() * (DomeRadius + 2.0);
				const FVector To = Cell.Point + FVector(0.0, 0.0, 20.0);
				Cell.bBlocked = World->LineTraceSingleByChannel(Hit, From, To, DNI_LightBeam, Params);
			}
		}
	}
	for (FDNIGlowCell& Cell : Cached)
	{
		Cell.Share = Sum > 0.0 ? static_cast<float>(Cell.Share / Sum) : 0.f;
	}
	Out = Cached;
}

void ADNIDiffuser::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	if (Hit.GetComponent() != Sensor)
	{
		return;
	}
	if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		Optics->AddGlowInput(this, In.Power * Throughput);
	}
}

void ADNIDiffuser::SetGlowPower(const FLinearColor& Power)
{
	GlowPower = Power;
	if (const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		LastGlowSolve = Optics->GetSolveCount();
	}
}

void ADNIDiffuser::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// A solve that did not call SetGlowPower means nothing lit the dome.
	if (const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this); Optics && Optics->GetSolveCount() > LastGlowSolve + 1)
	{
		GlowPower = FLinearColor::Black;
	}
	// Ease the visible glow, so a beam sweeping past makes it bloom rather than blink.
	ShownPower = FMath::FInterpTo(ShownPower, GlowPower.GetLuminance(), DeltaSeconds, 8.f);
	UpdateLook();
	SetActorTickEnabled(true);
}

void ADNIDiffuser::UpdateLook()
{
	const bool bLit = ShownPower > 0.002f;
	GlowLight->SetVisibility(bLit);
	DomeLight->SetVisibility(bLit);
	Square->SetVisibility(bLit && SquareMaterial != nullptr);
	if (!bLit)
	{
		return;
	}
	const int32 Half = GetSquareHalf();
	const double HalfWidth = (Half + 0.5) * DNIOpticsLayout::Cell;
	const double Height = FMath::Max(20.0, GetDomeCentre().Z - DNIDiffuserRules::TargetZ);
	// The cone just reaches the square's corners; LOOK's light function (when there) cuts it square.
	const float Cone = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan(HalfWidth * UE_SQRT_2 / Height)));
	GlowLight->SetOuterConeAngle(FMath::Min(Cone, 80.f));
	GlowLight->SetInnerConeAngle(FMath::Min(Cone, 80.f) * 0.55f);
	GlowLight->SetAttenuationRadius(static_cast<float>(Height * 2.5 + 200.0));
	// The same power over a bigger square is dimmer per cell.
	const float PerCell = ShownPower / FMath::Square(2.f * Half + 1.f);
	GlowLight->SetLightColor(GlowColour, false);
	GlowLight->SetIntensity(GlowLightIntensity * PerCell * 9.f);
	DomeLight->SetLightColor(GlowColour, false);
	DomeLight->SetIntensity(3.f * FMath::Min(ShownPower, 1.f));
	if (DomeMaterial)
	{
		DomeMaterial->SetScalarParameterValue(TEXT("Glow"), FMath::Min(ShownPower, 1.f));
	}
	if (SquareMaterial)
	{
		const FIntPoint Centre = DNIOpticsLayout::CellOf(GetActorLocation());
		Square->SetWorldLocationAndRotation(DNIOpticsLayout::CellCentre(Centre, 1.5), FRotator::ZeroRotator);
		Square->SetWorldScale3D(FVector(HalfWidth * 2.0 / 100.0, HalfWidth * 2.0 / 100.0, 1.0));
		SquareMaterial->SetScalarParameterValue(TEXT("Strength"), PerCell * 9.f);
		SquareMaterial->SetScalarParameterValue(TEXT("Cells"), static_cast<float>(2 * Half + 1));
		SquareMaterial->SetVectorParameterValue(TEXT("Colour"), GlowColour);
	}
}

FText ADNIDiffuser::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return FText::GetEmpty();
}

void ADNIDiffuser::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	const FIntPoint Centre = DNIOpticsLayout::CellOf(GetActorLocation());
	const int32 Half = GetSquareHalf();
	const double HalfWidth = (Half + 0.5) * DNIOpticsLayout::Cell;
	const FVector C = DNIOpticsLayout::CellCentre(Centre, DNIDiffuserRules::TargetZ);
	Lines->DrawBox(C, FVector(HalfWidth, HalfWidth, 0.5), FQuat::Identity, FLinearColor(1.f, 0.85f, 0.5f), 0.f, SDPG_Foreground, 2.f);
	Lines->DrawCircle(GetDomeCentre(), FVector::ForwardVector, FVector::RightVector, FLinearColor(0.4f, 0.8f, 1.f), DomeRadius, 20, SDPG_Foreground);
}

#undef LOCTEXT_NAMESPACE
