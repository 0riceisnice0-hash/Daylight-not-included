#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Factory/DNIProduceLift.h"
#include "Player/DNIHUD.h"
#include "Story/DNIUIStyle.h"
#include "Story/DNIUpgrades.h"
#include "Story/SDNIScreens.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIUpgradesScreen"

using namespace DNIUI;

void SDNIUpgrades::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	WatchedFarm = Farm();
	if (WatchedFarm.IsValid())
	{
		FarmHandle = WatchedFarm->OnChanged.AddLambda([Weak = TWeakPtr<SDNIUpgrades>(SharedThis(this))]
		{
			if (const TSharedPtr<SDNIUpgrades> This = Weak.Pin())
			{
				This->Rebuild();
			}
		});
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
	const TWeakObjectPtr<ADNIHUD> Hud = InArgs._HUD;
	ChildSlot
	[
		Panel(LOCTEXT("Title", "Upgrades"), LOCTEXT("Keys", "Upgrades last for good.  Esc to close."), 1100.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MinDesiredHeight(420.f).MaxDesiredHeight(560.f)
				[
					SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(List, SVerticalBox)]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(Bold(20.f)).ColorAndOpacity_Lambda([this] { return FSlateColor(bRemarkWarns ? FLinearColor(1.f, 0.45f, 0.16f) : Cream); }).Text_Lambda([this] { return Remark; })
			],
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 18.f, 0.f)
			[
				TextButton(LOCTEXT("ToGoods", "Goods"), FSimpleDelegate::CreateLambda([Hud]
				{
					if (Hud.IsValid()) { Hud->CloseScreen(); Hud->OpenShop(ADNIProduceLift::Get(Hud.Get())); }
				}), true, 24.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Purse])
	];
	Rebuild();
}

SDNIUpgrades::~SDNIUpgrades()
{
	if (WatchedFarm.IsValid())
	{
		WatchedFarm->OnChanged.Remove(FarmHandle);
	}
}

void SDNIUpgrades::Say(const FText& Line, bool bWarn)
{
	Remark = Line;
	bRemarkWarns = bWarn;
}

void SDNIUpgrades::Rebuild()
{
	if (!List.IsValid())
	{
		return;
	}
	List->ClearChildren();
	const UWorld* World = HUD.IsValid() ? HUD->GetWorld() : nullptr;
	UDNIUpgrades* Upgrades = World ? World->GetSubsystem<UDNIUpgrades>() : nullptr;
	if (!Upgrades)
	{
		return;
	}
	TArray<FDNIUpgradeView> Views;
	Upgrades->GetList(Views);
	for (const FDNIUpgradeView& View : Views)
	{
		const FName Id = View.Id;
		const bool bMaxed = View.Price <= 0;
		const TWeakObjectPtr<UDNIUpgrades> Weak = Upgrades;
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SBorder).BorderImage(Slot()).BorderBackgroundColor(FLinearColor(0.085f, 0.052f, 0.030f)).Padding(FMargin(16.f, 10.f, 16.f, 10.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)[ItemIcon(View.Icon, 64.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(STextBlock).Font(Bold(24.f)).ColorAndOpacity(Cream).Text(View.Name)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(Bold(18.f)).ColorAndOpacity(Amber)
							.Text(FText::Format(LOCTEXT("Tier", "{0} of {1}"), View.Tier, View.MaxTier))
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Body(19.f)).ColorAndOpacity(Fade(Cream, 0.85f)).AutoWrapText(true).Text(View.Blurb)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Body(17.f)).ColorAndOpacity(FLinearColor(1.f, 0.55f, 0.25f)).Text(View.Why)
						.Visibility(View.Why.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.f, 0.f, 0.f, 0.f)
				[
					bMaxed
					? StaticCastSharedRef<SWidget>(SNew(STextBlock).Font(Bold(22.f)).ColorAndOpacity(Moss * 3.f).Text(LOCTEXT("Done", "Done")))
					: TextButton(FText::Format(LOCTEXT("BuyFor", "Buy  {0}"), Money(View.Price)), FSimpleDelegate::CreateLambda([this, Weak, Id]
					{
						FText Why;
						if (Weak.IsValid() && Weak->Buy(Id, Why))
						{
							PlayUI(TEXT("UI.Buy"));
							Say(LOCTEXT("Bought", "Upgraded. Everything gets the benefit now."), false);
						}
						else
						{
							PlayUI(TEXT("UI.Error"));
							Say(Why, true);
						}
						Rebuild();
					}), !View.bLocked && View.bAffordable, 22.f, FName(*(TEXT("Upgrade.") + Id.ToString())))
				]
			]
		];
	}
}

#undef LOCTEXT_NAMESPACE
