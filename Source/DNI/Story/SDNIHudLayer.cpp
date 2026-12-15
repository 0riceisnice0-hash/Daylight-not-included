#include "Story/SDNIHudLayer.h"

#include "Core/DNIGame.h"
#include "Engine/World.h"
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
	constexpr float SlotSize = 84.f;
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

UDNIStorySubsystem* SDNIHudLayer::Story() const { return UDNIStorySubsystem::Get(HUD.Get()); }

FDNIHint SDNIHudLayer::HintAt(int32 Index) const
{
	return HUD.IsValid() && HUD->GetHints().IsValidIndex(Index) ? HUD->GetHints()[Index] : FDNIHint();
}

void SDNIHudLayer::Construct(const FArguments& InArgs)
{
	HUD = InArgs._HUD;
	SetVisibility(EVisibility::HitTestInvisible);

	const auto Calm = [this] { return IsAiming() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; };
	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this] { return HUD.IsValid() && HUD->ShowsPlayLayer() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(34.f, 30.f)
		[
			SNew(SBox).Visibility_Lambda(Calm)[BuildGoal()]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(34.f, 30.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[BuildPurse()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)[SNew(SBox).Visibility_Lambda(Calm)[BuildOrder()]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(Moss, 0.9f)).Padding(FMargin(14.f, 5.f, 16.f, 6.f))
				.Visibility_Lambda([this] { return ProgressAge < 7.f && !ProgressLine.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(STextBlock).Font(Bold(20.f)).ColorAndOpacity(Cream).Text_Lambda([this] { return ProgressLine; })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 18.f, 0.f, 0.f)[SAssignNew(Feed, SVerticalBox)]
		]
		// The tutorial card sits at the top centre so it never covers the held tool at the bottom right.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 30.f, 0.f, 0.f)
		[
			BuildTutorialCard()
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 190.f, 0.f, 0.f)
		[
			BuildBigToast()
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			BuildCentre()
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 26.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)[BuildHints()]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)[SNew(SBox).Visibility_Lambda(Calm)[BuildHeld()]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda(Calm)[BuildHotbar()]]
		]
	];
}

bool SDNIHudLayer::IsAiming() const { return HUD.IsValid() && HUD->GetAimHud().bActive; }

void SDNIHudLayer::GatherGoals(TArray<FGoalRow>& Out) const
{
	Out.Reset();
	const UDNIStorySubsystem* S = Story();
	if (!S)
	{
		return;
	}
	TArray<FDNIGoalView> Views;
	S->GetGoals(Views, 3);
	for (const FDNIGoalView& View : Views)
	{
		FGoalRow Row;
		Row.Text = View.Text;
		Row.Progress = View.Progress;
		Row.bTutorial = View.bTutorial;
		Out.Add(Row);
	}
}

