#include "Factory/DNIProduceLift.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout2.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropPlant.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBeltItems.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIFootbridge.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DNILift"

namespace
{
	constexpr double HalfWidth = 100.0;
	constexpr double FrameHeight = 330.0;
	constexpr double CageFloor = 46.0;          // where the cage rests, so its load shows above the counter
	constexpr double RailLength = 400.0;
	constexpr int32 GoodsShown = 6;
	constexpr int32 LoadShown = 30;
	constexpr int32 MaxWaiting = 400;

	constexpr float AtTopSeconds = 1.1f;
	constexpr float BuyDelay = 1.2f;            // a moment to buy a second thing for the same trip
	constexpr float SellDelay = 1.6f;
	constexpr int32 BeltLoad = 10;              // a belt fills the cage this far before it goes up

	// Middle of things on the front counter, matching Art/factory/factory.py.
	const FVector BellAt(62.0, 82.0, 84.0);
	const FVector TrayAt(-48.0, 82.0, 84.0);
	const FVector NoteAt(18.0, 82.0, 86.0);
	const FVector WheelAt(0.0, -92.0, 285.0);

	UDNIInventoryComponent* BagOf(const APawn* Player)
	{
		return Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}

	void SaveStacks(FArchive& Ar, TArray<FDNIStack>& List)
	{
		int32 Num = List.Num();
		Ar << Num;
		if (Ar.IsLoading())
		{
			List.Reset();
		}
		for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
		{
			FDNIStack Stack = Ar.IsLoading() ? FDNIStack() : List[i];
			Ar << Stack.Item << Stack.Count;
			if (Ar.IsLoading() && Stack.Count > 0 && DNIItems::Find(Stack.Item))
			{
				List.Add(Stack);
			}
		}
	}

	int32 Sum(const TArray<FDNIStack>& List, FName Item = NAME_None)
	{
		int32 Total = 0;
		for (const FDNIStack& Stack : List)
		{
			Total += Item.IsNone() || Stack.Item == Item ? Stack.Count : 0;
		}
		return Total;
	}

	FVector LoadPlace(int32 Index)
	{
		const int32 Layer = Index / 12;
		const int32 Slot = Index % 12;
		return FVector((Slot % 4 - 1.5) * 19.0 + FMath::Sin(Index * 3.1) * 3.0, (Slot / 4 - 1.0) * 19.0 + FMath::Cos(Index * 4.3) * 3.0, 4.0 + Layer * 13.0);
	}
}

ADNIProduceLift::ADNIProduceLift()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);

	const auto Part = [this](const TCHAR* Name, USceneComponent* Parent, bool bCollides)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(Parent);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCollisionProfileName(bCollides ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
		Made->SetCanEverAffectNavigation(false);
		return Made;
	};
	Tower = Part(TEXT("Tower"), Root, true);
	Cage = Part(TEXT("Cage"), Root, true);
	Gate = Part(TEXT("Gate"), Root, false);
	Wheel = Part(TEXT("Wheel"), Root, false);
	Tray = Part(TEXT("Tray"), Root, true);
	Bell = Part(TEXT("Bell"), Root, true);
	ChuteLeft = Part(TEXT("ChuteLeft"), Root, true);
	ChuteRight = Part(TEXT("ChuteRight"), Root, true);
	for (int32 i = 0; i < GoodsShown; ++i)
	{
		UStaticMeshComponent* Parcel = Part(*FString::Printf(TEXT("Goods%d"), i), Cage, true);
		// Seen and pressed, but never in anyone's way.
		Parcel->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Parcel->SetVisibility(false);
		Goods.Add(Parcel);
	}

	Rails = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rails"));
	Rails->SetupAttachment(Root);
	Rails->SetMobility(EComponentMobility::Movable);
	Rails->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Load = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Load"));
	Load->SetupAttachment(Cage);
	Load->SetMobility(EComponentMobility::Movable);
	Load->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Guard = CreateDefaultSubobject<UBoxComponent>(TEXT("Guard"));
	Guard->SetupAttachment(Root);
	Guard->SetBoxExtent(FVector(HalfWidth - 2.0, HalfWidth - 2.0, 400.0));
	Guard->SetRelativeLocation(FVector(0.0, 0.0, 400.0));
	Guard->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Guard->SetCollisionObjectType(ECC_WorldDynamic);
	Guard->SetCollisionResponseToAllChannels(ECR_Ignore);
	Guard->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Guard->SetCanEverAffectNavigation(false);

	Rattle = CreateDefaultSubobject<UAudioComponent>(TEXT("Rattle"));
	Rattle->SetupAttachment(Cage);
	Rattle->bAutoActivate = false;
	Rattle->bOverrideAttenuation = true;
	Rattle->AttenuationOverrides.FalloffDistance = 3500.f;
	Rattle->AttenuationOverrides.AttenuationShapeExtents = FVector(250.0);
}

