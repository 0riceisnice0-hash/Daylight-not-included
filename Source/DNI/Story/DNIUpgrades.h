// Permanent upgrades: mirror tiers, beam clarity, the can, harvester speed, generator efficiency, fertiliser, the warm home set.
// A tier bought is the farm counter "Upgrade.<Id>" (0..MaxTier), so it saves with the farm. Owned by PROGRESSION. Numbers: docs/ECONOMY.md.
#pragma once

#include "Core/DNIGame.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIUpgrades.generated.h"

/** What the upgrades screen draws: the NEXT tier of one upgrade. */
struct FDNIUpgradeView
{
	FName Id;
	FText Name;            // name of the next tier, e.g. "Silvered"; "Fully upgraded" when maxed
	FText Blurb;           // what the next tier does, in numbers
	int32 Tier = 0;        // bought so far
	int32 MaxTier = 0;
	int32 Price = 0;       // of the next tier; 0 when maxed
	bool bLocked = false;  // cannot buy now: maxed, or reputation too low
	FText Why;             // the reason when locked, or when too expensive
	FName Icon;
	bool bAffordable = false;
};

/** Ids of the upgrade ladders. Counters are "Upgrade.<Id>". */
namespace DNIUpgradeIds
{
	inline const FName MirrorTier(TEXT("MirrorTier"));
	inline const FName BeamClarity(TEXT("BeamClarity"));
	inline const FName CanSize(TEXT("CanSize"));
	inline const FName HarvesterSpeed(TEXT("HarvesterSpeed"));
	inline const FName GeneratorEfficiency(TEXT("GeneratorEfficiency"));
	inline const FName Fertiliser(TEXT("Fertiliser"));
	inline const FName WarmHome(TEXT("WarmHome"));
	inline const FName BeltTier(TEXT("BeltTier"));
}

UCLASS()
class DNI_API UDNIUpgrades : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDNIUpgrades* Get(const UObject* Context);
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

	// ---- for the screens
	void GetList(TArray<FDNIUpgradeView>& Out) const;
	/** Pays and applies the next tier. False with a kind reason when it cannot. */
	bool Buy(FName Id);
	bool Buy(FName Id, FText& OutWhyNot);

	// ---- for the rest of the game (read every time; cheap)
	int32 GetTier(FName Id) const;
	/** OPTICS: 0.80 Tin, 0.88 Silvered, 0.94 Polished, 0.98 Sunglass. */
	float GetMirrorReflectivity() const;
	/** OPTICS: multiplier on the beam's loss per metre: 1.0, 0.6, 0.35. */
	float GetBeamClarity() const;
	/** PLAYER: how many waterings the can holds: 6, 9, 14, 20. */
	int32 GetCanWaterings() const;
	/** MACHINES: divide a harvester's cycle time by this: 1.0, 1.25, 1.5, 1.75. */
	float GetHarvesterSpeed() const;
	/** MACHINES: multiply generator output by this: 1.0, 1.2, 1.4, 1.6. */
	float GetGeneratorEfficiency() const;
	bool IsFertiliserUnlocked() const { return GetTier(DNIUpgradeIds::Fertiliser) > 0; }
	/** HOME and LOOK: 0 none, 1 lantern set, 2 rug and curtains, 3 hearth glow. Purely cosmetic. */
	/** Belt speed multiplier: 1, 1.25, 1.5, 2. The tier itself is the counter "Upgrade.BeltTier" (2 and up: steel look). */
	float GetBeltSpeed() const;
	int32 GetWarmHomeLevel() const { return GetTier(DNIUpgradeIds::WarmHome); }

	/** Names of the upgrade tiers that open at a reputation level, for the level-up toast. */
	static FText UnlockedAtLevel(int32 Level);

	FDNIOnChanged OnChanged;
};
