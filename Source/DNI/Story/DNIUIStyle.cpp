#include "Story/DNIUIStyle.h"

#include "Brushes/SlateBoxBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Audio/DNIAudioSubsystem.h"
#include "Core/DNIGame.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DNIUI"

namespace
{
	TSharedRef<const FCompositeFont> LoadFont(const TCHAR* File)
	{
		return MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Fonts") / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}

	UTexture2D* LoadArt(const FString& Name)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Texture)
		{
			// Brushes point at it but do not keep it alive.
			Texture->AddToRoot();
		}
		return Texture;
	}

	struct FStyle
	{
		TSharedRef<const FCompositeFont> BodyFont = LoadFont(TEXT("Barlow-Medium.ttf"));
		TSharedRef<const FCompositeFont> BoldFont = LoadFont(TEXT("Barlow-Bold.ttf"));
		TSharedRef<const FCompositeFont> StencilFont = LoadFont(TEXT("Barlow-Bold.ttf"));
		TSharedRef<const FCompositeFont> TypedFont = LoadFont(TEXT("Typed.ttf"));
		TSharedRef<const FCompositeFont> NeatFont = LoadFont(TEXT("Neat.ttf"));
		TSharedRef<const FCompositeFont> ScrawlFont = LoadFont(TEXT("Scrawl.ttf"));

		FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);
		FSlateRoundedBoxBrush PlateBrush = FSlateRoundedBoxBrush(FLinearColor::White, 18.f, FLinearColor(1.f, 0.72f, 0.38f, 0.20f), 2.f);
		FSlateRoundedBoxBrush SignBrush = FSlateRoundedBoxBrush(FLinearColor::White, 14.f, FLinearColor(1.f, 0.72f, 0.38f, 0.25f), 2.f);
		FSlateBrush PaperBrush = Nine(TEXT("T_UI_Paper"), 0.2f, 2.f);
		FSlateRoundedBoxBrush SlotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 12.f, FLinearColor(1.f, 0.72f, 0.38f, 0.14f), 1.5f);
		FSlateRoundedBoxBrush RoundBrush = FSlateRoundedBoxBrush(FLinearColor::White, 10.f);
		FSlateRoundedBoxBrush RingBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 7.f, FLinearColor::White, 3.f);

		// Plain: the enamel sign's painted line would run through a small button's words.
		FButtonStyle Sign = Buttons(RoundBrush, DNIUI::Cream, FLinearColor(1.f, 0.82f, 0.50f), DNIUI::Amber, FLinearColor(0.15f, 0.12f, 0.09f, 0.8f));
		FButtonStyle Steel = Buttons(PlateBrush, FLinearColor(0.085f, 0.052f, 0.030f), FLinearColor(0.18f, 0.11f, 0.06f), DNIUI::Amber, FLinearColor(0.03f, 0.02f, 0.012f, 0.8f));
		FButtonStyle Bare;

		TMap<FName, TSharedPtr<FSlateBrush>> Icons;

		FStyle()
		{
			Bare.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetDisabled(FSlateNoResource());
			Bare.SetNormalPadding(0.f).SetPressedPadding(0.f);
		}

		static FSlateBrush Nine(const TCHAR* Name, float Margin, float Radius)
		{
			if (UTexture2D* Texture = LoadArt(Name))
			{
				// Sized so that corners keep the same scale whatever the plate's size.
				return FSlateBoxBrush(Texture, FVector2D(96.f, 96.f), FMargin(Margin));
			}
			return FSlateRoundedBoxBrush(FLinearColor::White, Radius);
		}

		static FButtonStyle Buttons(const FSlateBrush& Base, const FLinearColor& Normal, const FLinearColor& Hover, const FLinearColor& Press, const FLinearColor& Off)
		{
			const auto Tinted = [&](const FLinearColor& Colour)
			{
				FSlateBrush Brush = Base;
				Brush.TintColor = FSlateColor(Colour);
				return Brush;
			};
			FButtonStyle Style;
			Style.SetNormal(Tinted(Normal)).SetHovered(Tinted(Hover)).SetPressed(Tinted(Press)).SetDisabled(Tinted(Off));
			Style.SetNormalPadding(FMargin(0.f, 0.f, 0.f, 2.f)).SetPressedPadding(FMargin(0.f, 2.f, 0.f, 0.f));
			return Style;
		}
	};

	FStyle& Style()
	{
		// Never freed: widgets may still look at it while the engine shuts down.
		static FStyle& Instance = *new FStyle();
		return Instance;
	}
}

