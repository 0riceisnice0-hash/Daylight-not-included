#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class ADNIHUD;
class SVerticalBox;

/** What is on screen during play: goal, money, order, hotbar, held tool, hints, messages. Never takes the mouse. */
class SDNIHudLayer : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDNIHudLayer) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	void Notify(const FText& Text, FName Icon);
	void NotifyBig(const FText& Title, const FText& Sub, FName Icon);
	void NotifyProgress(const FText& Text);

private:
	struct FMessage
	{
		FText Text;
		FName Icon;
		int32 Times = 1;
		float Age = 0.f;
		TSharedPtr<SWidget> Widget;
	};

	struct FGoalRow
	{
		FText Text;
		FText Progress;
		bool bTutorial = false;
	};

	TSharedRef<SWidget> BuildGoal();
	TSharedRef<SWidget> BuildGoalRow(int32 Index);
	TSharedRef<SWidget> BuildCentre();
	TSharedRef<SWidget> BuildAimPanel();
	TSharedRef<SWidget> BuildBigToast();
	TSharedRef<SWidget> BuildTutorialCard();
	void GatherGoals(TArray<FGoalRow>& Out) const;
	bool IsAiming() const;
	TSharedRef<SWidget> BuildPurse();
	TSharedRef<SWidget> BuildOrder();
	TSharedRef<SWidget> BuildHotbar();
	TSharedRef<SWidget> BuildHeld();
	TSharedRef<SWidget> BuildHints();
	TSharedRef<SWidget> BuildHotbarSlot(int32 Index);

	class UDNIInventoryComponent* Bag() const;
	class UDNIFarmState* Farm() const;
	class UDNIStorySubsystem* Story() const;
	struct FDNIHint HintAt(int32 Index) const;

	TWeakObjectPtr<ADNIHUD> HUD;
	TSharedPtr<SVerticalBox> Feed;
	TArray<TSharedPtr<FMessage>> Messages;

	// Big toast and progress line.
	FText BigTitle;
	FText BigSub;
	FName BigIcon;
	float BigAge = 99.f;
	FText ProgressLine;
	float ProgressAge = 99.f;
	TArray<FGoalRow> Goals;
	float GoalsRefresh = 0.f;

	float ShownMoney = -1.f;
	float MoneyPulse = 0.f;
	FText GoalText;
	FText GoalKey;
	float GoalTime = 0.f;      // since it last changed
	int32 LastSelected = -1;
	float SelectTime = 0.f;
};
