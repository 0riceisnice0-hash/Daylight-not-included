#include "Story/SDNIScreens.h"

#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/DragAndDrop.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Player/DNIHUD.h"
#include "Save/DNISaveSubsystem.h"
#include "Story/DNIStorySubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIScreens"

using namespace DNIUI;

// ---------------------------------------------------------------- shared

void SDNIScreen::Begin(TWeakObjectPtr<ADNIHUD> InHUD)
{
	HUD = InHUD;
	RegisterActiveTimer(0.1f, FWidgetActiveTimerDelegate::CreateSP(this, &SDNIScreen::KeepFocus));
}

EActiveTimerReturnType SDNIScreen::KeepFocus(double, float)
{
	// Alt-tab and window changes can take the keyboard away. A settings panel on top keeps it.
	const bool bOnTop = !HUD.IsValid() || !HUD->IsSettingsOpen();
	if (bOnTop && FApp::HasFocus() && !HasKeyboardFocus() && !FSlateApplication::Get().IsDragDropping())
	{
		FSlateApplication::Get().SetKeyboardFocus(AsShared());
	}
	return EActiveTimerReturnType::Continue;
}

FReply SDNIScreen::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	if (HandleKey(Event))
	{
		return FReply::Handled();
	}
	if (IsClosingKey(Event.GetKey()) && !Event.IsRepeat())
	{
		ClosingKey = Event.GetKey();
		return FReply::Handled();
	}
	return Event.IsAltDown() || Event.IsControlDown() ? FReply::Unhandled() : FReply::Handled();
}

FReply SDNIScreen::OnKeyUp(const FGeometry&, const FKeyEvent& Event)
{
	// The press that opened the screen is released here too; only a press that began here closes it.
	if (ClosingKey.IsValid() && Event.GetKey() == ClosingKey)
	{
		ClosingKey = FKey();
		Close();
	}
	return FReply::Handled();
}

FReply SDNIScreen::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}

void SDNIScreen::Close()
{
	if (HUD.IsValid())
	{
		HUD->CloseScreen();
	}
}

APawn* SDNIScreen::Pawn() const
{
	const APlayerController* PC = HUD.IsValid() ? HUD->GetOwningPlayerController() : nullptr;
	return PC ? PC->GetPawn() : nullptr;
}

UDNIInventoryComponent* SDNIScreen::Bag() const
{
	const APawn* Body = Pawn();
	return Body ? Body->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
}

UDNIFarmState* SDNIScreen::Farm() const
{
	const UWorld* World = HUD.IsValid() ? HUD->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
}

UDNIStorySubsystem* SDNIScreen::Story() const { return UDNIStorySubsystem::Get(HUD.Get()); }

TSharedRef<SWidget> SDNIScreen::Panel(const FText& Title, const FText& Footer, float Width, TSharedRef<SWidget> Content, TSharedPtr<SWidget> Corner)
{
	return SNew(SBorder)
		.BorderImage(White())
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(Width)
			[
				SNew(SBorder)
				.BorderImage(Plate())
				.BorderBackgroundColor(FLinearColor(0.030f, 0.038f, 0.041f, 0.985f))
				.Padding(FMargin(46.f, 28.f, 46.f, 26.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Title, Cream, Ink, 26.f)]
						+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)[Corner ? Corner.ToSharedRef() : SNullWidget::NullWidget]
					]
					+ SVerticalBox::Slot().AutoHeight()[Content]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(Footer).Font(Body(15.f)).ColorAndOpacity(Fade(Cream, 0.75f))
					]
				]
			]
		];
}

// ---------------------------------------------------------------- main menu

void SDNIMainMenu::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	const FText* Tagline = FDNIStoryData::Get().Lines.Find(TEXT("tagline"));
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBox).WidthOverride(640.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(0.9f)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(84.f, 0.f, 0.f, 0.f)
				[
					SNew(SBorder)
					.BorderImage(Sign())
					.BorderBackgroundColor(Cream)
					.Padding(FMargin(30.f, 16.f, 34.f, 18.f))
					.RenderTransformPivot(FVector2D(0.f, 0.5f))
					.RenderTransform(FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(-1.6f))))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(LOCTEXT("Title1", "DAYLIGHT")).Font(Stencil(62.f)).ColorAndOpacity(Ink)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, -10.f, 0.f, 0.f)
						[
							SNew(STextBlock).Text(LOCTEXT("Title2", "NOT INCLUDED")).Font(Stencil(38.f)).ColorAndOpacity(Red)
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(112.f, 14.f, 0.f, 34.f)
				[
					SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(14.f, 4.f, 16.f, 6.f))
					.RenderTransformPivot(FVector2D(0.f, 0.5f))
					.RenderTransform(FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(0.9f))))
					[
						SNew(STextBlock).Text(Tagline ? *Tagline : FText::GetEmpty()).Font(Hand(TEXT("typed"), 17.f)).ColorAndOpacity(Ink)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(84.f, 0.f, 60.f, 0.f)
				[
					SNew(SBox).MinDesiredHeight(390.f)[SAssignNew(List, SVerticalBox)]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
			]
		]
	];
	GoTo(EPage::Front);
}

