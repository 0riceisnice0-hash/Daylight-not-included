// Optics numbers that upgrades change. PROGRESSION owns the upgrade state (Story/DNIUpgrades.h); this is the one place OPTICS reads it.
#pragma once

#include "CoreMinimal.h"

namespace DNIOpticsTuning
{
	/** Share a placed mirror reflects, by tier: Tin, Silvered, Polished, Sunglass. */
	inline constexpr float MirrorTiers[] = { 0.80f, 0.88f, 0.94f, 0.98f };
	/** Multiplier on loss per metre, by beam clarity upgrade level. */
	inline constexpr float ClarityLevels[] = { 1.0f, 0.6f, 0.35f, 0.15f };

	/** Placed mirror reflectivity right now (upgrade tier applied). */
	float MirrorReflectivity(const UObject* WorldContext);
	/** Mirror tier bought: 0 Tin, 1 Silvered, 2 Polished, 3 Sunglass. */
	int32 MirrorTier(const UObject* WorldContext);
	/** Multiplier on loss per metre right now. */
	float BeamClarity(const UObject* WorldContext);

	/** Fixed optic numbers (docs/OPTICS.md). */
	inline constexpr float HandMirror = 0.80f;            // hand glass, like a Tin mirror; was 0.75
	inline constexpr float HandMirrorConvexRadius = 5000.f; // cm; a gentle convex hand glass (see UDNIHandMirrorComponent)
	inline constexpr float SplitterThroughput = 0.92f;    // shared equally by the two halves
	inline constexpr float PrismThroughput = 0.92f;       // shared equally by the four beams
	inline constexpr float DiffuserThroughput = 0.85f;    // of what lands on the dome, spread as glow
	inline constexpr float LensThroughput = 0.92f;
	inline constexpr float LensSqueeze = 0.5f;            // outgoing width over incoming
}
