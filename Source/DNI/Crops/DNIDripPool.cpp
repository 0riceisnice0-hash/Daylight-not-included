#include "Crops/DNIDripPool.h"

#include "Components/BoxComponent.h"
#include "Player/DNICharacter.h"

#define LOCTEXT_NAMESPACE "DNIDripPool"

ADNIDripPool::ADNIDripPool()
{
	PrimaryActorTick.bCanEverTick = false;
	Water = CreateDefaultSubobject<UBoxComponent>(TEXT("Water"));
	RootComponent = Water;
	// Tall enough that a look at the rim or the water from standing height still hits it (it was 30 cm half height: too low).
	Water->InitBoxExtent(FVector(95.0, 95.0, 70.0));
	Water->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Water->SetCollisionObjectType(ECC_WorldDynamic);
	Water->SetCollisionResponseToAllChannels(ECR_Ignore);
	Water->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Water->SetGenerateOverlapEvents(false);
}

FText ADNIDripPool::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const ADNICharacter* Farmer = Cast<ADNICharacter>(Player);
	const bool bWantsWater = Farmer && Farmer->GetInventory()->CountOf(DNIItems::WateringCan) > 0 && Farmer->GetWaterFraction() < 0.99f;
	return bWantsWater ? LOCTEXT("Fill", "Fill the watering can") : FText::GetEmpty();
}

void ADNIDripPool::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (ADNICharacter* Farmer = Cast<ADNICharacter>(Player))
	{
		Farmer->RefillCan();
	}
}

#undef LOCTEXT_NAMESPACE
