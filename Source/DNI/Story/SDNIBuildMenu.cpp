#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIPlacementComponent.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"
#include "Story/DNIUIStyle.h"
#include "Story/SDNIScreens.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIBuildMenu"

using namespace DNIUI;

namespace DNIBuildMenuLocal
{
	const FLinearColor TileTint(0.085f, 0.052f, 0.030f);
	const FLinearColor ReasonTint(1.f, 0.55f, 0.25f);

	FText CategoryName(FName Category)
	{
		if (Category == TEXT("Beds")) return LOCTEXT("Beds", "Beds");
		if (Category == TEXT("Light")) return LOCTEXT("Light", "Light");
		if (Category == TEXT("Floor")) return LOCTEXT("Floor", "Floor");
		if (Category == TEXT("Belts")) return LOCTEXT("Belts", "Belts");
		if (Category == TEXT("Power")) return LOCTEXT("Power", "Power");
		if (Category == TEXT("Structure")) return LOCTEXT("Structure", "Structures");
		if (Category == TEXT("Decor")) return LOCTEXT("Decor", "Decor");
		if (Category == TEXT("Water")) return LOCTEXT("Water", "Water");
		return FText::FromString(Category.ToString());
	}
}
using namespace DNIBuildMenuLocal;

void SDNIBuildMenu::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	WatchedFarm = Farm();
	WatchedBag = Bag();
	const auto Listen = [this](FDNIOnChanged& Event)
	{
		return Event.AddLambda([Weak = TWeakPtr<SDNIBuildMenu>(SharedThis(this))]
		{
			if (const TSharedPtr<SDNIBuildMenu> This = Weak.Pin())
			{
				This->Refresh();
			}
		});
	};
	if (WatchedFarm.IsValid())
	{
		FarmHandle = Listen(WatchedFarm->OnChanged);
	}
	if (WatchedBag.IsValid())
	{
		BagHandle = Listen(WatchedBag->OnChanged);
	}

	const TSharedRef<SWidget> Purse = SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(Moss, 0.95f)).Padding(FMargin(16.f, 6.f, 20.f, 7.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)[ItemIcon(FName(TEXT("Coin")), 34.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Bold(30.f)).ColorAndOpacity(Cream).Text_Lambda([this] { return Farm() ? Money(Farm()->GetMoney()) : FText::GetEmpty(); })
			]
		];

	const auto Def = [this] { return DNIItems::Find(At(Selected).Item); };
	const auto Offer = [this] { return At(Selected); };
	ChildSlot
	[
		Panel(LOCTEXT("Title", "Build"), LOCTEXT("Keys", "Click or use the arrow keys and Enter.   B or Esc closes.   Things already in your bag are used first."), 1280.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 22.f, 0.f)
				[
					SNew(SBox).WidthOverride(210.f)[SAssignNew(Tabs, SVerticalBox)]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(SBox).MinDesiredHeight(380.f).MaxDesiredHeight(380.f)
					[
						SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Grid, SVerticalBox)]
					]
				]
			]
			// What the marked thing does. Fixed height so the panel does not jump under the mouse.
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
			[
				SNew(SBox).HeightOverride(112.f)
				[
					SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(26.f, 12.f, 26.f, 12.f)).VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 20.f, 0.f)
						[
							ItemIcon(TAttribute<FName>::CreateLambda([Offer] { return Offer().Item; }), 76.f)
						]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Font(Bold(26.f)).ColorAndOpacity(Ink)
								.Text_Lambda([Def] { return Def() ? Def()->Name : LOCTEXT("Nothing", "Nothing to build yet"); })
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Font(Body(20.f)).ColorAndOpacity(Ink).AutoWrapText(true)
								.Text_Lambda([Def, Offer]
								{
									if (!Def()) { return LOCTEXT("NothingB", "Sell something at the lift first."); }
									return Offer().State == EDNIOffer::Ready || Offer().Why.IsEmpty() ? Def()->Blurb : FText::Format(LOCTEXT("BlurbWhy", "{0}  ({1})"), Def()->Blurb, Offer().Why);
								})
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20.f, 0.f, 0.f, 0.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
							[
								SNew(STextBlock).Font(Bold(34.f)).ColorAndOpacity_Lambda([Offer] { return FSlateColor(Offer().State == EDNIOffer::Ready ? Ink : Red); })
								.Text_Lambda([Offer]
								{
									const FDNIBuildOffer O = Offer();
									if (O.Item.IsNone()) { return FText::GetEmpty(); }
									if (O.InBag > 0) { return FText::Format(LOCTEXT("InBagBig", "{0} in bag"), O.InBag); }
									return O.State == EDNIOffer::Locked ? LOCTEXT("LockedBig", "Locked") : FText::Format(LOCTEXT("PriceBig", "{0} coins"), Money(O.Price));
								})
							]
						]
					]
				]
			],
			Purse)
	];
	Refresh();
	Rebuild();

	// Start on whatever is already being built.
	const UDNIPlacementComponent* Placement = Pawn() ? Pawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	const int32 Current = Placement ? Offers.IndexOfByPredicate([Placement](const FDNIBuildOffer& O) { return O.Item == Placement->GetChosen(); }) : INDEX_NONE;
	if (Offers.IsValidIndex(Current))
	{
		Selected = Current;
		Category = FMath::Max(0, Categories.IndexOfByKey(Offers[Current].Category));
		Rebuild();
	}
}

