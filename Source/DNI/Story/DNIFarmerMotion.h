#pragma once

#include "CoreMinimal.h"

/**
 * Astra's farmer clips, read from Content/Story/FarmerMotion.bin (Art/character/farmer_motion.py writes it).
 * Every bone is stored relative to its parent, so clips blend and a head can be turned on top. Axes are the actor's: X forward, Z up, cm.
 */
namespace DNIFarmerMotion
{
	/** Which hand sculpt each hand shows, and Astra's example prop and set (not used by the game). */
	struct FSwitches
	{
		uint8 Right = 0;
		uint8 Left = 0;
		uint8 Prop = 0;
		uint8 Set = 0;
	};

	struct FClip
	{
		FName Name;
		bool bLoop = false;
		/** Samples, including the closing one: a loop's repeats its first. */
		int32 Frames = 0;
		TArray<TPair<FName, int32>> Events;
		TArray<FSwitches> Switches;
		/** Frames x bones, relative to the parent bone. */
		TArray<FTransform> Samples;
	};

	struct FSet
	{
		float Rate = 60.f;
		TArray<FName> Bones;
		/** Parent of each bone, always earlier in the list; INDEX_NONE for the root. */
		TArray<int32> Parents;
		TArray<FClip> Clips;

		const FClip* Find(FName Name) const;
		int32 Bone(FName Name) const { return Bones.IndexOfByKey(Name); }
		float Duration(const FClip& Clip) const { return FMath::Max(Clip.Frames - 1, 1) / Rate; }
	};

	/** Read once, on first use. Null if the file is missing or damaged (logged). */
	const FSet* Get();

	/** Bones relative to their parents at Seconds; a loop wraps, a one-shot holds its last frame. */
	void Sample(const FSet& Set, const FClip& Clip, float Seconds, TArray<FTransform>& OutLocal, FSwitches* OutSwitches = nullptr);
	/** Moves InOut towards Other by Alpha, bone by bone. */
	void Blend(TArray<FTransform>& InOut, const TArray<FTransform>& Other, float Alpha);
	/** Parent-relative bones to bones relative to the actor. */
	void ToComponent(const FSet& Set, const TArray<FTransform>& Local, TArray<FTransform>& OutComponent);
}
