#include "Story/DNIUpgrades.h"

#include "Core/DNIItemIds.h"
#include "Engine/World.h"
#include "Story/DNIStoryData.h"

#define LOCTEXT_NAMESPACE "DNIUpgrades"

namespace
{
	struct FTier
	{
		FText Name;
		FText Blurb;
		int32 Price;
		int32 NeedsLevel;   // reputation level 1..5
		float Value;        // what the getter returns at this tier
	};

	struct FLadder
	{
		FName Id;
		FName Icon;
		TArray<FTier> Tiers;
		float BaseValue;
	};

	// THE UPGRADE TABLE. Prices: tools/econ_sim.py reads the lines marked "tier" with `--check`.
	const TArray<FLadder>& Ladders()
	{
		static const TArray<FLadder> L = {
			{ DNIUpgradeIds::MirrorTier, TEXT("MirrorTier"), {
				{ LOCTEXT("Silvered", "Silvered mirrors"), LOCTEXT("SilveredB", "Every mirror keeps 88% of the light (was 80%). Beds grow faster."), 150, 2, 0.88f },   // tier
				{ LOCTEXT("Polished", "Polished mirrors"), LOCTEXT("PolishedB", "Every mirror keeps 94% of the light."), 420, 4, 0.94f },                                // tier
				{ LOCTEXT("Sunglass", "Sunglass mirrors"), LOCTEXT("SunglassB", "Every mirror keeps 98% of the light. You can see your own face in it."), 1100, 5, 0.98f } }, // tier
			  0.80f },
			{ DNIUpgradeIds::BeamClarity, TEXT("BeamClarity"), {
				{ LOCTEXT("Clear1", "Clearer air"), LOCTEXT("Clear1B", "A swept cave: the beam loses 40% less light per metre."), 180, 3, 0.6f },        // tier
				{ LOCTEXT("Clear2", "Crystal clear"), LOCTEXT("Clear2B", "The beam loses 65% less light per metre. Long runs pay off."), 500, 5, 0.35f } },   // tier
			  1.0f },
			{ DNIUpgradeIds::CanSize, TEXT("WateringCan"), {
				{ LOCTEXT("Can1", "Bigger can"), LOCTEXT("Can1B", "Holds 9 waterings instead of 6. Fewer trips to the spring."), 60, 2, 9.f },             // tier
				{ LOCTEXT("Can2", "Large can"), LOCTEXT("Can2B", "Holds 14 waterings."), 150, 3, 14.f },                                                   // tier
				{ LOCTEXT("Can3", "Enormous can"), LOCTEXT("Can3B", "Holds 20 waterings. It is almost a bath."), 350, 4, 20.f } },                        // tier
			  6.f },
			{ DNIUpgradeIds::HarvesterSpeed, TEXT("Harvester"), {
				{ LOCTEXT("Harv1", "Oiled joints"), LOCTEXT("Harv1B", "Harvesters work 25% faster."), 140, 3, 1.25f },                                      // tier
				{ LOCTEXT("Harv2", "Sharper snips"), LOCTEXT("Harv2B", "Harvesters work 50% faster."), 320, 4, 1.5f },                                      // tier
				{ LOCTEXT("Harv3", "Springy wrists"), LOCTEXT("Harv3B", "Harvesters work 75% faster."), 650, 5, 1.75f } },                                  // tier
			  1.0f },
			{ DNIUpgradeIds::GeneratorEfficiency, TEXT("SolarGenerator"), {
				{ LOCTEXT("Gen1", "Better panels"), LOCTEXT("Gen1B", "Generators make 20% more power from the same light."), 160, 3, 1.2f },              // tier
				{ LOCTEXT("Gen2", "Blue-black cells"), LOCTEXT("Gen2B", "Generators make 40% more power."), 400, 4, 1.4f },                              // tier
				{ LOCTEXT("Gen3", "Mirror-backed cells"), LOCTEXT("Gen3B", "Generators make 60% more power."), 800, 5, 1.6f } },                          // tier
			  1.0f },
			{ DNIUpgradeIds::Fertiliser, TEXT("Fertiliser"), {
				{ LOCTEXT("Fert", "Compost heap"), LOCTEXT("FertB", "Unlocks fertiliser at the lift: +25% growth on a bed for 5 harvests."), 90, 3, 1.f } },    // tier
			  0.f },
			{ DNIUpgradeIds::WarmHome, TEXT("Lantern"), {
				{ LOCTEXT("Home1", "Lantern set"), LOCTEXT("Home1B", "Warm lanterns for the hut. Purely for the feeling."), 60, 2, 1.f },                // tier
				{ LOCTEXT("Home2", "Rug and curtains"), LOCTEXT("Home2B", "A proper rug and checked curtains for the hut."), 120, 3, 2.f },              // tier
				{ LOCTEXT("Home3", "Hearth glow"), LOCTEXT("Home3B", "The stove glows and the whole hut smells of toast."), 200, 4, 3.f } },            // tier
			  0.f },
			{ DNIUpgradeIds::BeltTier, TEXT("Conveyor"), {
				{ LOCTEXT("Belt1", "Greased rollers"), LOCTEXT("Belt1B", "Belts carry 25% faster."), 130, 3, 1.25f },                                      // tier
				{ LOCTEXT("Belt2", "Steel belts"), LOCTEXT("Belt2B", "Belts carry 50% faster and look the part."), 300, 4, 1.5f },                         // tier
				{ LOCTEXT("Belt3", "Racing belts"), LOCTEXT("Belt3B", "Belts carry twice as fast. Mind your tomatoes."), 600, 5, 2.f } },                  // tier
			  1.0f },
		};
		return L;
	}