void SDNIMainMenu::GoTo(EPage NewPage, int32 Slot)
{
	Page = NewPage;
	Entries.Reset();
	Selected = 0;
	Heading = FText::GetEmpty();
	UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(HUD.Get());
	const TWeakObjectPtr<ADNIHUD> Hud = HUD;

	const auto Describe = [](const FDNISaveSlotInfo& Info)
	{
		if (Info.bUnreadable)
		{
			return LOCTEXT("Unreadable", "Cannot be read");
		}
		const int32 Minutes = FMath::FloorToInt32(Info.PlaySeconds / 60.f);
		return FText::Format(LOCTEXT("SlotDetail", "{0}   {1} min   {2} in the tin"), FText::AsDateTime(Info.SavedAt, EDateTimeStyle::Short, EDateTimeStyle::Short, FText::GetInvariantTimeZone()), Minutes, Money(Info.Money));
	};
	const auto FarmName = [](int32 Index) { return FText::Format(LOCTEXT("FarmName", "Farm {0}"), Index + 1); };
	// SavedAt is already local time, so it must not be shifted again when shown.

	switch (Page)
	{
	case EPage::Front:
	{
		if (Save && Save->CanContinue())
		{
			Entries.Add({ LOCTEXT("Continue", "Continue"), Describe(Save->GetSlotInfo(Save->GetLatestSlot())), [Hud] { if (Hud.IsValid()) { Hud->ContinueGame(); } } });
		}
		Entries.Add({ LOCTEXT("NewGame", "New game"), FText::GetEmpty(), [this, Save, Hud]
		{
			const int32 Free = Save ? Save->GetFreeSlot() : 0;
			if (Free == INDEX_NONE)
			{
				GoTo(EPage::Overwrite);
			}
			else if (Hud.IsValid())
			{
				Hud->OpenCustomise(Free);
			}
		} });
		bool bAny = false;
		if (Save)
		{
			for (const FDNISaveSlotInfo& Info : Save->GetSlots())
			{
				bAny |= Info.bUsed || Info.bUnreadable;
			}
		}
		if (bAny)
		{
			Entries.Add({ LOCTEXT("Farms", "Farms"), FText::GetEmpty(), [this] { GoTo(EPage::Farms); } });
		}
		Entries.Add({ LOCTEXT("Settings", "Settings"), FText::GetEmpty(), [Hud] { if (Hud.IsValid()) { Hud->OpenSettings(); } } });
		Entries.Add({ LOCTEXT("Quit", "Quit"), FText::GetEmpty(), [Hud]
		{
			if (Hud.IsValid())
			{
				UKismetSystemLibrary::QuitGame(Hud.Get(), Hud->GetOwningPlayerController(), EQuitPreference::Quit, false);
			}
		} });
		break;
	}
	case EPage::Farms:
	case EPage::Overwrite:
	{
		const bool bOverwrite = Page == EPage::Overwrite;
		Heading = bOverwrite ? LOCTEXT("ChooseOverwrite", "All five plots are taken. Build over which?") : LOCTEXT("YourFarms", "Your farms");
		for (const FDNISaveSlotInfo& Info : Save ? Save->GetSlots() : TArray<FDNISaveSlotInfo>())
		{
			if (!Info.bUsed && !Info.bUnreadable)
			{
				continue;
			}
			const int32 Index = Info.Slot;
			if (bOverwrite)
			{
				Entries.Add({ FarmName(Index), Describe(Info), [this, Hud, Index]
				{
					AskThen(FText::Format(LOCTEXT("OverwriteAsk", "Farm {0} will be gone for good once the new one is first saved."), Index + 1), LOCTEXT("OverwriteYes", "Build over it"), EPage::Overwrite,
						[Hud, Index] { if (Hud.IsValid()) { Hud->OpenCustomise(Index); } });
				} });
				continue;
			}
			if (!Info.bUnreadable)
			{
				Entries.Add({ FarmName(Index), Describe(Info), [Hud, Index] { if (Hud.IsValid()) { Hud->LoadFarm(Index); } } });
			}
			Entries.Add({ FText::Format(LOCTEXT("DeleteFarm", "Delete farm {0}"), Index + 1), Info.bUnreadable ? Describe(Info) : FText::GetEmpty(), [this, Save, Index]
			{
				AskThen(FText::Format(LOCTEXT("DeleteAsk", "Delete farm {0} for good?"), Index + 1), LOCTEXT("DeleteYes", "Delete it"), EPage::Farms,
					[this, Save, Index]
					{
						Save->DeleteSlot(Index);
						GoTo(EPage::Farms);
					});
			}, true });
		}
		Entries.Add({ LOCTEXT("Back", "Back"), FText::GetEmpty(), [this] { GoTo(EPage::Front); } });
		break;
	}
	case EPage::Confirm:
		Heading = ConfirmText;
		Entries.Add({ LOCTEXT("No", "No, go back"), FText::GetEmpty(), [this] { GoTo(ConfirmBack); } });
		Entries.Add({ ConfirmYes, FText::GetEmpty(), ConfirmDo, true });
		break;
	}
	Rebuild();
}

