#include "Story/DNIStorySubsystem.h"

#include "Core/DNIItemIds.h"
#include "Core/DNITypes.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Crops/DNICropPlant.h"
#include "EngineUtils.h"
#include "Factory/DNIPlacementComponent.h"
#include "Player/DNICharacter.h"
#include "Story/DNITutorial.h"
#include "Story/DNIValley.h"
#include "Story/DNIUpgrades.h"

#define LOCTEXT_NAMESPACE "DNIStory"

namespace
{
	/** Coins in the pocket at the very start: enough for the three tutorial beds and a little over. */
	// Beta 3: 45, so three beds (24) and the first nine tomatoes (54) pay for the Mirror (70) without waiting on a second picking.
	constexpr int32 StartCoins = 45;

	UDNIInventoryComponent* PlayerInventory(const UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	}

	FName FillKey(const FDNIStoryOrder& Order, int32 Line) { return FName(*FString::Printf(TEXT("%s:%s"), *Order.Id.ToString(), *Order.Lines[Line].Item.ToString())); }

	FName SoldCounter(FName Item) { return FName(*(TEXT("Sold.") + Item.ToString())); }

	FText LevelTitle(int32 Level)
	{
		switch (Level)
		{
		case 1: return LOCTEXT("Rep1", "Newcomer");
		case 2: return LOCTEXT("Rep2", "Known Face");
		case 3: return LOCTEXT("Rep3", "Trusted");
		case 4: return LOCTEXT("Rep4", "Regular");
		default: return LOCTEXT("Rep5", "Pillar of the Hollow");
		}
	}

	FName LevelMilestone(int32 Level)
	{
		switch (Level)
		{
		case 2: return DNIMilestones::Rep2;
		case 3: return DNIMilestones::Rep3;
		case 4: return DNIMilestones::Rep4;
		default: return DNIMilestones::Rep5;
		}
	}

	const FDNIStoryGoal* NthTutorialGoal(int32 N)
	{
		for (const FDNIStoryGoal& G : FDNIStoryData::Get().Goals)
		{
			if (G.bTutorial && N-- == 0)
			{
				return &G;
			}
		}
		return nullptr;
	}
}

UDNIStorySubsystem* UDNIStorySubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIStorySubsystem>() : nullptr;
}

UDNIFarmState* UDNIStorySubsystem::Farm() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr;
}

void UDNIStorySubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (UDNIFarmState* State = Farm())
	{
		FarmHandle = State->OnChanged.AddWeakLambda(this, [this] { if (!bRefreshing) { bDirty = true; } });
	}
}

void UDNIStorySubsystem::Deinitialize()
{
	if (UDNIFarmState* State = Farm())
	{
		State->OnChanged.Remove(FarmHandle);
	}
	Super::Deinitialize();
}

TStatId UDNIStorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIStorySubsystem, STATGROUP_Tickables);
}

void UDNIStorySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning)
	{
		return;
	}
	PlayTime += DeltaTime;
	if (GetDay() != LastDay)
	{
		LastDay = GetDay();  // the daily orders turn over
		bDirty = true;
		OnChanged.Broadcast();
	}
	// The lift has its own charity check (ADNIProduceLift::CheckCharity), so this one stays off to avoid a double gift.
	// CheckStuck(DeltaTime);
	if (IsTutorialActive())
	{
		StepSeconds += DeltaTime;
		Poll += DeltaTime;
		if (Poll >= 0.4f)
		{
			// Step tests that look at the world (seconds, beds in the box, beds lit) have no event to wait for.
			Poll = 0.f;
			bDirty = true;
		}
	}
	if (bDirty)
	{
		Refresh();
	}
	for (auto It = Waiting.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaTime;
		if (It.Value() <= 0.f)
		{
			const FName Id = It.Key();
			It.RemoveCurrent();
			Arrived.Add(Id);
			if (const FDNIStoryNote* Note = FDNIStoryData::Get().FindNote(Id))
			{
				OnNoteArrived.Broadcast(*Note);
			}
			OnChanged.Broadcast();
			bDirty = true;
		}
	}
}

