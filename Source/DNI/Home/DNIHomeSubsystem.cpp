#include "Home/DNIHomeSubsystem.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/DNIHUD.h"
#include "Save/DNISaveSubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DNIHome"

UDNIHomeSubsystem* UDNIHomeSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIHomeSubsystem>() : nullptr;
}

bool UDNIHomeSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

bool UDNIHomeSubsystem::Rest(APawn* Player, const FVector& RespawnAt, float Yaw)
{
	UWorld* World = GetWorld();
	if (bResting || !World || !Player)
	{
		return false;
	}
	bResting = true;
	bHasRespawn = true;
	RespawnLocation = RespawnAt;
	RespawnYaw = Yaw;
	++RestCount;

	UDNIAudioSubsystem::Sfx(this, TEXT("Bed.Rest"), Player->GetActorLocation());
	APlayerController* PC = Cast<APlayerController>(Player->GetController());
	APlayerCameraManager* Cam = PC ? PC->PlayerCameraManager : nullptr;
	if (Cam)
	{
		Cam->StartCameraFade(0.f, 1.f, 0.7f, FLinearColor::Black, false, true);
	}
	if (UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>())
	{
		Farm->Count(TEXT("Home.Rested"));
		Farm->Reach(TEXT("Rested"));
	}

	TWeakObjectPtr<UDNIHomeSubsystem> Weak(this);
	TWeakObjectPtr<APlayerCameraManager> WeakCam(Cam);
	FTimerHandle Dark;
	World->GetTimerManager().SetTimer(Dark, FTimerDelegate::CreateLambda([Weak, WeakCam]()
	{
		UDNIHomeSubsystem* Self = Weak.Get();
		if (!Self)
		{
			return;
		}
		if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(Self))
		{
			Save->Rest();
		}
		if (ADNIHUD* Hud = ADNIHUD::Get(Self))
		{
			Hud->Notify(LOCTEXT("Rested", "Rested. Your farm is saved, and this is where you wake up."), NAME_None);
		}
		if (APlayerCameraManager* C = WeakCam.Get())
		{
			C->StartCameraFade(1.f, 0.f, 0.9f, FLinearColor::Black, false, true);
		}
		Self->bResting = false;
		Self->OnRested.Broadcast(Self->RestCount);
	}), 0.9f, false);
	return true;
}

bool UDNIHomeSubsystem::GetRespawn(FVector& OutLocation, float& OutYaw) const
{
	OutLocation = RespawnLocation;
	OutYaw = RespawnYaw;
	return bHasRespawn;
}

void UDNIHomeSubsystem::SaveState(FArchive& Ar)
{
	int32 Version = 2;
	Ar << Version << RestCount << PetCount << bHasRespawn << RespawnLocation << RespawnYaw;
	if (Version >= 2)
	{
		Ar << FedCount;
	}
}

#undef LOCTEXT_NAMESPACE