ADNIProduceLift* ADNIProduceLift::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ADNIProduceLift> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADNIProduceLift::BeginPlay()
{
	SetActorLocationAndRotation(DNICavern::Lift, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);

	using DNIFactoryArt::Dress;
	Cage->SetRelativeLocation(FVector(0.0, -14.0, CageFloor));
	Bell->SetRelativeLocation(BellAt);
	Tray->SetRelativeLocation(TrayAt);
	Wheel->SetRelativeLocation(WheelAt);
	Gate->SetRelativeLocation(FVector(0.0, 60.0, CageFloor));
	ChuteLeft->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));     // the mesh is made for the +X side
	Dress(Tower, TEXT("SM_Fac_LiftBase"), FVector(196.0, 34.0, 82.0), FVector(0.0, 82.0, 41.0));
	Dress(Cage, TEXT("SM_Fac_LiftCage"), FVector(130.0, 110.0, 8.0), FVector(0.0, 0.0, -4.0));
	Dress(Bell, TEXT("SM_Fac_LiftBell"), FVector(18.0, 18.0, 18.0), FVector(0.0, 0.0, 9.0), TEXT("Sphere"));
	Dress(Tray, TEXT("SM_Fac_LiftTray"), FVector(60.0, 30.0, 8.0), FVector(0.0, 0.0, 4.0));
	Dress(Gate, TEXT("SM_Fac_LiftGate"), FVector(130.0, 4.0, 10.0), FVector(0.0, 0.0, 40.0));
	Dress(Wheel, TEXT("SM_Fac_LiftWheel"), FVector(60.0, 10.0, 60.0), FVector::ZeroVector);
	Dress(ChuteLeft, TEXT("SM_Fac_LiftChute"), FVector(20.0, 190.0, 40.0), FVector(-90.0, 0.0, 30.0));
	Dress(ChuteRight, TEXT("SM_Fac_LiftChute"), FVector(20.0, 190.0, 40.0), FVector(90.0, 0.0, 30.0));
	DNIFactoryArt::DressFruit(Load);

	// The way up ends somewhere inside the rock, wherever that is.
	FHitResult Roof;
	const FVector Foot = GetActorLocation();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DNILiftRoof), true, this);
	TopZ = 2400.f;
	if (GetWorld()->LineTraceSingleByObjectType(Roof, Foot + FVector(0.0, 0.0, FrameHeight + 50.0), Foot + FVector(0.0, 0.0, 4000.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		TopZ = static_cast<float>(FMath::Clamp(Roof.ImpactPoint.Z - Foot.Z + 220.0, 700.0, 3600.0));
	}
	if (UStaticMesh* Rail = DNIFactoryArt::Mesh(TEXT("SM_Fac_LiftRail")))
	{
		Rails->SetStaticMesh(Rail);
		for (double Z = FrameHeight; Z < TopZ + 50.0; Z += RailLength)
		{
			Rails->AddInstance(FTransform(FVector(0.0, 0.0, Z)));
		}
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/S_Fac_LiftLoop.S_Fac_LiftLoop"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Rattle->SetSound(Sound);
	}
	if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
	{
		Factory->Add(this);
	}
	ShowGoods();
	Super::BeginPlay();
}

FBox ADNIProduceLift::GetKeepOut() const
{
	return FBox::BuildAABB(GetActorLocation() + FVector(0.0, 0.0, 200.0), FVector(HalfWidth, HalfWidth, 200.0));
}

FVector ADNIProduceLift::GetNotePoint() const
{
	return GetActorTransform().TransformPosition(NoteAt);
}

void ADNIProduceLift::Put(TArray<FDNIStack>& List, FName Item, int32 Count)
{
	if (Count <= 0)
	{
		return;
	}
	if (FDNIStack* Stack = List.FindByPredicate([Item](const FDNIStack& S) { return S.Item == Item; }))
	{
		Stack->Count += Count;
		return;
	}
	FDNIStack& Stack = List.AddDefaulted_GetRef();
	Stack.Item = Item;
	Stack.Count = Count;
}

// ---------------------------------------------------------------- selling

void ADNIProduceLift::Credit(FName Item, int32 Count, bool bByBelt)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (!Def || !Farm || Count <= 0)
	{
		return;
	}
	const int32 Money = Def->SellPrice * Count;
	Farm->AddMoney(Money);
	Farm->Count(FName(*FString::Printf(TEXT("Sold.%s"), *Item.ToString())), Count);
	if (bByBelt)
	{
		Farm->Count(FName(*FString::Printf(TEXT("SoldByBelt.%s"), *Item.ToString())), Count);
	}
	Farm->Reach(DNIMilestones::FirstSale);
	OnSold.Broadcast(Item, Count, Money, bByBelt);
}