int32 UDNIStorySubsystem::TestValue(const FDNIStoryTest& Test) const
{
	const UDNIFarmState* State = Farm();
	if (!State)
	{
		return 0;
	}
	if (Test.Kind == TEXT("milestone"))
	{
		return State->Has(Test.Name) ? 1 : 0;
	}
	if (Test.Kind == TEXT("count"))
	{
		return State->GetCounter(Test.Name);
	}
	if (Test.Kind == TEXT("money"))
	{
		return State->GetMoney();
	}
	if (Test.Kind == TEXT("read"))
	{
		return Read.Contains(Test.Name) ? 1 : 0;
	}
	if (Test.Kind == TEXT("has"))
	{
		const UDNIInventoryComponent* Bag = PlayerInventory(GetWorld());
		return Bag ? Bag->CountOf(Test.Name) : 0;
	}
	if (Test.Kind == TEXT("order"))
	{
		return OrdersDoneIds.Contains(Test.Name) ? 1 : 0;
	}
	if (Test.Kind == TEXT("rep"))
	{
		return GetReputationLevel();
	}
	if (Test.Kind == TEXT("wait"))
	{
		return FMath::FloorToInt(StepSeconds);
	}
	if (Test.Kind == TEXT("bedsinbox"))
	{
		const UDNITutorial* Tutorial = UDNITutorial::Get(this);
		return Tutorial ? Tutorial->CountBedsInBox() : 0;
	}
	if (Test.Kind == TEXT("bedsfed"))
	{
		const UDNITutorial* Tutorial = UDNITutorial::Get(this);
		return Tutorial ? Tutorial->CountFedBeds() : 0;
	}
	// What the player has in hand right now (FLOW, Beta 3): the card follows what is already true.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const ADNICharacter* Body = PC ? Cast<ADNICharacter>(PC->GetPawn()) : nullptr;
	if (Test.Kind == TEXT("canwater"))
	{
		return Body ? FMath::RoundToInt(100.f * Body->GetWaterFraction()) : 0;
	}
	if (Test.Kind == TEXT("infarm"))
	{
		// Down the entrance slope and on the hall floor (new games start at the top of the slope).
		return Body && Body->GetActorLocation().Z < 250.0 ? 1 : 0;
	}
	if (Test.Kind == TEXT("handlight"))
	{
		return Body && Body->GetHeldTool() == EDNIHeldTool::HandMirror ? FMath::RoundToInt(100.f * Body->GetHandMirrorLight()) : 0;
	}
	if (Test.Kind == TEXT("choosing"))
	{
		// The item picked in the Build menu, ghost in hand.
		const UDNIPlacementComponent* Placement = Body ? Body->GetPlacement() : nullptr;
		return Placement && Placement->IsPlacing() && Placement->GetChosen() == Test.Name ? 1 : 0;
	}
	if (Test.Kind == TEXT("holding"))
	{
		if (!Body)
		{
			return 0;
		}
		const EDNIHeldTool Tool = Body->GetHeldTool();
		return (Test.Name == TEXT("HandMirror") && Tool == EDNIHeldTool::HandMirror) || (Test.Name == TEXT("WateringCan") && Tool == EDNIHeldTool::WateringCan)
			|| (Test.Name == TEXT("Seed") && Tool == EDNIHeldTool::Seed) || (Test.Name == TEXT("Produce") && Tool == EDNIHeldTool::Produce) ? 1 : 0;
	}
	return 0;
}

bool UDNIStorySubsystem::Passes(const FDNIStoryTest& Test) const
{
	return Test.Kind.IsEmpty() || TestValue(Test) >= Test.AtLeast;
}

// ---------------------------------------------------------------- orders and reputation

bool UDNIStorySubsystem::OrderOpen(const FDNIStoryOrder& Order) const
{
	return !OrdersDoneIds.Contains(Order.Id) && Passes(Order.When);
}

void UDNIStorySubsystem::GetDailyOrders(TArray<const FDNIStoryOrder*>& Out) const
{
	TArray<const FDNIStoryOrder*> Eligible;
	for (const FDNIStoryOrder& Order : FDNIStoryData::Get().Orders)
	{
		if (Order.bDaily && OrderOpen(Order))
		{
			Eligible.Add(&Order);
		}
	}
	// A new window of the pool every day; orders a player has partly filled keep their progress when they come round again.
	const int32 Num = Eligible.Num();
	const int32 Take = FMath::Min(DailySlots, Num);
	for (int32 i = 0; i < Take; ++i)
	{
		Out.Add(Eligible[(GetDay() * DailySlots + i) % Num]);
	}
}