void SDNIMainMenu::AskThen(const FText& Question, const FText& Yes, EPage Back, TFunction<void()> Do)
{
	ConfirmText = Question;
	ConfirmYes = Yes;
	ConfirmBack = Back;
	ConfirmDo = MoveTemp(Do);
	GoTo(EPage::Confirm);
}

void SDNIMainMenu::Rebuild()
{
	List->ClearChildren();
	if (!Heading.IsEmpty())
	{
		List->AddSlot().AutoHeight().Padding(4.f, 0.f, 0.f, 12.f)
		[
			SNew(STextBlock).Text(Heading).Font(Bold(21.f)).ColorAndOpacity(Cream).AutoWrapText(true)
			.ShadowOffset(FVector2D(1.f, 2.f)).ShadowColorAndOpacity(Fade(Ink, 0.9f))
		];
	}
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 7.f)[MakeEntry(Index)];
	}
}

TSharedRef<SWidget> SDNIMainMenu::MakeEntry(int32 Index)
{
	const FDNIMenuEntry& Entry = Entries[Index];
	const bool bDanger = Entry.bDanger;
	const bool bHasDetail = !Entry.Detail.IsEmpty();
	const auto Chosen = [this, Index] { return Selected == Index; };
	return SNew(SBorder)
		.BorderImage(Plate())
		.BorderBackgroundColor_Lambda([Chosen, bDanger] { return FSlateColor(Chosen() ? (bDanger ? Red : Amber) : Fade(SteelDark, 0.82f)); })
		.Padding(0.f)
		.RenderTransform_Lambda([Chosen] { return FSlateRenderTransform(FVector2f(Chosen() ? 12.f : 0.f, 0.f)); })
		.OnMouseMove_Lambda([this, Index](const FGeometry&, const FPointerEvent& Event)
		{
			if (!Event.GetCursorDelta().IsZero())
			{
				Selected = Index;
			}
			return FReply::Unhandled();
		})
		[
			SNew(SButton)
			.ButtonStyle(&BareButton())
			.IsFocusable(false)
			.ContentPadding(FMargin(44.f, 9.f, 40.f, 11.f))
			.OnClicked_Lambda([this, Index]
			{
				// Copied, because acting usually rebuilds the list.
				if (Entries.IsValidIndex(Index))
				{
					const TFunction<void()> Do = Entries[Index].Do;
					Do();
				}
				return FReply::Handled();
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Entry.Text).Font(Stencil(bDanger ? 18.f : 25.f))
					.ColorAndOpacity_Lambda([Chosen, bDanger] { return FSlateColor(Chosen() && !bDanger ? Ink : Cream); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Entry.Detail).Font(Body(16.f))
					.Visibility(bHasDetail ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
					.ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Ink : Fade(Cream, 0.8f)); })
				]
			]
		];
}

bool SDNIMainMenu::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const int32 Num = Entries.Num();
	if (Num == 0)
	{
		return false;
	}
	if (Key == EKeys::Up || Key == EKeys::W)
	{
		Selected = (Selected + Num - 1) % Num;
		return true;
	}
	if (Key == EKeys::Down || Key == EKeys::S)
	{
		Selected = (Selected + 1) % Num;
		return true;
	}
	if ((Key == EKeys::Enter || Key == EKeys::SpaceBar) && !Event.IsRepeat())
	{
		const TFunction<void()> Do = Entries[FMath::Clamp(Selected, 0, Num - 1)].Do;
		Do();
		return true;
	}
	return false;
}

void SDNIMainMenu::Close()
{
	if (Page != EPage::Front)
	{
		GoTo(Page == EPage::Confirm ? ConfirmBack : EPage::Front);
	}
}