namespace DNIUI
{
	FSlateFontInfo Body(float Size) { return FSlateFontInfo(Style().BodyFont, Size); }
	FSlateFontInfo Bold(float Size) { return FSlateFontInfo(Style().BoldFont, Size); }
	FSlateFontInfo Stencil(float Size) { return FSlateFontInfo(Style().StencilFont, Size); }

	FSlateFontInfo Hand(FName Which, float Size)
	{
		if (Which == TEXT("typed"))
		{
			return FSlateFontInfo(Style().TypedFont, Size * 0.86f);
		}
		if (Which == TEXT("neat"))
		{
			return FSlateFontInfo(Style().NeatFont, Size);
		}
		if (Which == TEXT("scrawl"))
		{
			return FSlateFontInfo(Style().ScrawlFont, Size * 1.16f);
		}
		return Body(Size * 1.05f);
	}

	const FSlateBrush* White() { return &Style().WhiteBrush; }
	const FSlateBrush* Plate() { return &Style().PlateBrush; }
	const FSlateBrush* Sign() { return &Style().SignBrush; }
	const FSlateBrush* Paper() { return &Style().PaperBrush; }
	const FSlateBrush* Slot() { return &Style().SlotBrush; }
	const FSlateBrush* Round() { return &Style().RoundBrush; }
	const FSlateBrush* Ring() { return &Style().RingBrush; }

	const FButtonStyle& SignButton() { return Style().Sign; }
	const FButtonStyle& SteelButton() { return Style().Steel; }
	const FButtonStyle& BareButton() { return Style().Bare; }

	const FSlateBrush* Icon(FName Item)
	{
		if (Item.IsNone())
		{
			return nullptr;
		}
		TMap<FName, TSharedPtr<FSlateBrush>>& Icons = Style().Icons;
		if (const TSharedPtr<FSlateBrush>* Found = Icons.Find(Item))
		{
			return Found->Get();
		}
		TSharedPtr<FSlateBrush> Brush;
		UTexture2D* Texture = LoadArt(TEXT("T_Icon_") + Item.ToString());
		if (!Texture)
		{
			// Until the icon is imported to /Game/UI, read FACTORYART's PNG straight from the project folder (editor and dev builds).
			const FString File = FPaths::ProjectDir() / TEXT("Art/export/factory3/icons") / (TEXT("T_Icon_") + Item.ToString() + TEXT(".png"));
			if (FPaths::FileExists(File))
			{
				Texture = FImageUtils::ImportFileAsTexture2D(File);
				if (Texture)
				{
					Texture->AddToRoot();
				}
			}
		}
		if (Texture)
		{
			Brush = MakeShared<FSlateImageBrush>(Texture, FVector2D(128.f, 128.f));
		}
		return Icons.Add(Item, Brush).Get();
	}