SDNIBuildMenu::~SDNIBuildMenu()
{
	if (WatchedFarm.IsValid())
	{
		WatchedFarm->OnChanged.Remove(FarmHandle);
	}
	if (WatchedBag.IsValid())
	{
		WatchedBag->OnChanged.Remove(BagHandle);
	}
}

FDNIBuildOffer SDNIBuildMenu::At(int32 Index) const
{
	return Offers.IsValidIndex(Index) ? Offers[Index] : FDNIBuildOffer();
}

TArray<int32> SDNIBuildMenu::InCategory() const
{
	TArray<int32> Out;
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		if (Categories.IsValidIndex(Category) && Offers[i].Category == Categories[Category])
		{
			Out.Add(i);
		}
	}
	return Out;
}

void SDNIBuildMenu::Refresh()
{
	const UWorld* World = HUD.IsValid() ? HUD->GetWorld() : nullptr;
	const UDNIBuildSubsystem* Build = World ? World->GetSubsystem<UDNIBuildSubsystem>() : nullptr;
	TArray<FDNIBuildOffer> New = Build ? Build->GetOffers(Pawn()) : TArray<FDNIBuildOffer>();
	bool bSame = New.Num() == Offers.Num() && Grid.IsValid() && Grid->NumSlots() > 0;
	for (int32 i = 0; bSame && i < New.Num(); ++i)
	{
		bSame = New[i].Item == Offers[i].Item;
	}
	Offers = MoveTemp(New);
	Categories.Reset();
	for (const FDNIBuildOffer& O : Offers)
	{
		Categories.AddUnique(O.Category);
	}
	if (!bSame && Grid.IsValid())
	{
		Rebuild();
	}
}

void SDNIBuildMenu::Rebuild()
{
	if (!Grid.IsValid() || !Tabs.IsValid())
	{
		return;
	}
	Category = FMath::Clamp(Category, 0, FMath::Max(0, Categories.Num() - 1));
	Tabs->ClearChildren();
	for (int32 c = 0; c < Categories.Num(); ++c)
	{
		Tabs->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[MakeTab(c)];
	}
	Grid->ClearChildren();
	const TArray<int32> Here = InCategory();
	if (!Here.Contains(Selected) && Here.Num() > 0)
	{
		Selected = Here[0];
	}
	constexpr int32 PerRow = 5;
	TSharedPtr<SHorizontalBox> Line;
	for (int32 n = 0; n < Here.Num(); ++n)
	{
		if (n % PerRow == 0)
		{
			Grid->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[SAssignNew(Line, SHorizontalBox)];
		}
		Line->AddSlot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)[MakeTile(Here[n])];
	}
}

TSharedRef<SWidget> SDNIBuildMenu::MakeTab(int32 Cat)
{
	const auto Chosen = [this, Cat] { return Category == Cat; };
	return SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
		.OnClicked_Lambda([this, Cat] { SetCategory(Cat); return FReply::Handled(); })
		[
			SNew(SBorder).BorderImage(Round())
			.BorderBackgroundColor_Lambda([Chosen] { return FSlateColor(Chosen() ? Amber : Fade(SteelMid, 0.9f)); })
			.Padding(FMargin(20.f, 12.f, 16.f, 13.f))
			[
				SNew(STextBlock).Font(Bold(24.f)).Text(CategoryName(Categories[Cat]))
				.ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Ink : Cream); })
			]
		];
}