void UDNIStorySubsystem::GetOpenOrders(TArray<const FDNIStoryOrder*>& Out) const
{
	int32 Story = 0;
	for (const FDNIStoryOrder& Order : FDNIStoryData::Get().Orders)
	{
		if (Story >= MaxOpenOrders)
		{
			break;
		}
		if (!Order.bDaily && OrderOpen(Order))
		{
			Out.Add(&Order);
			++Story;
		}
	}
	GetDailyOrders(Out);
}

const FDNIStoryOrder* UDNIStorySubsystem::GetOrder() const
{
	TArray<const FDNIStoryOrder*> Open;
	GetOpenOrders(Open);
	return Open.IsEmpty() ? nullptr : Open[0];
}

const FDNIStoryOrder* UDNIStorySubsystem::GetNextOrder() const
{
	TArray<const FDNIStoryOrder*> Open;
	GetOpenOrders(Open);
	return Open.IsValidIndex(1) ? Open[1] : nullptr;
}

int32 UDNIStorySubsystem::GetLineProgress(const FDNIStoryOrder& Order, int32 LineIndex) const
{
	return Order.Lines.IsValidIndex(LineIndex) ? FMath::Clamp(OrderFill.FindRef(FillKey(Order, LineIndex)), 0, Order.Lines[LineIndex].Count) : 0;
}

bool UDNIStorySubsystem::LineFull(const FDNIStoryOrder& Order, int32 LineIndex) const
{
	return GetLineProgress(Order, LineIndex) >= Order.Lines[LineIndex].Count;
}

int32 UDNIStorySubsystem::GetOrderProgress(const FDNIStoryOrder& Order) const
{
	int32 Total = 0;
	for (int32 i = 0; i < Order.Lines.Num(); ++i)
	{
		Total += GetLineProgress(Order, i);
	}
	return Total;
}

float UDNIStorySubsystem::GetRushSecondsLeft(const FDNIStoryOrder& Order) const
{
	if (Order.RushSeconds <= 0.f)
	{
		return -1.f;
	}
	const float* Opened = OrderOpened.Find(Order.Id);
	return Opened ? FMath::Max(0.f, Order.RushSeconds - (PlayTime - *Opened)) : Order.RushSeconds;
}

int32 UDNIStorySubsystem::GetOrderProgress() const
{
	const FDNIStoryOrder* Order = GetOrder();
	return Order ? GetOrderProgress(*Order) : 0;
}

FText UDNIStorySubsystem::GetOrderProgressText(const FDNIStoryOrder& Order) const
{
	return FText::Format(LOCTEXT("OrderLine", "{0}: {1} of {2}"), Order.Short, GetOrderProgress(Order), Order.Count);
}

void UDNIStorySubsystem::SpreadSales()
{
	UDNIFarmState* State = Farm();
	if (!State)
	{
		return;
	}
	TArray<const FDNIStoryOrder*> Open;
	GetOpenOrders(Open);
	for (const FDNIStoryOrder* Order : Open)
	{
		if (!OrderOpened.Contains(Order->Id))
		{
			OrderOpened.Add(Order->Id, PlayTime);
		}
	}
	for (const FDNIItemDef& Def : DNIItems::All())
	{
		if (Def.Kind != EDNIItemKind::Produce)
		{
			continue;
		}
		const FName Item = Def.Id;
		const int32 Sold = State->GetCounter(SoldCounter(Item));
		int32& Seen = LastSold.FindOrAdd(Item);
		int32 Fresh = Sold - Seen;
		Seen = Sold;
		if (Fresh > 0)
		{
			// Coins taken at the chute, for "1000 coins sold" and the like. Order bonuses are not counted.
			State->Count(TEXT("Earned.Sales"), Fresh * Def.SellPrice);
		}
		// Open orders take what was sold, first pinned up first. Anything extra is just money.
		for (const FDNIStoryOrder* Order : Open)
		{
			for (int32 i = 0; i < Order->Lines.Num() && Fresh > 0; ++i)
			{
				if (Order->Lines[i].Item == Item)
				{
					int32& Fill = OrderFill.FindOrAdd(FillKey(*Order, i));
					const int32 Take = FMath::Min(Fresh, Order->Lines[i].Count - Fill);
					Fill += Take;
					Fresh -= Take;
				}
			}
		}
	}
}

