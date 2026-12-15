#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Player/DNIHUD.h"
#include "Save/DNISaveSubsystem.h"
#include "Story/DNIStoryData.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Story/SDNIScreens.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIJournal"

using namespace DNIUI;

void SDNIJournal::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	const FText Names[3] = { LOCTEXT("TabStats", "Farm in numbers"), LOCTEXT("TabAchievements", "Achievements"), LOCTEXT("TabLetters", "Letters") };
	for (int32 i = 0; i < 3; ++i)
	{
		Tabs->AddSlot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
			.OnClicked_Lambda([this, i] { SetTab(i); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(Round()).Padding(FMargin(22.f, 9.f, 22.f, 10.f))
				.BorderBackgroundColor_Lambda([this, i] { return FSlateColor(Tab == i ? Amber : Fade(SteelMid, 0.9f)); })
				[
					SNew(STextBlock).Text(Names[i]).Font(Bold(24.f)).ColorAndOpacity_Lambda([this, i] { return FSlateColor(Tab == i ? Ink : Cream); })
				]
			]
		];
	}
	ChildSlot
	[
		Panel(LOCTEXT("Title", "Journal"), LOCTEXT("Keys", "Left and right change page.   J or Esc closes."), 1000.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)[Tabs]
			+ SVerticalBox::Slot().AutoHeight()[SAssignNew(Page, SBox).MinDesiredHeight(480.f).MaxDesiredHeight(480.f)])
	];
	SetTab(0);
}

void SDNIJournal::SetTab(int32 NewTab)
{
	Tab = (NewTab + 3) % 3;
	Page->SetContent(Tab == 0 ? MakeStats() : Tab == 1 ? MakeAchievements() : MakeLetters());
}

bool SDNIJournal::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Left || Key == EKeys::A) { SetTab(Tab - 1); return true; }
	if (Key == EKeys::Right || Key == EKeys::D) { SetTab(Tab + 1); return true; }
	return false;
}

TSharedRef<SWidget> SDNIJournal::MakeStats() const
{
	const UDNIFarmState* Farm_ = Farm();
	const UDNIStorySubsystem* S = Story();
	const UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(HUD.Get());
	const auto Counter = [Farm_](const TCHAR* Name) { return Farm_ ? Farm_->GetCounter(FName(Name)) : 0; };
	const int32 Minutes = Save ? FMath::FloorToInt32(Save->GetPlaySeconds() / 60.f) : 0;
	struct FRow { FText Name; FText Value; };
	const TArray<FRow> Rows = {
		{ LOCTEXT("Planted", "Seeds planted"), FText::AsNumber(Counter(TEXT("Planted"))) },
		{ LOCTEXT("Watered", "Beds watered"), FText::AsNumber(Counter(TEXT("Watered"))) },
		{ LOCTEXT("Harvested", "Crops harvested"), FText::AsNumber(Counter(TEXT("Harvested"))) },
		{ LOCTEXT("Lit", "Times a bed was lit"), FText::AsNumber(Counter(TEXT("Lit"))) },
		{ LOCTEXT("Earned", "Coins earned from sales"), Money(Counter(TEXT("Earned.Sales"))) },
		{ LOCTEXT("Purse", "Coins in the purse"), Money(Farm_ ? Farm_->GetMoney() : 0) },
		{ LOCTEXT("Orders", "Village orders done"), FText::AsNumber(S ? S->NumOrdersDone() : 0) },
		{ LOCTEXT("Rep", "Reputation"), S ? FText::Format(LOCTEXT("RepLine", "{0}  ({1})"), FText::AsNumber(S->GetReputation()), S->GetReputationTitle()) : FText::GetEmpty() },
		{ LOCTEXT("Time", "Time on the farm"), FText::Format(LOCTEXT("Mins", "{0} min"), Minutes) },
	};
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (const FRow& Row : Rows)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SBorder).BorderImage(DNIUI::Slot()).BorderBackgroundColor(FLinearColor(0.085f, 0.052f, 0.030f)).Padding(FMargin(22.f, 10.f, 26.f, 11.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SNew(STextBlock).Text(Row.Name).Font(Body(24.f)).ColorAndOpacity(Fade(Cream, 0.9f))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(Row.Value).Font(Bold(30.f)).ColorAndOpacity(Amber)]
			]
		];
	}
	return SNew(SScrollBox) + SScrollBox::Slot()[List];
}

TSharedRef<SWidget> SDNIJournal::MakeAchievements() const
{
	const UDNIStorySubsystem* S = Story();
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	int32 Done = 0;
	for (const FDNIStoryAchievement& A : FDNIStoryData::Get().Achievements)
	{
		const bool bDone = S && S->IsAchieved(A.Id);
		Done += bDone ? 1 : 0;
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 7.f)
		[
			SNew(SBorder).BorderImage(DNIUI::Slot()).BorderBackgroundColor(bDone ? FLinearColor(0.11f, 0.075f, 0.035f) : FLinearColor(0.05f, 0.032f, 0.02f)).Padding(FMargin(20.f, 9.f, 20.f, 10.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(bDone ? A.Title : LOCTEXT("Hidden", "Not yet")).Font(Bold(24.f)).ColorAndOpacity(bDone ? Amber : Fade(Cream, 0.5f))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(A.Text).Font(Body(19.f)).ColorAndOpacity(Fade(Cream, bDone ? 0.9f : 0.5f)).AutoWrapText(true)
				]
			]
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
		[
			SNew(STextBlock).Font(Bold(22.f)).ColorAndOpacity(Cream).Text(FText::Format(LOCTEXT("DoneCount", "{0} of {1} done"), Done, FDNIStoryData::Get().Achievements.Num()))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
}

TSharedRef<SWidget> SDNIJournal::MakeLetters() const
{
	const UDNIStorySubsystem* S = Story();
	const FDNIStoryData& Data = FDNIStoryData::Get();
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	const TWeakObjectPtr<ADNIHUD> Hud = HUD;
	if (S)
	{
		for (int32 i = S->GetNotes().Num() - 1; i >= 0; --i)
		{
			const FName Id = S->GetNotes()[i];
			const FDNIStoryNote* Note = Data.FindNote(Id);
			if (!Note)
			{
				continue;
			}
			const FDNIStoryPerson* Who = Data.FindPerson(Note->From);
			List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 7.f)
			[
				SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
				.OnClicked_Lambda([Hud, Id] { if (Hud.IsValid()) { Hud->CloseScreen(); Hud->OpenNote(Id); } return FReply::Handled(); })
				[
					SNew(SBorder).BorderImage(DNIUI::Slot()).BorderBackgroundColor(FLinearColor(0.085f, 0.052f, 0.030f)).Padding(FMargin(20.f, 9.f, 20.f, 10.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Note->Title).Font(Bold(24.f)).ColorAndOpacity(Cream)]
						+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Who ? Who->Name : FText::GetEmpty()).Font(Body(19.f)).ColorAndOpacity(Fade(Cream, 0.7f))]
					]
				]
			];
		}
	}
	if (List->NumSlots() == 0)
	{
		List->AddSlot().AutoHeight()[SNew(STextBlock).Text(LOCTEXT("NoLetters", "No letters yet. The village will write once you sell something.")).Font(Body(22.f)).ColorAndOpacity(Fade(Cream, 0.8f)).AutoWrapText(true)];
	}
	return SNew(SScrollBox) + SScrollBox::Slot()[List];
}

#undef LOCTEXT_NAMESPACE
