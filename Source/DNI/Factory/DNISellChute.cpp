#include "Factory/DNISellChute.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIProduceLift.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DNIArt.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNISellChute"

ADNISellChute::ADNISellChute()
{
	// Animates all the time.
	bKeepsTicking = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	Hopper = MakePart(TEXT("Hopper"));
	Lip = MakePart(TEXT("Lip"), nullptr, false);
	Coins = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Coins"));
	Coins->SetupAttachment(Root);
	Coins->SetMobility(EComponentMobility::Movable);
	Coins->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Coins->SetCastShadow(false);
	Coins->SetUsingAbsoluteLocation(true);
	Coins->SetUsingAbsoluteRotation(true);
	Aim = CreateDefaultSubobject<UBoxComponent>(TEXT("Aim"));
	Aim->SetupAttachment(Root);
	Aim->SetBoxExtent(FVector(52.0, 55.0, 60.0));
	Aim->SetRelativeLocation(FVector(0.0, 0.0, 60.0));
	Aim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Aim->SetCollisionObjectType(ECC_WorldDynamic);
	Aim->SetCollisionResponseToAllChannels(ECR_Ignore);
	Aim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Aim->SetCanEverAffectNavigation(false);
}

ADNISellChute* ADNISellChute::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	for (TActorIterator<ADNISellChute> It(World); World && It; ++It)
	{
		if (!It->IsGhost())
		{
			return *It;
		}
	}
	return nullptr;
}

void ADNISellChute::BeginPlay()
{
	// HOME makes the real hopper; until then a wooden-looking box with a mouth towards the farm (-X).
	if (!DNIFactoryArt::DressAny(Hopper, { TEXT("SM_Home_SellChute"), TEXT("SM_Belt_ChuteMouth") }, FVector(90.0, 96.0, 60.0), FVector(10.0, 0.0, 30.0)))
	{
		DNIFactoryArt::DressAny(Lip, {}, FVector(20.0, 100.0, 12.0), FVector(-45.0, 0.0, 66.0));
	}
	else
	{
		Lip->SetVisibility(false);
	}
	DNIArt::SetMesh(Coins, DNIArt::Shape(TEXT("Cylinder")));
	if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Gold = UMaterialInstanceDynamic::Create(Plain, this);
		Gold->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.62f, 0.12f));
		Coins->SetMaterial(0, Gold);
	}
	Super::BeginPlay();
}

void ADNISellChute::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	Out.Add({ GetGrid(), GetFacing(), 0 });
}

bool ADNISellChute::Consume(FName Item, const FVector& At)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Def || Def->SellPrice <= 0)
	{
		return false;      // nobody in town buys it: it waits on the belt, and the player sees why
	}
	Sell(Item, 1, true, At);
	return true;
}

void ADNISellChute::Sell(FName Item, int32 Count, bool bByBelt, const FVector& From)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Def || Count <= 0)
	{
		return;
	}
	const int32 Money = Def->SellPrice * Count;
	// The lift keeps the books (counters, first sale, OnSold for orders) and takes the load up now and then.
	if (ADNIProduceLift* Lift = ADNIProduceLift::Get(this))
	{
		if (bByBelt)
		{
			Lift->CreditBeltSale(Item, Count);
		}
		else
		{
			Lift->CreditHandSale(Item, Count);
		}
	}
	else if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
	{
		Farm->AddMoney(Money);
		Farm->Count(FName(*FString::Printf(TEXT("Sold.%s"), *Item.ToString())), Count);
		if (bByBelt)
		{
			// VALLEY (no lift keeps the books): the proof reads this to tell a belt sale from a hand sale.
			Farm->Count(FName(*FString::Printf(TEXT("SoldByBelt.%s"), *Item.ToString())), Count);
		}
		Farm->Reach(DNIMilestones::FirstSale);
	}
	OnSold.Broadcast(Item, Count, Money, bByBelt);
	PopCoins(FMath::Clamp(Money, 1, 12));
	Gulp = 1.f;
	DNIFactoryArt::Play(this, TEXT("Sell.Coin"), GetActorLocation() + FVector(0.0, 0.0, 60.0));
}