void UDNIStorySubsystem::FinishOrder(const FDNIStoryOrder& Order)
{
	UDNIFarmState* State = Farm();
	if (!State)
	{
		return;
	}
	OrdersDoneIds.Add(Order.Id);
	State->Count(TEXT("Orders.Done"));
	State->AddMoney(Order.Money);
	if (Order.RushSeconds > 0.f && GetRushSecondsLeft(Order) > 0.f)
	{
		State->AddMoney(Order.RushBonus);
		State->Count(TEXT("Rush.Done"));
		OnRushBonus.Broadcast(Order, Order.RushBonus);
	}
	if (Order.GiftCount > 0)
	{
		UDNIInventoryComponent* Bag = PlayerInventory(GetWorld());
		const int32 Given = Bag ? Bag->Add(Order.GiftItem, Order.GiftCount) : 0;
		// A full bag must not eat the reward: pay for what did not fit.
		const FDNIItemDef* Def = DNIItems::Find(Order.GiftItem);
		if (Def && Given < Order.GiftCount)
		{
			State->AddMoney((Order.GiftCount - Given) * Def->Price);
		}
	}
	if (!Order.Milestone.IsNone())
	{
		State->Reach(Order.Milestone);
	}
	AddReputation(Order.Rep);
	bDirty = true;
	OnOrderDone.Broadcast(Order);
}

int32 UDNIStorySubsystem::GetReputation() const
{
	const UDNIFarmState* State = Farm();
	return State ? State->GetCounter(DNICounters::RepPoints) : 0;
}

int32 UDNIStorySubsystem::GetReputationLevel() const
{
	return DNIReputation::LevelFor(GetReputation());
}

FText UDNIStorySubsystem::GetReputationTitle(int32 Level) const
{
	return LevelTitle(Level > 0 ? Level : GetReputationLevel());
}

int32 UDNIStorySubsystem::GetNextLevelAt() const
{
	const int32 Level = GetReputationLevel();
	return Level >= DNIReputation::MaxLevel ? 0 : DNIReputation::Thresholds[Level];
}

float UDNIStorySubsystem::GetReputationFraction() const
{
	const int32 Level = GetReputationLevel();
	if (Level >= DNIReputation::MaxLevel)
	{
		return 1.f;
	}
	const int32 From = DNIReputation::Thresholds[Level - 1];
	const int32 To = DNIReputation::Thresholds[Level];
	return FMath::Clamp(static_cast<float>(GetReputation() - From) / FMath::Max(1, To - From), 0.f, 1.f);
}

FText UDNIStorySubsystem::GetUnlocksText(int32 Level) const
{
	TArray<FString> Names;
	const FName Milestone = LevelMilestone(Level);
	for (const FDNIItemDef& Def : DNIItems::All())
	{
		if (Def.Requires == Milestone && DNIItems::IsReleased(Def.Id))
		{
			Names.Add(Def.Name.ToString());
		}
	}
	const FText Upgrades = UDNIUpgrades::UnlockedAtLevel(Level);
	if (!Upgrades.IsEmpty())
	{
		Names.Add(Upgrades.ToString());
	}
	return FText::FromString(FString::Join(Names, TEXT(", ")));
}

void UDNIStorySubsystem::AddReputation(int32 Points)
{
	UDNIFarmState* State = Farm();
	if (!State || Points <= 0)
	{
		return;
	}
	State->Count(DNICounters::RepPoints, Points);
	OnReputationGain.Broadcast(Points, GetReputation());
	CheckReputation();
}

void UDNIStorySubsystem::CheckReputation()
{
	UDNIFarmState* State = Farm();
	if (!State)
	{
		return;
	}
	const int32 Level = GetReputationLevel();
	for (int32 L = 2; L <= Level; ++L)
	{
		if (!State->Has(LevelMilestone(L)))
		{
			State->Reach(LevelMilestone(L));
			OnReputationLevel.Broadcast(L, LevelTitle(L), GetUnlocksText(L));
		}
	}
}