	TSharedRef<SWidget> KeyCap(const TAttribute<FText>& Key, float Size)
	{
		// A cream cap on a dark edge reads on rock and on sunlit soil alike.
		return SNew(SBorder)
			.BorderImage(Round())
			.BorderBackgroundColor(Ink)
			.Padding(FMargin(1.5f, 1.5f, 1.5f, 4.f))
			[
				SNew(SBorder)
				.BorderImage(Round())
				.BorderBackgroundColor(Cream)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.Padding(FMargin(8.f, 1.f))
				[
					SNew(SBox).MinDesiredWidth(Size * 0.8f).HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text(Key).Font(Bold(Size)).ColorAndOpacity(Ink)
					]
				]
			];
	}

	TSharedRef<SWidget> ItemIcon(const TAttribute<FName>& Item, float Size)
	{
		return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image_Lambda([Item] { return Icon(Item.Get()); })
					.Visibility_Lambda([Item] { return Icon(Item.Get()) ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(Stencil(Size * 0.4f))
					.ColorAndOpacity(Cream)
					.Text_Lambda([Item] { return FText::FromString(ItemName(Item.Get()).ToString().Left(1).ToUpper()); })
					.Visibility_Lambda([Item] { return Item.Get().IsNone() || Icon(Item.Get()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				]
			];
	}

	TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, const FLinearColor& Tint, const FMargin& Padding)
	{
		return SNew(SBorder).BorderImage(Plate()).BorderBackgroundColor(Tint).Padding(Padding)[Content];
	}

	TSharedRef<SWidget> Label(const FText& Text, const FLinearColor& Back, const FLinearColor& Front, float Size)
	{
		return SNew(SBorder)
			.BorderImage(Size < 20.f ? Round() : Sign())
			.BorderBackgroundColor(Back)
			.Padding(Size < 20.f ? FMargin(Size * 0.6f, Size * 0.2f) : FMargin(34.f, 17.f, 34.f, 19.f))
			[
				// The enamel frame smears if the sign is narrower than its two corners.
				SNew(SBox).MinDesiredWidth(Size < 20.f ? 0.f : 84.f).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(Text).Font(Stencil(Size)).ColorAndOpacity(Front)
				]
			];
	}

	TSharedRef<SWidget> TextButton(const FText& Text, FSimpleDelegate OnPressed, const TAttribute<bool>& Enabled, float Size, FName Tag)
	{
		return SNew(SButton)
			.Tag(Tag)
			.ButtonStyle(&SignButton())
			.IsFocusable(false)
			.IsEnabled(Enabled)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.ContentPadding(FMargin(Size * 0.9f, Size * 0.32f))
			.OnHovered_Lambda([] { PlayUI(TEXT("UI.Hover")); })
			.OnClicked_Lambda([OnPressed] { PlayUI(TEXT("UI.Click")); OnPressed.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Text).Font(Bold(Size)).ColorAndOpacity(Ink)
			];
	}

	void PlayUI(FName Sound)
	{
		if (GEngine)
		{
			if (const UWorld* World = GEngine->GetCurrentPlayWorld())
			{
				UDNIAudioSubsystem::Sfx2D(World, Sound);
			}
		}
	}

	FText Money(int32 Amount)
	{
		return FText::Format(LOCTEXT("Money", "{0}"), FText::AsNumber(Amount));
	}

	FText ItemName(FName Item)
	{
		const FDNIItemDef* Def = DNIItems::Find(Item);
		return Def ? Def->Name : FText::GetEmpty();
	}

	FText UnlockHint(FName Milestone)
	{
		if (Milestone == DNIMilestones::FirstSale) return LOCTEXT("AfterSale", "After your first sale");
		if (Milestone == DNIMilestones::MountPlaced) return LOCTEXT("AfterMount", "Once a mirror is mounted");
		if (Milestone == DNIMilestones::LinePowered) return LOCTEXT("AfterLine", "Once a belt runs on sunlight");
		if (Milestone == DNIMilestones::FirstHarvest) return LOCTEXT("AfterHarvest", "After your first harvest");
		if (Milestone == DNIMilestones::FirstOrderDone) return LOCTEXT("AfterOrder", "After the first village order");
		if (Milestone == DNIMilestones::FirstAutoDelivery) return LOCTEXT("AfterAuto", "Once a belt delivers to the lift");
		if (Milestone == DNIMilestones::LedgeOpened) return LOCTEXT("AfterLedge", "Once the far ledge is open");
		return LOCTEXT("Later", "Not yet");
	}
}

#undef LOCTEXT_NAMESPACE
