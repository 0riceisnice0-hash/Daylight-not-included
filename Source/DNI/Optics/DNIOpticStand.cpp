#include "Optics/DNIOpticStand.h"

#include "Components/LineBatchComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Audio/DNIAudioSubsystem.h"
#include "Optics/DNIAimModeComponent.h"
#include "Optics/DNIOpticsPreview.h"
#include "Optics/DNIOpticsLayout.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIPlayerController.h"

#define LOCTEXT_NAMESPACE "DNIStand"

namespace DNIStandMotion
{
	constexpr float Duration = 1.6f;
	constexpr float SwingDegrees = 40.f;
	constexpr float RiseCm = 30.f;
}

ADNIOpticStand::ADNIOpticStand()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Footprint.Size = FIntVector(1, 1, 2);

	FloorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FloorRoot"));
	// On the base's Body, so the landing bounce carries the whole optic.
	FloorRoot->SetupAttachment(LandingPivot);
	FloorRoot->SetMobility(EComponentMobility::Movable);
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(FloorRoot);
	Base->SetMobility(EComponentMobility::Movable);
	Base->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Base->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
	Base->SetCanEverAffectNavigation(false);
}

void ADNIOpticStand::MakeSensor(UShapeComponent* Shape)
{
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Shape->SetCollisionObjectType(ECC_WorldDynamic);
	Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
	Shape->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Block);
	// Also what the player looks at: a moving triangle mesh is a worse target than a plain shape.
	Shape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Shape->SetGenerateOverlapEvents(false);
	Shape->SetCanEverAffectNavigation(false);
}

void ADNIOpticStand::MakeVisible(UStaticMeshComponent* Mesh)
{
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// Only the sensors answer light, and a swinging head must not trap the person turning it.
	Mesh->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
}

bool ADNIOpticStand::CanDress() const
{
	const UWorld* World = GetWorld();
	return !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && World && World->IsGameWorld();
}

void ADNIOpticStand::RequestSolve() const
{
	if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		Optics->RequestSolve();
	}
}

FVector ADNIOpticStand::GetIncomingDirection(float* OutPower) const
{
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	FVector In = DNIOpticsLayout::SourceDirection();
	float Power = 0.f;
	if (Optics && !Optics->GetIncoming(this, nullptr, In, Power))
	{
		In = Optics->GetSunDirection();
	}
	if (OutPower)
	{
		*OutPower = Power;
	}
	return In;
}

void ADNIOpticStand::SaveContents(FArchive& Ar)
{
	// The fitted head height, then the subclass's aim.
	float Height = PivotHeight;
	Ar << Height;
	if (Ar.IsLoading() && !Ar.IsError() && FMath::IsFinite(Height) && !FMath::IsNearlyEqual(Height, PivotHeight))
	{
		PivotHeight = FMath::Clamp(Height, GetMinPivot(), MaxPivot);
		ApplyMeshes();
		ApplyAim();
	}
	SaveAim(Ar);
}

bool ADNIOpticStand::FitHeightToLight()
{
	if (!FitsHeightToLight())
	{
		return false;
	}
	FDNILightAtColumn Light;
	UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	if (!DNIOpticsPreview::FindLightAtColumn(Optics, GetActorLocation(), GetMinPivot(), MaxPivot, PivotHeight, this, Light) || Light.Power < 0.01f)
	{
		// The light crosses this column lower than the head can go (on the Sunspot itself the beam meets the floor):
		// go as low as the head goes, so the glass still takes the part of the beam above its lower edge.
		if (!DNIOpticsPreview::FindLightAtColumn(Optics, GetActorLocation(), 0.f, MaxPivot, PivotHeight, this, Light) || Light.Power < 0.01f)
		{
			return false;
		}
		Light.Height = FMath::Clamp(Light.Height, GetMinPivot(), MaxPivot);
	}
	if (!FMath::IsNearlyEqual(Light.Height, PivotHeight, 1.f))
	{
		PivotHeight = Light.Height;
		ApplyMeshes();
		ApplyAim();
	}
	return true;
}

