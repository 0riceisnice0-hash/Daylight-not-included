#include "Core/DNIGame.h"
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
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIBuildMenu"

using namespace DNIUI;

namespace
{
	constexpr int32 TilesPerRow = 6;
	const FLinearColor TileTint(0.062f, 0.075f, 0.079f);
	const FLinearColor ReasonTint(1.f, 0.46f, 0.18f);

	FText CategoryName(FName Category)
	{
		if (Category == TEXT("Light")) return LOCTEXT("Light", "LIGHT");
		if (Category == TEXT("Floor")) return LOCTEXT("Floor", "FLOOR");
		if (Category == TEXT("Belts")) return LOCTEXT("Belts", "BELTS");
		if (Category == TEXT("Power")) return LOCTEXT("Power", "POWER");
		if (Category == TEXT("Water")) return LOCTEXT("Water", "WATER");
		return FText::FromString(Category.ToString().ToUpper());
	}
}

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

	const TSharedRef<SWidget> Purse = SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Green).Padding(FMargin(14.f, 5.f, 18.f, 6.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)[ItemIcon(FName(TEXT("Coin")), 32.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Bold(27.f)).ColorAndOpacity(Cream).Text_Lambda([this] { return Farm() ? Money(Farm()->GetMoney()) : FText::GetEmpty(); })
			]
		];

	const auto Def = [this] { return DNIItems::Find(At(Selected).Item); };
	ChildSlot
	[
		Panel(LOCTEXT("Title", "BUILD"), LOCTEXT("Keys", "Click, or arrows and Enter, to choose.  B or Esc to close.  Things in your bag are used first."), 1160.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MinDesiredHeight(230.f).MaxDesiredHeight(600.f)
				[
					SAssignNew(Scroll, SScrollBox) + SScrollBox::Slot()[SAssignNew(List, SVerticalBox)]
				]
			]
			// What the marked thing does. The height is fixed so the panel does not jump about under the mouse.
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(SBox).HeightOverride(84.f)
				[
					SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(22.f, 10.f, 22.f, 10.f)).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Bold(21.f)).ColorAndOpacity(Ink)
							.Text_Lambda([Def] { return Def() ? Def()->Name : LOCTEXT("Nothing", "Nothing to build yet"); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Body(18.f)).ColorAndOpacity(Ink)
							.Text_Lambda([Def] { return Def() ? Def()->Blurb : LOCTEXT("NothingB", "Sell something at the lift first."); })
						]
					]
				]
			],
			Purse)
	];
	Refresh();

	// Start on whatever is already being built.
	const UDNIPlacementComponent* Placement = Pawn() ? Pawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	const int32 Current = Placement ? Offers.IndexOfByPredicate([Placement](const FDNIBuildOffer& Offer) { return Offer.Item == Placement->GetChosen(); }) : INDEX_NONE;
	Selected = FMath::Max(0, Current);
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

void SDNIBuildMenu::Refresh()
{
	const UWorld* World = HUD.IsValid() ? HUD->GetWorld() : nullptr;
	const UDNIBuildSubsystem* Build = World ? World->GetSubsystem<UDNIBuildSubsystem>() : nullptr;
	TArray<FDNIBuildOffer> New = Build ? Build->GetOffers(Pawn()) : TArray<FDNIBuildOffer>();
	bool bSameList = New.Num() == Offers.Num() && List->NumSlots() > 0;
	for (int32 i = 0; bSameList && i < New.Num(); ++i)
	{
		bSameList = New[i].Item == Offers[i].Item;
	}
	Offers = MoveTemp(New);
	if (!bSameList)
	{
		// Prices and counts are read live, so only a new item needs new tiles.
		Rebuild();
	}
}

void SDNIBuildMenu::Rebuild()
{
	List->ClearChildren();
	Rows.Reset();
	Tiles.Reset();
	Selected = FMath::Clamp(Selected, 0, FMath::Max(0, Offers.Num() - 1));
	TSharedPtr<SHorizontalBox> Line;
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		const bool bNewCategory = i == 0 || Offers[i].Category != Offers[i - 1].Category;
		if (bNewCategory)
		{
			List->AddSlot().AutoHeight().Padding(0.f, i > 0 ? 10.f : 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Text(CategoryName(Offers[i].Category)).Font(Stencil(18.f)).ColorAndOpacity(Amber)
			];
		}
		if (bNewCategory || Rows.Last().Num() == TilesPerRow)
		{
			Rows.AddDefaulted();
			List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[SAssignNew(Line, SHorizontalBox)];
		}
		Rows.Last().Add(i);
		const TSharedRef<SWidget> Tile = MakeTile(i);
		Tiles.Add(Tile);
		Line->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[Tile];
	}
}