// ---------------------------------------------------------------- customisation

void SDNICustomise::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	Look = InArgs._Look;
	OnDone = InArgs._OnDone;
	OnBack = InArgs._OnBack;

	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 i = 0; i < static_cast<int32>(EDNILook::Count); ++i)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[MakeRow(static_cast<EDNILook>(i))];
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(64.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(640.f)
			[
				SNew(SBorder)
				.BorderImage(Plate())
				.BorderBackgroundColor(FLinearColor(0.030f, 0.038f, 0.041f, 0.95f))
				.Padding(FMargin(44.f, 28.f, 40.f, 28.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 16.f)
					[
						Label(LOCTEXT("Who", "WHO BOUGHT THE CAVE?"), Cream, Ink, 24.f)
					]
					+ SVerticalBox::Slot().AutoHeight()[Rows]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[TextButton(LOCTEXT("Back", "Back"), OnBack)]
						+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f)
						[
							TextButton(LOCTEXT("Surprise", "Surprise me"), FSimpleDelegate::CreateLambda([this]
							{
								Look.Randomise();
								Show(EDNILook::Skin, true);
							}))
						]
						+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)[TextButton(LOCTEXT("Sign", "Sign the deed"), OnDone, true, 21.f)]
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 60.f, 40.f)
		[
			SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(SteelDark, 0.8f)).Padding(FMargin(14.f, 6.f))
			[
				SNew(STextBlock).Text(LOCTEXT("Turn", "Drag to turn.  Arrow keys to choose.  Enter to sign.")).Font(Body(16.f)).ColorAndOpacity(Cream)
			]
		]
	];
	Show(EDNILook::Skin, false);
}

TSharedRef<SWidget> SDNICustomise::MakeRow(EDNILook Which)
{
	const int32 Index = static_cast<int32>(Which);
	const TConstArrayView<FDNILookOption> Options = DNILooks::Options(Which);
	const TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const bool bColour = Options[i].Mesh.IsNone() && Which != EDNILook::Hair && Which != EDNILook::Hat && Which != EDNILook::Whiskers;
		const auto Chosen = [this, Which, i] { return Look.Get(Which) == i; };
		TSharedRef<SWidget> Face = SNullWidget::NullWidget;
		if (bColour)
		{
			Face = SNew(SBox).WidthOverride(38.f).HeightOverride(34.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().Padding(3.f)[SNew(SImage).Image(Round()).ColorAndOpacity(Options[i].Colour)]
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(Ring()).ColorAndOpacity(Amber)
						.Visibility_Lambda([Chosen] { return Chosen() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
					]
				];
		}
		else
		{
			Face = SNew(SBorder).BorderImage(Round()).Padding(FMargin(9.f, 4.f, 9.f, 5.f))
				.BorderBackgroundColor_Lambda([Chosen] { return FSlateColor(Chosen() ? Amber : FLinearColor(0.07f, 0.083f, 0.087f)); })
				[
					SNew(STextBlock).Text(Options[i].Name).Font(Bold(16.f)).ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Ink : Cream); })
				];
		}
		Choices->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, bColour ? 4.f : 6.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
			.ToolTipText(Options[i].Name)
			.OnClicked_Lambda([this, Which, i] { Choose(Which, i); return FReply::Handled(); })
			[
				Face
			]
		];
	}
	return SNew(SBorder).BorderImage(Round()).Padding(FMargin(10.f, 4.f))
		.BorderBackgroundColor_Lambda([this, Index] { return FSlateColor(Row == Index ? FLinearColor(1.f, 1.f, 1.f, 0.05f) : FLinearColor::Transparent); })
		[
			SNew(SBox).HeightOverride(40.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(116.f)
					[
						SNew(STextBlock).Text(DNILooks::Title(Which)).Font(Bold(18.f))
						.ColorAndOpacity_Lambda([this, Index] { return FSlateColor(Row == Index ? Amber : Cream); })
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Choices]
			]
		];
}

void SDNICustomise::Choose(EDNILook Which, int32 Value)
{
	Row = static_cast<int32>(Which);
	if (Look.Get(Which) != Value)
	{
		Look.Set(Which, Value);
		Show(Which, true);
	}
}

void SDNICustomise::Show(EDNILook Changed, bool bReact)
{
	if (HUD.IsValid())
	{
		HUD->PreviewLook(Look, Changed, bReact);
	}
}

