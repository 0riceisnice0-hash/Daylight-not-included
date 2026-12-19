#include "Core/DNIGame.h"
#include "Factory/DNIProduceLift.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Story/SDNIScreens.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIShop"

using namespace DNIUI;

namespace
{
	TSharedRef<SWidget> Heading(const FText& Text)
	{
		return SNew(STextBlock).Text(Text).Font(Stencil(18.f)).ColorAndOpacity(Amber);
	}

	const FLinearColor RowTint(0.090f, 0.055f, 0.032f);
}

void SDNIShop::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	Lift = InArgs._Lift;
	Watched = Farm();
	if (Watched.IsValid())
	{
		// New things can unlock while the screen is open: the first sale does exactly that.
		MilestoneHandle = Watched->OnMilestone.AddLambda([Weak = TWeakPtr<SDNIShop>(SharedThis(this))](FName)
		{
			if (const TSharedPtr<SDNIShop> This = Weak.Pin())
			{
				This->Rebuild();
			}
		});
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

	const auto OnTheWay = [this]
	{
		TArray<FText> Lines;
		for (const FDNIStack& Stack : Lift.IsValid() ? Lift->GetOnTheWay() : TArray<FDNIStack>())
		{
			Lines.Add(FText::Format(LOCTEXT("WayItem", "{0} x {1}"), Stack.Count, ItemName(Stack.Item)));
		}
		return Lines.Num() > 0 ? FText::Format(LOCTEXT("OnWay", "On the way: {0}. Collect it from the cage."), FText::Join(INVTEXT(", "), Lines)) : FText::GetEmpty();
	};

	// Beta 3 (FLOW): one model. The chute is where you SELL, Village Trade is where you BUY (seeds, upgrades) and see what the village will
	// UNLOCK next, and the Build menu (B) is where you PLACE things, paid when placed. The user: "'Bring produce here to sell it' and 'Trade
	// with village' feel like two different systems... I can buy placeable stuff in Trade with Village when there's already a Build menu."
	const auto Carrying = [this]
	{
		int32 Count = 0, Worth = 0;
		if (const UDNIInventoryComponent* Bag = this->Bag())
		{
			for (const FDNIItemDef& Def : DNIItems::All())
			{
				const int32 Have = Def.SellPrice > 0 ? Bag->CountOf(Def.Id) : 0;
				Count += Have;
				Worth += Have * Def.SellPrice;
			}
		}
		return Count > 0 ? FText::Format(LOCTEXT("Carrying", "You are carrying {0} to sell, worth {1} at the chute."), Count, Money(Worth))
			: LOCTEXT("CarryingNone", "Pick ripe crops and drop them in the chute.");
	};
	const auto InfoCard = [](const FText& Words, TAttribute<FText> More) -> TSharedRef<SWidget>
	{
		return SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(RowTint).Padding(FMargin(14.f, 10.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Words).Font(Bold(19.f)).ColorAndOpacity(Cream).AutoWrapText(true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[SNew(STextBlock).Text(More).Font(Body(17.f)).ColorAndOpacity(Fade(Cream, 0.85f)).AutoWrapText(true)]
			];
	};

	ChildSlot
	[
		Panel(LOCTEXT("Title", "Village Trade"), LOCTEXT("Keys", "Buy here. Sell at the chute. Build with B.  Esc to close."), 1180.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MinDesiredHeight(300.f).MaxDesiredHeight(540.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f)
					[
						SNew(SBox).WidthOverride(390.f)
						[
							SNew(SScrollBox) + SScrollBox::Slot()
							[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[Heading(LOCTEXT("Order", "THE VILLAGE WANTS"))]
							+ SVerticalBox::Slot().AutoHeight()[MakeOrder()]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 8.f)[Heading(LOCTEXT("SellHead", "SELL"))]
							+ SVerticalBox::Slot().AutoHeight()
							[
								InfoCard(LOCTEXT("SellHow", "Drop produce in the Sell Chute by the hut. Paid on the spot, and it counts towards orders."),
									TAttribute<FText>::CreateLambda(Carrying))
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 8.f)[Heading(LOCTEXT("BuildHead", "BUILD"))]
							+ SVerticalBox::Slot().AutoHeight()
							[
								InfoCard(LOCTEXT("BuildHow", "Mirrors, beds, belts and machines are in the Build menu: press B. You pay when you place them."),
									TAttribute<FText>(LOCTEXT("BuildMore", "The village unlocks more to build as they get to know you (below, right).")))
							]
							]
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[Heading(LOCTEXT("Down", "BUY (sent down in the cage)"))]
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Goods, SVerticalBox)]
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(SBox).HeightOverride(52.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Bold(18.f)).Text_Lambda([this] { return Remark; })
						.ColorAndOpacity_Lambda([this] { return FSlateColor(bRemarkWarns ? FLinearColor(1.f, 0.40f, 0.14f) : Cream); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Body(17.f)).ColorAndOpacity(Fade(Cream, 0.85f)).Text_Lambda(OnTheWay)
					]
				]
			],
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 18.f, 0.f)
			[
				TextButton(LOCTEXT("UpgradesTab", "Buy upgrades"), FSimpleDelegate::CreateLambda([this] { if (HUD.IsValid()) { HUD->OpenUpgrades(); } }), true, 24.f, TEXT("Shop.Upgrades"))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Purse])
	];
	Rebuild();
}