int32 ADNIProduceLift::Sell(APawn* Player, FName Item, int32 Count)
{
	UDNIInventoryComponent* Bag = BagOf(Player);
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Bag || !Def || Def->SellPrice <= 0)
	{
		return 0;
	}
	const int32 Sold = FMath::Min(Count, Bag->CountOf(Item));
	if (Sold <= 0 || !Bag->Remove(Item, Sold))
	{
		return 0;
	}
	if (Item == DNIItems::Tomato)
	{
		AddLoad(Sold, Player->GetPawnViewLocation() + Player->GetActorForwardVector() * 35.0 - FVector(0.0, 0.0, 32.0));
	}
	BellSwing = 1.f;
	DNIFactoryArt::Play(this, TEXT("S_Fac_Bell"), Bell->GetComponentLocation(), 0.8f);
	DNIFactoryArt::Play(this, TEXT("S_Fac_Coins"), Tray->GetComponentLocation(), 0.7f, FMath::FRandRange(0.96f, 1.04f));
	if (Phase == EDNILiftPhase::Waiting && InCage.IsEmpty())
	{
		WantTrip = SellDelay;
	}
	Credit(Item, Sold, false);
	return Sold;
}

int32 ADNIProduceLift::SellAll(APawn* Player)
{
	int32 Total = 0;
	for (const FDNIItemDef& Def : DNIItems::All())
	{
		if (Def.SellPrice > 0)
		{
			Total += Sell(Player, Def.Id, MAX_int32);
		}
	}
	return Total;
}

void ADNIProduceLift::AddLoad(int32 Count, const FVector& From)
{
	// What was sold lies in the cage until the village has it. Only for show: the money is already paid.
	if (Phase != EDNILiftPhase::Waiting || Height > 0.f)
	{
		return;
	}
	ADNIBeltItems* Items = GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->GetItems();
	for (int32 i = 0; i < Count && Load->GetInstanceCount() < LoadShown; ++i)
	{
		const FVector At = LoadPlace(Load->GetInstanceCount());
		Load->AddInstance(DNIFactoryArt::FruitAt(At, FQuat(FVector::RightVector, FMath::Sin(i * 2.3) * 0.5)));
		if (Items && i < 14)
		{
			Items->Hop(From + FMath::VRand() * 9.0, Cage->GetComponentTransform().TransformPosition(At), 0.42f, i * 0.04f);
		}
	}
}