bool SDNICustomise::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	constexpr int32 Num = static_cast<int32>(EDNILook::Count);
	const EDNILook Which = static_cast<EDNILook>(Row);
	if (Key == EKeys::Up || Key == EKeys::W)
	{
		Row = (Row + Num - 1) % Num;
	}
	else if (Key == EKeys::Down || Key == EKeys::S)
	{
		Row = (Row + 1) % Num;
	}
	else if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Right || Key == EKeys::D)
	{
		const int32 Step = Key == EKeys::Left || Key == EKeys::A ? -1 : 1;
		const int32 Options = DNILooks::Options(Which).Num();
		Choose(Which, (Look.Get(Which) + Step + Options) % Options);
	}
	else if (Key == EKeys::Enter && !Event.IsRepeat())
	{
		OnDone.ExecuteIfBound();
	}
	else
	{
		return false;
	}
	return true;
}

FReply SDNICustomise::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	bTurning = true;
	return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared(), EFocusCause::Mouse);
}

FReply SDNICustomise::OnMouseButtonUp(const FGeometry&, const FPointerEvent&)
{
	bTurning = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SDNICustomise::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bTurning && HasMouseCapture() && HUD.IsValid())
	{
		// Half a screen's width is about one turn, at any resolution.
		HUD->TurnPreview(static_cast<float>(-Event.GetCursorDelta().X / FMath::Max(1.0, Geometry.GetAbsoluteSize().X) * 720.0));
	}
	return FReply::Handled();
}

// ---------------------------------------------------------------- bag

namespace
{
	class FDNISlotDrag : public FGameDragDropOperation
	{
	public:
		DRAG_DROP_OPERATOR_TYPE(FDNISlotDrag, FGameDragDropOperation)

		static TSharedRef<FDNISlotDrag> New(int32 From, FName Item)
		{
			const TSharedRef<FDNISlotDrag> Drag = MakeShared<FDNISlotDrag>();
			Drag->From = From;
			Drag->Item = Item;
			Drag->MouseCursor = EMouseCursor::GrabHandClosed;
			Drag->Construct();
			return Drag;
		}

		virtual TSharedPtr<SWidget> GetDefaultDecorator() const override { return ItemIcon(Item, 72.f); }

		int32 From = INDEX_NONE;
		FName Item;
	};

	/** One square of the bag. Dragging and dropping both go through the inventory's own MoveSlot. */
	class SDNISlot : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SDNISlot) {}
			SLATE_ARGUMENT(TWeakObjectPtr<UDNIInventoryComponent>, Bag)
			SLATE_ARGUMENT(int32, Index)
			SLATE_EVENT(FSimpleDelegate, OnHover)
			SLATE_EVENT(FSimpleDelegate, OnQuickMove)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Bag = InArgs._Bag;
			Index = InArgs._Index;
			OnHover = InArgs._OnHover;
			OnQuickMove = InArgs._OnQuickMove;
			const auto Held = [this] { return Bag.IsValid() && Index < UDNIInventoryComponent::HotbarSlots && Bag->GetSelected() == Index; };
			ChildSlot
			[
				SNew(SBox).WidthOverride(82.f).HeightOverride(82.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(DNIUI::Slot()).ColorAndOpacity_Lambda([this]
						{
							return FSlateColor(bDropHere ? FLinearColor(0.42f, 0.30f, 0.12f) : IsHovered() ? FLinearColor(0.17f, 0.19f, 0.19f) : FLinearColor(0.082f, 0.096f, 0.10f));
						})
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						ItemIcon(TAttribute<FName>::CreateLambda([this] { return Stack().IsEmpty() ? FName() : Stack().Item; }), 66.f)
					]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(7.f, 3.f)
					[
						SNew(STextBlock).Font(Bold(14.f)).ColorAndOpacity(Fade(Cream, 0.7f))
						.Text(Index < UDNIInventoryComponent::HotbarSlots ? FText::AsNumber(Index + 1) : FText::GetEmpty())
					]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(5.f, 4.f)
					[
						SNew(SBorder).BorderImage(Round()).BorderBackgroundColor(Fade(Ink, 0.88f)).Padding(FMargin(6.f, 0.f))
						.Visibility_Lambda([this] { return Stack().Count > 1 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							SNew(STextBlock).Font(Bold(17.f)).ColorAndOpacity(Cream).Text_Lambda([this] { return FText::AsNumber(Stack().Count); })
						]
					]
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(Ring()).ColorAndOpacity(Amber).Visibility_Lambda([Held] { return Held() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					]
				]
			];
		}

		virtual void OnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			SCompoundWidget::OnMouseEnter(Geometry, Event);
			OnHover.ExecuteIfBound();
		}

		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
		{
			if (Event.GetEffectingButton() == EKeys::RightMouseButton || Event.IsShiftDown())
			{
				OnQuickMove.ExecuteIfBound();
				return FReply::Handled();
			}
			return Stack().IsEmpty() ? FReply::Handled() : FReply::Handled().DetectDrag(AsShared(), EKeys::LeftMouseButton);
		}

		virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event) override
		{
			if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Bag.IsValid() && Index < UDNIInventoryComponent::HotbarSlots)
			{
				Bag->Select(Index);
			}
			return FReply::Handled();
		}

		virtual FReply OnDragDetected(const FGeometry&, const FPointerEvent&) override
		{
			return Stack().IsEmpty() ? FReply::Unhandled() : FReply::Handled().BeginDragDrop(FDNISlotDrag::New(Index, Stack().Item));
		}

		virtual void OnDragEnter(const FGeometry&, const FDragDropEvent& Event) override { bDropHere = Event.GetOperationAs<FDNISlotDrag>().IsValid(); }
		virtual void OnDragLeave(const FDragDropEvent&) override { bDropHere = false; }
		virtual FReply OnDragOver(const FGeometry&, const FDragDropEvent& Event) override
		{
			return Event.GetOperationAs<FDNISlotDrag>().IsValid() ? FReply::Handled() : FReply::Unhandled();
		}

		virtual FReply OnDrop(const FGeometry&, const FDragDropEvent& Event) override
		{
			bDropHere = false;
			const TSharedPtr<FDNISlotDrag> Drag = Event.GetOperationAs<FDNISlotDrag>();
			if (!Drag || !Bag.IsValid())
			{
				return FReply::Unhandled();
			}
			Bag->MoveSlot(Drag->From, Index);
			return FReply::Handled();
		}

	private:
		FDNIStack Stack() const { return Bag.IsValid() ? Bag->GetSlot(Index) : FDNIStack(); }

		TWeakObjectPtr<UDNIInventoryComponent> Bag;
		int32 Index = 0;
		bool bDropHere = false;
		FSimpleDelegate OnHover;
		FSimpleDelegate OnQuickMove;
	};
}