TSharedRef<SWidget> SDNIBuildMenu::MakeTile(int32 Index)
{
	const FDNIItemDef* Def = DNIItems::Find(Offers[Index].Item);
	const auto Ready = [this, Index] { return At(Index).State == EDNIOffer::Ready; };
	const auto Marked = [this, Index] { return Selected == Index; };
	const auto Stocked = [this, Index] { return At(Index).InBag > 0; };
	return SNew(SBox).WidthOverride(172.f).HeightOverride(186.f)
		[
			SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
			.Tag(FName(*(TEXT("Build.") + Offers[Index].Item.ToString())))
			.HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnHovered_Lambda([this, Index] { Selected = Index; })
			.OnClicked_Lambda([this, Index] { Choose(Index); return FReply::Handled(); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder).BorderImage(Slot())
					.BorderBackgroundColor_Lambda([Marked] { return FSlateColor(Marked() ? FLinearColor(0.20f, 0.12f, 0.06f) : TileTint); })
					.Padding(FMargin(8.f, 12.f, 8.f, 9.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SBorder).BorderImage(nullptr).Padding(0.f)
							.ColorAndOpacity_Lambda([Ready] { return Ready() ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f, 0.7f); })
							[
								ItemIcon(Offers[Index].Item, 88.f)
							]
						]
						+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Text(Def ? Def->Name : FText::GetEmpty()).Font(Bold(19.f)).ColorAndOpacity(Cream)
							.AutoWrapText(true).Justification(ETextJustify::Center)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)
							[
								SNew(SBox)
								.Visibility_Lambda([this, Index, Stocked] { return Stocked() || At(Index).State == EDNIOffer::Locked ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
								[
									ItemIcon(FName(TEXT("Coin")), 22.f)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(Bold(21.f))
								.Text_Lambda([this, Index, Stocked]
								{
									const FDNIBuildOffer O = At(Index);
									return Stocked() ? FText::Format(LOCTEXT("InBag", "{0} in bag"), O.InBag)
										: O.State == EDNIOffer::Locked ? LOCTEXT("Locked", "Locked") : Money(O.Price);
								})
								.ColorAndOpacity_Lambda([this, Index, Stocked]
								{
									const EDNIOffer S = At(Index).State;
									return FSlateColor(Stocked() ? Amber : S == EDNIOffer::Ready ? Cream : S == EDNIOffer::TooExpensive ? ReasonTint : Fade(Cream, 0.55f));
								})
							]
						]
					]
				]
				+ SOverlay::Slot()
				[
					SNew(SImage).Image(Ring()).ColorAndOpacity(Amber)
					.Visibility_Lambda([Marked] { return Marked() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
				// A little padlock-ish veil for locked things.
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(8.f)
				[
					SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(Ink, 0.85f)).Padding(FMargin(8.f, 1.f))
					.Visibility_Lambda([this, Index] { return At(Index).State == EDNIOffer::Locked ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[
						SNew(STextBlock).Text(LOCTEXT("Lock", "LOCKED")).Font(Bold(13.f)).ColorAndOpacity(Fade(Cream, 0.8f))
					]
				]
			]
		];
}

void SDNIBuildMenu::SetCategory(int32 Index)
{
	Category = Index;
	Rebuild();
}

void SDNIBuildMenu::Choose(int32 Index)
{
	if (!Offers.IsValidIndex(Index))
	{
		return;
	}
	Selected = Index;
	if (Offers[Index].State == EDNIOffer::Locked)
	{
		PlayUI(TEXT("UI.Error"));
		if (HUD.IsValid() && !Offers[Index].Why.IsEmpty())
		{
			HUD->Notify(Offers[Index].Why);
		}
		return;
	}
	UDNIPlacementComponent* Placement = Pawn() ? Pawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	if (Placement && Placement->Choose(Offers[Index].Item))
	{
		PlayUI(TEXT("UI.Click"));
		Close();
	}
}

void SDNIBuildMenu::Move(int32 Across, int32 Down)
{
	const TArray<int32> Here = InCategory();
	const int32 Pos = Here.IndexOfByKey(Selected);
	if (Pos == INDEX_NONE || Here.Num() == 0)
	{
		return;
	}
	constexpr int32 PerRow = 5;
	const int32 Next = FMath::Clamp(Pos + Across + Down * PerRow, 0, Here.Num() - 1);
	Selected = Here[Next];
}

bool SDNIBuildMenu::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Left || Key == EKeys::A) { Move(-1, 0); }
	else if (Key == EKeys::Right || Key == EKeys::D) { Move(1, 0); }
	else if (Key == EKeys::Up || Key == EKeys::W) { Move(0, -1); }
	else if (Key == EKeys::Down || Key == EKeys::S) { Move(0, 1); }
	else if (Key == EKeys::PageUp || Key == EKeys::Q) { if (Categories.Num() > 0) { SetCategory((Category + Categories.Num() - 1) % Categories.Num()); } }
	else if (Key == EKeys::PageDown || Key == EKeys::Tab) { if (Categories.Num() > 0) { SetCategory((Category + 1) % Categories.Num()); } }
	else if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
	{
		if (!Event.IsRepeat())
		{
			Choose(Selected);
		}
	}
	else
	{
		return false;
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
