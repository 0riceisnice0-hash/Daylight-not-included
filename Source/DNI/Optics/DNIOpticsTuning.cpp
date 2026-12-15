#include "Optics/DNIOpticsTuning.h"

#include "Engine/World.h"
#include "Story/DNIUpgrades.h"

float DNIOpticsTuning::MirrorReflectivity(const UObject* WorldContext)
{
	if (const UDNIUpgrades* Upgrades = UDNIUpgrades::Get(WorldContext))
	{
		const float Value = Upgrades->GetMirrorReflectivity();
		if (Value > 0.f)
		{
			return FMath::Clamp(Value, 0.f, 1.f);
		}
	}
	return MirrorTiers[0];
}

int32 DNIOpticsTuning::MirrorTier(const UObject* WorldContext)
{
	const UDNIUpgrades* Upgrades = UDNIUpgrades::Get(WorldContext);
	return Upgrades ? FMath::Clamp(Upgrades->GetTier(DNIUpgradeIds::MirrorTier), 0, 3) : 0;
}

float DNIOpticsTuning::BeamClarity(const UObject* WorldContext)
{
	if (const UDNIUpgrades* Upgrades = UDNIUpgrades::Get(WorldContext))
	{
		const float Value = Upgrades->GetBeamClarity();
		if (Value > 0.f)
		{
			return FMath::Clamp(Value, 0.f, 1.f);
		}
	}
	return ClarityLevels[0];
}