void SDNIBag::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	const auto MakeRowOf = [this](int32 First, int32 Num)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		for (int32 i = First; i < First + Num; ++i)
		{
			Line->AddSlot().AutoWidth().Padding(3.f)
			[
				SNew(SDNISlot).Bag(Bag()).Index(i)
				.OnHover(FSimpleDelegate::CreateLambda([this, i] { Shown = i; }))
				.OnQuickMove(FSimpleDelegate::CreateSP(this, &SDNIBag::QuickMove, i))
			];
		}
		return Line;
	};
	Shown = Bag() ? Bag()->GetSelected() : 0;

	const TSharedRef<SVerticalBox> Grid = SNew(SVerticalBox);
	constexpr int32 PerRow = UDNIInventoryComponent::HotbarSlots;
	for (int32 First = PerRow; First < UDNIInventoryComponent::TotalSlots; First += PerRow)
	{
		Grid->AddSlot().AutoHeight()[MakeRowOf(First, FMath::Min(PerRow, UDNIInventoryComponent::TotalSlots - First))];
	}
	Grid->AddSlot().AutoHeight().Padding(3.f, 14.f, 0.f, 4.f)
	[
		SNew(STextBlock).Text(LOCTEXT("InHand", "TO HAND (keys 1 to 8)")).Font(Stencil(15.f)).ColorAndOpacity(Amber)
	];
	Grid->AddSlot().AutoHeight()[MakeRowOf(0, PerRow)];

	const auto Def = [this] { const FDNIStack Stack = Bag() ? Bag()->GetSlot(Shown) : FDNIStack(); return Stack.IsEmpty() ? nullptr : DNIItems::Find(Stack.Item); };
	const TSharedRef<SWidget> Card = SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(22.f, 14.f, 22.f, 16.f))
		[
			SNew(SBox).HeightOverride(66.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Bold(22.f)).ColorAndOpacity(Ink).Text_Lambda([Def] { return Def() ? Def()->Name : LOCTEXT("EmptySlot", "Nothing here"); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Body(18.f)).ColorAndOpacity(Ink).AutoWrapText(true).Text_Lambda([Def] { return Def() ? Def()->Blurb : LOCTEXT("EmptyBlurb", "Room for something useful."); })
				]
			]
		];

	const TWeakObjectPtr<ADNIHUD> Hud = HUD;
	const TSharedRef<SWidget> LettersButton = SNew(SButton).ButtonStyle(&SignButton()).IsFocusable(false).ContentPadding(FMargin(16.f, 6.f))
		.OnClicked_Lambda([Hud]
		{
			if (Hud.IsValid())
			{
				Hud->OpenBoard();
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(Bold(18.f)).ColorAndOpacity(Ink).Text_Lambda([this]
			{
				const int32 New = Story() ? Story()->NumUnread() : 0;
				return New > 0 ? FText::Format(LOCTEXT("LettersNew", "Letters ({0} new)"), New) : LOCTEXT("Letters", "Letters");
			})
		];

	ChildSlot
	[
		Panel(LOCTEXT("Bag", "BAG"), LOCTEXT("BagKeys", "Drag to move.  Right click to send between bag and hand.  Tab to close."), 790.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Grid]
			+ SVerticalBox::Slot().AutoHeight().Padding(3.f, 16.f, 3.f, 0.f)[Card],
			LettersButton)
	];
}