TSharedRef<SWidget> SDNIBuildMenu::MakeTile(int32 Index)
{
	const FDNIItemDef* Def = DNIItems::Find(Offers[Index].Item);
	const auto Ready = [this, Index] { return At(Index).State == EDNIOffer::Ready; };
	const auto Marked = [this, Index] { return Selected == Index; };
	const auto Stocked = [this, Index] { return At(Index).InBag > 0; };
	return SNew(SBox).WidthOverride(164.f).HeightOverride(174.f)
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
					SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(TileTint).Padding(FMargin(8.f, 10.f, 8.f, 8.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SBorder).BorderImage(nullptr).Padding(0.f)
							.ColorAndOpacity_Lambda([Ready] { return Ready() ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f, 0.7f); })
							[
								ItemIcon(Offers[Index].Item, 84.f)
							]
						]
						+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Text(Def ? Def->Name : FText::GetEmpty()).Font(Bold(16.f)).ColorAndOpacity(Cream)
							.AutoWrapText(true).Justification(ETextJustify::Center)
						]
						// In the bag it is free, so the price would mislead.
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)
							[
								SNew(SBox)
								.Visibility_Lambda([this, Index, Stocked] { return Stocked() || At(Index).State == EDNIOffer::Locked ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
								[
									ItemIcon(FName(TEXT("Coin")), 20.f)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(Bold(18.f))
								.Text_Lambda([this, Index, Stocked]
								{
									const FDNIBuildOffer Offer = At(Index);
									return Stocked() ? FText::Format(LOCTEXT("InBag", "{0} in bag"), Offer.InBag)
										: Offer.State == EDNIOffer::Locked ? LOCTEXT("Locked", "Not yet") : Money(Offer.Price);
								})
								.ColorAndOpacity_Lambda([Stocked, Ready] { return FSlateColor(Stocked() ? Amber : Ready() ? Cream : Fade(Cream, 0.65f)); })
							]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(STextBlock).Font(Body(14.f)).ColorAndOpacity(ReasonTint)
							.AutoWrapText(true).Justification(ETextJustify::Center)
							.Text_Lambda([this, Index] { return At(Index).Why; })
							.Visibility_Lambda([this, Index] { return At(Index).Why.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						]
					]
				]
				+ SOverlay::Slot()
				[
					SNew(SImage).Image(Ring()).ColorAndOpacity(Amber)
					.Visibility_Lambda([Marked] { return Marked() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			]
		];
}

void SDNIBuildMenu::Choose(int32 Index)
{
	if (!Offers.IsValidIndex(Index))
	{
		return;
	}
	Selected = Index;
	UDNIPlacementComponent* Placement = Pawn() ? Pawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	if (Placement && Placement->Choose(Offers[Index].Item))
	{
		Close();
	}
}

void SDNIBuildMenu::Move(int32 Across, int32 Down)
{
	const int32 Row = Rows.IndexOfByPredicate([this](const TArray<int32>& R) { return R.Contains(Selected); });
	if (Row == INDEX_NONE)
	{
		return;
	}
	if (Across != 0)
	{
		Selected = FMath::Clamp(Selected + Across, 0, Offers.Num() - 1);
	}
	else
	{
		const TArray<int32>& Next = Rows[FMath::Clamp(Row + Down, 0, Rows.Num() - 1)];
		Selected = Next[FMath::Min(Rows[Row].Find(Selected), Next.Num() - 1)];
	}
	Scroll->ScrollDescendantIntoView(Tiles[Selected]);
}

bool SDNIBuildMenu::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Left || Key == EKeys::A) { Move(-1, 0); }
	else if (Key == EKeys::Right || Key == EKeys::D) { Move(1, 0); }
	else if (Key == EKeys::Up || Key == EKeys::W) { Move(0, -1); }
	else if (Key == EKeys::Down || Key == EKeys::S) { Move(0, 1); }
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
