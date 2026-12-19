#include "Optics/DNIMirror.h"

#include "Components/BoxComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Optics/DNIOpticsMath.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIOpticsTuning.h"
#include "Player/DNIArt.h"
#include "Story/DNIUpgrades.h"

#define LOCTEXT_NAMESPACE "DNIMirror"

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
	GlassMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassMesh"));
	GlassMesh->SetupAttachment(PitchPivot);

	Glass = CreateDefaultSubobject<UBoxComponent>(TEXT("Glass"));
	Glass->SetupAttachment(PitchPivot);
	MakeSensor(Glass);

	MakeVisible(Yoke);
	MakeVisible(Panel);
	MakeVisible(GlassMesh);
	GlassMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
	if (UDNIUpgrades* Upgrades = UDNIUpgrades::Get(this))
	{
		UpgradesHandle = Upgrades->OnChanged.AddUObject(this, &ADNIMirror::OnUpgradesChanged);
	}
	ApplyMeshes();
	if (!bAimSet)
	{
		// Until someone aims it, light leaves the way the actor faces, dipping a little towards bed height.
		AimBeam(0, GetActorForwardVector() - FVector(0.0, 0.0, 0.25));
	}
	RequestSolve();
}

void ADNIMirror::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIUpgrades* Upgrades = UDNIUpgrades::Get(this))
	{
		Upgrades->OnChanged.Remove(UpgradesHandle);
	}
	Super::EndPlay(Reason);
}

void ADNIMirror::OnUpgradesChanged()
{
	if (DNIOpticsTuning::MirrorTier(this) != ShownTier)
	{
		ApplyMeshes();
	}
	RequestSolve();
}

void ADNIMirror::ApplyMeshes()
{
	if (!CanDress())
	{
		return;
	}
	// FACTORYART's stack (docs/design/FACTORYART.md): base (yaw socket z 40) -> fork (trunnion z 24 above its origin) -> frame and
	// glass on the trunnion, face +X. Scaled by ArtScale; the base stretches so the trunnion sits at PivotHeight.
	if (UStaticMesh* GlassArt = DNIArt::Mesh(TEXT("SM_Opt_MirrorGlass")))
	{
		static const TCHAR* const TierFrames[] = { TEXT("SM_Opt_MirrorFrame_Tin"), TEXT("SM_Opt_MirrorFrame_Silvered"), TEXT("SM_Opt_MirrorFrame_Polished"), TEXT("SM_Opt_MirrorFrame_Sunglass") };
		ShownTier = DNIOpticsTuning::MirrorTier(this);
		UStaticMesh* Frame = DNIArt::Mesh(TierFrames[ShownTier]);
		Frame = Frame ? Frame : DNIArt::Mesh(TEXT("SM_Opt_MirrorFrame"));
		const FVector Scale(ArtScale);
		GlassHalfSize = FVector2D(31.0 * ArtScale, 31.0 * ArtScale);
		FrameWidth = static_cast<float>(5.0 * ArtScale);
		GlassOffset = 0.f;

		DNIArt::SetMesh(GlassMesh, GlassArt);
		GlassMesh->SetRelativeLocation(FVector::ZeroVector);
		GlassMesh->SetRelativeScale3D(Scale);
		if (UMaterialInterface* Material = DNIArt::Material(TEXT("M_DNI_Mirror"), TEXT("Light/")))
		{
			GlassMesh->SetMaterial(0, Material);
		}
		DNIArt::SetMesh(Panel, Frame ? Frame : DNIArt::Shape(TEXT("Cube")));
		Panel->SetRelativeLocation(FVector::ZeroVector);
		Panel->SetRelativeScale3D(Frame ? Scale : FVector(0.05, 0.9, 0.9));

		const double Trunnion = 24.0 * ForkScale;
		UStaticMesh* Fork = DNIArt::Mesh(TEXT("SM_Opt_YokeMirror"));
		DNIArt::SetMesh(Yoke, Fork ? Fork : DNIArt::Shape(TEXT("Cube")));
		Yoke->SetRelativeLocation(FVector(0.0, 0.0, -Trunnion));
		// Wide enough for the frame (72 x ArtScale), otherwise the fork's own size.
		Yoke->SetRelativeScale3D(Fork ? FVector(ForkScale, 72.0 * ArtScale / 88.0, ForkScale) : FVector(0.1, 0.9, 0.06));

		UStaticMesh* Stand = DNIArt::Mesh(TEXT("SM_Opt_Base"));
		const double StandTop = FMath::Max(static_cast<double>(PivotHeight) - Trunnion, 4.0);
		DNIArt::SetMesh(Base, Stand ? Stand : DNIArt::Shape(TEXT("Cylinder")));
		Base->SetRelativeLocation(Stand ? FVector::ZeroVector : FVector(0.0, 0.0, StandTop * 0.5));
		Base->SetRelativeScale3D(Stand ? FVector(1.0, 1.0, StandTop / 40.0) : FVector(FootRadius, FootRadius, StandTop) / 100.0);

		Glass->SetBoxExtent(FVector(2.0, GlassHalfSize.X + FrameWidth, GlassHalfSize.Y + FrameWidth));
		Glass->SetRelativeLocation(FVector(GlassOffset - 1.9, 0.0, 0.0));
		return;
	}
	DNIArt::SetMesh(GlassMesh, nullptr);
	const auto Fit = [](UStaticMeshComponent* Component, std::initializer_list<const TCHAR*> Names, const TCHAR* Shape, const FVector& Location, const FVector& SizeCm)
	{
		UStaticMesh* Mesh = nullptr;
		for (const TCHAR* Name : Names)
		{
			if ((Mesh = DNIArt::Mesh(Name)) != nullptr)
			{
				break;
			}
		}
		DNIArt::SetMesh(Component, Mesh ? Mesh : DNIArt::Shape(Shape));
		Component->SetRelativeLocation(Mesh ? FVector::ZeroVector : Location);
		Component->SetRelativeScale3D(Mesh ? FVector::OneVector : SizeCm / 100.0);
	};
	const double HalfWidth = GlassHalfSize.X + FrameWidth;
	const double HalfHeight = GlassHalfSize.Y + FrameWidth;
	const double PostHeight = FMath::Max(PivotHeight - HalfHeight - 6.0, 4.0);
	Fit(Base, { TEXT("SM_Optic_Mirror_Base"), TEXT("SM_Mount_Base") }, TEXT("Cylinder"), FVector(0.0, 0.0, PostHeight * 0.5), FVector(FootRadius, FootRadius, PostHeight));
	Fit(Yoke, { TEXT("SM_Optic_Mirror_Yoke"), TEXT("SM_Mount_Yoke") }, TEXT("Cube"), FVector(0.0, 0.0, -HalfHeight - 4.0), FVector(10.0, HalfWidth * 2.0 + 10.0, 6.0));
	Fit(Panel, { TEXT("SM_Optic_Mirror_Panel"), TEXT("SM_Mount_Panel") }, TEXT("Cube"), FVector(GlassOffset - 2.5, 0.0, 0.0), FVector(5.0, HalfWidth * 2.0, HalfHeight * 2.0));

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
	bAimSet = true;
	if (Wanted.ContainsNaN() || Wanted.Equals(Aim, 1.e-6))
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

FVector ADNIMirror::GetGlassFacing() const
{
	return PitchPivot->GetForwardVector();
}

float ADNIMirror::GetReflectivity() const
{
	return Reflectivity >= 0.f ? Reflectivity : DNIOpticsTuning::MirrorReflectivity(this);
}

FText ADNIMirror::GetAimTitle() const
{
	return FText::Format(LOCTEXT("Title", "Mirror - reflects {0}"), FText::AsPercent(GetReflectivity()));
}

FVector ADNIMirror::GetBeamDirection(int32 Head) const
{
	return DNIOptics::Reflect(GetIncomingDirection(), GetGlassFacing());
}

void ADNIMirror::AimBeam(int32 Head, const FVector& Direction)
{
	const FVector Out = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal());
	const FVector In = GetActorTransform().InverseTransformVectorNoScale(GetIncomingDirection());
	// Straight on through is the one way a mirror cannot send light.
	if (Out.IsZero() || FVector::DotProduct(Out, In) > 0.995)
	{
		return;
	}
	const FVector2D Wanted = DNIOptics::AimForReflection(In, Out);
	SetAim(static_cast<float>(Wanted.X), static_cast<float>(Wanted.Y));
}