void ADNIOpticStand::OnPlaced(APawn* Player)
{
	FitHeightToLight();
	Super::OnPlaced(Player);
	UDNIAudioSubsystem::Sfx(this, TEXT("Place.Glass"), GetActorLocation());
	SettleTime = 0.f;
	// Aim once the solver has seen it standing there.
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	AutoAimAfterSolve = Optics ? Optics->GetSolveCount() + 1 : -1;
	AutoAimWait = 0.f;
	RequestSolve();
	SetActorTickEnabled(true);
}

void ADNIOpticStand::AutoAim(const FVector& Incoming)
{
	if (!CanAim())
	{
		return;
	}
	// Back the way the light came, in plan, landing AutoAimReach ahead on the floor below.
	const FVector Head = GetHeadLocation(GetAimHead());
	FVector Back = -FVector(Incoming.X, Incoming.Y, 0.0).GetSafeNormal();
	if (Back.IsZero())
	{
		Back = -GetActorForwardVector();
	}
	const double FloorZ = GetActorLocation().Z;
	const FVector Target = Head + Back * AutoAimReach;
	AimBeam(GetAimHead(), FVector(Target.X, Target.Y, FloorZ + 30.0) - Head);
}

void ADNIOpticStand::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bBusy = false;
	if (SettleTime >= 0.f)
	{
		SettleTime += DeltaSeconds;
		if (SettleTime >= DNIStandMotion::Duration)
		{
			SettleTime = -1.f;
			Swing = Drop = 0.f;
		}
		else
		{
			// A heavy thing on a good bearing: up with a clunk, two slow swings, still.
			const float Fade = FMath::Exp(-3.4f * SettleTime) * (1.f - SettleTime / DNIStandMotion::Duration);
			Swing = DNIStandMotion::SwingDegrees * Fade * FMath::Cos(6.2f * SettleTime);
			Drop = DNIStandMotion::RiseCm * FMath::Square(FMath::Max(0.f, 1.f - SettleTime / 0.28f));
			bBusy = true;
		}
		ApplyAim();
	}
	if (AutoAimAfterSolve >= 0)
	{
		const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
		AutoAimWait += DeltaSeconds;
		if (Optics && Optics->GetSolveCount() > AutoAimAfterSolve)
		{
			float Power = 0.f;
			const FVector In = GetIncomingDirection(&Power);
			if (Power > 0.02f)
			{
				AutoAim(In);
			}
			AutoAimAfterSolve = -1;
		}
		else if (AutoAimWait > 2.f)
		{
			AutoAimAfterSolve = -1;
		}
		bBusy |= AutoAimAfterSolve >= 0;
	}
	if (bBusy)
	{
		// The base switches ticking off once its landing is done.
		SetActorTickEnabled(true);
	}
}

FText ADNIOpticStand::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return CanAim() ? LOCTEXT("Aim", "Aim") : FText::GetEmpty();
}

void ADNIOpticStand::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (!Player || !CanAim())
	{
		return;
	}
	if (UDNIAimModeComponent* Aim = Player->FindComponentByClass<UDNIAimModeComponent>())
	{
		Aim->Begin(this, GetAimHead());
		return;
	}
	if (ADNIPlayerController* PC = Cast<ADNIPlayerController>(Player->GetController()))
	{
		PC->BeginAdjust(this, GetAimHead());
	}
}

void ADNIOpticStand::DrawOpticDebug(ULineBatchComponent* Lines) const
{
	for (int32 Head = 0; Head < 4; ++Head)
	{
		const FVector At = GetHeadLocation(Head);
		Lines->DrawLine(At, At + GetBeamDirection(Head) * 120.0, FLinearColor(0.2f, 0.6f, 1.f), SDPG_Foreground, 1.5f, 0.f);
		if (!CanAim() || Head >= 3)
		{
			break;
		}
	}
}

void ADNIOpticStand::EndPlay(const EEndPlayReason::Type Reason)
{
	RequestSolve();
	Super::EndPlay(Reason);
}

#undef LOCTEXT_NAMESPACE