bool ADNIProduceLift::TakesFrom(const FIntPoint& FromCell, const FIntPoint& ToCell, double Z) const
{
	const FIntPoint Low = UDNIBuildSubsystem::CellOf(GetActorLocation() - FVector(HalfWidth - 1.0, HalfWidth - 1.0, 0.0));
	const bool bInside = ToCell.X >= Low.X && ToCell.X <= Low.X + 1 && ToCell.Y >= Low.Y && ToCell.Y <= Low.Y + 1;
	// Chutes are in the two sides; the front belongs to people.
	return bInside && FromCell.Y == ToCell.Y && FMath::Abs(GetActorLocation().Z - Z) < 70.0;
}

bool ADNIProduceLift::CanTake(FName Item) const
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	return Def && Def->SellPrice > 0;
}

void ADNIProduceLift::Take(FName Item, const FVector& At)
{
	const bool bRight = At.X > GetActorLocation().X;
	ChuteKick[bRight ? 1 : 0] = 1.f;
	if (Phase == EDNILiftPhase::Waiting && Load->GetInstanceCount() < LoadShown)
	{
		AddLoad(1, At);
	}
	else if (ADNIBeltItems* Items = GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->GetItems())
	{
		Items->Hop(At, FVector(GetActorLocation().X + (bRight ? 55.0 : -55.0), At.Y, GetActorLocation().Z + 12.0), 0.35f);
	}
	DNIFactoryArt::Play(this, TEXT("S_Fac_Bell"), At, 0.45f, FMath::FRandRange(1.15f, 1.3f));
	if (++BeltSoldSinceTrip >= BeltLoad && Phase == EDNILiftPhase::Waiting && InCage.IsEmpty() && WantTrip < 0.f)
	{
		WantTrip = SellDelay;
	}
	Credit(Item, 1, true);
}

// ---------------------------------------------------------------- buying

bool ADNIProduceLift::CanBuy(const APawn* Player, FName Item, int32 Count, FText& OutWhyNot) const
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	const UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (!Def || !Farm || !Farm->IsForSale(*Def) || Count < 1 || Count > MaxWaiting)
	{
		OutWhyNot = LOCTEXT("NotForSale", "Not for sale yet");
		return false;
	}
	if (Def->Kind == EDNIItemKind::Upgrade)
	{
		const ADNIFootbridge* Bridge = Item == DNIItems::Footbridge ? ADNIFootbridge::Get(this) : nullptr;
		if (!Bridge || Count != 1)
		{
			OutWhyNot = LOCTEXT("NotForSale", "Not for sale yet");
			return false;
		}
		if (Bridge->IsBought())
		{
			OutWhyNot = LOCTEXT("Owned", "Already built");
			return false;
		}
	}
	else if (Sum(Ordered) + Sum(InCage) + Count > MaxWaiting)
	{
		OutWhyNot = LOCTEXT("LiftFull", "The lift is full. Collect what is there first");
		return false;
	}
	if (Farm->GetMoney() < Def->Price * Count)
	{
		OutWhyNot = FText::Format(LOCTEXT("Money", "{0} short"), Def->Price * Count - Farm->GetMoney());
		return false;
	}
	OutWhyNot = FText::GetEmpty();
	return true;
}

bool ADNIProduceLift::Buy(APawn* Player, FName Item, int32 Count, FText& OutWhyNot)
{
	UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	if (!CanBuy(Player, Item, Count, OutWhyNot))
	{
		return false;
	}
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Farm->Spend(Def->Price * Count))
	{
		return false;
	}
	Farm->Count(FName(*FString::Printf(TEXT("Bought.%s"), *Item.ToString())), Count);
	if (Def->Kind == EDNIItemKind::Upgrade)
	{
		ADNIFootbridge::Get(this)->Open();
	}
	else
	{
		Put(Ordered, Item, Count);
		if (Phase == EDNILiftPhase::Waiting)
		{
			WantTrip = BuyDelay;
		}
	}
	BellSwing = 1.f;
	DNIFactoryArt::Play(this, TEXT("S_Fac_Bell"), Bell->GetComponentLocation(), 0.7f, 0.9f);
	OnBought.Broadcast(Item, Count);
	return true;
}

