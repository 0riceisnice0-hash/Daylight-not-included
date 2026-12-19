#include "Story/DNIMarble.h"
#include "Player/DNIArt.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Player/DNIHUD.h"
#include "Story/DNIFarmer.h"

#define LOCTEXT_NAMESPACE "DNIMarble"

ADNIMarble::ADNIMarble()
{
	// Bigger than the marble, or nobody could point at it. Only the crosshair feels it.
	Reach = CreateDefaultSubobject<USphereComponent>(TEXT("Reach"));
	Reach->InitSphereRadius(13.f);
	Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Reach->SetCollisionObjectType(ECC_Destructible);
	Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
	Reach->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = Reach;
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	Ball->SetupAttachment(Reach);
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNIMarble::BeginPlay()
{
	Super::BeginPlay();
	DNIArt::SetMesh(Ball, DNIPuppet::Mesh(TEXT("Marble")));
}

FText ADNIMarble::GetInteractHint(const APawn*, const UPrimitiveComponent*) const
{
	return LOCTEXT("PickUp", "Pick up a green marble");
}

void ADNIMarble::Interact(APawn*, UPrimitiveComponent*)
{
	if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
	{
		Farm->Count(TEXT("Found.Marble"));
	}
	if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("Found", "You found a marble. It is green."));
	}
	Destroy();
}

#undef LOCTEXT_NAMESPACE
