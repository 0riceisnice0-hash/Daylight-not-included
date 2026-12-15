// What Content/Story/story.json holds. Edit the words there, not here.
#pragma once

#include "CoreMinimal.h"

/** A condition such as "milestone:FirstSale", "count:Sold.Tomato>=15", "read:listing", "has:MirrorMount" or "order:order1". Empty is always true. */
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

struct FDNIStoryOrder
{
	FName Id;
	FName From;
	FText Title;
	FText Body;
	FText Thanks;
	FName Item;
	int32 Count = 0;
	int32 Money = 0;
	FName GiftItem;
	int32 GiftCount = 0;
	FName Milestone;
	FDNIStoryTest When;
};

struct FDNIStoryGoal
{
	FName Id;
	FText Text;
	FText Key;              // optional key cap
	FDNIStoryTest Done;
	FDNIStoryTest When;     // skipped until true
	FDNIStoryTest Until;    // dropped once true, done or not; empty keeps it until done
};

struct FDNIStoryData
{
	TArray<FDNIStoryPerson> People;
	TArray<FDNIStoryNote> Notes;
	TArray<FDNIStoryOrder> Orders;
	TArray<FDNIStoryGoal> Goals;
	TMap<FName, FText> Lines;   // one-off interface lines

	/** Loaded once; on a broken file logs every problem and returns what could be read. */
	static const FDNIStoryData& Get();

	const FDNIStoryPerson* FindPerson(FName Id) const { return People.FindByPredicate([Id](const FDNIStoryPerson& P) { return P.Id == Id; }); }
	const FDNIStoryNote* FindNote(FName Id) const { return Notes.FindByPredicate([Id](const FDNIStoryNote& N) { return N.Id == Id; }); }
};
