#include "Machines/DNIPowerComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Machines/DNIPowerSubsystem.h"

UDNIPowerComponent::UDNIPowerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
}

void UDNIPowerComponent::BeginPlay()
{
	Super::BeginPlay();
	// The placement ghost is a copy of the real thing: it must not join a network.
	if (GetOwner() && GetOwner()->ActorHasTag(TEXT("DNIGhost")))
	{
		return;
	}
	if (UDNIPowerSubsystem* Power = UDNIPowerSubsystem::Get(this))
	{
		Power->Register(this);
		bRegistered = true;
	}
}

void UDNIPowerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bRegistered)
	{
		if (UDNIPowerSubsystem* Power = UDNIPowerSubsystem::Get(this))
		{
			Power->Unregister(this);
		}
		bRegistered = false;
	}
	Super::EndPlay(Reason);
}

void UDNIPowerComponent::Relink()
{
	if (UDNIPowerSubsystem* Power = bRegistered ? UDNIPowerSubsystem::Get(this) : nullptr)
	{
		Power->MarkDirty();
	}
}
