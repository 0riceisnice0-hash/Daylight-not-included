// What Content/Story/story.json holds. Edit the words there, not here.
#pragma once

#include "CoreMinimal.h"

/** Reputation: points live in the farm counter Rep.Points; levels 1..5 open items, crops and upgrades (the item table's Requires = Rep2..Rep5). */
namespace DNIReputation
{
	inline constexpr int32 MaxLevel = 5;
	/** Points needed for level 1..5. */
	inline constexpr int32 Thresholds[MaxLevel] = { 0, 8, 24, 50, 90 };
	inline int32 LevelFor(int32 Points)
	{
		int32 Level = 1;
		for (int32 i = 1; i < MaxLevel; ++i)
		{
			Level += Points >= Thresholds[i] ? 1 : 0;
		}
		return Level;
	}
}

/** A condition such as "milestone:FirstSale", "count:Sold.Tomato>=15", "read:listing", "has:MirrorMount", "order:order1",
 *  "rep:3" (reputation level), "wait:7" (seconds on a tutorial step), "bedsinbox:3" or "bedsfed:2". Empty is always true.
 *  Player state (FLOW, Beta 3): "canwater:15" (percent of water in the can), "handlight:25" (percent of the beam on the raised hand mirror),
 *  "holding:HandMirror" / "holding:WateringCan" / "holding:Seed" (the tool in hand). */
struct FDNIStoryTest
{
	FString Kind;
	FName Name;
	int32 AtLeast = 1;
};

struct FDNIStoryPerson
{
	FName Id;
	FText Name;
	FText Role;
	FName Hand;        // font: typed, neat, scrawl, print
	FLinearColor Ink = FLinearColor::Black;
};

struct FDNIStoryNote
{
	FName Id;
	FName From;
	FText Title;
	FText Body;
	FDNIStoryTest When;
	float Delay = 0.f;      // seconds after When becomes true
	bool bOnBoard = false;  // pinned by the lift from the start instead of arriving
};

struct FDNIOrderLine
{
	FName Item;
	int32 Count = 0;
};

struct FDNIStoryOrder
{
	FName Id;
	FName From;
	FText Title;
	FText Body;
	FText Thanks;
	FText Short;            // HUD name: "Fete" gives "Fete: 20 of 60"
	int32 Rep = 0;          // reputation points for finishing it
	FName Item;             // the first line's item
	int32 Count = 0;        // all lines together
	TArray<FDNIOrderLine> Lines;   // one line for plain orders; several for a "salad box"
	float RushSeconds = 0.f;       // > 0: a rush order. Done within this long of being pinned up pays RushBonus extra
	int32 RushBonus = 0;
	int32 Money = 0;
	FName GiftItem;
	int32 GiftCount = 0;
	FName Milestone;
	FDNIStoryTest When;
	bool bDaily = false;           // belongs to the rotating daily pool: three at a time, a new three each day
};

struct FDNIStoryGoal
{
	FName Id;
	FText Text;
	FText Key;              // optional key cap
	FDNIStoryTest Done;
	FDNIStoryTest When;     // skipped until true
	FDNIStoryTest Until;    // dropped once true, done or not; empty keeps it until done
	FDNIStoryTest Skip;     // tutorial steps: also counts as done when this is true
	bool bTutorial = false; // tutorial steps run strictly in order, one at a time
	FText Prompt;           // tutorial: the big hint card
	FName Guide;            // tutorial: which green box to show in the world ("beds", "sunspot")
	FName Icon;
	int32 Rep = 0;          // reputation points paid once when the goal is done

	/** Tutorial: the card says what to do NOW. The first alt whose When is true replaces Prompt (and Key, if it has one); none: Prompt. */
	struct FAlt
	{
		FDNIStoryTest When;
		FText Prompt;
		FText Key;
	};
	TArray<FAlt> Alts;
};

/** A one-off reward for something the player did: "100 tomatoes sold". Paid once, shown as a toast. */
struct FDNIStoryAchievement
{
	FName Id;
	FText Title;
	FText Text;
	FDNIStoryTest When;
	int32 Money = 0;
	int32 Rep = 0;
};

struct FDNIStoryData
{
	TArray<FDNIStoryPerson> People;
	TArray<FDNIStoryNote> Notes;
	TArray<FDNIStoryOrder> Orders;
	TArray<FDNIStoryGoal> Goals;
	TArray<FDNIStoryAchievement> Achievements;
	TMap<FName, FText> Lines;   // one-off interface lines

	/** Loaded once; on a broken file logs every problem and returns what could be read. */
	static const FDNIStoryData& Get();

	const FDNIStoryPerson* FindPerson(FName Id) const { return People.FindByPredicate([Id](const FDNIStoryPerson& P) { return P.Id == Id; }); }
	const FDNIStoryNote* FindNote(FName Id) const { return Notes.FindByPredicate([Id](const FDNIStoryNote& N) { return N.Id == Id; }); }
};