SDNIShop::~SDNIShop()
{
	if (Watched.IsValid())
	{
		Watched->OnMilestone.Remove(MilestoneHandle);
	}
}

void SDNIShop::Rebuild()
{
	Goods->ClearChildren();
	const UDNIFarmState* State = Farm();
	if (!State)
	{
		return;
	}
	TArray<const FDNIItemDef*> Locked;
	for (const FDNIItemDef& Def : DNIItems::All())
	{
		if (State->IsForSale(Def))
		{
			// Things you place are bought by placing them (B). Here: what goes in your hands.
			if (Def.Kind != EDNIItemKind::Buildable)
			{
				Goods->AddSlot().AutoHeight().Padding(0.f, 0.f, 10.f, 6.f)[MakeGoods(Def.Id)];
			}
		}
		else if (Def.Price > 0)
		{
			Locked.Add(&Def);
		}
	}
	if (Locked.Num() == 0)
	{
		return;
	}
	Goods->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 8.f)[Heading(LOCTEXT("Coming", "THE VILLAGE WILL UNLOCK"))];
	// Only the next step is named in full; further ones stay a promise.
	const FName NextStep = Locked[0]->Requires;
	for (const FDNIItemDef* Def : Locked)
	{
		const bool bNext = Def->Requires == NextStep;
		Goods->AddSlot().AutoHeight().Padding(0.f, 0.f, 10.f, 4.f)
		[
			SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(RowTint, 0.55f)).Padding(FMargin(10.f, 5.f, 14.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
				[
					SNew(SBorder).BorderImage(nullptr).Padding(0.f).ColorAndOpacity(FLinearColor(0.5f, 0.5f, 0.5f, 0.65f))[ItemIcon(Def->Id, 36.f)]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(Def->Name).Font(Bold(18.f)).ColorAndOpacity(Fade(Cream, bNext ? 0.85f : 0.6f))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(UnlockHint(Def->Requires)).Font(Body(17.f)).ColorAndOpacity(bNext ? Amber : Fade(Cream, 0.6f))
				]
			]
		];
	}
}

TSharedRef<SWidget> SDNIShop::MakeProduce(FName Item)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	const auto Have = [this, Item] { return Bag() ? Bag()->CountOf(Item) : 0; };
	const TAttribute<bool> Any = TAttribute<bool>::CreateLambda([Have] { return Have() > 0; });
	return SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(RowTint).Padding(FMargin(12.f, 10.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[ItemIcon(Item, 60.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Bold(21.f)).ColorAndOpacity(Cream)
						.Text_Lambda([Have, Def] { return FText::Format(LOCTEXT("HaveN", "{0} x {1}"), Def->Name, Have()); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Body(17.f)).ColorAndOpacity(Fade(Cream, 0.85f))
						.Text_Lambda([Have, Def]
						{
							return Have() > 0 ? FText::Format(LOCTEXT("Each", "{0} each, {1} for the lot"), Money(Def->SellPrice), Money(Def->SellPrice * Have()))
								: FText::Format(LOCTEXT("EachNone", "{0} each. Bring some."), Money(Def->SellPrice));
						})
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[TextButton(LOCTEXT("SellOne", "Sell one"), FSimpleDelegate::CreateSP(this, &SDNIShop::Sell, Item, 1), Any, 18.f, FName(*(TEXT("Sell.") + Item.ToString())))]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)[TextButton(LOCTEXT("SellAll", "Sell all"), FSimpleDelegate::CreateSP(this, &SDNIShop::Sell, Item, MAX_int32), Any, 18.f, FName(*(TEXT("SellAll.") + Item.ToString())))]
			]
		];
}