void UDNIStorySubsystem::CheckAchievements()
{
	UDNIFarmState* State = Farm();
	if (!State)
	{
		return;
	}
	for (const FDNIStoryAchievement& A : FDNIStoryData::Get().Achievements)
	{
		if (!AchievementsPaid.Contains(A.Id) && Passes(A.When))
		{
			AchievementsPaid.Add(A.Id);
			State->AddMoney(A.Money);
			State->Count(TEXT("Achievements"));
			AddReputation(A.Rep);
			OnAchievement.Broadcast(A);
		}
	}
}

void UDNIStorySubsystem::CheckStuck(float DeltaTime)
{
	CharityCooldown = FMath::Max(0.f, CharityCooldown - DeltaTime);
	StuckTimer += DeltaTime;
	if (StuckTimer < 5.f || TutorialStep < 3)
	{
		return;
	}
	StuckTimer = 0.f;
	UDNIFarmState* State = Farm();
	UDNIInventoryComponent* Bag = PlayerInventory(GetWorld());
	if (!State || !Bag || CharityCooldown > 0.f || State->GetMoney() >= 2)
	{
		return;
	}
	// Dry: no seeds in the bag, no coins, nothing planted, nothing in the bag to sell.
	for (const FDNIItemDef& Def : DNIItems::All())
	{
		if ((Def.Kind == EDNIItemKind::Seed && Def.Id != DNIItems::Fertiliser || Def.Kind == EDNIItemKind::Produce) && Bag->CountOf(Def.Id) > 0)
		{
			return;
		}
	}
	for (TActorIterator<ADNICropPlant> It(GetWorld()); It; ++It)
	{
		if (It->IsPlanted())
		{
			return;
		}
	}
	if (Bag->Add(DNIItems::TomatoSeed, 3) > 0)
	{
		CharityCooldown = 120.f;
		State->Count(TEXT("Charity"));
		const FText* Line = FDNIStoryData::Get().Lines.Find(TEXT("charity"));
		OnCharity.Broadcast(Line ? *Line : LOCTEXT("Charity", "Dot has sent three seeds. No charge."));
	}
}

void UDNIStorySubsystem::PayGoal(const FDNIStoryGoal& Paid)
{
	if (Paid.Rep > 0 && !GoalsPaid.Contains(Paid.Id))
	{
		GoalsPaid.Add(Paid.Id);
		AddReputation(Paid.Rep);
	}
}

void UDNIStorySubsystem::GrantStart()
{
	UDNIFarmState* State = Farm();
	if (State && State->GetCounter(DNICounters::StartGranted) == 0)
	{
		State->Count(DNICounters::StartGranted);
		// VALLEY: the starter beds are already down, so no starting coins: the first coin is the first tomato sold.
		State->AddMoney(DNIValley::IsValley(this) ? 0 : StartCoins);
	}
}

// ---------------------------------------------------------------- the refresh

const FDNIStoryGoal* UDNIStorySubsystem::CurrentTutorialGoal() const
{
	return NthTutorialGoal(TutorialStep);
}

bool UDNIStorySubsystem::IsTutorialActive() const
{
	return CurrentTutorialGoal() != nullptr;
}

