#include "Story/SDNIHudLayer.h"

#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Factory/DNIPlacementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Player/DNIHUD.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIHud"

using namespace DNIUI;

namespace
{
	constexpr float SlotSize = 74.f;
	constexpr int32 MaxHints = 3;
	constexpr int32 MaxMessages = 4;
	constexpr float MessageSeconds = 5.f;
}

UDNIInventoryComponent* SDNIHudLayer::Bag() const
{
	const APlayerController* PC = HUD.IsValid() ? HUD->GetOwningPlayerController() : nullptr;
	return PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
}

UDNIFarmState* SDNIHudLayer::Farm() const
{
	const UWorld* World = HUD.IsValid() ? HUD->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
}

FName SDNIHudLayer::Building() const
{
	const APlayerController* PC = HUD.IsValid() ? HUD->GetOwningPlayerController() : nullptr;
	const UDNIPlacementComponent* Placement = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	return Placement ? Placement->GetChosen() : FName();
}

UDNIStorySubsystem* SDNIHudLayer::Story() const { return UDNIStorySubsystem::Get(HUD.Get()); }

FDNIHint SDNIHudLayer::HintAt(int32 Index) const
{
	return HUD.IsValid() && HUD->GetHints().IsValidIndex(Index) ? HUD->GetHints()[Index] : FDNIHint();
}