TSharedRef<SWidget> SDNIShop::MakeOrder()
{
	const auto Order = [this] { return Story() ? Story()->GetOrder() : nullptr; };
	return SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(20.f, 14.f, 20.f, 16.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Bold(21.f)).ColorAndOpacity(Ink).AutoWrapText(true)
				.Text_Lambda([Order]
				{
					const FText* None = FDNIStoryData::Get().Lines.Find(TEXT("noorder"));
					return Order() ? Order()->Title : None ? *None : FText::GetEmpty();
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Body(18.f)).ColorAndOpacity(Ink).AutoWrapText(true)
				.Visibility_Lambda([Order] { return Order() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.Text_Lambda([this, Order]
				{
					return Order() ? FText::Format(LOCTEXT("OrderLine", "{0} of {1} sent. {2} extra when it's done."), Story()->GetOrderProgress(), Order()->Count, Money(Order()->Money)) : FText::GetEmpty();
				})
			]
		];
}

TSharedRef<SWidget> SDNIShop::MakeGoods(FName Item)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	const auto WhyNot = [this, Item](int32 Count)
	{
		FText Why;
		const bool bOk = Lift.IsValid() && Lift->CanBuy(Pawn(), Item, Count, Why);
		return bOk ? FText::GetEmpty() : Why;
	};
	const auto CanBuy = [this, Item](int32 Count)
	{
		return TAttribute<bool>::CreateLambda([this, Item, Count]
		{
			FText Why;
			return Lift.IsValid() && Lift->CanBuy(Pawn(), Item, Count, Why);
		});
	};
	const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
	// Things bought by the armful get a second button.
	if (Def->MaxStack >= 50)
	{
		Buttons->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
		[
			TextButton(FText::Format(LOCTEXT("BuyN", "Buy {0}"), 5), FSimpleDelegate::CreateSP(this, &SDNIShop::Buy, Item, 5), CanBuy(5), 18.f, FName(*(TEXT("Buy5.") + Item.ToString())))
		];
	}
	Buttons->AddSlot().AutoWidth()[TextButton(LOCTEXT("Buy", "Buy"), FSimpleDelegate::CreateSP(this, &SDNIShop::Buy, Item, 1), CanBuy(1), 18.f, FName(*(TEXT("Buy.") + Item.ToString())))];

	return SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(RowTint).Padding(FMargin(10.f, 7.f, 12.f, 7.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)[ItemIcon(Item, 58.f)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(Def->Name).Font(Bold(20.f)).ColorAndOpacity(Cream)]
				+ SVerticalBox::Slot().AutoHeight()
				[
					// The blurb gives way to the reason when it cannot be bought.
					SNew(STextBlock).Font(Body(17.f)).AutoWrapText(true)
					.Text_Lambda([WhyNot, Def] { const FText Why = WhyNot(1); return Why.IsEmpty() ? Def->Blurb : Why; })
					.ColorAndOpacity_Lambda([WhyNot] { return FSlateColor(WhyNot(1).IsEmpty() ? Fade(Cream, 0.82f) : FLinearColor(1.f, 0.46f, 0.18f)); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 14.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)[ItemIcon(FName(TEXT("Coin")), 24.f)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(Money(Def->Price)).Font(Bold(23.f)).ColorAndOpacity(Cream)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Buttons]
		];
}

void SDNIShop::Say(const FText& Line, bool bWarn)
{
	Remark = Line;
	bRemarkWarns = bWarn;
}

void SDNIShop::Buy(FName Item, int32 Count)
{
	FText Why;
	if (Lift.IsValid() && Lift->Buy(Pawn(), Item, Count, Why))
	{
		Say(FText::Format(LOCTEXT("Bought", "Bought {0} x {1}."), Count, ItemName(Item)));
	}
	else
	{
		Say(Why.IsEmpty() ? LOCTEXT("NotNow", "Not just now.") : Why, true);
	}
}

void SDNIShop::Sell(FName Item, int32 Count)
{
	const int32 Have = Bag() ? Bag()->CountOf(Item) : 0;
	const int32 Sold = Lift.IsValid() && Have > 0 ? Lift->Sell(Pawn(), Item, FMath::Min(Count, Have)) : 0;
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (Sold > 0 && Def)
	{
		Say(FText::Format(LOCTEXT("Sold", "Sent up {0} for {1}."), Sold, Money(Sold * Def->SellPrice)));
	}
	else
	{
		Say(LOCTEXT("NothingSold", "Nothing to send up."), true);
	}
}

#undef LOCTEXT_NAMESPACE