void ADNIMirror::SaveAim(FArchive& Ar)
{
	int32 Version = 2;
	FVector2D Saved = Aim;
	Ar << Version << Saved;
	if (Ar.IsLoading() && !Ar.IsError() && !Saved.ContainsNaN())
	{
		SetAim(static_cast<float>(Saved.X), static_cast<float>(Saved.Y));
	}
}

void ADNIMirror::InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out)
{
	const FVector Facing = GetGlassFacing();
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
	Ray.Power = In.Power * GetReflectivity();
	Ray.BundleRadius = In.BundleRadius + In.Spread * Hit.Distance;
}

void ADNIMirror::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	const FTransform T = PitchPivot->GetComponentTransform();
	const FVector C = T.TransformPosition(FVector(GlassOffset, 0.0, 0.0));
	const FVector Y = T.GetUnitAxis(EAxis::Y) * GlassHalfSize.X;
	const FVector Z = T.GetUnitAxis(EAxis::Z) * GlassHalfSize.Y;
	const FLinearColor Edge(0.4f, 0.8f, 1.f);
	Lines->DrawLine(C - Y - Z, C + Y - Z, Edge, SDPG_Foreground, 1.f, 0.f);
	Lines->DrawLine(C + Y - Z, C + Y + Z, Edge, SDPG_Foreground, 1.f, 0.f);
	Lines->DrawLine(C + Y + Z, C - Y + Z, Edge, SDPG_Foreground, 1.f, 0.f);
	Lines->DrawLine(C - Y + Z, C - Y - Z, Edge, SDPG_Foreground, 1.f, 0.f);
	Lines->DrawLine(C, C + GetGlassFacing() * 60.0, FLinearColor(0.2f, 0.4f, 1.f), SDPG_Foreground, 2.f, 0.f);
	Lines->DrawLine(C, C + GetBeamDirection(0) * 150.0, FLinearColor(1.f, 0.9f, 0.3f), SDPG_Foreground, 1.f, 0.f);
}

#undef LOCTEXT_NAMESPACE