void SDNIHudLayer::Construct(const FArguments& InArgs)
{
	HUD = InArgs._HUD;
	SetVisibility(EVisibility::HitTestInvisible);

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this] { return HUD.IsValid() && HUD->ShowsPlayLayer() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(34.f, 30.f)
		[
			BuildGoal()
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(34.f, 30.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[BuildPurse()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)[BuildOrder()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 18.f, 0.f, 0.f)[SAssignNew(Feed, SVerticalBox)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 26.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)[BuildHints()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)[BuildHeld()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[BuildHotbar()]
		]
	];
}

TSharedRef<SWidget> SDNIHudLayer::BuildGoal()
{
	// Full strength when it changes, then steps back so it does not nag.
	const auto Strength = [this] { return FMath::Lerp(1.f, 0.82f, FMath::Clamp((GoalTime - 6.f) / 2.f, 0.f, 1.f)); };
	return SNew(SBorder)
		.BorderImage(Plate())
		.BorderBackgroundColor_Lambda([Strength] { return FSlateColor(Fade(SteelDark, 0.86f * Strength())); })
		.Padding(FMargin(10.f, 8.f, 18.f, 9.f))
		.Visibility_Lambda([this] { return GoalText.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		.RenderTransform_Lambda([this] { return FSlateRenderTransform(FVector2f(-40.f * FMath::Square(1.f - FMath::Clamp(GoalTime / 0.35f, 0.f, 1.f)), 0.f)); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
			[
				Label(LOCTEXT("Next", "NEXT"), Amber, Ink, 14.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MaxDesiredWidth(430.f)
				[
					SNew(STextBlock).Font(Bold(19.f)).ColorAndOpacity(Cream).AutoWrapText(true).Text_Lambda([this] { return GoalText; })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(Bold(19.f)).ColorAndOpacity(Amber)
				.Text_Lambda([this] { return Story() ? Story()->GetGoalProgress() : FText::GetEmpty(); })
				.Visibility_Lambda([this] { return Story() && !Story()->GetGoalProgress().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildPurse()
{
	return SNew(SBorder)
		.BorderImage(Round())
		.BorderBackgroundColor_Lambda([this] { return FSlateColor(FMath::Lerp(Green, Amber, MoneyPulse * 0.7f)); })
		.Padding(FMargin(14.f, 6.f, 18.f, 7.f))
		.RenderTransformPivot(FVector2D(1.f, 0.f))
		.RenderTransform_Lambda([this] { return FSlateRenderTransform(FScale2f(1.f + 0.09f * MoneyPulse)); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
			[
				ItemIcon(FName(TEXT("Coin")), 34.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Bold(29.f)).ColorAndOpacity(Cream)
				.Text_Lambda([this] { return Money(FMath::RoundToInt32(FMath::Max(0.f, ShownMoney))); })
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildOrder()
{
	const auto Order = [this] { return Story() ? Story()->GetOrder() : nullptr; };
	return SNew(SBorder)
		.BorderImage(Paper())
		.BorderBackgroundColor(PaperTint)
		.Padding(FMargin(14.f, 7.f, 16.f, 9.f))
		.Visibility_Lambda([Order] { return Order() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				ItemIcon(TAttribute<FName>::CreateLambda([Order] { return Order() ? Order()->Item : NAME_None; }), 30.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Body(14.f)).ColorAndOpacity(Fade(Ink, 0.8f))
					.Text_Lambda([Order]
					{
						const FDNIStoryPerson* Who = Order() ? FDNIStoryData::Get().FindPerson(Order()->From) : nullptr;
						return Who ? FText::Format(LOCTEXT("OrderFor", "Order for {0}"), Who->Name) : FText::GetEmpty();
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Bold(19.f)).ColorAndOpacity(Ink)
					.Text_Lambda([this, Order]
					{
						return Order() ? FText::Format(LOCTEXT("OrderCount", "{0} of {1} sent"), Story()->GetOrderProgress(), Order()->Count) : FText::GetEmpty();
					})
				]
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildHints()
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < MaxHints; ++Index)
	{
		const TAttribute<FText> Key = TAttribute<FText>::CreateLambda([this, Index] { return HintAt(Index).Key; });
		Row->AddSlot().AutoWidth().Padding(Index > 0 ? 8.f : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(Round())
			.BorderBackgroundColor(Fade(SteelDark, 0.84f))
			.Padding(FMargin(10.f, 6.f, 14.f, 6.f))
			.Visibility_Lambda([this, Index] { return HintAt(Index).Text.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
				[
					SNew(SBox)
					.Visibility_Lambda([Key] { return Key.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					[
						KeyCap(Key, 15.f)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Bold(18.f)).ColorAndOpacity(Cream).Text_Lambda([this, Index] { return HintAt(Index).Text; })
				]
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SDNIHudLayer::BuildHeld()
{
	FSlateBrush Trough = *Round();
	Trough.TintColor = FSlateColor(Fade(Cream, 0.18f));
	static const FProgressBarStyle& GaugeStyle = *new FProgressBarStyle(FProgressBarStyle()
		.SetBackgroundImage(Trough).SetFillImage(*Round()).SetMarqueeImage(*Round()).SetEnableFillAnimation(false));
	const auto Held = [this] { return Bag() ? Bag()->GetHeld() : FDNIStack(); };
	const auto State = [this] { return HUD.IsValid() ? HUD->GetHeldState() : FDNIHeldState(); };
	const auto HasNote = [State] { return !State().Note.IsEmpty(); };

	return SNew(SBorder)
		.BorderImage(Round())
		.BorderBackgroundColor(Fade(SteelDark, 0.78f))
		.Padding(FMargin(14.f, 4.f, 14.f, 6.f))
		// The name shows for a moment after switching; a gauge or a remark stays as long as it matters.
		.Visibility_Lambda([this, Held, State, HasNote]
		{
			return !Building().IsNone() || HasNote() || (!Held().IsEmpty() && (SelectTime < 2.5f || State().Gauge >= 0.f)) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Bold(17.f)).ColorAndOpacity(Cream).Text_Lambda([this, Held] { return ItemName(Building().IsNone() ? Held().Item : Building()); })
				// A remark can come with empty hands, while aiming a mounted mirror.
				.Visibility_Lambda([this, Held] { return Building().IsNone() && Held().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			]
			// Where the next one comes from: the bag first, then the purse.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Bold(16.f)).ColorAndOpacity(Amber)
				.Visibility_Lambda([this] { return Building().IsNone() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				.Text_Lambda([this]
				{
					const FName Item = Building();
					const int32 InBag = Bag() ? Bag()->CountOf(Item) : 0;
					const FDNIItemDef* Def = DNIItems::Find(Item);
					return InBag > 0 ? FText::Format(LOCTEXT("BuildBag", "{0} in bag"), InBag)
						: Def ? FText::Format(LOCTEXT("BuildPrice", "{0} coins each"), Money(Def->Price)) : FText::GetEmpty();
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 1.f)
			[
				SNew(SBox).WidthOverride(168.f).HeightOverride(9.f)
				.Visibility_Lambda([State] { return State().Gauge >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(SProgressBar)
					.Style(&GaugeStyle)
					.BorderPadding(FVector2D::ZeroVector)
					.FillColorAndOpacity_Lambda([State] { return FSlateColor(State().bWarn ? Red : FLinearColor(0.13f, 0.42f, 0.56f)); })
					.Percent_Lambda([State] { return TOptional<float>(FMath::Clamp(State().Gauge, 0.f, 1.f)); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Body(16.f))
				.ColorAndOpacity_Lambda([State] { return FSlateColor(State().bWarn ? FLinearColor(1.f, 0.46f, 0.16f) : Cream); })
				.Text_Lambda([State] { return State().Note; })
				.Visibility_Lambda([HasNote] { return HasNote() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildHotbar()
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < UDNIInventoryComponent::HotbarSlots; ++Index)
	{
		Row->AddSlot().AutoWidth().Padding(3.f, 0.f)[BuildHotbarSlot(Index)];
	}
	return SNew(SBorder).BorderImage(Plate()).BorderBackgroundColor(Fade(SteelMid, 0.9f)).Padding(FMargin(8.f, 8.f, 8.f, 9.f))[Row];
}

TSharedRef<SWidget> SDNIHudLayer::BuildHotbarSlot(int32 Index)
{
	const auto Stack = [this, Index] { return Bag() ? Bag()->GetSlot(Index) : FDNIStack(); };
	const auto Chosen = [this, Index] { return Bag() && Bag()->GetSelected() == Index && Building().IsNone(); };
	return SNew(SBox).WidthOverride(SlotSize).HeightOverride(SlotSize)
		.RenderTransform_Lambda([Chosen] { return FSlateRenderTransform(FVector2f(0.f, Chosen() ? -5.f : 0.f)); })
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(Slot())
				.ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? FLinearColor(0.30f, 0.27f, 0.20f) : FLinearColor(0.075f, 0.088f, 0.092f)); })
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				ItemIcon(TAttribute<FName>::CreateLambda([Stack] { return Stack().IsEmpty() ? FName() : Stack().Item; }), 60.f)
			]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(6.f, 2.f)
			[
				SNew(STextBlock).Font(Bold(13.f)).Text(FText::AsNumber(Index + 1))
				.ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(Fade(Ink, 0.9f))
				.ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Amber : Fade(Cream, 0.7f)); })
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(4.f, 3.f)
			[
				SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(Ink, 0.88f)).Padding(FMargin(5.f, 0.f))
				.Visibility_Lambda([Stack] { return Stack().Count > 1 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(STextBlock).Font(Bold(16.f)).ColorAndOpacity(Cream).Text_Lambda([Stack] { return FText::AsNumber(Stack().Count); })
				]
			]
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(Ring()).ColorAndOpacity(Amber)
				.Visibility_Lambda([Chosen] { return Chosen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			]
		];
}

void SDNIHudLayer::Notify(const FText& Text, FName Icon)
{
	for (const TSharedPtr<FMessage>& Old : Messages)
	{
		if (Old->Text.EqualTo(Text))
		{
			++Old->Times;
			Old->Age = FMath::Min(Old->Age, 0.3f);
			return;
		}
	}
	const TSharedPtr<FMessage> New = MakeShared<FMessage>();
	New->Text = Text;
	New->Icon = Icon;
	const TWeakPtr<FMessage> Weak = New;
	const auto Alpha = [Weak]
	{
		const TSharedPtr<FMessage> M = Weak.Pin();
		return M ? FMath::Min(FMath::Clamp(M->Age / 0.18f, 0.f, 1.f), FMath::Clamp((MessageSeconds - M->Age) / 0.5f, 0.f, 1.f)) : 0.f;
	};
	Feed->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 0.f, 0.f, 7.f)
	[
		SAssignNew(New->Widget, SBorder)
		.BorderImage(Round())
		.BorderBackgroundColor(Fade(SteelDark, 0.84f))
		.Padding(FMargin(10.f, 5.f, 14.f, 6.f))
		.ColorAndOpacity_Lambda([Alpha] { return FLinearColor(1.f, 1.f, 1.f, Alpha()); })
		.RenderOpacity(1.f)
		.RenderTransform_Lambda([Alpha] { return FSlateRenderTransform(FVector2f(26.f * (1.f - Alpha()), 0.f)); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SBox).Visibility(Icon.IsNone() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)[ItemIcon(Icon, 30.f)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MaxDesiredWidth(380.f)
				[
					SNew(STextBlock).Font(Bold(17.f)).ColorAndOpacity(Cream).AutoWrapText(true)
					.Text_Lambda([Weak]
					{
						const TSharedPtr<FMessage> M = Weak.Pin();
						if (!M)
						{
							return FText::GetEmpty();
						}
						return M->Times > 1 ? FText::Format(LOCTEXT("Times", "{0}  x{1}"), M->Text, M->Times) : M->Text;
					})
				]
			]
		]
	];
	Messages.Add(New);
	if (Messages.Num() > MaxMessages)
	{
		Feed->RemoveSlot(Messages[0]->Widget.ToSharedRef());
		Messages.RemoveAt(0);
	}
}

void SDNIHudLayer::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	if (!HUD.IsValid())
	{
		return;
	}
	if (const UDNIFarmState* State = Farm())
	{
		const float Target = static_cast<float>(State->GetMoney());
		if (ShownMoney < 0.f)
		{
			ShownMoney = Target;
		}
		if (FMath::Abs(Target - ShownMoney) > 0.01f)
		{
			// Counts up over about half a second, whatever the sum.
			MoneyPulse = Target > ShownMoney ? 1.f : MoneyPulse;
			ShownMoney = FMath::FInterpConstantTo(FMath::FInterpTo(ShownMoney, Target, DeltaTime, 9.f), Target, DeltaTime, 4.f);
		}
	}
	MoneyPulse = FMath::FInterpTo(MoneyPulse, 0.f, DeltaTime, 5.f);

	GoalTime += DeltaTime;
	const UDNIStorySubsystem* S = Story();
	const FText NewGoal = S && S->GetGoal() ? S->GetGoal()->Text : FText::GetEmpty();
	if (!NewGoal.EqualTo(GoalText))
	{
		GoalText = NewGoal;
		GoalTime = 0.f;
	}

	SelectTime += DeltaTime;
	if (const UDNIInventoryComponent* Inventory = Bag(); Inventory && Inventory->GetSelected() != LastSelected)
	{
		LastSelected = Inventory->GetSelected();
		SelectTime = 0.f;
	}

	for (int32 i = Messages.Num() - 1; i >= 0; --i)
	{
		Messages[i]->Age += DeltaTime;
		if (Messages[i]->Age >= MessageSeconds)
		{
			Feed->RemoveSlot(Messages[i]->Widget.ToSharedRef());
			Messages.RemoveAt(i);
		}
	}
}

#undef LOCTEXT_NAMESPACE