TArray<FDNIStack> ADNIProduceLift::GetOnTheWay() const
{
	TArray<FDNIStack> All = InCage;
	for (const FDNIStack& Stack : Ordered)
	{
		Put(All, Stack.Item, Stack.Count);
	}
	return All;
}

int32 ADNIProduceLift::Collect(APawn* Player)
{
	UDNIInventoryComponent* Bag = BagOf(Player);
	if (!Bag || Phase != EDNILiftPhase::Waiting)
	{
		return 0;
	}
	int32 Total = 0;
	for (int32 i = InCage.Num() - 1; i >= 0; --i)
	{
		const int32 Took = Bag->Add(InCage[i].Item, InCage[i].Count);
		Total += Took;
		InCage[i].Count -= Took;
		if (InCage[i].Count <= 0)
		{
			InCage.RemoveAt(i);
		}
	}
	if (Total > 0)
	{
		DNIFactoryArt::Play(this, TEXT("S_Fac_PickUp"), Cage->GetComponentLocation(), 0.8f);
		ShowGoods();
	}
	else if (ADNIHUD* HUD = InCage.IsEmpty() ? nullptr : ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
	return Total;
}

// ---------------------------------------------------------------- the player

FText ADNIProduceLift::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIInventoryComponent* Bag = BagOf(Player);
	if (Phase == EDNILiftPhase::Waiting && !InCage.IsEmpty() && Part != Bell)
	{
		return LOCTEXT("Collect", "Take the delivery");
	}
	const int32 Tomatoes = Bag ? Bag->CountOf(DNIItems::Tomato) : 0;
	if (Part == Tray && Tomatoes > 0)
	{
		return FText::Format(LOCTEXT("SellAll", "Sell {0} {0}|plural(one=tomato,other=tomatoes)"), Tomatoes);
	}
	return LOCTEXT("Shop", "Trade with the village");
}

void ADNIProduceLift::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (Phase == EDNILiftPhase::Waiting && !InCage.IsEmpty() && Part != Bell)
	{
		Collect(Player);
		return;
	}
	if (Part == Tray && SellAll(Player) > 0)
	{
		return;
	}
	BellSwing = 1.f;
	DNIFactoryArt::Play(this, TEXT("S_Fac_Bell"), Bell->GetComponentLocation(), 0.5f);
	if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->OpenShop(this);
	}
}

// ---------------------------------------------------------------- machinery