void UDNIStorySubsystem::Refresh()
{
	bDirty = false;
	bRefreshing = true;
	UDNIFarmState* State = Farm();

	GrantStart();
	SpreadSales();
	const FDNIStoryData& Data = FDNIStoryData::Get();
	for (const FDNIStoryOrder& Order : Data.Orders)
	{
		if (OrderOpen(Order) && GetOrderProgress(Order) >= Order.Count)
		{
			FinishOrder(Order);
		}
	}
	CheckReputation();
	CheckAchievements();

	// The first crop that is not a tomato.
	if (State && State->GetCounter(TEXT("NewCrop")) == 0)
	{
		for (const TCHAR* Crop : { TEXT("Planted.Carrot"), TEXT("Planted.Strawberry"), TEXT("Planted.Chili"), TEXT("Planted.Pumpkin"), TEXT("Planted.Glowcap") })
		{
			if (State->GetCounter(Crop) > 0)
			{
				State->Count(TEXT("NewCrop"));
				break;
			}
		}
	}

	for (const FDNIStoryNote& Note : Data.Notes)
	{
		if (!Arrived.Contains(Note.Id) && !Waiting.Contains(Note.Id) && Passes(Note.When))
		{
			if (Note.bOnBoard)
			{
				Arrived.Add(Note.Id);
			}
			else
			{
				Waiting.Add(Note.Id, FMath::Max(0.f, Note.Delay));
			}
		}
	}

	// The tutorial: strictly in order, never back.
	while (const FDNIStoryGoal* Step = CurrentTutorialGoal())
	{
		const bool bSkipped = !Step->Skip.Kind.IsEmpty() && Passes(Step->Skip);
		if (!Passes(Step->Done) && !bSkipped)
		{
			break;
		}
		PayGoal(*Step);
		++TutorialStep;
		StepSeconds = 0.f;
	}
	if (!CurrentTutorialGoal() && State && !State->Has(DNIMilestones::TutorialDone))
	{
		State->Reach(DNIMilestones::TutorialDone);
	}

	for (const FDNIStoryGoal& Candidate : Data.Goals)
	{
		if (!Candidate.bTutorial && Candidate.Rep > 0 && Passes(Candidate.When) && Passes(Candidate.Done))
		{
			PayGoal(Candidate);
		}
	}

	Listed.Reset();
	Goal = nullptr;
	if (const FDNIStoryGoal* Step = CurrentTutorialGoal())
	{
		Goal = Step;
	}
	else
	{
		for (const FDNIStoryGoal& Candidate : Data.Goals)
		{
			const bool bPast = !Candidate.Until.Kind.IsEmpty() && Passes(Candidate.Until);
			if (!Candidate.bTutorial && Passes(Candidate.When) && !Passes(Candidate.Done) && !bPast)
			{
				Listed.Add(&Candidate);
			}
		}
		Goal = Listed.IsEmpty() ? nullptr : Listed[0];
	}
	bRefreshing = false;
	OnChanged.Broadcast();
}

// ---------------------------------------------------------------- goals for the HUD

namespace
{
	FText Progress(const UDNIStorySubsystem& Story, const FDNIStoryTest& Done, int32 Value)
	{
		const bool bCounts = Done.Kind == TEXT("count") || Done.Kind == TEXT("bedsinbox") || Done.Kind == TEXT("bedsfed");
		if (!bCounts || Done.AtLeast <= 1)
		{
			return FText::GetEmpty();
		}
		return FText::Format(LOCTEXT("Progress", "{0} of {1}"), FMath::Min(Value, Done.AtLeast), Done.AtLeast);
	}
}

void UDNIStorySubsystem::GetGoals(TArray<FDNIGoalView>& Out, int32 Max) const
{
	if (const FDNIStoryGoal* Step = CurrentTutorialGoal())
	{
		FDNIGoalView& V = Out.AddDefaulted_GetRef();
		V.Text = Step->Text;
		V.Progress = Progress(*this, Step->Done, TestValue(Step->Done));
		V.bTutorial = true;
		V.Icon = Step->Icon;
		return;
	}
	for (const FDNIStoryGoal* G : Listed)
	{
		if (Out.Num() >= Max)
		{
			break;
		}
		FDNIGoalView& V = Out.AddDefaulted_GetRef();
		V.Text = G->Text;
		V.Progress = Progress(*this, G->Done, TestValue(G->Done));
		V.Icon = G->Icon;
	}
}

const FDNIStoryGoal::FAlt* UDNIStorySubsystem::CurrentAlt() const
{
	const FDNIStoryGoal* Step = CurrentTutorialGoal();
	if (!Step)
	{
		return nullptr;
	}
	for (const FDNIStoryGoal::FAlt& Alt : Step->Alts)
	{
		if (!Alt.When.Kind.IsEmpty() && Passes(Alt.When))
		{
			return &Alt;
		}
	}
	return nullptr;
}