bool SDNIBag::HandleKey(const FKeyEvent& Event)
{
	// Number keys put the thing under the cursor in that hand slot.
	static const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Digits); ++i)
	{
		if (Event.GetKey() == Digits[i] && Bag())
		{
			Bag()->MoveSlot(Shown, i);
			return true;
		}
	}
	return false;
}

void SDNIBag::QuickMove(int32 Slot)
{
	UDNIInventoryComponent* Inventory = Bag();
	if (!Inventory || Inventory->GetSlot(Slot).IsEmpty())
	{
		return;
	}
	const bool bToBag = Slot < UDNIInventoryComponent::HotbarSlots;
	const int32 First = bToBag ? UDNIInventoryComponent::HotbarSlots : 0;
	const int32 Last = bToBag ? UDNIInventoryComponent::TotalSlots : UDNIInventoryComponent::HotbarSlots;
	const FName Item = Inventory->GetSlot(Slot).Item;
	const FDNIItemDef* Def = DNIItems::Find(Item);
	int32 Empty = INDEX_NONE;
	for (int32 i = First; i < Last; ++i)
	{
		const FDNIStack& To = Inventory->GetSlot(i);
		if (To.IsEmpty())
		{
			Empty = Empty == INDEX_NONE ? i : Empty;
		}
		else if (To.Item == Item && Def && To.Count < Def->MaxStack)
		{
			Inventory->MoveSlot(Slot, i);
			if (Inventory->GetSlot(Slot).IsEmpty())
			{
				return;
			}
		}
	}
	if (Empty != INDEX_NONE)
	{
		Inventory->MoveSlot(Slot, Empty);
	}
}

// ---------------------------------------------------------------- letters

void SDNILetters::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	const UDNIStorySubsystem* S = Story();
	const FDNIStoryData& Data = FDNIStoryData::Get();
	if (S)
	{
		if (S->GetOrder())
		{
			Papers.Add(TEXT("order"));
		}
		// Newest first, but the listing keeps its place under the order.
		for (const FName Id : S->GetNotes())
		{
			const FDNIStoryNote* Note = Data.FindNote(Id);
			if (Note && Note->bOnBoard)
			{
				Papers.Add(Id);
			}
		}
		for (int32 i = S->GetNotes().Num() - 1; i >= 0; --i)
		{
			const FDNIStoryNote* Note = Data.FindNote(S->GetNotes()[i]);
			if (Note && !Note->bOnBoard)
			{
				Papers.Add(Note->Id);
			}
		}
	}

	const TSharedRef<SScrollBox> Index = SNew(SScrollBox);
	for (int32 i = 0; i < Papers.Num(); ++i)
	{
		const FName Id = Papers[i];
		const bool bOrder = Id == TEXT("order");
		const FDNIStoryNote* Note = Data.FindNote(Id);
		const FText Title = bOrder ? S->GetOrder()->Title : Note->Title;
		const FDNIStoryPerson* Who = Data.FindPerson(bOrder ? S->GetOrder()->From : Note->From);
		const auto Chosen = [this, i] { return Current == i; };
		Index->AddSlot().Padding(0.f, 0.f, 8.f, 5.f)
		[
			SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(0.f)
			.OnClicked_Lambda([this, i] { Select(i); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(Round()).Padding(FMargin(12.f, 6.f, 10.f, 8.f))
				.BorderBackgroundColor_Lambda([Chosen] { return FSlateColor(Chosen() ? Amber : FLinearColor(0.066f, 0.079f, 0.083f)); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(Title).Font(Bold(17.f)).AutoWrapText(true).ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Ink : Cream); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Body(15.f)).ColorAndOpacity_Lambda([Chosen] { return FSlateColor(Chosen() ? Ink : Fade(Cream, 0.72f)); })
							.Text(bOrder ? FText::Format(LOCTEXT("OrderFrom", "Order from {0}"), Who ? Who->Name : FText::GetEmpty()) : Who ? Who->Name : FText::GetEmpty())
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(11.f).HeightOverride(11.f)
						.Visibility_Lambda([this, Id, bOrder] { return !bOrder && Story() && !Story()->IsRead(Id) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							SNew(SImage).Image(Round()).ColorAndOpacity(FLinearColor(0.75f, 0.09f, 0.04f))
						]
					]
				]
			]
		];
	}

	ChildSlot
	[
		Panel(LOCTEXT("Board", "NOTICE BOARD"), LOCTEXT("BoardKeys", "Up and down to leaf through.  Esc to close."), 1080.f,
			SNew(SBox).HeightOverride(620.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 26.f, 0.f)[SNew(SBox).WidthOverride(310.f)[Index]]
				+ SHorizontalBox::Slot().FillWidth(1.f)[SAssignNew(Sheet, SBox)]
			])
	];

	int32 First = Papers.Find(InArgs._Note);
	if (First == INDEX_NONE)
	{
		First = Papers.IndexOfByPredicate([S](FName Id) { return Id != TEXT("order") && !S->IsRead(Id); });
	}
	Select(FMath::Max(0, First));
}