TSharedRef<SWidget> SDNIHudLayer::BuildGoalRow(int32 Index)
{
	const auto Row = [this, Index] { return Goals.IsValidIndex(Index) ? Goals[Index] : FGoalRow(); };
	const float TextSize = Index == 0 ? 22.f : 18.f;
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this, Index] { return Goals.IsValidIndex(Index) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 5.f, 10.f, 0.f)
		[
			SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)
			[
				SNew(SImage).Image(Round()).ColorAndOpacity(Index == 0 ? Amber : Fade(Cream, 0.45f))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SBox).MaxDesiredWidth(430.f)
			[
				SNew(STextBlock).Font(Bold(TextSize)).AutoWrapText(true)
				.ColorAndOpacity(Index == 0 ? Cream : Fade(Cream, 0.7f))
				.ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(Fade(Ink, 0.8f))
				.Text_Lambda([Row] { return Row().Text; })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f)
		[
			SNew(STextBlock).Font(Bold(TextSize)).ColorAndOpacity(Amber).Text_Lambda([Row] { return Row().Progress; })
			.Visibility_Lambda([Row] { return Row().Progress.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildGoal()
{
	// Full strength when it changes, then steps back so it does not nag.
	const auto Strength = [this] { return FMath::Lerp(1.f, 0.85f, FMath::Clamp((GoalTime - 6.f) / 2.f, 0.f, 1.f)); };
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 i = 0; i < 3; ++i)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, i > 0 ? 6.f : 0.f, 0.f, 0.f)[BuildGoalRow(i)];
	}
	return SNew(SBorder)
		.BorderImage(Plate())
		.BorderBackgroundColor_Lambda([Strength] { return FSlateColor(Fade(SteelDark, 0.82f * Strength())); })
		.Padding(FMargin(18.f, 12.f, 22.f, 14.f))
		.Visibility_Lambda([this] { return Goals.Num() == 0 ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		.RenderTransform_Lambda([this] { return FSlateRenderTransform(FVector2f(-40.f * FMath::Square(1.f - FMath::Clamp(GoalTime / 0.35f, 0.f, 1.f)), 0.f)); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock).Text(LOCTEXT("GoalsHead", "TO DO")).Font(Bold(15.f)).ColorAndOpacity(Amber)
			]
			+ SVerticalBox::Slot().AutoHeight()[Rows]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildBigToast()
{
	const auto Alpha = [this] { return FMath::Min(FMath::Clamp(BigAge / 0.25f, 0.f, 1.f), FMath::Clamp((4.2f - BigAge) / 0.6f, 0.f, 1.f)); };
	return SNew(SBorder)
		.BorderImage(Plate())
		.BorderBackgroundColor(Fade(SteelDark, 0.9f))
		.Padding(FMargin(28.f, 14.f, 34.f, 16.f))
		.Visibility_Lambda([this] { return BigAge < 4.8f && !BigTitle.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.ColorAndOpacity_Lambda([Alpha] { return FLinearColor(1.f, 1.f, 1.f, Alpha()); })
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([this] { return FSlateRenderTransform(FScale2f(1.f + 0.12f * FMath::Square(1.f - FMath::Clamp(BigAge / 0.3f, 0.f, 1.f)))); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
			[
				SNew(SBox).Visibility_Lambda([this] { return BigIcon.IsNone() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					ItemIcon(TAttribute<FName>::CreateLambda([this] { return BigIcon; }), 54.f)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Bold(34.f)).ColorAndOpacity(Amber).Text_Lambda([this] { return BigTitle; })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Body(20.f)).ColorAndOpacity(Cream).Text_Lambda([this] { return BigSub; })
					.Visibility_Lambda([this] { return BigSub.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				]
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildTutorialCard()
{
	const auto Prompt = [this] { return Story() ? Story()->GetTutorialPrompt() : FText::GetEmpty(); };
	const auto Key = [this] { return Story() ? Story()->GetTutorialKey() : FText::GetEmpty(); };
	return SNew(SBorder).BorderImage(Plate()).BorderBackgroundColor(Fade(SteelDark, 0.9f)).Padding(FMargin(22.f, 14.f, 28.f, 16.f))
		.Visibility_Lambda([this, Prompt] { return IsAiming() || Prompt().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
			[
				SNew(SBox).Visibility_Lambda([Key] { return Key().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					KeyCap(TAttribute<FText>::CreateLambda(Key), 24.f)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MaxDesiredWidth(640.f)
				[
					SNew(STextBlock).Font(Bold(26.f)).ColorAndOpacity(Cream).AutoWrapText(true).Text_Lambda(Prompt)
				]
			]
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildCentre()
{
	const auto Hud = [this]() -> const ADNIHUD* { return HUD.Get(); };
	const auto Calm = [this] { return IsAiming() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; };
	return SNew(SOverlay)
		// Interaction prompt, under the crosshair.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 118.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(SteelDark, 0.82f)).Padding(FMargin(12.f, 7.f, 18.f, 8.f))
				.Visibility_Lambda([Hud, this] { return IsAiming() || !Hud() || Hud()->GetPromptVerb().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
					[
						SNew(SBox).Visibility_Lambda([Hud] { return Hud() && !Hud()->GetPromptKey().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							KeyCap(TAttribute<FText>::CreateLambda([Hud] { return Hud() ? Hud()->GetPromptKey() : FText::GetEmpty(); }), 20.f)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(Bold(22.f)).ColorAndOpacity(Cream).Text_Lambda([Hud] { return Hud() ? Hud()->GetPromptVerb() : FText::GetEmpty(); })
					]
				]
			]
			// Hold ring as a bar while digging up.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(180.f).HeightOverride(10.f)
				.Visibility_Lambda([Hud] { return Hud() && Hud()->GetHoldProgress() > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SImage).Image(Round()).ColorAndOpacity(Fade(Ink, 0.7f))]
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						SNew(SBox).WidthOverride(180.f)
						.RenderTransformPivot(FVector2D(0.f, 0.5f))
						.RenderTransform_Lambda([Hud] { return FSlateRenderTransform(FScale2f(FMath::Clamp(Hud() ? Hud()->GetHoldProgress() : 0.f, 0.f, 1.f), 1.f)); })
						[SNew(SImage).Image(Round()).ColorAndOpacity(Amber)]
					]
				]
			]
		]
		// Ghost cost readout, to the right of the crosshair.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(330.f, 0.f, 0.f, 0.f)
		[
			SNew(SBorder).BorderImage(Round())
			.BorderBackgroundColor_Lambda([Hud]
			{
				const FDNIGhostReadout* G = Hud() ? &Hud()->GetGhostReadout() : nullptr;
				return FSlateColor(!G || !G->bValid ? Fade(Red, 0.9f) : !G->bAffordable ? Fade(FLinearColor(0.55f, 0.28f, 0.03f), 0.92f) : Fade(Moss, 0.9f));
			})
			.Padding(FMargin(16.f, 9.f, 20.f, 10.f))
			.Visibility_Lambda([Hud] { return Hud() && Hud()->GetGhostReadout().bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[ItemIcon(FName(TEXT("Coin")), 28.f)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(Bold(26.f)).ColorAndOpacity(Cream)
						.Text_Lambda([Hud]
						{
							const FDNIGhostReadout* G = Hud() ? &Hud()->GetGhostReadout() : nullptr;
							if (!G) { return FText::GetEmpty(); }
							if (G->Cost <= 0) { return LOCTEXT("Free", "Free"); }
							return G->Count > 1 ? FText::Format(LOCTEXT("CostMany", "{0}   ({1} pieces)"), Money(G->Cost), G->Count) : Money(G->Cost);
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Body(18.f)).ColorAndOpacity(Cream).AutoWrapText(true)
					.Text_Lambda([Hud] { return Hud() ? Hud()->GetGhostReadout().Note : FText::GetEmpty(); })
					.Visibility_Lambda([Hud] { return Hud() && !Hud()->GetGhostReadout().Note.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			]
		]
		// Aim mode panel.
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			BuildAimPanel()
		];
}

TSharedRef<SWidget> SDNIHudLayer::BuildAimPanel()
{
	const auto Aim = [this]() -> const FDNIAimHud& { static const FDNIAimHud None; return HUD.IsValid() ? HUD->GetAimHud() : None; };
	const auto Stat = [Aim](const FText& Name, TFunction<FText()> Value, TFunction<FSlateColor()> Colour) -> TSharedRef<SWidget>
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(Name).Font(Body(15.f)).ColorAndOpacity(Fade(Cream, 0.7f))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Bold(30.f)).ColorAndOpacity_Lambda([Colour] { return Colour(); }).Text_Lambda([Value] { return Value(); })
			];
	};
	const auto Hint = [](const TCHAR* Key, const FText& Words) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[KeyCap(FText::FromString(Key), 16.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 22.f, 0.f)
			[
				SNew(STextBlock).Text(Words).Font(Bold(18.f)).ColorAndOpacity(Cream)
			];
	};
	return SNew(SOverlay)
		.Visibility_Lambda([this] { return IsAiming() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		// Title at the top.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 34.f, 0.f, 0.f)
		[
			SNew(SBorder).BorderImage(Plate()).BorderBackgroundColor(Fade(SteelDark, 0.82f)).Padding(FMargin(26.f, 10.f, 26.f, 12.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(Bold(26.f)).ColorAndOpacity(Amber)
					.Text_Lambda([Aim] { return Aim().Title.IsEmpty() ? LOCTEXT("Aiming", "Aiming") : Aim().Title; })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(Bold(17.f)).ColorAndOpacity(Cream)
					.Text_Lambda([Aim] { return Aim().bPrecision ? LOCTEXT("Precise", "Precision aim: fine control") : LOCTEXT("Free", "Move the mouse to aim the beam"); })
				]
			]
		]
		// Numbers and keys at the bottom.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 34.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 14.f)
			[
				SNew(SBorder).BorderImage(Plate()).BorderBackgroundColor(Fade(SteelDark, 0.86f)).Padding(FMargin(34.f, 12.f, 34.f, 14.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 44.f, 0.f)
					[
						Stat(LOCTEXT("Target", "Target cell"),
							[Aim] { return Aim().bHasTarget ? FText::Format(LOCTEXT("Cell", "{0}, {1}"), Aim().TargetCell.X, Aim().TargetCell.Y) : LOCTEXT("NoCell", "none"); },
							[Aim] { return FSlateColor(Aim().bHasTarget ? Cream : Fade(Cream, 0.5f)); })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 44.f, 0.f)
					[
						Stat(LOCTEXT("Arrives", "Arrives"),
							[Aim] { return Aim().bHasTarget ? FText::Format(LOCTEXT("Pct", "{0}%"), FMath::RoundToInt32(Aim().ArrivesPct * 100.f)) : LOCTEXT("Dash", "-"); },
							[Aim] { return FSlateColor(Aim().ArrivesPct > 0.6f ? FLinearColor(0.55f, 0.85f, 0.35f) : Aim().ArrivesPct > 0.3f ? Amber : FLinearColor(1.f, 0.45f, 0.2f)); })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 44.f, 0.f)
					[
						Stat(LOCTEXT("Distance", "Distance"),
							[Aim] { return FText::Format(LOCTEXT("Metres", "{0} m"), FText::AsNumber(FMath::RoundToFloat(Aim().DistanceM * 10.f) / 10.f)); },
							[] { return FSlateColor(Cream); })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						Stat(LOCTEXT("Feeds", "Feeds"),
							[Aim] { return FText::Format(LOCTEXT("FedCount", "{0}"), Aim().Fed.Num()); },
							[Aim] { return FSlateColor(Aim().Fed.Num() > 0 ? Cream : Fade(Cream, 0.5f)); })
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(SteelDark, 0.82f)).Padding(FMargin(18.f, 8.f, 0.f, 8.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Hint(TEXT("E"), LOCTEXT("HConfirm", "Done"))]
					+ SHorizontalBox::Slot().AutoWidth()[Hint(TEXT("Right mouse"), LOCTEXT("HPrecise", "Hold for precision"))]
					+ SHorizontalBox::Slot().AutoWidth()[Hint(TEXT("Q"), LOCTEXT("HSnap", "Snap to cell"))]
					+ SHorizontalBox::Slot().AutoWidth()[Hint(TEXT("Arrows"), LOCTEXT("HNudge", "Nudge"))]
					+ SHorizontalBox::Slot().AutoWidth()[Hint(TEXT("Wheel"), LOCTEXT("HZoom", "Zoom"))]
				]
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
			return HasNote() || (!Held().IsEmpty() && (SelectTime < 2.5f || State().Gauge >= 0.f)) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Bold(17.f)).ColorAndOpacity(Cream).Text_Lambda([Held] { return ItemName(Held().Item); })
				// A remark can come with empty hands, while aiming a mounted mirror.
				.Visibility_Lambda([Held] { return Held().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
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
	const auto Chosen = [this, Index] { return Bag() && Bag()->GetSelected() == Index; };
	return SNew(SBox).WidthOverride(SlotSize).HeightOverride(SlotSize)
		.RenderTransform_Lambda([Chosen] { return FSlateRenderTransform(FVector2f(0.f, Chosen() ? -5.f : 0.f)); })
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(Slot())
				.ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? FLinearColor(0.34f, 0.22f, 0.10f) : FLinearColor(0.10f, 0.062f, 0.036f)); })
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

void SDNIHudLayer::NotifyBig(const FText& Title, const FText& Sub, FName Icon)
{
	BigTitle = Title;
	BigSub = Sub;
	BigIcon = Icon;
	BigAge = 0.f;
}

void SDNIHudLayer::NotifyProgress(const FText& Text)
{
	ProgressLine = Text;
	ProgressAge = 0.f;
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
	BigAge += DeltaTime;
	ProgressAge += DeltaTime;
	GoalsRefresh -= DeltaTime;
	if (GoalsRefresh <= 0.f)
	{
		GoalsRefresh = 0.2f;
		GatherGoals(Goals);
	}
	const FText NewGoal = Goals.Num() > 0 ? Goals[0].Text : FText::GetEmpty();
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