void ADNIProduceLift::ShowGoods()
{
	static const FVector Places[GoodsShown] = {
		{ -38.0, -22.0, 2.0 }, { 2.0, -26.0, 2.0 }, { 40.0, -20.0, 2.0 }, { -22.0, 20.0, 2.0 }, { 22.0, 22.0, 2.0 }, { -14.0, -24.0, 34.0 } };
	int32 Shown = 0;
	// One parcel of each kind first, then repeats for bigger orders.
	for (int32 Round = 0; Round < GoodsShown && Shown < GoodsShown; ++Round)
	{
		for (const FDNIStack& Stack : InCage)
		{
			if (Shown >= GoodsShown || Stack.Count <= Round * 5)
			{
				continue;
			}
			UStaticMeshComponent* Parcel = Goods[Shown];
			const bool bSeeds = Stack.Item == DNIItems::TomatoSeed;
			Parcel->SetRelativeTransform(FTransform(FRotator(0.0, Shown * 37.0 - 40.0, 0.0), Places[Shown]));
			DNIFactoryArt::Dress(Parcel, bSeeds ? TEXT("SM_Fac_SeedSack") : TEXT("SM_Fac_Parcel"),
				bSeeds ? FVector(20.0, 16.0, 26.0) : FVector(34.0, 30.0, 30.0), FVector(0.0, 0.0, bSeeds ? 13.0 : 15.0));
			Parcel->SetVisibility(true);
			Parcel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			++Shown;
		}
	}
	for (; Shown < GoodsShown; ++Shown)
	{
		Goods[Shown]->SetVisibility(false);
		Goods[Shown]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ADNIProduceLift::SetPhase(EDNILiftPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.f;
	switch (Phase)
	{
	case EDNILiftPhase::GoingUp:
		WantTrip = -1.f;
		BeltSoldSinceTrip = 0;
		DNIFactoryArt::Play(this, TEXT("S_Fac_Clank"), Cage->GetComponentLocation(), 0.9f);
		break;
	case EDNILiftPhase::AtTop:
		Load->ClearInstances();
		for (const FDNIStack& Stack : Ordered)
		{
			Put(InCage, Stack.Item, Stack.Count);
		}
		Ordered.Reset();
		ShowGoods();
		break;
	case EDNILiftPhase::ComingDown:
		break;
	case EDNILiftPhase::Waiting:
		Landing = 1.f;
		DNIFactoryArt::Play(this, TEXT("S_Fac_Clank"), Cage->GetComponentLocation(), 1.f, 0.85f);
		if (!InCage.IsEmpty())
		{
			BellSwing = 1.f;
			DNIFactoryArt::Play(this, TEXT("S_Fac_Bell"), Bell->GetComponentLocation(), 0.9f, 1.1f);
			OnArrived.Broadcast();
		}
		if (!Ordered.IsEmpty())
		{
			WantTrip = BuyDelay;      // bought while the cage was already on its way down
		}
		break;
	}
}

void ADNIProduceLift::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float TravelSeconds = 1.2f + TopZ / 900.f;
	PhaseTime += DeltaTime;
	const float Along = FMath::Clamp(PhaseTime / TravelSeconds, 0.f, 1.f);
	const float WasHeight = Height;
	switch (Phase)
	{
	case EDNILiftPhase::Waiting:
		Height = 0.f;
		if (WantTrip >= 0.f)
		{
			WantTrip -= DeltaTime;
			if (WantTrip < 0.f)
			{
				SetPhase(EDNILiftPhase::GoingUp);
			}
		}
		break;
	case EDNILiftPhase::GoingUp:
		Height = Along * Along * (1.6f - 0.6f * Along);
		if (Along >= 1.f)
		{
			SetPhase(EDNILiftPhase::AtTop);
		}
		break;
	case EDNILiftPhase::AtTop:
		Height = 1.f;
		if (PhaseTime >= AtTopSeconds)
		{
			SetPhase(EDNILiftPhase::ComingDown);
		}
		break;
	case EDNILiftPhase::ComingDown:
		Height = FMath::Pow(1.f - Along, 1.5f);
		if (Along >= 1.f)
		{
			Height = 0.f;
			SetPhase(EDNILiftPhase::Waiting);
		}
		break;
	}

	// The cage shakes while it runs and settles with a bounce.
	const bool bMoving = Phase == EDNILiftPhase::GoingUp || Phase == EDNILiftPhase::ComingDown;
	const double Time = GetWorld()->GetTimeSeconds();
	Landing = FMath::Max(0.f, Landing - DeltaTime * 2.2f);
	const double Bounce = FMath::Abs(FMath::Sin(Landing * UE_DOUBLE_PI * 2.0)) * Landing * Landing * 6.0;
	const double Shake = bMoving ? 1.0 : Landing * Landing * 0.5;
	Cage->SetRelativeLocation(FVector(FMath::Sin(Time * 37.0) * Shake * 0.7, -14.0 + FMath::Cos(Time * 31.0) * Shake * 0.5, CageFloor + Height * TopZ + Bounce));
	Cage->SetRelativeRotation(FRotator(FMath::Sin(Time * 23.0) * Shake * 0.5, 0.0, FMath::Cos(Time * 29.0) * Shake * 0.6));
	// Out of sight is inside the rock.
	Cage->SetVisibility(Height < 0.985f, false);
	Load->SetVisibility(Height < 0.985f);
	for (int32 i = 0; i < Goods.Num(); ++i)
	{
		const bool bUsed = Goods[i]->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
		Goods[i]->SetVisibility(bUsed && Height < 0.985f);
	}

	WheelAngle = FMath::Fmod(WheelAngle + (Height - WasHeight) * TopZ * 1.9f, 360.f);
	Wheel->SetRelativeRotation(FRotator(WheelAngle, 0.0, 0.0));
	GateOpen = FMath::FInterpTo(GateOpen, Phase == EDNILiftPhase::Waiting && Landing < 0.4f ? 1.f : 0.f, DeltaTime, 7.f);
	Gate->SetRelativeLocation(FVector(0.0, 60.0, CageFloor + GateOpen * 118.0));
	BellSwing = FMath::Max(0.f, BellSwing - DeltaTime * 0.9f);
	Bell->SetRelativeRotation(FRotator(0.0, 0.0, FMath::Sin(Time * 26.0) * BellSwing * BellSwing * 16.0));
	for (int32 i = 0; i < 2; ++i)
	{
		ChuteKick[i] = FMath::Max(0.f, ChuteKick[i] - DeltaTime * 4.f);
		(i ? ChuteRight : ChuteLeft)->SetRelativeScale3D(
			DNIFactoryArt::Mesh(TEXT("SM_Fac_LiftChute")) ? FVector(1.0 + ChuteKick[i] * 0.04, 1.0, 1.0 - ChuteKick[i] * 0.05) : (i ? ChuteRight : ChuteLeft)->GetRelativeScale3D());
	}

	if (bMoving != Rattle->IsPlaying() && Rattle->GetSound())
	{
		bMoving ? Rattle->FadeIn(0.12f, 0.8f) : Rattle->FadeOut(0.15f, 0.f);
	}

	CharityCheck += DeltaTime;
	if (CharityCheck > 1.f)
	{
		CharityCheck = 0.f;
		CheckCharity();
	}
}

void ADNIProduceLift::CheckCharity()
{
	// The farm is out of moves when nothing grows, nothing can be planted, nothing can be sold and nothing can be bought.
	const FName Seed = DNIItems::TomatoSeed;
	const FName Fruit = DNIItems::Tomato;
	const UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>();
	const ADNIHUD* HUD = ADNIHUD::Get(this);
	const FDNIItemDef* SeedDef = DNIItems::Find(Seed);
	bool bHope = !Farm || !SeedDef || Farm->GetMoney() >= SeedDef->Price || (HUD && HUD->IsInMainMenu())
		|| Sum(Ordered, Seed) + Sum(InCage, Seed) > 0
		|| ADNICropPlant::AnyPlanted(GetWorld())
		|| GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->CountOnBelts(Fruit) > 0;
	bool bAnybody = false;
	for (TActorIterator<APawn> It(GetWorld()); It && !bHope; ++It)
	{
		if (const UDNIInventoryComponent* Bag = BagOf(*It))
		{
			bAnybody = true;
			bHope = Bag->CountOf(Seed) > 0 || Bag->CountOf(Fruit) > 0;
		}
	}
	for (TActorIterator<ADNIBuildable> It(GetWorld()); It && !bHope; ++It)
	{
		TArray<FDNIStack> Inside;
		It->GetContents(Inside);
		bHope = Sum(Inside, Fruit) > 0;
	}
	if (bHope || !bAnybody)
	{
		CharityDry = 0.f;
		return;
	}
	CharityDry += 1.f;
	if (CharityDry >= 4.f)
	{
		CharityDry = 0.f;
		Put(Ordered, Seed, 3);
		if (Phase == EDNILiftPhase::Waiting)
		{
			WantTrip = BuyDelay;
		}
		OnCharity.Broadcast();
	}
}

void ADNIProduceLift::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	uint8 SavedPhase = static_cast<uint8>(Phase);
	Ar << Version << SavedPhase << PhaseTime << WantTrip;
	SaveStacks(Ar, Ordered);
	SaveStacks(Ar, InCage);
	if (Ar.IsLoading())
	{
		Phase = static_cast<EDNILiftPhase>(FMath::Min<uint8>(SavedPhase, static_cast<uint8>(EDNILiftPhase::ComingDown)));
		if (Phase == EDNILiftPhase::Waiting && !Ordered.IsEmpty() && WantTrip < 0.f)
		{
			WantTrip = BuyDelay;
		}
		Load->ClearInstances();
		CharityDry = 0.f;
		ShowGoods();
	}
}

#undef LOCTEXT_NAMESPACE