void SDNILetters::Select(int32 Index)
{
	if (!Papers.IsValidIndex(Index))
	{
		Sheet->SetContent(SNullWidget::NullWidget);
		return;
	}
	Current = Index;
	if (UDNIStorySubsystem* S = Story())
	{
		S->MarkRead(Papers[Index]);
	}
	Sheet->SetContent(MakeSheet(Papers[Index]));
}

TSharedRef<SWidget> SDNILetters::MakeSheet(FName Id) const
{
	const FDNIStoryData& Data = FDNIStoryData::Get();
	const UDNIStorySubsystem* S = Story();
	const FDNIStoryOrder* Order = Id == TEXT("order") && S ? S->GetOrder() : nullptr;
	const FDNIStoryNote* Note = Data.FindNote(Id);
	if (!Order && !Note)
	{
		return SNullWidget::NullWidget;
	}
	const FDNIStoryPerson* Who = Data.FindPerson(Order ? Order->From : Note->From);
	const FName Lettering = Who ? Who->Hand : FName();
	const FLinearColor Colour = Who ? Who->Ink : Ink;
	const bool bPrinted = Lettering == TEXT("print");

	const TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			SNew(STextBlock).Text(Order ? Order->Title : Note->Title).AutoWrapText(true)
			.Font(bPrinted ? Stencil(24.f) : Hand(Lettering, 28.f)).ColorAndOpacity(bPrinted ? Red : Colour)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 16.f)
		[
			SNew(STextBlock).Font(Body(16.f)).ColorAndOpacity(Fade(Ink, 0.75f))
			.Text(Who ? FText::Format(LOCTEXT("Byline", "{0}, {1}"), Who->Name, Who->Role) : FText::GetEmpty())
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			// Keep this a multiple of 1/8: Slate asserts that line offsets add up exactly, and 1.12 does not in floats.
			SNew(STextBlock).Text(Order ? Order->Body : Note->Body).AutoWrapText(true).LineHeightPercentage(1.125f)
			.Font(Hand(Lettering, 21.f)).ColorAndOpacity(Colour)
		];
	if (Order)
	{
		FText Reward = Order->Money > 0 ? FText::Format(LOCTEXT("Bonus", "{0} on top of the usual price"), Money(Order->Money)) : FText::GetEmpty();
		if (Order->GiftCount > 0)
		{
			Reward = FText::Format(LOCTEXT("BonusGift", "{0}, and {1} x {2}"), Reward, Order->GiftCount, ItemName(Order->GiftItem));
		}
		Words->AddSlot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 14.f, 0.f)[ItemIcon(Order->Item, 64.f)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Bold(24.f)).ColorAndOpacity(Ink).Text(FText::Format(LOCTEXT("Sent", "{0} of {1} sent up"), S->GetOrderProgress(), Order->Count))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Body(19.f)).ColorAndOpacity(Ink).AutoWrapText(true).Text(Reward)
				]
			]
		];
	}
	return SNew(SBorder).BorderImage(Paper()).BorderBackgroundColor(PaperTint).Padding(FMargin(44.f, 34.f, 44.f, 30.f))
		[
			SNew(SScrollBox) + SScrollBox::Slot()[Words]
		];
}

bool SDNILetters::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const int32 Step = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Left ? -1 : Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Right ? 1 : 0;
	if (Step != 0 && Papers.Num() > 0)
	{
		Select(FMath::Clamp(Current + Step, 0, Papers.Num() - 1));
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