void ADNISellChute::PopCoins(int32 Count)
{
	const FVector Mouth = GetActorTransform().TransformPosition(FVector(0.0, 0.0, 75.0));
	for (int32 i = 0; i < Count && Flying.Num() < 60; ++i)
	{
		FCoin Coin;
		Coin.At = Mouth + FMath::VRand() * 4.0;
		const FVector Out = FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0), 0.0).GetSafeNormal() * FMath::FRandRange(40.0, 90.0);
		Coin.Velocity = Out + FVector(0.0, 0.0, FMath::FRandRange(260.0, 360.0));
		Coin.Age = -i * 0.03f;
		Coin.Spin = FMath::FRandRange(8.f, 16.f);
		Flying.Add(Coin);
	}
}

void ADNISellChute::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// The mouth swallows; coins hop out, spin, and drop back into the hopper.
	Gulp = FMath::Max(0.f, Gulp - DeltaTime * 5.f);
	const double Squash = FMath::Sin(Gulp * UE_DOUBLE_PI) * 0.06;
	Hopper->SetRelativeScale3D(Hopper->GetStaticMesh() == DNIArt::Shape(TEXT("Cube")) ? FVector(0.9, 0.96, 0.6) * FVector(1.0 + Squash, 1.0 + Squash, 1.0 - Squash) : FVector(1.0 + Squash, 1.0 + Squash, 1.0 - Squash));

	TArray<FTransform> Shown;
	for (int32 i = Flying.Num() - 1; i >= 0; --i)
	{
		FCoin& Coin = Flying[i];
		Coin.Age += DeltaTime;
		if (Coin.Age < 0.f)
		{
			continue;
		}
		Coin.Velocity.Z -= 980.0 * DeltaTime;
		Coin.At += Coin.Velocity * DeltaTime;
		if (Coin.Age > 0.75f)
		{
			Flying.RemoveAtSwap(i);
			continue;
		}
		const FQuat Spin(FVector(1.0, 0.3, 0.0).GetSafeNormal(), Coin.Age * Coin.Spin);
		Shown.Add(FTransform(Spin, Coin.At, FVector(0.07, 0.07, 0.012)));
	}
	Coins->ClearInstances();
	if (!Shown.IsEmpty())
	{
		Coins->AddInstances(Shown, false, true);
	}
}

int32 ADNISellChute::ValueOf(const APawn* Player) const
{
	const UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	int32 Value = 0;
	for (int32 i = 0; Bag && i < UDNIInventoryComponent::TotalSlots; ++i)
	{
		const FDNIStack& Slot = Bag->GetSlot(i);
		const FDNIItemDef* Def = Slot.IsEmpty() ? nullptr : DNIItems::Find(Slot.Item);
		if (Def && Def->Kind == EDNIItemKind::Produce && Def->SellPrice > 0)
		{
			Value += Def->SellPrice * Slot.Count;
		}
	}
	return Value;
}

FText ADNISellChute::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const int32 Value = ValueOf(Player);
	return Value > 0 ? FText::Format(LOCTEXT("SellAll", "Sell your produce (+{0} coins)"), Value) : LOCTEXT("Nothing", "Sell Chute: drop produce in here for coins");
}

void ADNISellChute::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (SellAll(Player) <= 0)
	{
		DNIFactoryArt::Play(this, TEXT("Build.Deny"), GetActorLocation());
	}
}

int32 ADNISellChute::SellAll(APawn* Player)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag)
	{
		return 0;
	}
	TMap<FName, int32> Kinds;
	for (int32 i = 0; i < UDNIInventoryComponent::TotalSlots; ++i)
	{
		const FDNIStack& Slot = Bag->GetSlot(i);
		const FDNIItemDef* Def = Slot.IsEmpty() ? nullptr : DNIItems::Find(Slot.Item);
		if (Def && Def->Kind == EDNIItemKind::Produce && Def->SellPrice > 0)
		{
			Kinds.FindOrAdd(Slot.Item) += Slot.Count;
		}
	}
	int32 Total = 0;
	for (const TPair<FName, int32>& Kind : Kinds)
	{
		if (Bag->Remove(Kind.Key, Kind.Value))
		{
			Sell(Kind.Key, Kind.Value, false, Player->GetActorLocation());
			Total += DNIItems::Find(Kind.Key)->SellPrice * Kind.Value;
		}
	}
	if (Total > 0)
	{
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->Notify(FText::Format(LOCTEXT("Sold", "Sold for {0} coins"), Total));
		}
	}
	return Total;
}

#undef LOCTEXT_NAMESPACE