FText UDNIStorySubsystem::GetTutorialPrompt() const
{
	const FDNIStoryGoal* Step = CurrentTutorialGoal();
	const FDNIStoryGoal::FAlt* Alt = CurrentAlt();
	return Alt && !Alt->Prompt.IsEmpty() ? Alt->Prompt : Step ? Step->Prompt : FText::GetEmpty();
}

FText UDNIStorySubsystem::GetTutorialKey() const
{
	const FDNIStoryGoal* Step = CurrentTutorialGoal();
	const FDNIStoryGoal::FAlt* Alt = CurrentAlt();
	// An alt's key is used as written, even empty: "step into the light" has no key to press.
	return Alt ? Alt->Key : Step ? Step->Key : FText::GetEmpty();
}

FName UDNIStorySubsystem::GetTutorialStepId() const
{
	const FDNIStoryGoal* Step = CurrentTutorialGoal();
	return Step ? Step->Id : NAME_None;
}

FName UDNIStorySubsystem::GetGuideId() const
{
	const FDNIStoryGoal* Step = CurrentTutorialGoal();
	return Step ? Step->Guide : NAME_None;
}

FText UDNIStorySubsystem::GetGoalProgress() const
{
	return Goal ? Progress(*this, Goal->Done, TestValue(Goal->Done)) : FText::GetEmpty();
}

void UDNIStorySubsystem::DebugSkipStep()
{
	if (CurrentTutorialGoal())
	{
		PayGoal(*CurrentTutorialGoal());
		++TutorialStep;
		StepSeconds = 0.f;
		bDirty = true;
	}
}

int32 UDNIStorySubsystem::RunTutorialSelfTest()
{
	UDNIFarmState* State = Farm();
	if (!State)
	{
		UE_LOG(LogDNI, Error, TEXT("TutorialSelfTest: no farm state"));
		return 1;
	}
	int32 Failures = 0;
	TutorialStep = 0;
	StepSeconds = 0.f;
	int32 Steps = 0;
	while (const FDNIStoryGoal* Step = CurrentTutorialGoal())
	{
		++Steps;
		const FName Id = Step->Id;
		const FDNIStoryTest& T = Step->Done;
		const int32 Before = TutorialStep;
		bool bDriven = true;
		if (T.Kind == TEXT("milestone"))
		{
			State->Reach(T.Name);
		}
		else if (T.Kind == TEXT("count"))
		{
			State->Count(T.Name, FMath::Max(1, T.AtLeast - State->GetCounter(T.Name)));
		}
		else if (T.Kind == TEXT("money"))
		{
			State->AddMoney(FMath::Max(0, T.AtLeast - State->GetMoney()));
		}
		else if (T.Kind == TEXT("wait"))
		{
			StepSeconds = float(T.AtLeast) + 1.f;
		}
		else if (T.Kind == TEXT("read"))
		{
			Read.Add(T.Name);
		}
		else
		{
			bDriven = false;  // needs real actors (beds in a box, fed beds, items in the bag)
		}
		Refresh();
		const bool bAdvanced = TutorialStep > Before;
		if (!bDriven)
		{
			UE_LOG(LogDNI, Display, TEXT("TutorialSelfTest: %s waits on '%s' (needs world actors, not driven here)"), *Id.ToString(), *T.Kind);
			DebugSkipStep();
		}
		else if (!bAdvanced)
		{
			UE_LOG(LogDNI, Error, TEXT("TutorialSelfTest FAIL: %s did not advance after %s:%s>=%d"), *Id.ToString(), *T.Kind, *T.Name.ToString(), T.AtLeast);
			++Failures;
			DebugSkipStep();
		}
		else
		{
			UE_LOG(LogDNI, Display, TEXT("TutorialSelfTest ok: %s advanced on %s:%s>=%d"), *Id.ToString(), *T.Kind, *T.Name.ToString(), T.AtLeast);
		}
	}
	Failures += UDNITutorial::CheckTargetCells(GetWorld());
	UE_LOG(LogDNI, Display, TEXT("TutorialSelfTest %s: %d steps, %d failures"), Failures ? TEXT("FAILED") : TEXT("PASSED"), Steps, Failures);
	return Failures;
}

void UDNIStorySubsystem::MarkRead(FName Note)
{
	if (!Read.Contains(Note))
	{
		Read.Add(Note);
		bDirty = true;
		OnChanged.Broadcast();
	}
}

