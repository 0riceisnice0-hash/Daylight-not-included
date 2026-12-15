#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/DNIHUD.h"
#include "Save/DNISaveSubsystem.h"
#include "Settings/DNISettingsSubsystem.h"
#include "Story/DNIUIStyle.h"
#include "Story/SDNIScreens.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "DNIPause"

using namespace DNIUI;

namespace DNIPauseLocal
{
	struct FKeyRow { const TCHAR* Action; const TCHAR* Key; };
	struct FKeyGroup { const TCHAR* Title; TArray<FKeyRow> Rows; };

	// Mirrors docs/design/PLAYER.md. Replace with PLAYER's GetBindings when it lands.
	TArray<FKeyGroup> Groups()
	{
		return {
			{ TEXT("Moving"), { { TEXT("Walk"), TEXT("W A S D") }, { TEXT("Look"), TEXT("Mouse") }, { TEXT("Jump"), TEXT("Space") }, { TEXT("Crouch (hold)"), TEXT("C or Ctrl") }, { TEXT("Hotbar slot"), TEXT("1 - 9 or wheel") } } },
			{ TEXT("Doing"), { { TEXT("Use tool / plant / place"), TEXT("Left mouse") }, { TEXT("Steady aim, or put build item away"), TEXT("Right mouse") }, { TEXT("Use, pick, talk"), TEXT("E") }, { TEXT("Dig up a plant"), TEXT("Hold E") }, { TEXT("Pick up what you look at"), TEXT("F") } } },
			{ TEXT("Building"), { { TEXT("Open build menu"), TEXT("B") }, { TEXT("Rotate"), TEXT("R") }, { TEXT("Undo"), TEXT("Z") }, { TEXT("Lay a line of beds or belts"), TEXT("Hold left mouse and drag") } } },
			{ TEXT("Aiming a mirror (press E on it)"), { { TEXT("Aim the beam"), TEXT("Mouse") }, { TEXT("Precision"), TEXT("Hold right mouse") }, { TEXT("Snap to cell"), TEXT("Q") }, { TEXT("Nudge 0.1 degree"), TEXT("Arrow keys") }, { TEXT("Zoom"), TEXT("Wheel") }, { TEXT("Done"), TEXT("E, Esc or left mouse") } } },
			{ TEXT("Other"), { { TEXT("Bag"), TEXT("Tab") }, { TEXT("Pause"), TEXT("Esc") } } },
		};
	}
}

void SDNIPause::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	const TWeakObjectPtr<ADNIHUD> Hud = InArgs._HUD;
	Entries.Add({ LOCTEXT("Resume", "Resume"), FText::GetEmpty(), [Hud] { if (Hud.IsValid()) { Hud->CloseScreen(); } } });
	Entries.Add({ LOCTEXT("Journal", "Journal"), FText::GetEmpty(), [Hud] { if (Hud.IsValid()) { Hud->CloseScreen(); Hud->OpenJournal(); } } });
	Entries.Add({ LOCTEXT("Controls", "Controls"), FText::GetEmpty(), [Hud] { if (Hud.IsValid()) { Hud->OpenControls(); } } });
	Entries.Add({ LOCTEXT("Settings", "Settings"), FText::GetEmpty(), [Hud]
	{
		if (!Hud.IsValid()) { return; }
		Hud->CloseScreen();
		if (UGameInstance* Game = Hud->GetGameInstance())
		{
			if (UDNISettingsSubsystem* Settings = Game->GetSubsystem<UDNISettingsSubsystem>())
			{
				if (!Settings->IsMenuOpen()) { Settings->ToggleMenu(Hud->GetOwningPlayerController()); }
			}
		}
	} });
	Entries.Add({ LOCTEXT("Save", "Save the farm"), FText::GetEmpty(), [Hud]
	{
		if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(Hud.Get()))
		{
			Save->SaveNow();
		}
	} });
	Entries.Add({ LOCTEXT("ToMenu", "Quit to menu"), FText::GetEmpty(), [Hud]
	{
		if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(Hud.Get()))
		{
			Save->ReturnToMenu();
		}
	}, true });

	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		const FDNIMenuEntry& E = Entries[i];
		const bool bDanger = E.bDanger;
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
		[
			SNew(SBorder).BorderImage(Round())
			.BorderBackgroundColor_Lambda([this, i, bDanger] { return FSlateColor(Selected == i ? (bDanger ? Red : Amber) : Fade(SteelMid, 0.9f)); })
			.Padding(0.f)
			.OnMouseMove_Lambda([this, i](const FGeometry&, const FPointerEvent& Ev) { if (!Ev.GetCursorDelta().IsZero()) { Selected = i; } return FReply::Unhandled(); })
			[
				SNew(SButton).ButtonStyle(&BareButton()).IsFocusable(false).ContentPadding(FMargin(30.f, 12.f, 30.f, 13.f))
				.OnClicked_Lambda([this, i] { const TFunction<void()> Do = Entries[i].Do; Do(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(E.Text).Font(Bold(28.f))
					.ColorAndOpacity_Lambda([this, i] { return FSlateColor(Selected == i ? Ink : Cream); })
				]
			]
		];
	}
	ChildSlot[ Panel(LOCTEXT("Paused", "Paused"), LOCTEXT("PauseKeys", "Esc to carry on."), 560.f, List) ];
}

bool SDNIPause::HandleKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const int32 Num = Entries.Num();
	if (Key == EKeys::Up || Key == EKeys::W) { Selected = (Selected + Num - 1) % Num; return true; }
	if (Key == EKeys::Down || Key == EKeys::S) { Selected = (Selected + 1) % Num; return true; }
	if ((Key == EKeys::Enter || Key == EKeys::SpaceBar) && !Event.IsRepeat())
	{
		const TFunction<void()> Do = Entries[Selected].Do;
		Do();
		return true;
	}
	return false;
}

void SDNIControls::Construct(const FArguments& InArgs)
{
	Begin(InArgs._HUD);
	OnBack = InArgs._OnBack;
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	for (const DNIPauseLocal::FKeyGroup& Group : DNIPauseLocal::Groups())
	{
		Lines->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 6.f)
		[
			SNew(STextBlock).Text(FText::FromString(Group.Title)).Font(Bold(22.f)).ColorAndOpacity(Amber)
		];
		for (const DNIPauseLocal::FKeyRow& Row : Group.Rows)
		{
			Lines->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(Row.Action)).Font(Body(20.f)).ColorAndOpacity(Cream)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					KeyCap(FText::FromString(Row.Key), 17.f)
				]
			];
		}
	}
	ChildSlot[ Panel(LOCTEXT("ControlsTitle", "Controls"), LOCTEXT("ControlsKeys", "Esc to go back."), 780.f,
		SNew(SBox).MaxDesiredHeight(680.f)[ SNew(SScrollBox) + SScrollBox::Slot()[Lines] ]) ];
}

#undef LOCTEXT_NAMESPACE
