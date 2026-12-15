#include "Optics/DNIOpticStand.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIPlayerController.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DNIStand"

namespace DNIStandMotion
{
	constexpr float Duration = 1.6f;
	constexpr float SwingDegrees = 52.f;
	constexpr float RiseCm = 34.f;
}

ADNIOpticStand::ADNIOpticStand()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	FloorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = FloorRoot;
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(FloorRoot);
	Base->SetMobility(EComponentMobility::Movable);
	Base->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void ADNIOpticStand::RequestSolve() const
{
	if (UDNIOpticsSubsystem* Optics = UWorld::GetSubsystem<UDNIOpticsSubsystem>(GetWorld()))
	{
		Optics->RequestSolve();
	}
}

void ADNIOpticStand::OnPlaced(APawn* Player)
{
	SettleTime = 0.f;
	SetActorTickEnabled(true);
	Tick(0.f);
	if (PlacedSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PlacedSound, GetActorLocation());
	}
}

void ADNIOpticStand::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SettleTime < 0.f)
	{
		return;
	}
	SettleTime += DeltaSeconds;
	if (SettleTime >= DNIStandMotion::Duration)
	{
		SettleTime = -1.f;
		Swing = Drop = 0.f;
		SetActorTickEnabled(false);
	}
	else
	{
		// A heavy thing on a good bearing: up with a clunk, two slow swings, still.
		const float Fade = FMath::Exp(-3.4f * SettleTime) * (1.f - SettleTime / DNIStandMotion::Duration);
		Swing = DNIStandMotion::SwingDegrees * Fade * FMath::Cos(6.2f * SettleTime);
		Drop = DNIStandMotion::RiseCm * FMath::Square(FMath::Max(0.f, 1.f - SettleTime / 0.28f));
	}
	ApplyAim();
}

FText ADNIOpticStand::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return LOCTEXT("Aim", "Aim");
}

void ADNIOpticStand::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (ADNIPlayerController* PC = Player ? Cast<ADNIPlayerController>(Player->GetController()) : nullptr)
	{
		PC->BeginAdjust(this, HeadFromPart(Part));
	}
}

FText ADNIOpticStand::GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIBuildSubsystem* Build = UWorld::GetSubsystem<UDNIBuildSubsystem>(GetWorld());
	return Build ? Build->GetPickUpHint(this, Player) : FText::GetEmpty();
}

void ADNIOpticStand::AltInteract(APawn* Player, UPrimitiveComponent* Part)
{
	if (UDNIBuildSubsystem* Build = UWorld::GetSubsystem<UDNIBuildSubsystem>(GetWorld()))
	{
		Build->PickUp(this, Player);
	}
}

void ADNIOpticStand::EndPlay(const EEndPlayReason::Type Reason)
{
	RequestSolve();
	Super::EndPlay(Reason);
}

#undef LOCTEXT_NAMESPACE