	const FLadder* FindLadder(FName Id)
	{
		return Ladders().FindByPredicate([Id](const FLadder& L) { return L.Id == Id; });
	}

	FName CounterFor(FName Id) { return FName(*(TEXT("Upgrade.") + Id.ToString())); }

	FName LevelMilestone(int32 Level)
	{
		return Level == 2 ? DNIMilestones::Rep2 : Level == 3 ? DNIMilestones::Rep3 : Level == 4 ? DNIMilestones::Rep4 : DNIMilestones::Rep5;
	}

	FText LevelName(int32 Level)
	{
		switch (Level)
		{
		case 2: return LOCTEXT("L2", "Known Face");
		case 3: return LOCTEXT("L3", "Trusted");
		case 4: return LOCTEXT("L4", "Regular");
		default: return LOCTEXT("L5", "Pillar of the Hollow");
		}
	}
}

UDNIUpgrades* UDNIUpgrades::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIUpgrades>() : nullptr;
}

int32 UDNIUpgrades::GetTier(FName Id) const
{
	const UDNIFarmState* Farm = GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr;
	const FLadder* L = FindLadder(Id);
	return Farm && L ? FMath::Clamp(Farm->GetCounter(CounterFor(Id)), 0, L->Tiers.Num()) : 0;
}

namespace
{
	float ValueOf(const UDNIUpgrades& U, FName Id)
	{
		const FLadder* L = FindLadder(Id);
		const int32 Tier = U.GetTier(Id);
		return L && Tier > 0 ? L->Tiers[Tier - 1].Value : (L ? L->BaseValue : 0.f);
	}
}

float UDNIUpgrades::GetMirrorReflectivity() const { return ValueOf(*this, DNIUpgradeIds::MirrorTier); }
float UDNIUpgrades::GetBeamClarity() const { return ValueOf(*this, DNIUpgradeIds::BeamClarity); }
float UDNIUpgrades::GetBeltSpeed() const { return ValueOf(*this, DNIUpgradeIds::BeltTier); }
int32 UDNIUpgrades::GetCanWaterings() const { return FMath::RoundToInt(ValueOf(*this, DNIUpgradeIds::CanSize)); }
float UDNIUpgrades::GetHarvesterSpeed() const { return ValueOf(*this, DNIUpgradeIds::HarvesterSpeed); }
float UDNIUpgrades::GetGeneratorEfficiency() const { return ValueOf(*this, DNIUpgradeIds::GeneratorEfficiency); }

void UDNIUpgrades::GetList(TArray<FDNIUpgradeView>& Out) const
{
	const UDNIFarmState* Farm = GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr;
	for (const FLadder& L : Ladders())
	{
		FDNIUpgradeView& V = Out.AddDefaulted_GetRef();
		V.Id = L.Id;
		V.Icon = L.Icon;
		V.MaxTier = L.Tiers.Num();
		V.Tier = GetTier(L.Id);
		if (V.Tier >= V.MaxTier)
		{
			V.Name = LOCTEXT("Maxed", "Fully upgraded");
			V.Blurb = L.Tiers.Last().Blurb;
			V.bLocked = true;
			V.Why = LOCTEXT("MaxedWhy", "Nothing left to buy here");
			continue;
		}
		const FTier& Next = L.Tiers[V.Tier];
		V.Name = Next.Name;
		V.Blurb = Next.Blurb;
		V.Price = Next.Price;
		if (Next.NeedsLevel > 1 && Farm && !Farm->Has(LevelMilestone(Next.NeedsLevel)))
		{
			V.bLocked = true;
			V.Why = FText::Format(LOCTEXT("NeedsRep", "Needs standing: {0}"), LevelName(Next.NeedsLevel));
		}
		else if (Farm && Farm->GetMoney() < Next.Price)
		{
			V.Why = FText::Format(LOCTEXT("Short", "{0} short"), Next.Price - Farm->GetMoney());
		}
		else
		{
			V.bAffordable = true;
		}
	}
}

bool UDNIUpgrades::Buy(FName Id)
{
	FText Why;
	return Buy(Id, Why);
}

bool UDNIUpgrades::Buy(FName Id, FText& OutWhyNot)
{
	UDNIFarmState* Farm = GetWorld() ? GetWorld()->GetSubsystem<UDNIFarmState>() : nullptr;
	const FLadder* L = FindLadder(Id);
	if (!Farm || !L)
	{
		OutWhyNot = LOCTEXT("Unknown", "Not for sale");
		return false;
	}
	TArray<FDNIUpgradeView> List;
	GetList(List);
	const FDNIUpgradeView* V = List.FindByPredicate([Id](const FDNIUpgradeView& X) { return X.Id == Id; });
	if (!V || V->bLocked || !V->bAffordable || !Farm->Spend(V->Price))
	{
		OutWhyNot = V ? V->Why : LOCTEXT("Unknown2", "Not for sale");
		return false;
	}
	Farm->Count(CounterFor(Id));
	Farm->Count(TEXT("Upgrade.Bought"));
	if (Id == DNIUpgradeIds::Fertiliser)
	{
		Farm->Reach(DNIMilestones::FertiliserUnlocked);
	}
	OutWhyNot = FText::GetEmpty();
	OnChanged.Broadcast();
	return true;
}

FText UDNIUpgrades::UnlockedAtLevel(int32 Level)
{
	TArray<FString> Names;
	for (const FLadder& L : Ladders())
	{
		for (const FTier& T : L.Tiers)
		{
			if (T.NeedsLevel == Level)
			{
				Names.Add(T.Name.ToString());
			}
		}
	}
	return FText::FromString(FString::Join(Names, TEXT(", ")));
}

#undef LOCTEXT_NAMESPACE