int32 UDNIStorySubsystem::NumUnread() const
{
	int32 Num = 0;
	for (const FName Id : Arrived)
	{
		Num += Read.Contains(Id) ? 0 : 1;
	}
	return Num;
}

void UDNIStorySubsystem::SetAppearance(const FDNIAppearance& NewLook)
{
	Appearance = NewLook;
	OnAppearance.Broadcast();
}

void UDNIStorySubsystem::SaveState(FArchive& Ar)
{
	int32 Version = 3;
	Ar << Version << Arrived << Read << Waiting;
	if (Version < 2)
	{
		// Beta 1 save: one order at a time. The orders restart; the tutorial counts as finished.
		int32 OrdersDoneOld = 0;
		int32 OrderBaseOld = 0;
		Ar << OrdersDoneOld << OrderBaseOld;
		TutorialStep = 1000;
	}
	else if (Version < 3)
	{
		// v2 kept fills per order; the orders restart, the tutorial position stays.
		TMap<FName, int32> OldFill;
		Ar << OrdersDoneIds << OldFill << LastSold << TutorialStep << GoalsPaid;
	}
	else
	{
		Ar << OrdersDoneIds << OrderFill << LastSold << TutorialStep << GoalsPaid << OrderOpened << AchievementsPaid << PlayTime;
	}
	Appearance.SaveState(Ar);
	if (Ar.IsLoading())
	{
		// Notes renamed or cut since the save are dropped.
		const auto Gone = [](FName Id) { return !FDNIStoryData::Get().FindNote(Id); };
		Arrived.RemoveAll(Gone);
		for (auto It = Waiting.CreateIterator(); It; ++It)
		{
			if (Gone(It.Key()))
			{
				It.RemoveCurrent();
			}
		}
		StepSeconds = 0.f;
		bDirty = true;
		OnAppearance.Broadcast();
		OnChanged.Broadcast();
	}
}

// ---------------------------------------------------------------- testing aids

namespace
{
	/** dni.Story Status | Count <name> [n] | Reach <name> | Money <n> | Rep <points> | Step <id>: for pictures and the scripted playthrough. */
	FAutoConsoleCommandWithWorldAndArgs GDNIStory(TEXT("dni.Story"), TEXT("dni.Story Status | Count <name> [n] | Reach <name> | Money <n> | Rep <points> | Skip (finish the current tutorial step)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(World);
			UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
			if (!Story || !Farm || Args.IsEmpty())
			{
				return;
			}
			const FString Verb = Args[0].ToLower();
			if (Verb == TEXT("count") && Args.IsValidIndex(1))
			{
				Farm->Count(FName(*Args[1]), Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 1);
			}
			else if (Verb == TEXT("reach") && Args.IsValidIndex(1))
			{
				Farm->Reach(FName(*Args[1]));
			}
			else if (Verb == TEXT("money") && Args.IsValidIndex(1))
			{
				Farm->AddMoney(FCString::Atoi(*Args[1]));
			}
			else if (Verb == TEXT("rep") && Args.IsValidIndex(1))
			{
				Story->AddReputation(FCString::Atoi(*Args[1]));
			}
			else if (Verb == TEXT("skip"))
			{
				Story->DebugSkipStep();
			}
			TArray<FDNIGoalView> Goals;
			Story->GetGoals(Goals, 3);
			UE_LOG(LogDNI, Display, TEXT("Story: step=%s guide=%s tutorial=%d money=%d rep=%d level=%d orders=%d goal='%s'"),
				*Story->GetTutorialStepId().ToString(), *Story->GetGuideId().ToString(), Story->IsTutorialActive() ? 1 : 0, Farm->GetMoney(),
				Story->GetReputation(), Story->GetReputationLevel(), Story->NumOrdersDone(), Goals.IsEmpty() ? TEXT("") : *Goals[0].Text.ToString());
		}));
	FAutoConsoleCommandWithWorld GDNIStoryTest(TEXT("dni.Story.TutorialSelfTest"), TEXT("Drive every tutorial step through its counters; logs PASSED or FAILED."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(World))
			{
				Story->RunTutorialSelfTest();
			}
		}));
}

#undef LOCTEXT_NAMESPACE
